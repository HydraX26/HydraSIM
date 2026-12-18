#pragma once
// Exchanges PLC tags that are bound to signals of an imported station with classic S7-PLCSIM.
// The simulator side is the ordinary coupling bank; the PLC side is a line protocol spoken by HydraS7Bridge.
#include "Coupling.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <map>
#include <set>

namespace hydra {
// One request line in, one reply line out: "OK [value]" or "ERR reason".
using S7Transport=std::function<std::string(const std::string&)>;
// One coupling signal. bound: the signal feeds or reads a tag of the simulation; unbound signals take part
// only through their SIMIT properties (a default written at start, a fixed value written every cycle).
struct S7Binding { Mapping mapping; PlcAddress address; double low=0,high=0; std::string symbol; PlcSignal signal{}; bool bound=true; };

// Raw process value that stands for 100 % of an analog signal in STEP 7.
inline constexpr double s7FullScale=27648.0;

inline std::vector<S7Binding> s7Bindings(const Plant& p,const std::string& station){
    std::vector<S7Binding> result;const PlcStation* st=nullptr;for(const auto& x:p.stations)if(x.name==station)st=&x;
    auto signalAt=[&](const std::string& address)->const PlcSignal*{if(st)for(const auto& g:st->signals)if(g.address==address)return &g;return nullptr;};
    std::set<std::string> used;
    for(const auto& t:p.plcTags){
        if(t.station!=station||!tagBound(t))continue;
        PlcAddress a;
        if(!parsePlcAddress(t.source,a)||a.area==(t.mapping.direction==Direction::command?'I':'Q')||a.area=='M')throw Error("Tag "+t.symbol+" does not match its PLC address "+t.source);
        S7Binding b{t.mapping,a,t.low,t.high,t.symbol};if(const auto* g=signalAt(t.source))b.signal=*g;
        // Older projects keep a linear 0..27648 range on the tag.
        if(b.signal.scaling==0&&t.low!=t.high){b.signal.scaling=1;b.signal.physLow=t.low;b.signal.physHigh=t.high;b.signal.rawLow=0;b.signal.rawHigh=s7FullScale;}
        used.insert(t.source);result.push_back(std::move(b));
    }
    if(st)for(const auto& g:st->signals){PlcAddress a;if(used.count(g.address)||!parsePlcAddress(g.address,a)||a.area!='I'||!(g.hasDefault||g.fixed))continue;
        S7Binding b{};b.address=a;b.symbol=g.symbol;b.signal=g;b.bound=false;b.mapping.direction=Direction::feedback;b.mapping.type=a.width==1?RegisterType::boolean:g.type=="REAL"||g.type=="Real"?RegisterType::real32:a.width==32?RegisterType::int32:RegisterType::int16;result.push_back(std::move(b));}
    return result;
}

// The scaling in effect: the signal's own, or the linear 0..27648 range older projects keep on the tag.
inline PlcSignal s7Effective(const S7Binding& b){auto g=b.signal;if(g.scaling==0&&b.low!=b.high){g.scaling=1;g.physLow=b.low;g.physHigh=b.high;g.rawLow=0;g.rawHigh=s7FullScale;}return g;}
inline bool s7Scaled(const S7Binding& b){const auto g=s7Effective(b);return g.scaling>0&&b.address.width==16&&g.rawHigh!=g.rawLow&&g.physHigh!=g.physLow;}
inline double s7Limit(const S7Binding& b,double v){return b.signal.limit?std::clamp(v,b.signal.limitLow,b.signal.limitHigh):v;}

// PLC value to simulation value. A fixed PLC output gives the simulation its fixed value; limits apply on the way into the simulation.
inline double s7Decode(const S7Binding& b,long long raw){
    if(b.signal.fixed)return s7Limit(b,b.signal.fixValue);
    const int width=b.address.width;
    const std::uint32_t bits=width>=32?static_cast<std::uint32_t>(raw):static_cast<std::uint32_t>(raw)&((1u<<width)-1u);
    const double asSigned=width==16?double(static_cast<std::int16_t>(bits)):width==32?double(static_cast<std::int32_t>(bits)):double(bits);
    if(s7Scaled(b)){const auto g=s7Effective(b);return s7Limit(b,g.physLow+(asSigned-g.rawLow)/(g.rawHigh-g.rawLow)*(g.physHigh-g.physLow));}
    switch(b.mapping.type){
        case RegisterType::boolean:return bits&1u;
        case RegisterType::real32:return s7Limit(b,std::bit_cast<float>(bits));
        case RegisterType::int16:case RegisterType::int32:return s7Limit(b,asSigned);
        default:return s7Limit(b,double(bits));
    }
}

// Simulation value to the bit pattern to write, as the signed value the interface expects for that width.
// Limits apply on the way to the coupling partner; scaled values saturate at the 16-bit range (32767 = overflow).
inline long long s7Encode(const S7Binding& b,double value){
    const int width=b.address.width;
    if(!std::isfinite(value))value=0;
    if(width==1)return value!=0;
    value=s7Limit(b,value);
    if(s7Scaled(b)){const auto g=s7Effective(b);return std::llround(std::clamp(g.rawLow+(value-g.physLow)/(g.physHigh-g.physLow)*(g.rawHigh-g.rawLow),-32768.0,32767.0));}
    if(b.mapping.type==RegisterType::real32&&width==32)return static_cast<std::int32_t>(std::bit_cast<std::uint32_t>(static_cast<float>(value)));
    const long long whole=std::llround(std::clamp(value,-2147483648.0,4294967295.0));
    if(width==8)return std::clamp(whole,0LL,255LL);
    if(width==16)return static_cast<std::int16_t>(static_cast<std::uint16_t>(std::clamp(whole,-32768LL,65535LL)));
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(whole));
}

