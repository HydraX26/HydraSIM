#pragma once
#include <stdexcept>
#include <algorithm>
#include <cmath>
// HydraSIM original editable component. All calculations use SI except named display parameters.
namespace component_PipeMeasure {
// Near-ideal measuring branch, with a finite linear resistance for numerical conditioning.
// Report the actual upstream liquid temperature for either flow direction.
hydra::BranchLaw law(const Parameters& p,const State&,const hydra::Context&){return {p.Conductance,0,0};}
void update(const Parameters&,State&,Outputs& o,const hydra::Context& c,double a,double b,double q){o.Pressure=(a+b)/2;o.Flow=q;o.MassFlow=c.density*q;o.Temperature=c.ports.empty()?c.temperature:c.ports[q<0?1:0].temperature;}
}
