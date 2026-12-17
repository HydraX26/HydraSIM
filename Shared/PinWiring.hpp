#pragma once
#include "Engineering.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
namespace hydra {
enum class PinRole { physical, input, output };
struct ChartPin {
    std::string object, name;
    PinRole role{};
    bool operator==(const ChartPin&) const = default;
};
inline bool chartPinExists(const Plant& p,const Library& library,const ChartPin& pin){
    auto o=std::find_if(p.objects.begin(),p.objects.end(),[&](const Object& x){return x.id==pin.object;});
    if(o==p.objects.end())return false;
    auto d=library.find(o->type);if(d==library.end())return false;
    if(pin.role==PinRole::physical){auto names=ports(*o,d->second);return std::find(names.begin(),names.end(),pin.name)!=names.end();}
    if(!chartSignalPin(o->type,pin.role==PinRole::output))return false;
    const auto& vars=pin.role==PinRole::input?d->second.inputs:d->second.outputs;
    return std::any_of(vars.begin(),vars.end(),[&](const Var& v){return v.name==pin.name;});
}
// Drives the filled or open state of a connector triangle. A bound PLC tag counts as a connection.
inline bool pinConnected(const Plant& p,const std::string& object,const std::string& name,PinRole role){
    for(const auto& l:role==PinRole::physical?p.links:p.signals){
        if(role!=PinRole::input&&l.a==object&&l.pa==name)return true;
        if(role!=PinRole::output&&l.b==object&&l.pb==name)return true;
    }
    if(role==PinRole::physical)return false;
    for(const auto& t:p.plcTags){const auto& m=t.mapping;if(m.object==object&&m.name==name&&m.role==(role==PinRole::input?unsigned(hydra::input):unsigned(hydra::output)))return true;}
    return false;
}
// Branch port A is the inlet and B the outlet; a boundary's single port is drawn pointing outward.
inline bool inletPort(const std::string& name){return name=="A"||(!name.empty()&&name[0]=='I');}
// Distances are in chart DIPs. A terminal always wins over a nearby text label.
inline std::optional<int> pinHit(long dx,long dy,double zoom,const std::string& name,PinRole role){
    if(std::abs(dx)<=9&&std::abs(dy)<=9&&dx*dx+dy*dy<=81)return int(dx*dx+dy*dy);
    int left=role==PinRole::output?7:-42;
    int width=std::min(42,int(name.size())*8+2);
    if(zoom>.7&&role!=PinRole::physical&&std::abs(dy)<=8&&dx>=left&&dx<left+width)return 100+int(std::abs(dy));
    return {};
}
// Shared orthogonal route geometry for rendering and hit testing, including remote stubs.
struct RoutePoint {long x,y;};
inline bool nearRouteSegment(RoutePoint p,RoutePoint a,RoutePoint b,long tolerance=4){
    const double dx=double(b.x)-a.x,dy=double(b.y)-a.y;
    const double length=dx*dx+dy*dy;
    const double t=length?std::clamp(((double(p.x)-a.x)*dx+(double(p.y)-a.y)*dy)/length,0.0,1.0):0.0;
    const double ex=double(p.x)-a.x-t*dx,ey=double(p.y)-a.y-t*dy;
    return ex*ex+ey*ey<=double(tolerance)*tolerance;
}
inline bool hitChartRoute(RoutePoint p,RoutePoint a,RoutePoint b,bool aVisible,bool bVisible){
    if(aVisible&&bVisible){long mid=a.x+(b.x-a.x)/2;return nearRouteSegment(p,a,{mid,a.y})||nearRouteSegment(p,{mid,a.y},{mid,b.y})||nearRouteSegment(p,{mid,b.y},b);}
    if(aVisible)return nearRouteSegment(p,a,{a.x+34,a.y});
    if(bVisible)return nearRouteSegment(p,b,{b.x-34,b.y});
    return false;
}
inline void connectChartPins(Plant& plant,const Library& library,ChartPin a,ChartPin b){
    if(!chartPinExists(plant,library,a)||!chartPinExists(plant,library,b))throw Error("A selected pin no longer exists");
    if(a==b)throw Error("Choose a different pin to finish the connection");
    bool signal=a.role!=PinRole::physical;
    if(signal!=(b.role!=PinRole::physical))throw Error("Choose two signal pins or two physical ports");
    if(signal){
        if(a.role==b.role)throw Error("Connect one output to one input");
        if(a.role==PinRole::input)std::swap(a,b);
    }
    editConnection(plant,library,{a.object,a.name,b.object,b.name},signal,false);
}
}
