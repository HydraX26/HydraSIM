#pragma once
#include <stdexcept>
namespace component_AmbientHeatExchanger {
hydra::BranchLaw law(const Parameters& p,const State&,const hydra::Context&){return {p.Conductance,0,0};}
// One-stream exchanger against an infinite reservoir at a specified temperature.
hydra::ThermalLaw thermalLaw(const Parameters& p,const State&,const hydra::Context& c,double q){
    if(q==0)return {};
    double a=std::exp(-p.UA/(c.density*c.specificHeat*std::abs(q)));
    return {a,(1-a)*p.ReservoirTemperature};
}
void update(const Parameters&,State&,Outputs& o,const hydra::Context& c,double a,double b,double q){
    o.Flow=q;o.PressureDrop=a-b; o.InletTemperature=c.ports.empty()?c.temperature:c.ports[q<0?1:0].temperature;
    o.OutletTemperature=c.ports.empty()?c.temperature:c.ports[q<0?0:1].temperature;
    o.HeatRate=c.density*c.specificHeat*std::abs(q)*(o.OutletTemperature-o.InletTemperature);
}
}
