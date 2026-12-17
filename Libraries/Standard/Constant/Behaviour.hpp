#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_Constant {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    out.Y = par.Value;
}
}
