#pragma once
// Reads the XML written by Siemens' HWCNExport tool: stations, I/O address ranges and the symbol table.
#include "Model.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace hydra {
struct HardwareImport { std::vector<PlcStation> stations; std::size_t skippedSymbols=0; };

namespace hwcn {
struct Node { std::string tag,text; std::map<std::string,std::string> attributes; std::vector<std::unique_ptr<Node>> children; };

// Just enough XML for the export: elements, attributes, text, entities; declarations and comments are skipped.
class Reader {
    const std::string& s; std::size_t i=0,count=0;
    [[noreturn]] void fail(const char* why) const {throw Error(std::string("Hardware export XML: ")+why+" near byte "+std::to_string(i));}
    bool at(const char* t) const {return s.compare(i,std::char_traits<char>::length(t),t)==0;}
    void skipPast(const char* end){const auto p=s.find(end,i);if(p==s.npos)fail("unterminated section");i=p+std::char_traits<char>::length(end);}
    void space(){while(i<s.size()&&(s[i]==' '||s[i]=='\t'||s[i]=='\r'||s[i]=='\n'))++i;}
    std::string name(){const auto b=i;while(i<s.size()&&!std::strchr(" \t\r\n/>=",s[i]))++i;if(b==i)fail("name expected");return s.substr(b,i-b);}
    static void utf8(std::string& out,unsigned long c){
        if(c<0x80)out+=char(c);else if(c<0x800){out+=char(0xC0|(c>>6));out+=char(0x80|(c&63));}
        else if(c<0x10000){out+=char(0xE0|(c>>12));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
        else if(c<0x110000){out+=char(0xF0|(c>>18));out+=char(0x80|((c>>12)&63));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
    }
    std::string decode(std::size_t b,std::size_t e) const {
        std::string out;
        while(b<e){
            if(s[b]!='&'){out+=s[b++];continue;}
            const auto semi=s.find(';',b);if(semi==s.npos||semi>=e||semi-b>10)fail("bad entity");
            const auto v=s.substr(b+1,semi-b-1);b=semi+1;
            if(v=="amp")out+='&';else if(v=="lt")out+='<';else if(v=="gt")out+='>';else if(v=="quot")out+='"';else if(v=="apos")out+='\'';
            else if(v.size()>1&&v[0]=='#')utf8(out,std::strtoul(v.c_str()+(v[1]=='x'?2:1),nullptr,v[1]=='x'?16:10));
            else fail("unknown entity");
        }
        return out;
    }
    void prolog(){
        for(;;){space();
            if(at("<?"))skipPast("?>");else if(at("<!--"))skipPast("-->");
            else if(at("<!DOCTYPE")){const auto open=s.find('[',i),close=s.find('>',i);if(open!=s.npos&&open<close){i=open;skipPast("]>");}else skipPast(">");}
            else return;
        }
    }
    std::unique_ptr<Node> element(int depth){
        if(depth>64||++count>2000000||i>=s.size()||s[i]!='<')fail("element expected");
        ++i;auto node=std::make_unique<Node>();node->tag=name();
        for(;;){space();if(i>=s.size())fail("unterminated element");
            if(at("/>")){i+=2;return node;}
            if(s[i]=='>'){++i;break;}
            const auto key=name();space();if(i>=s.size()||s[i]!='=')fail("'=' expected");++i;space();
            if(i>=s.size()||(s[i]!='"'&&s[i]!='\''))fail("quote expected");
            const char q=s[i++];const auto e=s.find(q,i);if(e==s.npos)fail("unterminated attribute");
            node->attributes[key]=decode(i,e);i=e+1;
        }
        for(;;){
            if(i>=s.size())fail("missing end tag");
            if(at("<!--"))skipPast("-->");
            else if(at("<![CDATA[")){i+=9;const auto e=s.find("]]>",i);if(e==s.npos)fail("unterminated CDATA");node->text+=s.substr(i,e-i);i=e+3;}
            else if(at("</")){i+=2;if(name()!=node->tag)fail("mismatched end tag");space();if(i>=s.size()||s[i]!='>')fail("'>' expected");++i;return node;}
            else if(s[i]=='<')node->children.push_back(element(depth+1));
            else{auto e=s.find('<',i);if(e==s.npos)e=s.size();node->text+=decode(i,e);i=e;}
        }
    }
public:
    explicit Reader(const std::string& text):s(text){if(at("\xEF\xBB\xBF"))i=3;}
    std::unique_ptr<Node> document(){prolog();return element(0);}
};

// Single-line, bounded text for the plant file.
inline std::string clean(std::string v){
    for(auto& c:v)if(static_cast<unsigned char>(c)<32)c=' ';
    if(v.size()>240){std::size_t n=240;while(n&&(static_cast<unsigned char>(v[n])&0xC0)==0x80)--n;v.resize(n);}
    return v;
}
// <ATTRIBUTE Name="..">value</ATTRIBUTE>
inline std::string value(const Node& n,const char* key){
    for(const auto& c:n.children)if(c->tag=="ATTRIBUTE"){auto a=c->attributes.find("Name");if(a!=c->attributes.end()&&a->second==key)return clean(c->text);}
    return {};
}
inline std::string type(const Node& n){auto a=n.attributes.find("Type");return n.tag=="OBJECT"&&a!=n.attributes.end()?a->second:std::string{};}
inline long whole(const std::string& v){char* end=nullptr;const long n=std::strtol(v.c_str(),&end,10);return v.empty()||*end||n<0||n>1000000?0:n;}

struct Range { char area; long first,bits; std::string device,module; bool bytes=false; };
struct Collected { PlcStation station; std::vector<Range> ranges; std::vector<PlcSignal> symbols,channels; };

inline void collect(const Node& n,Collected& out,const std::string& device,const std::string& module){
    const auto kind=type(n);
    auto dev=device,mod=module;
    if(kind=="HWDevice")dev=value(n,"Name");
    else if(kind=="HWModule"){
        mod=value(n,"Name");const auto slot=value(n,"SlotNumber");if(!slot.empty())mod+=" (slot "+slot+")";
        const auto order=value(n,"MLFB"),title=value(n,"Name");
        const bool table=std::any_of(n.children.begin(),n.children.end(),[](auto& c){return type(*c)=="HWSymbolTable";});
        if(out.station.cpu.empty()&&(table||title.find("CPU")!=std::string::npos)){out.station.cpu=title;out.station.order=order;}
    }
    else if(kind=="HWAddress"){
        const bool bit=value(n,"LengthSize")=="BIT";const long length=whole(value(n,"Length")),at=whole(value(n,"LogicalAddress"));
        const auto direction=value(n,"Direction");
        if(length&&(direction=="IN"||direction=="OUT"))out.ranges.push_back({direction=="IN"?'I':'Q',at*8+(bit?whole(value(n,"SubAddress")):0),bit?length:length*8,dev,mod,!bit});
    }
    else if(kind=="HWNetworkParameter"){
        if(out.station.ip.empty()){out.station.ip=value(n,"IPAddress");out.station.mask=value(n,"SubnetMask");out.station.gateway=value(n,"Gateway");}
    }
    else if(kind=="HWSymbolSignal")out.symbols.push_back({value(n,"Address"),value(n,"Datatype"),value(n,"Symbol"),{},{},value(n,"Comment")});
    else if(kind=="HWChannel")out.channels.push_back({value(n,"SimaticAddress"),value(n,"DataType"),{},{},{},{}});
    for(const auto& c:n.children)if(c->tag=="OBJECT")collect(*c,out,dev,mod);
}
}

inline HardwareImport importHardware(const std::string& xml){
    if(xml.size()>64u*1024*1024)throw Error("Hardware export is larger than 64 MB");
    const auto root=hwcn::Reader(xml).document();
    if(root->tag!="CONFIGURATION"||hwcn::value(*root,"Tool")!="HWCNExport")throw Error("Not an HWCNExport file");
    HardwareImport result;
    for(const auto& config:root->children)if(hwcn::type(*config)=="HWCONFIGURATION"){
        const auto project=hwcn::value(*config,"ProjectName");
        for(const auto& node:config->children)if(hwcn::type(*node)=="HWStation"){
            hwcn::Collected c;c.station.name=hwcn::value(*node,"Name");c.station.family=hwcn::value(*node,"Type");c.station.project=project;
            if(c.station.name.empty())throw Error("Hardware export contains a station without a name");
            hwcn::collect(*node,c,{},{});
            const auto locate=[&](PlcSignal& s,const PlcAddress& a){
                for(const auto& r:c.ranges)if(r.area==a.area&&a.first>=r.first&&a.first<r.first+r.bits){s.device=r.device;s.module=r.module;break;}
            };
            std::vector<std::pair<PlcAddress,PlcSignal>> signals;
            for(auto& s:c.symbols){
                PlcAddress a;if(!parsePlcAddress(s.address,a)){++result.skippedSymbols;continue;}
                locate(s,a);signals.push_back({a,std::move(s)});
            }
            const auto named=signals.size();
            for(auto& s:c.channels){
                PlcAddress a;if(!parsePlcAddress(s.address,a))continue;
                bool covered=false;for(std::size_t i=0;i<named&&!covered;++i){const auto& b=signals[i].first;covered=b.area==a.area&&a.first<b.first+b.width&&b.first<a.first+a.width;}
                if(!covered){locate(s,a);signals.push_back({a,std::move(s)});}
            }
            // Byte-organised areas such as drive telegrams often have no symbols: offer them word by word.
            const auto defined=signals.size();
            for(const auto& r:c.ranges)if(r.bytes&&r.bits%16==0)for(long at=r.first;at<r.first+r.bits;at+=16){
                bool covered=false;for(std::size_t i=0;i<defined&&!covered;++i){const auto& b=signals[i].first;covered=b.area==r.area&&at<b.first+b.width&&b.first<at+16;}
                if(!covered)signals.push_back({{r.area,at,16},{std::string(r.area=='I'?"PEW":"PAW")+std::to_string(at/8),"WORD",{},r.device,r.module,{}}});
            }
            const auto rank=[](char area){return area=='I'?0:area=='Q'?1:2;};
            std::stable_sort(signals.begin(),signals.end(),[&](const auto& x,const auto& y){return std::pair(rank(x.first.area),x.first.first)<std::pair(rank(y.first.area),y.first.first);});
            for(auto& s:signals)c.station.signals.push_back(std::move(s.second));
            result.stations.push_back(std::move(c.station));
        }
    }
    if(result.stations.empty())throw Error("The export contains no PLC station");
    return result;
}

// Adds the imported stations; a station with the same name is replaced.
inline void addStations(Plant& p,const HardwareImport& imported){
    for(const auto& s:imported.stations){
        auto at=std::find_if(p.stations.begin(),p.stations.end(),[&](const auto& x){return x.name==s.name;});
        if(at==p.stations.end())p.stations.push_back(s);else *at=s;
    }
}
}
