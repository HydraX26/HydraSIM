// SIMIT script language (manual chapter 6): compiler and interpreter. See Script.hpp.
#include "Script.hpp"
#include "Model.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <locale>
#include <map>
#include <set>
#include <sstream>
namespace hydra {

struct ScriptExpr {
    enum Kind { Number, Signal, System, Variable, Not, Neg, Binary, Range } kind=Number;
    double value=0; std::string source,name,op; std::vector<std::shared_ptr<ScriptExpr>> args;
};

namespace {
std::string upper(std::string s){for(auto& c:s)c=char(std::toupper(static_cast<unsigned char>(c)));return s;}
std::string trim(const std::string& s){auto a=s.find_first_not_of(" \t\r\n");if(a==std::string::npos)return "";auto b=s.find_last_not_of(" \t\r\n");return s.substr(a,b-a+1);}
std::string number(double v){std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(15)<<v;return o.str();}

struct Token { enum Kind { Word, Str, Num, Op, End } kind=End; std::string text; double value=0; };

std::vector<Token> lex(const std::string& line,const std::function<void(const std::string&)>& error){
    std::vector<Token> r;std::size_t i=0;
    while(i<line.size()){
        const char c=line[i];
        if(std::isspace(static_cast<unsigned char>(c))){++i;continue;}
        if(c=='"'||c=='\xe2'){ // straight quotes, or the typographic quotes the manual prints
            std::string s;bool typographic=c!='"';i+=typographic?3:1;bool closed=false;
            while(i<line.size()){
                if(line[i]=='\\'&&i+1<line.size()&&(line[i+1]=='"'||line[i+1]=='\\'||line[i+1]=='/')){s+=line[i];s+=line[i+1];i+=2;continue;}
                if(line[i]=='"'){++i;closed=true;break;}
                if(line[i]=='\xe2'&&i+2<line.size()&&line[i+1]=='\x80'&&(line[i+2]=='\x9c'||line[i+2]=='\x9d')){i+=3;closed=true;break;}
                s+=line[i++];}
            if(!closed)error("Missing closing quote");
            r.push_back({Token::Str,s});continue;}
        if(std::isdigit(static_cast<unsigned char>(c))||(c=='.'&&i+1<line.size()&&std::isdigit(static_cast<unsigned char>(line[i+1])))){
            std::size_t j=i;while(j<line.size()&&(std::isdigit(static_cast<unsigned char>(line[j]))||line[j]=='.'))++j;
            if(j<line.size()&&(line[j]=='e'||line[j]=='E')){++j;if(j<line.size()&&(line[j]=='+'||line[j]=='-'))++j;while(j<line.size()&&std::isdigit(static_cast<unsigned char>(line[j])))++j;}
            std::istringstream in(line.substr(i,j-i));in.imbue(std::locale::classic());double v=0;in>>v;r.push_back({Token::Num,line.substr(i,j-i),v});i=j;continue;}
        if(std::isalpha(static_cast<unsigned char>(c))||c=='_'){
            std::size_t j=i;while(j<line.size()&&(std::isalnum(static_cast<unsigned char>(line[j]))||line[j]=='_'||line[j]=='-'))++j;
            // GO-TO, OPEN-LOG ... are words with a hyphen; a hyphen followed by a digit or space is a minus.
            std::string w=line.substr(i,j-i);while(!w.empty()&&w.back()=='-'){w.pop_back();--j;}
            r.push_back({Token::Word,w});i=j;continue;}
        static const char* two[]={"<=",">=","==","!=","&&","||"};
        bool done=false;for(auto* o:two)if(line.compare(i,2,o)==0){r.push_back({Token::Op,o});i+=2;done=true;break;}
        if(done)continue;
        if(std::string("()*/+-<>!=,").find(c)!=std::string::npos){r.push_back({Token::Op,std::string(1,c)});++i;continue;}
        error(std::string("Unexpected character '")+c+"'");++i;
    }
    r.push_back({Token::End,""});return r;
}

struct Parser {
    const std::vector<Token>& t; std::size_t i=0; std::function<void(const std::string&)> error;
    const Token& peek()const{return t[i];}
    bool op(const char* o){if(t[i].kind==Token::Op&&t[i].text==o){++i;return true;}return false;}
    bool word(const char* w){if(t[i].kind==Token::Word&&upper(t[i].text)==w){++i;return true;}return false;}
    std::shared_ptr<ScriptExpr> make(ScriptExpr::Kind k){auto e=std::make_shared<ScriptExpr>();e->kind=k;return e;}
    std::shared_ptr<ScriptExpr> signal(const std::string& s){
        if(!s.empty()&&s[0]=='_'&&s.find('/')==std::string::npos){
            static const std::set<std::string> known{"_Time","_t_day","_t_mon","_t_year","_t_hour","_t_min","_t_sec","_t_msec","_ProjectVersion","_SIMITVersion","_result","_ok"};
            if(!known.count(s))error("Unknown system variable "+s);
            auto e=make(s=="_result"||s=="_ok"?ScriptExpr::Variable:ScriptExpr::System);e->name=s;return e;}
        auto e=make(ScriptExpr::Signal);auto [a,b]=splitScriptSignal(s);if(a.empty()||b.empty())error("Signals are written \"Source/signal name\": "+s);e->source=a;e->name=b;e->op=s;return e;}
    std::shared_ptr<ScriptExpr> primary(){
        const auto& x=t[i];
        if(x.kind==Token::Num){++i;auto e=make(ScriptExpr::Number);e->value=x.value;return e;}
        if(x.kind==Token::Str){++i;return signal(x.text);}
        if(op("(")){auto e=orExpr();if(!op(")"))error("Missing )");return e;}
        if(x.kind==Token::Word){const auto w=upper(x.text);++i;
            if(w=="TRUE"){auto e=make(ScriptExpr::Number);e->value=1;return e;}
            if(w=="FALSE"){auto e=make(ScriptExpr::Number);e->value=0;return e;}
            if(x.text=="_result"||x.text=="_ok"){auto e=make(ScriptExpr::Variable);e->name=x.text;return e;}
            if(x.text=="_Time"){auto e=make(ScriptExpr::System);e->name=x.text;return e;}
            if(w=="RANGECHECK"){if(!op("("))error("RANGECHECK(value, setpoint, tolerance)");auto e=make(ScriptExpr::Range);e->args.push_back(orExpr());while(op(","))e->args.push_back(orExpr());if(!op(")"))error("Missing ) after RANGECHECK");if(e->args.size()<3||e->args.size()>4)error("RANGECHECK takes 3 or 4 arguments");return e;}
            error("Unexpected word "+x.text);}
        error(x.kind==Token::End?"Expression expected":"Unexpected "+x.text);return make(ScriptExpr::Number);
    }
    std::shared_ptr<ScriptExpr> unary(){if(op("!")){auto e=make(ScriptExpr::Not);e->args.push_back(unary());return e;}if(op("-")){auto e=make(ScriptExpr::Neg);e->args.push_back(unary());return e;}return primary();}
    std::shared_ptr<ScriptExpr> binary(std::shared_ptr<ScriptExpr> a,const std::string& o,std::shared_ptr<ScriptExpr> b){auto e=make(ScriptExpr::Binary);e->op=o;e->args={a,b};return e;}
    std::shared_ptr<ScriptExpr> mul(){auto a=unary();for(;;){if(op("*"))a=binary(a,"*",unary());else if(op("/"))a=binary(a,"/",unary());else return a;}}
    std::shared_ptr<ScriptExpr> add(){auto a=mul();for(;;){if(op("+"))a=binary(a,"+",mul());else if(op("-"))a=binary(a,"-",mul());else return a;}}
    std::shared_ptr<ScriptExpr> cmp(){auto a=add();for(const char* o:{"<=",">=","==","!=","<",">"})if(op(o))return binary(a,o,add());return a;}
    std::shared_ptr<ScriptExpr> andExpr(){auto a=cmp();while(op("&&"))a=binary(a,"&&",cmp());return a;}
    std::shared_ptr<ScriptExpr> orExpr(){auto a=andExpr();while(op("||"))a=binary(a,"||",andExpr());return a;}
};

struct Compiler {
    std::function<std::string(const std::string&)> include; CompiledScript out;
    void compile(const std::string& name,const std::string& text,int depth){
        if(depth>10)throw Error("Script '"+name+"': INCLUDE chains are limited to a depth of 10");
        std::vector<std::size_t> breaks;struct Open { std::size_t at; bool hasElse=false; std::size_t elseJump=0; int line; }; std::vector<Open> ifs;
        std::istringstream in(text);std::string raw;int row=0;bool comment=false;std::string pending;int pendingRow=0;
        auto fail=[&](int r,const std::string& m){throw Error("Script '"+name+"', Row "+std::to_string(r)+": "+m);};
        while(std::getline(in,raw)){++row;std::string line=raw;
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            // comments: // to the end of the line, /* ... */ over several lines
            std::string kept;bool inString=false;for(std::size_t k=0;k<line.size();++k){
                if(comment){if(line.compare(k,2,"*/")==0){comment=false;++k;}continue;}
                if(line[k]=='"'&&(k==0||line[k-1]!='\\'))inString=!inString;
                if(!inString&&line.compare(k,2,"//")==0)break;
                if(!inString&&line.compare(k,2,"/*")==0){comment=true;++k;continue;}
                kept+=line[k];}
            line=trim(kept);if(line.empty())continue;
            if(upper(line).rfind("META_",0)==0){if(depth==0){auto eq=line.find('=');if(eq==std::string::npos)fail(row,"META_KEY = value");const auto key=upper(trim(line.substr(0,eq))),value=trim(line.substr(eq+1));
                if(key=="META_CYCLE"){int c=0;try{c=std::stoi(value);}catch(...){}if(c<1||c>8)fail(row,"META_CYCLE is a time slice 1 to 8");out.cycle=c;}
                else if(key=="META_BLOCKGUI")out.blockGui=upper(value)=="TRUE";else fail(row,"Unknown script property "+key);}continue;}
            // a PRINTF argument list may continue on the next line after a comma
            if(!pending.empty()){line=pending+" "+line;row=pendingRow;pending.clear();}
            if(line.back()==','){pending=line;pendingRow=row;continue;}
            std::string lexError;auto tokens=lex(line,[&](const std::string& m){if(lexError.empty())lexError=m;});if(!lexError.empty())fail(row,lexError);
            Parser p{tokens,0,[&](const std::string& m){fail(row,m);}};
            ScriptInstruction ins;ins.line=row;ins.script=name;
            auto expectString=[&](const char* what){if(p.peek().kind!=Token::Str)fail(row,std::string(what)+" expected in quotes");return p.t[p.i++].text;};
            auto expectNumber=[&](const char* what){bool neg=p.op("-");if(p.peek().kind!=Token::Num)fail(row,std::string(what)+" expected");double v=p.t[p.i++].value;return neg?-v:v;};
            auto end=[&]{if(p.peek().kind!=Token::End)fail(row,"Unexpected "+p.peek().text);};
            auto emit=[&](ScriptInstruction::Op op){ins.op=op;out.code.push_back(ins);};
            auto unescape=[](std::string s){std::string r;for(std::size_t k=0;k<s.size();++k){if(s[k]=='\\'&&k+1<s.size()){r+=s[++k];continue;}r+=s[k];}return r;};
            if(p.peek().kind==Token::Str){ // "Signal" = expression
                const auto target=p.t[p.i++].text;if(!p.op("="))fail(row,"= expected after the signal");auto sig=p.signal(target);if(sig->kind!=ScriptExpr::Signal&&sig->kind!=ScriptExpr::Variable)fail(row,"Only signals and _ok/_result can be set");
                ins.signals={target};ins.a=p.orExpr();end();emit(ScriptInstruction::Assign);continue;}
            if(p.peek().kind==Token::Word&&(p.peek().text=="_ok"||p.peek().text=="_result")){const auto v=p.t[p.i++].text;if(!p.op("="))fail(row,"= expected");ins.signals={v};ins.a=p.orExpr();end();emit(ScriptInstruction::Assign);continue;}
            if(p.peek().kind!=Token::Word)fail(row,"Instruction expected");
            const auto key=upper(p.t[p.i++].text);
            if(key=="BREAK"){end();ins.op=ScriptInstruction::Jump;breaks.push_back(out.code.size());out.code.push_back(ins);}
            else if(key=="QUIT"){end();emit(ScriptInstruction::Quit);}
            else if(key=="DIALOG"){ins.text=unescape(expectString("Dialog text"));ins.mode=0;if(p.peek().kind==Token::Word){const auto m=upper(p.t[p.i++].text);ins.mode=m=="YESNOCANCEL"?0:m=="OKCANCEL"?1:m=="YESNO"?2:m=="OK"?3:-1;if(ins.mode<0)fail(row,"Dialog modes: YESNOCANCEL, OKCANCEL, YESNO, OK");}end();emit(ScriptInstruction::Dialog);}
            else if(key=="INCLUDE"){const auto sub=unescape(expectString("Script name"));end();std::string body;try{body=include(sub);}catch(const std::exception& e){fail(row,std::string("Cannot include ")+sub+": "+e.what());}compile(sub,body,depth+1);}
            else if(key=="INIT"){end();emit(ScriptInstruction::Init);}
            else if(key=="START"){end();emit(ScriptInstruction::Start);}
            else if(key=="STOP"){end();emit(ScriptInstruction::Stop);}
            else if(key=="STEP"){end();emit(ScriptInstruction::Step);}
            else if(key=="GO-TO"){ins.number=expectNumber("Time in ms");end();emit(ScriptInstruction::GoTo);}
            else if(key=="GO-FOR"){ins.number=expectNumber("Time in ms");end();emit(ScriptInstruction::GoFor);}
            else if(key=="GO"){ins.number=p.peek().kind==Token::Num?expectNumber("Number of cycles"):1;if(ins.number<1)fail(row,"GO n needs n >= 1");end();emit(ScriptInstruction::GoN);}
            else if(key=="GO-UNTIL"){ins.a=p.orExpr();if(p.word("TIMEOUT")){ins.number=expectNumber("Timeout in ms");ins.hasFrom=true;}end();emit(ScriptInstruction::GoUntil);}
            else if(key=="SAVE-IC"){ins.text=unescape(expectString("Snapshot name"));if(ins.text.find_first_of("\\/")!=std::string::npos)fail(row,"SAVE-IC saves at the top of the Snapshots folder; subfolders are not permitted");end();emit(ScriptInstruction::SaveIc);}
            else if(key=="LOAD-IC"){ins.text=unescape(expectString("Snapshot name"));end();emit(ScriptInstruction::LoadIc);}
            else if(key=="SIMTIME-RESET"){end();emit(ScriptInstruction::SimtimeReset);}
            else if(key=="OPEN-LOG"){ins.text=unescape(expectString("Log file"));end();emit(ScriptInstruction::OpenLog);}
            else if(key=="CLOSE-LOG"){end();emit(ScriptInstruction::CloseLog);}
            else if(key=="PRINT"){auto s=expectString("Signal");p.signal(s);ins.signals={s};end();emit(ScriptInstruction::Print);}
            else if(key=="PRINTF"){ins.text=expectString("Format string");while(p.op(",")){auto s=expectString("Signal");p.signal(s);ins.signals.push_back(s);}end();
                std::size_t specs=0;for(std::size_t k=0;k<ins.text.size();++k){if(ins.text[k]=='\\'&&k+1<ins.text.size()&&ins.text[k+1]=='%'){++k;continue;}if(ins.text[k]=='%')++specs;}
                if(specs!=ins.signals.size())fail(row,"PRINTF needs exactly one format specifier per signal");emit(ScriptInstruction::Printf);}
            else if(key=="PLOT"){auto s=expectString("Signal");p.signal(s);ins.signals={s};end();emit(ScriptInstruction::Plot);}
            else if(key=="PLOT-CYCLE"){ins.number=expectNumber("Cycle in ms");if(ins.number<=0)fail(row,"PLOT-CYCLE needs a positive time");end();emit(ScriptInstruction::PlotCycle);}
            else if(key=="OPEN-PLOT"){ins.text=unescape(expectString("Plot file"));end();emit(ScriptInstruction::OpenPlot);}
            else if(key=="CLOSE-PLOT"){end();emit(ScriptInstruction::ClosePlot);}
            else if(key=="FIX"||key=="UNFIX"){auto s=expectString("Signal");if(p.signal(s)->kind!=ScriptExpr::Signal)fail(row,"FIX takes a signal");ins.signals={s};end();emit(key=="FIX"?ScriptInstruction::Fix:ScriptInstruction::Unfix);}
            else if(key=="RAMP"){auto s=expectString("Signal");if(p.signal(s)->kind!=ScriptExpr::Signal)fail(row,"RAMP takes a signal");ins.signals={s};
                if(p.word("FROM")){ins.a=p.orExpr();ins.hasFrom=true;}if(!p.word("TO"))fail(row,"RAMP \"Signal\" [FROM start] TO end IN time");ins.b=p.orExpr();if(!p.word("IN"))fail(row,"IN time expected");ins.number=expectNumber("Time in ms");if(ins.number<0)fail(row,"Ramp time must not be negative");end();emit(ScriptInstruction::Ramp);}
            else if(key=="IF"){ins.a=p.orExpr();if(!p.word("THEN"))fail(row,"THEN expected");end();ifs.push_back({out.code.size(),false,0,row});emit(ScriptInstruction::If);}
            else if(key=="ELSE"){end();if(ifs.empty()||ifs.back().hasElse)fail(row,"ELSE without IF");ifs.back().hasElse=true;ifs.back().elseJump=out.code.size();emit(ScriptInstruction::Jump);out.code[ifs.back().at].target=int(out.code.size());}
            else if(key=="ENDIF"){end();if(ifs.empty())fail(row,"ENDIF without IF");auto o=ifs.back();ifs.pop_back();if(o.hasElse)out.code[o.elseJump].target=int(out.code.size());else out.code[o.at].target=int(out.code.size());}
            else if(key=="THEN"||key=="TIMEOUT")fail(row,key+" without its instruction");
            else fail(row,"Unknown instruction "+key);
        }
        if(!pending.empty())fail(pendingRow,"Incomplete instruction");
        if(comment)fail(row,"Comment not closed with */");
        if(!ifs.empty())fail(ifs.back().line,"IF without ENDIF");
        // BREAK leaves this script: jump past its last instruction (back to the calling script).
        for(auto k:breaks)out.code[k].target=int(out.code.size());
    }
};
}

std::pair<std::string,std::string> splitScriptSignal(const std::string& q){
    // the last slash that is not escaped separates source and signal
    std::size_t cut=std::string::npos;for(std::size_t i=0;i<q.size();++i){if(q[i]=='\\'){++i;continue;}if(q[i]=='/')cut=i;}
    auto clean=[](const std::string& s){std::string r;for(std::size_t i=0;i<s.size();++i){if(s[i]=='\\'&&i+1<s.size()&&(s[i+1]=='"'||s[i+1]=='/'||s[i+1]=='\\')){r+=s[++i];continue;}r+=s[i];}return r;};
    if(cut==std::string::npos)return {"",clean(q)};
    return {clean(q.substr(0,cut)),clean(q.substr(cut+1))};
}
CompiledScript compileScript(const std::string& name,const std::string& text,const std::function<std::string(const std::string&)>& include){
    Compiler c;c.include=include;c.out.name=name;c.compile(name,text,0);return std::move(c.out);
}
int scriptCycle(const std::string& text){std::istringstream in(text);std::string line;while(std::getline(in,line)){auto t=trim(line);if(upper(t).rfind("META_CYCLE",0)==0){auto eq=t.find('=');if(eq!=std::string::npos)try{int c=std::stoi(trim(t.substr(eq+1)));if(c>=1&&c<=8)return c;}catch(...){}}}return 2;}
bool scriptBlocksGui(const std::string& text){std::istringstream in(text);std::string line;while(std::getline(in,line)){auto t=trim(line);if(upper(t).rfind("META_BLOCKGUI",0)==0){auto eq=t.find('=');return eq!=std::string::npos&&upper(trim(t.substr(eq+1)))=="TRUE";}}return false;}
std::string setScriptMeta(const std::string& text,int cycle,bool blockGui){
    std::istringstream in(text);std::string line,body;while(std::getline(in,line)){if(upper(trim(line)).rfind("META_",0)==0)continue;body+=line+"\n";}
    return "META_BLOCKGUI = "+std::string(blockGui?"True":"False")+"\nMETA_CYCLE = "+std::to_string(cycle)+"\n"+body;
}

ScriptRun::ScriptRun(CompiledScript s):s_(std::move(s)){}
ScriptRun::~ScriptRun(){closeFiles();}
int ScriptRun::line()const{return pc_<s_.code.size()?s_.code[pc_].line:0;}
void ScriptRun::closeFiles(){if(plot_.is_open())plot_.close();plotOpen_=false;logOpen_=false;}
void ScriptRun::abort(const std::string& why){if(status_==Status::finished||status_==Status::failed)return;error_=why;status_=Status::failed;closeFiles();}
void ScriptRun::fail(const ScriptInstruction& in,const std::string& what){throw Error(what+", Script '"+in.script+"', Row "+std::to_string(in.line));}

double ScriptRun::eval(ScriptHost& host,const ScriptExpr& e){
    switch(e.kind){
    case ScriptExpr::Number:return e.value;
    case ScriptExpr::Signal:return host.get(e.source,e.name);
    case ScriptExpr::Variable:return e.name=="_ok"?ok_:result_;
    case ScriptExpr::System:{if(e.name=="_Time")return host.timeMs();const auto t=std::chrono::system_clock::now();const auto c=std::chrono::system_clock::to_time_t(t);std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm,&c);
#else
        localtime_r(&c,&tm);
#endif
        if(e.name=="_t_day")return tm.tm_mday;if(e.name=="_t_mon")return tm.tm_mon+1;if(e.name=="_t_year")return (tm.tm_year+1900)%100;if(e.name=="_t_hour")return tm.tm_hour;if(e.name=="_t_min")return tm.tm_min;if(e.name=="_t_sec")return tm.tm_sec;
        if(e.name=="_t_msec")return double(std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count()%1000);return 0;}
    case ScriptExpr::Not:return eval(host,*e.args[0])==0;
    case ScriptExpr::Neg:return -eval(host,*e.args[0]);
    case ScriptExpr::Range:{const double v=eval(host,*e.args[0]),set=eval(host,*e.args[1]),lo=eval(host,*e.args[2]),hi=e.args.size()>3?eval(host,*e.args[3]):lo;return v>=set-lo&&v<=set+hi;}
    case ScriptExpr::Binary:{const auto& o=e.op;
        if(o=="&&")return eval(host,*e.args[0])!=0&&eval(host,*e.args[1])!=0;
        if(o=="||")return eval(host,*e.args[0])!=0||eval(host,*e.args[1])!=0;
        const double a=eval(host,*e.args[0]),b=eval(host,*e.args[1]);
        if(o=="+")return a+b;if(o=="-")return a-b;if(o=="*")return a*b;if(o=="/"){if(b==0)throw Error("Division by zero");return a/b;}
        if(o=="<")return a<b;if(o=="<=")return a<=b;if(o==">")return a>b;if(o==">=")return a>=b;if(o=="==")return a==b;if(o=="!=")return a!=b;return 0;}
    }
    return 0;
}
std::string ScriptRun::format(ScriptHost& host,const ScriptInstruction& in){
    std::string out;std::size_t arg=0;const auto& f=in.text;
    for(std::size_t i=0;i<f.size();++i){
        if(f[i]=='\\'&&i+1<f.size()&&f[i+1]=='%'){out+='%';++i;continue;}
        if(f[i]!='%'){out+=f[i];continue;}
        std::size_t j=i+1;int decimals=6;if(j<f.size()&&f[j]=='.'){++j;decimals=0;while(j<f.size()&&std::isdigit(static_cast<unsigned char>(f[j])))decimals=decimals*10+(f[j++]-'0');}
        const char spec=j<f.size()?f[j]:'f';i=j;if(arg>=in.signals.size())break;const auto& sig=in.signals[arg++];
        if(sig=="_ProjectVersion"){out+=host.projectVersion();continue;}if(sig=="_SIMITVersion"){out+="HydraSIM";continue;}
        auto [source,name]=splitScriptSignal(sig);ScriptExpr e;
        if(source.empty()&&!name.empty()&&name[0]=='_'){e.kind=name=="_ok"||name=="_result"?ScriptExpr::Variable:ScriptExpr::System;e.name=name;}else{e.kind=ScriptExpr::Signal;e.source=source;e.name=name;}
        const double v=eval(host,e);
        if(spec=='b'){out+=v!=0?"True":"False";continue;}
        if(spec=='i'){out+=std::to_string(std::llround(v));continue;}
        if(spec=='s'){out+=number(v);continue;}
        std::ostringstream o;o.imbue(std::locale::classic());
        if(e.kind==ScriptExpr::System&&e.name.rfind("_t_",0)==0&&decimals==0)o<<std::setw(e.name=="_t_msec"?3:2)<<std::setfill('0')<<std::llround(v);
        else o<<std::fixed<<std::setprecision(decimals)<<v;
        out+=o.str();
    }
    return out;
}
void ScriptRun::updateRamps(ScriptHost& host){
    const double now=host.timeMs();
    for(auto it=ramps_.begin();it!=ramps_.end();){const double share=it->durationMs<=0?1:std::clamp((now-it->startMs)/it->durationMs,0.0,1.0);
        host.set(it->source,it->name,it->from+(it->to-it->from)*share);if(share>=1)it=ramps_.erase(it);else ++it;}
}
void ScriptRun::writePlot(ScriptHost& host,bool force){
    if(!plotOpen_)return;const double now=host.timeMs();if(!force&&now+1e-6<nextPlotMs_)return;
    std::ostringstream row;row.imbue(std::locale::classic());row<<number(std::round(now*1000)/1000);
    for(const auto& sig:plotSignals_){auto [a,b]=splitScriptSignal(sig);const double v=host.get(a,b);row<<'\t'<<(host.binary(a,b)?std::string(v!=0?"True":"False"):number(v));}
    plot_<<row.str()<<'\n';plot_.flush();nextPlotMs_=now+plotCycleMs_;
}

