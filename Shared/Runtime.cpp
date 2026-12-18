#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Runtime.hpp"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <chrono>
#include <thread>
#include <cmath>
#include <algorithm>
#include <tuple>
#include <map>
#include <sstream>
#include <iomanip>
#include <locale>
namespace hydra {
namespace {
#ifdef _WIN32
using LibraryHandle=HMODULE;
LibraryHandle loadDll(const fs::path& p){return LoadLibraryExW(p.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);}
GetApi getApi(LibraryHandle h){return reinterpret_cast<GetApi>(GetProcAddress(h,"HydraGetApi"));}
void closeDll(LibraryHandle h){FreeLibrary(h);}
#else
using LibraryHandle=void*;
LibraryHandle loadDll(const fs::path& p){return dlopen(p.c_str(),RTLD_NOW|RTLD_LOCAL);}
GetApi getApi(LibraryHandle h){return reinterpret_cast<GetApi>(dlsym(h,"HydraGetApi"));}
void closeDll(LibraryHandle h){dlclose(h);}
#endif
void componentTrace(void* user,std::uint32_t level,const char* object,const char* message){
    try{if(!user)return;auto& t=*static_cast<Trace*>(user);t.log(static_cast<Severity>(std::min(level,3u)),std::string("Component/")+(object?object:"?"),message?message:"");}catch(...){}
} }
struct Runtime::Module {LibraryHandle dll=nullptr;const Api* api=nullptr;void* model=nullptr;BuildArtifact artifact;double lastCycleMs=0,maxCycleMs=0;std::uint64_t cycles=0,overruns=0,omitted=0;double load=0,nextBacktrack=0;bool overloaded=false;std::map<std::string,void*> saved;std::vector<std::pair<double,void*>> backtracks;
    void dropBacktracks(){for(auto& [t,p]:backtracks)api->destroy(p);backtracks.clear();nextBacktrack=0;}
    ~Module(){for(auto& [name,p]:saved)api->destroy(p);for(auto& [t,p]:backtracks)api->destroy(p);if(model&&api)api->destroy(model);if(dll)closeDll(dll);}};
Runtime::Runtime(Trace& t):trace_(t),coupling_(t),server_(coupling_,t),thread_([this]{worker();}){}
Runtime::~Runtime(){{std::lock_guard lock(mutex_);stop_=true;running_=false;}cv_.notify_all();thread_.join();}
void Runtime::load(const BuildArtifact& a){trace_.log(Severity::info,"Deployment","Preparing "+a.revision);auto candidate=std::make_unique<Module>();candidate->artifact=a;candidate->dll=loadDll(a.dll);if(!candidate->dll)throw Error("Cannot load native runtime module: "+a.dll.string());auto get=getApi(candidate->dll);if(!get)throw Error("Missing HydraGetApi export");candidate->api=get();auto api=candidate->api;if(!api||api->abi!=abi_version||api->size!=sizeof(Api)||!api->create||!api->destroy||!api->step||!api->refresh||!api->time||!api->setTime||!api->get||!api->set||!api->error||!api->setTrace||!api->copyState||!api->fix||(api->fieldCount&&!api->fields))throw Error("Incompatible runtime ABI");candidate->model=api->create();if(!candidate->model)throw Error("Runtime allocation failed");api->setTrace(candidate->model,componentTrace,&trace_);std::lock_guard lock(mutex_);unsigned migrated=0;
    if(active_){auto old=active_->api;std::map<std::tuple<std::string,std::string,std::string>,double> values;for(unsigned i=0;i<old->fieldCount;++i){auto& f=old->fields[i];double v=0;if(f.role==state&&old->get(active_->model,i,&v))values[{f.object,f.name,f.schema}]=v;}for(unsigned i=0;i<api->fieldCount;++i){auto& f=api->fields[i];if(f.role!=state)continue;auto it=values.find({f.object,f.name,f.schema});if(it!=values.end()){if(!api->set(candidate->model,i,it->second))throw Error("State migration failed");++migrated;}}if(!api->setTime(candidate->model,old->time(active_->model)))throw Error("Time migration failed");}
    if(!api->refresh(candidate->model))throw Error(std::string("Candidate rejected; old revision retained: ")+api->error(candidate->model));
    clearCouplingLocked();clearExperimentLocked();active_.swap(candidate);trace_.log(Severity::info,"Deployment","Activated "+a.revision+"; migrated "+std::to_string(migrated)+" state fields; offline parameters authoritative; rate clocks reset");cv_.notify_all();}
void Runtime::publishCoupling(bool applied,bool failed){if(mapped_.empty())return;feedback_.clear();auto& m=*active_;for(auto i:mapped_){double v=0;if(m.api->get(m.model,i,&v))feedback_.emplace_back(i,v);}coupling_.publish(feedback_,applied,failed);}
void Runtime::clearCouplingLocked(){server_.stop();coupling_.clear();mapped_.clear();commands_.clear();oldCommands_.clear();feedback_.clear();}
void Runtime::clearCoupling(){std::lock_guard lock(mutex_);clearCouplingLocked();}
void Runtime::configureCoupling(const std::vector<Mapping>& maps){std::lock_guard lock(mutex_);configureCouplingLocked(maps);}
void Runtime::configureProjectCoupling(){std::lock_guard lock(mutex_);if(!active_)throw Error("Load a project revision first");auto& a=active_->artifact;validatePlcTags(a.plant,a.library);std::vector<Mapping> maps;for(auto& t:a.plant.plcTags){if(!tagBound(t))throw Error("Assign PLC tag before activation: "+t.symbol);maps.push_back(t.mapping);}configureCouplingLocked(maps);}
void Runtime::configureCouplingLocked(const std::vector<Mapping>& maps){if(!active_||running_)throw Error("Load a plant and pause before configuring coupling");if(server_.listening())throw Error("Stop Modbus before changing mappings");auto& m=*active_;auto a=m.api;std::vector<BoundMapping> fields;std::vector<unsigned> indices;
 for(auto& map:maps){bool command=map.direction==Direction::command;if((command&&map.role!=parameter&&map.role!=input)||(!command&&map.role!=output))throw Error("Map commands to tunable parameters or unconnected inputs; feedback to outputs");unsigned index=a->fieldCount;for(unsigned i=0;i<a->fieldCount;++i){auto& f=a->fields[i];if(f.role==map.role&&map.object==f.object&&map.name==f.name){index=i;break;}}if(index==a->fieldCount)throw Error("Field not in deployed revision: "+map.object+"."+map.name);auto& f=a->fields[index];if(command&&overrides_.contains(index))throw Error("Release input override before PLC mapping");if(command&&f.role==parameter&&!f.tunable)throw Error("Parameter is read-only");if(command&&f.role==input)for(auto& l:m.artifact.plant.signals)if(l.b==map.object&&l.pb==map.name)throw Error("Input already has a chart signal driver");bool enumerated=false;if(f.role==parameter)for(auto& o:m.artifact.plant.objects)if(o.id==map.object)for(auto& v:m.artifact.library.at(o.type).params)if(v.name==map.name)enumerated=!v.choices.empty();double value=0;if(!a->get(m.model,index,&value))throw Error("Cannot read mapped field");fields.push_back({map,index,f.minimum,f.maximum,value,enumerated,{}});indices.push_back(index);}
 coupling_.configure(m.artifact.revision,std::move(fields));mapped_=std::move(indices);commands_.reserve(mapped_.size());oldCommands_.reserve(mapped_.size());feedback_.reserve(mapped_.size());}
void Runtime::startModbus(unsigned port){std::lock_guard lock(mutex_);if(!active_||mapped_.empty())throw Error("Configure a deployed mapping first");if(server_.listening())throw Error("Stop the current listener first");server_.start(port);}
void Runtime::stopModbus(){std::lock_guard lock(mutex_);server_.stop();coupling_.take(commands_);commands_.clear();auto c=coupling_.status();trace_.log(Severity::info,"Coupling","Pending commands discarded; accepted values held; requests="+std::to_string(c.requests)+" rejected="+std::to_string(c.rejected)+" applied batches="+std::to_string(c.applied)+" failed batches="+std::to_string(c.failed));}
bool Runtime::stepLocked(){if(!active_)return false;auto& m=*active_;auto begin=std::chrono::steady_clock::now();oldCommands_.clear();commands_.clear();if(!mapped_.empty())coupling_.take(commands_);bool commandOK=true;for(auto& [i,v]:commands_){double old=0;if(!m.api->get(m.model,i,&old)){commandOK=false;break;}oldCommands_.emplace_back(i,old);if(!m.api->set(m.model,i,v)){commandOK=false;break;}}auto ok=commandOK&&m.api->step(m.model,m.artifact.plant.dt);m.lastCycleMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();m.maxCycleMs=std::max(m.maxCycleMs,m.lastCycleMs);if(!ok){for(auto& [i,v]:oldCommands_)m.api->set(m.model,i,v);publishCoupling(false,!commands_.empty());running_=false;trace_.log(Severity::error,"Runtime","t="+std::to_string(m.api->time(m.model))+" s: "+(commandOK?m.api->error(m.model):"Coupling command rejected by native ABI")+"; simulation paused; command batch rolled back");return false;}++m.cycles;recordTrendLocked();publishCoupling(!commands_.empty(),false);
    if(m.artifact.plant.backtracking&&running_){const double t=m.api->time(m.model);if(t+1e-9>=m.nextBacktrack){if(auto copy=m.api->create()){if(m.api->copyState(copy,m.model)){m.backtracks.emplace_back(t,copy);while(m.backtracks.size()>m.artifact.plant.backtrackMax){m.api->destroy(m.backtracks.front().second);m.backtracks.erase(m.backtracks.begin());}}else m.api->destroy(copy);}m.nextBacktrack=t+m.artifact.plant.backtrackInterval;}}
    return true;}
void Runtime::worker(){std::unique_lock lock(mutex_);std::chrono::steady_clock::time_point next{};bool scheduled=false;
    while(!stop_){cv_.wait(lock,[&]{return stop_||(active_&&(running_||scriptPumpLocked()));});if(stop_)break;
        // A script keeps executing while the simulation is paused (STOP, STEP, INIT, LOAD-IC ...).
        if(!running_){scriptTickLocked();if(!running_&&scriptPumpLocked())cv_.wait_for(lock,std::chrono::milliseconds(20));scheduled=false;continue;}
        const auto begin=std::chrono::steady_clock::now();if(!scheduled){next=begin;scheduled=true;}
        if(script_&&active_->cycles%scriptRate_==0){scriptTickLocked();if(!running_||!active_){scheduled=false;continue;}}
        const double dt=active_->artifact.plant.dt;const auto mode=active_->artifact.plant.mode;stepLocked();
        if(!active_||!running_){scheduled=false;continue;}
        auto& m=*active_;const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
        // Simulation load: computation time as a share of the cycle time, smoothed over several cycles (SIMIT 1.7.2.2).
        const double budget=dt/(speed_>0?speed_:1.0);m.load=.8*m.load+.2*(100*elapsed/budget);
        if(m.load>=100&&!m.overloaded){m.overloaded=true;trace_.log(Severity::warning,"Scheduler","Simulation overload: "+std::to_string(int(m.load))+" % of the "+std::to_string(dt*1000)+" ms cycle; "+(mode=="asynchronous"?"cycles are omitted":"the simulation runs slower than real time"));}
        else if(m.load<80&&m.overloaded){m.overloaded=false;trace_.log(Severity::info,"Scheduler","Simulation load back to "+std::to_string(int(m.load))+" %");}
        if(speed_<=0){scheduled=false;lock.unlock();std::this_thread::yield();lock.lock();continue;}
        const auto interval=std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(budget));next+=interval;const auto now=std::chrono::steady_clock::now();
        if(next<now){++m.overruns;
            // Asynchronous: missed cycles are omitted to stay in real time. Synchronous/isochronous: no cycle is dropped; the simulation falls behind.
            if(mode=="asynchronous"){const auto missed=(now-next)/interval+1;m.omitted+=std::uint64_t(missed);next+=interval*missed;}else next=now;}
        cv_.wait_until(lock,next,[&]{return stop_||!running_;});if(!running_)scheduled=false;}}
