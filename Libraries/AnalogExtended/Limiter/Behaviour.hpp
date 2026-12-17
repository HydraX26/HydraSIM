#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_Limiter {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    if (par.Low > par.High) throw std::runtime_error("Limiter: Low exceeds High");
    out.Y = std::clamp(in.X,par.Low,par.High);
}
}
