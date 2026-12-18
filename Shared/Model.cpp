#include "Model.hpp"
#include "HydraABI.hpp"
#include <fstream>
#include <iterator>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <set>
#include <numeric>
#include <tuple>
#include <cmath>
#include <cctype>
#include <locale>
#include <limits>
#include <charconv>
namespace hydra {
std::string read(const fs::path& p){ std::ifstream f(p,std::ios::binary); if(!f) throw Error("Cannot read "+p.string()); return {std::istreambuf_iterator<char>(f),{}}; }
void write(const fs::path& p,const std::string& s){ if(!p.parent_path().empty()) fs::create_directories(p.parent_path()); std::ofstream f(p,std::ios::binary|std::ios::trunc); if(!f||!(f<<s)) throw Error("Cannot write "+p.string()); }
static bool ident(const std::string& s){ static const std::set<std::string> kw={"alignas","alignof","and","asm","auto","bool","break","case","catch","char","class","const","constexpr","continue","default","delete","do","double","else","enum","explicit","export","extern","false","float","for","friend","goto","if","inline","int","long","namespace","new","noexcept","not","nullptr","operator","or","private","protected","public","register","return","short","signed","sizeof","static","struct","switch","template","this","throw","true","try","typedef","typename","union","unsigned","using","virtual","void","volatile","while","concept","requires","co_await","co_return","co_yield"}; return !s.empty()&&std::isalpha((unsigned char)s[0])&&std::all_of(s.begin(),s.end(),[](unsigned char c){return c<128&&(std::isalnum(c)||c=='_');})&&!kw.count(s); }
static void req(bool v,const std::string& e){if(!v)throw Error(e);}
static void end(std::istringstream& s){std::string t; req(!(s>>t),"Unexpected token: "+t);}
static bool good(double d){return std::isfinite(d);}
static const Var* findVar(const std::vector<Var>& v,const std::string& n){for(auto& x:v)if(x.name==n)return &x;return nullptr;}
static Var* findVarM(std::vector<Var>& v,const std::string& n){for(auto& x:v)if(x.name==n)return &x;return nullptr;}
bool validParameter(const Var& v,double value){return good(value)&&value>=v.min&&value<=v.max&&(v.choices.empty()||(value>=0&&value<static_cast<double>(v.choices.size())&&std::floor(value)==value));}
std::string registerName(RegisterType t){switch(t){case RegisterType::real32:return "real32";case RegisterType::uint16:return "uint16";case RegisterType::int16:return "int16";case RegisterType::boolean:return "bool";case RegisterType::int32:return "int32";case RegisterType::uint32:return "uint32";}throw Error("Unknown register type");}
RegisterType parseRegisterType(const std::string& s){for(auto t:{RegisterType::real32,RegisterType::uint16,RegisterType::int16,RegisterType::boolean,RegisterType::int32,RegisterType::uint32})if(registerName(t)==s)return t;throw Error("Unknown register type: "+s);}
bool registerValueValid(RegisterType t,double v){if(!std::isfinite(v))return false;if(t==RegisterType::real32)return std::abs(v)<=std::numeric_limits<float>::max();if(std::floor(v)!=v)return false;if(t==RegisterType::int16)return v>=-32768&&v<=32767;if(t==RegisterType::boolean)return v==0||v==1;if(t==RegisterType::int32)return v>=-2147483648.0&&v<=2147483647.0;if(t==RegisterType::uint32)return v>=0&&v<=4294967295.0;return t==RegisterType::uint16&&v>=0&&v<=65535;}
bool parsePlcAddress(const std::string& text,PlcAddress& out){
    std::string a;for(char c:text)if(c!=' '&&c!='%')a+=char(std::toupper(static_cast<unsigned char>(c)));
    static const struct { const char* prefix; char area; int width; } forms[]={
        {"PEW",'I',16},{"PED",'I',32},{"PEB",'I',8},{"PAW",'Q',16},{"PAD",'Q',32},{"PAB",'Q',8},
        {"PIW",'I',16},{"PID",'I',32},{"PIB",'I',8},{"PQW",'Q',16},{"PQD",'Q',32},{"PQB",'Q',8},
        {"EW",'I',16},{"ED",'I',32},{"EB",'I',8},{"AW",'Q',16},{"AD",'Q',32},{"AB",'Q',8},
        {"IW",'I',16},{"ID",'I',32},{"IB",'I',8},{"QW",'Q',16},{"QD",'Q',32},{"QB",'Q',8},
        {"MW",'M',16},{"MD",'M',32},{"MB",'M',8},{"E",'I',1},{"A",'Q',1},{"I",'I',1},{"Q",'Q',1},{"M",'M',1}};
    for(const auto& f:forms){
        const std::string prefix=f.prefix;if(a.rfind(prefix,0)!=0)continue;
        std::size_t i=prefix.size();long byte=0;const auto start=i;
        while(i<a.size()&&a[i]>='0'&&a[i]<='9'&&byte<=65535)byte=byte*10+(a[i++]-'0');
        if(i==start||byte>65535)continue;
        long bit=0;
        if(f.width==1){if(i+2!=a.size()||a[i]!='.'||a[i+1]<'0'||a[i+1]>'7')return false;bit=a[i+1]-'0';}
        else if(i!=a.size())return false;
        out={f.area,byte*8+bit,f.width};return true;
    }
    return false;
}
std::string exportTagCsv(const std::vector<PlcTag>& tags){std::ostringstream s;s<<"Symbol,Direction,Type,Address,Object,Field,Role\r\n";for(auto& t:tags){auto& m=t.mapping;s<<t.symbol<<','<<(m.direction==Direction::command?"command":"feedback")<<','<<registerName(m.type)<<','<<m.address<<','<<m.object<<','<<m.name<<','<<m.role<<"\r\n";}return s.str();}
std::vector<PlcTag> importTagCsv(const std::string& data){std::istringstream s(data);std::string line;std::vector<PlcTag> result;auto trim=[](std::string& x){if(!x.empty()&&x.back()=='\r')x.pop_back();};if(!std::getline(s,line))throw Error("Empty tag CSV");trim(line);if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);req(line=="Symbol,Direction,Type,Address,Object,Field,Role","Invalid Hydra tag CSV header");unsigned row=1;while(std::getline(s,line)){++row;trim(line);if(line.empty())continue;std::vector<std::string> a;size_t start=0;for(size_t i=0;i<=line.size();++i)if(i==line.size()||line[i]==','){a.push_back(line.substr(start,i-start));start=i+1;}req(a.size()==7&&result.size()<256,"Invalid CSV row "+std::to_string(row));auto integer=[&](const std::string& x){unsigned n=0;auto r=std::from_chars(x.data(),x.data()+x.size(),n);req(r.ec==std::errc{}&&r.ptr==x.data()+x.size(),"Invalid integer in CSV row "+std::to_string(row));return n;};req(ident(a[0])&&(a[1]=="command"||a[1]=="feedback")&&((ident(a[4])&&ident(a[5]))||(a[4]=="-"&&a[5]=="-")),"Invalid tag CSV row "+std::to_string(row));result.push_back({a[0],{a[4],a[5],a[1]=="command"?Direction::command:Direction::feedback,parseRegisterType(a[2]),integer(a[3]),integer(a[6])}});}return result;}
static bool choiceLabel(const std::string& l){if(l.empty()||l.size()>32)return false;for(unsigned char c:l)if(c<=32||c=='"'||c=='#'||c=='\\'||c==127)return false;return true;}
// Each connector of a complex connection type gets one member Var per signal (Connector__Signal).
// On an OUT connector forward signals are outputs and backward signals inputs; on an IN connector the reverse.
// Members never get chart pins: a link between two complex connectors is expanded into member links by plan().
static void expandComplexConnectors(Definition& d){
    for(const bool out:{false,true}){std::vector<Var> added;
        for(const auto& c:out?d.outputs:d.inputs){if(!c.complex)continue;auto t=std::find_if(d.connectionTypes.begin(),d.connectionTypes.end(),[&](auto& x){return x.name==c.ctype;});if(t==d.connectionTypes.end())continue;
            for(const auto& sig:t->signals){Var m;m.name=c.name+"__"+sig.name;m.member=c.name;m.dtype=sig.type;if(sig.type=="binary")m.accepts={"bool"};else if(sig.type=="integer")m.accepts={"int32"};
                const bool asOutput=out!=sig.backward;req(!findVar(d.inputs,m.name)&&!findVar(d.outputs,m.name),"Duplicate connector "+m.name);m.secondary=asOutput;added.push_back(m);d.quiet.push_back(m.name);}}
        for(auto& m:added){const bool asOutput=m.secondary;m.secondary=false;(asOutput?d.outputs:d.inputs).push_back(m);}}
}
Definition parseDefinition(const std::string& text,const fs::path& dir){
    Definition d; d.directory=dir; std::istringstream lines(text); std::string line; int ln=0; std::set<std::string> keys;
    while(std::getline(lines,line)){++ln; std::istringstream first(line);std::string directive;if(!(first>>directive))continue;if(directive!="visual"&&directive!="description"&&directive!="unit"&&directive!="comment"&&directive!="changes"&&directive!="doc"&&directive!="textdefault"&&directive!="conntype"){if(auto i=line.find('#');i!=std::string::npos)line.resize(i);} std::istringstream s(line);s.imbue(std::locale::classic());std::string k;if(!(s>>k))continue;
        try{
            if(k=="name"||k=="kind"||k=="version"||k=="source"){req(keys.insert(k).second,"Duplicate "+k);std::string v;req(bool(s>>v),"Missing value");if(k=="name")d.name=v;else if(k=="kind")d.kind=v;else if(k=="version")d.version=v;else d.source=v;}
            else if(k=="port_model"){std::string mode;req(keys.insert(k).second&&bool(s>>mode)&&(mode=="shared"||mode=="separate"),"port_model shared or separate");d.separatePorts=mode=="separate";}
            else if(k=="rate"){req(keys.insert(k).second&&bool(s>>d.rate)&&d.rate>=1&&d.rate<=1000,"rate 1..1000");}
            else if(k=="dim"){std::string n;Dimension x;req(bool(s>>n>>x.def>>x.min>>x.max),"dim <in|out> default min max");req(n=="in"||n=="out","Invalid dimension");req(keys.insert(n).second,"Duplicate dimension");req(x.min>=0&&x.min<=x.def&&x.def<=x.max&&x.max<=64,"Dimension range 0..64");(n=="in"?d.in:d.out)=x;}
            else if(k=="variadic"){std::string side,base;Dimension x;double value=0;req(bool(s>>side>>base>>x.def>>x.min>>x.max)&&(side=="input"||side=="output")&&ident(base),"variadic input|output Name default min max [value]");if(!(s>>value)){value=0;s.clear();}req(keys.insert(side=="input"?"in":"out").second&&x.min>=0&&x.max>=1&&x.min<=x.def&&x.def<=x.max&&x.max<=32&&good(value),"Variable connectors need 0 <= min <= default <= max <= 32");
                auto& vars=side=="input"?d.inputs:d.outputs;(side=="input"?d.in:d.out)=x;(side=="input"?d.variadicIn:d.variadicOut)=base;for(int i=1;i<=int(x.max);++i){Var v;v.name=base+std::to_string(i);v.def=value;req(!findVar(vars,v.name),"Duplicate field");vars.push_back(v);}}
            else if(k=="type"){std::string side,name,type;req(bool(s>>side>>name)&&(side=="input"||side=="output"),"type input|output Name bool|int32|float ...");std::vector<std::string> types;std::string ctype;bool complexType=false;while(s>>type){if(std::any_of(d.connectionTypes.begin(),d.connectionTypes.end(),[&](auto& x){return x.name==type;})){ctype=type;type="float";complexType=true;}else if(const auto colon=type.find(':');colon!=std::string::npos&&colon+1<type.size()&&ident(type.substr(colon+1))){ctype=type.substr(colon+1);type.resize(colon);}req(type=="bool"||type=="int32"||type=="word"||type=="dword"||type=="float"||type=="line","Connector types are bool, word, dword, int32, float and line");types.push_back(type);}req(!types.empty()&&(side=="input"||types.size()==1),"An output has one type; an input may accept several");
                const bool in=side=="input";const bool group=name==(in?d.variadicIn:d.variadicOut)&&!name.empty();int found=0;for(auto& v:in?d.inputs:d.outputs)if(v.name==name||(group&&v.name.rfind(name,0)==0)){v.accepts=types;v.ctype=ctype;v.complex=complexType;++found;}req(found>0,"Unknown connector: "+name);}
            // ---- SIMIT component type data: language, enumeration types, complex connection types, data types ----
            else if(k=="language"){std::string v;req(keys.insert(k).second&&bool(s>>v)&&(v=="cpp"||v=="simit"),"language cpp|simit");d.language=v;}
            else if(k=="enum"){std::string n,e;req(bool(s>>n)&&ident(n),"enum Name Element...");std::vector<std::string> els;while(s>>e){req(ident(e),"Enumeration elements are identifiers");els.push_back(e);}s.clear();req(!els.empty()&&els.size()<=256,"enum needs 1..256 elements");for(auto& x:d.enums)req(x.first!=n,"Duplicate enum "+n);d.enums.push_back({n,els});}
            else if(k=="conntype"){ConnectionType t;req(bool(s>>t.name)&&ident(t.name),"conntype Name [uid \"id\"] [multiple]");std::string w;while(s>>w){if(w=="multiple")t.multiple=true;else if(w=="uid"){req(bool(s>>std::quoted(t.uid)),"conntype uid \"id\"");}else throw Error("Unknown conntype option "+w);}s.clear();for(auto& x:d.connectionTypes)req(x.name!=t.name,"Duplicate connection type "+t.name);d.connectionTypes.push_back(t);}
            else if(k=="ctsignal"){std::string t,dir,type,n;req(bool(s>>t>>dir>>type>>n)&&(dir=="forward"||dir=="backward")&&(type=="analog"||type=="binary"||type=="integer")&&ident(n),"ctsignal Type forward|backward analog|binary|integer Name");auto it=std::find_if(d.connectionTypes.begin(),d.connectionTypes.end(),[&](auto& x){return x.name==t;});req(it!=d.connectionTypes.end(),"ctsignal needs a preceding conntype "+t);for(auto& x:it->signals)req(x.name!=n,"Duplicate signal "+n);it->signals.push_back({n,type,dir=="backward"});req(!(it->multiple&&dir=="backward"),"Multiple connection types carry no backward signals");}
            else if(k=="datatype"){std::string role,n,t;req(bool(s>>role>>n>>t)&&(role=="param"||role=="state"),"datatype param|state Name Type");auto* v=findVarM(role=="param"?d.params:d.states,n);req(v!=nullptr,"datatype names an unknown "+role+": "+n);
                static const std::set<std::string> basic{"analog","binary","integer","byte","dimension","text","characteristic"};
                if(!basic.count(t)){auto it=std::find_if(d.enums.begin(),d.enums.end(),[&](auto& x){return x.first==t;});req(it!=d.enums.end(),"Unknown data type or enumeration "+t);v->choices=it->second;v->min=0;v->max=double(it->second.size()-1);v->def=std::clamp(std::floor(v->def),0.0,v->max);}
                else if(t=="binary"){v->min=0;v->max=1;}else if(t=="dimension"){req(role=="param","dimension is a parameter type");v->min=1;v->max=256;v->def=std::clamp(std::floor(v->def),1.0,256.0);}else if(t=="byte"){v->min=0;v->max=255;}
                req(role=="param"||(t!="text"&&t!="characteristic"&&t!="dimension"),"States are analog, binary, integer, byte or an enumeration");v->dtype=t;}
            else if(k=="textdefault"){std::string n,v;req(bool(s>>n>>std::quoted(v))&&v.size()<=4000,"textdefault Name \"text\"");auto* p=findVarM(d.params,n);req(p!=nullptr,"textdefault names an unknown parameter "+n);p->text=v;}
            else if(k=="continuous"){std::string n;while(s>>n){auto* v=findVarM(d.states,n);req(v!=nullptr,"continuous names an unknown state "+n);v->continuous=true;}s.clear();}
            else if(k=="showname"){int v=1;req(keys.insert(k).second&&bool(s>>v)&&(v==0||v==1),"showname 0|1");d.hideName=v==0;}
            else if(k=="quiet"){std::string n;while(s>>n)d.quiet.push_back(n);s.clear();}
            else if(k=="bind"){std::string axis;Definition::SizeBinding b;req(bool(s>>axis>>b.source>>b.scale>>b.offset)&&(axis=="width"||axis=="height")&&keys.insert("bind:"+axis).second&&good(b.scale)&&good(b.offset),"bind width|height source scale offset");(axis=="width"?d.bindWidth:d.bindHeight)=b;}
            else if(k=="size"){req(keys.insert(k).second&&bool(s>>d.width>>d.height)&&good(d.width)&&good(d.height)&&d.width>=10&&d.width<=2000&&d.height>=10&&d.height<=2000,"size width height [pitch] (10..2000)");if(s>>d.pitch)req(good(d.pitch)&&d.pitch>=0&&d.pitch<=200,"pitch 0..200");else s.clear();}
            else if(k=="param"||k=="state"||k=="input"||k=="output"){
                Var v;req(bool(s>>v.name>>v.def)&&ident(v.name)&&good(v.def),"Invalid field name/default");auto* dest=&d.params;
                if(k=="param"){int on=0;req(bool(s>>v.min>>v.max>>on)&&good(v.min)&&good(v.max)&&v.min<=v.def&&v.def<=v.max&&(on==0||on==1),"param name default min max online(0/1)");v.online=on!=0;}
                else if(k=="state"){dest=&d.states;std::string flag;if(s>>flag){req(flag=="binary","state name default [binary]");v.min=0;v.max=1;}else s.clear();}else if(k=="input")dest=&d.inputs;else dest=&d.outputs;
                req(!findVar(*dest,v.name),"Duplicate field");dest->push_back(v);
            }else if(k=="choices"){
                std::string name,label;req(bool(s>>name),"choices parameter Label0 Label1 ...");auto it=std::find_if(d.params.begin(),d.params.end(),[&](const Var& v){return v.name==name;});req(it!=d.params.end()&&it->choices.empty(),"Choices require an existing parameter and a single declaration");std::set<std::string> labels;while(s>>label){req(choiceLabel(label)&&labels.insert(label).second,"Choice labels must be unique single words (no quotes or #)");it->choices.push_back(label);req(it->choices.size()<=64,"Maximum 64 choices");}req(it->choices.size()>=2,"At least two choices required");req(it->min==0&&it->max==static_cast<double>(it->choices.size()-1)&&validParameter(*it,it->def),"Choice parameter requires range 0..N-1 and an integral default");
            }else if(k=="comment"){
                std::string role,name,value;req(bool(s>>role>>name>>std::quoted(value))&&value.size()<=500,"comment role field text");
                auto* vars=role=="param"?&d.params:role=="input"?&d.inputs:role=="output"?&d.outputs:role=="state"?&d.states:nullptr;req(vars!=nullptr,"Unknown comment role");
                auto it=std::find_if(vars->begin(),vars->end(),[&](const Var& v){return v.name==name;});req(it!=vars->end(),"Unknown field for comment");it->comment=value;
            }else if(k=="secondary"){
                std::string name;while(s>>name){auto it=std::find_if(d.params.begin(),d.params.end(),[&](const Var& v){return v.name==name;});req(it!=d.params.end(),"secondary needs declared parameters");it->secondary=true;}s.clear();
            }else if(k=="changes"){
                req(keys.insert(k).second&&bool(s>>std::quoted(d.changes))&&d.changes.size()<=8000,"Invalid change comments");
            }else if(k=="doc"){
                std::string lang;req(bool(s>>lang>>std::quoted(d.docGerman))&&lang=="de"&&d.docGerman.size()<=8000&&keys.insert("doc").second,"doc de \"text\"");
            }else if(k=="description"){
                req(keys.insert(k).second&&bool(s>>std::quoted(d.description))&&d.description.size()<=1000,"Invalid component description");
            }else if(k=="unit"){
                std::string role,name,value;req(bool(s>>role>>name>>std::quoted(value))&&value.size()<=32,"unit role field unit");
                auto* vars=role=="param"?&d.params:role=="input"?&d.inputs:role=="output"?&d.outputs:role=="state"?&d.states:nullptr;
                req(vars!=nullptr,"Unknown unit role");auto it=std::find_if(vars->begin(),vars->end(),[&](const Var& v){return v.name==name;});req(it!=vars->end()&&keys.insert("unit:"+role+":"+name).second,"Unknown field or duplicate unit");it->unit=value;
            }else if(k=="visual"){VisualShape v;req(bool(s>>v.view>>v.kind>>v.x>>v.y>>v.w>>v.h>>v.color>>v.alternate>>v.property>>v.field>>v.low>>v.high>>std::quoted(v.caption)),"Invalid visual directive");std::string extra;while(s>>extra){if(extra=="style"){int filled=1;req(bool(s>>filled>>v.stroke>>v.strokeWidth)&&(filled==0||filled==1),"style filled(0/1) strokeRGB(-1=none) width");v.filled=filled!=0;}else if(extra=="path")req(bool(s>>std::quoted(v.path)),"path \"M x y ...\"");else if(extra=="name")req(bool(s>>std::quoted(v.name)),"name \"text\"");else if(extra=="group")req(bool(s>>std::quoted(v.group)),"group \"text\"");else if(extra=="rotate")req(bool(s>>v.rotation),"rotate degrees");else if(extra=="radius")req(bool(s>>v.radius[0]>>v.radius[1]>>v.radius[2]>>v.radius[3]),"radius tl tr br bl");else if(extra=="polygon")req(bool(s>>v.sides>>v.inner),"polygon sides inner");else if(extra=="hidden")v.hidden=true;else throw Error("Unexpected token: "+extra);}d.visuals.push_back(std::move(v));}
            else if(k=="anchor"){VisualAnchor a;req(bool(s>>a.port>>a.x>>a.y>>a.endY),"anchor port x y endY [endX]");if(!(s>>a.endX)){a.endX=-1;s.clear();}d.anchors.push_back(std::move(a));}
            else throw Error("Unknown directive "+k);
    end(s);
        }catch(const Error& e){throw Error("Component line "+std::to_string(ln)+": "+e.what());}
    }
    req(ident(d.name),"Invalid component name");req(!d.version.empty()&&d.version.find_first_not_of("0123456789.")==std::string::npos,"Numeric version required");
    expandComplexConnectors(d);
    req(d.language!="simit"||d.kind=="signal","The SIMIT behavior language is for signal components");
    req(!d.source.empty()&&fs::path(d.source).filename()==fs::path(d.source)&&fs::path(d.source).extension()==(d.language=="simit"?".simit":".hpp")&&d.source.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==std::string::npos,"Source must be a local .hpp filename");
    req(d.kind=="tank"||d.kind=="junction"||d.kind=="branch"||d.kind=="boundary"||d.kind=="signal","Unknown component kind");
    if(d.kind=="tank"||d.kind=="junction")req(d.in.min+d.out.min>=1,"At least one port required");else if(d.kind=="signal")req((d.in.max==0||!d.variadicIn.empty())&&(d.out.max==0||!d.variadicOut.empty()),"Signal components declare variable connectors with variadic");else req(d.in.max==0&&(d.out.max==0||!d.variadicOut.empty()),"Only tank/junction use dimension declarations");
    req(d.kind=="signal"||d.variadicIn.empty(),"Variable inputs are for signal components");
    req(d.kind=="signal"||d.kind=="branch"||d.variadicOut.empty(),"Variable taps are for signal and branch components");
    for(const auto& v:d.outputs)if(pinType(v)=="line")req(d.kind!="signal","Line outputs belong to physical components: "+v.name);
    for(const auto& v:d.inputs)if(lineInput(v))req(d.kind=="signal","Line inputs belong to signal components: "+v.name);
    for(const auto& n:d.quiet)req(findVar(d.outputs,n)!=nullptr||findVar(d.inputs,n)!=nullptr,"quiet names an unknown connector: "+n);
    for(const auto* b:{&d.bindWidth,&d.bindHeight})req(b->source.empty()||b->source=="Inputs"||b->source=="Outputs"||findVar(d.params,b->source)!=nullptr,"bind needs a parameter, Inputs or Outputs: "+b->source);
    req(!d.separatePorts||d.kind=="tank","Separate pressure ports require tank kind");
    req(d.kind=="signal"||d.rate==1,"Multi-rate only supported for signal components");
    validateVisuals(d);
    return d;
}
Library loadLibrary(const fs::path& root){Library l; if(!fs::exists(root))throw Error("Library directory missing: "+root.string());for(auto it=fs::recursive_directory_iterator(root);it!=fs::recursive_directory_iterator();++it){auto& f=*it;if(f.is_directory()&&f.path().filename().string().starts_with(".hydra-")){it.disable_recursion_pending();continue;}if(f.is_regular_file()&&f.path().extension()==".hcomp"){auto d=parseDefinition(read(f.path()),f.path().parent_path());req(fs::exists(d.directory/d.source),"Missing source: "+d.source);req(l.emplace(d.name,d).second,"Duplicate component: "+d.name);}}return l;}
static void validateSettings(const Plant& p){req(ident(p.mediumName)&&good(p.temperature)&&p.temperature>0&&good(p.specificHeat)&&p.specificHeat>0&&good(p.thermalConductivity)&&p.thermalConductivity>=0,"Invalid medium details (SI units, identifier name)");req(p.solverIterations>=1&&p.solverIterations<=200&&good(p.solverAbsolute)&&p.solverAbsolute>0&&good(p.solverRelative)&&p.solverRelative>=0&&p.solverRelative<=.01,"Invalid solver settings");}
// Chart paths: folder names separated by '/'. As in SIMIT a name may hold spaces and start with a digit ("1 nAB").
static bool chartName(const std::string& n){if(n.empty()||n.size()>160||n.back()=='/')return false;std::istringstream s(n);std::string part;while(std::getline(s,part,'/')){if(part.empty()||part.size()>60||part.front()==' '||part.back()==' ')return false;for(unsigned char c:part)if(c<32||c=='"'||c=='\\'||c=='#'||c==127)return false;}return true;}
static std::string chartToken(const std::string& n){if(n.find(' ')==std::string::npos)return n;std::ostringstream q;q<<std::quoted(n);return q.str();}
bool validEngineeringIdentifier(const std::string& s){return ident(s);}
bool validChartPath(const std::string& s){return chartName(s);}
Plant parsePlant(const std::string& text){Plant p;std::istringstream ls(text);std::string line;int ln=0;std::set<std::string> ids,settings;while(std::getline(ls,line)){++ln;bool quoted=false,escaped=false;for(size_t i=0;i<line.size();++i){char c=line[i];if(escaped){escaped=false;continue;}if(quoted&&c=='\\'){escaped=true;continue;}if(c=='"'){quoted=!quoted;continue;}if(c=='#'&&!quoted){line.resize(i);break;}}std::istringstream s(line);s.imbue(std::locale::classic());std::string k;if(!(s>>k))continue;try{
    if(k=="medium"){req(settings.insert(k).second&&bool(s>>p.density>>p.viscosity),"medium density viscosity");}
    else if(k=="medium_details"){req(settings.insert(k).second&&bool(s>>p.mediumName>>p.temperature>>p.specificHeat>>p.thermalConductivity),"medium_details name temperature specificHeat conductivity");}
    else if(k=="solver"){req(settings.insert(k).second&&bool(s>>p.solverIterations>>p.solverAbsolute>>p.solverRelative),"solver iterations absolute relative");}
    else if(k=="rate"){std::string id;unsigned v;req(bool(s>>id>>v)&&v<=1000,"rate object 0..1000");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end()&&settings.insert("rate:"+id).second,"Unknown object or duplicate rate");it->rate=v;}
    else if(k=="step"){req(settings.insert(k).second&&bool(s>>p.dt),"step seconds");}
    else if(k=="timeslices"){req(settings.insert(k).second,"Duplicate timeslices");for(auto& x:p.slices){double ms=0;req(bool(s>>ms)&&good(ms)&&ms>=1&&ms<=3600000,"timeslices: eight cycle times of at least 1 ms");x=ms/1000;}}
    else if(k=="opmode"){req(settings.insert(k).second&&bool(s>>p.mode)&&(p.mode=="asynchronous"||p.mode=="synchronous"||p.mode=="isochronous"),"opmode asynchronous|synchronous|isochronous");}
    else if(k=="multistep"){req(settings.insert(k).second&&bool(s>>p.multiStep)&&p.multiStep>=1&&p.multiStep<=10000,"multistep 1..10000");}
    else if(k=="backtrack"){int on=0;req(settings.insert(k).second&&bool(s>>on>>p.backtrackInterval>>p.backtrackMax)&&(on==0||on==1)&&good(p.backtrackInterval)&&p.backtrackInterval>=30&&p.backtrackMax>=10&&p.backtrackMax<=1000,"backtrack 0|1 interval(>=30 s) count(10..1000)");p.backtracking=on==1;}
    else if(k=="slice"){std::string id,sub="A";int v=0;req(bool(s>>id>>v)&&v>=1&&v<=8,"slice object 1..8 [A..H]");if(!(s>>sub)){sub="A";s.clear();}req(sub.size()==1&&sub[0]>='A'&&sub[0]<='H',"Sub-time slice A..H");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end()&&settings.insert("slice:"+id).second,"Unknown object or duplicate slice");it->slice=v;it->subSlice=sub[0];}
    else if(k=="chart"){std::string n;req(bool(s>>std::quoted(n))&&chartName(n)&&n!="Main","Invalid chart path (names separated by /, no quotes or #; Main is implicit)");req(std::find(p.charts.begin(),p.charts.end(),n)==p.charts.end(),"Duplicate chart "+n);p.charts.push_back(n);}
    else if(k=="place"){std::string id,n;req(bool(s>>id>>std::quoted(n)),"place object chart");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end(),"Unknown object "+id);req(std::find(p.charts.begin(),p.charts.end(),n)!=p.charts.end(),"Unknown chart "+n);req(settings.insert("place:"+id).second,"Duplicate placement");it->chart=n;}
    else if(k=="object"){Object o;req(bool(s>>o.id>>o.type>>o.in>>o.out>>o.x>>o.y)&&ident(o.id)&&ident(o.type)&&good(o.x)&&good(o.y)&&o.in>=-1&&o.in<=64&&o.out>=-1&&o.out<=64&&std::abs(o.x)<=1e6&&std::abs(o.y)<=1e6,"object ID Type inCount outCount x y (dimensions -1..64, bounded coordinates)");req(ids.insert(o.id).second,"Duplicate object "+o.id);p.objects.push_back(o);}
    else if(k=="appearance"){std::string id,caption;double width,height;req(bool(s>>id>>width>>height>>std::quoted(caption))&&good(width)&&good(height)&&width>=10&&width<=2000&&height>=10&&height<=2000&&caption.size()<=4000&&caption.find_first_of("\r\n\0",0,3)==std::string::npos,"appearance ID width height caption (10..2000, caption <=4000 bytes)");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end()&&settings.insert("appearance:"+id).second,"Unknown object or duplicate appearance");it->width=width;it->height=height;it->caption=std::move(caption);}
    else if(k=="ptext"){std::string id,n,v;req(bool(s>>id>>n>>std::quoted(v))&&v.size()<=4000&&v.find_first_of("\r\n")==std::string::npos,"ptext ID name \"text\"");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end(),"Unknown object "+id);req(it->texts.emplace(n,v).second,"Duplicate text parameter");}
    else if(k=="param"){std::string id,n;double v;req(bool(s>>id>>n>>v)&&good(v),"param ID name value");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end(),"Unknown object "+id);req(it->params.emplace(n,v).second,"Duplicate parameter");}
    else if(k=="coupling"){req(settings.insert(k).second&&bool(s>>p.couplingName>>p.couplingPort)&&ident(p.couplingName)&&p.couplingPort>=1&&p.couplingPort<=65535,"coupling name port (1..65535)");}
    else if(k=="plctag"){PlcTag t{};std::string dir,type;auto& m=t.mapping;req(bool(s>>t.symbol>>dir>>type>>m.address>>m.object>>m.name>>m.role)&&ident(t.symbol)&&((ident(m.object)&&ident(m.name))||(m.object=="-"&&m.name=="-"))&&(dir=="command"||dir=="feedback")&&p.plcTags.size()<1024,"Invalid PLC tag record");m.direction=dir=="command"?Direction::command:Direction::feedback;m.type=parseRegisterType(type);p.plcTags.push_back(t);}
    else if(k=="s7bind"){std::string symbol,station,source;double low=0,high=0;req(bool(s>>symbol>>std::quoted(station)>>std::quoted(source)>>low>>high)&&good(low)&&good(high),"s7bind tag station address low high");auto it=std::find_if(p.plcTags.begin(),p.plcTags.end(),[&](const auto& t){return t.symbol==symbol;});PlcAddress a;req(it!=p.plcTags.end()&&it->station.empty()&&parsePlcAddress(source,a),"s7bind needs a preceding plctag and a PLC address");it->station=station;it->source=source;it->low=low;it->high=high;}
    else if(k=="hwstation"){PlcStation t;req(bool(s>>std::quoted(t.name)>>std::quoted(t.family)>>std::quoted(t.cpu)>>std::quoted(t.order)>>std::quoted(t.ip)>>std::quoted(t.mask)>>std::quoted(t.gateway)>>std::quoted(t.project))&&!t.name.empty()&&p.stations.size()<64&&std::none_of(p.stations.begin(),p.stations.end(),[&](const auto& x){return x.name==t.name;}),"hwstation needs a unique name and eight quoted fields (at most 64 stations)");p.stations.push_back(std::move(t));}
    else if(k=="hwsig"){std::string station,address;PlcSignal x;int def=0,fix=0,lim=0;req(bool(s>>std::quoted(station)>>std::quoted(address)>>def>>x.defaultValue>>fix>>x.fixValue>>x.scaling>>x.physLow>>x.physHigh>>x.rawLow>>x.rawHigh>>lim>>x.limitLow>>x.limitHigh>>std::quoted(x.unit))&&x.scaling>=0&&x.scaling<scalingTypeCount&&good(x.defaultValue)&&good(x.fixValue)&&good(x.physLow)&&good(x.physHigh)&&good(x.rawLow)&&good(x.rawHigh)&&x.rawLow!=x.rawHigh&&good(x.limitLow)&&good(x.limitHigh)&&x.limitLow<=x.limitHigh,"hwsig station address default value fixed value scaling physLow physHigh rawLow rawHigh limit low high unit");
        auto it=std::find_if(p.stations.begin(),p.stations.end(),[&](const auto& t){return t.name==station;});req(it!=p.stations.end(),"hwsig needs a preceding hwstation");auto g=std::find_if(it->signals.begin(),it->signals.end(),[&](const auto& y){return y.address==address;});req(g!=it->signals.end(),"hwsig names an unknown signal "+address);
        g->hasDefault=def!=0;g->defaultValue=x.defaultValue;g->fixed=fix!=0;g->fixValue=x.fixValue;g->scaling=x.scaling;g->physLow=x.physLow;g->physHigh=x.physHigh;g->rawLow=x.rawLow;g->rawHigh=x.rawHigh;g->limit=lim!=0;g->limitLow=x.limitLow;g->limitHigh=x.limitHigh;g->unit=x.unit;}
    else if(k=="hwio"){std::string station;PlcSignal g;PlcAddress a;req(bool(s>>std::quoted(station)>>std::quoted(g.address)>>std::quoted(g.type)>>std::quoted(g.symbol)>>std::quoted(g.device)>>std::quoted(g.module)>>std::quoted(g.comment))&&parsePlcAddress(g.address,a),"hwio station address type symbol device module comment");auto it=std::find_if(p.stations.begin(),p.stations.end(),[&](const auto& x){return x.name==station;});req(it!=p.stations.end()&&it->signals.size()<65536,"hwio needs a preceding hwstation");it->signals.push_back(std::move(g));}
    else if(k=="stream"){LineVar v;std::string mode,label;req(bool(s>>v.name>>mode>>v.def>>std::quoted(v.unit))&&ident(v.name)&&(mode=="mix"||mode=="dominant")&&good(v.def)&&v.unit.size()<=32&&p.lineVars.size()<16,"stream name mix|dominant default \"unit\" [labels...] (at most 16)");for(const auto& f:lineFields(p))req(f!=v.name,"Line variable already exists: "+v.name);v.dominant=mode=="dominant";while(s>>label){req(ident(label)&&v.choices.size()<64,"Line variable labels are identifiers");v.choices.push_back(label);}s.clear();req(v.choices.empty()||(v.dominant&&v.def>=0&&v.def<double(v.choices.size())&&std::floor(v.def)==v.def),"A labelled variable is dominant with a default index");p.lineVars.push_back(std::move(v));}
    else if(k=="supply"){std::string id,n;double v;req(bool(s>>id>>n>>v)&&good(v),"supply object variable value");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end()&&std::any_of(p.lineVars.begin(),p.lineVars.end(),[&](auto& x){return x.name==n;})&&it->line.emplace(n,v).second,"Unknown object or line variable, or duplicate value");}
    else if(k=="pins"){std::string id,n;req(bool(s>>id),"pins object name...");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end(),"pins needs a preceding object");while(s>>n){req(ident(n),"Invalid pin name");if(std::find(it->pins.begin(),it->pins.end(),n)==it->pins.end())it->pins.push_back(n);}s.clear();}
    else if(k=="pick"){Link x;std::string field;req(bool(s>>x.a>>x.pa>>x.b>>x.pb>>field)&&ident(field),"pick object port object port field");auto it=std::find_if(p.signals.begin(),p.signals.end(),[&](auto& l){return l.a==x.a&&l.pa==x.pa&&l.b==x.b&&l.pb==x.pb;});req(it!=p.signals.end()&&it->pick.empty(),"pick needs one preceding signal");it->pick=field;}
    else if(k=="route"){std::string type;Link x;unsigned n=0;req(bool(s>>type>>x.a>>x.pa>>x.b>>x.pb>>n)&&(type=="link"||type=="signal")&&n>=1&&n<=32,"route link|signal object port object port count x y ...");auto& all=type=="link"?p.links:p.signals;auto it=std::find_if(all.begin(),all.end(),[&](auto& l){return l.a==x.a&&l.pa==x.pa&&l.b==x.b&&l.pb==x.pb;});req(it!=all.end()&&it->bends.empty(),"Route needs one preceding connection");for(unsigned i=0;i<n;++i){VisualPoint v{};req(bool(s>>v.x>>v.y)&&good(v.x)&&good(v.y)&&std::abs(v.x)<=1e6&&std::abs(v.y)<=1e6,"Invalid route point");it->bends.push_back(v);}}
    else if(k=="link"||k=="signal"){Link x;req(bool(s>>x.a>>x.pa>>x.b>>x.pb),"link/signal object port object port");(k=="link"?p.links:p.signals).push_back(x);}
    else throw Error("Unknown directive "+k);
    end(s);
    }catch(const Error& e){throw Error("Plant line "+std::to_string(ln)+": "+e.what());}}
    req(good(p.density)&&p.density>0&&good(p.viscosity)&&p.viscosity>0,"Positive finite medium properties required");req(good(p.dt)&&p.dt>=.001&&p.dt<=1,"Step must be .001..1 seconds");validateSettings(p);return p;}
