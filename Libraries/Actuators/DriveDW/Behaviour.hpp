#pragma once
#include <algorithm>
#include <cstdint>
// Example drive telegram: command DW = code (high word) + speed setpoint (low word);
// status DW = state code (high word) + actual speed (low word). Edit to match the real inverter.
namespace component_DriveDW {
//#section Functions
// Helper functions shared by the initialization and the cyclic calculation.

//#section Initialization
void initialize(Inputs& in, Outputs& out, const Parameters& p, State& st, const hydra::Context& c) {
    st.Actual=0.0;
    out.Status=static_cast<std::uint32_t>(static_cast<std::uint16_t>(p.StoppedCode))<<16;
    out.Speed=0.0;
}
//#section Cyclic calculation
void calculate(const Inputs& in,Outputs& out,const Parameters& p,State& st,const hydra::Context& c){
    const std::uint32_t command=static_cast<std::uint32_t>(in.Command);
    const std::uint16_t code=static_cast<std::uint16_t>(command>>16);
    const bool run=code==static_cast<std::uint16_t>(p.RunForwardCode);
    const double target=run?std::min(double(command&0xFFFFu),double(p.MaxSpeed)):0.0;
    if(p.RampTime<=0)st.Actual=target;
    else if(c.dt>0){const double change=p.MaxSpeed*c.dt/p.RampTime;st.Actual+=std::clamp(target-st.Actual,-change,change);}
    const std::uint16_t speed=static_cast<std::uint16_t>(st.Actual+0.5);
    const std::uint16_t state=static_cast<std::uint16_t>(run?p.RunningForwardCode:p.StoppedCode);
    // While ramping down after the run code is removed the low word still reports the real speed.
    out.Status=(std::uint32_t(state)<<16)|speed;
    out.Speed=st.Actual;
}
//#end
}
