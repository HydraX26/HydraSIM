// SIMIT behaviour syntax -> C++ (see SimitLang.hpp and the SIMIT manual, section 7.7).
#include "SimitLang.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <set>
#include <sstream>
namespace hydra {
namespace {
struct Tok { enum Kind { Id, Num, Str, Chr, Op, Comment, End } kind=End; std::string text, space; int line=1; };

std::vector<Tok> tokenize(const std::string& src,int firstLine){
    std::vector<Tok> out;std::size_t i=0;int line=firstLine;std::string space;
    static const char* ops[]={"<<=",">>=","++","--","<<",">>","<=",">=","==","!=","&&","||","+=","-=","*=","/=","%=","&=","^=","|=","::"};
    while(i<src.size()){
        const char c=src[i];
        if(std::isspace(static_cast<unsigned char>(c))){if(c=='\n')++line;space+=c;++i;continue;}
        Tok t;t.space=std::move(space);space.clear();t.line=line;
        if(c=='/'&&i+1<src.size()&&src[i+1]=='/'){auto e=src.find('\n',i);if(e==std::string::npos)e=src.size();t.kind=Tok::Comment;t.text=src.substr(i,e-i);i=e;}
        else if(c=='/'&&i+1<src.size()&&src[i+1]=='*'){auto e=src.find("*/",i+2);e=e==std::string::npos?src.size():e+2;t.kind=Tok::Comment;t.text=src.substr(i,e-i);line+=int(std::count(t.text.begin(),t.text.end(),'\n'));i=e;}
        else if(std::isalpha(static_cast<unsigned char>(c))||c=='_'){auto j=i;while(j<src.size()&&(std::isalnum(static_cast<unsigned char>(src[j]))||src[j]=='_'))++j;t.kind=Tok::Id;t.text=src.substr(i,j-i);i=j;}
        else if(std::isdigit(static_cast<unsigned char>(c))||(c=='.'&&i+1<src.size()&&std::isdigit(static_cast<unsigned char>(src[i+1])))){
            auto j=i;if(c=='0'&&j+1<src.size()&&(src[j+1]=='x'||src[j+1]=='X')){j+=2;while(j<src.size()&&std::isxdigit(static_cast<unsigned char>(src[j])))++j;}
            else{while(j<src.size()&&(std::isdigit(static_cast<unsigned char>(src[j]))||src[j]=='.'))++j;if(j<src.size()&&(src[j]=='e'||src[j]=='E')){++j;if(j<src.size()&&(src[j]=='+'||src[j]=='-'))++j;while(j<src.size()&&std::isdigit(static_cast<unsigned char>(src[j])))++j;}}
            t.kind=Tok::Num;t.text=src.substr(i,j-i);i=j;}
        else if(c=='"'||c=='\''){auto j=i+1;while(j<src.size()&&src[j]!=c&&src[j]!='\n'){if(src[j]=='\\')++j;++j;}t.kind=c=='"'?Tok::Str:Tok::Chr;t.text=src.substr(i,std::min(j+1,src.size())-i);i=std::min(j+1,src.size());}
        else{t.kind=Tok::Op;std::string m(1,c);for(const char* o:ops)if(src.compare(i,std::strlen(o),o)==0&&std::strlen(o)>m.size())m=o;t.text=m;i+=m.size();}
        out.push_back(std::move(t));
    }
    Tok end;end.kind=Tok::End;end.space=space;end.line=line;out.push_back(end);return out;
}
std::string upper(std::string s){for(auto& c:s)c=char(std::toupper(static_cast<unsigned char>(c)));return s;}
bool isType(const std::string& t){static const std::set<std::string> k{"binary","bool","analog","double","float","integer","long","byte","sbyte","short","ushort","int","uint","ulong","text","string","char"};return k.count(t)>0;}
std::string cppType(const std::string& t){
    static const std::map<std::string,std::string> m{{"binary","bool"},{"bool","bool"},{"analog","double"},{"double","double"},{"float","float"},{"integer","long long"},{"long","long long"},{"byte","std::uint8_t"},{"sbyte","std::int8_t"},
        {"short","std::int16_t"},{"ushort","std::uint16_t"},{"int","std::int32_t"},{"uint","std::uint32_t"},{"ulong","std::uint64_t"},{"text","simit::Text"},{"string","simit::Text"},{"char","char"}};
    auto it=m.find(t);return it==m.end()?t:it->second;}
bool assignOp(const std::string& t){return t=="="||t=="+="||t=="-="||t=="*="||t=="/="||t=="%="||t=="&="||t=="|="||t=="^="||t=="<<="||t==">>="||t=="++"||t=="--";}

enum class Role { none, input, output, param, state };
struct Name { Role role=Role::none; const Var* var=nullptr; };

struct Translator {
    const Definition& d;
    std::vector<SimitDiagnostic> errors;
    std::map<std::string,Name> names;                      // scalar names visible to the component code
    std::map<std::string,std::pair<Role,std::vector<const Var*>>> vectors; // X -> X1..Xn
    std::map<std::string,std::map<std::string,std::string>> complexMembers; // connector -> signal -> "in.C__S"/"out.C__S"
    std::map<std::string,int> continuous;                  // continuous state -> index
    std::set<std::string> functions;
    std::string section; bool init=false;