static std::string num(double d){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<d;auto t=s.str();if(t.find_first_of(".eE")==std::string::npos)t+=".0";return t;}
std::string serialize(const Plant& p){std::ostringstream s;s<<"# HydraSIM plant v0.5 | SI units | -1 = library default\nmedium "<<num(p.density)<<' '<<num(p.viscosity)<<"\nmedium_details "<<p.mediumName<<' '<<num(p.temperature)<<' '<<num(p.specificHeat)<<' '<<num(p.thermalConductivity)<<"\nsolver "<<p.solverIterations<<' '<<num(p.solverAbsolute)<<' '<<num(p.solverRelative)<<"\nstep "<<num(p.dt)<<'\n';{const Plant d;if(p.slices!=d.slices){s<<"timeslices";for(double x:p.slices)s<<' '<<num(x*1000);s<<'\n';}if(p.mode!=d.mode)s<<"opmode "<<p.mode<<'\n';if(p.multiStep!=d.multiStep)s<<"multistep "<<p.multiStep<<'\n';if(p.backtracking!=d.backtracking||p.backtrackInterval!=d.backtrackInterval||p.backtrackMax!=d.backtrackMax)s<<"backtrack "<<(p.backtracking?1:0)<<' '<<num(p.backtrackInterval)<<' '<<p.backtrackMax<<'\n';}for(auto& c:p.charts)if(c!="Main")s<<"chart "<<chartToken(c)<<'\n';for(auto& t:p.stations){s<<"hwstation";for(const auto* f:{&t.name,&t.family,&t.cpu,&t.order,&t.ip,&t.mask,&t.gateway,&t.project})s<<' '<<std::quoted(*f);s<<'\n';for(auto& g:t.signals){s<<"hwio "<<std::quoted(t.name);for(const auto* f:{&g.address,&g.type,&g.symbol,&g.device,&g.module,&g.comment})s<<' '<<std::quoted(*f);s<<'\n';}
        for(auto& g:t.signals){PlcSignal plain{g.address,g.type,g.symbol,g.device,g.module,g.comment};if(g==plain)continue;s<<"hwsig "<<std::quoted(t.name)<<' '<<std::quoted(g.address)<<' '<<(g.hasDefault?1:0)<<' '<<num(g.defaultValue)<<' '<<(g.fixed?1:0)<<' '<<num(g.fixValue)<<' '<<g.scaling<<' '<<num(g.physLow)<<' '<<num(g.physHigh)<<' '<<num(g.rawLow)<<' '<<num(g.rawHigh)<<' '<<(g.limit?1:0)<<' '<<num(g.limitLow)<<' '<<num(g.limitHigh)<<' '<<std::quoted(g.unit)<<'\n';}}for(auto& v:p.lineVars){s<<"stream "<<v.name<<(v.dominant?" dominant ":" mix ")<<num(v.def)<<' '<<std::quoted(v.unit);for(auto& c:v.choices)s<<' '<<c;s<<'\n';}for(auto& o:p.objects){s<<"object "<<o.id<<' '<<o.type<<' '<<o.in<<' '<<o.out<<' '<<num(o.x)<<' '<<num(o.y)<<'\n';if(o.width!=100||o.height!=65||!o.caption.empty())s<<"appearance "<<o.id<<' '<<num(o.width)<<' '<<num(o.height)<<' '<<std::quoted(o.caption)<<'\n';if(o.slice)s<<"slice "<<o.id<<' '<<o.slice<<' '<<o.subSlice<<'\n';else if(o.rate)s<<"rate "<<o.id<<' '<<o.rate<<'\n';if(o.chart!="Main")s<<"place "<<o.id<<' '<<chartToken(o.chart)<<'\n';for(auto& [k,v]:o.params)s<<"param "<<o.id<<' '<<k<<' '<<num(v)<<'\n';for(auto& [k,v]:o.texts)s<<"ptext "<<o.id<<' '<<k<<' '<<std::quoted(v)<<'\n';if(!o.pins.empty()){s<<"pins "<<o.id;for(auto& n:o.pins)s<<' '<<n;s<<'\n';}for(auto& [k,v]:o.line)s<<"supply "<<o.id<<' '<<k<<' '<<num(v)<<'\n';}for(auto& l:p.links)s<<"link "<<l.a<<' '<<l.pa<<' '<<l.b<<' '<<l.pb<<'\n';for(auto& l:p.signals)s<<"signal "<<l.a<<' '<<l.pa<<' '<<l.b<<' '<<l.pb<<'\n';for(auto& l:p.signals)if(!l.pick.empty())s<<"pick "<<l.a<<' '<<l.pa<<' '<<l.b<<' '<<l.pb<<' '<<l.pick<<'\n';for(const bool signal:{false,true})for(auto& l:signal?p.signals:p.links)if(!l.bends.empty()){s<<"route "<<(signal?"signal ":"link ")<<l.a<<' '<<l.pa<<' '<<l.b<<' '<<l.pb<<' '<<l.bends.size();for(auto& v:l.bends)s<<' '<<num(v.x)<<' '<<num(v.y);s<<'\n';}if(!p.plcTags.empty()||p.couplingName!="VirtualPLC"||p.couplingPort!=1502)s<<"coupling "<<p.couplingName<<' '<<p.couplingPort<<'\n';for(auto& t:p.plcTags){auto& m=t.mapping;s<<"plctag "<<t.symbol<<' '<<(m.direction==Direction::command?"command":"feedback")<<' '<<registerName(m.type)<<' '<<m.address<<' '<<m.object<<' '<<m.name<<' '<<m.role<<'\n';if(!t.station.empty())s<<"s7bind "<<t.symbol<<' '<<std::quoted(t.station)<<' '<<std::quoted(t.source)<<' '<<num(t.low)<<' '<<num(t.high)<<'\n';}return s.str();}
