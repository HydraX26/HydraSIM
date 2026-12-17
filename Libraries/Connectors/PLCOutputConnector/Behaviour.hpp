// Original HydraSIM signal connector.
namespace component_PLCOutputConnector {
void calculate(const Inputs& in, Outputs& out, const Parameters&, State&, const hydra::Context&) {out.Y=in.Value;}
}
