#include <algorithm>
#include <cmath>
#include <stdexcept>
// HydraSIM original editable chart palette type.
namespace component_ControlSlider {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    if (!(par.Maximum > par.Minimum)) throw std::runtime_error("Maximum must exceed Minimum");
    out.Y = par.Minimum+(par.Maximum-par.Minimum)*par.Position/100.0;
}
}
