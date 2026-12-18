#pragma once
#include <cmath>
#include <random>
// Signal generator macro: Phase runs from 0 to 1 once per Period.
namespace component_Square {
void calculate(const Inputs&,Outputs& out,const Parameters& p,State& st,const hydra::Context& c){
    st.Phase=std::fmod(st.Phase+c.dt/p.Period,1.0);if(st.Phase<0)st.Phase+=1;
    const double x=st.Phase;
    out.Y=p.Offset+(x<0.5?p.Amplitude:-p.Amplitude);
}
}
