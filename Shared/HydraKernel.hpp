#pragma once
#include "HydraABI.hpp"
#include <array>
#include <span>
#include <type_traits>
#include <string_view>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>

namespace hydra {
struct PortSample { double pressure=0, flowIntoObject=0; bool connected=false; double temperature=293.15; };
struct InputSample { std::string_view name; double value; };
// Signal connector data types. Values travel as double; the type says how to read them.
enum class type { boolean, int32, real, word, dword };
// One named quantity carried by a line (Pressure, Temperature, Flow, MassFlow, Density or a plant variable).
struct LineValue { std::string_view name; double value=0; };
// exists: the object was configured with this connector. connected: something drives or reads it.
struct PinSample {
    std::string_view name;
    double value=0;
    bool exists=false, connected=false;
    hydra::type type=hydra::type::real;
    // Filled for connectors declared "type input Name line" and wired to a line tap.
    std::span<const LineValue> line{};
    bool asBool() const { return value!=0; }
    std::int32_t asInt() const { return static_cast<std::int32_t>(std::llround(value)); }
    double field(std::string_view key,double fallback=0) const {
        for (const auto& entry : line) if (entry.name==key) return entry.value;
        return fallback;
    }
};
// Stores a connector value into a typed field.
template<class T> void assign(T& destination,double value){
    if constexpr(std::is_same_v<T,bool>) destination=value!=0;
    else if constexpr(std::is_integral_v<T>) destination=static_cast<T>(std::llround(value));
    else destination=static_cast<T>(value);
}
struct Context {
    double density, viscosity, time, dt;
    TraceCallback trace=nullptr; void* traceUser=nullptr; const char* object="";
    unsigned inCount=0,outCount=0;
    std::span<const PortSample> ports{};
    double temperature=293.15, specificHeat=4182, thermalConductivity=.598;
    // Physical commands are sampled from the previous accepted tick. No allocation.
    std::span<const InputSample> inputs{};
    // Signal components: this object's connectors in declaration order (X1, X2, ...).
    std::span<const PinSample> pins{}, outputPins{};
    PinSample pin(std::string_view name) const {
        for (const auto& entry : pins) if (entry.name==name) return entry;
        return {};
    }
    PinSample outputPin(std::string_view name) const {
        for (const auto& entry : outputPins) if (entry.name==name) return entry;
        return {};
    }
    double input(std::string_view name, double fallback=0) const {
        for (const auto& entry : inputs) if (entry.name==name) return entry.value;
        return fallback;
    }
    void log(std::uint32_t level,const char* message) const {
        if(trace && message) trace(traceUser,level,object,message);
    }
};
// Signed pressure drop: pA-pB-head = q/conductance + quadratic*q*abs(q).
// Zero conductance closes a branch. Existing two-member initializers remain valid.
struct BranchLaw { double conductance, head; double quadratic=0; };
inline constexpr double gravity = 9.80665;
inline bool finite(double x) { return std::isfinite(x); }
struct Edge { std::size_t a,b; BranchLaw law; };
struct SolverSettings { unsigned iterations=40; double absolute=1e-10, relative=1e-8; };
enum class SolveStatus { success, invalid, unanchored, singular, noProgress, iterationLimit };
struct SolveReport { SolveStatus status=SolveStatus::success; unsigned iterations=0; double residual=0; };
inline const char* solveMessage(SolveStatus s) {
    switch(s){case SolveStatus::success:return "Hydraulic solver converged";case SolveStatus::invalid:return "Hydraulic solver: invalid/non-finite branch law or boundary";case SolveStatus::unanchored:return "Hydraulic solver: open-flow island has no pressure reference";case SolveStatus::singular:return "Hydraulic solver: singular or ill-conditioned Jacobian";case SolveStatus::noProgress:return "Hydraulic solver: nonlinear line search failed";case SolveStatus::iterationLimit:return "Hydraulic solver: iteration limit exceeded";}return "Hydraulic solver: unknown error";
}
// Monotonic passive branch relation, analytically inverted without subtractive cancellation.
inline bool evaluateBranch(const BranchLaw& law,double delta,double& q,double& derivative){
    const auto [g,h,r]=law;
    if(!finite(g)||!finite(h)||!finite(r)||!finite(delta)||g<0||r<0)return false;
    if(g==0){q=derivative=0;return true;}
    const double d=delta-h;
    if(!finite(d))return false;
    if(r==0){q=g*d;derivative=g;return finite(q);}
    const double a=1/g;
    const double z=2*std::sqrt(r)*std::sqrt(std::abs(d));
    const double denom=std::hypot(a,z);
    if(!finite(denom)||!(denom>0))return false;
    // q = 2*d/(a+sqrt(a*a+4*r*abs(d))), scaled to avoid overflow in 2*d.
    q=d/(.5*a+.5*denom); derivative=1/denom;
    return finite(q)&&finite(derivative)&&derivative>0;
}
// Per-instance heap-backed scratch supplied by the generated runtime. No step allocations.
template<std::size_t N,std::size_t E> struct NetworkWorkspace {
    std::array<std::array<double,N>,N> matrix{};
    std::array<double,N> residual{}, scale{}, rhs{}, trial{}, accepted{};
    std::array<double,E> trialFlow{}, acceptedFlow{};
    std::array<bool,N> reached{};
};
template<std::size_t N> bool linearCorrection(std::array<std::array<double,N>,N>& a,std::array<double,N>& b){
    for(std::size_t i=0;i<N;++i){double scale=0;for(double v:a[i])scale=std::max(scale,std::abs(v));if(!(scale>0)||!finite(scale))return false;for(double& v:a[i])v/=scale;b[i]/=scale;if(!finite(b[i]))return false;}
    for(std::size_t k=0;k<N;++k){std::size_t pivot=k;for(std::size_t i=k+1;i<N;++i)if(std::abs(a[i][k])>std::abs(a[pivot][k]))pivot=i;if(std::abs(a[pivot][k])<1e-12)return false;std::swap(a[k],a[pivot]);std::swap(b[k],b[pivot]);for(std::size_t i=k+1;i<N;++i){double f=a[i][k]/a[k][k];a[i][k]=0;for(std::size_t j=k+1;j<N;++j)a[i][j]-=f*a[k][j];b[i]-=f*b[k];}}
    for(std::size_t i=N;i-- >0;){double v=b[i];for(std::size_t j=i+1;j<N;++j)v-=a[i][j]*b[j];b[i]=v/a[i][i];if(!finite(b[i]))return false;}return true;
}
// Cold-start estimate from a secant-linearized network, not zero absolute pressure.
// This reduces the first Newton residual for nearly ideal measuring branches.
// An unsuccessful estimate leaves the caller's pressures unchanged.
template<std::size_t N,std::size_t E> bool seedNetwork(const std::array<bool,N>& fixed,std::array<double,N>& p,const std::array<Edge,E>& edges,NetworkWorkspace<N,E>& w){
    if constexpr(N==0)return true;
    double scale=1000,lo=std::numeric_limits<double>::infinity(),hi=-lo;
    for(std::size_t i=0;i<N;++i)if(fixed[i]){lo=std::min(lo,p[i]);hi=std::max(hi,p[i]);}
    if(!finite(lo)||!finite(hi))return false;
    scale=std::max(scale,hi-lo);for(const auto& e:edges)scale=std::max(scale,std::abs(e.law.head));
    if(!finite(scale))return false;
    for(auto& row:w.matrix)row.fill(0);
    w.rhs.fill(0);
    for(std::size_t i=0;i<N;++i)if(fixed[i]){w.matrix[i][i]=1;w.rhs[i]=p[i];}
    for(const auto& e:edges){if(e.a>=N||e.b>=N||e.a==e.b)return false;double q=0,d=0;if(!evaluateBranch(e.law,e.law.head+scale,q,d))return false;double k=q/scale;if(!finite(k)||k<0)return false;
        if(!fixed[e.a]){w.matrix[e.a][e.a]+=k;w.matrix[e.a][e.b]-=k;w.rhs[e.a]+=k*e.law.head;}
        if(!fixed[e.b]){w.matrix[e.b][e.b]+=k;w.matrix[e.b][e.a]-=k;w.rhs[e.b]-=k*e.law.head;}
    }
    if(!linearCorrection(w.matrix,w.rhs))return false;
    for(std::size_t i=0;i<N;++i)if(!fixed[i])p[i]=w.rhs[i];
    return true;
}
template<std::size_t N,std::size_t E> SolveReport solveNetwork(const std::array<bool,N>& fixed,std::array<double,N>& p,const std::array<Edge,E>& edges,std::array<double,E>& q,NetworkWorkspace<N,E>& w,SolverSettings settings={}){
    SolveReport report; auto fail=[&](SolveStatus s){report.status=s;return report;};
    if(!settings.iterations||!finite(settings.absolute)||!finite(settings.relative)||settings.absolute<=0||settings.relative<0)return fail(SolveStatus::invalid);
    if constexpr(N==0){return E==0?report:fail(SolveStatus::invalid);} else {
    w.reached=fixed;
    for(std::size_t i=0;i<N;++i)if(!finite(p[i]))return fail(SolveStatus::invalid);
    for(const auto& e:edges){double v=0,d=0;if(e.a>=N||e.b>=N||e.a==e.b||!evaluateBranch(e.law,0,v,d))return fail(SolveStatus::invalid);}
    // Dynamic isolation (e.g. valves closed): pressure in floating islands is undefined.
    for(std::size_t pass=0;pass<N;++pass){bool changed=false;for(const auto& e:edges)if(e.law.conductance>0&&w.reached[e.a]!=w.reached[e.b]){w.reached[e.a]=w.reached[e.b]=true;changed=true;}if(!changed)break;}
    for(bool x:w.reached)if(!x)return fail(SolveStatus::unanchored);
    auto evaluate=[&](const auto& x,auto& flows,bool jac,double& norm,double& ratio){
        w.residual.fill(0);w.scale.fill(0);if(jac){for(auto& row:w.matrix)row.fill(0);for(std::size_t i=0;i<N;++i)if(fixed[i])w.matrix[i][i]=1;}
        for(std::size_t k=0;k<E;++k){const auto& e=edges[k];double v=0,d=0;if(!evaluateBranch(e.law,x[e.a]-x[e.b],v,d))return false;flows[k]=v;w.residual[e.a]+=v;w.residual[e.b]-=v;w.scale[e.a]+=std::abs(v);w.scale[e.b]+=std::abs(v);if(jac){if(!fixed[e.a]){w.matrix[e.a][e.a]+=d;w.matrix[e.a][e.b]-=d;}if(!fixed[e.b]){w.matrix[e.b][e.b]+=d;w.matrix[e.b][e.a]-=d;}}}
        norm=ratio=0;for(std::size_t i=0;i<N;++i){if(!finite(w.residual[i])||!finite(w.scale[i]))return false;if(!fixed[i]){norm=std::max(norm,std::abs(w.residual[i]));ratio=std::max(ratio,std::abs(w.residual[i])/(settings.absolute+settings.relative*w.scale[i]));}}return finite(norm)&&finite(ratio);
    };
    w.accepted=p;double norm=0,ratio=0;
    for(unsigned iteration=0;;++iteration){report.iterations=iteration;if(!evaluate(w.accepted,w.acceptedFlow,true,norm,ratio))return fail(SolveStatus::invalid);report.residual=norm;
        if(ratio<=1){p=w.accepted;q=w.acceptedFlow;return report;}
        if(iteration>=settings.iterations)return fail(SolveStatus::iterationLimit);
        for(std::size_t i=0;i<N;++i)w.rhs[i]=fixed[i]?0:-w.residual[i];
        if(!linearCorrection(w.matrix,w.rhs))return fail(SolveStatus::singular);
        bool accepted=false;for(double alpha=1;alpha>=1.0/4096;alpha*=.5){for(std::size_t i=0;i<N;++i)w.trial[i]=fixed[i]?p[i]:w.accepted[i]+alpha*w.rhs[i];double trialNorm=0,trialRatio=0;if(evaluate(w.trial,w.trialFlow,false,trialNorm,trialRatio)&&(trialNorm<norm||trialRatio<=1)){w.accepted=w.trial;accepted=true;break;}}
        if(!accepted)return fail(SolveStatus::noProgress);
    }
    }
}
// Compatibility helper for standalone SDK tests. Generated plants reuse persistent scratch.
template<std::size_t N,std::size_t E> bool solve(const std::array<bool,N>& fixed,std::array<double,N>& p,const std::array<Edge,E>& edges,std::array<double,E>& q){auto workspace=std::make_unique<NetworkWorkspace<N,E>>();return solveNetwork(fixed,p,edges,q,*workspace).status==SolveStatus::success;}
// Constant-density, constant-Cp advective energy transport. Temperatures in kelvin.
// A branch can define thermalLaw(par,state,context,signedFlow) via ADL.
// Tout = retention*Tin + offset; retention in [0,1]. No storage in branches.
struct ThermalLaw { double retention=1, offset=0; };
template<class P,class S> ThermalLaw branchThermal(const P& p,const S& s,const Context& c,double q){
    if constexpr(requires { thermalLaw(p,s,c,q); }) return thermalLaw(p,s,c,q);
    else return {};
}
// External nodes may supply a temperature; existing types inherit the plant medium.
template<class P,class S> double nodeTemperature(const P& p,const S& s,const Context& c,std::size_t port){
    if constexpr(requires { sourceTemperature(p,s,c,port); }) return sourceTemperature(p,s,c,port);
    else return c.temperature;
}
// Solve algebraic mixing at ideal junctions, using the same preallocated dense scratch.
// Fixed nodes are supplies/sinks or storage ports. A flowing island without an upstream
// temperature reference is rejected; stagnant nodes retain their last accepted value.
template<std::size_t N,std::size_t E> bool transportHeat(const std::array<bool,N>& fixed,
    std::array<double,N>& t,const std::array<Edge,E>& edges,const std::array<double,E>& q,
    const std::array<ThermalLaw,E>& laws,std::array<double,E>& delivered,NetworkWorkspace<N,E>& w,bool positive=true){
    w.reached=fixed; w.scale.fill(0); w.residual.fill(0);
    for(std::size_t i=0;i<N;++i)if(!finite(t[i])||(positive&&t[i]<=0))return false;
    for(std::size_t k=0;k<E;++k){const auto& e=edges[k];const auto& l=laws[k];
        if(e.a>=N||e.b>=N||!finite(q[k])||!finite(l.retention)||!finite(l.offset)||l.retention<0||l.retention>1)return false;
        if(q[k]==0)continue;
        auto a=q[k]>0?e.a:e.b,b=q[k]>0?e.b:e.a;
        w.scale[b]+=std::abs(q[k]);w.residual[a]+=std::abs(q[k]);}
    for(std::size_t pass=0;pass<N;++pass){bool changed=false;for(std::size_t k=0;k<E;++k){if(q[k]==0)continue;auto a=q[k]>0?edges[k].a:edges[k].b,b=q[k]>0?edges[k].b:edges[k].a;if(w.reached[a]&&!w.reached[b]){w.reached[b]=true;changed=true;}}if(!changed)break;}
    for(std::size_t i=0;i<N;++i){if(!finite(w.scale[i])||!finite(w.residual[i]))return false;if(!w.reached[i]&&(w.scale[i]>0||w.residual[i]>0))return false;w.matrix[i].fill(0);w.matrix[i][i]=1;w.rhs[i]=(fixed[i]||w.scale[i]==0)?t[i]:0;}
    if constexpr(N>0){bool uniform=true;for(double v:t)uniform=uniform&&v==t[0];for(const auto& l:laws)uniform=uniform&&l.retention==1&&l.offset==0;if(uniform){delivered.fill(t[0]);return true;}}
    for(std::size_t k=0;k<E;++k){if(q[k]==0)continue;auto a=q[k]>0?edges[k].a:edges[k].b,b=q[k]>0?edges[k].b:edges[k].a;if(fixed[b])continue;double weight=std::abs(q[k])/w.scale[b];w.matrix[b][a]-=weight*laws[k].retention;w.rhs[b]+=weight*laws[k].offset;}
    if(!linearCorrection(w.matrix,w.rhs))return false;
    for(double v:w.rhs)if(!finite(v)||(positive&&v<=0))return false;
    for(std::size_t k=0;k<E;++k){auto a=q[k]>=0?edges[k].a:edges[k].b;delivered[k]=q[k]==0?w.rhs[a]:laws[k].retention*w.rhs[a]+laws[k].offset;if(!finite(delivered[k])||(positive&&delivered[k]<=0))return false;}
    t=w.rhs;return true;
}
// A branch may change a line variable by defining lineLaw(par,state,context,flow,name) like thermalLaw.
template<class P,class S> ThermalLaw branchLine(const P& p,const S& s,const Context& c,double q,std::string_view name){
    if constexpr(requires { lineLaw(p,s,c,q,name); }) return lineLaw(p,s,c,q,name);
    else return {};
}
// Labels such as a liquid type cannot be averaged: each node takes the value of its largest inflow.
template<std::size_t N,std::size_t E> void transportDominant(const std::array<bool,N>& fixed,
    std::array<double,N>& t,const std::array<Edge,E>& edges,const std::array<double,E>& q,std::array<double,E>& delivered){
    for(std::size_t pass=0;pass<N;++pass){bool changed=false;
        for(std::size_t i=0;i<N;++i){if(fixed[i])continue;double best=0,value=t[i];
            for(std::size_t k=0;k<E;++k){if(q[k]==0)continue;const auto from=q[k]>0?edges[k].a:edges[k].b,to=q[k]>0?edges[k].b:edges[k].a;
                if(to==i&&std::abs(q[k])>best){best=std::abs(q[k]);value=t[from];}}
            if(value!=t[i]){t[i]=value;changed=true;}}
        if(!changed)break;}
    for(std::size_t k=0;k<E;++k)delivered[k]=t[q[k]>=0?edges[k].a:edges[k].b];
}
// Liquid volume of a storage component, or a negative number when it holds none.
template<class P,class S> double inventory(const P& p,const S& s){
    if constexpr(requires { volume(p,s); }) return volume(p,s);
    else return -1;
}
// Well-mixed storage: the volume changes from v0 to v1 while "in" (m3) of liquid carrying "value" enters.
struct Inflow { double amount=0,value=0; };
inline void mixStorage(double& content,double& share,bool dominant,double v0,double v1,std::span<const Inflow> in){
    double total=0,weighted=0;
    for(const auto& f:in){total+=f.amount;weighted+=f.amount*f.value;}
    if(!(total>0))return;
    if(!dominant){if(v1>0)content=(content*(v1-total)+weighted)/v1;return;}
    // Track how much of the vessel still carries the current label; switch once it is the minority.
    for(const auto& f:in){if(!(f.amount>0)||!(v0+f.amount>0))continue;
        share=(share*v0+(f.value==content?f.amount:0))/(v0+f.amount);v0+=f.amount;
        if(share<.5){content=f.value;share=1-share;}}
}
struct RateClock {
    unsigned ticks=0; double elapsed=0;
    // Refresh (dt=0) evaluates without consuming pending time. Nonzero steps hold outputs until due.
    bool due(unsigned multiple,double dt,double& effective){effective=0;if(dt==0)return true;elapsed+=dt;if(++ticks<multiple)return false;effective=elapsed;ticks=0;elapsed=0;return true;}
};
}
