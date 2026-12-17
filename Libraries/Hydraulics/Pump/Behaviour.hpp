#pragma once
#include <stdexcept>
#include <algorithm>
#include <cmath>
// HydraSIM original editable component. All calculations use SI except named display parameters.
namespace component_Pump {
// Simplified centrifugal pump affinity law: head scales with speed squared.
// Signed monotone curve, reverse flow allowed; no cavitation or shaft dynamics.
double speed(const Parameters& p,const hydra::Context& c) {return std::clamp(p.Mode==0?p.ManualSpeed:c.input("Speed"),0.0,200.0);}
hydra::BranchLaw law(const Parameters& p,const State&,const hydra::Context& c) {
    if(p.NominalPressure>=p.ShutoffPressure) throw std::runtime_error("Pump: nominal pressure must be below shutoff pressure");
    double n=speed(p,c)/100.0;
    return {0.01,-p.ShutoffPressure*n*n,(p.ShutoffPressure-p.NominalPressure)/(p.NominalFlow*p.NominalFlow)};
}
void update(const Parameters& p,State&,Outputs& o,const hydra::Context& c,double a,double b,double q) {o.SpeedActual=speed(p,c);o.Flow=q;o.MassFlow=c.density*q;o.PressureRise=b-a;}
}
