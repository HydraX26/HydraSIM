#pragma once
#include "Verification.hpp"
#include <sstream>
namespace hydra_test {
template<class Check> void verificationTests(Check check){
    using namespace hydra::desktop;
    auto read=[](const std::string& value){std::istringstream input(value);return readSelection(input);};
    for(unsigned i=0;i<suite.size();++i){
        std::ostringstream plan;writeSelection(plan,{1u<<i,800});auto loaded=read(plan.str());
        check(loaded.mask==(1u<<i)&&loaded.delay==800,"Each stable ID round trips as one selected case");
    }
    for(auto invalid:{"","HydraSIM-v1 800","HydraSIM-v1 0 unknown","HydraSIM-v1 0 PIN-001 PIN-001","HydraSIM-v1 9000 PIN-001"}){
        bool rejected=false;try{read(invalid);}catch(const std::runtime_error&){rejected=true;}
        check(rejected,"Invalid or empty plan rejected");
    }
    auto accepts=[](const std::string& text){std::istringstream input(text);return confirmsPass(input,1);};
    Matrix cases{};auto receipt=[&]{std::ostringstream s;writeMatrix(s,1,cases);return s.str();};
    for(auto state:{Outcome::notRun,Outcome::running,Outcome::failed,Outcome::stopped,Outcome::blocked}){
        cases[0]={state,3};check(!accepts(receipt()),"Incomplete and unsuccessful cases cannot qualify");
    }
    cases[0]={Outcome::passed,0};check(!accepts(receipt()),"Pass requires observations");
    cases[0]={Outcome::passed,3};auto good=receipt();check(accepts(good),"Complete selected-only matrix qualifies");
    check(!accepts(good.substr(0,good.size()/2))&&!accepts(good+"extra"),"Truncated or extended receipt rejected");
    cases[1]={Outcome::passed,1};check(!accepts(receipt()),"Results from unselected cases cannot qualify");
}
}
