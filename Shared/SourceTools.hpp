#pragma once
#include "Model.hpp"
#include <algorithm>
#include <cwctype>
#include <set>
#include <string_view>

namespace hydra::editor {
enum class Ink { plain, keyword, sdk, literal, number, comment, directive };
inline bool ident(wchar_t c) { return std::iswalnum(c) || c == L'_'; }
inline const std::set<std::wstring> keywords = {
    L"alignas",L"auto",L"bool",L"break",L"case",L"catch",L"char",L"class",L"const",
    L"constexpr",L"continue",L"default",L"do",L"double",L"else",L"enum",L"false",L"float",
    L"for",L"if",L"inline",L"int",L"long",L"namespace",L"noexcept",L"nullptr",L"private",
    L"public",L"return",L"sizeof",L"static",L"static_cast",L"struct",L"switch",L"template",
    L"throw",L"true",L"try",L"typename",L"unsigned",L"using",L"void",L"while",
    // SIMIT behavior description (CTE)
    L"BLOCK",L"END_BLOCK",L"FUNCTION",L"END_FUNCTION",L"AND",L"OR",L"XOR",L"NOT",L"TRUE",L"FALSE",L"True",L"False",
    L"ELSE",L"TO",L"ALL",L"binary",L"analog",L"integer",L"text",L"string",L"byte",L"sbyte",L"short",L"ushort",L"uint",L"ulong"};
inline const std::set<std::wstring> sdk = {
    L"hydra",L"Context",L"Parameters",L"State",L"Inputs",L"Outputs",L"BranchLaw",L"ThermalLaw",
    L"calculate",L"update",L"law",L"pressure",L"pressureAt",L"thermalLaw",L"sourceTemperature"};
template<class Emit> void scan(std::wstring_view s, size_t limit, Emit emit) {
    for (size_t i=0; i<s.size() && i<limit;) {
        size_t start=i;
        wchar_t c=s[i++];
        Ink ink=Ink::plain;
        if (c==L'/' && i<s.size() && s[i]==L'*') {
            auto end=s.find(L"*/",i+1);
            i=end==s.npos?s.size():end+2; ink=Ink::comment;
        } else if ((c==L'/' && i<s.size() && s[i]==L'/') || (c==L'#' && [&]{size_t k=start;while(k>0&&(s[k-1]==L' '||s[k-1]==L'\t'))--k;return k==0||s[k-1]==L'\n'||s[k-1]==L'\r';}())) {
            i=s.find_first_of(L"\r\n",i);
            if(i==s.npos)i=s.size();
            ink=c==L'#'?Ink::directive:Ink::comment;
        } else if(c==L'"' || c==L'\'') {
            while(i<s.size() && s[i]!=L'\r' && s[i]!=L'\n'){
                if(s[i++]==L'\\' && i<s.size())++i;
                else if(s[i-1]==c)break;
            }
            ink=Ink::literal;
        } else if(std::iswdigit(c) || (c==L'.' && i<s.size() && std::iswdigit(s[i]))) {
            while(i<s.size() && (ident(s[i])||s[i]==L'.'||((s[i]==L'+'||s[i]==L'-') && (s[i-1]==L'e'||s[i-1]==L'E'||s[i-1]==L'p'||s[i-1]==L'P'))))++i;
            ink=Ink::number;
        } else if(ident(c)) {
            while(i<s.size() && ident(s[i]))++i;
            std::wstring word(s.substr(start,i-start));
            if(keywords.contains(word))ink=Ink::keyword;
            else if(sdk.contains(word))ink=Ink::sdk;
        }
        if(ink!=Ink::plain)emit(start,i,ink);
    }
}
struct Completion {size_t start=0,end=0;std::vector<std::wstring> words;};
inline Completion complete(std::wstring_view s,size_t caret,const Definition* def) {
    size_t end=std::min(s.size(),caret),start=end,replaceEnd=end;
    while(replaceEnd<s.size()&&ident(s[replaceEnd]))++replaceEnd;
    bool inside=false;scan(s,end,[&](size_t a,size_t b,Ink kind){if(a<end&&end<=b&&(kind==Ink::comment||kind==Ink::literal||kind==Ink::directive)){
        // At the closing quote or */ the caret is already back in code.
        bool closed=end==b&&((kind==Ink::literal&&b>a+1&&(s[b-1]==L'"'||s[b-1]==L'\''))||(kind==Ink::comment&&b>=a+4&&s.substr(a,2)==L"/*"&&s.substr(b-2,2)==L"*/"));
        if(!closed)inside=true;}});
    if(inside)return {start,replaceEnd,{}};
    while(start && ident(s[start-1]))--start;
    std::wstring_view owner;
    if(start && s[start-1]==L'.'){
        size_t a=start-1;while(a && ident(s[a-1]))--a;
        owner=s.substr(a,start-1-a);
    }
    std::set<std::wstring> words;
    if(start>=2 && s.substr(start-2,2)==L"::"){size_t a=start-2;while(a&&ident(s[a-1]))--a;owner=s.substr(a,start-2-a);}
    if(owner==L"hydra")words={L"Context",L"BranchLaw",L"ThermalLaw",L"gravity",L"finite"};
    else if(owner==L"ctx"||owner==L"c")words={L"dt",L"time",L"density",L"viscosity",L"ports",L"input",L"log",L"inCount",L"outCount",L"temperature",L"specificHeat",L"thermalConductivity"};
    else if(def && !owner.empty()){
        const auto* fields=(owner==L"par"||owner==L"p")?&def->params:(owner==L"in"||owner==L"i")?&def->inputs:(owner==L"out"||owner==L"o")?&def->outputs:(owner==L"st"||owner==L"s")?&def->states:nullptr;
        if(fields)for(auto& f:*fields)words.emplace(f.name.begin(),f.name.end());
    } else if(owner.empty()){words=keywords;words.insert(sdk.begin(),sdk.end());}
    Completion r{start,replaceEnd,{}};
    for(auto& w:words)if(w.starts_with(s.substr(start,end-start)))r.words.push_back(w);
    return r;
}
}
