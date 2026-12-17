#pragma once
#include "NativeBuild.hpp"
#include "HydraABI.hpp"
#include "Coupling.hpp"
#include <memory>
#include <thread>
#include <condition_variable>
#include <map>
namespace hydra {
struct OnlineValue {std::string object,name;std::uint32_t role,index;bool tunable;double value;};
struct OnlineSnapshot {bool loaded=false,running=false;std::string revision;double time=0; double lastCycleMs=0,maxCycleMs=0; std::uint64_t cycles=0,overruns=0; Plant plant;Library library;std::vector<OnlineValue> values;};
struct TrendSample {double time,value;};
struct TrendData {std::string revision,label;bool recording=false;unsigned every=1;std::vector<TrendSample> samples;};
struct InputOverride {unsigned index;double value,previous;};
class Runtime {
    struct Module; std::unique_ptr<Module> active_; mutable std::mutex mutex_;std::condition_variable cv_;bool stop_=false,running_=false;Trace& trace_; CouplingBank coupling_; ModbusServer server_; std::vector<unsigned> mapped_; std::vector<std::pair<unsigned,double>> commands_,oldCommands_,feedback_; 
    std::uint64_t trendSerial_=1; std::vector<TrendSample> trend_; std::size_t trendHead_=0,trendCount_=0; unsigned trendField_=0,trendEvery_=1; bool trendRecording_=false; std::string trendLabel_,trendRevision_; std::map<unsigned,InputOverride> overrides_;
    std::thread thread_;
    void recordTrendLocked(); void clearExperimentLocked();
    void worker(); bool stepLocked(); void publishCoupling(bool applied=false,bool failed=false); void clearCouplingLocked(); void configureCouplingLocked(const std::vector<Mapping>&);
public:
    explicit Runtime(Trace&);~Runtime();
    void load(const BuildArtifact&); void start();void pause();void singleStep();void reset();void setParameter(unsigned,double);OnlineSnapshot snapshot() const;
    void startTrend(unsigned field,unsigned every);void stopTrend();std::uint64_t trendSerial()const{std::lock_guard lock(mutex_);return trendSerial_;} TrendData trend()const;std::string trendCsv()const;
    void captureSnapshot(const std::string& name);void restoreSnapshot(const std::string& name);void deleteSnapshot(const std::string& name);std::vector<std::string> snapshotNames()const;
    void forceInput(unsigned,double);void releaseInput(unsigned);std::vector<InputOverride> overrides()const;
    void configureCoupling(const std::vector<Mapping>&); void configureProjectCoupling(); void clearCoupling(); void startModbus(unsigned); void stopModbus();
    CouplingStatus couplingStatus()const{return coupling_.status();} bool modbusListening()const{return server_.listening();} bool modbusConnected()const{return server_.connected();} unsigned modbusPort()const{return server_.port();}
    std::vector<std::uint8_t> loopback(std::span<const std::uint8_t> p){return coupling_.request(p);}
};
}
