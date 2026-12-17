#pragma once
#include <stdexcept>
namespace component_HeatPipe {
hydra::BranchLaw law(const Parameters& p,const State&,const hydra::Context&){return {p.Conductance,0,0};}
// Constant electric heat input, applied to flowing liquid only. No pipe thermal storage.
hydra::ThermalLaw thermalLaw(const Parameters& p,const State&,const hydra::Context& c,double q){
    const double power=p.Mode==0?p.Power:c.input("PowerCommand");
    if(!hydra::finite(power)||power<0)throw std::runtime_error("HeatPipe: power must be nonnegative and finite");
    return std::abs(q)>p.MinimumFlow?hydra::ThermalLaw{1,power/(c.density*c.specificHeat*std::abs(q))}:hydra::ThermalLaw{};
}
void update(const Parameters&,State&,Outputs& o,const hydra::Context& c,double a,double b,double q){
    o.Flow=q;o.PressureDrop=a-b; o.InletTemperature=c.ports.empty()?c.temperature:c.ports[q<0?1:0].temperature;
    o.OutletTemperature=c.ports.empty()?c.temperature:c.ports[q<0?0:1].temperature;
    o.HeatRate=c.density*c.specificHeat*std::abs(q)*(o.OutletTemperature-o.InletTemperature);
}
}