    explicit Translator(const Definition& def):d(def){
        auto add=[&](const std::vector<Var>& vs,Role r){for(const auto& v:vs){if(!v.member.empty()){complexMembers[v.member][v.name.substr(v.member.size()+2)]=std::string(r==Role::input?"in.":"out.")+v.name;continue;}if(v.complex)continue;names[v.name]={r,&v};}};
        add(d.inputs,Role::input);add(d.outputs,Role::output);add(d.params,Role::param);add(d.states,Role::state);
        for(const auto& [n,nm]:names){std::size_t e=n.size();while(e>0&&std::isdigit(static_cast<unsigned char>(n[e-1])))--e;if(e==n.size()||e==0)continue;const auto base=n.substr(0,e);if(names.count(base))continue;
            auto& vec=vectors[base];vec.first=nm.role;const std::size_t index=std::stoul(n.substr(e));if(vec.second.size()<index)vec.second.resize(index,nullptr);vec.second[index-1]=nm.var;}
        for(auto it=vectors.begin();it!=vectors.end();)it=std::any_of(it->second.second.begin(),it->second.second.end(),[](auto* v){return !v;})?vectors.erase(it):std::next(it);
        int k=0;for(const auto& v:d.states)if(v.continuous)continuous[v.name]=k++;
    }
    void error(int line,const std::string& m){errors.push_back({section,line,m});}
    int enumIndex(const std::string& type,const std::string& element,int line){
        for(const auto& [n,els]:d.enums)if(n==type){auto it=std::find(els.begin(),els.end(),element);if(it!=els.end())return int(it-els.begin());error(line,"'"+element+"' is not an element of "+type);return 0;}
        error(line,"Unknown enumeration type "+type);return 0;}
    static std::string cast(const Var* v,const std::string& expr){
        const auto& t=v->dtype;if(t=="binary"||(t.empty()&&v->min==0&&v->max==1&&v->choices.empty()&&false))return "("+expr+"!=0)";
        if(t=="integer"||t=="dimension"||t=="byte"||!v->choices.empty())return "static_cast<long long>("+expr+")";
        return expr;}

