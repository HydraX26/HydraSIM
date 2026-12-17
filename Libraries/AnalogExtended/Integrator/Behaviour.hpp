#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_Integrator {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    if (ctx.dt > 0) st.Integral = in.Reset != 0 ? 0 : st.Integral + par.Gain*in.X*ctx.dt;
    out.Y = st.Integral;
}
}
