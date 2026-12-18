// Winsock is the only Windows dependency. POSIX branch enables portable protocol tests.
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
#include <netdb.h>
#include <unistd.h>
#include <cerrno>
#endif
#include "Coupling.hpp"
#include <future>
#include <chrono>
namespace hydra {
namespace {
#ifdef _WIN32
using Socket=SOCKET; constexpr Socket invalid=INVALID_SOCKET;
void closeSocket(Socket s){closesocket(s);} struct SocketSystem{SocketSystem(){WSADATA data;if(WSAStartup(MAKEWORD(2,2),&data))throw Error("Winsock initialization failed");}~SocketSystem(){WSACleanup();}};
#else
using Socket=int;constexpr Socket invalid=-1;
void closeSocket(Socket s){close(s);} struct SocketSystem{};
#endif
struct Handle{Socket value=invalid;~Handle(){if(value!=invalid)closeSocket(value);}Handle()=default;explicit Handle(Socket s):value(s){} Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;};
bool ready(Socket s,bool writing){fd_set set;FD_ZERO(&set);FD_SET(s,&set);timeval tv{0,100000};
#ifdef _WIN32
return select(0,writing?nullptr:&set,writing?&set:nullptr,nullptr,&tv)>0;
#else
return select(s+1,writing?nullptr:&set,writing?&set:nullptr,nullptr,&tv)>0;
#endif
}
bool transfer(Socket s,std::span<std::uint8_t> data,bool sendData,const std::atomic<bool>& stop,bool idleHeader=false){auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);size_t pos=0;while(pos<data.size()&&!stop&&((idleHeader&&pos==0)||std::chrono::steady_clock::now()<deadline)){if(!ready(s,sendData))continue;int n=static_cast<int>(data.size()-pos);auto ptr=reinterpret_cast<char*>(data.data()+pos);
#ifdef _WIN32
int got=sendData?send(s,ptr,n,0):recv(s,ptr,n,0);
#else
int got=static_cast<int>(sendData?send(s,ptr,n,MSG_NOSIGNAL):recv(s,ptr,n,0));
#endif
if(got<=0)return false;
    if(idleHeader&&pos==0)deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    pos+=static_cast<size_t>(got);}return pos==data.size();}
}
void ModbusServer::start(unsigned port){if(port>65535)throw Error("Invalid TCP port");stop();if(!bank_.status().configured)throw Error("Configure a coupling mapping first");stop_=false;std::promise<void> startup;auto result=startup.get_future();thread_=std::thread([this,port,p=std::move(startup)]()mutable{bool started=false;try{[[maybe_unused]] SocketSystem system;Handle server(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));if(server.value==invalid)throw Error("Cannot create TCP socket");
#ifdef _WIN32
BOOL exclusive=TRUE;setsockopt(server.value,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&exclusive),sizeof(exclusive));
#endif
sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=htons(static_cast<unsigned short>(port));if(bind(server.value,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0||listen(server.value,1)!=0)throw Error("Cannot bind/listen on 127.0.0.1; port may be occupied");
#ifdef _WIN32
int len=sizeof(addr);
#else
socklen_t len=sizeof(addr);
#endif
if(getsockname(server.value,reinterpret_cast<sockaddr*>(&addr),&len)!=0)throw Error("Cannot query TCP port");
port_=ntohs(addr.sin_port);listening_=true;trace_.log(Severity::info,"ModbusTCP","Listening on 127.0.0.1:"+std::to_string(port_));p.set_value();started=true;
while(!stop_){if(!ready(server.value,false))continue;Handle client(accept(server.value,nullptr,nullptr));if(client.value==invalid)continue;connected_=true;trace_.log(Severity::info,"ModbusTCP","Local virtual client connected");while(!stop_){std::array<std::uint8_t,7> h{};if(!transfer(client.value,h,false,stop_,true))break;unsigned size=(unsigned(h[4])<<8)|h[5];if(h[2]||h[3]||size<2||size>254){trace_.log(Severity::warning,"ModbusTCP","Invalid MBAP header; closing session");break;}std::vector<std::uint8_t> body(size-1);if(!transfer(client.value,body,false,stop_))break;auto reply=bank_.request(body);unsigned n=static_cast<unsigned>(reply.size()+1);h[4]=static_cast<std::uint8_t>(n>>8);h[5]=static_cast<std::uint8_t>(n);if(!transfer(client.value,h,true,stop_)||!transfer(client.value,reply,true,stop_))break;}connected_=false;trace_.log(Severity::info,"ModbusTCP","Local client disconnected; last accepted commands held");}
}catch(...){if(!started)p.set_exception(std::current_exception());else trace_.log(Severity::error,"ModbusTCP","Server worker terminated unexpectedly");}connected_=false;listening_=false;port_=0;});try{result.get();}catch(...){stop();throw;}}
void ModbusServer::stop(){stop_=true;if(thread_.joinable()){thread_.join();trace_.log(Severity::info,"ModbusTCP","Listener stopped");}listening_=false;connected_=false;port_=0;}
std::string localHostAddress(){
    try{SocketSystem system;char name[256]{};if(gethostname(name,sizeof(name))!=0)return "127.0.0.1";
        addrinfo hints{};hints.ai_family=AF_INET;addrinfo* list=nullptr;if(getaddrinfo(name,nullptr,&hints,&list)!=0||!list)return "127.0.0.1";
        std::string best="127.0.0.1";for(auto* a=list;a;a=a->ai_next){char text[64]{};const auto* in=reinterpret_cast<const sockaddr_in*>(a->ai_addr);if(inet_ntop(AF_INET,&in->sin_addr,text,sizeof(text))&&std::string(text).rfind("127.",0)!=0){best=text;break;}}
        freeaddrinfo(list);return best;}catch(...){return "127.0.0.1";}
}
}
