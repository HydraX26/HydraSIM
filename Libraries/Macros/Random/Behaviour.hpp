#pragma once
#include <cmath>
#include <random>
// Signal generator macro: Phase runs from 0 to 1 once per Period.
namespace component_Random {
void calculate(const Inputs&,Outputs& out,const Parameters& p,State& st,const hydra::Context& c){
    st.Phase=std::fmod(st.Phase+c.dt/p.Period,1.0);if(st.Phase<0)st.Phase+=1;
    const double x=st.Phase;
    static thread_local std::mt19937 noise{12345u};if(c.dt>0&&x<c.dt/p.Period+1e-12)out.Y=p.Offset+p.Amplitude*std::uniform_real_distribution<double>(-1.0,1.0)(noise);
}
}
