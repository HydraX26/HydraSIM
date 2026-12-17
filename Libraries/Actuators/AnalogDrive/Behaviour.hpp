#pragma once
#include <stdexcept>
#include <algorithm>
#include <cmath>
// HydraSIM original editable component. All calculations use SI except named display parameters.
namespace component_AnalogDrive {
// Rate-limited actuator; travel time is full stroke in seconds.
void calculate(const Inputs& in,Outputs& out,const Parameters& p,State& st,const hydra::Context& c){
    const double target=std::clamp(p.Mode==0?p.ManualPosition:in.Command,0.0,100.0);
    const double maxChange=100*c.dt/p.TravelTime;
    if(c.dt>0)st.Actual=std::clamp(st.Actual+std::clamp(target-st.Actual,-maxChange,maxChange),0.0,100.0);
    out.Position=st.Actual;
}
}
