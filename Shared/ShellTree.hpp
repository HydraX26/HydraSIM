#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
namespace hydra::ui {
// Straight alpha BGRA pixels in Windows DIB byte order; all colored pixels opaque.
enum class TreeIcon {project,folder,chart,runtime,manager,coupling,settings,table,trace,snapshot,check,code,component,window,add,count};
inline std::array<std::uint32_t,256> iconPixels(TreeIcon icon){
    std::array<std::uint32_t,256> a{};
    auto box=[&](int x,int y,int r,int b,std::uint32_t color){for(int j=y;j<b;++j)for(int i=x;i<r;++i)a[j*16+i]=0xff000000u|color;};
    constexpr std::uint32_t blue=0x456F91,dark=0x365367,white=0xF5FAFC,teal=0x16868A,gold=0xC69A41,green=0x33845D,amber=0xAD6726;
    switch(icon){
    case TreeIcon::folder:box(1,3,7,6,gold);box(1,5,15,14,0xB68D40);box(2,6,14,13,0xE5C47A);break;
    case TreeIcon::project:box(2,2,14,14,dark);box(3,3,13,5,blue);box(4,7,12,12,white);box(5,8,7,10,teal);break;
    case TreeIcon::chart:box(2,1,14,15,blue);box(3,3,13,14,white);box(4,5,8,8,teal);box(7,7,11,8,teal);box(10,8,12,12,teal);break;
    case TreeIcon::runtime:box(2,2,14,14,amber);for(int y=4;y<12;++y)box(5,y,6+std::min(y-4,11-y),y+1,white);break;
    case TreeIcon::manager:box(1,2,15,14,blue);for(int y:{4,9})for(int x:{3,9})box(x,y,x+4,y+3,white);break;
    case TreeIcon::coupling:box(1,4,7,12,dark);box(9,4,15,12,teal);box(7,7,9,9,blue);box(2,6,5,8,white);box(11,6,14,8,white);break;
    case TreeIcon::settings:box(5,1,11,15,blue);box(1,5,15,11,blue);box(3,3,13,13,blue);box(6,6,10,10,white);break;
    case TreeIcon::table:box(1,2,15,14,blue);box(2,5,14,13,white);for(int y:{7,10})box(2,y,14,y+1,blue);box(7,5,8,13,blue);break;
    case TreeIcon::trace:box(1,2,15,14,blue);box(2,3,14,13,white);box(3,9,6,11,teal);box(6,5,8,10,teal);box(8,5,11,7,teal);box(11,7,13,9,teal);break;
    case TreeIcon::snapshot:box(2,4,14,13,dark);box(5,2,10,4,dark);box(6,6,11,11,white);box(7,7,10,10,teal);break;
    case TreeIcon::check:box(2,2,14,14,green);box(4,4,12,12,white);for(int i=0;i<3;++i)box(4+i,7+i,6+i,9+i,green);for(int i=0;i<5;++i)box(7+i,10-i,8+i,11-i,green);break;
    case TreeIcon::code:box(1,2,15,14,blue);box(2,3,14,13,white);for(int i=0;i<3;++i){box(5-i,5+i,6-i,6+i,dark);box(3+i,8+i,4+i,9+i,dark);box(10+i,5+i,11+i,6+i,dark);box(12-i,8+i,13-i,9+i,dark);}break;
    case TreeIcon::component:box(3,3,13,13,blue);box(4,4,12,12,white);box(1,6,4,8,green);box(1,10,4,12,green);box(12,7,15,9,0xAB5650);box(6,7,10,9,teal);break;
    case TreeIcon::window:box(1,2,15,14,blue);box(2,5,14,13,white);box(4,7,12,11,0xBAD5E2);break;
    case TreeIcon::add:box(2,2,14,14,green);box(7,4,9,12,white);box(4,7,12,9,white);break;
    case TreeIcon::count:break;
    }
    return a;
}
struct LibraryEntry{std::string name,root,category,searchText;bool used=false;};
struct LibraryGroup{std::string name;std::map<std::string,std::vector<std::string>> categories;};
inline std::string folded(std::string s){for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
inline std::vector<LibraryGroup> libraryGroups(const std::vector<LibraryEntry>& entries,int scope,std::string query){
    const std::array<std::string,4> names={"Basic components","User components","Global components","Project components"};
    static const std::set<std::string> basic={"Actuators","AnalogBasic","AnalogExtended","BinaryBasic","Hydraulics","Measurements","Standard","Thermal","Timing","Controls","Graphic"};
    std::array<LibraryGroup,4> groups{};for(size_t i=0;i<groups.size();++i)groups[i].name=names[i];query=folded(query);
    for(auto& e:entries){int index=e.root=="Project"?3:e.root=="Global"?2:basic.count(e.root)?0:1;
        auto category=e.category.empty()?std::string("Uncategorized"):e.category;
        if(query.empty()||folded(e.name+" "+e.searchText+" "+category+" "+names[index]).find(query)!=std::string::npos){groups[index].categories[category].push_back(e.name);}}
    std::vector<LibraryGroup> result;for(int i=0;i<4;++i)if(scope<=0||scope==i+1){auto& g=groups[i];for(auto& [key,types]:g.categories)std::sort(types.begin(),types.end());result.push_back(std::move(g));}return result;
}
}
