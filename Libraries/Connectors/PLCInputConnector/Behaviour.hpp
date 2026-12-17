// Original HydraSIM signal connector.
namespace component_PLCInputConnector {
void calculate(const Inputs& in, Outputs& out, const Parameters&, State&, const hydra::Context&) {out.Value=in.X;}
}
