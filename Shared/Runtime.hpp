#pragma once
#include "NativeBuild.hpp"
#include "Script.hpp"
#include "HydraABI.hpp"
#include "Coupling.hpp"
#include <memory>
#include <thread>
#include <condition_variable>
#include <map>
namespace hydra {
struct OnlineValue {std::string object,name;std::uint32_t role,index;bool tunable;double value;};
struct ScriptServices { fs::path snapshotDir; std::string projectVersion; };
struct OnlineSnapshot {bool loaded=false,running=false;std::string revision;double time=0; double lastCycleMs=0,maxCycleMs=0; std::uint64_t cycles=0,overruns=0; double load=0; std::uint64_t omitted=0; std::size_t backtracks=0; std::string script,scriptStatus,scriptDialog,scriptError; int scriptDialogMode=0,scriptLine=0; Plant plant;Library library;std::vector<OnlineValue> values;};
struct TrendSample {double time,value;};
struct TrendData {std::string revision,label;bool recording=false;unsigned every=1;std::vector<TrendSample> samples;};
struct InputOverride {unsigned index;double value,previous;};
class Runtime {
    struct Module; std::unique_ptr<Module> active_; mutable std::mutex mutex_;std::condition_variable cv_;bool stop_=false,running_=false;double speed_=1.0;Trace& trace_; CouplingBank coupling_; ModbusServer server_; std::vector<unsigned> mapped_; std::vector<std::pair<unsigned,double>> commands_,oldCommands_,feedback_; 
    std::uint64_t trendSerial_=1; std::vector<TrendSample> trend_; std::size_t trendHead_=0,trendCount_=0; unsigned trendField_=0,trendEvery_=1; bool trendRecording_=false; std::string trendLabel_,trendRevision_; std::map<unsigned,InputOverride> overrides_;
    std::thread thread_;
    void recordTrendLocked(); void clearExperimentLocked();
    void worker(); bool stepLocked(); void resetLocked(); std::string stateTextLocked()const; std::size_t applyStateTextLocked(const std::string&,bool resume); bool scriptPumpLocked()const; void scriptTickLocked(); std::unique_ptr<ScriptRun> script_; ScriptServices scriptServices_; unsigned scriptRate_=1; double scriptCycleMs_=100; friend struct RuntimeScriptHost; void publishCoupling(bool applied=false,bool failed=false); void clearCouplingLocked(); void configureCouplingLocked(const std::vector<Mapping>&);
public:
    explicit Runtime(Trace&);~Runtime();
    void setSpeed(double factor); double speed()const{std::lock_guard lock(mutex_);return speed_;} void load(const BuildArtifact&); void start();void pause();void singleStep();void reset();void setParameter(unsigned,double);OnlineSnapshot snapshot() const;
    void startTrend(unsigned field,unsigned every);void stopTrend();std::uint64_t trendSerial()const{std::lock_guard lock(mutex_);return trendSerial_;} TrendData trend()const;std::string trendCsv()const;
    void captureSnapshot(const std::string& name);void restoreSnapshot(const std::string& name,bool resume=false);void deleteSnapshot(const std::string& name);std::vector<std::string> snapshotNames()const;
    // SIMIT snapshot files: the state as "object<TAB>name<TAB>role<TAB>value" lines, matched by signal name on loading.
    std::string stateText()const; std::size_t applyStateText(const std::string&,bool resume);
    // Backtracking: states saved at regular simulation-time intervals while running.
    std::vector<double> backtracks()const; void restoreBacktrack(std::size_t index,bool resume);
    // SIMIT scripts (chapter 6): one script at a time, run in its time slice before the model.
    void startScript(CompiledScript,ScriptServices); void stopScript(); void answerScript(int button);
    void forceInput(unsigned,double);void releaseInput(unsigned);std::vector<InputOverride> overrides()const;
    void configureCoupling(const std::vector<Mapping>&); void configureProjectCoupling(); void clearCoupling(); void startModbus(unsigned); void stopModbus();
    CouplingStatus couplingStatus()const{return coupling_.status();} bool modbusListening()const{return server_.listening();} bool modbusConnected()const{return server_.connected();} unsigned modbusPort()const{return server_.port();}
    std::vector<std::uint8_t> loopback(std::span<const std::uint8_t> p){return coupling_.request(p);}
};
}
