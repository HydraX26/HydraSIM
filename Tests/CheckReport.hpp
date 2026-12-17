#pragma once
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <source_location>
#include <string>
#include <tuple>

namespace hydra_test {
// One row per distinct check and phase. Tight numerical loops keep a sample count.
struct Entry { unsigned passed{}, failed{}; };
class CheckReport {
    using Key = std::tuple<std::string,std::string,unsigned,std::string>;
    std::map<Key,Entry> entries;
    std::string phase = "Core";
#ifdef _WIN32
    const wchar_t* destination = _wgetenv(L"HYDRASIM_CHECK_REPORT");
#else
    const char* destination = std::getenv("HYDRASIM_CHECK_REPORT");
#endif
    bool collect=false;
public:
    void (*onGroup)(const std::string&)=nullptr;
    void collectInMemory(){collect=true;entries.clear();phase="Core";}
    template<class Visitor> void visit(Visitor visitor)const{
        for(auto& [key,entry]:entries){auto& [g,f,l,name]=key;visitor(g,f,l,name,entry);}
    }
    void group(std::string value) { phase = std::move(value);if(onGroup)onGroup(phase); }
    void record(bool ok, const char* name, std::source_location at) {
        if (!destination&&!collect) return;
        auto& e = entries[{phase,std::filesystem::path(at.file_name()).filename().string(),at.line(),name}];
        if (ok) ++e.passed; else ++e.failed;
    }
    ~CheckReport() {
        if (!destination) return;
        std::ofstream out{std::filesystem::path(destination)};
        out << "Group\tFile\tLine\tCheck\tPassed\tFailed\n";
        for (auto& [key,e]:entries) {
            auto& [g,f,l,name]=key;
            out << g << '\t' << f << '\t' << l << '\t' << name << '\t' << e.passed << '\t' << e.failed << '\n';
        }
    }
};
inline CheckReport report;
}
