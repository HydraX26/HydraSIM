#pragma once
#include <stdexcept>
#include <algorithm>
#include <cmath>
// HydraSIM original editable component. All calculations use SI except named display parameters.
namespace component_Valve {
// Position is percent. Kvs/Kv0 are m3/h at 1 bar for water (1000 kg/m3).
double opening(const Parameters& p,const hydra::Context& c) {
    return std::clamp(p.Mode==0?p.ManualPosition:c.input("Position"),0.0,100.0);
}
hydra::BranchLaw law(const Parameters& p,const State&,const hydra::Context& c) {
    if(p.Kv0>p.Kvs) throw std::runtime_error("Valve: Kv0 exceeds Kvs");
    const double x=opening(p,c)/100.0;
    double f=x;
    if(p.Characteristic==1) f=x*x;
    if(p.Characteristic==2) f=std::expm1(x*std::log(p.Rangeability))/(p.Rangeability-1);
    const double kv=p.Kv0+(p.Kvs-p.Kv0)*f;
    // Small linear term regularizes the zero-flow derivative. Reverse flow is allowed.
    return {0.01,0,1e5*(c.density/1000.0)*std::pow(3600.0/kv,2)};
}
void update(const Parameters& p,State&,Outputs& o,const hydra::Context& c,double a,double b,double q) {
    o.Opening=opening(p,c);o.Flow=q;o.MassFlow=c.density*q;o.DeltaP=a-b;
}
}
