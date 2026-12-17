#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_PressureBoundary {
double pressure(const Parameters& par, const State&, const hydra::Context&) { return par.Pressure; }
double sourceTemperature(const Parameters& p,const State&,const hydra::Context& c,std::size_t){return p.Temperature>0?p.Temperature:c.temperature;}
void update(const Parameters& par, State&, Outputs& out, const hydra::Context& c, double p, double q) { out.P=p;out.NetFlow=q;out.ActualTemperature=q>0&&!c.ports.empty()?c.ports[0].temperature:(par.Temperature>0?par.Temperature:c.temperature); }
}
