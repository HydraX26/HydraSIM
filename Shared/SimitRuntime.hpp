#pragma once
// Runtime support for component types written in SIMIT behaviour syntax (SIMIT manual, section 7.7).
// Translated code calls these functions; system functions keep their SIMIT names without the underscore.
#include "HydraKernel.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>
namespace simit {
constexpr double PI=3.14159265358979323846, E=2.71828182845904523536, GRAVITY=9.81;

// SIMIT "text": a string that concatenates with numbers and binaries like C#.
struct Text {
    std::string s;
    Text()=default; Text(const char* v):s(v?v:""){} Text(std::string v):s(std::move(v)){} Text(char c):s(1,c){}
    operator const std::string&() const {return s;}
    const char* c_str() const {return s.c_str();}
};
inline std::string str(const Text& v){return v.s;}
inline std::string str(const std::string& v){return v;}
inline std::string str(const char* v){return v?v:"";}
inline std::string str(bool v){return v?"True":"False";}
inline std::string str(char v){return std::string(1,v);}
template<class T> requires std::is_arithmetic_v<T> std::string str(T v){
    if constexpr(std::is_floating_point_v<T>){std::ostringstream o;o.imbue(std::locale::classic());o<<v;return o.str();} else return std::to_string(v);}
template<class A,class B> requires (std::is_same_v<std::decay_t<A>,Text>||std::is_same_v<std::decay_t<B>,Text>)
Text operator+(const A& a,const B& b){return Text(str(a)+str(b));}
inline bool operator==(const Text& a,const Text& b){return a.s==b.s;}
inline bool operator!=(const Text& a,const Text& b){return a.s!=b.s;}

// "characteristic" parameter: points "x1 y1; x2 y2; ..." with linear interpolation, constant beyond the ends.
struct Characteristic {
    std::vector<std::pair<double,double>> points;
    Characteristic()=default;
    Characteristic(const char* text){parse(text?text:"");}
    Characteristic(const std::string& text){parse(text);}
    void parse(std::string t){for(auto& c:t)if(c==';'||c==','||c=='\t')c=' ';std::istringstream in(t);in.imbue(std::locale::classic());double x,y;points.clear();while(in>>x>>y)points.push_back({x,y});std::sort(points.begin(),points.end());}
};
inline double characteristic(const Characteristic& c,double x){
    const auto& p=c.points;if(p.empty())return 0;if(x<=p.front().first)return p.front().second;if(x>=p.back().first)return p.back().second;
    for(std::size_t i=1;i<p.size();++i)if(x<=p[i].first){const auto [x0,y0]=p[i-1];const auto [x1,y1]=p[i];return x1==x0?y1:y0+(y1-y0)*(x-x0)/(x1-x0);}
    return p.back().second;
}

// Mathematical standard functions (Table 7-16).
inline double sqrt(double x){return std::sqrt(x);}
template<class T> T abs(T x){return x<0?-x:x;}
inline double exp(double x){return std::exp(x);} inline double pow(double x,double z){return std::pow(x,z);}
inline double log(double x){return std::log(x);} inline double log10(double x){return std::log10(x);}
inline double ceil(double x){return std::ceil(x);} inline double floor(double x){return std::floor(x);}
inline long long rand(){return std::rand()%32768;}
inline double sin(double x){return std::sin(x);} inline double cos(double x){return std::cos(x);} inline double tan(double x){return std::tan(x);}
inline double asin(double x){return std::asin(x);} inline double acos(double x){return std::acos(x);} inline double atan(double x){return std::atan(x);}
inline double atan2(double y,double x){return std::atan2(y,x);}
inline double sinh(double x){return std::sinh(x);} inline double cosh(double x){return std::cosh(x);} inline double tanh(double x){return std::tanh(x);}
template<class A,class B> auto min(A a,B b){return a<b?a:b;} template<class A,class B> auto max(A a,B b){return a>b?a:b;}
inline std::uint8_t trunc2byte(double x){return static_cast<std::uint8_t>(static_cast<long long>(x));}
inline std::int16_t trunc2int(double x){return static_cast<std::int16_t>(static_cast<long long>(x));}
inline std::int32_t trunc2long(double x){return static_cast<std::int32_t>(static_cast<long long>(x));}
inline std::uint8_t round2byte(double x){return static_cast<std::uint8_t>(std::llround(x));}
inline std::int16_t round2int(double x){return static_cast<std::int16_t>(std::llround(x));}
inline std::int32_t round2long(double x){return static_cast<std::int32_t>(std::llround(x));}

// System time variables (Table 7-20).
struct Now {int msec,sec,min,hour,day,mon,year;};
inline Now now(){auto t=std::chrono::system_clock::now();auto tt=std::chrono::system_clock::to_time_t(t);std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm,&tt);
#else
    localtime_r(&tt,&tm);
#endif
    return {int(std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count()%1000),tm.tm_sec,tm.tm_min,tm.tm_hour,tm.tm_mday,tm.tm_mon+1,tm.tm_year+1900};}

