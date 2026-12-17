#pragma once
#include "Model.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <set>
namespace hydra {
// A sidecar is deliberately named after the complete plant filename, not its parent
// directory. Two plants in the same directory never share local definitions implicitly.
inline fs::path projectLibraryPath(const fs::path& plant){if(plant.empty())return {};auto p=plant;p+=L".library";return p;}
inline bool sameFile(const fs::path& a,const fs::path& b){return fs::absolute(a).lexically_normal()==fs::absolute(b).lexically_normal()||(fs::exists(a)&&fs::exists(b)&&fs::equivalent(a,b));}
inline Library localLibrary(const fs::path& plant){auto p=projectLibraryPath(plant);return !p.empty()&&fs::exists(p)?loadLibrary(p):Library{};}
inline Library effectiveLibrary(const fs::path& shared,const fs::path& plant){auto result=loadLibrary(shared);for(auto& [name,def]:localLibrary(plant))result.insert_or_assign(name,def);return result;}
inline fs::path componentMetadata(const Definition& d){for(auto& f:fs::directory_iterator(d.directory))if(f.is_regular_file()&&f.path().extension()==".hcomp"&&parseDefinition(read(f.path())).name==d.name)return f.path();throw Error("Component definition not found: "+d.name);}
// Keep existing published types in their own location. A project copy opened
// from HydraPLANT is never published back into the shared Basic library.
inline fs::path componentPublishTarget(const fs::path& shared,const fs::path& opened,const Definition& d,bool global=false){
    if(!opened.empty()&&fs::exists(opened)){
        auto old=parseDefinition(read(opened),opened.parent_path());auto parent=opened.parent_path().parent_path();
        if(parent.extension()==".library"){
            if(old.name!=d.name)throw Error("Renaming a published project type requires a separate duplicate; its identity is used by existing charts");
            if(global)throw Error("Duplicate the project component under a new name before publishing globally");
            return opened.parent_path();
        }
    }
    auto installed=loadLibrary(shared);if(auto it=installed.find(d.name);it!=installed.end()){
        auto rel=it->second.directory.lexically_relative(shared);if(global&&(rel.empty()||*rel.begin()!="Global"))throw Error("A shared component already uses this name. Duplicate it with a new name first.");
        return it->second.directory;
    }
    return shared/(global?"Global":"User")/d.name;
}
inline std::string libraryTransactionName(){static std::atomic<unsigned> seq{};return ".hydra-stage-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(++seq);}
// Copy metadata and the editable translation unit, not an installed binary. The
// native plant compiler recompiles the chosen sources with its own SDK.
inline std::size_t copyProjectTypes(const fs::path& plant,const Library& effective,const std::set<std::string>& names){
    if(plant.empty())throw Error("Save the project before creating its local component library");
    auto target=projectLibraryPath(plant);auto existing=localLibrary(plant);std::vector<std::pair<fs::path,fs::path>> pending;std::vector<fs::path> installed;
    auto stage=target.parent_path()/libraryTransactionName();
    try{
        for(auto& name:names){auto it=effective.find(name);if(it==effective.end())throw Error("Unknown component: "+name);if(existing.count(name))continue;
            if(!validEngineeringIdentifier(name)||fs::exists(target/name))throw Error("Project component destination already exists: "+name);
            auto dest=stage/name;fs::create_directories(dest);auto& d=it->second;auto metadata=componentMetadata(d);
            fs::copy_file(metadata,dest/(name+".hcomp"));fs::copy_file(d.directory/d.source,dest/d.source);
            auto check=loadLibrary(dest);if(check.size()!=1||!check.count(name))throw Error("Invalid project component copy: "+name);
            pending.emplace_back(dest,target/name);
        }
        if(!pending.empty())fs::create_directories(target);
        for(auto& [from,to]:pending){fs::rename(from,to);installed.push_back(to);}
        fs::remove_all(stage);return installed.size();
    }catch(...){std::error_code ec;for(auto& p:installed)fs::remove_all(p,ec);fs::remove_all(stage,ec);throw;}
}
inline std::set<std::string> usedComponentTypes(const Plant& p){std::set<std::string> out;for(auto& o:p.objects)out.insert(o.type);return out;}
// Save As carries the entire library, including unused types. Never merge into a
// pre-existing sidecar, which could silently change the meaning of the new plant.
inline void replaceProjectFile(const fs::path& destination,const std::string& data){
    auto temp=destination.parent_path()/libraryTransactionName(),backup=destination.parent_path()/libraryTransactionName();bool moved=false;
    try{write(temp,data);if(fs::exists(destination)){if(!fs::is_regular_file(destination))throw Error("Project destination is not a file");fs::rename(destination,backup);moved=true;}try{fs::rename(temp,destination);}catch(...){if(moved)fs::rename(backup,destination);throw;}}
    catch(...){std::error_code ec;fs::remove(temp,ec);throw;}
    std::error_code ec;if(moved)fs::remove(backup,ec);
}
inline void saveProjectWithLibrary(const fs::path& previous,const fs::path& destination,const std::string& data){
    parsePlant(data);if(destination.empty())throw Error("Missing project destination");
    if(!previous.empty()&&sameFile(previous,destination)){replaceProjectFile(destination,data);return;}
    auto from=projectLibraryPath(previous),to=projectLibraryPath(destination);
    if(fs::exists(to))throw Error("Destination already has a project library. Choose a new project filename.");
    auto stage=destination.parent_path()/libraryTransactionName();bool copied=false;
    try{if(!from.empty()&&fs::exists(from)){(void)loadLibrary(from);fs::create_directories(stage);fs::copy(from,stage,fs::copy_options::recursive);(void)loadLibrary(stage);fs::rename(stage,to);copied=true;}replaceProjectFile(destination,data);}
    catch(...){std::error_code ec;fs::remove_all(stage,ec);if(copied)fs::remove_all(to,ec);throw;}
}
}