void validatePlcTags(const Plant& p,const Library& l){
    req(ident(p.couplingName)&&p.couplingPort>=1&&p.couplingPort<=65535&&p.plcTags.size()<=1024,"Invalid local coupling configuration");
    std::set<std::string> symbols;std::set<std::pair<Direction,unsigned>> addresses;std::set<std::tuple<std::string,std::string,unsigned>> fields;
    for(auto& t:p.plcTags){auto& m=t.mapping;bool cmd=m.direction==Direction::command;unsigned width=registerWidth(m.type);registerName(m.type);
        req(ident(t.symbol)&&symbols.insert(t.symbol).second,"Duplicate or invalid PLC symbol: "+t.symbol);
        req(m.address<=65536-width,"Register address outside range: "+t.symbol);
        for(unsigned j=0;j<width;++j)req(addresses.emplace(m.direction,m.address+j).second,"Overlapping register: "+t.symbol);
        req((cmd&&(m.role==input||m.role==parameter))||(!cmd&&m.role==output),"Invalid tag direction: "+t.symbol);
        if(m.object=="-"&&m.name=="-")continue;
        auto o=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& x){return x.id==m.object;});req(o!=p.objects.end()&&l.count(o->type),"Unknown tag target: "+t.symbol);auto& d=l.at(o->type);
        req((cmd&&(m.role==input||m.role==parameter))||(!cmd&&m.role==output),"Invalid tag direction: "+t.symbol);
        req(plcConnectorMapping(o->type,m.direction,m.role,m.name),"Use the coupling-facing connector field: "+t.symbol);auto v=findVar(m.role==input?d.inputs:m.role==output?d.outputs:d.params,m.name);req(v&&(!cmd||m.role!=parameter||v->online),"Unknown/read-only tag target: "+t.symbol);
        req(fields.emplace(m.object,m.name,m.role).second,"Duplicate tag target: "+t.symbol);
        if(cmd&&m.role==input)req(std::none_of(p.signals.begin(),p.signals.end(),[&](auto& x){return x.b==m.object&&x.pb==m.name;}),"Chart already drives tag target: "+t.symbol);
        if(cmd&&!v->choices.empty())req(m.type==RegisterType::uint16,"Enumerations require UINT16: "+t.symbol);
        double value=v->def;if(m.role==parameter&&o->params.count(m.name))value=o->params.at(m.name);
        req(registerValueValid(m.type,value),"Default not representable in selected register type: "+t.symbol);
    }
}
void bindPlcTag(Plant& p,const Library& library,const std::string& symbol,const std::string& object,const std::string& field,unsigned role){auto candidate=p;auto t=std::find_if(candidate.plcTags.begin(),candidate.plcTags.end(),[&](auto& x){return x.symbol==symbol;});req(t!=candidate.plcTags.end(),"Tag no longer exists: "+symbol);t->mapping.object=object;t->mapping.name=field;t->mapping.role=role;validatePlcTags(candidate,library);p=std::move(candidate);}
int signalPinCount(const Definition& d,bool output,int ni,int no){
    const auto& vars=output?d.outputs:d.inputs;const auto& group=output?d.variadicOut:d.variadicIn;
    if(group.empty())return int(vars.size());
    const auto dim=output?d.out:d.in;const int asked=output?no:ni;
    return int(vars.size())-int(dim.max)+std::clamp(asked<0?int(dim.def):asked,int(dim.min),int(dim.max));
}
bool signalPinExists(const Definition& d,const std::string& name,bool output,int ni,int no){
    const auto& vars=output?d.outputs:d.inputs;const auto& group=output?d.variadicOut:d.variadicIn;
    if(std::none_of(vars.begin(),vars.end(),[&](const Var& v){return v.name==name;}))return false;
    if(group.empty()||name.rfind(group,0)!=0||name.size()==group.size()||name.find_first_not_of("0123456789",group.size())!=std::string::npos)return true;
    const auto dim=output?d.out:d.in;const int asked=output?no:ni;
    return std::stoi(name.substr(group.size()))<=(asked<0?int(dim.def):asked);
}
std::string pinType(const Var& v){return v.accepts.empty()?"float":v.accepts.front();}
bool lineInput(const Var& v){return std::find(v.accepts.begin(),v.accepts.end(),"line")!=v.accepts.end();}
const Var* lineOutput(const Definition& d,const std::string& name){for(const auto& v:d.outputs)if(v.name==name&&pinType(v)=="line")return &v;return nullptr;}
std::vector<std::string> lineFields(const Plant& p){std::vector<std::string> r{"Pressure","Temperature","Flow","MassFlow","Density"};for(const auto& v:p.lineVars)r.push_back(v.name);return r;}
bool typeAccepted(const Var& output,const Var& input){if(pinType(output)=="line")return lineInput(input);return input.accepts.empty()||std::find(input.accepts.begin(),input.accepts.end(),pinType(output))!=input.accepts.end();}
bool componentSize(const Definition& d,int ni,int no,double& width,double& height,const std::map<std::string,double>* params){
    if(d.width<=0||d.height<=0)return false;
    const int inputs=d.kind=="signal"?signalPinCount(d,false,ni,no):ni<0?d.in.def:ni;
    const int outputs=d.kind=="signal"?signalPinCount(d,true,ni,no):no<0?d.out.def:no;
    width=d.width;height=std::min(2000.0,std::max(d.height,d.pitch*(std::max(inputs,outputs)+1)));
    auto bound=[&](const Definition::SizeBinding& b,double& size){
        if(b.source.empty())return;
        double value=0;
        if(b.source=="Inputs")value=inputs;else if(b.source=="Outputs")value=outputs;
        else{for(const auto& v:d.params)if(v.name==b.source)value=v.def;if(params){auto it=params->find(b.source);if(it!=params->end())value=it->second;}}
        const double next=b.offset+b.scale*value;
        if(std::isfinite(next))size=std::clamp(next,10.0,2000.0);
    };
    bound(d.bindWidth,width);bound(d.bindHeight,height);
    return true;
}
bool applyComponentSize(const Definition& d,Object& o){
    double w=o.width,h=o.height;
    componentSize(d,o.in,o.out,w,h,&o.params);
    pinLayout(d,o,w,h);
    if(w==o.width&&h==o.height)return false;
    o.width=w;o.height=h;return true;
}
bool pinPresent(const Definition& d,const Object& o,const std::string& output){
    return std::find(d.quiet.begin(),d.quiet.end(),output)==d.quiet.end()||std::find(o.pins.begin(),o.pins.end(),output)!=o.pins.end();
}
std::map<std::string,VisualPoint> pinLayout(const Definition& d,const Object& o,double& width,double& height){
    constexpr double gap=14,margin=10,limit=2000;
    struct Item {std::string key; VisualPoint at; bool fixed; double along=0;};
    std::vector<Item> items;
    const int ni=o.in<0?d.in.def:o.in,no=o.out<0?d.out.def:o.out;
    for(const auto& n:ports(o,d)){
        auto a=visualAnchor(d,n,ni,no);const bool indexed=n.size()>1;
        if(!a){
            if(d.kind=="branch")a=VisualPoint{n=="B"?100.:0.,50};
            else if(d.kind=="boundary")a=VisualPoint{0,50};
            else{const bool right=n[0]=='O';const int i=indexed?std::stoi(n.substr(1)):1,count=std::max(1,right?no:ni);a=VisualPoint{right?100.:0.,100.*i/(count+1)};}
        }
        items.push_back({n,*a,d.kind=="branch"||d.kind=="boundary"});
    }
    for(const bool output:{false,true}){
        if(!chartSignalPin(o.type,output))continue;
        const int shown=signalPinCount(d,output,o.in,o.out);int index=0;
        for(const auto& v:output?d.outputs:d.inputs){
            if(!signalPinExists(d,v.name,output,o.in,o.out))continue;
            ++index;if(!pinPresent(d,o,v.name))continue;
            const auto key=std::string(output?"output.":"input.")+v.name;
            auto a=visualAnchor(d,key,ni,no);if(!a)a=VisualPoint{output?100.:0.,100.*index/(shown+1)};
            items.push_back({key,*a,false});
        }
    }
    // Sides: left, right, top, bottom, the same choice pinTriangle makes when drawing.
    std::vector<Item*> side[4];
    for(auto& item:items){
        const double edge[4]{item.at.x*width,(100-item.at.x)*width,item.at.y*height,(100-item.at.y)*height};
        side[std::min_element(edge,edge+4)-edge].push_back(&item);
    }
    auto place=[&](std::vector<Item*>& list,bool vertical,double length){
        for(auto* p:list)p->along=(vertical?p->at.y:p->at.x)*length/100;
        std::stable_sort(list.begin(),list.end(),[&](const Item* a,const Item* b){return a->along<b->along;});
        for(std::size_t i=0;i<list.size();){
            if(list[i]->fixed){++i;continue;}
            std::size_t end=i;while(end<list.size()&&!list[end]->fixed)++end;
            const double low=i?list[i-1]->along+gap:margin,high=end<list.size()?list[end]->along-gap:length-margin;
            if(double(end-i-1)*gap>high-low+1e-9)return false;
            double next=low;for(std::size_t k=i;k<end;++k){list[k]->along=std::max(list[k]->along,next);next=list[k]->along+gap;}
            next=high;for(std::size_t k=end;k-->i;){list[k]->along=std::min(list[k]->along,next);next=list[k]->along-gap;}
            i=end;
        }
        return true;
    };
    for(int s=0;s<4;++s){
        const bool vertical=s<2;double& length=vertical?height:width;
        if(side[s].empty())continue;
        while(!place(side[s],vertical,length)&&length<limit)length=std::min(limit,length+10);
    }
    std::map<std::string,VisualPoint> out;
    for(int s=0;s<4;++s){
        const bool vertical=s<2;const double length=vertical?height:width;
        if(side[s].empty())continue;
        place(side[s],vertical,length);
        for(const auto* item:side[s]){auto at=item->at;(vertical?at.y:at.x)=100*item->along/length;out[item->key]=at;}
    }
    return out;
}
std::vector<std::string> ports(const Object& o,const Definition& d){if(d.kind=="signal")return {};if(d.kind=="branch")return {"A","B"};if(d.kind=="boundary")return {"P"};std::vector<std::string> r;for(int i=1;i<=(o.in<0?d.in.def:o.in);++i)r.push_back("I"+std::to_string(i));for(int i=1;i<=(o.out<0?d.out.def:o.out);++i)r.push_back("O"+std::to_string(i));return r;}
const ScalingType& scalingType(int t){
    static const ScalingType types[scalingTypeCount]={{"No scaling",0,100,0,27648},{"Unipolar",0,100,0,27648},{"Bipolar",-100,100,-27648,27648},{"User-defined",0,100,0,27648},
        {"PT x00 standard",-200,850,-2000,8500},{"PT x00 climate",-120,130,-12000,13000},{"Ni x00 standard",-60,250,-600,2500},{"Ni x00 climate",-60,250,-6000,25000},
        {"Cu 10 standard",-200,260,-2000,2600},{"Cu 10 climate",-50,150,-5000,15000},{"Type B thermocouple",0,1820,0,18200},{"Type E thermocouple",-270,1000,-2700,10000},
        {"Type J thermocouple",-210,1200,-2100,12000},{"Type K thermocouple",-270,1372,-2700,13720},{"Type L thermocouple",-200,900,-2000,9000},{"Type N thermocouple",-270,1300,-2700,13000},
        {"Type R, S thermocouple",-50,1769,-500,17690},{"Type T thermocouple",-270,400,-2700,4000},{"Type U thermocouple",-200,600,-2000,6000}};
    req(t>=0&&t<scalingTypeCount,"Scaling type 0 to 18");return types[t];
}
void setScaling(PlcSignal& g,int t){const auto& x=scalingType(t);const int before=g.scaling;g.scaling=t;
    if(t==0||t>=4||before==0||before>=4){g.physLow=x.physLow;g.physHigh=x.physHigh;}
    if(t!=3){g.rawLow=x.rawLow;g.rawHigh=x.rawHigh;}}
