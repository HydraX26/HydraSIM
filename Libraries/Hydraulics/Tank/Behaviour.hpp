#pragma once
#include <stdexcept>
// Original HydraSIM model: well mixed, vented/fixed-pressure, constant density and Cp.
namespace component_Tank {
double volume(const Parameters& par,const State& st) { return st.Volume<0?par.InitialLevel*par.Area:st.Volume; }
double temperature(const Parameters& par,const State& st,const hydra::Context& c) {
    return st.LiquidTemperature>0?st.LiquidTemperature:(par.InitialTemperature>0?par.InitialTemperature:c.temperature);
}
double height(const Parameters& p,const hydra::Context& c,std::size_t port){
    const std::array<double,16> in{p.I1Height,p.I2Height,p.I3Height,p.I4Height,p.I5Height,p.I6Height,p.I7Height,p.I8Height,p.I9Height,p.I10Height,p.I11Height,p.I12Height,p.I13Height,p.I14Height,p.I15Height,p.I16Height},out{p.O1Height,p.O2Height,p.O3Height,p.O4Height,p.O5Height,p.O6Height,p.O7Height,p.O8Height,p.O9Height,p.O10Height,p.O11Height,p.O12Height,p.O13Height,p.O14Height,p.O15Height,p.O16Height};
    bool inlet=port<c.inCount;auto i=inlet?port:port-c.inCount;
    double h=(inlet?in:out).at(i);return h<0?(inlet?p.InletElevation:p.OutletElevation):h;
}
double pressureAt(const Parameters& par,const State& st,const hydra::Context& c,std::size_t port) {
    return par.SurfacePressure+c.density*hydra::gravity*std::max(0.0,volume(par,st)/par.Area-height(par,c,port));
}
double pressure(const Parameters& par,const State& st,const hydra::Context& c) { return pressureAt(par,st,c,0); }
double sourceTemperature(const Parameters& p,const State& s,const hydra::Context& c,std::size_t){return temperature(p,s,c);}
void update(const Parameters& par,State& st,Outputs& out,const hydra::Context& ctx,double /*p*/,double q) {
    const double v=volume(par,st), t=temperature(par,st,ctx),next=v+q*ctx.dt;
    if(v<0||v>par.Area*par.Height||next<0||next>par.Area*par.Height) throw std::runtime_error("Tank: inventory beyond model range; empty/overflow not modelled");
    double rate=0,thermalRate=0,outflow=0;
    for(std::size_t i=0;i<ctx.ports.size();++i){const auto& port=ctx.ports[i];if(!port.connected)continue;
        if(port.flowIntoObject<0){outflow-=port.flowIntoObject;if(v/par.Area<=height(par,ctx,i)||next/par.Area<height(par,ctx,i))throw std::runtime_error("Tank: dry nozzle withdrawal; reduce time step or change configuration");}
        rate+=port.flowIntoObject*(port.flowIntoObject>0?port.temperature:t);
    }
    if(outflow*ctx.dt>v)throw std::runtime_error("Tank: step withdraws more than available inventory");
    thermalRate=ctx.input("HeatPower")+par.HeatTransferUA*((par.AmbientTemperature>0?par.AmbientTemperature:ctx.temperature)-t);
    double nt=t;
    if(ctx.dt>0){if(next>0)nt=(v*t+ctx.dt*(rate+thermalRate/(ctx.density*ctx.specificHeat)))/next;else if(thermalRate!=0)throw std::runtime_error("Tank: heat applied without liquid");if(!hydra::finite(nt)||nt<=0)throw std::runtime_error("Tank: invalid energy balance");st.Volume=next;st.LiquidTemperature=nt;}
    out.Level=next/par.Area;out.LevelFraction=out.Level/par.Height;out.NetFlow=q;out.Mass=ctx.density*next;out.Pressure=par.SurfacePressure+ctx.density*hydra::gravity*out.Level;out.VolumeActual=next;out.Temperature=nt;out.ThermalEnergy=ctx.density*ctx.specificHeat*next*nt;out.HeatPowerActual=thermalRate;
}
}