void Runtime::setSpeed(double factor){std::lock_guard lock(mutex_);if(!(factor>=0&&factor<=100))throw Error("Speed factor 0 (as fast as possible) to 100");speed_=factor;trace_.log(Severity::info,"Runtime",factor<=0?std::string("Speed: as fast as possible"):"Speed factor "+std::to_string(int(std::round(factor*100)))+" %");cv_.notify_all();}
void Runtime::start(){std::lock_guard lock(mutex_);if(!active_)throw Error("Load a compiled plant first");running_=true;trace_.log(Severity::info,"Runtime","Started/resumed");cv_.notify_all();}
void Runtime::pause(){std::lock_guard lock(mutex_);running_=false;trace_.log(Severity::info,"Runtime","Paused");cv_.notify_all();}
void Runtime::singleStep(){std::lock_guard lock(mutex_);if(!active_)throw Error("No online plant");if(running_)throw Error("Pause before single step");if(script_&&active_->cycles%scriptRate_==0)scriptTickLocked();if(stepLocked())trace_.log(Severity::debug,"Runtime","Single step completed");}
void Runtime::reset(){std::lock_guard lock(mutex_);if(script_)script_->abort("Simulation reinitialized");resetLocked();}
void Runtime::resetLocked(){if(!active_)throw Error("No online plant");auto& m=*active_;auto p=m.api->create();if(!p)throw Error("Reset allocation failed");m.api->setTrace(p,componentTrace,&trace_);if(!m.api->refresh(p)){std::string e=m.api->error(p);m.api->destroy(p);throw Error(e);}clearCouplingLocked();clearExperimentLocked();for(auto& [name,saved]:m.saved)m.api->destroy(saved);m.saved.clear();m.api->destroy(m.model);m.model=p;m.lastCycleMs=m.maxCycleMs=0;m.cycles=m.overruns=m.omitted=0;m.load=0;m.overloaded=false;m.dropBacktracks();running_=false;trace_.log(Severity::info,"Runtime","Reset to compiled initial configuration");cv_.notify_all();}
void Runtime::setParameter(unsigned i,double v){std::lock_guard lock(mutex_);if(!active_)throw Error("No online plant");auto& m=*active_;auto a=m.api;if(i>=a->fieldCount||a->fields[i].role!=parameter||!a->fields[i].tunable)throw Error("Field is not an online-tunable parameter");if(std::find(mapped_.begin(),mapped_.end(),i)!=mapped_.end())throw Error("Parameter is owned by a PLC mapping; remove the mapping before manual tuning");double old=0;a->get(m.model,i,&old);if(!a->set(m.model,i,v))throw Error("Parameter outside allowed range");if(!a->refresh(m.model)){std::string e=a->error(m.model);a->set(m.model,i,old);throw Error("Parameter rejected: "+e);}publishCoupling();trace_.log(Severity::info,"Parameter",std::string(a->fields[i].object)+"."+a->fields[i].name+" = "+std::to_string(v)+" (online only)");}
void Runtime::clearExperimentLocked(){++trendSerial_;trendRecording_=false;trendHead_=trendCount_=0;trendLabel_.clear();trendRevision_.clear();overrides_.clear();}
void Runtime::recordTrendLocked(){if(!trendRecording_||!active_)return;auto& m=*active_;if(m.cycles%trendEvery_)return;double v=0;if(!m.api->get(m.model,trendField_,&v))return;++trendSerial_;trend_[trendHead_]={m.api->time(m.model),v};trendHead_=(trendHead_+1)%trend_.size();trendCount_=std::min(trendCount_+1,trend_.size());}
void Runtime::startTrend(unsigned i,unsigned every){std::lock_guard lock(mutex_);if(!active_||i>=active_->api->fieldCount||every<1||every>100000)throw Error("Choose an online field and sample interval 1..100000 cycles");auto& m=*active_;auto& f=m.api->fields[i];trendLabel_=std::string(f.object)+"."+f.name+" (role "+std::to_string(f.role)+")";trendRevision_=m.artifact.revision;trendField_=i;trendEvery_=every;trend_.resize(10000);trendHead_=trendCount_=0;double v=0;if(m.api->get(m.model,i,&v)){trend_[0]={m.api->time(m.model),v};trendHead_=trendCount_=1;}++trendSerial_;trendRecording_=true;trace_.log(Severity::info,"Trend","Recording "+trendLabel_);}
void Runtime::stopTrend(){std::lock_guard lock(mutex_);++trendSerial_;trendRecording_=false;trace_.log(Severity::info,"Trend","Recording stopped; samples retained");}
TrendData Runtime::trend()const{std::lock_guard lock(mutex_);TrendData data{trendRevision_,trendLabel_,trendRecording_,trendEvery_,{}};data.samples.reserve(trendCount_);if(trendCount_){auto start=(trendHead_+trend_.size()-trendCount_)%trend_.size();for(std::size_t i=0;i<trendCount_;++i)data.samples.push_back(trend_[(start+i)%trend_.size()]);}return data;}
std::string Runtime::trendCsv()const{auto t=trend();if(t.label.empty())throw Error("Start a trend first");std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<"time_s,value\n";for(auto& p:t.samples)s<<p.time<<','<<p.value<<'\n';return s.str();}
void Runtime::captureSnapshot(const std::string& name){std::lock_guard lock(mutex_);if(!active_)throw Error("Initialize the simulation before taking a snapshot");if(name.empty()||name.size()>80)throw Error("Snapshot name must contain 1..80 characters");auto& m=*active_;if(m.saved.contains(name)||m.saved.size()>=200)throw Error("Snapshot name already used or 200-snapshot limit reached");auto p=m.api->create();if(!p)throw Error("Snapshot allocation failed");if(!m.api->copyState(p,m.model)){m.api->destroy(p);throw Error("Snapshot copy failed");}try{m.saved.emplace(name,p);}catch(...){m.api->destroy(p);throw;}trace_.log(Severity::info,"Snapshot","Captured "+name+" at "+std::to_string(m.api->time(m.model))+" s");}
void Runtime::restoreSnapshot(const std::string& name,bool resume){std::lock_guard lock(mutex_);if(!active_)throw Error("Initialize the simulation before loading a snapshot");auto& m=*active_;auto it=m.saved.find(name);if(it==m.saved.end())throw Error("Snapshot not found in active revision");if(!m.api->copyState(m.model,it->second))throw Error("Snapshot restore failed");
    for(auto& [i,o]:overrides_)m.api->set(m.model,i,o.value);++trendSerial_;trendHead_=trendCount_=0;trendRecording_=false;m.cycles=m.overruns=m.omitted=0;m.lastCycleMs=m.maxCycleMs=m.load=0;m.nextBacktrack=m.api->time(m.model);publishCoupling();
    if(resume){running_=true;cv_.notify_all();}trace_.log(Severity::info,"Snapshot","Loaded "+name+(resume?"; simulation running":"")+"; trend cleared; performance counters reset");}
