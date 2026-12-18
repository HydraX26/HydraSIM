#pragma once
#include <array>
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
struct Var { std::string name; double def=0,min=-1e100,max=1e100; bool online=false; std::vector<std::string> choices; std::string unit; std::vector<std::string> accepts={}; std::string comment={}; bool secondary=false; std::string ctype={};
    // SIMIT data type of a parameter or state: analog (default), binary, integer, byte, dimension, text, characteristic, or an enumeration type name.
    std::string dtype={}; bool continuous=false; // continuous: analog state solved from a differential equation ($Z = ...)
    std::string text={};   // default of a text or characteristic parameter
    std::string member={}; // signal of a complex connector: the connector name (Var name is Connector__Signal)
    bool complex=false;    // a connector of a complex connection type (its signals are the member Vars)
};
// A SIMIT complex connection type: signals travel forward (output to input) and backward.
struct ConnectionSignal { std::string name,type; bool backward=false; };
struct ConnectionType { std::string name,uid; bool multiple=false; std::vector<ConnectionSignal> signals; };
bool validParameter(const Var&,double);
struct Definition { bool hideName=false; /* "showname 0": the chart shows no name above the symbol (SIMIT: Show name) */
    std::string name,kind,version,source,description,changes,docGerman; // description is the English documentation
    std::string language="cpp"; // "simit": the behaviour source is SIMIT behaviour syntax, translated to C++ at build time
    std::vector<ConnectionType> connectionTypes;                      // complex connection types used by the connectors
    std::vector<std::pair<std::string,std::vector<std::string>>> enums; // enumeration types: name, elements
    Dimension in,out;
    std::vector<Var> params,states,inputs,outputs;
    fs::path directory;
    std::vector<VisualShape> visuals;
    std::vector<VisualAnchor> anchors;
    unsigned rate=1;
    bool separatePorts=false;
    // Default size on a chart (0 = 100x65). pitch > 0 makes the height grow with the connector count.
    double width=0,height=0,pitch=0;
    // Base name of a variable-size signal connector group (X gives X1..Xmax; Dimension holds the count).
    std::string variadicIn,variadicOut;
    // Outputs that only get a chart pin once something is wired to them.
    std::vector<std::string> quiet;
    // Chart width/height that follows a parameter or connector count: offset + scale * value.
    struct SizeBinding { std::string source; double scale=0, offset=0; };
    SizeBinding bindWidth,bindHeight;
};
struct Object { std::string id,type; int in=-1,out=-1; double x=0,y=0; std::map<std::string,double> params; std::map<std::string,std::string> texts; /* text and characteristic parameters */ std::string chart="Main"; unsigned rate=0; /* SIMIT time slice 1..8 (0: legacy rate) and sub-time slice A..H */ int slice=0; char subSlice='A'; double width=100,height=65; std::string caption; std::map<std::string,double> line={}; std::vector<std::string> pins={}; };
struct Link { std::string a,pa,b,pb; std::vector<VisualPoint> bends={}; std::string pick={}; };
// A variable carried by every physical line, declared per plant.
struct LineVar { std::string name; bool dominant=false; double def=0; std::string unit; std::vector<std::string> choices={}; };
// Signal connectors an object actually has. Counts below zero mean the component default.
bool signalPinExists(const Definition&,const std::string& name,bool output,int inCount,int outCount);
int signalPinCount(const Definition&,bool output,int inCount,int outCount);
// Data type carried by a connector ("float" unless declared), and whether two may be wired.
std::string pinType(const Var&);
bool typeAccepted(const Var& output,const Var& input);
// Size for a new or re-dimensioned object, when the component declares one.
bool componentSize(const Definition&,int inCount,int outCount,double& width,double& height,const std::map<std::string,double>* params=nullptr);
// Recomputes an object's chart size from its component. Returns true when it changed.
bool applyComponentSize(const Definition&,Object&);
// Optional ("quiet") outputs are present on an object only once chosen. Present pins are always drawn.
bool pinPresent(const Definition&,const Object&,const std::string& output);
// Pin positions in percent of the object, keyed "A", "I1", "input.X" or "output.Y". Pins keep a minimum
// distance from each other; width and height are raised when a side is too short for its pins.
std::map<std::string,VisualPoint> pinLayout(const Definition&,const Object&,double& width,double& height);
enum class Direction { command, feedback };
enum class RegisterType { real32, uint16, int16, boolean, int32, uint32 };
inline unsigned registerWidth(RegisterType t){return t==RegisterType::real32||t==RegisterType::int32||t==RegisterType::uint32?2u:1u;}
std::string registerName(RegisterType);
RegisterType parseRegisterType(const std::string&);
bool registerValueValid(RegisterType,double);
struct Mapping {std::string object,name; Direction direction; RegisterType type; unsigned address; unsigned role; bool operator==(const Mapping&) const = default;};
// station/source name the PLC signal behind a tag; low..high is the engineering range of a raw analog value.
struct PlcTag { std::string symbol; Mapping mapping; std::string station={},source={}; double low=0,high=0; };
// A PLC station taken from a TIA Portal / STEP 7 hardware export.
struct PlcSignal { std::string address,type,symbol,device,module,comment;
    // SIMIT coupling editor signal properties (manual 2.15): default (preassignment), fixing, scaling, limiting.
    bool hasDefault=false; double defaultValue=0; bool fixed=false; double fixValue=0;
    int scaling=0; double physLow=0,physHigh=100,rawLow=0,rawHigh=27648; bool limit=false; double limitLow=0,limitHigh=100; std::string unit={};
    bool operator==(const PlcSignal&) const = default; };
