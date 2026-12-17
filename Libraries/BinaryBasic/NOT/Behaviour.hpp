#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_NOT {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    out.Y = in.X == 0 ? 1.0 : 0.0;
}
}
