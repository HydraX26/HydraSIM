#include "Trace.hpp"
#include <fstream>
#include <stdexcept>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
namespace hydra {
namespace { std::string escapeField(const std::string& value){std::string result;for(char c:value){switch(c){case '\\':result+="\\\\";break;case '\t':result+="\\t";break;case '\r':result+="\\r";break;case '\n':result+="\\n";break;default:result+=c;}}return result;} }
const char* label(Severity s){switch(s){case Severity::debug:return "DEBUG";case Severity::info:return "INFO";case Severity::warning:return "WARN";default:return "ERROR";}}
Trace::Trace(std::filesystem::path f):file_(std::move(f)){std::filesystem::create_directories(file_.parent_path()); std::ofstream out(file_,std::ios::app); if(!out)throw std::runtime_error("Cannot open trace log");}
void Trace::log(Severity level,const std::string& source,const std::string& message) noexcept {try{auto now=std::chrono::system_clock::now();auto t=std::chrono::system_clock::to_time_t(now);std::tm tm{};
#ifdef _WIN32
localtime_s(&tm,&t);
#else
localtime_r(&t,&tm);
#endif
std::ostringstream s;s<<std::put_time(&tm,"%Y-%m-%d %H:%M:%S")<<'.'<<std::setfill('0')<<std::setw(3)<<(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count()%1000);std::lock_guard lock(mutex_);TraceEntry e{++sequence_,s.str(),level,source,message};if(entries_.size()>=5000)entries_.erase(entries_.begin(),entries_.begin()+500);entries_.push_back(e);std::ofstream f(file_,std::ios::app);f<<e.timestamp<<'\t'<<e.seq<<'\t'<<label(level)<<'\t'<<escapeField(source)<<'\t'<<escapeField(message)<<'\n';}catch(...){} }
std::vector<TraceEntry> Trace::snapshot() const {std::lock_guard lock(mutex_);return entries_;}
unsigned long long Trace::revision() const {std::lock_guard lock(mutex_);return sequence_;}
void Trace::clear(){std::lock_guard lock(mutex_);entries_.clear();++sequence_;}
}
