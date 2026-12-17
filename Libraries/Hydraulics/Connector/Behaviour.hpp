#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_Connector {
void update(const Parameters&, State&, Outputs& out, const hydra::Context& c, double p, double q) { out.P=p;out.NetFlow=q; double incoming=0,weighted=0; for(auto& port:c.ports)if(port.flowIntoObject>0){incoming+=port.flowIntoObject;weighted+=port.flowIntoObject*port.temperature;}out.Temperature=incoming>0?weighted/incoming:(c.ports.empty()?c.temperature:c.ports[0].temperature); }
}
