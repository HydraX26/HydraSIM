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
bool validParameter(const Var& v,double value){return good(value)&&value>=v.min&&value<=v.max&&(v.choices.empty()||(value>=0&&value<static_cast<double>(v.choices.size())&&std::floor(value)==value));}
std::string registerName(RegisterType t){switch(t){case RegisterType::real32:return "real32";case RegisterType::uint16:return "uint16";case RegisterType::int16:return "int16";case RegisterType::boolean:return "bool";}throw Error("Unknown register type");}
RegisterType parseRegisterType(const std::string& s){for(auto t:{RegisterType::real32,RegisterType::uint16,RegisterType::int16,RegisterType::boolean})if(registerName(t)==s)return t;throw Error("Unknown register type: "+s);}
bool registerValueValid(RegisterType t,double v){if(!std::isfinite(v))return false;if(t==RegisterType::real32)return std::abs(v)<=std::numeric_limits<float>::max();if(std::floor(v)!=v)return false;if(t==RegisterType::int16)return v>=-32768&&v<=32767;if(t==RegisterType::boolean)return v==0||v==1;return t==RegisterType::uint16&&v>=0&&v<=65535;}
std::string exportTagCsv(const std::vector<PlcTag>& tags){std::ostringstream s;s<<"Symbol,Direction,Type,Address,Object,Field,Role\r\n";for(auto& t:tags){auto& m=t.mapping;s<<t.symbol<<','<<(m.direction==Direction::command?"command":"feedback")<<','<<registerName(m.type)<<','<<m.address<<','<<m.object<<','<<m.name<<','<<m.role<<"\r\n";}return s.str();}
std::vector<PlcTag> importTagCsv(const std::string& data){std::istringstream s(data);std::string line;std::vector<PlcTag> result;auto trim=[](std::string& x){if(!x.empty()&&x.back()=='\r')x.pop_back();};if(!std::getline(s,line))throw Error("Empty tag CSV");trim(line);if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);req(line=="Symbol,Direction,Type,Address,Object,Field,Role","Invalid Hydra tag CSV header");unsigned row=1;while(std::getline(s,line)){++row;trim(line);if(line.empty())continue;std::vector<std::string> a;size_t start=0;for(size_t i=0;i<=line.size();++i)if(i==line.size()||line[i]==','){a.push_back(line.substr(start,i-start));start=i+1;}req(a.size()==7&&result.size()<256,"Invalid CSV row "+std::to_string(row));auto integer=[&](const std::string& x){unsigned n=0;auto r=std::from_chars(x.data(),x.data()+x.size(),n);req(r.ec==std::errc{}&&r.ptr==x.data()+x.size(),"Invalid integer in CSV row "+std::to_string(row));return n;};req(ident(a[0])&&(a[1]=="command"||a[1]=="feedback")&&((ident(a[4])&&ident(a[5]))||(a[4]=="-"&&a[5]=="-")),"Invalid tag CSV row "+std::to_string(row));result.push_back({a[0],{a[4],a[5],a[1]=="command"?Direction::command:Direction::feedback,parseRegisterType(a[2]),integer(a[3]),integer(a[6])}});}return result;}
Definition parseDefinition(const std::string& text,const fs::path& dir){
    Definition d; d.directory=dir; std::istringstream lines(text); std::string line; int ln=0; std::set<std::string> keys;
    while(std::getline(lines,line)){++ln; std::istringstream first(line);std::string directive;if(!(first>>directive))continue;if(directive!="visual"&&directive!="description"&&directive!="unit"){if(auto i=line.find('#');i!=std::string::npos)line.resize(i);} std::istringstream s(line);s.imbue(std::locale::classic());std::string k;if(!(s>>k))continue;
        try{
            if(k=="name"||k=="kind"||k=="version"||k=="source"){req(keys.insert(k).second,"Duplicate "+k);std::string v;req(bool(s>>v),"Missing value");if(k=="name")d.name=v;else if(k=="kind")d.kind=v;else if(k=="version")d.version=v;else d.source=v;}
            else if(k=="port_model"){std::string mode;req(keys.insert(k).second&&bool(s>>mode)&&(mode=="shared"||mode=="separate"),"port_model shared or separate");d.separatePorts=mode=="separate";}
            else if(k=="rate"){req(keys.insert(k).second&&bool(s>>d.rate)&&d.rate>=1&&d.rate<=1000,"rate 1..1000");}
            else if(k=="dim"){std::string n;Dimension x;req(bool(s>>n>>x.def>>x.min>>x.max),"dim <in|out> default min max");req(n=="in"||n=="out","Invalid dimension");req(keys.insert(n).second,"Duplicate dimension");req(x.min>=0&&x.min<=x.def&&x.def<=x.max&&x.max<=64,"Dimension range 0..64");(n=="in"?d.in:d.out)=x;}
            else if(k=="param"||k=="state"||k=="input"||k=="output"){
                Var v;req(bool(s>>v.name>>v.def)&&ident(v.name)&&good(v.def),"Invalid field name/default");auto* dest=&d.params;
                if(k=="param"){int on=0;req(bool(s>>v.min>>v.max>>on)&&good(v.min)&&good(v.max)&&v.min<=v.def&&v.def<=v.max&&(on==0||on==1),"param name default min max online(0/1)");v.online=on!=0;}
                else if(k=="state")dest=&d.states;else if(k=="input")dest=&d.inputs;else dest=&d.outputs;
                req(!findVar(*dest,v.name),"Duplicate field");dest->push_back(v);
            }else if(k=="choices"){
                std::string name,label;req(bool(s>>name),"choices parameter Label0 Label1 ...");auto it=std::find_if(d.params.begin(),d.params.end(),[&](const Var& v){return v.name==name;});req(it!=d.params.end()&&it->choices.empty(),"Choices require an existing parameter and a single declaration");std::set<std::string> labels;while(s>>label){req(ident(label)&&labels.insert(label).second,"Choice labels must be unique identifiers");it->choices.push_back(label);req(it->choices.size()<=64,"Maximum 64 choices");}req(it->choices.size()>=2,"At least two choices required");req(it->min==0&&it->max==static_cast<double>(it->choices.size()-1)&&validParameter(*it,it->def),"Choice parameter requires range 0..N-1 and an integral default");
            }else if(k=="description"){
                req(keys.insert(k).second&&bool(s>>std::quoted(d.description))&&d.description.size()<=1000,"Invalid component description");
            }else if(k=="unit"){
                std::string role,name,value;req(bool(s>>role>>name>>std::quoted(value))&&value.size()<=32,"unit role field unit");
                auto* vars=role=="param"?&d.params:role=="input"?&d.inputs:role=="output"?&d.outputs:role=="state"?&d.states:nullptr;
                req(vars!=nullptr,"Unknown unit role");auto it=std::find_if(vars->begin(),vars->end(),[&](const Var& v){return v.name==name;});req(it!=vars->end()&&keys.insert("unit:"+role+":"+name).second,"Unknown field or duplicate unit");it->unit=value;
            }else if(k=="visual"){VisualShape v;req(bool(s>>v.view>>v.kind>>v.x>>v.y>>v.w>>v.h>>v.color>>v.alternate>>v.property>>v.field>>v.low>>v.high>>std::quoted(v.caption)),"Invalid visual directive");std::string extra;while(s>>extra){if(extra=="style"){int filled=1;req(bool(s>>filled>>v.stroke>>v.strokeWidth)&&(filled==0||filled==1),"style filled(0/1) strokeRGB(-1=none) width");v.filled=filled!=0;}else if(extra=="path")req(bool(s>>std::quoted(v.path)),"path \"M x y ...\"");else throw Error("Unexpected token: "+extra);}d.visuals.push_back(std::move(v));}
            else if(k=="anchor"){VisualAnchor a;req(bool(s>>a.port>>a.x>>a.y>>a.endY),"anchor port x y endY");d.anchors.push_back(std::move(a));}
            else throw Error("Unknown directive "+k);
    end(s);
        }catch(const Error& e){throw Error("Component line "+std::to_string(ln)+": "+e.what());}
    }
    req(ident(d.name),"Invalid component name");req(!d.version.empty()&&d.version.find_first_not_of("0123456789.")==std::string::npos,"Numeric version required");
    req(!d.source.empty()&&fs::path(d.source).filename()==fs::path(d.source)&&fs::path(d.source).extension()==".hpp"&&d.source.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==std::string::npos,"Source must be a local .hpp filename");
    req(d.kind=="tank"||d.kind=="junction"||d.kind=="branch"||d.kind=="boundary"||d.kind=="signal","Unknown component kind");
    if(d.kind=="tank"||d.kind=="junction")req(d.in.min+d.out.min>=1,"At least one port required");else req(d.in.max==0&&d.out.max==0,"Only tank/junction use dimension declarations");
    req(!d.separatePorts||d.kind=="tank","Separate pressure ports require tank kind");
    req(d.kind=="signal"||d.rate==1,"Multi-rate only supported for signal components");
    validateVisuals(d);
    return d;
}
Library loadLibrary(const fs::path& root){Library l; if(!fs::exists(root))throw Error("Library directory missing: "+root.string());for(auto it=fs::recursive_directory_iterator(root);it!=fs::recursive_directory_iterator();++it){auto& f=*it;if(f.is_directory()&&f.path().filename().string().starts_with(".hydra-")){it.disable_recursion_pending();continue;}if(f.is_regular_file()&&f.path().extension()==".hcomp"){auto d=parseDefinition(read(f.path()),f.path().parent_path());req(fs::exists(d.directory/d.source),"Missing source: "+d.source);req(l.emplace(d.name,d).second,"Duplicate component: "+d.name);}}return l;}
static void validateSettings(const Plant& p){req(ident(p.mediumName)&&good(p.temperature)&&p.temperature>0&&good(p.specificHeat)&&p.specificHeat>0&&good(p.thermalConductivity)&&p.thermalConductivity>=0,"Invalid medium details (SI units, identifier name)");req(p.solverIterations>=1&&p.solverIterations<=200&&good(p.solverAbsolute)&&p.solverAbsolute>0&&good(p.solverRelative)&&p.solverRelative>=0&&p.solverRelative<=.01,"Invalid solver settings");}
static bool chartName(const std::string& n){if(n.empty()||n.size()>160||n.back()=='/')return false;std::istringstream s(n);std::string part;while(std::getline(s,part,'/'))if(!ident(part))return false;return true;}
bool validEngineeringIdentifier(const std::string& s){return ident(s);}
bool validChartPath(const std::string& s){return chartName(s);}
Plant parsePlant(const std::string& text){Plant p;std::istringstream ls(text);std::string line;int ln=0;std::set<std::string> ids,settings;while(std::getline(ls,line)){++ln;bool quoted=false,escaped=false;for(size_t i=0;i<line.size();++i){char c=line[i];if(escaped){escaped=false;continue;}if(quoted&&c=='\\'){escaped=true;continue;}if(c=='"'){quoted=!quoted;continue;}if(c=='#'&&!quoted){line.resize(i);break;}}std::istringstream s(line);s.imbue(std::locale::classic());std::string k;if(!(s>>k))continue;try{
    if(k=="medium"){req(settings.insert(k).second&&bool(s>>p.density>>p.viscosity),"medium density viscosity");}
    else if(k=="medium_details"){req(settings.insert(k).second&&bool(s>>p.mediumName>>p.temperature>>p.specificHeat>>p.thermalConductivity),"medium_details name temperature specificHeat conductivity");}
    else if(k=="solver"){req(settings.insert(k).second&&bool(s>>p.solverIterations>>p.solverAbsolute>>p.solverRelative),"solver iterations absolute relative");}
    else if(k=="rate"){std::string id;unsigned v;req(bool(s>>id>>v)&&v<=1000,"rate object 0..1000");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end()&&settings.insert("rate:"+id).second,"Unknown object or duplicate rate");it->rate=v;}
    else if(k=="step"){req(settings.insert(k).second&&bool(s>>p.dt),"step seconds");}
    else if(k=="chart"){std::string n;req(bool(s>>n)&&chartName(n)&&n!="Main","Invalid chart path (use identifiers separated by /; Main is implicit)");req(std::find(p.charts.begin(),p.charts.end(),n)==p.charts.end(),"Duplicate chart "+n);p.charts.push_back(n);}
    else if(k=="place"){std::string id,n;req(bool(s>>id>>n),"place object chart");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end(),"Unknown object "+id);req(std::find(p.charts.begin(),p.charts.end(),n)!=p.charts.end(),"Unknown chart "+n);req(settings.insert("place:"+id).second,"Duplicate placement");it->chart=n;}
    else if(k=="object"){Object o;req(bool(s>>o.id>>o.type>>o.in>>o.out>>o.x>>o.y)&&ident(o.id)&&ident(o.type)&&good(o.x)&&good(o.y)&&o.in>=-1&&o.in<=64&&o.out>=-1&&o.out<=64&&std::abs(o.x)<=1e6&&std::abs(o.y)<=1e6,"object ID Type inCount outCount x y (dimensions -1..64, bounded coordinates)");req(ids.insert(o.id).second,"Duplicate object "+o.id);p.objects.push_back(o);}
    else if(k=="appearance"){std::string id,caption;double width,height;req(bool(s>>id>>width>>height>>std::quoted(caption))&&good(width)&&good(height)&&width>=10&&width<=2000&&height>=10&&height<=2000&&caption.size()<=240&&caption.find_first_of("\r\n\0",0,3)==std::string::npos,"appearance ID width height caption (10..2000, caption <=240 bytes)");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end()&&settings.insert("appearance:"+id).second,"Unknown object or duplicate appearance");it->width=width;it->height=height;it->caption=std::move(caption);}
    else if(k=="param"){std::string id,n;double v;req(bool(s>>id>>n>>v)&&good(v),"param ID name value");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});req(it!=p.objects.end(),"Unknown object "+id);req(it->params.emplace(n,v).second,"Duplicate parameter");}
    else if(k=="coupling"){req(settings.insert(k).second&&bool(s>>p.couplingName>>p.couplingPort)&&ident(p.couplingName)&&p.couplingPort>=1&&p.couplingPort<=65535,"coupling name port (1..65535)");}
    else if(k=="plctag"){PlcTag t{};std::string dir,type;auto& m=t.mapping;req(bool(s>>t.symbol>>dir>>type>>m.address>>m.object>>m.name>>m.role)&&ident(t.symbol)&&((ident(m.object)&&ident(m.name))||(m.object=="-"&&m.name=="-"))&&(dir=="command"||dir=="feedback")&&p.plcTags.size()<256,"Invalid PLC tag record");m.direction=dir=="command"?Direction::command:Direction::feedback;m.type=parseRegisterType(type);p.plcTags.push_back(t);}
    else if(k=="link"||k=="signal"){Link x;req(bool(s>>x.a>>x.pa>>x.b>>x.pb),"link/signal object port object port");(k=="link"?p.links:p.signals).push_back(x);}
    else throw Error("Unknown directive "+k);
    end(s);
    }catch(const Error& e){throw Error("Plant line "+std::to_string(ln)+": "+e.what());}}
    req(good(p.density)&&p.density>0&&good(p.viscosity)&&p.viscosity>0,"Positive finite medium properties required");req(good(p.dt)&&p.dt>=.001&&p.dt<=1,"Step must be .001..1 seconds");validateSettings(p);return p;}