    // ---- mapping of one identifier at position i (returns the C++ text, advances i past consumed tokens) ----
    struct Mode { bool function=false, derivative=false; };
    std::string mapId(const std::vector<Tok>& t,std::size_t& i,const Mode& mode,std::set<std::string>* writes,std::set<std::string>* reads){
        const auto& tok=t[i];const std::string& id=tok.text;
        auto lvalue=[&](std::size_t j){std::size_t k=j+1;if(k<t.size()&&t[k].kind==Tok::Op&&t[k].text=="["){int depth=0;for(;k<t.size();++k){if(t[k].text=="[")++depth;else if(t[k].text=="]"&&--depth==0){++k;break;}}}
            return (k<t.size()&&t[k].kind==Tok::Op&&assignOp(t[k].text))||(j>0&&t[j-1].kind==Tok::Op&&(t[j-1].text=="++"||t[j-1].text=="--"));};
        // keywords and constants
        if(id=="TRUE"||id=="True"||id=="true")return "true";if(id=="FALSE"||id=="False"||id=="false")return "false";
        if(id=="AND")return "&&";if(id=="OR")return "||";if(id=="XOR")return "!=";if(id=="NOT")return "!";
        if(isType(id))return cppType(id);
        if(id=="Tools"&&i+2<t.size()&&t[i+1].text=="."){i+=2;return "simit::Tools::"+t[i].text;}
        if(id[0]=='_'){
            static const std::map<std::string,std::string> constants{{"_PI","simit::PI"},{"_E","simit::E"},{"_GRAVITY","simit::GRAVITY"},{"_ta","ctx.dt"},{"_TA","(ctx.dt*1e6)"},{"_Time","(ctx.time*1000.0)"},{"_NAME","simit::Text(ctx.object)"},{"_load","0.0"},{"_scriptmode","false"},
                {"_t_msec","simit::now().msec"},{"_t_sec","simit::now().sec"},{"_t_min","simit::now().min"},{"_t_hour","simit::now().hour"},{"_t_day","simit::now().day"},{"_t_mon","simit::now().mon"},{"_t_year","simit::now().year"}};
            if(auto c=constants.find(id);c!=constants.end())return c->second;
            if(i+1<t.size()&&t[i+1].text=="("){const auto f=id.substr(1);
                if(f=="message"||f=="printlog"||f=="resetSimTime"){++i;return "simit::"+f+(i+1<t.size()&&t[i+1].text==")"?"(ctx":"(ctx,");}
                if(f=="characteristic"){// _characteristic(P[ALL], x): the parameter itself
                    ++i;std::string r="simit::characteristic(";if(i+1<t.size()&&t[i+1].kind==Tok::Id){++i;auto n=names.find(t[i].text);r+=n!=names.end()&&n->second.role==Role::param?"par."+t[i].text:t[i].text;
                        if(i+3<t.size()&&t[i+1].text=="["&&upper(t[i+2].text)=="ALL"&&t[i+3].text=="]")i+=3;}return r;}
                static const std::set<std::string> known{"sqrt","abs","exp","pow","log","log10","ceil","floor","rand","sin","cos","tan","asin","acos","atan","atan2","sinh","cosh","tanh","min","max","trunc2byte","trunc2int","trunc2long","round2byte","round2int","round2long"};
                if(!known.count(f))error(tok.line,"Unknown system function "+id);return "simit::"+f;}
            error(tok.line,"Unknown system variable "+id);return id;}
        if(mode.function)return id; // functions see only their own arguments and locals
        // enumeration element without quotes (equation-oriented style): Type.Element
        if(i+2<t.size()&&t[i+1].text=="."&&t[i+2].kind==Tok::Id){
            if(std::any_of(d.enums.begin(),d.enums.end(),[&](auto& e){return e.first==id;})){const int v=enumIndex(id,t[i+2].text,tok.line);i+=2;return std::to_string(v);}
            if(auto c=complexMembers.find(id);c!=complexMembers.end()){auto m=c->second.find(t[i+2].text);if(m==c->second.end()){error(tok.line,t[i+2].text+" is not a signal of connector "+id);i+=2;return "0";}
                const bool w=lvalue(i+2);if(w&&m->second.rfind("in.",0)==0)error(tok.line,id+"."+t[i+2].text+" is an input signal and cannot be written");(w?writes:reads)->insert(m->second);i+=2;return m->second;}
        }
        // vectors X[i] for X1..Xn
        if(auto v=vectors.find(id);v!=vectors.end()&&i+1<t.size()&&t[i+1].text=="["){const bool w=lvalue(i);const auto role=v->second.first;
            std::string arr="_v_"+id;if(role==Role::state){if(w&&!init)error(tok.line,"Assign the new value @"+id+"[...]");arr=(w?"_vs_":"_vp_")+id;}if(role==Role::input&&w)error(tok.line,"Input "+id+" cannot be assigned");
            for(auto* var:v->second.second)(w?writes:reads)->insert((role==Role::input?"in.":role==Role::output?"out.":role==Role::param?"par.":"st.")+var->name);
            return arr; // followed by [index]; see vectorArrays()
        }
        auto n=names.find(id);if(n==names.end()){if(!(i+1<t.size()&&t[i+1].text=="(")&&!functions.count(id))(lvalue(i)?writes:reads)->insert("local:"+id);return id;} // a local variable or function
        const Var* var=n->second.var;const bool w=lvalue(i);std::string r;
        switch(n->second.role){
        case Role::input: if(w)error(tok.line,"Input "+id+" cannot be assigned");r="in."+id;break;
        case Role::output: r="out."+id;break;
        case Role::param: if(w)error(tok.line,"Parameter "+id+" cannot be assigned");r=var->dtype=="text"||var->dtype=="characteristic"?"par."+id:cast(var,"par."+id);break;
        case Role::state:
            if(var->continuous){if(mode.derivative)r="_y["+std::to_string(continuous.at(id))+"]";else if(init)r="st."+id;else{if(w)error(tok.line,"Assign the new value @"+id+" or the correction #"+id+", not "+id);r="prev."+id;}}
            else{if(init){r=w?"st."+id:cast(var,"st."+id);}else{if(w)error(tok.line,"Assign the new value @"+id+"; "+id+" is the value of the previous cycle");r=cast(var,"prev."+id);}}
            break;
        default:break;}
        if(n->second.role!=Role::none)(w?writes:reads)->insert(r.rfind("static_cast",0)==0||r[0]=='('?"par."+id:r);
        return r;
    }
    // @X, #X, $X
    std::string mapPrefixed(char prefix,const std::vector<Tok>& t,std::size_t& i,const Mode& mode,std::set<std::string>* writes,std::set<std::string>* reads){
        const auto& tok=t[i];if(i+1>=t.size()||t[i+1].kind!=Tok::Id){error(tok.line,std::string("A state name must follow ")+prefix);return "";}
        ++i;const auto id=t[i].text;auto n=names.find(id);
        const bool vec=vectors.count(id)&&vectors.at(id).first==Role::state;
        if(!vec&&(n==names.end()||n->second.role!=Role::state)){error(t[i].line,std::string(1,prefix)+id+": "+id+" is not a state");return id;}
        const Var* var=vec?vectors.at(id).second.front():n->second.var;
        std::size_t k=i+1;if(k<t.size()&&t[k].text=="["){int depth=0;for(;k<t.size();++k){if(t[k].text=="[")++depth;else if(t[k].text=="]"&&--depth==0){++k;break;}}}
        const bool w=k<t.size()&&t[k].kind==Tok::Op&&assignOp(t[k].text);
        if(vec){if(var->continuous){error(t[i].line,"Vectors of continuous states are not supported");return id;}
            for(auto* v:vectors.at(id).second)(w?writes:reads)->insert("st."+v->name);return w?"_vs_"+id:"_vp_"+id;}
        if(prefix=='@'){
            if(var->continuous&&!init){if(w){error(t[i].line,"@"+id+" is the integrated value; correct it with #"+id);}reads->insert("st."+id);return mode.derivative?"_y["+std::to_string(continuous.at(id))+"]":"_new["+std::to_string(continuous.at(id))+"]";}
            (w?writes:reads)->insert("st."+id);return w?"st."+id:cast(var,"st."+id);}
        if(prefix=='#'){if(!var->continuous&&!init){error(t[i].line,"#"+id+": corrections are for continuous states");}(w?writes:reads)->insert("st."+id);return "st."+id;}
        // $X: derivative
        if(!var->continuous){error(t[i].line,"$"+id+": "+id+" is not a continuous state");return id;}
        if(!mode.derivative)error(t[i].line,"$"+id+" may only be assigned in the cyclic calculation");
        writes->insert("$"+id);writes->insert("st."+id);return "_dy["+std::to_string(continuous.at(id))+"]";
    }