namespace {
std::string tableNumber(double v){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(15)<<v;return s.str();}
// "%IW260" -> ("IW","260"), "E 4.2" -> ("I","4.2"): the I/O column and address column of the SIMIT table.
std::pair<std::string,std::string> splitAddress(const PlcSignal& g){PlcAddress a;if(!parsePlcAddress(g.address,a))return {"",g.address};const char* size=a.width==1?"":a.width==8?"B":a.width==16?"W":"D";
    return {std::string(1,a.area)+size,a.width==1?std::to_string(a.first/8)+"."+std::to_string(a.first%8):std::to_string(a.first/8)};}
}
std::string exportSignalTable(const PlcStation& st,const std::string& coupling){
    std::ostringstream s;s<<"#Signal properties;HydraSIM;"<<coupling<<"\r\nSymbol\tInOut\tAddress\tType\tComment\tDefault\tImplicitSource\tImplicitSignal\tUnit\tScaling\tScalingLowerPhys\tScalingUpperPhys\tScalingLowerRAW\tScalingUpperRAW\tLimitActive\tLimitLowerPhys\tLimitUpperPhys\tMultiplier\tReadback\r\n";
    for(const auto& g:st.signals){auto [io,addr]=splitAddress(g);std::string type=g.type;for(auto& c:type)c=char(std::toupper(static_cast<unsigned char>(c)));if(type=="INT")type="WORD";if(type=="REAL"||type=="DINT")type="DWORD";
        s<<g.symbol<<'\t'<<io<<'\t'<<addr<<'\t'<<type<<'\t'<<g.comment<<'\t'<<(g.hasDefault?tableNumber(g.defaultValue):"")<<"\t\t\t"<<g.unit<<'\t'<<g.scaling<<'\t'<<tableNumber(g.physLow)<<'\t'<<tableNumber(g.physHigh)<<'\t'<<tableNumber(g.rawLow)<<'\t'<<tableNumber(g.rawHigh)<<'\t'<<(g.limit?"True":"False")<<'\t'<<tableNumber(g.limitLow)<<'\t'<<tableNumber(g.limitHigh)<<"\t\t\r\n";}
    return s.str();
}
std::size_t importSignalTable(PlcStation& st,const std::string& text){
    std::istringstream in(text);std::string line;auto trim=[](std::string& x){while(!x.empty()&&(x.back()=='\r'||x.back()==' '))x.pop_back();};
    req(bool(std::getline(in,line)),"Empty signal table");if(line.rfind("\xef\xbb\xbf",0)==0)line.erase(0,3);trim(line);req(line.rfind("#Signal properties",0)==0,"A SIMIT signal table starts with #Signal properties;");
    req(bool(std::getline(in,line)),"Signal table without column headers");trim(line);std::vector<std::string> head;{std::istringstream h(line);std::string c;while(std::getline(h,c,'\t'))head.push_back(c);}
    auto col=[&](const char* name)->int{for(std::size_t i=0;i<head.size();++i)if(head[i]==name)return int(i);return -1;};
    std::size_t applied=0;
    while(std::getline(in,line)){trim(line);if(line.empty())continue;std::vector<std::string> f;{std::istringstream r(line);std::string c;while(std::getline(r,c,'\t'))f.push_back(c);}
        auto get=[&](const char* name)->std::string{const int i=col(name);return i>=0&&std::size_t(i)<f.size()?f[std::size_t(i)]:std::string();};
        auto num=[&](const char* name,double fallback){auto v=get(name);if(v.empty())return fallback;for(auto& c:v)if(c==',')c='.';std::istringstream x(v);x.imbue(std::locale::classic());double d=fallback;x>>d;return std::isfinite(d)?d:fallback;};
        PlcSignal* g=nullptr;const auto io=get("InOut"),addr=get("Address"),sym=get("Symbol");
        if(!io.empty()&&!addr.empty()){PlcAddress want;if(parsePlcAddress(io+addr,want)||parsePlcAddress(io+" "+addr,want))for(auto& x:st.signals){PlcAddress a;if(parsePlcAddress(x.address,a)&&a.area==want.area&&a.first==want.first&&a.width==want.width){g=&x;break;}}}
        if(!g&&!sym.empty())for(auto& x:st.signals)if(x.symbol==sym){g=&x;break;}
        if(!g)continue;
        if(col("Comment")>=0)g->comment=get("Comment");if(col("Unit")>=0)g->unit=get("Unit");
        if(col("Default")>=0){auto d=get("Default");g->hasDefault=!d.empty();g->defaultValue=num("Default",0);}
        if(col("Scaling")>=0){const int t=int(num("Scaling",0));if(t>=0&&t<scalingTypeCount){setScaling(*g,t);if(t>=1&&t<=3){g->physLow=num("ScalingLowerPhys",g->physLow);g->physHigh=num("ScalingUpperPhys",g->physHigh);}if(t==3){g->rawLow=num("ScalingLowerRAW",g->rawLow);g->rawHigh=num("ScalingUpperRAW",g->rawHigh);if(g->rawLow==g->rawHigh)g->rawHigh=g->rawLow+1;}}}
        if(col("LimitActive")>=0){auto v=get("LimitActive");for(auto& c:v)c=char(std::tolower(static_cast<unsigned char>(c)));g->limit=v=="true"||v=="1";g->limitLow=num("LimitLowerPhys",g->limitLow);g->limitHigh=num("LimitUpperPhys",g->limitHigh);if(g->limitLow>g->limitHigh)std::swap(g->limitLow,g->limitHigh);}
        ++applied;}
    return applied;
}
unsigned sliceRate(const Plant& p,int slice){
    req(slice>=1&&slice<=8,"Time slice 1..8");const double ratio=p.slices[size_t(slice-1)]/p.dt;const double whole=std::round(ratio);
    req(whole>=1&&whole<=100000&&std::abs(ratio-whole)<1e-6*whole,"Time slice "+std::to_string(slice)+" ("+num(p.slices[size_t(slice-1)]*1000)+" ms) must be a whole multiple of the base cycle "+num(p.dt*1000)+" ms");
    return unsigned(whole);
}
Plan plan(Plant p,const Library& l){
    validatePlcTags(p,l);
    for(auto& o:p.objects)if(o.slice){const unsigned r=sliceRate(p,o.slice);if(l.count(o.type)&&l.at(o.type).kind=="signal")o.rate=r;} // physical networks are solved every base cycle
    for(const auto& o:p.objects)if(isPlcConnector(o.type))req(connectorTag(p,o)!=nullptr,"Unassigned PLC connector: "+o.id);
    std::set<std::string> chartSet;for(auto& c:p.charts)req(chartName(c)&&chartSet.insert(c).second,"Invalid or duplicate chart path");req(chartSet.count("Main")!=0,"Main chart missing");for(auto& o:p.objects)req(chartSet.count(o.chart)!=0,"Unknown chart for "+o.id);
    req(p.objects.size()<=1000,"Prototype limit: 1000 objects");req(good(p.density)&&p.density>0&&good(p.viscosity)&&p.viscosity>0&&good(p.dt)&&p.dt>=.001&&p.dt<=1,"Invalid medium or step");validateSettings(p);Plan r; r.plant=std::move(p);auto& pp=r.plant;std::map<std::string,int> ids;std::vector<std::vector<std::string>> names;std::vector<int> start;int total=0;
    for(int i=0;i<(int)pp.objects.size();++i){auto& o=pp.objects[i];req(ident(o.id)&&ids.emplace(o.id,i).second,"Invalid/duplicate object ID");req(good(o.width)&&good(o.height)&&o.width>=10&&o.width<=2000&&o.height>=10&&o.height<=2000&&o.caption.size()<=4000&&o.caption.find_first_of("\r\n\0",0,3)==std::string::npos,"Invalid object appearance: "+o.id);req(l.count(o.type)>0,"Missing component "+o.type);auto& d=l.at(o.type);req(d.rate>=1&&d.rate<=1000&&(d.kind=="signal"||d.rate==1)&&o.rate<=1000&&(d.kind=="signal"||o.rate<=1),"Invalid rate: "+o.id);if(o.in==-1)o.in=d.in.def;if(o.out==-1)o.out=d.out.def;req(o.in>=d.in.min&&o.in<=d.in.max&&o.out>=d.out.min&&o.out<=d.out.max,"Dimensions outside library limits: "+o.id);for(auto& [k,v]:o.params){auto f=findVar(d.params,k);req(f&&validParameter(*f,v)&&f->dtype!="text"&&f->dtype!="characteristic","Invalid parameter "+o.id+"."+k);}for(auto& [k,v]:o.texts){auto f=findVar(d.params,k);req(f&&(f->dtype=="text"||f->dtype=="characteristic"),"Invalid text parameter "+o.id+"."+k);}for(auto& [k,v]:o.line){auto it=std::find_if(pp.lineVars.begin(),pp.lineVars.end(),[&](auto& x){return x.name==k;});req(it!=pp.lineVars.end()&&good(v)&&(it->choices.empty()||(v>=0&&v<double(it->choices.size())&&std::floor(v)==v)),"Invalid line value "+o.id+"."+k);}start.push_back(total);names.push_back(ports(o,d));total+=(int)names.back().size();if(d.kind=="branch")r.branches.push_back(i);}
    std::vector<int> parent(total);std::iota(parent.begin(),parent.end(),0);auto root=[&](int i){while(i!=parent[i]){parent[i]=parent[parent[i]];i=parent[i];}return i;};auto join=[&](int a,int b){parent[root(a)]=root(b);};
    auto index=[&](const std::string& id){req(ids.count(id)>0,"Unknown object "+id);return ids.at(id);};
    auto port=[&](const std::string& id,const std::string& n){int i=index(id);auto it=std::find(names[i].begin(),names[i].end(),n);req(it!=names[i].end(),"Unknown/removed port "+id+"."+n);return start[i]+(int)(it-names[i].begin());};
    std::vector<int> degree(total), peer(total,-1);for(auto& x:pp.links){int a=port(x.a,x.pa),b=port(x.b,x.pb);req(a!=b&&degree[a]==0&&degree[b]==0,"One wire per physical port; use Connector hubs");bool ab=l.at(pp.objects[index(x.a)].type).kind=="branch",bb=l.at(pp.objects[index(x.b)].type).kind=="branch";req(ab||bb,"A physical line needs a pipe, valve or other branch at one end; two tanks or hubs cannot be joined directly");++degree[a];++degree[b];peer[a]=b;peer[b]=a;join(a,b);}
    for(int i=0;i<(int)pp.objects.size();++i){auto& d=l.at(pp.objects[i].type);if((d.kind=="tank"&&!d.separatePorts)||d.kind=="junction")for(int j=1;j<(int)names[i].size();++j)join(start[i],start[i]+j);if(d.kind=="branch")req(degree[start[i]]&&degree[start[i]+1],"Both branch ports must be connected: "+pp.objects[i].id);}
    std::map<int,int> node;for(int i=0;i<total;++i){int k=root(i);if(!node.count(k)){int n=(int)node.size();node[k]=n;}}r.nodeCount=(int)node.size();req(r.nodeCount<=128,"Prototype dense solver limit: 128 hydraulic nodes");
    std::vector<int> fixed(r.nodeCount),incident(r.nodeCount);r.portBranch.resize(pp.objects.size());std::map<int,int> branchPort;for(int k=0;k<(int)r.branches.size();++k){int i=r.branches[k];branchPort[start[i]]=-(k+1);branchPort[start[i]+1]=k+1;}for(int i=0;i<(int)pp.objects.size();++i)for(int j=0;j<(int)names[i].size();++j){auto it=branchPort.find(peer[start[i]+j]);r.portBranch[i].push_back(it==branchPort.end()?0:it->second);}r.nodes.resize(pp.objects.size());for(int i=0;i<(int)pp.objects.size();++i){for(int j=0;j<(int)names[i].size();++j)r.nodes[i].push_back(node.at(root(start[i]+j)));auto& d=l.at(pp.objects[i].type);if(d.kind=="tank"||d.kind=="boundary"){std::set<int> unique(r.nodes[i].begin(),r.nodes[i].end());for(int n:unique)req(++fixed[n]==1,"Two pressure boundaries on same ideal node; add branch");}if(d.kind=="branch"){req(r.nodes[i][0]!=r.nodes[i][1],"Branch short-circuited: "+pp.objects[i].id);++incident[r.nodes[i][0]];++incident[r.nodes[i][1]];}}
    std::vector<bool> reached(r.nodeCount);for(int i=0;i<r.nodeCount;++i)reached[i]=fixed[i]>0;for(int k=0;k<r.nodeCount;++k)for(int i:r.branches){auto a=r.nodes[i][0],b=r.nodes[i][1];if(reached[a]||reached[b])reached[a]=reached[b]=true;}for(int i=0;i<r.nodeCount;++i)req(reached[i],"Hydraulic island without a pressure boundary (including isolated hub)");
    // A link between two connectors of a complex connection type carries every signal of the type:
    // forward signals from the OUT side to the IN side, backward signals the other way.
    {std::vector<Link> expanded;for(const auto& x:pp.signals){int a=index(x.a),b=index(x.b);const auto& da=l.at(pp.objects[a].type);const auto& db=l.at(pp.objects[b].type);
        const Var* ca=findVar(da.outputs,x.pa);const Var* cb=findVar(db.inputs,x.pb);
        if(!(ca&&ca->complex)&&!(cb&&cb->complex)){expanded.push_back(x);continue;}
        req(ca&&cb&&ca->complex&&cb->complex&&ca->ctype==cb->ctype,"Connection type mismatch: "+x.a+"."+x.pa+" to "+x.b+"."+x.pb);
        auto t=std::find_if(da.connectionTypes.begin(),da.connectionTypes.end(),[&](auto& c){return c.name==ca->ctype;});
        auto tb=std::find_if(db.connectionTypes.begin(),db.connectionTypes.end(),[&](auto& c){return c.name==cb->ctype;});
        req(t!=da.connectionTypes.end()&&tb!=db.connectionTypes.end()&&(t->uid.empty()||tb->uid.empty()||t->uid==tb->uid),"Connection types "+ca->ctype+" differ (UID) between "+x.a+" and "+x.b);
        for(const auto& g:t->signals){Link m;if(g.backward){m.a=x.b;m.pa=x.pb+"__"+g.name;m.b=x.a;m.pb=x.pa+"__"+g.name;}else{m.a=x.a;m.pa=x.pa+"__"+g.name;m.b=x.b;m.pb=x.pb+"__"+g.name;}expanded.push_back(m);}}
     pp.signals=std::move(expanded);}
    // Signals into physical objects are sampled from the previous accepted cycle.
    std::vector<std::vector<int>> adj(pp.objects.size());std::vector<int> indeg(pp.objects.size());std::set<std::pair<int,std::string>> sinks;
    for(auto& x:pp.signals){int a=index(x.a),b=index(x.b);auto& da=l.at(pp.objects[a].type);auto& db=l.at(pp.objects[b].type);req(chartSignalPin(pp.objects[a].type,true)&&chartSignalPin(pp.objects[b].type,false)&&signalPinExists(da,x.pa,true,pp.objects[a].in,pp.objects[a].out)&&signalPinExists(db,x.pb,false,pp.objects[b].in,pp.objects[b].out),"Invalid signal link or reserved PLC connector terminal");if(x.pick.empty())req(isPlcConnector(pp.objects[a].type)||typeAccepted(*findVar(da.outputs,x.pa),*findVar(db.inputs,x.pb)),"Connector type mismatch: "+x.a+"."+x.pa+" to "+x.b+"."+x.pb+(lineOutput(da,x.pa)?" (choose which line variable to read)":""));else{const auto names=lineFields(pp);req(lineOutput(da,x.pa)&&std::find(names.begin(),names.end(),x.pick)!=names.end(),"Unknown line variable "+x.pick+" on "+x.a+"."+x.pa);}req(sinks.emplace(b,x.pb).second,"Multiple drivers for signal input");if(da.kind=="signal"&&db.kind=="signal"){adj[a].push_back(b);++indeg[b];}}
    std::vector<int> queue;int count=0;for(int i=0;i<(int)pp.objects.size();++i)if(l.at(pp.objects[i].type).kind=="signal"){++count;if(!indeg[i])queue.push_back(i);}// As in SIMIT, feedback is allowed: the order is made as long as possible and a loop is broken at the
    // remaining object with the fewest unresolved inputs, which then reads the previous cycle's values.
    std::vector<bool> placed(pp.objects.size());size_t k=0;
    while(true){for(;k<queue.size();++k){int a=queue[k];placed[a]=true;r.order.push_back(a);for(int b:adj[a])if(!placed[b]&&!--indeg[b])queue.push_back(b);}
        if((int)r.order.size()>=count)break;int pick=-1;for(int i=0;i<(int)pp.objects.size();++i)if(!placed[i]&&l.at(pp.objects[i].type).kind=="signal"&&indeg[i]>0&&(pick<0||indeg[i]<indeg[pick]))pick=i;
        if(pick<0)break;indeg[pick]=0;queue.push_back(pick);}
    req((int)r.order.size()==count,"Signal scheduling failed");return r;
}
}