std::string Runtime::stateText()const{std::lock_guard lock(mutex_);return stateTextLocked();}
std::string Runtime::stateTextLocked()const{if(!active_)throw Error("Initialize the simulation before taking a snapshot");auto& m=*active_;std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17)<<"# HydraSIM snapshot\ntime\t"<<m.api->time(m.model)<<"\nrevision\t"<<m.artifact.revision<<'\n';
    for(unsigned i=0;i<m.api->fieldCount;++i){auto& f=m.api->fields[i];if(f.role==output)continue;double v=0;if(m.api->get(m.model,i,&v))s<<f.object<<'\t'<<f.name<<'\t'<<f.role<<'\t'<<v<<'\n';}return s.str();}
std::size_t Runtime::applyStateText(const std::string& text,bool resume){std::lock_guard lock(mutex_);return applyStateTextLocked(text,resume);}
std::size_t Runtime::applyStateTextLocked(const std::string& text,bool resume){if(!active_)throw Error("Initialize the simulation before loading a snapshot");auto& m=*active_;std::map<std::tuple<std::string,std::string,unsigned>,double> values;double time=-1;std::istringstream in(text);in.imbue(std::locale::classic());std::string line;
    while(std::getline(in,line)){if(line.empty()||line[0]=='#')continue;std::istringstream f(line);f.imbue(std::locale::classic());std::string a,b;unsigned role=0;double v=0;if(!std::getline(f,a,'\t'))continue;if(a=="time"){f>>time;continue;}if(a=="revision")continue;if(!std::getline(f,b,'\t')||!(f>>role>>v)||!std::isfinite(v))continue;values[{a,b,role}]=v;}
    std::size_t applied=0;for(unsigned i=0;i<m.api->fieldCount;++i){auto& f=m.api->fields[i];if(f.role==output)continue;auto it=values.find({f.object,f.name,f.role});if(it!=values.end()&&m.api->set(m.model,i,it->second))++applied;}
    if(time>=0)m.api->setTime(m.model,time);for(auto& [i,o]:overrides_)m.api->set(m.model,i,o.value);if(!m.api->refresh(m.model))throw Error(std::string("Snapshot rejected: ")+m.api->error(m.model));
    ++trendSerial_;trendHead_=trendCount_=0;trendRecording_=false;m.cycles=m.overruns=m.omitted=0;m.load=0;m.nextBacktrack=m.api->time(m.model);publishCoupling();if(resume){running_=true;cv_.notify_all();}
    trace_.log(Severity::info,"Snapshot","Loaded "+std::to_string(applied)+" of "+std::to_string(values.size())+" saved values by signal name"+(resume?"; simulation running":""));return applied;}
