#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_DIV {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    if (in.X2 == 0) throw std::runtime_error("DIV: denominator is zero");
    out.Y = in.X1 / in.X2;
}
}
