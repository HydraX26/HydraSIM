#include "Model.hpp"
#include <sstream>
#include <iomanip>
#include <locale>
#include <set>
#include <algorithm>
namespace hydra {
namespace {
std::string n(double d){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<d;auto t=s.str();if(t.find_first_of(".eE")==std::string::npos)t+=".0";return t;}
// Declared connector types become real C++ types; anything that accepts several stays double.
std::string cType(const Var& v){if(v.accepts.size()==1&&v.accepts[0]=="bool")return "bool";if(v.accepts.size()==1&&v.accepts[0]=="int32")return "std::int32_t";if(v.accepts.size()==1&&v.accepts[0]=="word")return "std::uint16_t";if(v.accepts.size()==1&&v.accepts[0]=="dword")return "std::uint32_t";return "double";}
std::string cString(const std::string& v){std::string r="\"";for(char c:v){if(c=='"'||c=='\\')r+='\\';if(c=='\n'){r+="\\n";continue;}if(c=='\r')continue;r+=c;}return r+"\"";}
bool textual(const Var& v){return v.dtype=="text"||v.dtype=="characteristic";}
bool usesSimit(const Definition& d){if(d.language=="simit")return true;for(const auto& v:d.params)if(textual(v))return true;return false;}
void fields(std::ostringstream& s,const char* type,const std::vector<Var>& v){s<<"struct "<<type<<" {\n";for(auto& x:v){if(textual(x)){s<<(x.dtype=="text"?" simit::Text ":" simit::Characteristic ")<<x.name<<"{"<<cString(x.text)<<"};\n";continue;}const auto t=cType(x);s<<' '<<t<<' '<<x.name<<'=';if(t=="bool")s<<(x.def!=0?"true":"false");else if(t!="double")s<<static_cast<long long>(x.def);else s<<n(x.def);s<<";\n";}s<<"};\n";}
std::string asDouble(const std::string& expr){return "static_cast<double>("+expr+")";}
std::string tag(std::size_t i){return "m.o"+std::to_string(i);}
int indexOfObject(const Plant& p,const std::string& id){for(std::size_t i=0;i<p.objects.size();++i)if(p.objects[i].id==id)return int(i);return -1;}
bool hasLineOutput(const Definition& d){for(const auto& v:d.outputs)if(pinType(v)=="line")return true;return false;}
// The double expression feeding a signal link, or "" when a whole line is passed to a line input.
std::string linkSource(const Plant& p,const Library& lib,const Link& l){
    const int j=indexOfObject(p,l.a);const auto& d=lib.at(p.objects[j].type);
    if(!l.pick.empty()){const auto names=lineFields(p);const auto at=std::find(names.begin(),names.end(),l.pick)-names.begin();return "m.rec"+std::to_string(j)+"["+std::to_string(at)+"]";}
    if(lineOutput(d,l.pa))return {};
    return asDouble(tag(j)+".out."+l.pa);
}
std::string linkCopy(const Plant& p,const Library& lib,const Link& l,int target){
    const auto source=linkSource(p,lib,l);
    // m.fix[k]: the input was disconnected (SIMIT signal splitter / script FIX) and keeps the value written to it.
    const auto k=std::to_string(&l-p.signals.data());
    return source.empty()?std::string{}:"if(!m.fix["+k+"]) hydra::assign("+tag(target)+".in."+l.pb+","+source+");\n";
}
std::string pinArrays(const Plant& p,const Library& lib,int index,const std::string& object){
    const auto& o=p.objects[index];const auto& d=lib.at(o.type);std::ostringstream s;
    auto kind=[](const std::string& t){return t=="bool"?"hydra::type::boolean":t=="int32"?"hydra::type::int32":t=="word"?"hydra::type::word":t=="dword"?"hydra::type::dword":"hydra::type::real";};
    const auto names=lineFields(p);
    for(const bool out:{false,true}){const auto& vars=out?d.outputs:d.inputs;std::ostringstream lines,pins;
        for(const auto& v:vars){bool connected=false;std::string type=pinType(v),line;
            for(const auto& l:p.signals){if(out&&l.a==o.id&&l.pa==v.name)connected=true;if(!out&&l.b==o.id&&l.pb==v.name){connected=true;const int j=indexOfObject(p,l.a);const auto& source=lib.at(p.objects[j].type);
                    if(!l.pick.empty())type="float";else if(lineOutput(source,l.pa)){line="line_"+v.name;lines<<"const std::array<hydra::LineValue,"<<names.size()<<"> "<<line<<"{{";for(std::size_t f=0;f<names.size();++f)lines<<"{\""<<names[f]<<"\",m.rec"<<j<<'['<<f<<"]},";lines<<"}}; ";}
                    else for(const auto& y:source.outputs)if(y.name==l.pa)type=pinType(y);}}
            for(const auto& tag:p.plcTags)if(tag.mapping.object==o.id&&tag.mapping.name==v.name&&tag.mapping.role==unsigned(out?hydra::output:hydra::input))connected=true;
            pins<<"{\""<<v.name<<"\","<<asDouble(object+(out?".out.":".in.")+v.name)<<','<<(signalPinExists(d,v.name,out,o.in,o.out)?"true":"false")<<','<<(connected?"true":"false")<<','<<kind(type);if(!line.empty())pins<<','<<line;pins<<"},";}
        s<<lines.str()<<"const std::array<hydra::PinSample,"<<vars.size()<<"> "<<(out?"outputPins":"pins")<<"{{"<<pins.str()<<"}}; ";}
    return s.str();
}
struct F {std::string id,name,schema,expr;int role;bool tune;double lo,hi;bool enumerated;std::string type="double";};
}
std::string generate(const Plan& plan,const Library& lib){
    const auto& p=plan.plant;std::ostringstream s;s.imbue(std::locale::classic());
    s<<"#include \"HydraABI.hpp\"\n#include \"HydraKernel.hpp\"\n#include <new>\n#include <exception>\n#include <string>\n#include <cstring>\n#include <algorithm>\n#include <cmath>\n#include <cstdio>\n#include <cstdint>\nusing hydra::Context;\nusing hydra::BranchLaw;\n";
    std::set<std::string> types;for(auto& o:p.objects)types.insert(o.type);
    for(auto& t:types)if(usesSimit(lib.at(t))){s<<"#include \"SimitRuntime.hpp\"\n";break;}
    for(auto& t:types){auto& d=lib.at(t);s<<"namespace component_"<<t<<" {\n";fields(s,"Parameters",d.params);fields(s,"State",d.states);fields(s,"Inputs",d.inputs);fields(s,"Outputs",d.outputs);s<<"}\n#include \"component_"<<t<<".hpp\"\n";if(d.kind=="signal")s<<"namespace component_"<<t<<" { template<class... A> inline void initialize(const A&...) {} }\n";}
    s<<"namespace {\n";
    for(size_t i=0;i<p.objects.size();++i){auto& o=p.objects[i];s<<"struct Object"<<i<<" { component_"<<o.type<<"::Parameters par; component_"<<o.type<<"::State st; component_"<<o.type<<"::Inputs in; component_"<<o.type<<"::Outputs out; };\n";}
    s<<"struct Model { double time=0; bool pressureInitialized=false; const char* err=\"\"; hydra::TraceCallback trace=nullptr; void* traceUser=nullptr;\n";
    for(size_t i=0;i<p.objects.size();++i)s<<" Object"<<i<<" o"<<i<<";\n";
    for(int i:plan.order)s<<" hydra::RateClock clock"<<i<<";\n";
    const std::size_t variables=p.lineVars.size(),recordSize=lineFields(p).size();
    for(size_t i=0;i<p.objects.size();++i){const auto& d=lib.at(p.objects[i].type);
        if(d.kind=="boundary")s<<" std::array<double,"<<variables<<"> supply"<<i<<"{};\n";
        if(d.kind=="tank")s<<" std::array<double,"<<variables<<"> content"<<i<<"{}, share"<<i<<"{};\n";
        if(hasLineOutput(d))s<<" std::array<double,"<<recordSize<<"> rec"<<i<<"{};\n";}
    s<<" std::array<std::array<double,"<<plan.nodeCount<<">,"<<variables<<"> line{};\n";
    s<<" std::array<double,"<<plan.nodeCount<<"> pressure{};\n std::array<double,"<<plan.nodeCount<<"> temperature{};\n std::array<unsigned char,"<<std::max<std::size_t>(1,p.signals.size())<<"> fix{};\n};\nstruct Storage { Model current, candidate; hydra::NetworkWorkspace<"<<plan.nodeCount<<","<<plan.branches.size()<<"> network; };\nvoid* create() { try { auto* ptr=new Storage(); auto& m=ptr->current; (void)m; m.temperature.fill("<<n(p.temperature)<<");\n";
    for(size_t i=0;i<p.objects.size();++i)for(auto& [k,v]:p.objects[i].params)s<<tag(i)<<".par."<<k<<"="<<n(v)<<";\n";
    for(size_t i=0;i<p.objects.size();++i)for(auto& [k,v]:p.objects[i].texts){const auto& d=lib.at(p.objects[i].type);auto it=std::find_if(d.params.begin(),d.params.end(),[&](auto& x){return x.name==k&&textual(x);});if(it!=d.params.end())s<<tag(i)<<".par."<<k<<"="<<(it->dtype=="text"?"simit::Text(":"simit::Characteristic(")<<cString(v)<<");\n";}
    for(std::size_t v=0;v<variables;++v){const auto& var=p.lineVars[v];s<<"m.line["<<v<<"].fill("<<n(var.def)<<");\n";
        for(size_t i=0;i<p.objects.size();++i){const auto& o=p.objects[i];const auto& d=lib.at(o.type);const auto it=o.line.find(var.name);const double value=it==o.line.end()?var.def:it->second;
            if(d.kind=="boundary")s<<"m.supply"<<i<<'['<<v<<"]="<<n(value)<<";\n";
            if(d.kind=="tank")s<<"m.content"<<i<<'['<<v<<"]="<<n(value)<<"; m.share"<<i<<'['<<v<<"]=1;\n";}}
    // SIMIT-style initialization: a component may define initialize(in,out,par,st,ctx); others use the no-op fallback.
    {bool any=false;for(size_t i=0;i<p.objects.size();++i)if(lib.at(p.objects[i].type).kind=="signal"){if(!any){s<<"{ Context ctx{"<<n(p.density)<<","<<n(p.viscosity)<<",0.0,0.0,m.trace,m.traceUser}; (void)ctx;\n";any=true;}auto t=tag(i);s<<"ctx.object=\""<<p.objects[i].id<<"\"; component_"<<p.objects[i].type<<"::initialize("<<t<<".in,"<<t<<".out,"<<t<<".par,"<<t<<".st,ctx);\n";}if(any)s<<"}\n";}
    s<<"return ptr; } catch(...) {return nullptr;} }\nvoid destroy(void* p){delete static_cast<Storage*>(p);}\n";
    s<<"int stepImpl(Model& m,Storage& storage,double dt) { m.err=\"\"; if(!std::isfinite(dt)||dt<0||!std::isfinite(m.time+dt)) {m.err=\"Invalid time step\";return 0;} Context ctx{"<<n(p.density)<<","<<n(p.viscosity)<<",m.time,dt,m.trace,m.traceUser}; ctx.temperature="<<n(p.temperature)<<"; ctx.specificHeat="<<n(p.specificHeat)<<"; ctx.thermalConductivity="<<n(p.thermalConductivity)<<"; (void)ctx;\n";
    // Capture physical command inputs before solving; signal-to-physical feedback is a documented one-tick delay.
    for(auto& l:p.signals)for(size_t i=0;i<p.objects.size();++i)if(p.objects[i].id==l.b&&lib.at(p.objects[i].type).kind!="signal")for(size_t j=0;j<p.objects.size();++j)if(p.objects[j].id==l.a)s<<linkCopy(p,lib,l,int(i));
    for(size_t i=0;i<p.objects.size();++i){auto& d=lib.at(p.objects[i].type);if(d.kind=="signal")continue;s<<"const std::array<hydra::InputSample,"<<d.inputs.size()<<"> commands"<<i<<"{{";for(auto& v:d.inputs)s<<"{\""<<v.name<<"\","<<asDouble(tag(i)+".in."+v.name)<<"},";s<<"}};\n";}
    s<<"std::array<bool,"<<plan.nodeCount<<"> fixed{}; auto& pressure=m.pressure; std::array<hydra::Edge,"<<plan.branches.size()<<"> edges{}; std::array<double,"<<plan.branches.size()<<"> flow{};\n";
    for(size_t i=0;i<p.objects.size();++i){auto& o=p.objects[i];auto& d=lib.at(o.type);if(d.kind!="tank"&&d.kind!="boundary")continue;
        s<<"ctx.object=\""<<o.id<<"\"; ctx.inCount="<<o.in<<"; ctx.outCount="<<o.out<<"; ctx.ports={}; ctx.inputs=commands"<<i<<"; m.err=\""<<o.id<<": pressure/temperature boundary calculation\"; ";
        for(size_t j=0;j<(d.separatePorts?plan.nodes[i].size():1);++j){int node=plan.nodes[i][j];s<<"fixed["<<node<<"]=true; pressure["<<node<<"]=component_"<<o.type<<"::"<<(d.separatePorts?"pressureAt":"pressure")<<"("<<tag(i)<<".par,"<<tag(i)<<".st,ctx";if(d.separatePorts)s<<","<<j;s<<"); if(!std::isfinite(pressure["<<node<<"])) return 0; m.temperature["<<node<<"]=hydra::nodeTemperature("<<tag(i)<<".par,"<<tag(i)<<".st,ctx,"<<j<<");\n";for(std::size_t v=0;v<variables;++v)s<<"m.line["<<v<<"]["<<node<<"]=m."<<(d.kind=="tank"?"content":"supply")<<i<<'['<<v<<"];\n";}
        if(d.kind=="tank")s<<"const double before"<<i<<"=hydra::inventory("<<tag(i)<<".par,"<<tag(i)<<".st); (void)before"<<i<<";\n";}
    for(size_t k=0;k<plan.branches.size();++k){int i=plan.branches[k];auto& o=p.objects[i];s<<"ctx.object=\""<<o.id<<"\"; ctx.inCount=1; ctx.outCount=1; ctx.ports={}; ctx.inputs=commands"<<i<<"; m.err=\""<<o.id<<": branch calculation\"; edges["<<k<<"]={"<<plan.nodes[i][0]<<","<<plan.nodes[i][1]<<",component_"<<o.type<<"::law("<<tag(i)<<".par,"<<tag(i)<<".st,ctx)};\n";}
    s<<"if(!m.pressureInitialized) hydra::seedNetwork(fixed,pressure,edges,storage.network); auto report=hydra::solveNetwork(fixed,pressure,edges,flow,storage.network,{"<<p.solverIterations<<","<<n(p.solverAbsolute)<<","<<n(p.solverRelative)<<"}); if(report.status!=hydra::SolveStatus::success){m.err=hydra::solveMessage(report.status); if(m.trace){char details[256];std::snprintf(details,sizeof(details),\"%s; iterations=%u; residual m3/s=%.9g\",m.err,report.iterations,report.residual);m.trace(m.traceUser,3,\"HydraulicSolver\",details);}return 0;} m.pressureInitialized=true;\n";
    s<<"std::array<hydra::ThermalLaw,"<<plan.branches.size()<<"> thermal{}; std::array<double,"<<plan.branches.size()<<"> delivered{};\n";
    for(size_t k=0;k<plan.branches.size();++k){int i=plan.branches[k];auto& o=p.objects[i];s<<"ctx.object=\""<<o.id<<"\"; ctx.inCount=1; ctx.outCount=1; ctx.ports={}; ctx.inputs=commands"<<i<<"; m.err=\""<<o.id<<": thermal law\"; thermal["<<k<<"]=hydra::branchThermal("<<tag(i)<<".par,"<<tag(i)<<".st,ctx,flow["<<k<<"]);\n";}
    s<<"if(!hydra::transportHeat(fixed,m.temperature,edges,flow,thermal,delivered,storage.network)){m.err=\"Thermal solver: invalid temperature or flow island without temperature reference\";if(m.trace)m.trace(m.traceUser,3,\"ThermalSolver\",m.err);return 0;}\n";
    s<<"std::array<std::array<double,"<<plan.branches.size()<<">,"<<variables<<"> carried{};\n";
    for(std::size_t v=0;v<variables;++v){const auto& var=p.lineVars[v];
        if(var.dominant){s<<"hydra::transportDominant(fixed,m.line["<<v<<"],edges,flow,carried["<<v<<"]);\n";continue;}
        s<<"{ std::array<hydra::ThermalLaw,"<<plan.branches.size()<<"> laws{}; ";
        for(size_t k=0;k<plan.branches.size();++k){int i=plan.branches[k];s<<"ctx.object=\""<<p.objects[i].id<<"\"; ctx.inputs=commands"<<i<<"; laws["<<k<<"]=hydra::branchLine("<<tag(i)<<".par,"<<tag(i)<<".st,ctx,flow["<<k<<"],\""<<var.name<<"\"); ";}
        s<<"if(!hydra::transportHeat(fixed,m.line["<<v<<"],edges,flow,laws,carried["<<v<<"],storage.network,false)){m.err=\"Line variable "<<var.name<<": flow island without a supply value\";return 0;} }\n";}
    for(size_t k=0;k<plan.branches.size();++k){int i=plan.branches[k];auto& o=p.objects[i];auto t=tag(i);auto a=plan.nodes[i][0],b=plan.nodes[i][1];s<<"{ std::array<hydra::PortSample,2> samples{{{pressure["<<a<<"],flow["<<k<<"],true,flow["<<k<<"]<0?delivered["<<k<<"]:m.temperature["<<a<<"]},{pressure["<<b<<"],-flow["<<k<<"],true,flow["<<k<<"]>0?delivered["<<k<<"]:m.temperature["<<b<<"]}}}; ctx.object=\""<<o.id<<"\"; ctx.inCount=1; ctx.outCount=1; ctx.ports=samples; ctx.inputs=commands"<<i<<"; m.err=\""<<o.id<<": branch update\"; component_"<<o.type<<"::update("<<t<<".par,"<<t<<".st,"<<t<<".out,ctx,pressure["<<a<<"],pressure["<<b<<"],flow["<<k<<"]); ctx.ports={}; }\n";}
    for(size_t i=0;i<p.objects.size();++i){auto& o=p.objects[i];auto& d=lib.at(o.type);auto t=tag(i);if(d.kind=="tank"||d.kind=="boundary"||d.kind=="junction") {int node=plan.nodes[i][0];s<<"{ std::array<hydra::PortSample,"<<plan.portBranch[i].size()<<"> samples{}; double net=0; ";for(size_t j=0;j<plan.portBranch[i].size();++j){int k=plan.portBranch[i][j],nd=plan.nodes[i][j];s<<"samples["<<j<<"]={pressure["<<nd<<"],";if(k){s<<(k<0?"-":"")<<"flow["<<std::abs(k)-1<<"],true,m.temperature["<<nd<<"]}; if(samples["<<j<<"].flowIntoObject>0) samples["<<j<<"].temperature=delivered["<<std::abs(k)-1<<"]; ";}else s<<"0,false,m.temperature["<<nd<<"]}; ";s<<"net+=samples["<<j<<"].flowIntoObject; ";}s<<"ctx.object=\""<<o.id<<"\"; ctx.inCount="<<o.in<<"; ctx.outCount="<<o.out<<"; ctx.ports=samples; ctx.inputs=commands"<<i<<"; m.err=\""<<o.id<<": node update\"; component_"<<o.type<<"::update("<<t<<".par,"<<t<<".st,"<<t<<".out,ctx,pressure["<<node<<"],net); ctx.ports={}; }\n";}}
    // Storage mixing, then the values each line tap reports this cycle.
    auto intoPort=[&](std::size_t i,std::size_t j){const int k=plan.portBranch[i][j];return k?std::string(k<0?"-":"")+"flow["+std::to_string(std::abs(k)-1)+"]":std::string("0.0");};
    for(size_t i=0;i<p.objects.size();++i){const auto& d=lib.at(p.objects[i].type);if(d.kind!="tank"||!variables)continue;
        s<<"if(dt>0){ const double after=hydra::inventory("<<tag(i)<<".par,"<<tag(i)<<".st); ";
        for(std::size_t v=0;v<variables;++v){std::size_t count=0;for(std::size_t j=0;j<plan.portBranch[i].size();++j)if(plan.portBranch[i][j])++count;
            s<<"{ const std::array<hydra::Inflow,"<<count<<"> in{{";for(std::size_t j=0;j<plan.portBranch[i].size();++j){const int k=plan.portBranch[i][j];if(k)s<<"{std::max(0.0,"<<intoPort(i,j)<<")*dt,carried["<<v<<"]["<<std::abs(k)-1<<"]},";}
            s<<"}}; hydra::mixStorage(m.content"<<i<<'['<<v<<"],m.share"<<i<<'['<<v<<"],"<<(p.lineVars[v].dominant?"true":"false")<<",before"<<i<<",after,in); } ";}
        s<<"}\n";}
    for(size_t i=0;i<p.objects.size();++i){const auto& d=lib.at(p.objects[i].type);if(!hasLineOutput(d))continue;
        std::string pressure,temperature,q,values;
        if(d.kind=="branch"){const auto k=std::find(plan.branches.begin(),plan.branches.end(),int(i))-plan.branches.begin();const auto a=std::to_string(plan.nodes[i][0]),b=std::to_string(plan.nodes[i][1]),at=std::to_string(k);
            pressure="0.5*(pressure["+a+"]+pressure["+b+"])";temperature="delivered["+at+"]";q="flow["+at+"]";for(std::size_t v=0;v<variables;++v)values+=",carried["+std::to_string(v)+"]["+at+"]";}
        else{const auto node=std::to_string(plan.nodes[i][0]);pressure="pressure["+node+"]";temperature="m.temperature["+node+"]";q="0.0";for(std::size_t j=0;j<plan.portBranch[i].size();++j)q+="+("+intoPort(i,j)+")";
            for(std::size_t v=0;v<variables;++v)values+=d.kind=="tank"?",m.content"+std::to_string(i)+"["+std::to_string(v)+"]":",m.line["+std::to_string(v)+"]["+node+"]";}
        s<<"m.rec"<<i<<"={"<<pressure<<','<<temperature<<','<<q<<",("<<q<<")*ctx.density,ctx.density"<<values<<"};\n";}
    for(int i:plan.order){auto& o=p.objects[i];unsigned rate=o.rate?o.rate:lib.at(o.type).rate;s<<"{ double effective=0; if(m.clock"<<i<<".due("<<rate<<",dt,effective)){ctx.dt=effective;ctx.time=m.time+dt-effective;\n";for(auto& l:p.signals)if(l.b==o.id){s<<linkCopy(p,lib,l,i);}auto t=tag(i);s<<"ctx.object=\""<<o.id<<"\"; ctx.inCount="<<o.in<<"; ctx.outCount="<<o.out<<"; ctx.ports={}; ctx.inputs={}; "<<pinArrays(p,lib,i,t)<<"ctx.pins=pins; ctx.outputPins=outputPins; m.err=\""<<o.id<<": signal calculation\"; component_"<<o.type<<"::calculate("<<t<<".in,"<<t<<".out,"<<t<<".par,"<<t<<".st,ctx); ctx.pins={}; ctx.outputPins={}; } }\n";}
    std::vector<F> f;
    for(size_t i=0;i<p.objects.size();++i){auto& o=p.objects[i];auto& d=lib.at(o.type);auto t=tag(i);auto add=[&](const std::vector<Var>& vs,int role,const std::string& part){for(auto& v:vs)if(pinType(v)!="line"&&!textual(v)&&!v.complex)f.push_back({o.id,v.name,d.name+":"+d.version,t+"."+part+"."+v.name,role,v.online,v.min,v.max,!v.choices.empty(),cType(v)});};add(d.params,1,"par");add(d.states,2,"st");add(d.inputs,3,"in");add(d.outputs,4,"out");
        const auto names=lineFields(p);const auto schema=d.name+":"+d.version;const auto at=std::to_string(i);
        if(hasLineOutput(d))for(std::size_t k=0;k<names.size();++k)f.push_back({o.id,"Line_"+names[k],schema,"m.rec"+at+"["+std::to_string(k)+"]",4,false,-1e100,1e100,false});
        for(std::size_t v=0;v<variables;++v){const auto& var=p.lineVars[v];const double hi=var.choices.empty()?1e100:double(var.choices.size()-1),lo=var.choices.empty()?-1e100:0;
            if(d.kind=="boundary")f.push_back({o.id,"Line_"+var.name,schema,"m.supply"+at+"["+std::to_string(v)+"]",1,true,lo,hi,!var.choices.empty()});
            if(d.kind=="tank")f.push_back({o.id,"Line_"+var.name,schema,"m.content"+at+"["+std::to_string(v)+"]",2,false,lo,hi,!var.choices.empty()});}}
    for(auto& v:f)s<<"if(!std::isfinite("<<asDouble(v.expr)<<")){m.err=\"Non-finite value: "<<v.id<<"."<<v.name<<"\";return 0;}\n";
    s<<"m.time+=dt; m.err=\"\"; return 1; }\nint step(void* p,double dt){auto& storage=*static_cast<Storage*>(p);auto& m=storage.current; auto& candidate=storage.candidate; try { candidate=m; if(!stepImpl(candidate,storage,dt)){m.err=candidate.err;return 0;} m=std::move(candidate);return 1;} catch(const std::exception& e){if(m.trace)m.trace(m.traceUser,3,candidate.err,e.what());m.err=\"Component exception; see trace\";return 0;} catch(...){m.err=\"Component exception\";return 0;}}\n";
    // The SDK requires dt==0 safe implementations; stateful integration must not advance.
    s<<"int refresh(void* p){return step(p,0);}\ndouble time(const void* p){return static_cast<const Storage*>(p)->current.time;}\nint setTime(void* p,double t){if(!std::isfinite(t)||t<0)return 0;static_cast<Storage*>(p)->current.time=t;return 1;}\n";
    s<<"int get(const void* p,std::uint32_t i,double* v){if(!v)return 0;const auto& m=static_cast<const Storage*>(p)->current;(void)m;switch(i){\n";for(size_t i=0;i<f.size();++i)s<<"case "<<i<<": *v="<<asDouble(f[i].expr)<<";return 1;\n";s<<"default:return 0;}}\nint set(void* p,std::uint32_t i,double v){if(!std::isfinite(v))return 0;auto& m=static_cast<Storage*>(p)->current;(void)m;switch(i){\n";
    for(size_t i=0;i<f.size();++i)if(f[i].role!=4){s<<"case "<<i<<": ";if(f[i].role==1)s<<"if(v<"<<n(f[i].lo)<<"||v>"<<n(f[i].hi)<<")return 0; ";if(f[i].enumerated)s<<"if(std::floor(v)!=v)return 0; ";if(f[i].type=="bool")s<<"if(v!=0&&v!=1)return 0; ";if(f[i].type=="std::int32_t")s<<"if(std::floor(v)!=v||v<-2147483648.0||v>2147483647.0)return 0; ";if(f[i].type=="std::uint16_t")s<<"if(std::floor(v)!=v||v<0||v>65535.0)return 0; ";if(f[i].type=="std::uint32_t")s<<"if(std::floor(v)!=v||v<0||v>4294967295.0)return 0; ";s<<"hydra::assign("<<f[i].expr<<",v);return 1;\n";}
    s<<"default:return 0;}}\n";
    s<<"const char* error(const void* p){return static_cast<const Storage*>(p)->current.err;}\nvoid setTrace(void* p,hydra::TraceCallback cb,void* user){auto& m=static_cast<Storage*>(p)->current;m.trace=cb;m.traceUser=user;}\n";
    if(!f.empty()){s<<"const hydra::Field fields[]={\n";for(auto& v:f)s<<"{\""<<v.id<<"\",\""<<v.name<<"\",\""<<v.schema<<"\","<<v.role<<","<<v.tune<<","<<n(v.lo)<<","<<n(v.hi)<<"},\n";s<<"};\n";}
    s<<"int copyState(void* dst,const void* src){if(!dst||!src)return 0;auto& d=static_cast<Storage*>(dst)->current;auto& a=static_cast<const Storage*>(src)->current;auto cb=d.trace;auto user=d.traceUser;d=a;d.trace=cb;d.traceUser=user;d.err=\"\";return 1;}\n";
    s<<"int fix(void* p,std::uint32_t i,int on){if(!p)return 0;auto& m=static_cast<Storage*>(p)->current;(void)m;switch(i){\n";
    for(size_t i=0;i<f.size();++i)if(f[i].role==3){s<<"case "<<i<<":";for(size_t k=0;k<p.signals.size();++k)if(p.signals[k].b==f[i].id&&p.signals[k].pb==f[i].name)s<<" m.fix["<<k<<"]=on!=0;";s<<" return 1;\n";}
    s<<"default:return 0;}}\n";
    s<<"const hydra::Api api={hydra::abi_version,sizeof(hydra::Api),"<<f.size()<<","<<(f.empty()?"nullptr":"fields")<<",create,destroy,refresh,step,time,setTime,get,set,error,setTrace,copyState,fix};\n}\nHYDRA_EXPORT const hydra::Api* HydraGetApi(){return &api;}\n";return s.str();
}
std::string probeSource(const Definition& d){ // Native default smoke test; not a full hydraulic plant test.
    std::ostringstream s;s<<"#include \"HydraABI.hpp\"\n#include \"HydraKernel.hpp\"\n#include <cmath>\n#include <exception>\n#include <cstdio>\n#include <stdexcept>\n"<<(usesSimit(d)?"#include \"SimitRuntime.hpp\"\n":"")<<"using hydra::Context; using hydra::BranchLaw;\nnamespace component_"<<d.name<<" {\n";
    fields(s,"Parameters",d.params);fields(s,"State",d.states);fields(s,"Inputs",d.inputs);fields(s,"Outputs",d.outputs);
    s<<"}\n#include \"component_"<<d.name<<".hpp\"\nusing namespace component_"<<d.name<<";\nnamespace {char probeError[512]{};}\nHYDRA_EXPORT const char* HydraProbeError(){return probeError;}\nHYDRA_EXPORT int HydraProbe(){try{ Parameters p{};State st{};Inputs in{};Outputs out{};Context c{1000,.001,0,0}; (void)in;";
    s<<"const std::array<hydra::InputSample,"<<d.inputs.size()<<"> commands{{";for(auto& v:d.inputs)s<<"{\""<<v.name<<"\","<<asDouble("in."+v.name)<<"},";s<<"}};c.inputs=commands;c.inCount="<<(d.kind=="branch"?1:d.in.def)<<";c.outCount="<<(d.kind=="branch"?1:d.out.def)<<";";
    s<<"for(double dt:{0.0,0.01}){c.dt=dt;";
    if(d.kind=="signal"){s<<"{ const std::array<hydra::PinSample,"<<d.inputs.size()<<"> pins{{";for(auto& v:d.inputs)s<<"{\""<<v.name<<"\","<<asDouble("in."+v.name)<<','<<(signalPinExists(d,v.name,false,-1,-1)?"true":"false")<<",false},";s<<"}};c.pins=pins;calculate(in,out,p,st,c);c.pins={};}";}
    else if(d.kind=="branch")s<<"auto l=law(p,st,c);double q=0,deriv=0;if(!hydra::evaluateBranch(l,28675,q,deriv))throw std::runtime_error(\"Invalid branch law\");std::array<hydra::PortSample,2> samples{{{130000,q,true},{101325,-q,true}}};auto thermal=hydra::branchThermal(p,st,c,q); if(q>0)samples[1].temperature=thermal.retention*c.temperature+thermal.offset;else if(q<0)samples[0].temperature=thermal.retention*c.temperature+thermal.offset; if(!std::isfinite(thermal.retention)||thermal.retention<0||thermal.retention>1||!std::isfinite(thermal.offset)||samples[0].temperature<=0||samples[1].temperature<=0||!std::isfinite(samples[0].temperature)||!std::isfinite(samples[1].temperature))throw std::runtime_error(\"Invalid thermal law\"); c.ports=samples;update(p,st,out,c,130000,101325,q);";
    else {s<<"double p0="<<(d.kind=="junction"?"101325":d.separatePorts?"pressureAt(p,st,c,0)":"pressure(p,st,c)")<<";if(!std::isfinite(p0))throw std::runtime_error(\"Invalid pressure\");std::array<hydra::PortSample,"<<(d.kind=="boundary"?1:d.in.def+d.out.def)<<"> samples{};for(auto& port:samples){port.pressure=p0;port.temperature=c.temperature;}c.ports=samples;update(p,st,out,c,p0,0);";}
    for(auto& x:d.states)s<<"if(!std::isfinite("<<asDouble("st."+x.name)<<"))throw std::runtime_error(\"Nonfinite state: "<<x.name<<"\");";
    for(auto& x:d.outputs)s<<"if(!std::isfinite("<<asDouble("out."+x.name)<<"))throw std::runtime_error(\"Nonfinite output: "<<x.name<<"\");";
    s<<"c.time+=dt;c.ports={};}probeError[0]=0;return 1;}catch(const std::exception& e){std::snprintf(probeError,sizeof(probeError),\"%s\",e.what());return 0;}catch(...){std::snprintf(probeError,sizeof(probeError),\"Unknown component exception\");return 0;}}\n";return s.str();
}
}