static std::string num(double d){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<d;auto t=s.str();if(t.find_first_of(".eE")==std::string::npos)t+=".0";return t;}
std::string serialize(const Plant& p){std::ostringstream s;s<<"# HydraSIM plant v0.5 | SI units | -1 = library default\nmedium "<<num(p.density)<<' '<<num(p.viscosity)<<"\nmedium_details "<<p.mediumName<<' '<<num(p.temperature)<<' '<<num(p.specificHeat)<<' '<<num(p.thermalConductivity)<<"\nsolver "<<p.solverIterations<<' '<<num(p.solverAbsolute)<<' '<<num(p.solverRelative)<<"\nstep "<<num(p.dt)<<'\n';for(auto& c:p.charts)if(c!="Main")s<<"chart "<<c<<'\n';for(auto& o:p.objects){s<<"object "<<o.id<<' '<<o.type<<' '<<o.in<<' '<<o.out<<' '<<num(o.x)<<' '<<num(o.y)<<'\n';if(o.width!=100||o.height!=65||!o.caption.empty())s<<"appearance "<<o.id<<' '<<num(o.width)<<' '<<num(o.height)<<' '<<std::quoted(o.caption)<<'\n';if(o.rate)s<<"rate "<<o.id<<' '<<o.rate<<'\n';if(o.chart!="Main")s<<"place "<<o.id<<' '<<o.chart<<'\n';for(auto& [k,v]:o.params)s<<"param "<<o.id<<' '<<k<<' '<<num(v)<<'\n';}for(auto& l:p.links)s<<"link "<<l.a<<' '<<l.pa<<' '<<l.b<<' '<<l.pb<<'\n';for(auto& l:p.signals)s<<"signal "<<l.a<<' '<<l.pa<<' '<<l.b<<' '<<l.pb<<'\n';if(!p.plcTags.empty()||p.couplingName!="VirtualPLC"||p.couplingPort!=1502)s<<"coupling "<<p.couplingName<<' '<<p.couplingPort<<'\n';for(auto& t:p.plcTags){auto& m=t.mapping;s<<"plctag "<<t.symbol<<' '<<(m.direction==Direction::command?"command":"feedback")<<' '<<registerName(m.type)<<' '<<m.address<<' '<<m.object<<' '<<m.name<<' '<<m.role<<'\n';}return s.str();}
void validatePlcTags(const Plant& p,const Library& l){
    req(ident(p.couplingName)&&p.couplingPort>=1&&p.couplingPort<=65535&&p.plcTags.size()<=256,"Invalid local coupling configuration");
    std::set<std::string> symbols;std::set<std::pair<Direction,unsigned>> addresses;std::set<std::tuple<std::string,std::string,unsigned>> fields;
    for(auto& t:p.plcTags){auto& m=t.mapping;bool cmd=m.direction==Direction::command;unsigned width=m.type==RegisterType::real32?2:1;registerName(m.type);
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
std::vector<std::string> ports(const Object& o,const Definition& d){if(d.kind=="branch")return {"A","B"};if(d.kind=="boundary")return {"P"};std::vector<std::string> r;for(int i=1;i<=(o.in<0?d.in.def:o.in);++i)r.push_back("I"+std::to_string(i));for(int i=1;i<=(o.out<0?d.out.def:o.out);++i)r.push_back("O"+std::to_string(i));return r;}
Plan plan(Plant p,const Library& l){
    validatePlcTags(p,l);
    for(const auto& o:p.objects)if(isPlcConnector(o.type))req(connectorTag(p,o)!=nullptr,"Unassigned PLC connector: "+o.id);
    std::set<std::string> chartSet;for(auto& c:p.charts)req(chartName(c)&&chartSet.insert(c).second,"Invalid or duplicate chart path");req(chartSet.count("Main")!=0,"Main chart missing");for(auto& o:p.objects)req(chartSet.count(o.chart)!=0,"Unknown chart for "+o.id);
    req(p.objects.size()<=1000,"Prototype limit: 1000 objects");req(good(p.density)&&p.density>0&&good(p.viscosity)&&p.viscosity>0&&good(p.dt)&&p.dt>=.001&&p.dt<=1,"Invalid medium or step");validateSettings(p);Plan r; r.plant=std::move(p);auto& pp=r.plant;std::map<std::string,int> ids;std::vector<std::vector<std::string>> names;std::vector<int> start;int total=0;
    for(int i=0;i<(int)pp.objects.size();++i){auto& o=pp.objects[i];req(ident(o.id)&&ids.emplace(o.id,i).second,"Invalid/duplicate object ID");req(good(o.width)&&good(o.height)&&o.width>=10&&o.width<=2000&&o.height>=10&&o.height<=2000&&o.caption.size()<=240&&o.caption.find_first_of("\r\n\0",0,3)==std::string::npos,"Invalid object appearance: "+o.id);req(l.count(o.type)>0,"Missing component "+o.type);auto& d=l.at(o.type);req(d.rate>=1&&d.rate<=1000&&(d.kind=="signal"||d.rate==1)&&o.rate<=1000&&(d.kind=="signal"||o.rate<=1),"Invalid rate: "+o.id);if(o.in==-1)o.in=d.in.def;if(o.out==-1)o.out=d.out.def;req(o.in>=d.in.min&&o.in<=d.in.max&&o.out>=d.out.min&&o.out<=d.out.max,"Dimensions outside library limits: "+o.id);for(auto& [k,v]:o.params){auto f=findVar(d.params,k);req(f&&validParameter(*f,v),"Invalid parameter "+o.id+"."+k);}start.push_back(total);names.push_back(ports(o,d));total+=(int)names.back().size();if(d.kind=="branch")r.branches.push_back(i);}
    std::vector<int> parent(total);std::iota(parent.begin(),parent.end(),0);auto root=[&](int i){while(i!=parent[i]){parent[i]=parent[parent[i]];i=parent[i];}return i;};auto join=[&](int a,int b){parent[root(a)]=root(b);};
    auto index=[&](const std::string& id){req(ids.count(id)>0,"Unknown object "+id);return ids.at(id);};
    auto port=[&](const std::string& id,const std::string& n){int i=index(id);auto it=std::find(names[i].begin(),names[i].end(),n);req(it!=names[i].end(),"Unknown/removed port "+id+"."+n);return start[i]+(int)(it-names[i].begin());};
    std::vector<int> degree(total), peer(total,-1);for(auto& x:pp.links){int a=port(x.a,x.pa),b=port(x.b,x.pb);req(a!=b&&degree[a]==0&&degree[b]==0,"One wire per physical port; use Connector hubs");bool ab=l.at(pp.objects[index(x.a)].type).kind=="branch",bb=l.at(pp.objects[index(x.b)].type).kind=="branch";req(ab!=bb,"Each physical link must join a branch port to a node port; use a junction between branches");++degree[a];++degree[b];peer[a]=b;peer[b]=a;join(a,b);}
    for(int i=0;i<(int)pp.objects.size();++i){auto& d=l.at(pp.objects[i].type);if((d.kind=="tank"&&!d.separatePorts)||d.kind=="junction")for(int j=1;j<(int)names[i].size();++j)join(start[i],start[i]+j);if(d.kind=="branch")req(degree[start[i]]&&degree[start[i]+1],"Both branch ports must be connected: "+pp.objects[i].id);}
    std::map<int,int> node;for(int i=0;i<total;++i){int k=root(i);if(!node.count(k)){int n=(int)node.size();node[k]=n;}}r.nodeCount=(int)node.size();req(r.nodeCount<=128,"Prototype dense solver limit: 128 hydraulic nodes");
    std::vector<int> fixed(r.nodeCount),incident(r.nodeCount);r.portBranch.resize(pp.objects.size());std::map<int,int> branchPort;for(int k=0;k<(int)r.branches.size();++k){int i=r.branches[k];branchPort[start[i]]=-(k+1);branchPort[start[i]+1]=k+1;}for(int i=0;i<(int)pp.objects.size();++i)for(int j=0;j<(int)names[i].size();++j){auto it=branchPort.find(peer[start[i]+j]);r.portBranch[i].push_back(it==branchPort.end()?0:it->second);}r.nodes.resize(pp.objects.size());for(int i=0;i<(int)pp.objects.size();++i){for(int j=0;j<(int)names[i].size();++j)r.nodes[i].push_back(node.at(root(start[i]+j)));auto& d=l.at(pp.objects[i].type);if(d.kind=="tank"||d.kind=="boundary"){std::set<int> unique(r.nodes[i].begin(),r.nodes[i].end());for(int n:unique)req(++fixed[n]==1,"Two pressure boundaries on same ideal node; add branch");}if(d.kind=="branch"){req(r.nodes[i][0]!=r.nodes[i][1],"Branch short-circuited: "+pp.objects[i].id);++incident[r.nodes[i][0]];++incident[r.nodes[i][1]];}}
    std::vector<bool> reached(r.nodeCount);for(int i=0;i<r.nodeCount;++i)reached[i]=fixed[i]>0;for(int k=0;k<r.nodeCount;++k)for(int i:r.branches){auto a=r.nodes[i][0],b=r.nodes[i][1];if(reached[a]||reached[b])reached[a]=reached[b]=true;}for(int i=0;i<r.nodeCount;++i)req(reached[i],"Hydraulic island without a pressure boundary (including isolated hub)");
    // Signals into physical objects are sampled from the previous accepted cycle.
    std::vector<std::vector<int>> adj(pp.objects.size());std::vector<int> indeg(pp.objects.size());std::set<std::pair<int,std::string>> sinks;
    for(auto& x:pp.signals){int a=index(x.a),b=index(x.b);auto& da=l.at(pp.objects[a].type);auto& db=l.at(pp.objects[b].type);req(chartSignalPin(pp.objects[a].type,true)&&chartSignalPin(pp.objects[b].type,false)&&findVar(da.outputs,x.pa)&&findVar(db.inputs,x.pb),"Invalid signal link or reserved PLC connector terminal");req(sinks.emplace(b,x.pb).second,"Multiple drivers for signal input");if(da.kind=="signal"&&db.kind=="signal"){adj[a].push_back(b);++indeg[b];}}
    std::vector<int> queue;int count=0;for(int i=0;i<(int)pp.objects.size();++i)if(l.at(pp.objects[i].type).kind=="signal"){++count;if(!indeg[i])queue.push_back(i);}for(size_t k=0;k<queue.size();++k){int a=queue[k];r.order.push_back(a);for(int b:adj[a])if(!--indeg[b])queue.push_back(b);}req((int)r.order.size()==count,"Signal algebraic loop not supported");return r;
}
}