    // ---- statements ----
    // Emits tokens [b,e) as C++. Handles declarations, multi-output function calls, vector ranges and conditional expressions.
    std::string emit(const std::vector<Tok>& t,std::size_t b,std::size_t e,const Mode& mode,std::set<std::string>& writes,std::set<std::string>& reads,std::set<std::string>* locals=nullptr){
        std::string out;bool statementStart=true;std::vector<bool> parenControl;bool pendingControl=false;int caseLabel=0;
        for(std::size_t i=b;i<e;++i){
            const auto& tok=t[i];
            if(tok.kind==Tok::Comment){out+=tok.space+tok.text;continue;}
            if(statementStart&&tok.kind==Tok::Id&&isType(tok.text)&&i+1<e&&t[i+1].kind==Tok::Id){ // declaration
                out+=tok.space+cppType(tok.text);++i;std::size_t depth=0;bool initialized=false;
                for(;i<e;++i){const auto& x=t[i];
                    if(x.kind==Tok::Op&&(x.text=="("||x.text=="["||x.text=="{"))++depth;
                    if(x.kind==Tok::Op&&(x.text==")"||x.text=="]"||x.text=="}"))--depth;
                    if(depth==0&&x.kind==Tok::Op&&(x.text==","||x.text==";")){if(!initialized)out+="{}";initialized=false;out+=x.space+x.text;if(x.text==";")break;continue;}
                    if(depth==0&&x.kind==Tok::Op&&x.text=="=")initialized=true;
                    if(depth==0&&x.kind==Tok::Id&&locals&&(i==0||t[i-1].text!="="))locals->insert(x.text);
                    if(x.kind==Tok::Id){std::size_t j=i;out+=x.space+mapId(t,j,mode,&writes,&reads);i=j;}else if(x.kind==Tok::Str)out+=x.space+"simit::Text("+x.text+")";else out+=x.space+x.text;}
                statementStart=true;continue;}
            if(statementStart&&tok.kind==Tok::Op&&tok.text=="("){ // (y1, y2) = Function(x1, x2);
                std::size_t j=i+1;std::vector<std::size_t> targets;bool ok=true;while(j<e&&t[j].text!=")"){if(t[j].text==",")++j;else{targets.push_back(j);while(j<e&&t[j].text!=","&&t[j].text!=")")++j;}}
                if(j+3<e&&t[j+1].text=="="&&t[j+2].kind==Tok::Id&&t[j+3].text=="("&&functions.count(t[j+2].text)){
                    std::string call=tok.space+t[j+2].text+"(";bool first=true;
                    for(std::size_t k=0;k<targets.size();++k){const std::size_t end=k+1<targets.size()?targets[k+1]-1:j;call+=(first?"":", ")+trim(emitExpr(t,targets[k],end,mode,writes,reads,true));first=false;}
                    std::size_t a=j+4;int depth=1;std::size_t argStart=a;std::string args;while(a<e&&depth>0){if(t[a].text=="(")++depth;else if(t[a].text==")"){if(--depth==0)break;}++a;}
                    if(a>argStart)args=emitExpr(t,argStart,a,mode,writes,reads,false);call+=(first?"":", ")+trim(args)+(trim(args).empty()?"":", ")+"ctx)";
                    out+=call;i=a;statementStart=false;continue;}
                (void)ok;}
            if(statementStart&&(tok.kind==Tok::Id||(tok.kind==Tok::Op&&tok.text=="@"))){ // vector range: X[a TO b] = ..., X[i: a TO b], X[ALL]
                std::size_t j=i+(tok.text=="@"?1:0);
                if(j+1<e&&t[j].kind==Tok::Id&&t[j+1].text=="["){std::size_t k=j+2;std::vector<std::size_t> inner;int depth=1;while(k<e&&depth>0){if(t[k].text=="[")++depth;else if(t[k].text=="]"){if(--depth==0)break;}inner.push_back(k);++k;}
                    bool range=false;for(auto q:inner)if(upper(t[q].text)=="TO"||upper(t[q].text)=="ALL")range=true;
                    if(range){std::string index;std::size_t q=0;if(inner.size()>=2&&t[inner[0]].kind==Tok::Id&&t[inner[1]].text==":"){index=t[inner[0]].text;q=2;}
                        std::string from,to;auto vec=vectors.find(t[j].text);const std::size_t count=vec==vectors.end()?0:vec->second.second.size();
                        if(q<inner.size()&&upper(t[inner[q]].text)=="ALL"){from="0";to=std::to_string(count==0?0:count-1);}
                        else{std::size_t s=q;while(s<inner.size()&&upper(t[inner[s]].text)!="TO")++s;from=trim(emitExpr(t,inner[q],inner[s-1]+1,mode,writes,reads,false));to=s+1<inner.size()?trim(emitExpr(t,inner[s+1],inner.back()+1,mode,writes,reads,false)):"0";}
                        std::size_t end=k+1;int d2=0;while(end<e&&!(d2==0&&t[end].text==";")){if(t[end].text=="("||t[end].text=="["||t[end].text=="{")++d2;if(t[end].text==")"||t[end].text=="]"||t[end].text=="}")--d2;++end;}
                        std::vector<Tok> body;for(std::size_t z=i;z<=std::min(end,e-1);++z){if(z==j+2&&z<=k){body.push_back({Tok::Id,"vecIndex_",t[z].space,t[z].line});z=k-1;continue;}Tok c=t[z];if(!index.empty()&&c.kind==Tok::Id&&c.text==index)c.text="vecIndex_";body.push_back(c);}
                        // rebuild: LHS[_k] ... ;
                        std::vector<Tok> fixed;for(std::size_t z=0;z<body.size();++z){fixed.push_back(body[z]);}
                        out+=tok.space+"for(long long vecIndex_="+from+"; vecIndex_<="+to+"; ++vecIndex_){ "+trim(emit(fixed,0,fixed.size(),mode,writes,reads))+" }";
                        i=end;statementStart=true;continue;}}}
            if(statementStart&&tok.kind==Tok::Id&&(tok.text=="case"||tok.text=="default"))caseLabel=1;
            // ordinary token
            statementStart=false;
            if(tok.kind==Tok::Id){
                if(tok.text=="if"||tok.text=="for"||tok.text=="while"||tok.text=="switch")pendingControl=true;
                if(tok.text=="else"||tok.text=="do"){out+=tok.space+tok.text;statementStart=true;continue;}
                std::size_t j=i;out+=tok.space+mapId(t,j,mode,&writes,&reads);i=j;continue;}
            if(tok.kind==Tok::Chr){const auto inner=tok.text.substr(1,tok.text.size()>=2?tok.text.size()-2:0);const auto dot=inner.find('.');
                if(dot!=std::string::npos){out+=tok.space+std::to_string(enumIndex(inner.substr(0,dot),inner.substr(dot+1),tok.line));continue;}
                out+=tok.space+tok.text;continue;}
            if(tok.kind==Tok::Str){out+=tok.space+"simit::Text("+tok.text+")";continue;}
            if(tok.kind==Tok::Op){
                if(tok.text=="@"||tok.text=="#"||tok.text=="$"){std::size_t j=i;out+=tok.space+mapPrefixed(tok.text[0],t,j,mode,&writes,&reads);i=j;continue;}
                if(tok.text=="{"&&i>b&&t[i-1].text=="="){ // conditional assignment {c1: e1; c2: e2; ELSE e0}
                    std::size_t close=i;int depth=0;bool hasElse=false;for(;close<e;++close){if(t[close].text=="{")++depth;else if(t[close].text=="}"&&--depth==0)break;if(depth==1&&upper(t[close].text)=="ELSE")hasElse=true;}
                    if(hasElse){out+=tok.space+conditional(t,i+1,close,mode,writes,reads);i=close;continue;}}
                if(tok.text=="("){parenControl.push_back(pendingControl);pendingControl=false;}
                if(tok.text==")"){const bool control=!parenControl.empty()&&parenControl.back();if(!parenControl.empty())parenControl.pop_back();out+=tok.space+tok.text;if(control)statementStart=true;continue;}
                if(tok.text==":"&&caseLabel){caseLabel=0;out+=tok.space+tok.text;statementStart=true;continue;}
                if(tok.text==";"||tok.text=="{"||tok.text=="}")statementStart=true;
                out+=tok.space+tok.text;continue;}
            if(tok.kind==Tok::End){out+=tok.space;continue;}
            out+=tok.space+tok.text;
        }
        return out;
    }
    std::string emitExpr(const std::vector<Tok>& t,std::size_t b,std::size_t e,const Mode& mode,std::set<std::string>& writes,std::set<std::string>& reads,bool target){
        std::vector<Tok> part(t.begin()+long(b),t.begin()+long(e));
        if(target){Tok eq;eq.kind=Tok::Op;eq.text="=";part.push_back(eq);} // make the target look like an assignment for lvalue detection
        std::set<std::string> w,r;auto s=emitTokens(part,mode,w,r);
        if(target){if(!s.empty()&&s.back()=='=')s.pop_back();writes.insert(w.begin(),w.end());}else{reads.insert(r.begin(),r.end());writes.insert(w.begin(),w.end());}
        reads.insert(r.begin(),r.end());return s;}
    std::string emitTokens(const std::vector<Tok>& part,const Mode& mode,std::set<std::string>& w,std::set<std::string>& r){
        std::string s;for(std::size_t i=0;i<part.size();++i){const auto& x=part[i];
            if(x.kind==Tok::Id){std::size_t j=i;s+=x.space+mapId(part,j,mode,&w,&r);i=j;}
            else if(x.kind==Tok::Op&&(x.text=="@"||x.text=="#"||x.text=="$")){std::size_t j=i;s+=x.space+mapPrefixed(x.text[0],part,j,mode,&w,&r);i=j;}
            else if(x.kind==Tok::Str)s+=x.space+"simit::Text("+x.text+")";
            else if(x.kind==Tok::Chr){const auto inner=x.text.substr(1,x.text.size()>=2?x.text.size()-2:0);const auto dot=inner.find('.');s+=x.space+(dot!=std::string::npos?std::to_string(enumIndex(inner.substr(0,dot),inner.substr(dot+1),x.line)):x.text);}
            else s+=x.space+x.text;}
        return s;}
    std::string conditional(const std::vector<Tok>& t,std::size_t b,std::size_t e,const Mode& mode,std::set<std::string>& writes,std::set<std::string>& reads){
        // split on ';' at depth 0; each part "cond : expr" or "ELSE expr"; '=' in a condition is a comparison
        std::vector<std::pair<std::size_t,std::size_t>> parts;std::size_t start=b;int depth=0;for(std::size_t i=b;i<e;++i){if(t[i].text=="("||t[i].text=="{"||t[i].text=="[")++depth;if(t[i].text==")"||t[i].text=="}"||t[i].text=="]")--depth;if(depth==0&&t[i].text==";"){parts.push_back({start,i});start=i+1;}}
        if(start<e)parts.push_back({start,e});
        std::string result,closing;
        for(auto [pb,pe]:parts){std::size_t i=pb;while(i<pe&&t[i].kind==Tok::Comment)++i;if(i>=pe)continue;
            if(upper(t[i].text)=="ELSE"){result+=" ("+trim(emitExpr(t,i+1,pe,mode,writes,reads,false))+")";break;}
            std::size_t colon=i;int d2=0;for(;colon<pe;++colon){if(t[colon].text=="("||t[colon].text=="[")++d2;if(t[colon].text==")"||t[colon].text=="]")--d2;if(d2==0&&t[colon].text==":")break;}
            std::vector<Tok> cond(t.begin()+long(i),t.begin()+long(colon));for(auto& c:cond)if(c.kind==Tok::Op&&c.text=="=")c.text="==";
            std::set<std::string> w,r;auto c=emitTokens(cond,mode,w,r);reads.insert(r.begin(),r.end());
            result+=" (("+trim(c)+") ? ("+trim(emitExpr(t,colon+1,pe,mode,writes,reads,false))+") :";closing+=")";}
        return result+closing;}
    static std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==std::string::npos)return "";auto b=s.find_last_not_of(" \t\r\n");return s.substr(a,b-a+1);}

