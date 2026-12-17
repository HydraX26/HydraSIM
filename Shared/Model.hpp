#pragma once
#include "VisualModel.hpp"
#include "HydraABI.hpp"
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include <stdexcept>
namespace hydra {
namespace fs=std::filesystem;
struct Error:std::runtime_error { using std::runtime_error::runtime_error; };
struct Dimension { int def=0,min=0,max=0; };
struct Var { std::string name; double def=0,min=-1e100,max=1e100; bool online=false; std::vector<std::string> choices; std::string unit; };
bool validParameter(const Var&,double);
struct Definition {
    std::string name,kind,version,source,description;
    Dimension in,out;
    std::vector<Var> params,states,inputs,outputs;
    fs::path directory;
    std::vector<VisualShape> visuals;
    std::vector<VisualAnchor> anchors;
    unsigned rate=1;
    bool separatePorts=false;
};
struct Object { std::string id,type; int in=-1,out=-1; double x=0,y=0; std::map<std::string,double> params; std::string chart="Main"; unsigned rate=0; double width=100,height=65; std::string caption; };
struct Link { std::string a,pa,b,pb; };
enum class Direction { command, feedback };
enum class RegisterType { real32, uint16, int16, boolean };
std::string registerName(RegisterType);
RegisterType parseRegisterType(const std::string&);
bool registerValueValid(RegisterType,double);
struct Mapping {std::string object,name; Direction direction; RegisterType type; unsigned address; unsigned role; bool operator==(const Mapping&) const = default;};
struct PlcTag { std::string symbol; Mapping mapping; };
inline bool isPlcConnector(const std::string& type){return type=="PLCInputConnector"||type=="PLCOutputConnector";}
// Names are relative to the PLC. PLC output is a command source for the simulation.
inline bool chartSignalPin(const std::string& type,bool isOutput){return !isPlcConnector(type)||(type=="PLCOutputConnector"?isOutput:!isOutput);}
inline bool plcConnectorMapping(const std::string& type,Direction direction,unsigned role,const std::string& field){
    if(!isPlcConnector(type))return true;
    return field=="Value"&&(type=="PLCOutputConnector"?direction==Direction::command&&role==input:direction==Direction::feedback&&role==output);
}
inline bool tagBound(const PlcTag& t){return t.mapping.object!="-" && t.mapping.name!="-";}
std::string exportTagCsv(const std::vector<PlcTag>&);
std::vector<PlcTag> importTagCsv(const std::string&);
struct Plant { double density=870,viscosity=.05,dt=.05; std::vector<Object> objects; std::vector<Link> links,signals; std::vector<std::string> charts{"Main"}; double temperature=293.15, specificHeat=4182, thermalConductivity=.598; std::string mediumName="Custom"; unsigned solverIterations=40; double solverAbsolute=1e-10,solverRelative=1e-8; std::string couplingName="VirtualPLC"; unsigned couplingPort=1502; std::vector<PlcTag> plcTags; };
inline const PlcTag* connectorTag(const Plant& p,const Object& o){for(const auto& tag:p.plcTags)if(tag.mapping.object==o.id&&plcConnectorMapping(o.type,tag.mapping.direction,tag.mapping.role,tag.mapping.name))return &tag;return nullptr;}
using Library=std::map<std::string,Definition>;
struct Plan { Plant plant; std::vector<int> order; std::vector<std::vector<int>> nodes, portBranch; std::vector<int> branches; int nodeCount=0; };
std::string read(const fs::path&); void write(const fs::path&,const std::string&);
Definition parseDefinition(const std::string&,const fs::path& directory={});
Library loadLibrary(const fs::path&);
bool validEngineeringIdentifier(const std::string&);
bool validChartPath(const std::string&);
Plant parsePlant(const std::string&); std::string serialize(const Plant&);
std::vector<std::string> ports(const Object&,const Definition&);
void validatePlcTags(const Plant&,const Library&);
void bindPlcTag(Plant&,const Library&,const std::string& symbol,const std::string& object,const std::string& field,unsigned role);
Plan plan(Plant,const Library&);
std::string generate(const Plan&,const Library&); // self-contained generated plant translation unit + SDK includes
std::string probeSource(const Definition&); // native executable component smoke module
}