// SIMIT scaling types 0..18 (manual 2.15.1.9): name, measuring range and raw range; types 4..18 are fixed temperature ranges.
struct ScalingType { const char* name; double physLow,physHigh,rawLow,rawHigh; };
const ScalingType& scalingType(int);
inline constexpr int scalingTypeCount=19;
// Applies a scaling type to a signal (presets for types 1..3, fixed ranges for 4..18).
void setScaling(PlcSignal&,int type);
struct PlcStation { std::string name,family,cpu,order,ip,mask,gateway,project; std::vector<PlcSignal> signals; bool operator==(const PlcStation&) const = default; };
// SIMIT signal table ("#Signal properties;", tab separated, manual 2.15.2.4) of a station's signals.
std::string exportSignalTable(const PlcStation&,const std::string& coupling);
// Applies a signal table to a station: matches rows by address (I/O + address), else by symbol. Returns rows applied.
std::size_t importSignalTable(PlcStation&,const std::string& text);
// Area is 'I', 'Q' or 'M'; first and width are in bits.
struct PlcAddress { char area='I'; long first=0; int width=1; };
bool parsePlcAddress(const std::string&,PlcAddress&); // German and international mnemonics; false for blocks, timers, counters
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
struct Plant { double density=870,viscosity=.05,dt=.05; std::vector<Object> objects; std::vector<Link> links,signals; std::vector<std::string> charts{"Main"}; double temperature=293.15, specificHeat=4182, thermalConductivity=.598; std::string mediumName="Custom"; unsigned solverIterations=40; double solverAbsolute=1e-10,solverRelative=1e-8; std::string couplingName="VirtualPLC"; unsigned couplingPort=1502; std::vector<PlcTag> plcTags; std::vector<LineVar> lineVars={}; std::vector<PlcStation> stations={};
    // SIMIT "Times & operating modes": eight time slices (seconds), operating mode, multi step, backtracking.
    std::array<double,8> slices{.05,.1,.2,.5,1,2,5,10}; std::string mode="asynchronous"; unsigned multiStep=10;
    bool backtracking=false; double backtrackInterval=60; unsigned backtrackMax=100; };
// Cycle of a time slice (1..8) as a multiple of the plant base cycle; throws when it is not a whole multiple.
unsigned sliceRate(const Plant&,int slice);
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
// Names addressable on a line: the built-in quantities followed by the plant's own variables.
std::vector<std::string> lineFields(const Plant&);
const Var* lineOutput(const Definition&,const std::string& name);
bool lineInput(const Var&);
void validatePlcTags(const Plant&,const Library&);
void bindPlcTag(Plant&,const Library&,const std::string& symbol,const std::string& object,const std::string& field,unsigned role);
Plan plan(Plant,const Library&);
std::string generate(const Plan&,const Library&); // self-contained generated plant translation unit + SDK includes
std::string probeSource(const Definition&); // native executable component smoke module
}