    // ---- sections ----
    struct Unit { std::size_t b,e; bool block=false, decl=false, derivative=false; int line=1; std::string code; std::set<std::string> writes,reads; };
    std::vector<Unit> units(const std::vector<Tok>& t,bool allowFunctions,std::string* functionsOut){
        std::vector<Unit> r;std::size_t i=0;
        auto skipComments=[&](std::size_t& k){while(k<t.size()&&t[k].kind==Tok::Comment)++k;};
        while(i<t.size()&&t[i].kind!=Tok::End){
            std::size_t start=i;skipComments(i);if(i>=t.size()||t[i].kind==Tok::End)break;
            const auto key=upper(t[i].text);
            if(t[i].kind==Tok::Id&&key=="FUNCTION"){
                if(!allowFunctions){error(t[i].line,"Functions belong on the Functions page");}
                std::size_t j=i;while(j<t.size()&&!(t[j].kind==Tok::Id&&upper(t[j].text)=="END_FUNCTION")&&t[j].kind!=Tok::End)++j;
                if(t[j].kind==Tok::End){error(t[i].line,"FUNCTION without END_FUNCTION");break;}
                if(functionsOut)*functionsOut+=function(t,i,j);i=j+1;continue;}
            if(t[i].kind==Tok::Id&&key=="BLOCK"){std::size_t j=i+1;while(j<t.size()&&!(t[j].kind==Tok::Id&&upper(t[j].text)=="END_BLOCK")&&t[j].kind!=Tok::End){if(t[j].kind==Tok::Id&&upper(t[j].text)=="BLOCK"){error(t[j].line,"Blocks cannot be nested");}++j;}
                if(t[j].kind==Tok::End){error(t[i].line,"BLOCK without END_BLOCK");break;}
                Unit u;u.b=i+1;u.e=j;u.block=true;u.line=t[i].line;for(std::size_t k=u.b;k<u.e;++k)if(t[k].kind==Tok::Op&&t[k].text=="$")u.derivative=true;r.push_back(u);i=j+1;continue;}
            if(t[i].kind==Tok::Id&&(key=="END_BLOCK"||key=="END_FUNCTION")){error(t[i].line,t[i].text+" without a matching start");++i;continue;}
            // top-level statement or declaration: up to ';' at depth 0 (an if/else, loop or switch ends with its block)
            std::size_t j=i;int depth=0;bool sawBrace=false;
            for(;j<t.size()&&t[j].kind!=Tok::End;++j){const auto& x=t[j];if(x.text=="("||x.text=="["||x.text=="{"){++depth;if(x.text=="{")sawBrace=true;}else if(x.text==")"||x.text=="]"||x.text=="}"){--depth;if(depth==0&&x.text=="}"&&sawBrace&&t[i].kind==Tok::Id&&(t[i].text=="if"||t[i].text=="for"||t[i].text=="while"||t[i].text=="switch")){std::size_t k=j+1;skipComments(k);if(k<t.size()&&t[k].text=="else")continue;break;}}else if(depth==0&&x.text==";"){std::size_t k=j+1;skipComments(k);if(t[i].text=="if"&&k<t.size()&&t[k].text=="else")continue;break;}}
            Unit u;u.b=start;u.e=std::min(j+1,t.size()-1);u.decl=t[i].kind==Tok::Id&&isType(t[i].text);u.line=t[start].line;for(std::size_t k=u.b;k<u.e;++k)if(t[k].kind==Tok::Op&&t[k].text=="$")u.derivative=true;r.push_back(u);i=u.e;
        }
        return r;
    }
    std::string function(const std::vector<Tok>& t,std::size_t b,std::size_t e){
        // FUNCTION Name (type out, ...) : (type in, ...)  body  END_FUNCTION
        std::size_t i=b+1;while(i<e&&t[i].kind==Tok::Comment)++i;if(i>=e||t[i].kind!=Tok::Id){error(t[b].line,"FUNCTION needs a name");return "";}
        const auto name=t[i].text;functions.insert(name);++i;
        auto params=[&](std::size_t& k,bool outputs){std::string r;if(k>=e||t[k].text!="("){error(t[b].line,"FUNCTION "+name+": parameter list expected");return r;}++k;bool first=true;
            while(k<e&&t[k].text!=")"){if(t[k].text==","){++k;continue;}if(t[k].kind!=Tok::Id||!isType(t[k].text)||k+1>=e||t[k+1].kind!=Tok::Id){error(t[k].line,"FUNCTION "+name+": 'type name' expected");++k;continue;}
                if(t[k].text=="text"||t[k].text=="string")error(t[k].line,"Function arguments are binary, integer or analog");
                r+=(first?"":", ")+cppType(t[k].text)+(outputs?"& ":" ")+t[k+1].text;first=false;k+=2;}
            ++k;return r;};
        auto outs=params(i,true);while(i<e&&t[i].kind==Tok::Comment)++i;if(i<e&&t[i].text==":")++i;else error(t[b].line,"FUNCTION "+name+": ':' between outputs and inputs expected");
        auto ins=params(i,false);
        std::set<std::string> w,r;Mode m;m.function=true;
        std::ostringstream s;s<<"#line "<<t[b].line<<" \"Functions\"\ninline void "<<name<<"("<<outs<<(outs.empty()?"":", ")<<ins<<(ins.empty()?"":", ")<<"const hydra::Context& ctx) { (void)ctx;\n"<<emit(t,i,e,m,w,r)<<"\n}\n";
        return s.str();}
    // Orders units so that a unit writing a value runs before units reading it (SIMIT block ordering).
    static std::vector<std::size_t> order(const std::vector<Unit>& us){
        std::vector<std::size_t> idx;for(std::size_t i=0;i<us.size();++i)idx.push_back(i);
        std::vector<std::size_t> out;std::vector<bool> done(us.size());
        while(out.size()<us.size()){bool progress=false;
            for(auto i:idx){if(done[i])continue;bool ready=true;for(auto j:idx)if(!done[j]&&j!=i){for(const auto& w:us[j].writes)if(us[i].reads.count(w)&&!us[i].writes.count(w)){ready=false;break;}if(!ready)break;}
                if(ready){done[i]=true;out.push_back(i);progress=true;break;}}
            if(!progress)for(auto i:idx)if(!done[i]){done[i]=true;out.push_back(i);break;}}
        return out;}
    // "Y = F(x);" with a user function F becomes "(Y) = F(x);", the multi-output call form.
    std::vector<Tok> wrapCalls(std::vector<Tok> t){
        for(std::size_t i=0;i<t.size();++i){
            if(t[i].kind!=Tok::Op||t[i].text!="="||i==0||i+2>=t.size()||t[i+1].kind!=Tok::Id||!functions.count(t[i+1].text)||t[i+2].text!="(")continue;
            std::size_t b=i;while(b>0&&t[b-1].kind!=Tok::Comment&&!(t[b-1].kind==Tok::Op&&(t[b-1].text==";"||t[b-1].text=="{"||t[b-1].text=="}"||t[b-1].text==")"))&&!(t[b-1].kind==Tok::Id&&(upper(t[b-1].text)=="BLOCK"||t[b-1].text=="else")))--b;
            if(b==i)continue;if(t[b].text=="(")continue;
            Tok open;open.kind=Tok::Op;open.text="(";open.space=t[b].space;open.line=t[b].line;t[b].space.clear();Tok close;close.kind=Tok::Op;close.text=")";close.line=t[i].line;
            t.insert(t.begin()+long(i),close);t.insert(t.begin()+long(b),open);i+=2;}
        return t;}
    std::string body(const std::string& text,int firstLine,bool cyclic,std::string& functionsOut){
        section=cyclic?"Cyclic calculation":"Initialization";init=!cyclic;
        auto t=wrapCalls(tokenize(text,firstLine));auto us=units(t,false,&functionsOut);
        std::set<std::string> locals;
        for(auto& u:us){Mode m;m.derivative=cyclic&&u.derivative;std::set<std::string> w,r;
            if(u.derivative&&!cyclic)error(u.line,"Differential equations belong in the cyclic calculation");
            u.code=u.block?"{"+emit(t,u.b,u.e,m,u.writes,u.reads)+"\n}":emit(t,u.b,u.e,m,u.writes,u.reads,u.decl?&locals:nullptr);}
        std::ostringstream s;
        auto lineOf=[&](const Unit& u){return "#line "+std::to_string(u.line)+" \""+section+"\"\n"+trim(u.code)+"\n";};
        // declarations first; then all statements and blocks in dependency order. Blocks holding
        // differential equations run together inside one integration step where the first of them falls.
        for(auto& u:us)if(u.decl)s<<lineOf(u);
        std::vector<Unit> rest;for(auto& u:us)if(!u.decl)rest.push_back(u);
        bool integrated=false;
        for(auto i:order(rest)){const auto& u=rest[i];
            if(!(cyclic&&u.derivative&&!continuous.empty())){s<<lineOf(u);continue;}
            if(integrated)continue;integrated=true;
            const auto k=std::to_string(continuous.size());
            s<<"std::array<double,"<<k<<"> _y0{";for(const auto& v:d.states)if(v.continuous)s<<"prev."<<v.name<<",";s<<"}, _new{};\n";
            s<<"simit::integrate<"<<k<<">([&](const double* _y,double* _dy){ (void)_y;\n";for(auto j:order(rest))if(rest[j].derivative)s<<lineOf(rest[j]);s<<"},_y0,ctx.dt,_new);\n";
            for(const auto& v:d.states)if(v.continuous)s<<"st."<<v.name<<"=_new["<<continuous.at(v.name)<<"];\n";}
        if(cyclic&&!continuous.empty()&&!integrated){s<<"std::array<double,"<<continuous.size()<<"> _new{";for(const auto& v:d.states)if(v.continuous)s<<"prev."<<v.name<<",";s<<"};\n";}
        return s.str();}
    std::string vectorArrays(bool cyclic){
        std::ostringstream s;
        for(const auto& [base,vec]:vectors){const auto role=vec.first;std::string list;
            auto join=[&](const std::string& prefix){std::string l;for(auto* v:vec.second)l+=(l.empty()?"":",")+std::string("&")+prefix+v->name;return l;};
            const auto count=std::to_string(vec.second.size());const auto& first=vec.second[0]->name;
            auto declare=[&](const std::string& name,const std::string& prefix){s<<"const simit::Vec<std::remove_reference_t<decltype(("<<prefix<<first<<"))>,"<<count<<"> "<<name<<"{{"<<join(prefix)<<"}}; (void)"<<name<<";\n";};
            if(role==Role::state){declare("_vs_"+base,"st.");declare("_vp_"+base,cyclic?"prev.":"st.");}
            else declare("_v_"+base,role==Role::input?"in.":role==Role::output?"out.":"par.");}
        return s.str();}
};
}