std::vector<double> Runtime::backtracks()const{std::lock_guard lock(mutex_);std::vector<double> r;if(active_)for(auto& [t,p]:active_->backtracks)r.push_back(t);return r;}
void Runtime::restoreBacktrack(std::size_t index,bool resume){std::lock_guard lock(mutex_);if(!active_||index>=active_->backtracks.size())throw Error("Backtrack not available");auto& m=*active_;if(!m.api->copyState(m.model,m.backtracks[index].second))throw Error("Backtrack restore failed");
    for(std::size_t k=index+1;k<m.backtracks.size();++k)m.api->destroy(m.backtracks[k].second);m.backtracks.resize(index+1);m.nextBacktrack=m.api->time(m.model)+m.artifact.plant.backtrackInterval;for(auto& [i,o]:overrides_)m.api->set(m.model,i,o.value);
    ++trendSerial_;trendHead_=trendCount_=0;trendRecording_=false;publishCoupling();if(resume){running_=true;cv_.notify_all();}trace_.log(Severity::info,"Backtracking","Returned to t="+std::to_string(m.api->time(m.model))+" s");}
void Runtime::deleteSnapshot(const std::string& name){std::lock_guard lock(mutex_);if(!active_)throw Error("No active revision");auto& m=*active_;auto it=m.saved.find(name);if(it==m.saved.end())throw Error("Snapshot not found");m.api->destroy(it->second);m.saved.erase(it);trace_.log(Severity::info,"Snapshot","Deleted "+name);}
std::vector<std::string> Runtime::snapshotNames()const{std::lock_guard lock(mutex_);std::vector<std::string> names;if(active_)for(auto& [name,p]:active_->saved)names.push_back(name);return names;}
void Runtime::forceInput(unsigned i,double v){std::lock_guard lock(mutex_);if(!active_)throw Error("Initialize the simulation before forcing an input");auto& m=*active_;auto a=m.api;if(i>=a->fieldCount||a->fields[i].role!=input||!std::isfinite(v))throw Error("Choose a finite value for an input");auto& f=a->fields[i];if(std::find(mapped_.begin(),mapped_.end(),i)!=mapped_.end())throw Error("Input is owned by a PLC mapping");double old=0;if(!a->get(m.model,i,&old))throw Error("Cannot read input");
    // SIMIT signal splitter: the input is disconnected from its source and keeps the forced value.
    a->fix(m.model,i,1);auto [it,inserted]=overrides_.try_emplace(i,InputOverride{i,v,old});if(!a->set(m.model,i,v)){if(inserted){overrides_.erase(it);a->fix(m.model,i,0);}throw Error("Input value rejected");}it->second.value=v;trace_.log(Severity::warning,"Forcing",std::string(f.object)+"."+f.name+" forced to "+std::to_string(v));}
