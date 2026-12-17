#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_Pipe {
// Full, incompressible pipe. Poiseuille resistance + fixed Darcy factor and minor losses.
// This smooth composite is an engineering approximation, not an exact transition model.
hydra::BranchLaw law(const Parameters& par, const State&, const hydra::Context& ctx) {
    constexpr double pi=3.141592653589793, g=9.80665;
    double d2=par.Diameter*par.Diameter;
    double conductance=pi*d2*d2/(128*ctx.viscosity*par.Length);
    const double area=pi*d2/4;
    const double r=ctx.density*(par.DarcyFactor*par.Length/par.Diameter+par.MinorLoss)/(2*area*area);
    return {conductance,ctx.density*g*par.Length*std::sin(par.Inclination*pi/180),r+par.QuadraticLoss};
}
void update(const Parameters& par, State&, Outputs& out, const hydra::Context& ctx, double a, double b, double q) {
    double area=3.141592653589793*par.Diameter*par.Diameter/4;
    out.Flow=q;out.Volume=area*par.Length;out.Reynolds=ctx.density*std::abs(q/area)*par.Diameter/ctx.viscosity;out.PressureA=a;out.PressureB=b;out.MassFlow=ctx.density*q;out.Velocity=q/area;out.Temperature=ctx.ports.empty()?ctx.temperature:ctx.ports[q<0?1:0].temperature;
}
}
