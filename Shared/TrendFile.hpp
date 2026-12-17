#pragma once
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <vector>
namespace hydra::monitor {
struct Sample {double time,value;};
struct Series {std::string title;std::vector<Sample> samples;};
inline Series readSeries(std::istream& in){
    Series s;std::string line;bool header=false;
    while(std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.empty())continue;
        if(!header){if(line.starts_with("# ")){s.title=line.substr(2);continue;}if(line!="time_s,value")throw std::runtime_error("Expected CSV header time_s,value");header=true;continue;}
        std::istringstream row(line);row.imbue(std::locale::classic());Sample point{};char comma,extra;
        if(!(row>>point.time>>comma>>point.value)||comma!=','||row>>extra||!std::isfinite(point.time)||!std::isfinite(point.value))throw std::runtime_error("Invalid trend sample");
        s.samples.push_back(point);
    }
    if(!header)throw std::runtime_error("Missing trend header");return s;
}
}