void Runtime::releaseInput(unsigned i){std::lock_guard lock(mutex_);if(!active_)throw Error("No online plant");auto it=overrides_.find(i);if(it==overrides_.end())throw Error("Input not forced");auto& m=*active_;bool connected=false;for(auto& l:m.artifact.plant.signals)if(l.b==m.api->fields[i].object&&l.pb==m.api->fields[i].name)connected=true;m.api->fix(m.model,i,0);if(!connected&&!m.api->set(m.model,i,it->second.previous))throw Error("Cannot restore input");overrides_.erase(it);trace_.log(Severity::info,"Forcing",connected?"Input reconnected to its signal":"Input released; previous value restored");}
std::vector<InputOverride> Runtime::overrides()const{std::lock_guard lock(mutex_);std::vector<InputOverride> result;for(auto& [i,v]:overrides_)result.push_back(v);return result;}
OnlineSnapshot Runtime::snapshot() const {std::lock_guard lock(mutex_);OnlineSnapshot s;if(!active_)return s;auto& m=*active_;s.loaded=true;s.running=running_;s.revision=m.artifact.revision;s.time=m.api->time(m.model);s.lastCycleMs=m.lastCycleMs;s.maxCycleMs=m.maxCycleMs;s.cycles=m.cycles;s.overruns=m.overruns;s.load=m.load;s.omitted=m.omitted;s.backtracks=m.backtracks.size();if(script_){static const char* names[]={"Running","Waiting","Dialog","Finished","Failed"};s.script=script_->script().name;s.scriptStatus=names[int(script_->status())];s.scriptDialog=script_->dialogText();s.scriptDialogMode=script_->dialogMode();s.scriptError=script_->error();s.scriptLine=script_->line();}s.plant=m.artifact.plant;s.library=m.artifact.library;for(unsigned i=0;i<m.api->fieldCount;++i){auto& f=m.api->fields[i];double v=0;if(m.api->get(m.model,i,&v))s.values.push_back({f.object,f.name,f.role,i,f.tunable!=0,v});}return s;}
}