SimitSections splitSimitSections(const std::string& source){
    SimitSections r;if(source.find("//#section ")==std::string::npos){r.cyclic=source;return r;}
    auto take=[&](const char* name)->std::string{const auto mark=source.find(std::string("//#section ")+name);if(mark==std::string::npos)return {};auto a=source.find('\n',mark);a=a==std::string::npos?source.size():a+1;auto b=source.find("//#section ",a);auto end=source.find("//#end",a);if(b==std::string::npos||(end!=std::string::npos&&end<b))b=end;if(b==std::string::npos)b=source.size();return source.substr(a,b-a);};
    r.functions=take("Functions");r.initialization=take("Initialization");r.cyclic=take("Cyclic calculation");return r;
}
std::string joinSimitSections(const SimitSections& s){
    auto nl=[](std::string t){if(!t.empty()&&t.back()!='\n')t+='\n';return t;};
    return "//#section Functions\n"+nl(s.functions)+"//#section Initialization\n"+nl(s.initialization)+"//#section Cyclic calculation\n"+nl(s.cyclic)+"//#end\n";
}
SimitTranslation translateSimit(const Definition& d,const std::string& source){
    Translator tr(d);const auto sec=splitSimitSections(source);
    std::string functions;
    {tr.section="Functions";auto t=tokenize(sec.functions,1);auto us=tr.units(t,true,&functions);
     for(auto& u:us){bool onlyComments=true;for(std::size_t k=u.b;k<u.e;++k)if(t[k].kind!=Tok::Comment&&t[k].kind!=Tok::End)onlyComments=false;if(!onlyComments)tr.error(u.line,"Only FUNCTION ... END_FUNCTION definitions belong on the Functions page");}}
    // Functions must be known before the other sections are translated.
    std::string ignored;const auto initCode=tr.body(sec.initialization,1,false,ignored);const auto cycCode=tr.body(sec.cyclic,1,true,ignored);
    std::ostringstream s;
    s<<"#pragma once\n// Generated by HydraSIM from the SIMIT behaviour description of "<<d.name<<". Edit the .simit source, not this file.\n#include \"SimitRuntime.hpp\"\nnamespace component_"<<d.name<<" {\n";
    s<<functions;
    s<<"inline void initialize(Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {\n(void)in;(void)out;(void)par;(void)ctx;const State prev=st;(void)prev;\n"<<tr.vectorArrays(false)<<initCode<<"\n#line 1 \"HydraSIM\"\n}\n";
    s<<"inline void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {\n(void)in;(void)out;(void)par;(void)ctx;const State prev=st;(void)prev;\n"<<tr.vectorArrays(true)<<cycCode<<"\n#line 1 \"HydraSIM\"\n}\n}\n";
    return {s.str(),tr.errors};
}
std::string behaviourHeader(const Definition& d,const std::string& source){
    if(d.language!="simit")return source;
    auto r=translateSimit(d,source);
    if(!r.errors.empty()){std::string m="SIMIT behaviour of "+d.name+":";for(const auto& e:r.errors)m+="\n"+e.section+"("+std::to_string(e.line)+"): "+e.message;throw Error(m);}
    return r.cpp;
}
std::vector<SimitSignal> simitSignals(const Definition& d){
    std::vector<SimitSignal> r;auto type=[](const Var& v){if(!v.dtype.empty())return v.dtype;if(!v.accepts.empty()){const auto& a=v.accepts[0];return std::string(a=="bool"?"binary":a=="int32"?"integer":a=="word"||a=="dword"?a:"analog");}return std::string("analog");};
    for(const auto& v:d.inputs){if(v.complex)continue;r.push_back({v.member.empty()?v.name:v.member+"."+v.name.substr(v.member.size()+2),"Input",type(v)});}
    for(const auto& v:d.outputs){if(v.complex)continue;r.push_back({v.member.empty()?v.name:v.member+"."+v.name.substr(v.member.size()+2),"Output",type(v)});}
    for(const auto& v:d.params)r.push_back({v.name,"Parameter",v.dtype.empty()?(v.choices.empty()?"analog":"enumeration"):v.dtype});
    for(const auto& v:d.states)r.push_back({v.name,v.continuous?"State (continuous)":"State",v.dtype.empty()?"analog":v.dtype});
    std::sort(r.begin(),r.end(),[](auto& a,auto& b){return a.name<b.name;});
    return r;
}
}
