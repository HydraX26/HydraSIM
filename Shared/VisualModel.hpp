#pragma once
#include <string>
#include <vector>
#include <optional>
#include <functional>
#include <cstdint>
namespace hydra {
struct Definition;
// Normalized coordinates, 0..100; RGB is 0xRRGGBB. Visuals are declarative, not executable.
struct VisualShape {
    std::string view="basic", kind="rect";
    double x=10,y=10,w=80,h=80;
    std::uint32_t color=0x607B91, alternate=0x16A34A;
    std::string caption, property="none", field="-";
    double low=0,high=1;
    // Optional "style" and "path" suffixes; defaults reproduce the original flat primitives.
    bool filled=true;long stroke=-1;double strokeWidth=1.5;
    std::string path;
    // Editor properties. radius is per corner (top-left, clockwise) as a percentage of the shorter side.
    std::string name,group;
    double rotation=0;
    double radius[4]{0,0,0,0};
    int sides=6;double inner=1;
    bool hidden=false;
};
// endX < 0 means x. "I*", "O*", "input.*" and "output.*" are lines along which pins are spread.
struct VisualAnchor {std::string port;double x=0,y=50,endY=50,endX=-1;};
struct VisualPoint {double x,y;};
struct ResolvedShape {VisualShape shape;bool visible=true;};
using VisualLookup=std::function<std::optional<double>(const std::string&)>;
void validateVisuals(const Definition&);
std::string serializeVisuals(const Definition&);
std::optional<VisualPoint> visualAnchor(const Definition&,const std::string& port,int inCount,int outCount);
std::optional<double> visualDefault(const Definition&,const std::string& field);
ResolvedShape resolveVisual(const VisualShape&,const VisualLookup&,const Definition* definition=nullptr);
}
