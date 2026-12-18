#include <tuple>
#include "Engineering.hpp"
#include "HydraABI.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <locale>
#include <set>
#include <cctype>
namespace hydra {
namespace {
Object& object(Plant& p,const std::string& id){auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](const auto& o){return o.id==id;});if(it==p.objects.end())throw Error("Unknown object: "+id);return *it;}
const Definition& definition(const Library& l,const Object& o){auto it=l.find(o.type);if(it==l.end())throw Error("Missing component: "+o.type);return it->second;}
const Var* field(const std::vector<Var>& v,const std::string& n){auto it=std::find_if(v.begin(),v.end(),[&](const auto& f){return f.name==n;});return it==v.end()?nullptr:&*it;}
bool has(const std::vector<std::string>& p,const std::string& n){return std::find(p.begin(),p.end(),n)!=p.end();}
}
std::string serializeDefinition(const Definition& d){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<"name "<<d.name<<"\nkind "<<d.kind<<"\nversion "<<d.version<<"\nsource "<<d.source<<'\n'<<"rate "<<d.rate<<'\n';if(d.language!="cpp")s<<"language "<<d.language<<'\n';if(d.separatePorts)s<<"port_model separate\n";
    for(const auto& [n,els]:d.enums){s<<"enum "<<n;for(auto& e:els)s<<' '<<e;s<<'\n';}
    for(const auto& t:d.connectionTypes){s<<"conntype "<<t.name;if(!t.uid.empty())s<<" uid "<<std::quoted(t.uid);if(t.multiple)s<<" multiple";s<<'\n';for(const auto& g:t.signals)s<<"ctsignal "<<t.name<<' '<<(g.backward?"backward ":"forward ")<<g.type<<' '<<g.name<<'\n';}if(d.hideName)s<<"showname 0\n";if(d.width>0&&d.height>0){s<<"size "<<d.width<<' '<<d.height;if(d.pitch>0)s<<' '<<d.pitch;s<<'\n';}for(const bool high:{false,true}){const auto& b=high?d.bindHeight:d.bindWidth;if(!b.source.empty())s<<"bind "<<(high?"height ":"width ")<<b.source<<' '<<b.scale<<' '<<b.offset<<'\n';}{bool any=false;auto isMember=[&](const std::string& n){for(const auto* vs:{&d.inputs,&d.outputs})for(const auto& v:*vs)if(v.name==n&&!v.member.empty())return true;return false;};for(auto& n:d.quiet){if(isMember(n))continue;s<<(any?" ":"quiet ")<<n;any=true;}if(any)s<<'\n';}for(auto [n,v,g]:{std::tuple{"in",d.in,d.variadicIn},std::tuple{"out",d.out,d.variadicOut}})if(g.empty())s<<"dim "<<n<<' '<<v.def<<' '<<v.min<<' '<<v.max<<'\n';auto member=[&](const char* n,const Var& v){const std::string side=n;const auto& g=side=="input"?d.variadicIn:side=="output"?d.variadicOut:std::string{};return !g.empty()&&v.name.size()>g.size()&&v.name.rfind(g,0)==0&&v.name.find_first_not_of("0123456789",g.size())==std::string::npos;};
    for(const bool out:{false,true}){const auto& g=out?d.variadicOut:d.variadicIn;if(g.empty())continue;const auto v=out?d.out:d.in;const auto& vars=out?d.outputs:d.inputs;const char* side=out?"output":"input";double value=0;std::vector<std::string> types;for(auto& x:vars)if(member(side,x)){value=x.def;types=x.accepts;break;}s<<"variadic "<<side<<' '<<g<<' '<<v.def<<' '<<v.min<<' '<<v.max<<' '<<value<<'\n';if(!types.empty()){s<<"type "<<side<<' '<<g;for(auto& t:types)s<<' '<<t;s<<'\n';}}
    auto emit=[&](const char* n,const std::vector<Var>& vars,bool param){for(auto& v:vars){if(member(n,v)||!v.member.empty())continue;s<<n<<' '<<v.name<<' '<<v.def;if(param)s<<' '<<v.min<<' '<<v.max<<' '<<int(v.online);if(std::string(n)=="state"&&v.min==0&&v.max==1&&v.dtype.empty())s<<" binary";s<<'\n';if(!v.accepts.empty()){s<<"type "<<n<<' '<<v.name;if(v.complex)s<<' '<<v.ctype;else for(size_t i=0;i<v.accepts.size();++i)s<<' '<<(i==0&&!v.ctype.empty()?v.accepts[i]+":"+v.ctype:v.accepts[i]);s<<'\n';}if(!v.unit.empty())s<<"unit "<<n<<' '<<v.name<<' '<<std::quoted(v.unit)<<'\n';if(param&&!v.choices.empty()){s<<"choices "<<v.name;for(auto& label:v.choices)s<<' '<<label;s<<'\n';}}};emit("param",d.params,true);emit("input",d.inputs,false);emit("output",d.outputs,false);emit("state",d.states,false);
    for(auto [n,vars]:{std::pair<const char*,const std::vector<Var>*>{"param",&d.params},{"input",&d.inputs},{"output",&d.outputs},{"state",&d.states}})for(auto& v:*vars)if(!v.comment.empty()&&!member(n,v))s<<"comment "<<n<<' '<<v.name<<' '<<std::quoted(v.comment)<<'\n';
    for(auto [n,vars]:{std::pair<const char*,const std::vector<Var>*>{"param",&d.params},{"state",&d.states}})for(auto& v:*vars)if(!v.dtype.empty()&&v.dtype!="analog")s<<"datatype "<<n<<' '<<v.name<<' '<<v.dtype<<'\n';
    for(auto& v:d.params)if((v.dtype=="text"||v.dtype=="characteristic")&&!v.text.empty())s<<"textdefault "<<v.name<<' '<<std::quoted(v.text)<<'\n';
    {bool any=false;for(auto& v:d.states)if(v.continuous){s<<(any?" ":"continuous ")<<v.name;any=true;}if(any)s<<'\n';}
    {bool any=false;for(auto& v:d.params)if(v.secondary){s<<(any?" ":"secondary ")<<v.name;any=true;}if(any)s<<'\n';}
    if(!d.description.empty())s<<"description "<<std::quoted(d.description)<<'\n';if(!d.changes.empty())s<<"changes "<<std::quoted(d.changes)<<'\n';if(!d.docGerman.empty())s<<"doc de "<<std::quoted(d.docGerman)<<'\n';s<<serializeVisuals(d);return s.str();}
