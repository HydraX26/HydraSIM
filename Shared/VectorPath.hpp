#pragma once
// Portable vector geometry for component symbols: no Windows headers, so it is unit tested everywhere.
#include "Model.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
namespace hydra {
struct PathNode {VisualPoint p,in,out;};
// One subpath of straight and cubic Bezier segments, stored as SVG "M L C Z" text.
struct VectorPath {std::vector<PathNode> nodes;bool closed=false;};
inline constexpr std::size_t maxPathNodes=256;
inline bool samePoint(VisualPoint a,VisualPoint b){return std::abs(a.x-b.x)<1e-6&&std::abs(a.y-b.y)<1e-6;}
inline PathNode corner(double x,double y){return {{x,y},{x,y},{x,y}};}
inline VectorPath parsePath(const std::string& text){
    std::istringstream s(text);s.imbue(std::locale::classic());VectorPath path;char c=0;
    auto point=[&]{VisualPoint v{};if(!(s>>v.x>>v.y)||!std::isfinite(v.x)||!std::isfinite(v.y)||v.x<0||v.x>100||v.y<0||v.y>100)throw Error("Path coordinates must be numbers in 0..100");return v;};
    while(s>>c){
        if(path.closed)throw Error("Nothing may follow Z in a path");
        if(c=='M'){if(!path.nodes.empty())throw Error("A path has a single M command");auto v=point();path.nodes.push_back({v,v,v});}
        else if(path.nodes.empty())throw Error("A path starts with M");
        else if(c=='L'){auto v=point();path.nodes.push_back({v,v,v});}
        else if(c=='C'){auto a=point(),b=point(),v=point();path.nodes.back().out=a;path.nodes.push_back({v,b,v});}
        else if(c=='Z')path.closed=true;
        else throw Error("Paths support the M, L, C and Z commands");
        if(path.nodes.size()>maxPathNodes+1)throw Error("Too many path nodes");
    }
    if(path.closed&&path.nodes.size()>2&&samePoint(path.nodes.front().p,path.nodes.back().p)){path.nodes.front().in=path.nodes.back().in;path.nodes.pop_back();}
    if(path.nodes.size()<2||path.nodes.size()>maxPathNodes)throw Error("A path needs 2..256 nodes");
    return path;
}
inline std::string formatPath(const VectorPath& path){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(7);const auto n=path.nodes.size();if(!n)return {};
    auto put=[&](VisualPoint v){s<<' '<<v.x<<' '<<v.y;};
    s<<'M';put(path.nodes[0].p);
    for(std::size_t i=0;i<(path.closed?n:n-1);++i){const auto& a=path.nodes[i];const auto& b=path.nodes[(i+1)%n];
        if(samePoint(a.out,a.p)&&samePoint(b.in,b.p)){if(i+1<n){s<<" L";put(b.p);}}
        else{s<<" C";put(a.out);put(b.in);put(b.p);}}
    if(path.closed)s<<" Z";
    return s.str();
}
inline double roundUnit(double v){return std::round(std::clamp(v,0.0,100.0)*100)/100;}
template<class F> void mapPath(VectorPath& path,F f){for(auto& n:path.nodes){n.p=f(n.p);n.in=f(n.in);n.out=f(n.out);}}
// Node positions are local to the shape box, so moving, resizing and level bindings only change the box.
inline VectorPath toArtboard(const VisualShape& s){auto path=parsePath(s.path);mapPath(path,[&](VisualPoint v){return VisualPoint{s.x+v.x*s.w/100,s.y+v.y*s.h/100};});return path;}
inline void fitShape(VisualShape& s,VectorPath path){
    double l=100,t=100,r=0,b=0;mapPath(path,[&](VisualPoint v){v={roundUnit(v.x),roundUnit(v.y)};l=std::min(l,v.x);r=std::max(r,v.x);t=std::min(t,v.y);b=std::max(b,v.y);return v;});
    s.kind="path";s.x=l;s.y=t;s.w=roundUnit(r-l);s.h=roundUnit(b-t);
    mapPath(path,[&](VisualPoint v){return VisualPoint{r>l?roundUnit((v.x-l)*100/(r-l)):0,b>t?roundUnit((v.y-t)*100/(b-t)):0};});
    s.path=formatPath(path);
}
inline VectorPath rectanglePath(double x,double y,double w,double h){return {{corner(x,y),corner(x+w,y),corner(x+w,y+h),corner(x,y+h)},true};}
inline VectorPath ellipsePath(double x,double y,double w,double h){
    const double cx=x+w/2,cy=y+h/2,rx=w/2,ry=h/2,kx=rx*.5523,ky=ry*.5523;
    return {{{{cx,y},{cx-kx,y},{cx+kx,y}},{{x+w,cy},{x+w,cy-ky},{x+w,cy+ky}},{{cx,y+h},{cx+kx,y+h},{cx-kx,y+h}},{{x,cy},{x,cy+ky},{x,cy-ky}}},true};
}
inline VectorPath roundedPath(double x,double y,double w,double h){
    const double r=std::min(w,h)*.25,k=r*.4477;VectorPath p;p.closed=true;
    auto add=[&](double px,double py,double ix,double iy,double ox,double oy){p.nodes.push_back({{px,py},{ix,iy},{ox,oy}});};
    add(x+r,y,x+k,y,x+r,y);add(x+w-r,y,x+w-r,y,x+w-k,y);add(x+w,y+r,x+w,y+k,x+w,y+r);add(x+w,y+h-r,x+w,y+h-r,x+w,y+h-k);
    add(x+w-r,y+h,x+w-k,y+h,x+w-r,y+h);add(x+r,y+h,x+r,y+h,x+k,y+h);add(x,y+h-r,x,y+h-k,x,y+h-r);add(x,y+r,x,y+r,x,y+k);
    return p;
}
// A regular polygon, or a star when inner < 1, stretched to fill the box.
inline VectorPath polygonPath(double x,double y,double w,double h,int sides,double inner=1){
    sides=std::clamp(sides,3,24);const int count=inner<1?sides*2:sides;std::vector<VisualPoint> v;double l=1,t=1,r=-1,b=-1;
    for(int i=0;i<count;++i){const double a=-1.5707963267948966+i*6.283185307179586/count,k=inner<1&&(i&1)?inner:1;VisualPoint q{std::cos(a)*k,std::sin(a)*k};v.push_back(q);l=std::min(l,q.x);r=std::max(r,q.x);t=std::min(t,q.y);b=std::max(b,q.y);}
    VectorPath p;p.closed=true;for(auto q:v)p.nodes.push_back(corner(x+(q.x-l)*w/(r-l),y+(q.y-t)*h/(b-t)));return p;
}
inline VisualPoint cubicPoint(const PathNode& a,const PathNode& b,double t){const double u=1-t,c0=u*u*u,c1=3*u*u*t,c2=3*u*t*t,c3=t*t*t;return {c0*a.p.x+c1*a.out.x+c2*b.in.x+c3*b.p.x,c0*a.p.y+c1*a.out.y+c2*b.in.y+c3*b.p.y};}
inline std::vector<VisualPoint> flattenPath(const VectorPath& path){
    std::vector<VisualPoint> out;const auto n=path.nodes.size();if(!n)return out;out.push_back(path.nodes[0].p);
    for(std::size_t i=0;i<(path.closed?n:n-1);++i)for(int k=1;k<=16;++k)out.push_back(cubicPoint(path.nodes[i],path.nodes[(i+1)%n],k/16.0));
    return out;
}
inline double segmentDistance(VisualPoint p,VisualPoint a,VisualPoint b){const double dx=b.x-a.x,dy=b.y-a.y,l=dx*dx+dy*dy,t=l?std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/l,0.0,1.0):0;return std::hypot(p.x-a.x-t*dx,p.y-a.y-t*dy);}
inline void rotatePath(VectorPath& p,VisualPoint c,double degrees){
    const double a=degrees*3.14159265358979323846/180,cs=std::cos(a),sn=std::sin(a);
    mapPath(p,[&](VisualPoint v){return VisualPoint{c.x+(v.x-c.x)*cs-(v.y-c.y)*sn,c.y+(v.x-c.x)*sn+(v.y-c.y)*cs};});
}
inline VectorPath cornerPath(double x,double y,double w,double h,const double (&radius)[4]){
    VectorPath p;p.closed=true;const double side=std::min(w,h);
    const VisualPoint at[4]{{x,y},{x+w,y},{x+w,y+h},{x,y+h}},before[4]{{0,1},{-1,0},{0,-1},{1,0}},after[4]{{1,0},{0,1},{-1,0},{0,-1}};
    for(int i=0;i<4;++i){const double r=radius[i]*side/100,k=r*(1-.5523);const auto c=at[i];
        if(r<=0){p.nodes.push_back(corner(c.x,c.y));continue;}
        const VisualPoint from{c.x+before[i].x*r,c.y+before[i].y*r},to{c.x+after[i].x*r,c.y+after[i].y*r};
        p.nodes.push_back({from,from,{c.x+before[i].x*k,c.y+before[i].y*k}});p.nodes.push_back({to,{c.x+after[i].x*k,c.y+after[i].y*k},to});}
    return p;
}
// The outline of any geometric shape inside the box (x,y,w,h), in that box's coordinate system.
// Rotation is applied here, so pass device or chart units to keep angles true.
inline VectorPath shapeOutline(const VisualShape& s,double x,double y,double w,double h){
    VectorPath p;
    if(s.kind=="path"){p=parsePath(s.path);mapPath(p,[&](VisualPoint v){return VisualPoint{x+v.x*w/100,y+v.y*h/100};});}
    else if(s.kind=="ellipse")p=ellipsePath(x,y,w,h);
    else if(s.kind=="polygon")p=polygonPath(x,y,w,h,s.sides,s.inner);
    else if(s.kind=="line"||s.kind=="lineup"){const bool up=s.kind=="lineup";p.nodes={corner(x,up?y+h:y),corner(x+w,up?y:y+h)};}
    else p=cornerPath(x,y,w,h,s.radius);
    if(s.rotation!=0)rotatePath(p,{x+w/2,y+h/2},s.rotation);
    return p;
}
// Hit testing in artboard units. Unfilled shapes are picked by their outline only.
inline bool shapeContains(const VisualShape& s,VisualPoint p,double tolerance,double width=100,double height=100){
    p={p.x*width/100,p.y*height/100};
    const double x=s.x*width/100,y=s.y*height/100,w=s.w*width/100,h=s.h*height/100;
    if(s.kind=="text"||s.kind=="control")return p.x>=x-tolerance&&p.x<=x+w+tolerance&&p.y>=y-tolerance&&p.y<=y+h+tolerance;
    const auto v=flattenPath(shapeOutline(s,x,y,w,h));bool inside=false;const bool open=s.kind=="line"||s.kind=="lineup";
    for(std::size_t i=0,j=v.size()-1;i<v.size();j=i++){if(!open&&s.filled&&((v[i].y>p.y)!=(v[j].y>p.y))&&p.x<(v[j].x-v[i].x)*(p.y-v[i].y)/(v[j].y-v[i].y)+v[i].x)inside=!inside;
        if(i&&segmentDistance(p,v[i-1],v[i])<=tolerance)return true;}
    return inside;
}
// Ramer-Douglas-Peucker reduction, then tangent handles, for the freehand pencil.
inline VectorPath freehandPath(const std::vector<VisualPoint>& raw,double tolerance=.9){
    std::vector<bool> keep(raw.size());VectorPath path;if(raw.size()<2)return path;keep.front()=keep.back()=true;
    std::vector<std::pair<std::size_t,std::size_t>> todo{{0,raw.size()-1}};
    while(!todo.empty()){auto [a,b]=todo.back();todo.pop_back();double worst=tolerance;std::size_t at=0;for(auto i=a+1;i<b;++i){double d=segmentDistance(raw[i],raw[a],raw[b]);if(d>worst){worst=d;at=i;}}if(at){keep[at]=true;todo.push_back({a,at});todo.push_back({at,b});}}
    for(std::size_t i=0;i<raw.size()&&path.nodes.size()<maxPathNodes;++i)if(keep[i])path.nodes.push_back(corner(raw[i].x,raw[i].y));
    for(std::size_t i=1;i+1<path.nodes.size();++i){auto& n=path.nodes[i];const auto a=path.nodes[i-1].p,b=path.nodes[i+1].p;const double dx=(b.x-a.x)/6,dy=(b.y-a.y)/6;n.in={roundUnit(n.p.x-dx),roundUnit(n.p.y-dy)};n.out={roundUnit(n.p.x+dx),roundUnit(n.p.y+dy)};}
    return path;
}
inline void flipShape(VisualShape& s,bool horizontal){
    if(s.kind=="line"||s.kind=="lineup"){s.kind=s.kind=="line"?"lineup":"line";return;}
    if(s.kind!="path")return;
    auto p=parsePath(s.path);mapPath(p,[&](VisualPoint v){return horizontal?VisualPoint{s.w>0?100-v.x:0,v.y}:VisualPoint{v.x,s.h>0?100-v.y:0};});s.path=formatPath(p);
}
// Connector triangle centred on the wire end. Inputs point into the object, outputs point away from it.
inline std::array<VisualPoint,3> pinTriangle(VisualPoint at,double left,double top,double width,double height,bool input,double size){
    const double d[4]{std::abs(at.x-left),std::abs(left+width-at.x),std::abs(at.y-top),std::abs(top+height-at.y)};
    const int side=int(std::min_element(d,d+4)-d);
    VisualPoint n{side==0?-1.0:side==1?1.0:0.0,side==2?-1.0:side==3?1.0:0.0};if(input)n={-n.x,-n.y};
    const double h=size/2;
    return {{{at.x+n.x*h,at.y+n.y*h},{at.x-n.x*h-n.y*h,at.y-n.y*h+n.x*h},{at.x-n.x*h+n.y*h,at.y-n.y*h-n.x*h}}};
}
}
