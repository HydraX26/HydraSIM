#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_XOR {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    out.Y = (in.X1 != 0) != (in.X2 != 0) ? 1.0 : 0.0;
}
}
