#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>
#include <stdexcept>
namespace hydra::desktop {
inline std::filesystem::path binaryDir(){
    std::wstring buffer(32768,0);auto n=GetModuleFileNameW(nullptr,buffer.data(),DWORD(buffer.size()));
    if(!n||n>=buffer.size())throw std::runtime_error("Cannot locate application binaries");
    buffer.resize(n);return std::filesystem::path(buffer).parent_path();
}
inline std::wstring quote(const std::wstring& argument){
    std::wstring result=L"\"";size_t slashes=0;
    for(auto c:argument){if(c==L'\\'){++slashes;continue;}result.append(c==L'"'?2*slashes+1:slashes,L'\\');slashes=0;result+=c;}
    result.append(2*slashes,L'\\');return result+L'"';
}
inline HANDLE launch(const std::filesystem::path& exe,const std::vector<std::wstring>& args,const std::filesystem::path& cwd,HANDLE job=nullptr){
    auto line=quote(exe.wstring());for(auto& a:args)line+=L" "+quote(a);
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,FALSE,job?CREATE_SUSPENDED:0,nullptr,cwd.c_str(),&si,&pi))
        throw std::runtime_error("Could not start "+exe.filename().string()+" (Windows error "+std::to_string(GetLastError())+")");
    if(job){
        if(!AssignProcessToJobObject(job,pi.hProcess)||ResumeThread(pi.hThread)==DWORD(-1)){
            auto error=GetLastError();TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,5000);
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
            throw std::runtime_error("Cannot supervise test worker (Windows error "+std::to_string(error)+")");
        }
        AllowSetForegroundWindow(pi.dwProcessId);
    }
    CloseHandle(pi.hThread);return pi.hProcess;
}
}
