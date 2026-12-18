#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_OR {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    // ctx.pins lists this block's connectors; "exists" follows the configured input count.
    bool any = false;
    for (const auto& pin : ctx.pins) if (pin.exists) any = any || pin.value != 0;
    out.Y = any ? 1.0 : 0.0;
}
}