void validateComponentSave(const fs::path& metadata,const Definition& definition){
    const auto parent=metadata.parent_path().empty()?fs::path("."):metadata.parent_path();
    if(!fs::exists(parent))return;
    if(!fs::is_directory(parent))throw Error("Component destination is not a directory");
    for(auto& f:fs::directory_iterator(parent))if(f.is_regular_file()&&f.path().extension()==".hcomp"){
        if(fs::exists(metadata)&&fs::equivalent(metadata,f.path()))continue;
        auto existing=parseDefinition(read(f.path()),parent);
        auto a=parent/existing.source,b=parent/definition.source;
        if(a==b||(fs::exists(a)&&fs::exists(b)&&fs::equivalent(a,b)))throw Error("Another component in this folder owns "+definition.source+". Choose a separate component folder or a unique source filename.");
    }
}
void changeDimensions(Plant& p,const Library& l,const std::string& id,int in,int out){auto& o=object(p,id);auto& d=definition(l,o);if(in<d.in.min||in>d.in.max||out<d.out.min||out>d.out.max)throw Error("Port counts outside library dimension limits");auto candidate=o;candidate.in=in;candidate.out=out;auto names=ports(candidate,d);for(auto& link:p.links)if((link.a==id&&!has(names,link.pa))||(link.b==id&&!has(names,link.pb)))throw Error("Disconnect eliminated ports first");for(auto& link:p.signals)if((link.a==id&&!signalPinExists(d,link.pa,true,in,out))||(link.b==id&&!signalPinExists(d,link.pb,false,in,out)))throw Error("Disconnect "+link.a+"."+link.pa+" -> "+link.b+"."+link.pb+" first");for(auto& t:p.plcTags)if(t.mapping.object==id&&((t.mapping.role==input&&!signalPinExists(d,t.mapping.name,false,in,out))||(t.mapping.role==output&&!signalPinExists(d,t.mapping.name,true,in,out))))throw Error("Unbind PLC tag "+t.symbol+" first");applyComponentSize(d,candidate);o=std::move(candidate);}
void changeParameter(Plant& p,const Library& l,const std::string& id,const std::string& n,double value){auto& o=object(p,id);auto* f=field(definition(l,o).params,n);if(!f||!validParameter(*f,value))throw Error("Unknown parameter or value outside allowed range: "+id+"."+n);for(auto& t:p.plcTags)if(t.mapping.object==id&&t.mapping.name==n&&t.mapping.role==parameter&&!registerValueValid(t.mapping.type,value))throw Error("Parameter cannot be represented by PLC tag "+t.symbol);o.params[n]=value;const auto& d=definition(l,o);if(d.bindWidth.source==n||d.bindHeight.source==n)applyComponentSize(d,o);}
void editConnection(Plant& p,const Library& l,const Link& x,bool signal,bool remove){auto& links=signal?p.signals:p.links;auto equal=[&](const Link& y){return (x.a==y.a&&x.pa==y.pa&&x.b==y.b&&x.pb==y.pb)||(!signal&&x.a==y.b&&x.pa==y.pb&&x.b==y.a&&x.pb==y.pa);};auto it=std::find_if(links.begin(),links.end(),equal);if(remove){if(it==links.end())throw Error("Connection not found");links.erase(it);return;}if(it!=links.end())throw Error("Connection already exists");auto& a=object(p,x.a);auto& b=object(p,x.b);auto& da=definition(l,a);auto& db=definition(l,b);if(!x.pick.empty()){const auto names=lineFields(p);if(!signal||!lineOutput(da,x.pa)||!has(names,x.pick))throw Error("Unknown line variable: "+x.pick);}if(signal){if(!chartSignalPin(a.type,true)||!chartSignalPin(b.type,false)||!signalPinExists(da,x.pa,true,a.in,a.out)||!signalPinExists(db,x.pb,false,b.in,b.out))throw Error("Invalid signal endpoints");{const auto& from=*field(da.outputs,x.pa);const auto& to=*field(db.inputs,x.pb);if(x.pick.empty()&&!isPlcConnector(a.type)&&!typeAccepted(from,to)){if(pinType(from)=="line")throw Error(x.a+"."+x.pa+" is a line: choose which variable "+x.b+"."+x.pb+" reads");std::string list;for(auto& t:to.accepts)list+=(list.empty()?"":" or ")+t;throw Error(x.b+"."+x.pb+" accepts "+list+", but "+x.a+"."+x.pa+" is "+pinType(from));}}for(auto& y:links)if(y.b==x.b&&y.pb==x.pb)throw Error("Input already has a driver");for(auto& t:p.plcTags)if(t.mapping.direction==Direction::command&&t.mapping.object==x.b&&t.mapping.name==x.pb&&t.mapping.role==input)throw Error("Input already has a project PLC tag driver; remove its binding first");}else{if(!has(ports(a,da),x.pa)||!has(ports(b,db),x.pb)||(da.kind!="branch"&&db.kind!="branch"))throw Error("A line needs a pipe, valve or other branch at one end");auto occupied=[&](const std::string& id,const std::string& port){return std::any_of(links.begin(),links.end(),[&](auto& y){return (y.a==id&&y.pa==port)||(y.b==id&&y.pb==port);});};if(occupied(x.a,x.pa)||occupied(x.b,x.pb))throw Error("Physical port already connected; use a junction");}links.push_back(x);}
std::string placePlcConnector(Plant& p,const Library& library,const std::string& symbol,const std::string& chart,double x,double y){
    auto next=p;auto t=std::find_if(next.plcTags.begin(),next.plcTags.end(),[&](const auto& a){return a.symbol==symbol;});
    if(t==next.plcTags.end())throw Error("Unknown PLC tag: "+symbol);
    if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>1e6||std::abs(y)>1e6||!validChartPath(chart)||std::find(next.charts.begin(),next.charts.end(),chart)==next.charts.end()||next.objects.size()>=1000)throw Error("Invalid connector location or object limit");
    auto old=t->mapping;bool bound=tagBound(*t),command=old.direction==Direction::command;
    if(bound){auto& existing=object(next,old.object);if(isPlcConnector(existing.type))throw Error("Tag already has a chart connector; move the existing connector instead");if(old.role==parameter)throw Error("Parameter mappings cannot be converted into chart wires");
        if(command){const auto& d=definition(library,existing);auto v=field(d.inputs,old.name);if(!v||v->def!=0)throw Error("Direct command with a nonzero input default cannot be converted safely; keep the direct binding");if(d.kind!="signal")throw Error("Direct command to a physical solver component cannot be converted without changing cycle timing; keep the direct binding");}}

    Object o;o.type=command?"PLCOutputConnector":"PLCInputConnector";o.chart=chart;o.x=x;o.y=y;o.width=std::clamp(72.+symbol.size()*7.,120.,300.);o.height=32;
    if(!library.count(o.type))throw Error("PLC connector type missing from library");
    unsigned n=1;do{o.id=std::string(command?"PLC_Q_":"PLC_I_")+std::to_string(n++);}while(std::any_of(next.objects.begin(),next.objects.end(),[&](const auto& a){return a.id==o.id;}));
    next.objects.push_back(o);bindPlcTag(next,library,symbol,o.id,"Value",command?input:output);
    if(bound){if(command)editConnection(next,library,{o.id,"Y",old.object,old.name},true,false);else editConnection(next,library,{old.object,old.name,o.id,"X"},true,false);}
    validatePlcTags(next,library);p=std::move(next);return o.id;
}
RemovalImpact removalImpact(const Plant& p,const std::string& id){
    if(std::none_of(p.objects.begin(),p.objects.end(),[&](const auto& o){return o.id==id;}))throw Error("Object not found: "+id);
    auto incident=[&](const Link& l){return l.a==id||l.b==id;};
    return {static_cast<size_t>(std::count_if(p.links.begin(),p.links.end(),incident)),static_cast<size_t>(std::count_if(p.signals.begin(),p.signals.end(),incident)),static_cast<size_t>(std::count_if(p.plcTags.begin(),p.plcTags.end(),[&](const auto& t){return t.mapping.object==id;}))};
}
void removeEngineeringObject(Plant& p,const Library& library,const std::string& id){
    removalImpact(p,id);auto next=p;
    auto incident=[&](const Link& l){return l.a==id||l.b==id;};
    std::erase_if(next.links,incident);std::erase_if(next.signals,incident);
    for(auto& t:next.plcTags)if(t.mapping.object==id){t.mapping.object="-";t.mapping.name="-";}
    std::erase_if(next.objects,[&](const auto& o){return o.id==id;});
    validatePlcTags(next,library);p=std::move(next);
}
// Renaming is an offline transaction; never alter a deployed revision or tag identity.
void renameEngineeringObject(Plant& p,const Library& library,const std::string& oldId,const std::string& newId){
    if(!validEngineeringIdentifier(newId))throw Error("Invalid object name (use an identifier)");
    auto next=p;auto& o=object(next,oldId);
    if(oldId==newId)return;
    if(std::any_of(next.objects.begin(),next.objects.end(),[&](const Object& x){return x.id==newId;}))throw Error("Object already exists: "+newId);
    o.id=newId;
    for(auto* links:{&next.links,&next.signals})for(auto& l:*links){if(l.a==oldId)l.a=newId;if(l.b==oldId)l.b=newId;}
    for(auto& t:next.plcTags)if(t.mapping.object==oldId)t.mapping.object=newId;
    validatePlcTags(next,library);p=std::move(next);
}
void renameEngineeringChart(Plant& p,const std::string& oldPath,const std::string& newPath){
    if(oldPath=="Main"||newPath=="Main")throw Error("Main chart is reserved");
    if(!validChartPath(newPath))throw Error("Invalid chart path (names separated by /, no quotes or #)");
    if(!has(p.charts,oldPath))throw Error("Chart not found: "+oldPath);
    if(oldPath==newPath)return;
    // A chart can also be the parent of nested charts; rename the subtree as one transaction.
    if(newPath.starts_with(oldPath+"/"))throw Error("Cannot move a chart into its own subtree");
    auto next=p;auto remap=[&](std::string& path){if(path==oldPath||path.starts_with(oldPath+"/"))path=newPath+path.substr(oldPath.size());};
    std::set<std::string> paths;
    for(auto& chart:next.charts){remap(chart);if(!validChartPath(chart)||!paths.insert(chart).second)throw Error("Chart path collision: "+chart);}
    for(auto& o:next.objects)remap(o.chart);
    p=std::move(next);
}
void unbindEngineeringTag(Plant& p,const Library& library,const std::string& symbol){
    auto next=p;auto t=std::find_if(next.plcTags.begin(),next.plcTags.end(),[&](const auto& tag){return tag.symbol==symbol;});
    if(t==next.plcTags.end())throw Error("Unknown PLC tag: "+symbol);
    t->mapping.object="-";t->mapping.name="-";
    validatePlcTags(next,library);p=std::move(next);
}
// A chart template is a detached engineering copy, not a live macro instance.
ChartTemplate exportChartTemplate(const Plant& source,const Library& lib,const std::string& chart){
    if(!has(source.charts,chart))throw Error("Unknown chart");
    Plant t;std::set<std::string> ids;std::map<std::string,std::string> versions;unsigned omitted=0;
    for(auto o:source.objects)if(o.chart==chart){auto& d=definition(lib,o);o.chart="Main";if(o.in<0)o.in=d.in.def;if(o.out<0)o.out=d.out.def;if(!o.rate)o.rate=d.rate;for(auto& v:d.params)o.params.try_emplace(v.name,v.def);ids.insert(o.id);versions[o.type]=d.version;t.objects.push_back(std::move(o));}
    if(t.objects.empty())throw Error("Cannot export an empty chart template");
    t.lineVars=source.lineVars;
    auto collect=[&](const std::vector<Link>& links,bool signal){for(auto& l:links){bool a=ids.contains(l.a),b=ids.contains(l.b);if(a&&b)editConnection(t,lib,l,signal,false);else if(a!=b)++omitted;}};collect(source.links,false);collect(source.signals,true);
    std::ostringstream s;s<<"# HydraSIM chart template v1\n";for(auto& [type,version]:versions)s<<"# requires "<<type<<' '<<version<<'\n';s<<serialize(t);return {s.str(),omitted};
}
Plant instantiateChartTemplate(const Plant& base,const Library& lib,const std::string& text,const std::string& chart,const std::string& prefix){
    if(!text.starts_with("# HydraSIM chart template v1\n")&&!text.starts_with("# HydraSIM chart template v1\r\n"))throw Error("Not a HydraSIM chart template v1");
    if(prefix.empty()||prefix.size()>64||!std::isalpha(static_cast<unsigned char>(prefix.front()))||!std::all_of(prefix.begin(),prefix.end(),[](unsigned char c){return c<128&&(std::isalnum(c)||c=='_');}))throw Error("Prefix must begin with a letter and contain only letters, digits or underscore");
    if(has(base.charts,chart))throw Error("Target chart already exists; choose a new chart path");
    std::map<std::string,std::string> versions;std::istringstream lines(text);std::string line;while(std::getline(lines,line))if(line.starts_with("# requires ")){std::istringstream ss(line.substr(11));std::string type,version,extra;if(!(ss>>type>>version)||(ss>>extra)||!versions.emplace(type,version).second)throw Error("Invalid template dependency");}
    auto source=parsePlant(text);if(source.charts.size()!=1||source.objects.empty()||base.objects.size()+source.objects.size()>1000)throw Error("Expected a nonempty single-chart template within object limit");
    auto candidate=base;candidate.charts.push_back(chart);std::map<std::string,std::string> ids;std::set<std::string> used;for(auto& o:base.objects)used.insert(o.id);
    for(auto o:source.objects){auto& d=definition(lib,o);auto it=versions.find(o.type);if(it==versions.end()||it->second!=d.version)throw Error("Template component version mismatch: "+o.type);if(o.rate>1000||(d.kind!="signal"&&o.rate>1))throw Error("Invalid template rate");if(o.in<d.in.min||o.in>d.in.max||o.out<d.out.min||o.out>d.out.max)throw Error("Invalid template dimensions: "+o.id);for(auto& [key,v]:o.params){auto f=field(d.params,key);if(!f||!validParameter(*f,v))throw Error("Invalid template parameter: "+o.id+"."+key);}auto id=prefix+"_"+o.id;for(const auto& [key,v]:o.line)if(std::none_of(candidate.lineVars.begin(),candidate.lineVars.end(),[&](const auto& x){return x.name==key;}))for(const auto& x:source.lineVars)if(x.name==key)candidate.lineVars.push_back(x);if(!used.insert(id).second)throw Error("Template object ID already exists: "+id);ids.emplace(o.id,id);o.id=id;o.chart=chart;candidate.objects.push_back(std::move(o));}
    for(const auto& v:source.lineVars)if(std::none_of(candidate.lineVars.begin(),candidate.lineVars.end(),[&](const auto& x){return x.name==v.name;}))candidate.lineVars.push_back(v);auto connect=[&](const std::vector<Link>& links,bool signal){for(auto l:links){l.bends.clear();if(!ids.contains(l.a)||!ids.contains(l.b))throw Error("Template contains external endpoint");l.a=ids.at(l.a);l.b=ids.at(l.b);editConnection(candidate,lib,l,signal,false);}};connect(source.links,false);connect(source.signals,true);return parsePlant(serialize(candidate));
}
}
