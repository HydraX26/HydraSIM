#include "CheckReport.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif
#include "CouplingTests.hpp"
#include <bit>
#include <algorithm>
#include <thread>
#include <chrono>
#include <cmath>
#include <iostream>
namespace {
using namespace hydra;
void check(bool value,const char* msg,std::source_location at=std::source_location::current()){hydra_test::report.record(value,msg,at);if(!value)throw Error(msg);}
template<class F> void reject(F f){bool bad=false;try{f();}catch(const Error&){bad=true;}check(bad,"Invalid mapping accepted");}
#ifdef _WIN32
using Socket=SOCKET;constexpr Socket invalid=INVALID_SOCKET;
struct SocketSystem{SocketSystem(){WSADATA d;check(WSAStartup(MAKEWORD(2,2),&d)==0,"Test Winsock startup");}~SocketSystem(){WSACleanup();}};
void closeSocket(Socket s){closesocket(s);}
#else
using Socket=int;constexpr Socket invalid=-1;struct SocketSystem{};void closeSocket(Socket s){close(s);}
#endif
struct Client{Socket s=invalid;explicit Client(unsigned port){s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);check(s!=invalid,"Client socket");
#ifdef _WIN32
DWORD timeout=3000;setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
#else
timeval timeout{3,0};setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
#endif
sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=htons(static_cast<unsigned short>(port));if(connect(s,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0){closeSocket(s);s=invalid;throw Error("Local TCP connect failed");}}~Client(){if(s!=invalid)closeSocket(s);}
void xfer(std::span<std::uint8_t> v,bool write){size_t i=0;while(i<v.size()){auto* p=reinterpret_cast<char*>(v.data()+i);auto n=static_cast<int>(v.size()-i);
#ifdef _WIN32
auto got=write?send(s,p,n,0):recv(s,p,n,0);
#else
auto got=write?send(s,p,n,MSG_NOSIGNAL):recv(s,p,n,0);
#endif
check(got>0,"TCP transfer failed");i+=static_cast<size_t>(got);}}
std::vector<std::uint8_t> exchange(std::vector<std::uint8_t> p){std::array<std::uint8_t,7> h{0x12,0x34,0,0,0,static_cast<std::uint8_t>(p.size()+1),1};xfer(std::span(h).first(3),true);xfer(std::span(h).subspan(3),true);xfer(p,true);xfer(h,false);check(h[0]==0x12&&h[1]==0x34&&h[2]==0&&h[3]==0&&h[6]==1,"MBAP correlation");auto len=(unsigned(h[4])<<8)|h[5];check(len>=2&&len<=254,"MBAP length");p.resize(len-1);xfer(p,false);return p;}
};
float real(const std::vector<std::uint8_t>& p){check(p.size()==6&&p[1]==4,"Read response length");return std::bit_cast<float>((std::uint32_t(p[2])<<24)|(std::uint32_t(p[3])<<16)|(std::uint32_t(p[4])<<8)|p[5]);}
double val(const OnlineSnapshot& s,const char* o,const char* n,unsigned role){for(auto& f:s.values)if(f.object==o&&f.name==n&&f.role==role)return f.value;throw Error("Test field missing");}
}
void testCoupling(const hydra::BuildArtifact& a,hydra::Trace& trace){using namespace hydra;[[maybe_unused]] SocketSystem sys;Runtime runtime(trace);runtime.load(a);
{auto persisted=parsePlant(serialize(a.plant));validatePlcTags(persisted,a.library);check(persisted.plcTags.size()==7,"Example persists seven named PLC tags");runtime.configureProjectCoupling();check(runtime.couplingStatus().fields.size()==persisted.plcTags.size(),"Project tags bind directly to deployed native revision");runtime.loopback(commandPdu(persisted.plcTags[0].mapping,3.5));runtime.loopback(commandPdu(persisted.plcTags[1].mapping,4.5));runtime.singleStep();check(val(runtime.snapshot(),"Sum","Y",output)==8,"Persisted project tags drive native ADD calculation");runtime.reset();}
{auto pending=a;pending.plant.plcTags.push_back({"Unbound",{"-","-",Direction::command,RegisterType::boolean,100,input}});runtime.load(pending);reject([&]{runtime.configureProjectCoupling();});check(!runtime.couplingStatus().configured,"Unassigned project tags block coupling activation");runtime.load(a);}
{Mapping signedIn{"Sum","X1",Direction::command,RegisterType::int16,0,input},boolIn{"Sum","X2",Direction::command,RegisterType::boolean,1,input},signedOut{"Sum","Y",Direction::feedback,RegisterType::int16,0,output};runtime.configureCoupling({signedIn,boolIn,signedOut});runtime.startModbus(0);{Client client(runtime.modbusPort());check(client.exchange(commandPdu(signedIn,-7))[0]==16,"Signed INT16 command over TCP");check(client.exchange(commandPdu(boolIn,1))[0]==16,"Boolean command over TCP");check(client.exchange({6,0,1,0,2})==std::vector<std::uint8_t>({0x86,3}),"Boolean value 2 rejected over TCP");runtime.singleStep();check(client.exchange({4,0,0,0,1})==std::vector<std::uint8_t>({4,2,0xff,0xfa}),"Signed feedback encodes -6 in two's complement");check(val(runtime.snapshot(),"Sum","Y",output)==-6,"Signed and Boolean commands drive actual native output");}runtime.reset();}
std::vector<Mapping> maps{{"Sum","X1",Direction::command,RegisterType::real32,0,input},{"Sum","X2",Direction::command,RegisterType::real32,2,input},{"Source","Value",Direction::command,RegisterType::real32,4,parameter},{"Ratio","X1",Direction::command,RegisterType::uint16,6,input},{"Sum","Y",Direction::feedback,RegisterType::real32,0,output},{"Ratio","Y",Direction::feedback,RegisterType::real32,2,output},{"Source","Y",Direction::feedback,RegisterType::real32,4,output}};
auto parsed=parseMappings(serializeMappings(maps));check(parsed.size()==maps.size()&&parsed[3].role==input&&parsed[3].type==RegisterType::uint16,"Mapping roundtrip");auto bad=maps;bad[1].address=1;reject([&]{runtime.configureCoupling(bad);});bad=maps;bad[3].name="X2";reject([&]{runtime.configureCoupling(bad);});bad=maps;bad[4].role=state;reject([&]{runtime.configureCoupling(bad);});runtime.configureCoupling(maps);
{auto snap=runtime.snapshot();auto f=std::find_if(snap.values.begin(),snap.values.end(),[](auto& v){return v.object=="Source"&&v.name=="Value"&&v.role==parameter;});check(f!=snap.values.end(),"Mapped parameter located");auto old=f->value;reject([&]{runtime.setParameter(f->index,9);});check(val(runtime.snapshot(),"Source","Value",parameter)==old,"PLC-owned parameter cannot be tuned manually");runtime.clearCoupling();runtime.setParameter(f->index,9);check(val(runtime.snapshot(),"Source","Value",parameter)==9,"Released parameter can be tuned manually");runtime.setParameter(f->index,old);runtime.configureCoupling(maps);}
check(runtime.loopback(std::array<std::uint8_t,5>{6,0,0,0,2})==std::vector<std::uint8_t>({0x86,2}),"Partial REAL32 write rejected");check(runtime.loopback(std::array<std::uint8_t,5>{4,0,100,0,1})==std::vector<std::uint8_t>({0x84,2}),"Unmapped read rejected");check(runtime.loopback(std::array<std::uint8_t,10>{16,0,0,0,2,4,0x7f,0x80,0,0})==std::vector<std::uint8_t>({0x90,3}),"Infinity rejected");
runtime.startModbus(0);check(runtime.modbusListening()&&runtime.modbusPort()>0,"Server startup");{
Client client(runtime.modbusPort());auto r=client.exchange({16,0,0,0,4,8,0x40,0x60,0,0,0x40,0x90,0,0});check(r==std::vector<std::uint8_t>({16,0,0,0,4}),"Atomic multiple-register write response");check(real(client.exchange({3,0,0,0,2}))==0,"Holding reads show applied not queued value");std::this_thread::sleep_for(std::chrono::milliseconds(5300));check(real(client.exchange({3,0,0,0,2}))==0,"Idle TCP session survives paused simulation beyond old five-second timeout");check(real(client.exchange({4,0,0,0,2}))==0,"Feedback unchanged while paused");runtime.singleStep();check(real(client.exchange({4,0,0,0,2}))==8,"PLC input sum feedback");check(real(client.exchange({3,0,0,0,2}))==3.5,"Applied command feedback");check(client.exchange({6,0,6,0,12})==std::vector<std::uint8_t>({6,0,6,0,12}),"UInt16 write");check(client.exchange(commandPdu(maps[2],4))[0]==16,"Tunable parameter write");runtime.singleStep();check(real(client.exchange({4,0,2,0,2}))==3,"Ratio feedback");auto before=runtime.snapshot();check(client.exchange(commandPdu(maps[2],0))[0]==16,"Queue bad parameter");check(client.exchange(commandPdu(maps[0],100))[0]==16,"Queue second command");runtime.singleStep();auto after=runtime.snapshot();check(after.time==before.time&&val(after,"Source","Value",parameter)==4&&val(after,"Sum","X1",input)==3.5,"Failed step rolls back all commands and time");check(real(client.exchange({4,0,0,0,2}))==8,"Failed step preserves feedback");check(runtime.couplingStatus().failed==1,"Failed batch diagnostic");check(client.exchange(commandPdu(maps[2],2))[0]==16,"Recovery command");runtime.singleStep();check(real(client.exchange({4,0,2,0,2}))==6,"Recovery output");
// A successful activation invalidates the register map and closes the socket.
runtime.load(a);check(!runtime.modbusListening()&&!runtime.couplingStatus().configured,"Deployment invalidates mappings");}
runtime.configureCoupling(maps);runtime.loopback(commandPdu(maps[0],42));runtime.reset();check(!runtime.couplingStatus().configured,"Reset discards queued command");std::cout<<"Native PLC integration: fragmented TCP frames, mapped inputs, parameter writes, feedback, rollback, recovery and revision invalidation passed\n";
}
void testPlcConnectors(const hydra::BuildArtifact& a,hydra::Trace& trace){using namespace hydra;hydra_test::report.group("Native PLC connector exchange");[[maybe_unused]] SocketSystem sys;Runtime runtime(trace);runtime.load(a);runtime.configureProjectCoupling();runtime.startModbus(0);{
    Client client(runtime.modbusPort());auto tags=a.plant.plcTags;
    check(client.exchange(commandPdu(tags.at(0).mapping,-7))[0]==16,"Write signed command through connector using real TCP");
    check(client.exchange(commandPdu(tags.at(1).mapping,1))[0]==16,"Write Boolean command through connector using real TCP");
    check(client.exchange({4,0,0,0,1})==std::vector<std::uint8_t>({4,2,0,0}),"Feedback remains previous accepted sample before step");
    runtime.singleStep();auto snap=runtime.snapshot();check(val(snap,"CommandA","Y",output)==-7&&val(snap,"CommandB","Y",output)==1,"Command connectors propagate typed commands");
    check(val(snap,"Sum","Y",output)==-6&&val(snap,"Result","Value",output)==-6,"Cross-chart calculation reaches feedback connector");
    check(client.exchange({4,0,0,0,1})==std::vector<std::uint8_t>({4,2,0xff,0xfa}),"Real TCP feedback register contains signed -6");
    check(client.exchange(commandPdu(tags.at(0).mapping,20))[0]==16,"Second command accepted");runtime.singleStep();check(client.exchange({4,0,0,0,1})==std::vector<std::uint8_t>({4,2,0,21}),"Second cycle reports 21");
    std::cout<<"Native PLC connectors: -7 + 1 = -6, then 20 + 1 = 21 via TCP and cross-chart wires\n";
}runtime.stopModbus();}
void testExperiments(const hydra::BuildArtifact& a,hydra::Trace& trace,bool thermal){using namespace hydra;Runtime r(trace);r.load(a);
 auto index=[&](const char* obj,const char* name,unsigned role){for(auto& f:r.snapshot().values)if(f.object==obj&&f.name==name&&f.role==role)return f.index;throw Error("Experiment field missing");};
 auto same=[&](const OnlineSnapshot& x,const OnlineSnapshot& y){check(x.time==y.time&&x.values.size()==y.values.size(),"Snapshot time/shape mismatch");for(size_t i=0;i<x.values.size();++i)check(x.values[i].value==y.values[i].value,"Exact snapshot field mismatch");};
 if(thermal){auto i=index("Vessel","Temperature",output);r.startTrend(i,2);for(int k=0;k<11;++k)r.singleStep();auto baseline=r.snapshot();r.captureSnapshot("thermal");for(int k=0;k<19;++k)r.singleStep();auto final=r.snapshot();check(final.time>baseline.time,"Thermal step progress");check(r.trend().samples.size()==16,"Decimated trend samples");r.restoreSnapshot("thermal");same(baseline,r.snapshot());check(r.trend().samples.empty()&&!r.trend().recording,"Restore clears trend");for(int k=0;k<19;++k)r.singleStep();same(final,r.snapshot());r.deleteSnapshot("thermal");check(r.snapshotNames().empty(),"Delete snapshot");}
 else {auto i=index("Sum","X1",input),y=index("Sum","Y",output),connected=index("Ratio","X2",input);r.captureSnapshot("initial");reject([&]{r.captureSnapshot("initial");});r.forceInput(connected,10);check(val(r.snapshot(),"Ratio","X2",input)==10,"A connected input can be forced (signal splitter)");r.releaseInput(connected);r.forceInput(i,7);r.forceInput(i,8);r.captureSnapshot("forced");check(r.snapshotNames().size()==2,"Snapshot taken with forced inputs (SIMIT allows snapshots at any time)");reject([&]{r.configureCoupling({{"Sum","X1",Direction::command,RegisterType::real32,0,input}});});r.startTrend(y,1);r.singleStep();check(val(r.snapshot(),"Sum","Y",output)==8,"Forced input calculated");check(r.trend().samples.size()==2&&r.trend().samples.back().value==8,"Committed trend sample");r.releaseInput(i);r.singleStep();check(val(r.snapshot(),"Sum","Y",output)==0,"Released original input");r.forceInput(index("Ratio","X1",input),10);r.releaseInput(index("Ratio","X1",input));r.stopTrend();auto size=r.trend().samples.size();r.singleStep();check(r.trend().samples.size()==size&&r.trendCsv().find("time_s,value")!=std::string::npos,"Stopped trend / CSV");r.restoreSnapshot("initial");check(r.snapshot().time==0,"Restored initial time");r.configureCoupling({{"Sum","X1",Direction::command,RegisterType::real32,0,input}});reject([&]{r.forceInput(i,1);});r.singleStep();r.restoreSnapshot("initial");check(r.snapshot().time==0,"Snapshot loads while a coupling is active");r.clearCoupling();r.startTrend(y,1);for(int k=0;k<10005;++k)r.singleStep();auto t=r.trend();check(t.samples.size()==10000&&t.samples.front().time<t.samples.back().time&&t.samples.front().time>0,"Bounded trend chronological ring");{auto text=r.stateText();auto before=r.snapshot();r.singleStep();r.singleStep();check(r.applyStateText(text,false)>0&&r.snapshot().time==before.time,"Snapshot file restores the state by signal name");
  check(r.applyStateText("time\t0\nNoSuchObject\tY\t2\t5\n",false)==0&&r.snapshot().time==0,"Snapshot values without a matching signal are skipped");}
 r.reset();check(r.snapshotNames().empty()&&r.trend().samples.empty()&&r.overrides().empty(),"Reset clears experiment state");}
 std::cout<<"Native engineering experiments passed: "<<(thermal?"thermal exact snapshot replay and decimated trends":"overrides, ownership, snapshot and bounded trends")<<'\n';
}
