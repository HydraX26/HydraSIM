#include <stdexcept>
// HydraSIM original starter component. Edit this source in HydraDEV.
namespace component_AND {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    // ctx.pins lists this block's connectors; "exists" follows the configured input count.
    bool all = true;
    for (const auto& pin : ctx.pins) if (pin.exists) all = all && pin.value != 0;
    out.Y = all ? 1.0 : 0.0;
}
}
