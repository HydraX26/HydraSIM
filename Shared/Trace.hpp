#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <utility>
#include <filesystem>
namespace hydra {
enum class Severity { debug, info, warning, error };
struct TraceEntry { unsigned long long seq; std::string timestamp; Severity severity; std::string source,message; };
const char* label(Severity);
class Trace {
    mutable std::mutex mutex_; std::vector<TraceEntry> entries_; unsigned long long sequence_=0; std::filesystem::path file_;
public:
    explicit Trace(std::filesystem::path file);
    void log(Severity,const std::string&,const std::string&) noexcept;
    std::vector<TraceEntry> snapshot() const;
    unsigned long long revision() const;
    const std::filesystem::path& path() const {return file_;}
    void clear();
};
}
