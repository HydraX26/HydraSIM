#pragma once
#include "SourceTools.hpp"
#include <tuple>
namespace hydra_test {
template<class Check> void editorTests(Check check){
    using namespace hydra::editor;
    std::wstring source=L"#include <cmath>\r\n/* state\r\ncontinued */ double v=1.2e-3; // dt\r\nreturn \"//x\";";
    std::vector<std::pair<std::wstring,Ink>> tokens;
    scan(source,source.size(),[&](size_t a,size_t b,Ink kind){tokens.emplace_back(source.substr(a,b-a),kind);});
    check(tokens==std::vector<std::pair<std::wstring,Ink>>{{L"#include <cmath>",Ink::directive},{L"/* state\r\ncontinued */",Ink::comment},{L"double",Ink::keyword},{L"1.2e-3",Ink::number},{L"// dt",Ink::comment},{L"return",Ink::keyword},{L"\"//x\"",Ink::literal}},"Lexer preserves UTF-16 offsets across comments, CRLF and literals");
    hydra::Definition d;hydra::Var v;v.name="Velocity";d.params.push_back(v);
    auto c=complete(L"par.Vel",7,&d);check(c.start==4&&c.words==std::vector<std::wstring>{L"Velocity"},"Complete declared parameter, replacing only its prefix");
    auto middle=complete(L"par.Velocity",7,&d);check(middle.start==4&&middle.end==12&&middle.words==std::vector<std::wstring>{L"Velocity"},"Completion replaces whole identifier when caret is in the middle");
    check(complete(L"// par.Vel",10,&d).words.empty(),"No member completion inside line comment");
    check(complete(L"/* par.Vel */",10,&d).words.empty(),"No member completion inside block comment");
    check(complete(L"\"par.Vel\"",8,&d).words.empty(),"No member completion inside string literal");
    check(complete(L"/* done */ par.Vel",18,&d).words==std::vector<std::wstring>{L"Velocity"},"Completion resumes after block comment");
    check(complete(L"p.Vel",5,&d).words==std::vector<std::wstring>{L"Velocity"},"Shipped component parameter alias resolves");
    check(complete(L"hydra::Br",9,nullptr).words==std::vector<std::wstring>{L"BranchLaw"},"SDK scope completion");
    check(complete(L"in.Vel",6,&d).words.empty(),"Input completion excludes parameter fields");
    check(complete(L"ctx.d",5,nullptr).words==std::vector<std::wstring>{L"density",L"dt"},"SDK completion works on an incomplete component");
    check(complete(L"ret",3,nullptr).words==std::vector<std::wstring>{L"return"},"Complete C++ keyword");
    check(complete(L"unknown.",8,&d).words.empty(),"Unknown member owner yields no suggestions");
}
}
