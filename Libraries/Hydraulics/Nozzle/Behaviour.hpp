#pragma once
#include <stdexcept>
#include <algorithm>
#include <cmath>
// HydraSIM original editable component. All calculations use SI except named display parameters.
namespace component_Nozzle {
hydra::BranchLaw law(const Parameters& p,const State&,const hydra::Context& c) {return {0.01,0,1e5*(c.density/1000.0)*std::pow(3600.0/p.Kvs,2)};}
void update(const Parameters&,State&,Outputs& o,const hydra::Context& c,double a,double b,double q){o.Flow=q;o.MassFlow=c.density*q;o.DeltaP=a-b;}
}