inline long long s7Reply(const std::string& reply){
    if(reply.rfind("OK",0)!=0)throw Error("PLCSIM: "+(reply.rfind("ERR ",0)==0?reply.substr(4):reply));
    return reply.size()>3?std::stoll(reply.substr(3)):0;
}

inline std::string s7Where(const PlcAddress& a){
    const char* size=a.width==1?"X":a.width==8?"B":a.width==16?"W":"D";
    return std::string(1,a.area)+" "+std::to_string(a.first/8)+" "+std::to_string(a.first%8)+" "+size;
}

// One scan: PLC outputs become commands, simulator results become PLC inputs.
// Returns how many PLC values the model refused as out of range.
inline unsigned s7Cycle(const std::vector<S7Binding>& bindings,const S7Transport& plc,
                        const std::function<std::vector<std::uint8_t>(const std::vector<std::uint8_t>&)>& command,
                        const std::function<CouplingStatus()>& status){
    unsigned refused=0;
    for(const auto& b:bindings)if(b.bound&&b.mapping.direction==Direction::command){
        const double value=s7Decode(b,s7Reply(plc("R "+s7Where(b.address))));
        if(!registerValueValid(b.mapping.type,value)){++refused;continue;}
        const auto reply=command(commandPdu(b.mapping,value));
        if(reply.empty()||(reply[0]&0x80))++refused;
    }
    const auto state=status();
    if(!state.configured)throw Error("The loaded simulation changed; connect again");
    for(const auto& b:bindings)if(b.mapping.direction==Direction::feedback){
        if(b.signal.fixed){s7Reply(plc("W "+s7Where(b.address)+" "+std::to_string(s7Encode(b,b.signal.fixValue))));continue;}
        if(!b.bound)continue;
        for(const auto& f:state.fields)if(f.mapping==b.mapping){s7Reply(plc("W "+s7Where(b.address)+" "+std::to_string(s7Encode(b,f.value))));break;}}
    return refused;
}
// SIMIT preassignment: input signals with a default get it once when the coupling starts.
inline void s7Preassign(const std::vector<S7Binding>& bindings,const S7Transport& plc){
    for(const auto& b:bindings)if(b.mapping.direction==Direction::feedback&&b.signal.hasDefault&&!b.signal.fixed)s7Reply(plc("W "+s7Where(b.address)+" "+std::to_string(s7Encode(b,b.signal.defaultValue))));
}
}
