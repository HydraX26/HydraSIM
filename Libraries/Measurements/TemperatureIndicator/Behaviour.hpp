#pragma once
#include <stdexcept>
#include <algorithm>
#include <cmath>
// HydraSIM original editable component. All calculations use SI except named display parameters.
namespace component_TemperatureIndicator {
// Signal-level indicator: does not affect the hydraulic topology.
void calculate(const Inputs& in,Outputs& out,const Parameters& p,State&,const hydra::Context&) {
    if(p.LowLimit>p.HighLimit) throw std::runtime_error("Indicator: low limit exceeds high limit");
    out.Value=in.X;out.Alarm=(in.X<p.LowLimit||in.X>p.HighLimit)?1.0:0.0;
}
}
