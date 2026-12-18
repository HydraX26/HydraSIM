#include "Coupling.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <sstream>
#include <set>
namespace hydra {
namespace {
unsigned width(RegisterType t){return registerWidth(t);}
bool representable(RegisterType t,double v){return registerValueValid(t,v);}
std::uint16_t word(const BoundMapping& f,unsigned n){double v=f.value; if(width(f.mapping.type)==1)return static_cast<std::uint16_t>(static_cast<int>(v));auto bits=f.mapping.type==RegisterType::real32?std::bit_cast<std::uint32_t>(static_cast<float>(v)):static_cast<std::uint32_t>(static_cast<long long>(v));return static_cast<std::uint16_t>(n?bits:bits>>16);}
unsigned u16(std::span<const std::uint8_t> p,unsigned n){return (unsigned(p[n])<<8)|p[n+1];}
void put16(std::vector<std::uint8_t>& p,unsigned n){p.push_back(static_cast<std::uint8_t>(n>>8));p.push_back(static_cast<std::uint8_t>(n));}
}
void CouplingBank::configure(std::string revision,std::vector<BoundMapping> fields){
    if(revision.empty()||fields.empty()||fields.size()>1024)throw Error("Coupling requires 1-1024 mappings and a deployed revision");
    std::set<std::pair<Direction,unsigned>> addresses;std::set<std::pair<Direction,unsigned>> targets;
    for(auto& f:fields){auto& m=f.mapping;if(m.address>65536-width(m.type)||!representable(m.type,f.value)||!targets.emplace(m.direction,f.field).second)throw Error("Invalid or duplicate coupling field/address: "+m.object+"."+m.name);if(m.direction==Direction::command&&f.enumerated&&m.type!=RegisterType::uint16)throw Error("Enumerated commands require UInt16");for(unsigned j=0;j<width(m.type);++j)if(!addresses.emplace(m.direction,m.address+j).second)throw Error("Overlapping Modbus register mappings");f.pending.reset();}
    std::lock_guard lock(mutex_);status_={true,std::move(revision),std::move(fields)};trace_.log(Severity::info,"Coupling","Mapped "+std::to_string(status_.fields.size())+" fields to "+status_.revision);
}
void CouplingBank::clear(){std::lock_guard lock(mutex_);if(status_.configured)trace_.log(Severity::info,"Coupling","Mapping invalidated; pending commands discarded");status_={};}
CouplingStatus CouplingBank::status()const{std::lock_guard lock(mutex_);return status_;}
std::vector<std::uint8_t> CouplingBank::request(std::span<const std::uint8_t> p){
    std::lock_guard lock(mutex_);++status_.requests;auto fc=p.empty()?0:p[0];auto reject=[&](unsigned code){++status_.rejected;if(status_.rejected==1||status_.rejected%100==0)trace_.log(Severity::warning,"Coupling","Modbus request rejected; function="+std::to_string(fc)+" exception="+std::to_string(code)+" total="+std::to_string(status_.rejected));return std::vector<std::uint8_t>{static_cast<std::uint8_t>(fc|0x80),static_cast<std::uint8_t>(code)};};
    if(fc!=3&&fc!=4&&fc!=16&&fc!=6)return reject(1);
    if(!status_.configured)return reject(4);
    if((fc!=16&&p.size()!=5)||(fc==16&&p.size()<6))return reject(3);
    auto address=u16(p,1),count=fc==6?1u:u16(p,3);if(count==0||count>(fc==16?123u:125u)||address+count>65536)return reject(3);
    auto find=[&](Direction d,unsigned a)->BoundMapping*{for(auto& f:status_.fields)if(f.mapping.direction==d&&a>=f.mapping.address&&a-f.mapping.address<width(f.mapping.type))return &f;return nullptr;};
    if(fc==3||fc==4){std::vector<std::uint8_t> reply{static_cast<std::uint8_t>(fc),static_cast<std::uint8_t>(count*2)};for(unsigned i=0;i<count;++i){auto f=find(fc==3?Direction::command:Direction::feedback,address+i);if(!f)return reject(2);if(!representable(f->mapping.type,f->value))return reject(4);put16(reply,word(*f,address+i-f->mapping.address));}return reply;}
    if(fc==16&&(p[5]!=count*2||p.size()!=6+count*2))return reject(3);
    std::vector<std::pair<BoundMapping*,double>> writes;for(unsigned i=0;i<count;){auto f=find(Direction::command,address+i);if(!f||f->mapping.address!=address+i||i+width(f->mapping.type)>count)return reject(2);unsigned offset=fc==6?3:6+2*i;double value=u16(p,offset);if(f->mapping.type==RegisterType::int16&&value>=32768)value-=65536;if(width(f->mapping.type)==2){auto bits=(std::uint32_t(u16(p,offset))<<16)|u16(p,offset+2);value=f->mapping.type==RegisterType::real32?double(std::bit_cast<float>(bits)):f->mapping.type==RegisterType::int32?double(static_cast<std::int32_t>(bits)):double(bits);}if(!representable(f->mapping.type,value)||value<f->minimum||value>f->maximum||(f->enumerated&&std::floor(value)!=value))return reject(3);writes.emplace_back(f,value);i+=width(f->mapping.type);}
    for(auto& [f,v]:writes)f->pending=v;
    ++status_.accepted;
    if(fc==6)return {p.begin(),p.end()};
    return {p.begin(),p.begin()+5};
}
void CouplingBank::take(std::vector<std::pair<unsigned,double>>& commands){std::lock_guard lock(mutex_);commands.clear();for(auto& f:status_.fields)if(f.pending){commands.emplace_back(f.field,*f.pending);f.pending.reset();}}
void CouplingBank::publish(std::span<const std::pair<unsigned,double>> values,bool applied,bool failed){std::lock_guard lock(mutex_);for(auto& f:status_.fields)for(auto& [index,v]:values)if(index==f.field){f.value=v;break;}if(applied)++status_.applied;if(failed)++status_.failed;}
std::vector<std::uint8_t> commandPdu(const Mapping& m,double v){if(m.direction!=Direction::command||!representable(m.type,v)||m.address>65536-width(m.type))throw Error("Command cannot be represented in selected encoding");std::vector<std::uint8_t> p{16};put16(p,m.address);put16(p,width(m.type));p.push_back(static_cast<std::uint8_t>(2*width(m.type)));if(width(m.type)==1)put16(p,static_cast<std::uint16_t>(static_cast<int>(v)));else{auto bits=m.type==RegisterType::real32?std::bit_cast<std::uint32_t>(static_cast<float>(v)):static_cast<std::uint32_t>(static_cast<long long>(v));put16(p,bits>>16);put16(p,bits&65535);}return p;}
std::string serializeMappings(const std::vector<Mapping>& mappings){std::ostringstream s;s<<"HYDRA_COUPLING 1\n";for(auto& m:mappings)s<<(m.direction==Direction::command?"command":"feedback")<<' '<<registerName(m.type)<<' '<<m.address<<' '<<m.object<<' '<<m.name<<' '<<m.role<<'\n';return s.str();}
std::vector<Mapping> parseMappings(const std::string& text){std::istringstream s(text);std::string line;if(!std::getline(s,line)||(line!="HYDRA_COUPLING 1"&&line!="HYDRA_COUPLING 1\r"))throw Error("Invalid coupling mapping header");std::vector<Mapping> result;while(std::getline(s,line)){std::istringstream l(line);std::string dir,type,extra;Mapping m{};if(!(l>>dir))continue;if(!(l>>type>>m.address>>m.object>>m.name>>m.role)||l>>extra||(dir!="command"&&dir!="feedback")||result.size()>=1024)throw Error("Invalid coupling mapping row");m.direction=dir=="command"?Direction::command:Direction::feedback;m.type=parseRegisterType(type);result.push_back(m);}return result;}
}
