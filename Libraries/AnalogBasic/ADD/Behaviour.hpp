#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_ADD {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    // ctx.pins lists this block's connectors; "exists" follows the configured input count.
    double sum = 0;
    for (const auto& pin : ctx.pins) if (pin.exists) sum += pin.value;
    out.Y = sum;
}
}
