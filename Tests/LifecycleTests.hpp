#pragma once
#include "Runtime.hpp"
#include <chrono>
#include <thread>
#include <cmath>

namespace hydra_test {
template<class Check> void lifecycleTests(const hydra::BuildArtifact& valid,hydra::Trace& trace,Check check) {
    using namespace hydra;
    using namespace std::chrono_literals;
    Runtime runtime(trace);
    auto rejects=[&](auto action,const char* name){bool rejected=false;try{action();}catch(const Error&){rejected=true;}check(rejected,name);};
    rejects([&]{runtime.start();},"Start without deployment rejected");
    rejects([&]{runtime.singleStep();},"Single step without deployment rejected");
    runtime.load(valid);
    auto initial=runtime.snapshot();
    check(initial.loaded&&!initial.running&&initial.cycles==0,"Deployment starts paused with zero committed cycles");
    runtime.start();
    auto deadline=std::chrono::steady_clock::now()+4s;
    while(runtime.snapshot().cycles<3&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(5ms);
    check(runtime.snapshot().running&&runtime.snapshot().cycles>=3,"Worker commits three consecutive timed cycles");
    rejects([&]{runtime.singleStep();},"Concurrent manual step while running rejected");
    runtime.pause();
    const auto paused=runtime.snapshot();
    std::this_thread::sleep_for(std::chrono::duration<double>(valid.plant.dt*1.25));
    check(runtime.snapshot().time==paused.time&&runtime.snapshot().cycles==paused.cycles,"Paused execution holds time and cycle count");
    runtime.singleStep();
    const auto stepped=runtime.snapshot();
    check(stepped.cycles==paused.cycles+1&&std::abs(stepped.time-paused.time-valid.plant.dt)<1e-10,"Manual step commits exactly one configured interval");
    runtime.captureSnapshot("accepted");
    auto missing=valid;missing.dll=valid.dll.parent_path()/"missing-test-module.invalid";missing.revision="bad candidate";
    rejects([&]{runtime.load(missing);},"Missing candidate module rejected");
    auto still=runtime.snapshot();
    check(still.revision==stepped.revision&&still.time==stepped.time&&runtime.snapshotNames().size()==1,"Rejected deployment preserves active clock, revision and snapshots");
    runtime.singleStep();runtime.restoreSnapshot("accepted");
    check(runtime.snapshot().time==stepped.time,"Restore recovers captured clock");
    auto next=valid;next.revision="next accepted revision";runtime.load(next);
    auto migrated=runtime.snapshot();
    check(migrated.revision==next.revision&&migrated.time==stepped.time&&migrated.cycles==0,"Successful replacement migrates clock and begins new cycle metrics");
    check(runtime.snapshotNames().empty()&&runtime.overrides().empty()&&!runtime.couplingStatus().configured,"Replacement clears revision-scoped experiments and mappings");
    runtime.start();runtime.reset();
    auto reset=runtime.snapshot();
    check(!reset.running&&reset.time==0&&reset.cycles==0&&reset.loaded,"Reset from running returns a paused loaded model at time zero");
}
}
