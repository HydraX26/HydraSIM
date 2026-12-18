#pragma once
// Runs HydraS7Bridge.exe and the cyclic exchange. The helper is 32-bit because Siemens' S7ProSim is.
#include "Runtime.hpp"
#include "S7Link.hpp"
#include <windows.h>
#include <atomic>
#include <chrono>
#include <condition_variable>

namespace hydra {
class S7Helper {
    HANDLE in_{},out_{},process_{}; std::string buffer_;
    static void close(HANDLE& h){if(h){CloseHandle(h);h=nullptr;}}
public:
    S7Helper()=default;
    S7Helper(const S7Helper&)=delete;
    ~S7Helper(){stop();}
    void start(const fs::path& exe){
        if(!fs::exists(exe))throw Error("HydraS7Bridge.exe is missing next to HydraPLANT.exe; build the whole solution");
        SECURITY_ATTRIBUTES inherit{sizeof(inherit),nullptr,TRUE};HANDLE childIn{},childOut{};
        if(!CreatePipe(&childIn,&in_,&inherit,0)||!CreatePipe(&out_,&childOut,&inherit,0))throw Error("Cannot create pipes for the PLCSIM helper");
        SetHandleInformation(in_,HANDLE_FLAG_INHERIT,0);SetHandleInformation(out_,HANDLE_FLAG_INHERIT,0);
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=childIn;si.hStdOutput=childOut;si.hStdError=childOut;
        PROCESS_INFORMATION pi{};std::wstring line=L"\""+exe.wstring()+L"\"";
        const BOOL ok=CreateProcessW(exe.wstring().c_str(),line.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi);
        CloseHandle(childIn);CloseHandle(childOut);
        if(!ok){stop();throw Error("Cannot start HydraS7Bridge.exe");}
        CloseHandle(pi.hThread);process_=pi.hProcess;
    }
    std::string request(const std::string& line){
        const auto text=line+"\n";DWORD n=0;
        if(!in_||!WriteFile(in_,text.data(),static_cast<DWORD>(text.size()),&n,nullptr))throw Error("PLCSIM helper has stopped");
        const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        for(;;){
            if(const auto end=buffer_.find('\n');end!=std::string::npos){auto reply=buffer_.substr(0,end);buffer_.erase(0,end+1);if(!reply.empty()&&reply.back()=='\r')reply.pop_back();return reply;}
            DWORD available=0;if(!PeekNamedPipe(out_,nullptr,0,nullptr,&available,nullptr))throw Error("PLCSIM helper has stopped");
            if(available){char chunk[512];if(!ReadFile(out_,chunk,std::min<DWORD>(available,sizeof(chunk)),&n,nullptr))throw Error("PLCSIM helper has stopped");buffer_.append(chunk,n);continue;}
            if(std::chrono::steady_clock::now()>limit)throw Error("PLCSIM did not answer within 10 seconds");
            Sleep(0);
        }
    }
    void stop(){
        close(in_); // end of input makes the helper disconnect and leave
        if(process_&&WaitForSingleObject(process_,2000)!=WAIT_OBJECT_0)TerminateProcess(process_,1);
        close(process_);close(out_);buffer_.clear();
    }
};

class S7Link {
    S7Helper helper_; std::thread thread_; std::mutex mutex_; std::condition_variable wake_; bool quit_=false;
    std::atomic<bool> running_{false}; std::atomic<unsigned long long> scans_{0},refused_{0}; std::string error_,station_; std::size_t count_=0;
    std::shared_ptr<const std::vector<S7Binding>> bindings_;
public:
    ~S7Link(){stop();}
    // The caller has already configured the runtime coupling with these mappings.
    void start(const fs::path& exe,Runtime& runtime,std::vector<S7Binding> bindings,std::string station,double period){
        stop();helper_.start(exe);
        try{s7Reply(helper_.request("CONNECT"));}catch(...){helper_.stop();throw;}
        {std::lock_guard lock(mutex_);quit_=false;error_.clear();station_=std::move(station);count_=bindings.size();bindings_=std::make_shared<const std::vector<S7Binding>>(std::move(bindings));}
        scans_=0;refused_=0;running_=true;
        thread_=std::thread([this,&runtime,period]{
            const S7Transport plc=[this](const std::string& line){return helper_.request(line);};
            try{
                std::unique_lock lock(mutex_);
                s7Preassign(*bindings_,plc);
                while(!quit_){
                    auto bindings=bindings_;lock.unlock();
                    refused_+=s7Cycle(*bindings,plc,[&](const std::vector<std::uint8_t>& p){return runtime.loopback(p);},[&]{return runtime.couplingStatus();});
                    ++scans_;
                    lock.lock();wake_.wait_for(lock,std::chrono::duration<double>(period),[&]{return quit_;});
                }
            }catch(const std::exception& e){std::lock_guard lock(mutex_);error_=e.what();}
            running_=false;
        });
    }
    void stop(){
        {std::lock_guard lock(mutex_);quit_=true;}wake_.notify_all();
        if(thread_.joinable())thread_.join();
        helper_.stop();running_=false;
    }
    bool running()const{return running_;}
    // Signal properties (fixing, limits, scaling) changed while the coupling runs; they apply from the next scan.
    void update(std::vector<S7Binding> bindings){std::lock_guard lock(mutex_);if(running_){count_=bindings.size();bindings_=std::make_shared<const std::vector<S7Binding>>(std::move(bindings));}}
    std::string status(){
        std::lock_guard lock(mutex_);
        if(running_)return "Connected to PLCSIM: "+station_+", "+std::to_string(count_)+" signals, "+std::to_string(scans_.load())+" scans"+(refused_?", "+std::to_string(refused_.load())+" values out of range":"");
        return error_.empty()?std::string():"Link stopped: "+error_;
    }
    std::string takeError(){std::lock_guard lock(mutex_);if(running_||error_.empty())return {};auto e=error_;error_.clear();return e;}
};
}