// Messages (_message): an incoming message is entered once and stays active until the outgoing call.
inline void message(const hydra::Context& ctx,const Text& category,const Text& text,bool incoming){
    static std::mutex lock;static std::set<std::string> active;const auto key=std::string(ctx.object)+"\x1f"+category.s+"\x1f"+text.s;
    {std::lock_guard g(lock);if(incoming){if(!active.insert(key).second)return;}else if(!active.erase(key))return;}
    if(ctx.trace){std::string c=category.s;for(auto& ch:c)ch=char(std::toupper(static_cast<unsigned char>(ch)));
        const std::uint32_t severity=c=="ERROR"||c=="ALARM"?2u:c=="WARNING"?1u:0u;
        const auto line=category.s+": "+text.s+(incoming?" (incoming)":" (outgoing)");ctx.trace(ctx.traceUser,severity,ctx.object,line.c_str());}
}
inline void printlog(const hydra::Context& ctx,const Text& text){if(ctx.trace)ctx.trace(ctx.traceUser,0u,ctx.object,("printlog: "+text.s).c_str());}
inline void resetSimTime(const hydra::Context& ctx){static bool told=false;if(!told&&ctx.trace){told=true;ctx.trace(ctx.traceUser,1u,ctx.object,"_resetSimTime is not supported; the simulation time keeps running");}}

// Tools.* text functions.
struct Tools {
    static long long StringLength(const Text& s){return static_cast<long long>(s.s.size());}
    static Text Substring(const Text& s,long long i,long long l){if(i<0||i>static_cast<long long>(s.s.size()))return Text();return Text(s.s.substr(std::size_t(i),std::size_t(std::max(0LL,l))));}
    static char CharAt(const Text& s,long long i){return i>=0&&i<static_cast<long long>(s.s.size())?s.s[std::size_t(i)]:'\0';}
    static long long ConvertToInteger(const Text& s,long long i,long long l,long long base){return ConvertToInteger(Substring(s,i,l),base);}
    static long long ConvertToInteger(const Text& s,long long base){try{return std::stoll(s.s,nullptr,int(base));}catch(...){return 0;}}
    static Text Replace(const Text& input,const Text& pattern,const Text& replacement){try{return Text(std::regex_replace(input.s,std::regex(pattern.s),replacement.s));}catch(...){return input;}}
};

// Continuous states: one Runge-Kutta step of order 4 over the cycle time.
template<std::size_t N,class F> void integrate(F&& derivative,const std::array<double,N>& y0,double dt,std::array<double,N>& y1){
    std::array<double,N> k1{},k2{},k3{},k4{},y{};
    derivative(y0.data(),k1.data());for(std::size_t i=0;i<N;++i)y[i]=y0[i]+dt/2*k1[i];
    derivative(y.data(),k2.data());for(std::size_t i=0;i<N;++i)y[i]=y0[i]+dt/2*k2[i];
    derivative(y.data(),k3.data());for(std::size_t i=0;i<N;++i)y[i]=y0[i]+dt*k3[i];
    derivative(y.data(),k4.data());for(std::size_t i=0;i<N;++i)y1[i]=y0[i]+dt/6*(k1[i]+2*k2[i]+2*k3[i]+k4[i]);
}
}
namespace simit {
// Vector access X[i] over the numbered connectors, parameters or states X1..Xn (index 0 is X1).
template<class T,std::size_t N> struct Vec {
    std::array<T*,N> p;
    T& operator[](long long i) const { return *p[i<0?0:static_cast<std::size_t>(i)<N?static_cast<std::size_t>(i):N-1]; }
};
}
