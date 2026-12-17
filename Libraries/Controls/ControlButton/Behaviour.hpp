#include <algorithm>
#include <cmath>
#include <stdexcept>
// HydraSIM original editable chart palette type.
namespace component_ControlButton {
void calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {
    if (st.LastTrigger < 0) { st.LastTrigger=par.Trigger; st.Remaining=0; }
    else if (par.Trigger != st.LastTrigger) { st.LastTrigger=par.Trigger; st.Remaining=par.Duration; }
    else st.Remaining=std::max(0.0,st.Remaining-ctx.dt);
    out.Y=st.Remaining>1e-12?1.0:0.0;
}
}
