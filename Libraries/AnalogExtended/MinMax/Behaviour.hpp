#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_MinMax {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    out.Y = par.Mode == 0 ? std::min(in.X1,in.X2) : std::max(in.X1,in.X2);
}
}
