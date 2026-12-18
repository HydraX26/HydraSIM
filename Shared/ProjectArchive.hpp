#pragma once
// Project archives (SIMIT: Project > Archive / Retrieve).
// An archive is an ordinary .zip file (stored, not compressed) so it opens in any
// zip tool. It holds the plant, its project component library and copies of the
// user and global component types the plant uses, so it runs on another computer.
#include "Model.hpp"
#include "ProjectLibrary.hpp"
#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
namespace hydra {
struct ArchiveEntry {std::string name;std::string data;};

inline std::uint32_t archiveCrc(const std::string& s){
    static const auto table=[]{std::array<std::uint32_t,256> t{};for(std::uint32_t i=0;i<256;++i){std::uint32_t c=i;for(int k=0;k<8;++k)c=c&1?0xEDB88320u^(c>>1):c>>1;t[i]=c;}return t;}();
    std::uint32_t c=0xFFFFFFFFu;for(unsigned char b:s)c=table[(c^b)&0xFF]^(c>>8);return c^0xFFFFFFFFu;
}
inline void writeArchive(const fs::path& file,const std::vector<ArchiveEntry>& entries){
    std::string out,central;
    auto u16=[](std::string& s,unsigned v){s+=char(v&0xFF);s+=char((v>>8)&0xFF);};
    auto u32=[](std::string& s,std::uint32_t v){for(int i=0;i<4;++i)s+=char((v>>(8*i))&0xFF);};
    if(entries.size()>65535)throw Error("Too many files for one archive");
    for(const auto& e:entries){
        if(e.name.empty()||e.name.size()>1000||e.name.front()=='/'||e.name.find("..")!=std::string::npos||e.name.find('\\')!=std::string::npos)throw Error("Invalid archive entry name: "+e.name);
        if(e.data.size()>0xFFFFFFF0ull||out.size()>0xF0000000ull)throw Error("Archive larger than 4 GB");
        const auto crc=archiveCrc(e.data);const auto offset=std::uint32_t(out.size());
        u32(out,0x04034b50);u16(out,20);u16(out,0x0800);u16(out,0);u16(out,0);u16(out,0x21);u32(out,crc);u32(out,std::uint32_t(e.data.size()));u32(out,std::uint32_t(e.data.size()));u16(out,unsigned(e.name.size()));u16(out,0);out+=e.name;out+=e.data;
        u32(central,0x02014b50);u16(central,20);u16(central,20);u16(central,0x0800);u16(central,0);u16(central,0);u16(central,0x21);u32(central,crc);u32(central,std::uint32_t(e.data.size()));u32(central,std::uint32_t(e.data.size()));
        u16(central,unsigned(e.name.size()));u16(central,0);u16(central,0);u16(central,0);u16(central,0);u32(central,0);u32(central,offset);central+=e.name;
    }
    const auto start=std::uint32_t(out.size());out+=central;
    u32(out,0x06054b50);u16(out,0);u16(out,0);u16(out,unsigned(entries.size()));u16(out,unsigned(entries.size()));u32(out,std::uint32_t(central.size()));u32(out,start);u16(out,0);
    auto temp=file;temp+=L".tmp";{std::ofstream f(temp,std::ios::binary|std::ios::trunc);if(!f)throw Error("Cannot write "+file.string());f.write(out.data(),std::streamsize(out.size()));if(!f)throw Error("Cannot write "+file.string());}
    std::error_code ec;fs::rename(temp,file,ec);if(ec){fs::remove(file,ec);fs::rename(temp,file);}
}
inline std::vector<ArchiveEntry> readArchive(const fs::path& file){
    std::ifstream f(file,std::ios::binary);if(!f)throw Error("Cannot open "+file.string());std::string s((std::istreambuf_iterator<char>(f)),{});
    auto u16=[&](std::size_t at){if(at+2>s.size())throw Error("Archive is damaged");return unsigned((unsigned char)s[at])|unsigned((unsigned char)s[at+1])<<8;};
    auto u32=[&](std::size_t at){if(at+4>s.size())throw Error("Archive is damaged");std::uint32_t v=0;for(int i=3;i>=0;--i)v=v<<8|(unsigned char)s[at+i];return v;};
    std::size_t end=std::string::npos;for(std::size_t i=s.size()>=22?s.size()-22:0;;--i){if(u32(i)==0x06054b50){end=i;break;}if(i==0||s.size()-i>66000)break;}
    if(end==std::string::npos)throw Error("Not a zip archive");
    const unsigned count=u16(end+10);std::size_t at=u32(end+16);std::vector<ArchiveEntry> out;
    for(unsigned k=0;k<count;++k){
        if(u32(at)!=0x02014b50)throw Error("Archive is damaged");
        const unsigned method=u16(at+10);const auto crc=u32(at+16);const auto size=u32(at+20);const auto raw=u32(at+24);const unsigned n=u16(at+28),extra=u16(at+30),comment=u16(at+32);const auto local=u32(at+42);
        if(at+46+n>s.size())throw Error("Archive is damaged");std::string name=s.substr(at+46,n);at+=46+n+extra+comment;
        if(!name.empty()&&name.back()=='/')continue;
        if(method!=0||size!=raw)throw Error("This archive is compressed. Extract it with Windows Explorer and open the .hplant file instead.");
        if(name.empty()||name.front()=='/'||name.find("..")!=std::string::npos||name.find(':')!=std::string::npos)throw Error("Unsafe file name in archive: "+name);
        for(auto& c:name)if(c=='\\')c='/';
        if(u32(local)!=0x04034b50)throw Error("Archive is damaged");const std::size_t data=local+30+u16(local+26)+u16(local+28);if(data+size>s.size())throw Error("Archive is damaged");
        ArchiveEntry e{name,s.substr(data,size)};if(archiveCrc(e.data)!=crc)throw Error("Checksum error in "+name);out.push_back(std::move(e));
    }
    return out;
}
// Plant, project library, and the user / global component types it uses.
inline std::vector<ArchiveEntry> projectArchive(const fs::path& plant,const std::string& plantText,const Library& effective,const fs::path& shared){
    std::vector<ArchiveEntry> out;const auto name=plant.filename().string();out.push_back({name,plantText});
    std::set<std::string> local;const auto side=projectLibraryPath(plant);
    auto addFolder=[&](const fs::path& folder,const std::string& prefix){for(auto& f:fs::recursive_directory_iterator(folder)){if(!f.is_regular_file())continue;const auto ext=f.path().extension().string();if(ext==".dll"||ext==".obj"||ext==".lib"||ext==".pdb"||ext==".exp")continue;
        out.push_back({prefix+f.path().lexically_relative(folder).generic_string(),read(f.path())});}};
    if(!side.empty()&&fs::exists(side)){addFolder(side,name+".library/");for(auto& [type,d]:localLibrary(plant))local.insert(type);}
    for(const auto& type:usedComponentTypes(parsePlant(plantText))){
        if(local.count(type))continue;auto it=effective.find(type);if(it==effective.end())continue;const auto rel=it->second.directory.lexically_relative(shared);
        if(rel.empty()||rel.begin()->string().empty()||rel.begin()->string()==".."||(*rel.begin()!="User"&&*rel.begin()!="Global"))continue;
        addFolder(it->second.directory,name+".library/"+it->second.directory.filename().string()+"/");
    }
    return out;
}
// Writes the files under folder and returns the plant file. Existing files are not overwritten.
inline fs::path retrieveArchive(const std::vector<ArchiveEntry>& entries,const fs::path& folder){
    fs::path plant;for(auto& e:entries)if(e.name.find('/')==std::string::npos&&fs::path(e.name).extension()==".hplant"){if(!plant.empty())throw Error("The archive holds more than one plant");plant=folder/e.name;}
    if(plant.empty())throw Error("The archive holds no .hplant plant file");
    for(auto& e:entries)if(fs::exists(folder/fs::path(e.name)))throw Error("The folder already contains "+e.name+". Choose an empty folder.");
    for(auto& e:entries){const auto target=folder/fs::path(e.name);fs::create_directories(target.parent_path());std::ofstream f(target,std::ios::binary);f.write(e.data.data(),std::streamsize(e.data.size()));if(!f)throw Error("Cannot write "+target.string());}
    return plant;
}
}
