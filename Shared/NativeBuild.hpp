#pragma once
#include "Model.hpp"
#include "Trace.hpp"
namespace hydra {
struct BuildArtifact {fs::path dll, directory; Plant plant; std::string revision; Library library;};
fs::path findRoot();
BuildArtifact buildPlant(const fs::path& root,const Plant&,const Library&,Trace&);
fs::path publishComponent(const fs::path& root,const std::string& definition,const std::string& source,Trace&,bool publish=true,bool test=false,const fs::path& target={});
}
