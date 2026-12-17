#include <algorithm>
#include <cmath>
#include <stdexcept>
// HydraSIM original editable chart palette type.
namespace component_ControlBinaryDisplay {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    out.Active = in.Value != 0 ? 1.0 : 0.0;
}
}