// Executes the instruction at pc_. Returns false when the script has to wait for a later cycle.
bool ScriptRun::exec(ScriptHost& host,double cycleMs){
    const auto& in=s_.code[pc_];
    auto sig=[&](std::size_t k){return splitScriptSignal(in.signals[k]);};
    switch(in.op){
    case ScriptInstruction::Jump:pc_=std::size_t(in.target);return true;
    case ScriptInstruction::If:pc_=eval(host,*in.a)!=0?pc_+1:std::size_t(in.target);return true;
    case ScriptInstruction::Quit:pc_=s_.code.size();ramps_.clear();return true;
    case ScriptInstruction::Dialog:host.stop();dialogText_=in.text;dialogMode_=in.mode;status_=Status::dialog;return false;
    case ScriptInstruction::Init:if(host.running())fail(in,"Wrong simulation state");host.init();break;
    case ScriptInstruction::Start:if(!host.running())host.start();break;
    case ScriptInstruction::Stop:if(host.running())host.stop();break;
    case ScriptInstruction::Step:if(host.running())fail(in,"Wrong simulation state");host.step();break;
    case ScriptInstruction::GoTo:if(host.timeMs()+1e-6>=in.number)break;if(!host.running())host.start();wait_=Wait::time;waitUntilMs_=in.number;++pc_;return false;
    case ScriptInstruction::GoFor:if(!host.running())host.start();wait_=Wait::time;waitUntilMs_=host.timeMs()+in.number;++pc_;return false;
    case ScriptInstruction::GoN:if(!host.running())host.start();wait_=Wait::ticks;waitTicks_=std::llround(in.number);++pc_;return false;
    case ScriptInstruction::GoUntil:if(eval(host,*in.a)!=0)break;if(!host.running())host.start();wait_=Wait::until;waitCond_=in.a;waitUntilMs_=in.hasFrom?host.timeMs()+in.number:-1;++pc_;return false;
    case ScriptInstruction::SaveIc:host.saveSnapshot(in.text);break;
    case ScriptInstruction::LoadIc:try{host.loadSnapshot(in.text);}catch(const std::exception&){fail(in,"Snapshot '"+in.text+"' cannot be loaded, the file might not exist");}if(host.running())host.stop();break;
    case ScriptInstruction::SimtimeReset:host.resetTime();nextPlotMs_=0;break;
    case ScriptInstruction::OpenLog:{if(logOpen_){std::ofstream(logPath_,std::ios::binary)<<log_;}logPath_=in.text;log_.clear();std::ofstream f(logPath_,std::ios::binary|std::ios::trunc);if(!f)fail(in,"Cannot open log file "+in.text);logOpen_=true;break;}
    case ScriptInstruction::CloseLog:if(logOpen_){std::ofstream f(logPath_,std::ios::binary|std::ios::trunc);f<<log_;logOpen_=false;log_.clear();}break;
    case ScriptInstruction::Print:if(logOpen_){auto [a,b]=sig(0);const double v=host.get(a,b);log_+=(host.binary(a,b)?std::string(v!=0?"True":"False"):number(v))+"\r\n";}else{auto [a,b]=sig(0);(void)host.get(a,b);}break;
    case ScriptInstruction::Printf:{const auto line=format(host,in);if(logOpen_)log_+=line+"\r\n";break;}
    case ScriptInstruction::Plot:if(plotOpen_)fail(in,"PLOT signals must be specified before OPEN-PLOT");{auto [a,b]=sig(0);(void)host.get(a,b);}plotSignals_.push_back(in.signals[0]);break;
    case ScriptInstruction::PlotCycle:if(plotOpen_)fail(in,"PLOT-CYCLE must be specified before OPEN-PLOT");plotCycleMs_=std::ceil(in.number/cycleMs-1e-9)*cycleMs;break;
    case ScriptInstruction::OpenPlot:{if(plot_.is_open())plot_.close();plot_.open(in.text,std::ios::binary|std::ios::trunc);if(!plot_)fail(in,"Cannot open plot file "+in.text);plotOpen_=true;if(plotCycleMs_<=0)plotCycleMs_=cycleMs;
        std::string head;for(std::size_t k=0;k<plotSignals_.size();++k)head+=(k?"\t":"")+plotSignals_[k];plot_<<head<<'\n';writePlot(host,true);break;}
    case ScriptInstruction::ClosePlot:if(plot_.is_open())plot_.close();plotOpen_=false;plotSignals_.clear();plotCycleMs_=0;break;
    case ScriptInstruction::Assign:{const double v=eval(host,*in.a);const auto& target=in.signals[0];if(target=="_ok"){ok_=v!=0;break;}if(target=="_result"){result_=v!=0;break;}auto [a,b]=sig(0);
        std::erase_if(ramps_,[&](const Ramp& r){return r.source==a&&r.name==b;});host.set(a,b,v);break;}
    case ScriptInstruction::Fix:{auto [a,b]=sig(0);host.fix(a,b,true);break;}
    case ScriptInstruction::Unfix:{auto [a,b]=sig(0);host.fix(a,b,false);break;}
    case ScriptInstruction::Ramp:{auto [a,b]=sig(0);const double from=in.hasFrom?eval(host,*in.a):host.get(a,b),to=eval(host,*in.b);std::erase_if(ramps_,[&](const Ramp& r){return r.source==a&&r.name==b;});
        host.set(a,b,from);ramps_.push_back({a,b,from,to,host.timeMs(),in.number});break;}
    case ScriptInstruction::Break:case ScriptInstruction::Return:pc_=s_.code.size();return true;
    }
    ++pc_;return true;
}
ScriptRun::Status ScriptRun::tick(ScriptHost& host,double cycleMs){
    if(status_==Status::finished||status_==Status::failed||status_==Status::dialog)return status_;
    try{
        updateRamps(host);writePlot(host,false);
        switch(wait_){
        case Wait::time:if(host.timeMs()+1e-6<waitUntilMs_)return status_=Status::waiting;break;
        case Wait::ticks:if(--waitTicks_>0)return status_=Status::waiting;break;
        case Wait::until:if(eval(host,*waitCond_)==0&&!(waitUntilMs_>=0&&host.timeMs()+1e-6>=waitUntilMs_))return status_=Status::waiting;break;
        case Wait::ramps:if(!ramps_.empty())return status_=Status::waiting;break;
        case Wait::none:break;}
        wait_=Wait::none;status_=Status::running;
        // A script without waits runs to its end in one cycle; a runaway loop cannot occur (no backward jumps).
        while(pc_<s_.code.size()){if(!exec(host,cycleMs))return status_==Status::dialog?status_:status_=Status::waiting;}
        if(!ramps_.empty()){wait_=Wait::ramps;return status_=Status::waiting;}
        if(logOpen_)logOpen_=false; // SIMIT: a log file not closed by CLOSE-LOG stays empty
        closeFiles();return status_=Status::finished;
    }catch(const std::exception& e){error_=e.what();host.message(error_);closeFiles();return status_=Status::failed;}
}
void ScriptRun::answer(ScriptHost& host,int button){
    if(status_!=Status::dialog)return;
    if(button<0){status_=Status::finished;closeFiles();host.message("Script canceled in the dialog; the simulation stays paused");return;}
    if(button==1||button==0){result_=button==1;if(button==0)ok_=false;if(logOpen_)log_+="DIALOG "+dialogText_+" "+(button==1?"True":"False")+"\r\n";}
    status_=Status::running;++pc_;host.start();
}
}