namespace hydra {
// The simulation as a running script sees it. All calls happen with the runtime lock held.
struct RuntimeScriptHost : ScriptHost {
    Runtime& r; explicit RuntimeScriptHost(Runtime& x):r(x){}
    Runtime::Module& m(){if(!r.active_)throw Error("No simulation loaded");return *r.active_;}
    unsigned field(const std::string& source,const std::string& name){auto& x=m();for(unsigned i=0;i<x.api->fieldCount;++i)if(source==x.api->fields[i].object&&name==x.api->fields[i].name)return i;throw Error("Unknown signal \""+source+"/"+name+"\"");}
    double get(const std::string& s,const std::string& n)override{double v=0;if(!m().api->get(m().model,field(s,n),&v))throw Error("Cannot read "+s+"/"+n);return v;}
    bool binary(const std::string& s,const std::string& n)override{auto& x=m();const auto& f=x.api->fields[field(s,n)];if(f.minimum==0&&f.maximum==1)return true;
        for(const auto& o:x.artifact.plant.objects)if(o.id==s&&x.artifact.library.count(o.type)){const auto& d=x.artifact.library.at(o.type);for(auto* list:{&d.inputs,&d.outputs,&d.states,&d.params})for(const auto& v:*list)if(v.name==n)return v.dtype=="binary"||(!v.accepts.empty()&&v.accepts[0]=="bool");}
        return false;}
    void set(const std::string& s,const std::string& n,double v)override{auto& x=m();const unsigned i=field(s,n);const auto role=x.api->fields[i].role;
        if(role==output)throw Error("Outputs cannot be set: "+s+"/"+n);
        if(role==input){if(auto it=r.overrides_.find(i);it!=r.overrides_.end())it->second.value=v;if(!x.api->set(x.model,i,v))throw Error("Value rejected for "+s+"/"+n);return;}
        double old=0;x.api->get(x.model,i,&old);if(!x.api->set(x.model,i,v))throw Error("Value rejected for "+s+"/"+n);if(role==parameter&&!x.api->refresh(x.model)){x.api->set(x.model,i,old);throw Error(std::string("Parameter rejected: ")+x.api->error(x.model));}}
    void fix(const std::string& s,const std::string& n,bool on)override{auto& x=m();const unsigned i=field(s,n);if(x.api->fields[i].role!=input)throw Error("Only inputs can be fixed: "+s+"/"+n);double v=0;x.api->get(x.model,i,&v);x.api->fix(x.model,i,on?1:0);
        if(on)r.overrides_.try_emplace(i,InputOverride{i,v,v});else r.overrides_.erase(i);}
    double timeMs()override{return m().api->time(m().model)*1000;}
    bool running()override{return r.running_;}
    void init()override{auto& x=m();auto p=x.api->create();if(!p)throw Error("Initialization failed");x.api->setTrace(p,componentTrace,&r.trace_);if(!x.api->refresh(p)){std::string e=x.api->error(p);x.api->destroy(p);throw Error(e);}
        x.api->destroy(x.model);x.model=p;x.cycles=x.overruns=x.omitted=0;x.load=0;x.dropBacktracks();for(auto& [i,o]:r.overrides_){x.api->fix(x.model,i,1);x.api->set(x.model,i,o.value);}r.running_=false;r.publishCoupling();r.trace_.log(Severity::info,"Script","INIT: simulation initialized");}
    void start()override{r.running_=true;r.cv_.notify_all();}
    void stop()override{r.running_=false;r.cv_.notify_all();}
    void step()override{r.stepLocked();}
    void saveSnapshot(const std::string& name)override{if(r.scriptServices_.snapshotDir.empty())throw Error("Save the project before SAVE-IC");fs::create_directories(r.scriptServices_.snapshotDir);write(r.scriptServices_.snapshotDir/(name+".hsnap"),r.stateTextLocked());r.trace_.log(Severity::info,"Script","SAVE-IC "+name);}
    void loadSnapshot(const std::string& name)override{auto& x=m();if(auto it=x.saved.find(name);it!=x.saved.end()){x.api->copyState(x.model,it->second);return;}auto f=r.scriptServices_.snapshotDir/(name+".hsnap");if(r.scriptServices_.snapshotDir.empty()||!fs::exists(f))throw Error("Snapshot not found");r.applyStateTextLocked(read(f),false);}
    void resetTime()override{m().api->setTime(m().model,0);}
    std::string projectVersion()override{return r.scriptServices_.projectVersion;}
    void message(const std::string& text)override{r.trace_.log(Severity::error,"Script",text);}
};
bool Runtime::scriptPumpLocked()const{if(!script_)return false;const auto s=script_->status();return s==ScriptRun::Status::running||s==ScriptRun::Status::waiting;}
void Runtime::scriptTickLocked(){if(!script_)return;const auto before=script_->status();if(before!=ScriptRun::Status::running&&before!=ScriptRun::Status::waiting)return;RuntimeScriptHost host(*this);const auto after=script_->tick(host,scriptCycleMs_);
    if(after==ScriptRun::Status::finished)trace_.log(Severity::info,"Script","Script "+script_->script().name+" finished");
    else if(after==ScriptRun::Status::dialog)trace_.log(Severity::warning,"Script","DIALOG: "+script_->dialogText()+" (simulation paused)");}
void Runtime::startScript(CompiledScript s,ScriptServices services){std::lock_guard lock(mutex_);if(!active_)throw Error("A script can only be executed when the simulation is running");
    if(script_&&scriptPumpLocked())throw Error("Only one script can be run at a time; stop "+script_->script().name+" first");
    const auto& plant=active_->artifact.plant;if(plant.mode!="asynchronous")throw Error("Scripts can only be started in asynchronous mode");
    unsigned rate=1;try{rate=sliceRate(plant,s.cycle);}catch(const Error&){rate=unsigned(std::max(1.0,std::round(plant.slices[std::size_t(s.cycle-1)]/plant.dt)));}
    scriptRate_=rate;scriptCycleMs_=rate*plant.dt*1000;scriptServices_=std::move(services);const auto name=s.name;script_=std::make_unique<ScriptRun>(std::move(s));
    trace_.log(Severity::info,"Script","Started "+name+" in time slice ("+std::to_string(scriptCycleMs_)+" ms)");cv_.notify_all();}
void Runtime::stopScript(){std::lock_guard lock(mutex_);if(script_){script_->abort("Stopped by the user");trace_.log(Severity::info,"Script","Stopped "+script_->script().name);}cv_.notify_all();}
void Runtime::answerScript(int button){std::lock_guard lock(mutex_);if(!script_||script_->status()!=ScriptRun::Status::dialog)throw Error("No script dialog is open");RuntimeScriptHost host(*this);script_->answer(host,button);cv_.notify_all();}
}
