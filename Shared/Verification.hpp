#pragma once
#include "TestCatalog.hpp"
#include <istream>
#include <ostream>
#include <string>
#include <stdexcept>
namespace hydra::desktop {
struct Selection {unsigned mask=0,delay=0;};
inline Selection readSelection(std::istream& in){
    Selection s;std::string value;
    if(!(in>>value>>s.delay)||value!="HydraSIM-v1"||s.delay>3000)throw std::runtime_error("Invalid test plan header");
    while(in>>value){
        unsigned index=0;
        while(index<suite.size()&&value!=suite[index].id)++index;
        if(index==suite.size())throw std::runtime_error("Unknown test ID: "+value);
        const auto bit=1u<<index;
        if(s.mask&bit)throw std::runtime_error("Duplicate test ID: "+value);
        s.mask|=bit;
    }
    if(!s.mask||in.bad())throw std::runtime_error("No readable test selection");
    return s;
}
inline void writeSelection(std::ostream& out,Selection s){
    if(!s.mask||(s.mask&~allScenarios)||s.delay>3000)throw std::runtime_error("Invalid test selection");
    out<<"HydraSIM-v1 "<<s.delay<<'\n';
    for(unsigned i=0;i<suite.size();++i)if(s.mask&(1u<<i))out<<suite[i].id<<'\n';
}
enum class Outcome {notRun,running,passed,failed,blocked,stopped};
inline const char* outcomeName(Outcome result){
    switch(result){case Outcome::notRun:return "NOT_RUN";case Outcome::running:return "RUNNING";case Outcome::passed:return "PASS";case Outcome::failed:return "FAIL";case Outcome::blocked:return "BLOCKED";case Outcome::stopped:return "STOPPED";}
    throw std::logic_error("Unknown case outcome");
}
struct CaseEvidence {Outcome status=Outcome::notRun;unsigned observations=0;};
using Matrix=std::array<CaseEvidence,suite.size()>;
inline void writeMatrix(std::ostream& out,unsigned mask,const Matrix& cases){
    out<<"ID\tSelected\tStatus\tObservations\n";
    for(unsigned i=0;i<suite.size();++i)out<<suite[i].id<<'\t'<<((mask>>i)&1)<<'\t'<<outcomeName(cases[i].status)<<'\t'<<cases[i].observations<<'\n';
}
// A successful process exit also needs a complete receipt for exactly the selected cases.
inline bool confirmsPass(std::istream& in,unsigned mask){
    std::string header,id,status,extra;
    if(!mask||(mask&~allScenarios)||!std::getline(in,header)||header!="ID\tSelected\tStatus\tObservations")return false;
    for(unsigned i=0;i<suite.size();++i){
        int selected,count;
        if(!(in>>id>>selected>>status>>count)||id!=suite[i].id||selected!=int((mask>>i)&1))return false;
        if(selected?(status!="PASS"||count<=0):(status!="NOT_RUN"||count!=0))return false;
    }
    return !(in>>extra)&&in.eof();
}
}
