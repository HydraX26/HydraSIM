#pragma once
#include "CheckReport.hpp"
#include "Model.hpp"
#include "Engineering.hpp"
#include "HydraABI.hpp"
#include <cmath>
#include <iostream>
// A generated plant covers every shipped component, without installing test-only types.
namespace library_test {
using namespace hydra;
inline void require(bool b,const char* why,std::source_location at=std::source_location::current()){hydra_test::report.record(b,why,at);if(!b)throw Error(why);}
inline Plant allTypes(const Library& lib){
    Plant p;int idx=0;
    for(auto& [name,def]:lib){
        Object o;o.id="Test"+std::to_string(++idx);o.type=name;p.objects.push_back(o);
        if(isPlcConnector(name)){bool command=name=="PLCOutputConnector";p.plcTags.push_back({o.id+"_Tag",{o.id,"Value",command?Direction::command:Direction::feedback,RegisterType::real32,0,command?input:output}});}
        if(def.kind!="branch"&&def.kind!="junction")continue;
        Object a;a.id=o.id+"A";a.type="PressureBoundary";a.params["Pressure"]=130000;p.objects.push_back(a);
        if(def.kind=="branch"){
            Object b=a;b.id=o.id+"B";b.params["Pressure"]=101325;p.objects.push_back(b);
            p.links.push_back({a.id,"P",o.id,"A"});p.links.push_back({o.id,"B",b.id,"P"});
        }else{
            Object pipe;pipe.id=o.id+"Pipe";pipe.type="Pipe";p.objects.push_back(pipe);
            p.links.push_back({a.id,"P",pipe.id,"A"});p.links.push_back({pipe.id,"B",o.id,def.in.def?"I1":"O1"});
        }
    }
    return p;
}
inline void verify(const Api* a,bool chem,bool thermal=false){
    require(a&&a->abi==abi_version&&a->size==sizeof(Api),"Native module ABI");
    struct Guard{const Api* a;void* model;~Guard(){if(model)a->destroy(model);}} g{a,a->create()};
    auto m=g.model;require(m!=nullptr,"Native create");
    a->setTrace(m,[](void*,std::uint32_t level,const char* obj,const char* msg){if(level>=2)std::cerr<<obj<<": "<<msg<<'\n';},nullptr);
    if(!a->refresh(m))throw Error(a->error(m));
    auto index=[&](const std::string& o,const std::string& f,unsigned role){for(unsigned i=0;i<a->fieldCount;++i)if(a->fields[i].object==o&&a->fields[i].name==f&&a->fields[i].role==role)return i;throw Error("Missing field "+o+"."+f);};
    auto get=[&](const std::string& o,const std::string& f,unsigned role=output){double v=0;require(a->get(m,index(o,f,role),&v)!=0,"Native get");return v;};
    double initial=chem?get("Vessel","VolumeActual"):0,integral=0;
    for(int i=0;i<200;++i){double oldEnergy=thermal?get("Vessel","ThermalEnergy"):0, oldT=thermal?get("Vessel","Temperature"):0, oldV=thermal?get("Vessel","VolumeActual"):0;
        if(!a->step(m,.02))throw Error(a->error(m));
        if(chem)integral+=get("Vessel","NetFlow")*.02;
        if(thermal){double qin=get("Exchanger","Flow"),qout=get("Meter","Flow"),tin=get("Exchanger","OutletTemperature");
            require(qin>0&&qout>0,"Expected forward thermal demo flow");
            require(std::abs(get("Vessel","VolumeActual")-oldV-.02*(qin-qout))<1e-10,"Thermal demo volume balance");
            double expected=oldEnergy+.02*1000*4200*(qin*tin-qout*oldT);
            require(std::abs(get("Vessel","ThermalEnergy")-expected)<1e-5,"Tank energy conservation");
            double qh=get("Heater","Flow"),qc=get("ColdLine","Flow");
            double mixed=(qh*get("Heater","OutletTemperature")+qc*get("ColdLine","OutletTemperature"))/(qh+qc);
            require(std::abs(get("Mixer","Temperature")-mixed)<1e-8,"Junction temperature balance");
            require(std::abs(get("Heater","HeatRate")-1000)<1e-6,"Electrical heat transfer");
            require(std::abs(tin-(350+(mixed-350)*std::exp(-500/(1000*4200*qin))))<1e-8,"Exchanger analytical temperature");
            require(std::abs(get("Meter","Temperature")-oldT)<1e-8,"Advective outlet temperature");
            require(std::abs(get("Meter","Pressure")*2-101325-(101325+1000*9.80665*(oldV-.2)))<1e-5,"Independent outlet nozzle pressure");
            require(std::abs(get("Mixer","P")-get("Exchanger","PressureDrop")-(101325+1000*9.80665*(oldV-.8)))<1e-5,"Independent inlet nozzle pressure");
            require(std::abs(get("Display","Value")-get("Vessel","Temperature"))<1e-10,"Temperature display");
        }}
    if(thermal){std::cout<<"Thermal demo: mixer="<<get("Mixer","Temperature")<<" K; tank="<<get("Vessel","Temperature")<<" K; heater="<<get("Heater","HeatRate")<<" W\n";
        auto time=a->time(m),energy=get("Vessel","ThermalEnergy");require(a->set(m,index("Vessel","O1Height",parameter),3)!=0,"Set dry outlet elevation");
        require(a->set(m,index("Sink","Pressure",parameter),100000)!=0,"Set lower sink pressure");
        require(!a->step(m,.02)&&a->time(m)==time&&get("Vessel","ThermalEnergy")==energy,"Dry withdrawal must roll back thermal state");
        require(a->set(m,index("Vessel","O1Height",parameter),.2)!=0&&a->set(m,index("Sink","Pressure",parameter),101325)!=0,"Restore demo parameters");
        require(a->step(m,.02)!=0,"Resume after thermal rollback");}
    if(chem){
        std::cout<<"Liquid demo: level="<<get("Vessel","Level")<<" m; opening="<<get("InletValve","Opening")<<"%; mass flow="<<get("Meter","MassFlow")<<" kg/s\n";
        require(std::abs(get("Vessel","VolumeActual")-initial-integral)<1e-10,"Inventory balance");
        require(std::abs(get("InletValve","Opening")-55)<1e-8,"Drive reaches 55 percent");
        require(std::abs(get("FlowDisplay","Value")-get("Meter","MassFlow"))<1e-12,"Flow indicator");
        require(std::abs(get("LevelDisplay","Value")-get("Vessel","Level"))<1e-12,"Level indicator");
        require(!a->set(m,index("InletValve","Mode",parameter),.5),"Reject fractional choice");
        require(a->set(m,index("InletValve","Mode",parameter),0)!=0,"Manual mode");
        require(a->set(m,index("InletValve","ManualPosition",parameter),0)!=0,"Manual closure");
        require(a->refresh(m)!=0,"Refresh closure");
        require(std::abs(get("InletValve","Flow"))<1e-8,"Closed-valve leakage");
        auto time=a->time(m);auto level=get("Vessel","Level");require(!a->step(m,-1)&&a->time(m)==time&&get("Vessel","Level")==level,"Rollback invalid step");
    }
}
}
