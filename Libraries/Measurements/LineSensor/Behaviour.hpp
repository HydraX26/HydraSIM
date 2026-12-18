#pragma once
// Reads variables by name from the line wired to input "Line".
// Add your own: ctx.pin("Line").field("Concentration")
namespace component_LineSensor {
void calculate(const Inputs&,Outputs& out,const Parameters&,State&,const hydra::Context& ctx) {
    const auto line=ctx.pin("Line");
    out.Temperature=line.field("Temperature",ctx.temperature);
    out.Flow=line.field("Flow");
    out.Pressure=line.field("Pressure");
}
}
