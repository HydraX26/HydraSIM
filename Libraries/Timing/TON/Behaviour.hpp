#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_TON {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    if (ctx.dt > 0) st.Elapsed = in.Enable != 0 ? std::min(par.Delay,st.Elapsed+ctx.dt) : 0;
    out.Q = in.Enable != 0 && st.Elapsed >= par.Delay ? 1.0 : 0.0;
    out.ET = in.Enable != 0 ? st.Elapsed : 0;
}
}
