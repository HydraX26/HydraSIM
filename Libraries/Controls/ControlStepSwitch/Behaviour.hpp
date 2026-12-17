#include <algorithm>
#include <cmath>
#include <stdexcept>
// HydraSIM original editable chart palette type.
namespace component_ControlStepSwitch {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    out.Y = par.Position;
}
}
