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
    return signalPinExists(d->second,pin.name,pin.role==PinRole::output,o->in,o->out);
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
// Distances are in chart DIPs. Pins carry no text labels, so only the terminal itself is a target.
inline std::optional<int> pinHit(long dx,long dy){
    if(std::abs(dx)<=9&&std::abs(dy)<=9&&dx*dx+dy*dy<=81)return int(dx*dx+dy*dy);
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
// Orthogonal polyline through the user's bend points, leaving a and arriving at b horizontally.
inline std::vector<RoutePoint> routeThrough(RoutePoint a,const std::vector<RoutePoint>& bends,RoutePoint b){
    std::vector<RoutePoint> out{a};
    for(const auto& v:bends){out.push_back({v.x,out.back().y});out.push_back(v);}
    if(bends.empty()){const long mid=a.x+(b.x-a.x)/2;out.push_back({mid,a.y});out.push_back({mid,b.y});}else out.push_back({out.back().x,b.y});
    out.push_back(b);return out;
}
inline bool hitChartRoute(RoutePoint p,RoutePoint a,RoutePoint b,bool aVisible,bool bVisible,const std::vector<RoutePoint>& bends={}){
    if(aVisible&&bVisible){const auto r=routeThrough(a,bends,b);for(std::size_t i=1;i<r.size();++i)if(nearRouteSegment(p,r[i-1],r[i]))return true;return false;}
    if(aVisible)return nearRouteSegment(p,a,{a.x+34,a.y});
    if(bVisible)return nearRouteSegment(p,b,{b.x-34,b.y});
    return false;
}
// A present pin is drawn whether or not it is wired.
inline bool pinShown(const Definition& d,const Object& o,const std::string& name,bool output){
    return signalPinExists(d,name,output,o.in,o.out)&&pinPresent(d,o,name);
}
// An optional output that is wired or PLC-bound becomes present, and objects grow to keep their pins apart.
inline void normalizePins(Plant& p,const Library& library){
    for(auto& o:p.objects){
        auto d=library.find(o.type);if(d==library.end())continue;
        // Only a drawn wire makes an optional connector visible; a PLC assignment stays in Properties, as in SIMIT.
        auto wired=[&](const std::string& name){return std::any_of(p.signals.begin(),p.signals.end(),[&](const Link& l){return (l.a==o.id&&l.pa==name)||(l.b==o.id&&l.pb==name);});};
        for(const auto& name:d->second.quiet)if(!pinPresent(d->second,o,name)&&wired(name))o.pins.push_back(name);
        double w=o.width,h=o.height;pinLayout(d->second,o,w,h);o.width=w;o.height=h;
    }
}
// True when wiring a to b reads one variable off a line, so the caller has to choose which.
inline bool needsLinePick(const Plant& p,const Library& library,ChartPin a,ChartPin b){
    if(a.role==PinRole::input)std::swap(a,b);
    if(a.role!=PinRole::output||b.role!=PinRole::input)return false;
    auto from=std::find_if(p.objects.begin(),p.objects.end(),[&](const Object& o){return o.id==a.object;});
    auto to=std::find_if(p.objects.begin(),p.objects.end(),[&](const Object& o){return o.id==b.object;});
    if(from==p.objects.end()||to==p.objects.end()||!library.count(from->type)||!library.count(to->type))return false;
    if(!lineOutput(library.at(from->type),a.name))return false;
    for(const auto& v:library.at(to->type).inputs)if(v.name==b.name)return !lineInput(v);
    return false;
}
inline void connectChartPins(Plant& plant,const Library& library,ChartPin a,ChartPin b,const std::string& pick={}){
    if(!chartPinExists(plant,library,a)||!chartPinExists(plant,library,b))throw Error("A selected pin no longer exists");
    if(a==b)throw Error("Choose a different pin to finish the connection");
    bool signal=a.role!=PinRole::physical;
    if(signal!=(b.role!=PinRole::physical))throw Error("Choose two signal pins or two physical ports");
    if(signal){
        if(a.role==b.role)throw Error("Connect one output to one input");
        if(a.role==PinRole::input)std::swap(a,b);
    }
    editConnection(plant,library,{a.object,a.name,b.object,b.name,{},needsLinePick(plant,library,a,b)?pick:std::string{}},signal,false);
}
}
