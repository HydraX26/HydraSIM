#include "S7Link.hpp"
#include "HardwareImport.hpp"
#include "VectorPath.hpp"
#include "ProjectArchive.hpp"
#include "CheckReport.hpp"
#include "Model.hpp"
#include "SimitLang.hpp"
#include "PinWiring.hpp"
#include "TrendFile.hpp"
#include "EditorTests.hpp"
#include "VerificationTests.hpp"
#include "LifecycleTests.hpp"
#include "Engineering.hpp"
#include "Workspace.hpp"
#include "WorkspaceLayout.hpp"
#include "ShellTree.hpp"
#include "ProjectLibrary.hpp"
#include "BuildIdentity.hpp"
#include "HydraABI.hpp"
#include "HydraKernel.hpp"
#include "Trace.hpp"
#include "LibraryTests.hpp"
#include "PaletteTests.hpp"
#include "CouplingTests.hpp"
#include <iostream>
#include <cmath>
#include <limits>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "Runtime.hpp"
#include <thread>
#else
#include <dlfcn.h>
#endif
using namespace hydra;
void check(bool v,const char* m,std::source_location at=std::source_location::current()){hydra_test::report.record(v,m,at);if(!v)throw std::runtime_error(m);}
template<class F> void rejects(F f,const char* msg,std::source_location at=std::source_location::current()){try{f();}catch(const Error&){hydra_test::report.record(true,msg,at);return;}check(false,msg,at);}
#ifdef _WIN32
int runDesktop();
#endif
#ifdef _WIN32
int runCoreTests(int argc,char** argv)
#else
int main(int argc,char** argv)
#endif
{try{
#ifdef _WIN32
    if(argc==2 && std::string(argv[1])=="--desktop")return runDesktop();
#endif
    hydra_test::verificationTests([](bool ok,const char* msg,std::source_location at=std::source_location::current()){check(ok,msg,at);});
    hydra_test::editorTests([](bool ok,const char* message,std::source_location at=std::source_location::current()){check(ok,message,at);});
    // Source-level shell checks, not evidence that the Windows control has rendered correctly.
    for(int i=0;i<static_cast<int>(ui::TreeIcon::count);++i){auto pixels=ui::iconPixels(static_cast<ui::TreeIcon>(i));
        check(std::any_of(pixels.begin(),pixels.end(),[](auto p){return p==0;}),"Tree icon transparent background");
        check(std::any_of(pixels.begin(),pixels.end(),[](auto p){return (p>>24)==255;}),"Tree icon opaque foreground");
        check(std::all_of(pixels.begin(),pixels.end(),[](auto p){return p==0||((p>>24)==255&&(p&0xffffffu)!=0xff00ffu);}),"No magenta key or malformed alpha");}
    std::vector<ui::LibraryEntry> entries={{"ADD","AnalogBasic","AnalogBasic","addition",true},{"Constant","Standard","Standard","constant",false},{"Custom","User","MyLib","user",false},{"SharedType","Global","Shared","global",true},{"LocalType","Project","Local","local",false}};
    auto groups=ui::libraryGroups(entries,0,"");check(groups.size()==4&&groups[0].categories.size()==2&&groups[1].categories.size()==1&&groups[2].categories.size()==1&&groups[3].categories.size()==1,"Four actual tree roots with project-local storage");
    auto search=ui::libraryGroups(entries,1,"CONSTANT");check(search.size()==1&&search[0].categories.size()==1&&search[0].categories.at("Standard")==std::vector<std::string>{"Constant"},"Case-insensitive tree search, basic scope");
    auto used=ui::libraryGroups(entries,4,"");check(used.size()==1&&used[0].categories.at("Local").front()=="LocalType","Project tree includes actual local types even when unused");
    check(ui::libraryGroups(entries,2,"no_match")[0].categories.empty(),"Empty filter retains root without fake leaves");
    check(std::string(ui::releaseVersion)=="0.17.0"&&std::string(ui::buildId)=="P170-SIMIT-01","Release identity");
    {auto base=fs::temp_directory_path()/libraryTransactionName();struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{base};fs::create_directories(base/"out");
        check(archiveCrc("123456789")==0xCBF43926u,"Archive CRC-32 matches the zip standard");
        std::string binary;for(int i=0;i<300;++i)binary+=char(i*37);
        writeArchive(base/"a.zip",{{"Plant.hplant","medium 1000 0.001\n"},{"Plant.hplant.library/Mix/Behaviour.hpp",binary}});
        auto back=readArchive(base/"a.zip");check(back.size()==2&&back[1].name=="Plant.hplant.library/Mix/Behaviour.hpp"&&back[1].data==binary,"Project archive round trip keeps names and bytes");
        auto plant=retrieveArchive(back,base/"out");check(plant==base/"out"/"Plant.hplant"&&fs::exists(base/"out"/"Plant.hplant.library"/"Mix"/"Behaviour.hpp"),"Retrieve writes the plant and its project library");
        bool refused=false;try{retrieveArchive(back,base/"out");}catch(const Error&){refused=true;}check(refused,"Retrieve never overwrites existing files");
        refused=false;try{writeArchive(base/"b.zip",{{"../evil.txt","x"}});}catch(const Error&){refused=true;}check(refused,"Archive refuses paths that leave the project folder");}
    {auto base=fs::temp_directory_path()/libraryTransactionName();struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{base};
        auto shared=base/"Libraries";fs::create_directories(shared);fs::copy("Libraries/Standard",shared/"Standard",fs::copy_options::recursive);
        auto global=loadLibrary(shared);auto plant=base/"A.hplant",other=base/"B.hplant",clone=base/"Moved"/"Copy.hplant";
        Plant p;Object o;o.id="Source";o.type="Constant";p.objects.push_back(o);saveProjectWithLibrary({},plant,serialize(p));
        check(projectLibraryPath(plant)!=projectLibraryPath(other),"Project library names isolated by complete plant filename");
        check(copyProjectTypes(plant,global,usedComponentTypes(p))==1,"Copy used component into local library");
        auto local=effectiveLibrary(shared,plant);auto& d=local.at("Constant");check(d.directory==projectLibraryPath(plant)/"Constant","Local component overrides shared definition for this project");
        auto metadata=componentMetadata(d);auto edited=d;edited.version="2.0";write(metadata,serializeDefinition(edited));write(d.directory/d.source,read(d.directory/d.source)+"\n// project-specific source\n");
        check(effectiveLibrary(shared,plant).at("Constant").version=="2.0"&&effectiveLibrary(shared,other).at("Constant").version==global.at("Constant").version,"Local edits isolated from other projects");
        check(copyProjectTypes(plant,global,{"Constant"})==0&&read(metadata).find("2.0")!=std::string::npos,"Repeated copy does not overwrite local edits");
        check(componentPublishTarget(shared,metadata,edited)==d.directory,"Project component publish targets its own directory");
        rejects([&]{componentPublishTarget(shared,metadata,edited,true);},"Project copy cannot overwrite shared component through global publish");
        auto fresh=edited;fresh.name="CustomType";check(componentPublishTarget(shared,{},fresh)==shared/"User"/fresh.name&&componentPublishTarget(shared,{},fresh,true)==shared/"Global"/fresh.name,"New user and global types have distinct persistent storage");
        saveProjectWithLibrary(plant,clone,serialize(p));check(fs::exists(clone)&&effectiveLibrary(shared,clone).at("Constant").version=="2.0","Save As clones local component definitions");
        auto copied=effectiveLibrary(shared,clone).at("Constant");check(read(copied.directory/copied.source)==read(d.directory/d.source),"Save As preserves editable source bytes");
        rejects([&]{saveProjectWithLibrary(plant,clone,serialize(p));},"Save As refuses an unrelated pre-existing sidecar");
        rejects([&]{copyProjectTypes(other,global,{"Constant","MissingType"});},"Invalid copy batch rejected");check(localLibrary(other).empty(),"Invalid batch leaves no installed components");
        fs::remove_all(shared/"Standard");check(plan(parsePlant(read(clone)),effectiveLibrary(shared,clone)).plant.objects.size()==1,"Project compiles structurally without installed source type");
    }
    {
        const auto attr=[](const std::string& n,const std::string& v){return "<ATTRIBUTE Name=\""+n+"\" Type=\"string\">"+v+"</ATTRIBUTE>";};
        const auto object=[](const std::string& t,const std::string& body){return "<OBJECT Type=\""+t+"\">"+body+"</OBJECT>";};
        const auto symbol=[&](const std::string& n,const std::string& at,const std::string& t){return object("HWSymbolSignal",attr("Symbol",n)+attr("Address",at)+attr("Datatype",t)+attr("Comment","Made-up &amp; harmless #1"));};
        const auto address=[&](const std::string& d,const std::string& at,const std::string& n){return object("HWAddress",attr("Direction",d)+attr("LogicalAddress",at)+attr("SubAddress","0")+attr("Length",n)+attr("LengthSize","BIT"));};
        const auto cpu=object("HWModule",attr("Name","CPU 315")+attr("SlotNumber","2")+attr("MLFB","6ES7 315-0")+object("HWSymbolTable",symbol("Start_Button","E   0.0","BOOL")+symbol("Lamp","A0.1","BOOL")+symbol("Level","PEW256","WORD")+symbol("Data","DB2","DB2")));
        const auto card=object("HWModule",attr("Name","4DI")+attr("SlotNumber","4")+address("IN","0","4")+object("HWChannel",attr("SimaticAddress","I0.0")+attr("DataType","BOOL"))+object("HWChannel",attr("SimaticAddress","I0.1")+attr("DataType","BOOL")));
        const std::string xml="\xEF\xBB\xBF<?xml version=\"1.0\"?><!DOCTYPE CONFIGURATION [<!ELEMENT CONFIGURATION (OBJECT*)>]><CONFIGURATION>"+attr("Tool","HWCNExport")+object("HWCONFIGURATION",attr("ProjectName","Demo")+object("HWStation",attr("Name","Station 1")+attr("Type","S7300")+object("HWDevice",attr("Name","UR")+cpu)+object("HWDevice",attr("Name","ET1")+card)))+"</CONFIGURATION>";
        const auto hw=importHardware(xml);
        check(hw.stations.size()==1&&hw.skippedSymbols==1&&hw.stations[0].cpu=="CPU 315","Hardware export gives the station and CPU, leaving blocks out of the signal table");
        const auto& io=hw.stations[0].signals;
        check(io.size()==4&&io[0].symbol=="Start_Button"&&io[0].device=="ET1"&&io[0].module=="4DI (slot 4)"&&io[1].symbol.empty()&&io[1].address=="I0.1"&&io[2].symbol=="Level"&&io[3].symbol=="Lamp"&&io[0].comment=="Made-up & harmless #1","Signals are placed on their modules, unnamed channels kept, inputs before outputs");
        Plant with;addStations(with,hw);addStations(with,hw);
        check(with.stations.size()==1&&parsePlant(serialize(with)).stations==with.stations,"Imported stations survive saving and re-importing replaces them");
        bool refused=false;try{importHardware("<CONFIGURATION><OBJECT></CONFIGURATION>");}catch(const Error&){refused=true;}
        check(refused,"Malformed hardware export is refused");
    }
    ui::EditorWorkspace editors;
    check(editors.active()==ui::EditorPage::charts&&editors.pages().size()==1,"Editor workspace begins with charts");
    editors.open(ui::EditorPage::portal);editors.open(ui::EditorPage::manager);editors.open(ui::EditorPage::coupling);editors.open(ui::EditorPage::manager);
    check(editors.active()==ui::EditorPage::manager&&editors.pages().size()==4,"Editor tabs preserve existing views and avoid duplicates");
    editors.close(ui::EditorPage::coupling);check(editors.active()==ui::EditorPage::manager&&!editors.contains(ui::EditorPage::coupling),"Closing background editor leaves active page intact");
    editors.close(ui::EditorPage::manager);check(editors.active()==ui::EditorPage::charts&&editors.contains(ui::EditorPage::portal),"Closing active editor returns to charts without losing other tabs");
    editors.close(ui::EditorPage::charts);check(!editors.contains(ui::EditorPage::charts)&&editors.active()==ui::EditorPage::portal,"Charts can be closed like any editor");editors.closeAll();check(editors.pages().empty()&&editors.active()==ui::EditorPage::none,"Close all leaves an empty work area");editors.open(ui::EditorPage::charts);check(editors.active()==ui::EditorPage::charts,"An editor reopens after close all");editors.reset();check(editors.pages().size()==1&&editors.active()==ui::EditorPage::charts,"New project clears editor tabs");
    {ui::ChartTabSet tabs;std::vector<std::string> names={"Main","A","B"};check(tabs.close(names,"A")=="B"&&tabs.visible(names)==std::vector<std::string>({"Main","B"}),"Closing chart selects adjacent tab without deleting project chart");tabs.open("A");check(tabs.visible(names)==names,"Navigation reopens closed chart");tabs.close(names,"B");tabs.close(names,"A");check(tabs.close(names,"Main")=="Main"&&tabs.visible(names).size()==1,"Last chart stays open");tabs.retain({"Main"});check(tabs.visible(names)==names,"Deleted chart closure state discarded");}
    auto low=ui::layout(1280,800,0,205,252,false,80),high=ui::layout(1280,800,0,205,252,false,240);check(low.properties.h==80&&high.properties.h==240&&low.work.h-high.work.h==160,"Adjustable property panel allocates exact workspace delta");
    check(ui::toolbarHeight(500,false)>ui::toolbarHeight(1920,false),"Toolbar reserves rows when width is constrained");
    // UI layout is portable, independent of Win32 and the active simulation.
    for(int w:{930,980,1280,1920,3840})for(int h:{610,710,850,1080,2160})for(bool dev:{false,true})for(int traceH:{105,190,500,9000}){
        auto l=ui::layout(w,h,traceH,205,252,dev);
        check(l.work.w>0&&l.work.h>0&&l.trace.h>=105,"Positive workspace layout");
        check(l.nav.x+l.nav.w<l.work.x&&l.work.x+l.work.w<l.task.x,"Separated workspace columns");
        check(l.work.y+l.work.h<=l.trace.y&&l.trace.y+l.trace.h==l.status.y,"Separated workspace rows");
        auto a=ui::chartRect(l.work,ui::View::split,true),b=ui::chartRect(l.work,ui::View::split,false);
        check(a.w>0&&b.w>0&&a.x+a.w<b.x&&b.x+b.w==l.work.x+l.work.w,"Split mode geometry");
        check(ui::chartRect(l.work,ui::View::offline,true).w==l.work.w,"Single chart full width");
    }
    for(int width:{500,640,768,900,954,955,1024,2560})for(int height:{360,440,650,1440})for(bool dev:{false,true}){
        auto l=ui::layout(width,height,900,320,350,dev);
        check(l.nav.y>=l.toolbar.h+l.mode.h&&l.work.w>0&&l.work.h>0,"Compact workspace leaves an editable center pane");
        check(l.trace.y+l.trace.h==l.status.y&&l.status.y+l.status.h==height,"Compact trace and status remain within window");
        check(l.task.x+l.task.w==width&&l.work.x+l.work.w<l.task.x,"Compact side panels stay inside client bounds");
    }
    check(ui::visible(ui::View::offline,true)&&!ui::visible(ui::View::offline,false)&&ui::visible(ui::View::online,false)&&!ui::visible(ui::View::online,true)&&ui::visible(ui::View::split,true)&&ui::visible(ui::View::split,false),"Workspace visibility");

    auto blank=parsePlant("medium 998.2 .001\nstep .01\n");auto p=plan(blank,{});check(p.nodeCount==0,"Empty topology");check(parsePlant(serialize(blank)).dt==.01,"Round trip");
    rejects([]{parsePlant("medium -1 .01\n");},"Invalid medium accepted");rejects([]{parsePlant("step 0\n");},"Invalid step accepted");rejects([]{parsePlant("object X Y -1 -1 0 0\nobject X Y -1 -1 1 1\n");},"Duplicate object accepted");
    // Metadata-only fixtures exercise port dimensions; no component implementation or library is created.
    auto d=parseDefinition("name MetadataFixture\nkind tank\nversion 1.0\nsource unused.hpp\ndim in 2 1 5\ndim out 1 0 5\nparam Capacity 10 1 100 0\nstate Level 0\n");Library lib{{d.name,d}};Object obj;obj.id="T";obj.type=d.name;check(ports(obj,d).size()==3,"Default dimension");obj.in=5;obj.out=2;check(ports(obj,d).size()==7,"Expanded dimension");Plant draft;draft.objects.push_back(obj);check(plan(draft,lib).nodeCount==1,"Node topology");obj.in=6;draft.objects[0]=obj;rejects([&]{plan(draft,lib);},"Invalid dimension accepted");
    // Metadata-only editing tests: no component implementation, no published library.
    auto round=parseDefinition(serializeDefinition(d));check(round.in.max==5&&round.params[0].def==10,"Component form round trip");
    draft.objects[0]=obj;draft.objects[0].in=2;draft.objects[0].out=1;auto before=draft;
    changeDimensions(draft,lib,"T",5,2);check(draft.objects[0].in==5&&before.objects[0].in==2,"Offline editing mutated previous revision");
    changeParameter(draft,lib,"T","Capacity",25);check(draft.objects[0].params.at("Capacity")==25,"Parameter edit");
    rejects([&]{changeParameter(draft,lib,"T","Capacity",101);},"Invalid override accepted");
    check(draft.objects[0].params.at("Capacity")==25,"Rejected parameter mutated draft");
    auto b=parseDefinition("name BranchMetadata\nkind branch\nversion 1.0\nsource unused.hpp\n");lib.emplace(b.name,b);Object branch;branch.id="B";branch.type=b.name;draft.objects.push_back(branch);
    Link wire{"T","I5","B","A"};editConnection(draft,lib,wire,false,false);
    rejects([&]{changeDimensions(draft,lib,"T",4,2);},"Connected port removed");check(draft.objects[0].in==5,"Rejected dimensions mutated draft");
    rejects([&]{editConnection(draft,lib,{"T","I4","B","A"},false,false);},"Occupied port accepted");
    editConnection(draft,lib,{"B","A","T","I5"},false,true);changeDimensions(draft,lib,"T",4,2);check(draft.links.empty()&&draft.objects[0].in==4,"Disconnect then shrink");
    auto sig=parseDefinition("name SignalMetadata\nkind signal\nversion 1.0\nsource unused.hpp\ninput In 0\noutput Out 0\n");lib.emplace(sig.name,sig);Object s1;s1.id="S1";s1.type=sig.name;auto s2=s1;s2.id="S2";draft.objects.push_back(s1);draft.objects.push_back(s2);editConnection(draft,lib,{"S1","Out","S2","In"},true,false);rejects([&]{editConnection(draft,lib,{"S2","Out","S2","In"},true,false);},"Second signal driver accepted");editConnection(draft,lib,{"S1","Out","S2","In"},true,true);check(draft.signals.empty(),"Signal disconnect");
    {Plant tags=draft;tags.couplingName="StationA";tags.couplingPort=1503;tags.plcTags={{"Command",{"S2","In",Direction::command,RegisterType::real32,0,input}},{"Feedback",{"S1","Out",Direction::feedback,RegisterType::real32,0,output}}};validatePlcTags(tags,lib);auto parsed=parsePlant(serialize(tags));check(parsed.couplingName=="StationA"&&parsed.couplingPort==1503&&parsed.plcTags.size()==2&&parsed.plcTags[0].mapping==tags.plcTags[0].mapping,"Offline tag project round trip");
    auto bad=tags;bad.plcTags[1].symbol="Command";rejects([&]{validatePlcTags(bad,lib);},"Duplicate symbolic name rejected");bad=tags;bad.plcTags.push_back({"Collision",{"S1","In",Direction::command,RegisterType::uint16,1,input}});rejects([&]{validatePlcTags(bad,lib);},"Overlapping REAL32 register rejected");bad=tags;bad.plcTags[0].mapping.address=65535;rejects([&]{validatePlcTags(bad,lib);},"Address overflow rejected");bad=tags;bad.signals.push_back({"S1","Out","S2","In"});rejects([&]{validatePlcTags(bad,lib);},"Offline tag/chart ownership conflict rejected");rejects([&]{editConnection(tags,lib,{"S1","Out","S2","In"},true,false);},"Chart editor rejects already-mapped PLC input");bad=tags;bad.plcTags[0].mapping.object="Missing";rejects([&]{validatePlcTags(bad,lib);},"Missing tag target rejected");bad=tags;bad.plcTags[0].mapping.role=output;rejects([&]{validatePlcTags(bad,lib);},"Wrong tag direction rejected");}

    {Plant tags;tags.plcTags={{"CommandOnly",{"-","-",Direction::command,RegisterType::int16,12,input}},{"FeedbackOnly",{"-","-",Direction::feedback,RegisterType::boolean,12,output}}};validatePlcTags(tags,lib);auto persisted=parsePlant(serialize(tags));check(persisted.plcTags.size()==2&&!tagBound(persisted.plcTags[0])&&persisted.plcTags[0].mapping.type==RegisterType::int16,"Declare typed PLC tags in empty project");auto csv=importTagCsv(exportTagCsv(persisted.plcTags));check(csv.size()==2&&csv[1].symbol=="FeedbackOnly"&&csv[1].mapping==persisted.plcTags[1].mapping,"Named tag CSV round trip including unassigned fields");check(importTagCsv("\xef\xbb\xbf"+exportTagCsv(tags.plcTags)).size()==2,"UTF-8 BOM tag import");rejects([&]{importTagCsv("Symbol,Direction,Type,Address,Object,Field,Role\nT,command,bool,-1,-,-,3\n");},"Negative CSV register rejected");rejects([&]{importTagCsv("Symbol,Direction,Type,Address,Object,Field,Role\nT,command,bogus,1,-,-,3\n");},"Unknown CSV type rejected");tags.objects={s1,s2};bindPlcTag(tags,lib,"CommandOnly","S2","In",input);check(tagBound(tags.plcTags[0]),"Assign declared tag to model input");auto old=serialize(tags);rejects([&]{bindPlcTag(tags,lib,"FeedbackOnly","S2","In",input);},"Wrong direction binding rejected");check(serialize(tags)==old,"Failed tag binding is atomic");bindPlcTag(tags,lib,"FeedbackOnly","S1","Out",output);check(tagBound(tags.plcTags[1]),"Assign declared tag to model output");check(registerValueValid(RegisterType::boolean,1)&&!registerValueValid(RegisterType::boolean,2)&&registerValueValid(RegisterType::int16,-32768)&&!registerValueValid(RegisterType::int16,32768),"Boolean and signed register bounds");}

    {Plant p;p.plcTags={{"DriveCmd",{"-","-",Direction::command,RegisterType::uint32,0,input},"CP1","PAD256"},{"Speed",{"-","-",Direction::command,RegisterType::real32,2,input},"CP1","PAW260",0,1500},{"DriveSts",{"-","-",Direction::feedback,RegisterType::uint32,0,output},"CP1","PED256"},{"Level",{"-","-",Direction::feedback,RegisterType::real32,2,output},"CP1","PEW260",0,100}};
        auto again=parsePlant(serialize(p));check(again.plcTags.size()==4&&again.plcTags[0].source=="PAD256"&&again.plcTags[1].station=="CP1"&&again.plcTags[1].high==1500,"PLC address binding round trip");
        std::vector<S7Binding> b;for(const auto& t:p.plcTags){PlcAddress a;check(parsePlcAddress(t.source,a),"Bound address parses");b.push_back({t.mapping,a,t.low,t.high,t.symbol});}
        Trace quiet(fs::temp_directory_path()/"hydrasim-s7-test"/"s7.log");CouplingBank bank(quiet);std::vector<BoundMapping> fields;unsigned n=0;for(const auto& x:b)fields.push_back({x.mapping,n++,-1e12,1e12,0,false,{}});bank.configure("r1",fields);
        std::vector<std::string> writes;const S7Transport plc=[&](const std::string& line)->std::string{if(line=="R Q 256 0 D")return "OK "+std::to_string(static_cast<std::int32_t>(0xF52F04E2u));if(line=="R Q 260 0 W")return "OK 13824";writes.push_back(line);return "OK";};
        const std::vector<std::pair<unsigned,double>> results{{2,double(0xF52F04E2u)},{3,50}};bank.publish(results,false,false);
        const auto refused=s7Cycle(b,plc,[&](const std::vector<std::uint8_t>& q){return bank.request(q);},[&]{return bank.status();});
        std::vector<std::pair<unsigned,double>> got;bank.take(got);
        check(refused==0&&got.size()==2&&got[0].second==double(0xF52F04E2u)&&got[1].second==750,"PLC command double word arrives bit exact; analog word is scaled");
        check(writes.size()==2&&writes[0]=="W I 256 0 D "+std::to_string(static_cast<std::int32_t>(0xF52F04E2u))&&writes[1]=="W I 260 0 W 13824","Status double word and analog value are written to PLC inputs");
        rejects([&]{s7Cycle(b,[](const std::string&)->std::string{return "ERR the simulated CPU is powered off";},[&](const std::vector<std::uint8_t>& q){return bank.request(q);},[&]{return bank.status();});},"PLC errors stop the exchange");
        {hydra_test::report.group("Coupling signal properties");
         S7Binding level=b[3];setScaling(level.signal,2);level.low=level.high=0;check(s7Encode(level,50)==13824&&s7Encode(level,-100)==-27648&&s7Encode(level,150)==32767,"Bipolar scaling, overflow saturates at 32767");
         setScaling(level.signal,4);check(s7Decode(level,2500)==250&&std::string(scalingType(4).name)=="PT x00 standard","Temperature scaling PT x00 standard (0.1 degC per raw unit)");
         setScaling(level.signal,3);level.signal.rawLow=4000;level.signal.rawHigh=20000;level.signal.physLow=0;level.signal.physHigh=10;check(s7Encode(level,5)==12000,"User-defined raw range");
         level.signal.limit=true;level.signal.limitLow=2;level.signal.limitHigh=8;check(s7Encode(level,9)==s7Encode(level,8)&&s7Decode(level,4000)==2,"Limits apply towards the PLC and towards the simulation");
         S7Binding speed=b[1];speed.signal.fixed=true;speed.signal.fixValue=321;check(s7Decode(speed,0)==321,"A fixed PLC output gives the simulation the fixed value");
         Plant q;q.stations.push_back({"CP1","S7-1500","CPU","","","","",""});q.stations[0].signals.push_back({"%IW300","WORD","Spare","","","",true,1234,false,0,0});q.stations[0].signals.push_back({"%IW302","WORD","Forced","","","",false,0,true,77,1,0,100,0,27648});
         auto again=parsePlant(serialize(q));check(again.stations[0].signals==q.stations[0].signals,"Signal properties survive save and load");
         auto unbound=s7Bindings(again,"CP1");check(unbound.size()==2&&!unbound[0].bound,"Unbound input signals with a default or a fixed value take part in the coupling");
         std::vector<std::string> lines;const S7Transport rec=[&](const std::string& line)->std::string{lines.push_back(line);return "OK";};s7Preassign(unbound,rec);
         check(lines.size()==1&&lines[0]=="W I 300 0 W 1234","The default is written once when the coupling starts");lines.clear();
         (void)s7Cycle(unbound,rec,[&](const std::vector<std::uint8_t>& x){return bank.request(x);},[&]{return bank.status();});check(lines.size()==1&&lines[0]=="W I 302 0 W "+std::to_string(std::lround(77/100.0*27648)),"A fixed input is written every cycle");
         {auto st=again.stations[0];st.signals[0].unit="bar";setScaling(st.signals[1],2);st.signals[1].limit=true;st.signals[1].limitLow=-50;st.signals[1].limitHigh=50;auto table=exportSignalTable(st,"PLCSIM/CP1");
          auto blank=q.stations[0];for(auto& g:blank.signals){PlcSignal plain{g.address,g.type,g.symbol,g.device,g.module,g.comment};g=plain;}
          check(table.rfind("#Signal properties;",0)==0&&table.find("Spare\tIW\t300\tWORD")!=std::string::npos,"Signal table export in the SIMIT format");
          check(importSignalTable(blank,table)==2&&blank.signals[0].unit=="bar"&&blank.signals[0].hasDefault&&blank.signals[0].defaultValue==1234&&blank.signals[1].scaling==2&&blank.signals[1].limit&&blank.signals[1].limitLow==-50,"Signal table import restores default, scaling and limits");}
         hydra_test::report.group("Core");}}
    {Plant p=draft;p.plcTags={{"Command",{"S2","In",Direction::command,RegisterType::real32,0,input}},{"Feedback",{"S1","Out",Direction::feedback,RegisterType::real32,0,output}}};
     auto original=serialize(p);unbindEngineeringTag(p,lib,"Command");check(!tagBound(p.plcTags[0])&&p.plcTags[0].mapping.address==0&&p.plcTags[0].symbol=="Command","Unbind preserves PLC declaration and address");
     auto before=serialize(p);rejects([&]{unbindEngineeringTag(p,lib,"Missing");},"Unknown tag unbind rejected");check(serialize(p)==before,"Failed unbind atomic");
     editConnection(p,lib,{"S1","Out","S2","In"},true,false);auto impact=removalImpact(p,"S1");check(impact.signals==1&&impact.tags==1&&impact.physical==0,"Object deletion impact includes wire and tag");
     auto wired=serialize(p);EditHistory history;history.reset(wired);removeEngineeringObject(p,lib,"S1");history.record(serialize(p));check(p.signals.empty()&&p.plcTags.size()==2&&!tagBound(p.plcTags[1])&&p.objects.size()==draft.objects.size()-1,"Delete removes wires, retains unassigned feedback tag");
     auto restored=parsePlant(history.undo());check(serialize(restored)==wired&&tagBound(restored.plcTags[1]),"One undo restores object, wire, and tag assignment");check(parsePlant(history.redo()).objects.size()==p.objects.size(),"Redo restores deletion");
     auto deleted=serialize(p);rejects([&]{removeEngineeringObject(p,lib,"S1");},"Deleting missing object rejected");check(serialize(p)==deleted,"Failed removal atomic");
     auto q=parsePlant(original);editConnection(q,lib,{"T","I1","B","A"},false,false);check(removalImpact(q,"B").physical==1,"Physical incident count");removeEngineeringObject(q,lib,"B");check(q.links.empty()&&q.plcTags.size()==2,"Delete removes physical incident wires only");}
    {Plant p=draft;addChart(p,"Area/Feed");addChart(p,"Area/Feed/Child");addChart(p,"Area/Other");moveToChart(p,"S1","Area/Feed");moveToChart(p,"S2","Area/Feed/Child");
     connectChartPins(p,lib,{"S1","Out",PinRole::output},{"S2","In",PinRole::input});
     editConnection(p,lib,{"T","I1","B","A"},false,false);
     p.plcTags={{"Feedback",{"S1","Out",Direction::feedback,RegisterType::real32,0,output}}};
     auto original=serialize(p);EditHistory history;history.reset(original);
     renameEngineeringObject(p,lib,"S1","FeedSource");renameEngineeringObject(p,lib,"B","BranchNew");
     check(p.signals[0].a=="FeedSource"&&p.links[0].b=="BranchNew"&&p.plcTags[0].mapping.object=="FeedSource"&&p.plcTags[0].symbol=="Feedback","Rename rewrites signal, physical and PLC references");
     auto valid=serialize(p);rejects([&]{renameEngineeringObject(p,lib,"FeedSource","S2");},"Duplicate object rename rejected");rejects([&]{renameEngineeringObject(p,lib,"FeedSource","Name # comment");},"Unsafe object name rejected");check(serialize(p)==valid,"Failed rename leaves draft intact");
     renameEngineeringChart(p,"Area/Feed","Unit/Feed");check(p.objects[2].chart=="Unit/Feed"&&p.objects[3].chart=="Unit/Feed/Child","Chart subtree rename updates placements");
     valid=serialize(p);rejects([&]{renameEngineeringChart(p,"Unit/Feed","Area/Other");},"Chart collision rejected");rejects([&]{renameEngineeringChart(p,"Unit/Feed","Unit/Feed/Child/Deep");},"Recursive chart move rejected");rejects([&]{renameEngineeringChart(p,"Main","Elsewhere");},"Main rename rejected");rejects([&]{addChart(p,"Name # ignored");},"Chart path rejects comment injection");check(serialize(p)==valid,"Failed chart edits preserve draft");
     check(serialize(parsePlant(valid))==valid,"Rename project round trip");history.record(valid);check(history.undo()==original&&history.redo()==valid,"Rename transactions can be undone and redone");
     check(chartPinExists(p,lib,{"FeedSource","Out",PinRole::output})&&!chartPinExists(p,lib,{"S1","Out",PinRole::output})&&!chartPinExists(p,lib,{"FeedSource","Out",PinRole::input}),"Stale or wrong-role source pin rejected");
     auto prior=serialize(p);rejects([&]{connectChartPins(p,lib,{"S1","Out",PinRole::output},{"S2","In",PinRole::input});},"Stale wire cannot commit");check(serialize(p)==prior,"Stale wire preserves model");}
    {ChartViewCache cache;Viewport first;first.zoomAt(100,50,2);Viewport second;second.x=200;cache.remember("Main",first);cache.remember("Area/Test",second);check(cache.recall("Main")->zoom==2&&cache.recall("Area/Test")->x==200&&!cache.recall("Unknown"),"Per-chart zoom and pan isolation");cache.retain({"Main"});check(cache.recall("Main").has_value()&&!cache.recall("Area/Test"),"Removed chart view discarded");cache.clear();check(!cache.recall("Main"),"New document clears cached chart views");}
    check(hitChartRoute({50,20},{10,20},{90,60},true,true),"Local horizontal route hit");
    check(hitChartRoute({50,45},{10,20},{90,60},true,true),"Local vertical route hit");
    check(!hitChartRoute({30,45},{10,20},{90,60},true,true),"Empty area is not a wire hit");
    check(hitChartRoute({35,20},{10,20},{90,60},true,false),"Visible outgoing cross-chart stub hit");
    check(hitChartRoute({65,60},{10,20},{90,60},false,true),"Visible incoming cross-chart stub hit");
    check(!hitChartRoute({35,20},{10,20},{90,60},false,true)&&!hitChartRoute({35,20},{10,20},{90,60},false,false),"Hidden routes not selectable");
    check(pinHit(9,0)==81&&!pinHit(10,9),"Nine-DIP pin tolerance");
    check(!pinHit(-39,0),"Pins carry no label, so only the terminal is clickable");
    ChartPin from{"S1","Out",PinRole::output},to{"S2","In",PinRole::input};
    for(bool reverse:{false,true}){
        connectChartPins(draft,lib,reverse?to:from,reverse?from:to);
        check(draft.signals.size()==1&&draft.signals[0].a=="S1"&&draft.signals[0].pb=="In","Canvas gesture resolves driver in both directions");
        auto textBefore=serialize(draft);
        rejects([&]{connectChartPins(draft,lib,to,from);},"Pin gesture rejects occupied input");
        rejects([&]{connectChartPins(draft,lib,from,ChartPin{"S2","Out",PinRole::output});},"Pin gesture rejects two outputs");
        rejects([&]{connectChartPins(draft,lib,to,ChartPin{"T","I1",PinRole::physical});},"Pin gesture rejects mixed connection");
        check(serialize(draft)==textBefore,"Invalid pin gestures preserve document");
        editConnection(draft,lib,{"S1","Out","S2","In"},true,true);
    }
    connectChartPins(draft,lib,{"B","A",PinRole::physical},{"T","I1",PinRole::physical});check(draft.links.size()==1,"Canvas physical ports create a link");editConnection(draft,lib,{"B","A","T","I1"},false,true);
    std::istringstream csv("# Source.Y\r\ntime_s,value\r\n0,42\r\n0.1,-3.125\r\n");auto series=monitor::readSeries(csv);
    check(series.title=="Source.Y"&&series.samples.size()==2&&series.samples.back().value==-3.125,"Trace monitor reads live metadata and signed CSV samples");
    for(auto invalid:{"t,x\n0,1\n","time_s,value\n0;1\n","time_s,value\n0,1oops\n"}){bool rejected=false;try{std::istringstream input(invalid);monitor::readSeries(input);}catch(const std::runtime_error&){rejected=true;}check(rejected,"Trace monitor rejects malformed CSV");}
    auto full=ui::layout(1280,800,0,180,250,false);check(full.trace.h==0&&full.task.y+full.task.h==full.status.y-5,"Separate trace window releases full workstation height");
    // Declarative graphics tests use metadata only; no component source or library is created.
    auto graphic=d;graphic.params[0].online=true;
    VisualShape primitive;primitive.caption="Value #1 \"quoted\"";primitive.property="height";primitive.field="state.Level";primitive.low=0;primitive.high=100;
    graphic.visuals.push_back(primitive);graphic.anchors.push_back({"I*",0,10,90});graphic.anchors.push_back({"I2",10,33,33});
    VisualShape control;control.view="window";control.kind="control";control.property="text";control.field="param.Capacity";control.caption="Set";graphic.visuals.push_back(control);
    auto vround=parseDefinition(serializeDefinition(graphic));check(vround.visuals.size()==2&&vround.visuals[0].caption==primitive.caption,"Visual round trip");
    auto at=visualAnchor(vround,"I5",5,1);check(at&&at->y==90,"Dynamic anchor expansion");at=visualAnchor(vround,"I2",5,1);check(at&&at->x==10&&at->y==33,"Exact anchor override");at=visualAnchor(vround,"I1",1,1);check(at&&at->y==50,"Single port centered");check(!visualAnchor(vround,"I6",5,1),"Out of range anchor");
    auto resolved=resolveVisual(primitive,[](const std::string&){return std::optional<double>(25);});check(resolved.visible&&resolved.shape.h==20&&resolved.shape.y==70,"Height binding");
    primitive.property="color";resolved=resolveVisual(primitive,[](const std::string&){return std::optional<double>(100);});check(resolved.shape.color==primitive.alternate,"Color binding");
    primitive.property="visible";resolved=resolveVisual(primitive,[](const std::string&){return std::optional<double>(0);});check(!resolved.visible,"Visibility binding");
    primitive.property="text";resolved=resolveVisual(primitive,[](const std::string&){return std::optional<double>{};});check(resolved.shape.caption.find("--")!=std::string::npos,"Missing value label");
    auto invalid=graphic;invalid.params[0].online=false;rejects([&]{validateVisuals(invalid);},"Readonly control accepted");invalid=graphic;invalid.visuals[0].field="state.Missing";rejects([&]{validateVisuals(invalid);},"Unknown binding accepted");invalid=graphic;invalid.visuals[0].w=100;rejects([&]{validateVisuals(invalid);},"Invalid geometry accepted");invalid=graphic;invalid.anchors.push_back(invalid.anchors[0]);rejects([&]{validateVisuals(invalid);},"Duplicate anchor accepted");
    {VisualShape pen;pen.kind="path";pen.filled=false;pen.stroke=0x112233;pen.strokeWidth=3;fitShape(pen,ellipsePath(10,20,40,30));
     Definition art=graphic;art.visuals={pen};auto back=parseDefinition(serializeDefinition(art));
     check(back.visuals.size()==1&&back.visuals[0].path==pen.path&&!back.visuals[0].filled&&back.visuals[0].stroke==0x112233&&back.visuals[0].strokeWidth==3,"Path style round trip");
     check(pen.x==10&&pen.y==20&&pen.w==40&&pen.h==30&&toArtboard(pen).nodes.size()==4,"Path fitted to its box");
     check(shapeContains(pen,{30,20},1)&&!shapeContains(pen,{30,35},1),"Unfilled path picks outline only");pen.filled=true;check(shapeContains(pen,{30,35},1),"Filled path picks interior");
     for(auto& shape:{rectanglePath(0,0,100,100),roundedPath(0,0,100,100),polygonPath(0,0,100,100,6),polygonPath(0,0,100,100,5,.45)}){VisualShape s;fitShape(s,shape);check(formatPath(parsePath(s.path))==s.path,"Generated path is stable");}
     rejects([]{parsePath("L 1 1");},"Path without M accepted");rejects([]{parsePath("M 0 0 L 101 0");},"Path outside artboard accepted");rejects([]{parsePath("M 0 0 L 1 1 M 2 2");},"Second subpath accepted");
     auto bad=art;bad.visuals[0].path.clear();rejects([&]{validateVisuals(bad);},"Empty path accepted");
     auto in=pinTriangle({0,30},0,0,100,60,true,8),out=pinTriangle({100,30},0,0,100,60,false,8),top=pinTriangle({50,0},0,0,100,60,true,8);
     check(in[0].x==4&&out[0].x==104&&top[0].y==4,"Inputs point inward and outputs outward");
     Plant wired;wired.signals.push_back({"a","Y","b","X"});check(pinConnected(wired,"a","Y",PinRole::output)&&pinConnected(wired,"b","X",PinRole::input)&&!pinConnected(wired,"b","X",PinRole::output)&&!pinConnected(wired,"a","Y",PinRole::physical),"Connector filled state");}
    {VisualShape box;box.name="Body";box.group="Group 1";box.rotation=45;box.radius[0]=20;box.radius[2]=10;box.hidden=true;VisualShape hex=box;hex.kind="polygon";hex.sides=8;hex.inner=.5;
     Definition art=graphic;art.visuals={box,hex};art.width=60;art.height=40;art.pitch=12;art.anchors={{"I*",0,10,90,20}};auto back=parseDefinition(serializeDefinition(art));
     check(back.visuals[0].name=="Body"&&back.visuals[0].group=="Group 1"&&back.visuals[0].rotation==45&&back.visuals[0].radius[2]==10&&back.visuals[0].hidden&&back.visuals[1].sides==8&&back.visuals[1].inner==.5,"Layer properties round trip");
     check(back.width==60&&back.pitch==12&&back.anchors[0].endX==20,"Component size and connector line round trip");
     auto last=visualAnchor(back,"I5",5,1);check(last&&last->x==20&&last->y==90,"Pins spread along a slanted line");
     double w=0,h=0;check(componentSize(back,8,1,w,h)&&w==60&&h==108,"Height grows with connector count");
     check(!resolveVisual(box,[](const std::string&){return std::optional<double>{};}).visible,"Hidden layer is not drawn");
     VisualShape bar;bar.x=10;bar.y=45;bar.w=80;bar.h=10;check(!shapeContains(bar,{50,20},1),"Unrotated bar");bar.rotation=90;check(shapeContains(bar,{50,20},1),"Rotated hit test");}
    {auto plant=parsePlant("step .1\nobject A Constant 0 0 0 0\nobject B ADD 0 0 200 0\nsignal A Y B X1\nroute signal A Y B X1 2 50 60 70 80\n");check(plant.signals[0].bends.size()==2&&parsePlant(serialize(plant)).signals[0].bends[1].y==80,"Wire bend points round trip");
     rejects([]{parsePlant("step .1\nroute signal A Y B X1 1 0 0\n");},"Route without connection accepted");
     const auto r=routeThrough({0,0},{{50,60}},{100,100});check(r.size()==5&&hitChartRoute({50,30},{0,0},{100,100},true,true,{{50,60}}),"Routed wire is selectable");}
    auto frozen=graphic;graphic.visuals.clear();check(frozen.visuals.size()==2,"Visual metadata revision isolation");
    // Workspace tests use only metadata; no equipment component is created.
    auto second=draft.objects[0];second.id="T2";draft.objects.push_back(second);editConnection(draft,lib,{"T","O1","B","A"},false,false);editConnection(draft,lib,{"B","B","T2","I1"},false,false);auto deployed=draft;addChart(draft,"Area/Transfer");addChart(draft,"Area/Empty");moveToChart(draft,"T","Area/Transfer");auto chartRound=parsePlant(serialize(draft));check(chartRound.charts.size()==3&&chartRound.objects[0].chart=="Area/Transfer","Chart round trip");check(deployed.charts.size()==1&&deployed.objects[0].chart=="Main","Offline chart edit mutated deployed copy");check(plan(chartRound,lib).nodeCount==plan(deployed,lib).nodeCount,"Chart partition changed physical topology");check(generate(plan(chartRound,lib),lib)==generate(plan(deployed,lib),lib),"Chart-only change altered generated machine-code source");
    rejects([&]{addChart(draft,"Area//Bad");},"Invalid chart path accepted");rejects([&]{removeChart(draft,"Area/Transfer");},"Nonempty chart removed");removeChart(draft,"Area/Empty");rejects([&]{moveToChart(draft,"T","Missing");},"Missing chart accepted");
    EditHistory hist;hist.reset(serialize(deployed));hist.record(serialize(draft));check(hist.canUndo()&&!hist.canRedo(),"History initial");auto undo=parsePlant(hist.undo());check(undo.charts.size()==1&&hist.canRedo(),"History undo");check(parsePlant(hist.redo()).objects[0].chart=="Area/Transfer","History redo");hist.undo();hist.record(serialize(blank));check(!hist.canRedo(),"Redo branch not cleared");
    Viewport view;auto wx=view.worldX(150),wy=view.worldY(80);view.zoomAt(150,80,2);check(std::abs(view.worldX(150)-wx)<1e-12&&std::abs(view.worldY(80)-wy)<1e-12,"Zoom anchor");check(snapCoordinate(13,true)==10&&snapCoordinate(-16,true)==-20&&snapCoordinate(13,false)==13,"Grid snapping");
    std::array<bool,3> fixed{true,false,true};std::array<double,3> pressure{100,0,0};std::array<Edge,2> edges{{{0,1,{2,0}},{1,2,{2,0}}}};std::array<double,2> flow{};check(solve(fixed,pressure,edges,flow),"Linear solve");check(std::abs(pressure[1]-50)<1e-8&&std::abs(flow[0]-flow[1])<1e-8,"Mass balance");fixed={false,false,false};check(!solve(fixed,pressure,edges,flow),"Singular system accepted");
    // Numerical kernels only: no user component behaviour or published components.
    {NetworkWorkspace<3,2> w;std::array<bool,3> f{true,false,true};std::array<double,3> pressure0{1000,0,0};std::array<Edge,2> e{{{0,1,{.1,0,3}},{1,2,{.2,0,7}}}};std::array<double,2> q{};
    auto report=solveNetwork(f,pressure0,e,q,w);check(report.status==SolveStatus::success&&report.iterations>0,"Nonlinear solve");check(std::abs(q[0]-q[1])<1e-7,"Nonlinear mass balance");check(std::abs(10*q[0]*std::abs(q[0])+15*q[0]-1000)<1e-5,"Nonlinear pressure balance");
    report=solveNetwork(f,pressure0,e,q,w);check(report.status==SolveStatus::success&&report.iterations==0,"Warm start");
    pressure0[0]=0;pressure0[2]=1000;report=solveNetwork(f,pressure0,e,q,w);check(report.status==SolveStatus::success&&q[0]<0&&std::abs(q[0]-q[1])<1e-7,"Reverse flow");
    e[0].law.conductance=0;report=solveNetwork(f,pressure0,e,q,w);check(report.status==SolveStatus::success&&q[0]==0&&std::abs(q[1])<1e-9,"Closed branch");
    e[1].law.conductance=0;auto previousP=pressure0;auto previousQ=q;report=solveNetwork(f,pressure0,e,q,w);check(report.status==SolveStatus::unanchored&&pressure0==previousP&&q==previousQ,"Floating island rejection is transactional");
    e[0].law={.1,0,-1};report=solveNetwork(f,pressure0,e,q,w);check(report.status==SolveStatus::invalid,"Negative resistance rejection");
    e[0].law={.1,0,3};e[1].law={.2,0,7};pressure0={1000,0,0};previousP=pressure0;previousQ=q;report=solveNetwork(f,pressure0,e,q,w,{1,1e-14,0});check(report.status==SolveStatus::iterationLimit&&pressure0==previousP&&q==previousQ,"Iteration limit rollback");
    double flowValue=0,slope=0;check(evaluateBranch({2,3,4},-10,flowValue,slope)&&flowValue<0&&slope>0,"Branch head and sign");}
    {RateClock c;double effective=0;check(!c.due(3,.01,effective)&&effective==0,"Rate tick one");check(c.due(3,0,effective)&&effective==0&&c.ticks==1,"Refresh preserves phase");check(!c.due(3,.01,effective),"Rate tick two");check(c.due(3,.01,effective)&&std::abs(effective-.03)<1e-12&&c.ticks==0,"Rate accumulated step");}
    {auto configured=parsePlant("medium 1000 .001\nmedium_details Water 300 4200 .6\nsolver 25 1e-9 1e-7\nstep .01\n");auto roundtrip=parsePlant(serialize(configured));check(roundtrip.mediumName=="Water"&&roundtrip.temperature==300&&roundtrip.solverIterations==25,"Media/solver settings roundtrip");rejects([]{parsePlant("medium_details Water -1 4200 .6\n");},"Invalid temperature accepted");rejects([]{parsePlant("solver 0 1e-9 1e-7\n");},"Invalid solver limit accepted");
    auto timed=sig;timed.rate=3;auto rateRound=parseDefinition(serializeDefinition(timed));check(rateRound.rate==3,"Rate metadata roundtrip");auto l=lib;l[timed.name]=timed;Object o=s1;o.rate=5;configured.objects={o};auto roundRate=parsePlant(serialize(configured));check(roundRate.objects[0].rate==5,"Instance rate roundtrip");auto generated=generate(plan(roundRate,l),l);check(generated.find(".due(5,dt,effective)")!=std::string::npos&&generated.find("ctx.temperature=300.0")!=std::string::npos,"Specialized code generation");configured.objects[0].rate=0;check(generate(plan(configured,l),l).find(".due(3,dt,effective)")!=std::string::npos,"Library default rate");}
    {auto folder=fs::temp_directory_path()/"HydraSIM-component-save-test";fs::create_directories(folder);auto first=folder/"A.hcomp";write(first,serializeDefinition(sig));write(folder/sig.source,"original source");validateComponentSave(first,sig);rejects([&]{validateComponentSave(folder/"B.hcomp",sig);},"Save As cannot overwrite another component's behaviour file");check(read(folder/sig.source)=="original source","Rejected Save As leaves original source intact");auto copy=sig;copy.source="Unique.hpp";validateComponentSave(folder/"B.hcomp",copy);validateComponentSave(folder/"new"/"B.hcomp",sig);fs::remove_all(folder);}
    {Plant p=draft;p.plcTags={{"CapacityCommand",{"T","Capacity",Direction::command,RegisterType::uint16,0,parameter}}};p.objects.front().params["Capacity"]=25;auto typedLibrary=lib;typedLibrary.at(d.name).params[0].online=true;validatePlcTags(p,typedLibrary);auto before=serialize(p);rejects([&]{changeParameter(p,typedLibrary,"T","Capacity",25.5);},"Offline mapped parameter rejects unrepresentable fractional default");check(serialize(p)==before,"Rejected default leaves model unchanged");changeParameter(p,typedLibrary,"T","Capacity",26);check(p.objects.front().params.at("Capacity")==26,"Representable mapped default accepted");}
    auto tmp=fs::temp_directory_path()/"HydraSIM-core-test";fs::create_directories(tmp);{Trace t(tmp/"trace.log");auto rev=t.revision();t.log(Severity::error,"Test","diagnostic\nline two");check(t.revision()>rev,"Trace revision");check(t.snapshot().size()==1,"Trace missing");rev=t.revision();t.clear();check(t.revision()>rev&&t.snapshot().empty(),"Trace clear");check(read(t.path()).find("diagnostic\\nline two")!=std::string::npos,"Persistent trace missing");}fs::remove_all(tmp);
    {auto choices=parseDefinition("name ChoiceFixture\nkind signal\nversion 1.0\nsource unused.hpp\nparam Mode 0 0 1 1\nchoices Mode Manual Automatic\nparam Pressure 100 0 200 1\nunit param Pressure \"Pa\"\ndescription \"Editable fixture\"\n");auto roundtrip=parseDefinition(serializeDefinition(choices));check(roundtrip.description=="Editable fixture"&&roundtrip.params[1].unit=="Pa","Editable documentation roundtrip");check(validParameter(roundtrip.params[0],1)&&!validParameter(roundtrip.params[0],.5),"Enum integer validation");VisualShape s;s.property="text";s.field="param.Mode";s.caption="Mode:";check(resolveVisual(s,[](const std::string&){return std::optional<double>{1};},&roundtrip).shape.caption=="Mode: Automatic","Visual enum label");}
    { // Thermal mixing and reverse flow independently of the component library.
        NetworkWorkspace<4,3> w;std::array<bool,4> fixed{true,true,false,true};
        std::array<double,4> t{340,280,300,290};std::array<Edge,3> e{{{0,2,{1,0}},{2,1,{1,0}},{2,3,{1,0}}}};
        std::array<double,3> q{2,-1,3},delivered{};std::array<ThermalLaw,3> law{{{1,5},{1,0},{.5,160}}};
        check(transportHeat(fixed,t,e,q,law,delivered,w),"Thermal directed mixing");
        check(std::abs(t[2]-(2*345.+280)/3)<1e-10&&std::abs(delivered[2]-(.5*t[2]+160))<1e-10,"Thermal mixed temperature and heat exchange");
        q.fill(0);auto saved=t;check(transportHeat(fixed,t,e,q,law,delivered,w)&&t==saved,"Stagnant node retains temperature");
        q={2,-1,3};law[0]={1,-1000};check(!transportHeat(fixed,t,e,q,law,delivered,w)&&t==saved,"Invalid delivered temperature rejected without commit");
        law[0]={1,0};fixed.fill(false);check(!transportHeat(fixed,t,e,q,law,delivered,w),"Thermally floating flow rejected");
    }
    {auto split=d;split.separatePorts=true;auto r=parseDefinition(serializeDefinition(split));check(r.separatePorts,"Port model metadata roundtrip");auto l=lib;l[d.name]=r;Plant x;x.objects.push_back(Object{});x.objects[0].id="V";x.objects[0].type=d.name;check(plan(x,l).nodeCount==3,"Independent tank nozzle topology");}
    {auto lib=loadLibrary("Libraries");auto source=parsePlant(read("Examples/Signals.hplant"));auto t=exportChartTemplate(source,lib,"Main");check(t.omittedLinks==0,"Full template links");auto copy=instantiateChartTemplate(source,lib,t.text,"Area/Copy","Copy");check(copy.objects.size()==source.objects.size()*2&&copy.signals.size()==source.signals.size()*2&&copy.dt==source.dt,"Template copy and plant settings");check(copy.objects[source.objects.size()].id=="Copy_SourceA"&&copy.objects[source.objects.size()].chart=="Area/Copy","Prefixed template IDs");check(plan(copy,lib).plant.objects.size()==copy.objects.size(),"Template compiles structurally");rejects([&]{instantiateChartTemplate(copy,lib,t.text,"Area/Copy","Other");},"Duplicate chart accepted");rejects([&]{instantiateChartTemplate(copy,lib,t.text,"Area/Other","Copy");},"Duplicate ID accepted");auto old=lib;old.at("Constant").version="99.0";rejects([&]{instantiateChartTemplate(source,old,t.text,"Area/Other","Other");},"Version mismatch accepted");addChart(source,"Other");moveToChart(source,"SourceA","Other");auto partial=exportChartTemplate(source,lib,"Main");check(partial.omittedLinks==2,"External links counted");}
    {hydra_test::report.group("Time slices and operating modes");auto shipped=loadLibrary("Libraries");
        auto p=parsePlant("step .05\ntimeslices 50 100 200 500 1000 2000 5000 10000\nopmode synchronous\nmultistep 25\nbacktrack 1 30 50\nobject A Constant -1 -1 0 0\nobject B Constant -1 -1 0 0\nslice A 2 C\nslice B 4\n");
        auto again=parsePlant(serialize(p));check(again.mode=="synchronous"&&again.multiStep==25&&again.backtracking&&again.backtrackMax==50&&again.objects[0].slice==2&&again.objects[0].subSlice=='C',"Times & operating modes survive save and load");
        auto planned=plan(p,shipped);check(planned.plant.objects[0].rate==2&&planned.plant.objects[1].rate==10,"Time slices become whole multiples of the base cycle");
        p.slices[1]=.075;rejects([&]{(void)plan(p,shipped);},"A time slice that is no multiple of the base cycle is rejected");
        rejects([&]{(void)parsePlant("timeslices 50 100\n");},"All eight time slices are required");
        rejects([&]{(void)parsePlant("backtrack 1 10 50\n");},"Backtracking interval of at least 30 s");hydra_test::report.group("Core");}
    {hydra_test::report.group("Chart palettes");palette_test::modelTests(loadLibrary("Libraries"));}
    {hydra_test::report.group("Independent PLC connectors");auto shipped=loadLibrary("Libraries");
        auto source=parsePlant("object Sum ADD -1 -1 300 100\nplctag Cmd command int16 0 Sum X1 3\nplctag Enable command bool 1 - - 3\nplctag Result feedback int16 0 Sum Y 4\n");
        auto initial=serialize(source);addChart(source,"Process");auto command=placePlcConnector(source,shipped,"Cmd","Main",40,60);
        check(source.signals.size()==1&&source.signals[0].a==command&&source.signals[0].b=="Sum"&&source.signals[0].pb=="X1","Convert direct command to ordinary wire");
        auto second=placePlcConnector(source,shipped,"Enable","Main",40,120);connectChartPins(source,shipped,{second,"Y",PinRole::output},{"Sum","X2",PinRole::input});
        auto result=placePlcConnector(source,shipped,"Result","Process",400,80);check(source.signals.size()==3&&source.signals.back().a=="Sum"&&source.signals.back().b==result,"Convert feedback to cross-chart wire");
        check(source.plcTags[0].mapping.address==0&&source.plcTags[0].mapping.type==RegisterType::int16&&source.plcTags[0].mapping.object==command,"Conversion preserves register identity");
        auto saved=serialize(source);auto restored=parsePlant(saved);check(serialize(restored)==saved&&plan(restored,shipped).order.size()==4,"Connector positions, mappings and wires persist and compile");
        check(!chartPinExists(source,shipped,{command,"Value",PinRole::input})&&!chartPinExists(source,shipped,{result,"Value",PinRole::output}),"Hide coupling-facing terminals from mouse wiring");
        rejects([&]{placePlcConnector(source,shipped,"Cmd","Main",10,10);},"Duplicate connector rejected");
        rejects([&]{placePlcConnector(source,shipped,"Cmd","NotAChart",10,10);},"Unknown chart rejected");
        rejects([&]{editConnection(source,shipped,{"Sum","Y",command,"Value"},true,false);},"Reject wiring to reserved command input");
        rejects([&]{editConnection(source,shipped,{result,"Value","Sum","X1"},true,false);},"Reject wiring from reserved feedback output");
        auto invalid=source;invalid.signals.push_back({"Sum","Y",command,"Value"});rejects([&]{plan(invalid,shipped);},"Raw project cannot bypass reserved terminal validation");
        rejects([&]{bindPlcTag(source,shipped,"Result",command,"Y",output);},"Reject mapping to chart-facing terminal");check(serialize(source)==saved,"Rejected edits leave entire plant intact");
        renameEngineeringObject(source,shipped,command,"RenamedConnector");check(source.plcTags[0].mapping.object=="RenamedConnector"&&source.signals[0].a=="RenamedConnector","Connector rename updates tag and wire");
        removeEngineeringObject(source,shipped,"RenamedConnector");check(!tagBound(source.plcTags[0])&&source.signals.size()==2,"Delete connector preserves unassigned tag and removes wire");
        unbindEngineeringTag(source,shipped,"Result");rejects([&]{plan(source,shipped);},"Unassigned connector blocks compilation");
        bindPlcTag(source,shipped,"Result",result,"Value",output);check(plan(source,shipped).plant.objects.size()==3,"Reassign unbound connector restores consistency");
        EditHistory history;history.reset(initial);history.record(saved);check(history.undo()==initial&&history.redo()==saved,"Undo and redo restore complete connector transaction");
        auto parameterMap=parsePlant("object Source Constant -1 -1 10 10\nplctag Param command real32 0 Source Value 1\n");auto original=serialize(parameterMap);rejects([&]{placePlcConnector(parameterMap,shipped,"Param","Main",10,10);},"Do not convert parameter mappings to signal wires");check(serialize(parameterMap)==original,"Parameter mapping remains intact");
        auto nonzero=parsePlant("object Divider DIV -1 -1 10 10\nplctag Divisor command real32 0 Divider X2 3\n");auto nonzeroBefore=serialize(nonzero);rejects([&]{placePlcConnector(nonzero,shipped,"Divisor","Main",10,10);},"Reject migration that changes a nonzero input default");check(serialize(nonzero)==nonzeroBefore,"Nonzero default mapping stays intact");
        rejects([&]{placePlcConnector(source,shipped,"Cmd","Main",1e9,0);},"Reject out-of-bounds connector coordinates");
    }
    {
        {auto all=loadLibrary("Libraries");unsigned bad=0;
            for(auto& [type,d]:all){Object o;o.type=type;o.in=d.in.max;o.out=d.out.max;o.pins=d.quiet;applyComponentSize(d,o);double w=o.width,h=o.height;const auto pins=pinLayout(d,o,w,h);
                for(auto a=pins.begin();a!=pins.end();++a)for(auto b=std::next(a);b!=pins.end();++b)if(std::abs(a->second.x-b->second.x)*w<900&&std::abs(a->second.y-b->second.y)*h<900){++bad;std::cerr<<"pins overlap "<<type<<' '<<a->first<<' '<<b->first<<' '<<w<<'x'<<h<<'\n';}}
            check(bad==0,"Pins never overlap, at maximum pin counts");
            auto wired=parsePlant("object P Pipe -1 -1 0 0\n");const auto& pipe=all.at("Pipe");check(!pinShown(pipe,wired.objects[0],"Velocity",true),"Optional pin absent until chosen");
            wired.objects[0].pins={"Velocity"};auto back=parsePlant(serialize(wired));check(pinShown(pipe,back.objects[0],"Velocity",true),"Chosen pin stays present without a wire");}
        hydra_test::report.group("Lines");auto shipped=loadLibrary("Libraries");auto plant=parsePlant(read("Examples/PipeLines.hplant"));
        check(serialize(parsePlant(serialize(plant)))==serialize(plant)&&plant.lineVars.size()==2,"Line variables, supply values and picks round trip");
        check(!plan(plant,shipped).plant.objects.empty(),"Valve feeds a pipe directly and the pipe feeds a tank");
        auto unpicked=plant;unpicked.signals[0].pick.clear();bool refused=false;try{plan(unpicked,shipped);}catch(const Error&){refused=true;}check(refused,"A scalar input needs a chosen line variable");
        auto unknown=plant;unknown.signals[0].pick="Nothing";refused=false;try{plan(unknown,shipped);}catch(const Error&){refused=true;}check(refused,"Unknown line variable is rejected");
        Object pipe=plant.objects[2];auto def=shipped.at("Pipe");check(signalPinCount(def,true,pipe.in,3)-signalPinCount(def,true,pipe.in,1)==2,"Sensor taps are configurable");
        double content=0,share=1;const Inflow in[]{{1.0,10.0}};mixStorage(content,share,false,1.0,2.0,in);check(std::abs(content-5)<1e-12,"Storage averages a mixed variable");
        content=0;share=1;mixStorage(content,share,true,1.0,2.0,in);check(content==0,"Label stays while it is half the volume");const Inflow more[]{{1.0,10.0}};mixStorage(content,share,true,2.0,3.0,more);check(content==10,"Label follows the majority");
    }
    if(argc==3&&std::string(argv[1])=="--emit-library"){
        auto shipped=loadLibrary("Libraries");fs::path d=argv[2];fs::create_directories(d);
        for(auto& [name,def]:shipped){check(parseDefinition(serializeDefinition(def)).name==name,"Library metadata roundtrip");write(d/("component_"+name+".hpp"),behaviourHeader(def,read(def.directory/def.source)));write(d/("probe_"+name+".cpp"),probeSource(def));}
        for(auto n:{"ChemBasic","Hydraulics","Signals","ThermalMixing","VirtualPLC","ControlsAndGraphics","PLCConnectors","PipeLines"})write(d/(std::string(n)+".cpp"),generate(plan(parsePlant(read(fs::path("Examples")/(std::string(n)+".hplant"))),shipped),shipped));
        {hydra_test::report.group("SIMIT behaviour language");auto simit=loadLibrary("Tests/SimitLanguage");auto both=shipped;for(auto& [n,def]:simit){both.emplace(n,def);write(d/("component_"+n+".hpp"),behaviourHeader(def,read(def.directory/def.source)));}
            auto demo=parsePlant(read("Tests/SimitLanguage/SimitDemo.hplant"));check(parsePlant(serialize(demo)).objects[0].texts.at("Tag")=="Pump #7","Text parameter values survive save and load");
            check(parseDefinition(serializeDefinition(simit.at("SimitDemo"))).connectionTypes.size()==1&&parseDefinition(serializeDefinition(simit.at("SimitDemo"))).enums.size()==1,"Connection and enumeration types survive save and load");
            write(d/"SimitDemo.cpp",generate(plan(demo,both),both));
            auto def=simit.at("SimitDemo");auto fails=[&](const std::string& code,const std::string& expected){auto r=translateSimit(def,code);bool hit=false;for(auto& e:r.errors)if(e.message.find(expected)!=std::string::npos)hit=true;return hit;};
            check(fails("U = 1;","Input U cannot be assigned"),"Writing an input is rejected");
            check(fails("Count = 1;","Assign the new value @Count"),"A discrete state is written through @");
            check(fails("Y = 'Mode.Fast';","not an element of Mode"),"Unknown enumeration elements are rejected");
            check(fails("Y = _foo(1);","Unknown system function _foo"),"Unknown system functions are rejected");
            check(fails("$Count = 1;","not a continuous state"),"Derivatives need a continuous state");
            check(fails("Heat.X = 1;","not a signal of connector Heat"),"Complex connector members are checked");
            check(fails("//#section Cyclic calculation\nBLOCK\nY = 1;\n","BLOCK without END_BLOCK"),"Unclosed blocks are rejected");
            check(!fails("//#section Initialization\nCount = 3;\n//#section Cyclic calculation\n@Count = Count;\n","Count"),"Initialization sets states directly");
            try{(void)behaviourHeader(def,"//#section Cyclic calculation\nY = 1;\nU = 2;\n");check(false,"Translation errors stop the build");}catch(const Error& e){check(std::string(e.what()).find("Cyclic calculation(2): Input U cannot be assigned")!=std::string::npos,"Errors name the SIMIT section and line");}
            auto sections=splitSimitSections(joinSimitSections({"F","I","C"}));check(sections.functions=="F\n"&&sections.initialization=="I\n"&&sections.cyclic=="C\n","Behaviour sections split and join");hydra_test::report.group("Project-local components");}
        auto wired=parsePlant("object Source Constant -1 -1 40 60\nobject Sum ADD -1 -1 260 60\nparam Source Value 7\n");
        connectChartPins(wired,shipped,{"Source","Y",PinRole::output},{"Sum","X1",PinRole::input});
        connectChartPins(wired,shipped,{"Sum","X2",PinRole::input},{"Source","Y",PinRole::output});
        write(d/"WiredSum.cpp",generate(plan(parsePlant(serialize(wired)),shipped),shipped));
        {auto folder=d/"ProjectOverride";auto project=folder/"Plant.hplant";saveProjectWithLibrary({},project,serialize(wired));copyProjectTypes(project,shipped,usedComponentTypes(wired));auto local=effectiveLibrary("Libraries",project);auto c=local.at("Constant");auto source=read(c.directory/c.source);auto pos=source.find("out.Y = par.Value;");check(pos!=std::string::npos,"Override fixture identifies constant calculation");source.replace(pos,std::string("out.Y = par.Value;").size(),"out.Y = par.Value + 1.0;");write(c.directory/c.source,source);for(auto& name:usedComponentTypes(wired)){auto def=local.at(name);fs::copy_file(def.directory/def.source,folder/("component_"+name+".hpp"));}write(folder/"plant.cpp",generate(plan(wired,local),local));}
        auto cross=wired;addChart(cross,"Area/Receiver");moveToChart(cross,"Sum","Area/Receiver");renameEngineeringObject(cross,shipped,"Source","Supply");renameEngineeringChart(cross,"Area/Receiver","Process/Receiver");
        write(d/"CrossChartSum.cpp",generate(plan(parsePlant(serialize(cross)),shipped),shipped));
        wired.signals.pop_back();
        write(d/"MissingWire.cpp",generate(plan(parsePlant(serialize(wired)),shipped),shipped));
        write(d/"All.cpp",generate(plan(library_test::allTypes(shipped),shipped),shipped));
        std::cout<<shipped.size()<<" library types emitted\n";
    }
    if(argc==3&&(std::string(argv[1])=="--library-module"||std::string(argv[1])=="--wired-sum"||std::string(argv[1])=="--project-override"||std::string(argv[1])=="--palette-module")){
#ifdef _WIN32
        auto dll=LoadLibraryW(fs::path(argv[2]).c_str());check(dll!=nullptr,"DLL load");auto get=reinterpret_cast<GetApi>(GetProcAddress(dll,"HydraGetApi"));
#else
        auto dll=dlopen(argv[2],RTLD_NOW);if(!dll)throw Error(dlerror());auto get=reinterpret_cast<GetApi>(dlsym(dll,"HydraGetApi"));
#endif
        check(get!=nullptr,"Library API export");if(std::string(argv[1])=="--wired-sum"||std::string(argv[1])=="--project-override"){
            bool override=std::string(argv[1])=="--project-override";double expected=override?16:14;
            auto api=get();auto m=api->create();check(m&&api->refresh(m)&&api->step(m,.1),"Wired plant starts and commits a step");
            bool found=false;for(unsigned i=0;i<api->fieldCount;++i){auto& field=api->fields[i];if(std::string_view(field.object)=="Sum"&&std::string_view(field.name)=="Y"&&field.role==output){
                double value=0;bool readable=api->get(m,i,&value);if(readable)std::cout<<"Observed Sum.Y = "<<value<<" (expected "<<expected<<")\n";found=readable&&value==expected;break;}}
            api->destroy(m);check(found,override?"Compiled project-local override output equals 16":"Compiled ADD output equals 14");
        }else if(std::string(argv[1])=="--palette-module")palette_test::verify(get());else library_test::verify(get(),std::string(argv[2]).find("ChemBasic")!=std::string::npos,std::string(argv[2]).find("ThermalMixing")!=std::string::npos);
#ifdef _WIN32
        FreeLibrary(dll);
#else
        dlclose(dll);
#endif
    }
    if(argc==3&&std::string(argv[1])=="--simit-module"){
        hydra_test::report.group("SIMIT behaviour language");
#ifdef _WIN32
        auto dll=LoadLibraryW(fs::path(argv[2]).c_str());check(dll!=nullptr,"DLL load");auto get=reinterpret_cast<GetApi>(GetProcAddress(dll,"HydraGetApi"));
#else
        auto dll=dlopen(argv[2],RTLD_NOW);if(!dll)throw Error(dlerror());auto get=reinterpret_cast<GetApi>(dlsym(dll,"HydraGetApi"));
#endif
        static std::vector<std::string> lines;auto api=get();auto m=api->create();check(m!=nullptr,"SIMIT plant starts");api->destroy(m);
        hydra::TraceCallback collect=[](void*,std::uint32_t,const char*,const char* text){lines.push_back(text);};
        m=api->create();api->setTrace(m,collect,nullptr);
        auto value=[&](const char* object,const char* name){for(unsigned i=0;i<api->fieldCount;++i)if(std::string_view(api->fields[i].object)==object&&std::string_view(api->fields[i].name)==name){double v=0;check(api->get(m,i,&v),"Field readable");return v;}throw Error(std::string("Missing field ")+object+"."+name);};
        for(int k=0;k<100;++k)check(api->step(m,.01),"SIMIT plant step");
        const double lag=10*(1-std::exp(-.5));std::cout<<"SimitDemo Y = "<<value("D","Y")<<" (expected "<<lag<<")\n";
        check(std::abs(value("D","Y")-lag)<1e-6,"Continuous state integrates $X = (Gain*U - X)/Tau");
        check(value("D","Sum")==3&&value("D","Diff")==-1,"Function with two outputs: (Sum, Diff) = SumDiff(A[0], A[1])");
        check(value("D","Lim")==5,"Single-output function call Lim = Clamp(...)");
        check(value("D","V1")==1&&value("D","V2")==3&&value("D","V3")==6,"Vector equation V[i: 0 TO 2] = A[i] + i");
        check(value("D","H1")==2&&value("D","H2")==4&&value("D","H3")==8,"State vector @H[k: ALL]");
        check(std::abs(value("D","Mapped")-10*value("D","Y"))<1e-6,"_characteristic interpolates the characteristic parameter");
        check(value("D","Sel")==1,"Conditional equation with enumeration elements");
        check(value("D","TagLen")==8,"Text parameter set per object (Pump #7 plus x)");
        check(value("D","Count")==100&&value("D","Run")==1,"Integer and binary discrete states use Z and @Z");
        check(std::abs(value("P","Echo")-lag)<1e-6,"Complex connector forward signal reaches the peer");
        check(std::abs(value("D","Back")-.5*value("P","Echo"))<0.05,"Complex connector backward signal returns");
        std::size_t incoming=0,printed=0;for(auto& l:lines){if(l=="WARNING: Demo running (incoming)")++incoming;if(l=="printlog: init Pump #7")++printed;}
        for(auto& l:lines)std::cout<<"trace: "<<l<<"\n";
        check(incoming==1,"_message enters an incoming message once while it stays active");
        api->destroy(m);
#ifdef _WIN32
        FreeLibrary(dll);
#else
        dlclose(dll);
#endif
    }
    if(argc==3&&std::string(argv[1])=="--script-module"){
        hydra_test::report.group("SIMIT scripts");auto shipped=loadLibrary("Libraries");auto plant=plan(parsePlant(read("Examples/Signals.hplant")),shipped).plant;
        const auto dir=fs::temp_directory_path()/"hydrasim-script-test";fs::remove_all(dir);fs::create_directories(dir);const auto slash=[&](const fs::path& f){auto s=f.generic_string();std::string r;for(char c:s){if(c=='\\')r+="\\\\";else r+=c;}return r;};
        Trace trace(dir/"script.log");Runtime r(trace);r.load({fs::absolute(argv[2]),{},plant,"script-test",shipped});r.setSpeed(0);
        write(dir/"sub.script","// included\nPRINTF \"included %.0f\", \"SourceA/Value\"\nBREAK\nPRINTF \"after break\"\n");
        const std::string text="META_BLOCKGUI = False\nMETA_CYCLE = 2\n/* a SIMIT test script\n   over two lines */\nOPEN-LOG \""+slash(dir/"log.txt")+"\"\nPLOT \"Sum/Y\"\nPLOT-CYCLE 250\nOPEN-PLOT \""+slash(dir/"plot.txt")+"\"\n"
            "\"SourceA/Value\" = 4\nINCLUDE \"sub\"\nGO-FOR 1000\nPRINTF \"Sum=%.1f at %.0f ms\", \"Sum/Y\", \"_Time\"\nFIX \"Sum/X1\"\n\"Sum/X1\" = 10\nGO 2\nIF \"Sum/Y\" == 13 && RANGECHECK(\"Sum/Y\", 13.05, 0.1) THEN\n  PRINTF \"fixed input holds\"\nELSE\n  PRINTF \"fixed input lost\"\nENDIF\n"
            "UNFIX \"Sum/X1\"\nRAMP \"SourceB/Value\" FROM 0 TO 10 IN 1000\nGO-UNTIL \"Sum/Y\" >= 12 TIMEOUT 5000\nPRINTF \"ramp reached %b\", \"_ok\"\nGO-FOR 1000\nSAVE-IC \"scripted\"\nDIALOG \"Continue?\" YESNO\nIF _result THEN\n  PRINTF \"answered yes\"\nENDIF\nSTOP\nSTEP\nCLOSE-PLOT\nCLOSE-LOG\n";
        auto compiled=compileScript("Test",text,[&](const std::string& n){return read(dir/(n+".script"));});check(compiled.cycle==2&&!compiled.blockGui,"Script properties from META lines");
        r.startScript(std::move(compiled),{dir,"P-1"});r.start();
        auto waitFor=[&](const char* status){for(int k=0;k<4000;++k){if(r.snapshot().scriptStatus==status)return true;std::this_thread::sleep_for(std::chrono::milliseconds(5));}return false;};
        check(waitFor("Dialog"),"Script reaches its DIALOG");auto at=r.snapshot();check(!at.running&&at.scriptDialog=="Continue?","DIALOG pauses the simulation");
        r.answerScript(1);{const bool fin=waitFor("Finished");auto d=r.snapshot();if(!fin)std::cout<<"script "<<d.scriptStatus<<" line "<<d.scriptLine<<" error "<<d.scriptError<<" running "<<d.running<<"\n";}check(r.snapshot().scriptStatus=="Finished","Script runs to its end after the answer");auto done=r.snapshot();std::cout<<"script error: "<<done.scriptError<<"\n";
        const auto log=read(dir/"log.txt");std::cout<<log;
        check(log.find("included 4\r\n")!=std::string::npos&&log.find("after break")==std::string::npos,"INCLUDE runs the included script; BREAK returns to the caller");
        check(log.find("Sum=7.0 at 1")!=std::string::npos,"Parameter set by the script; GO-FOR waits 1000 ms");
        check(log.find("fixed input holds")!=std::string::npos,"FIX keeps a connected input at the scripted value");
        check(log.find("ramp reached True")!=std::string::npos&&log.find("DIALOG Continue? True")!=std::string::npos&&log.find("answered yes")!=std::string::npos,"RAMP, GO-UNTIL, DIALOG and _result");
        check(!done.running&&fs::exists(dir/"scripted.hsnap"),"STOP pauses; SAVE-IC writes the snapshot into the project");
        const auto plot=read(dir/"plot.txt");check(plot.rfind("Sum/Y\n0\t",0)==0&&plot.find("\n300\t")!=std::string::npos,"Plot file: header, then time and values every 300 ms (250 rounded up to the 100 ms script cycle)");
        rejects([&]{(void)compileScript("Bad","GO-FOO 10\n",{});},"Unknown instructions are rejected");
        try{(void)compileScript("Bad","START\nIF \"A/B\" THEN\nSTOP\n",{});check(false,"IF without ENDIF");}catch(const Error& e){check(std::string(e.what())=="Script 'Bad', Row 2: IF without ENDIF","Compile errors name the script and row");}
        rejects([&]{(void)compileScript("Bad","PRINTF \"%f %f\", \"A/B\"\n",{});},"PRINTF needs one format specifier per signal");
        auto [src,name]=splitScriptSignal("Tank\\/1/Level\\/max");check(src=="Tank/1"&&name=="Level/max","Escaped slashes in signal names");
        auto withMeta=setScriptMeta("META_CYCLE = 3\nSTART\n",5,true);check(scriptCycle(withMeta)==5&&scriptBlocksGui(withMeta)&&withMeta.find("START")!=std::string::npos,"Script properties are written as META lines");
        r.startScript(compileScript("Fails","\"Nowhere/X\" = 1\n",{}),{dir,""});r.start();check(waitFor("Failed")&&r.snapshot().scriptError.find("Unknown signal")!=std::string::npos,"Runtime errors stop the script with a message");
    }
    if(argc==3&&std::string(argv[1])=="--lifecycle-module"){
        hydra_test::report.group("Runtime lifecycle");
        auto lib=loadLibrary("Libraries");auto plant=plan(parsePlant(read("Examples/Signals.hplant")),lib).plant;
        Trace trace(fs::temp_directory_path()/"hydrasim-lifecycle-test"/"lifecycle.log");
        hydra_test::lifecycleTests({fs::absolute(argv[2]),{},plant,"lifecycle baseline",lib},trace,[](bool ok,const char* label,std::source_location at=std::source_location::current()){check(ok,label,at);});
    }
    if(argc==3&&std::string(argv[1])=="--experiment-module"){
        auto shipped=loadLibrary("Libraries");bool thermal=std::string(argv[2]).find("ThermalMixing")!=std::string::npos;auto plant=plan(parsePlant(read(thermal?"Examples/ThermalMixing.hplant":"Examples/VirtualPLC.hplant")),shipped).plant;
        Trace trace(fs::temp_directory_path()/"hydrasim-experiment-test"/"experiments.log");testExperiments({fs::absolute(argv[2]),{},plant,"experiment-test",shipped},trace,thermal);
    }
    if(argc==3&&std::string(argv[1])=="--connector-module"){
        auto shipped=loadLibrary("Libraries");auto plant=plan(parsePlant(read("Examples/PLCConnectors.hplant")),shipped).plant;
        Trace trace(fs::temp_directory_path()/"hydrasim-plc-connector-test"/"connector.log");testPlcConnectors({fs::absolute(argv[2]),{},plant,"connector-test",shipped},trace);
    }
    if(argc==3&&std::string(argv[1])=="--coupling-module"){
        auto shipped=loadLibrary("Libraries");auto plant=plan(parsePlant(read("Examples/VirtualPLC.hplant")),shipped).plant;
        Trace trace(fs::temp_directory_path()/"hydrasim-plc-test"/"coupling.log");testCoupling({fs::absolute(argv[2]),{},plant,"plc-test",shipped},trace);
    }
    if(argc==3&&std::string(argv[1])=="--emit")write(argv[2],generate(p,{}));
    if(argc==3&&std::string(argv[1])=="--module"){
#ifdef _WIN32
        auto dll=LoadLibraryW(fs::path(argv[2]).c_str());check(dll!=nullptr,"DLL load");auto get=reinterpret_cast<GetApi>(GetProcAddress(dll,"HydraGetApi"));
#else
        auto dll=dlopen(argv[2],RTLD_NOW);check(dll!=nullptr,"Module load");auto get=reinterpret_cast<GetApi>(dlsym(dll,"HydraGetApi"));
#endif
        check(get!=nullptr,"Export missing");auto a=get();check(a->abi==abi_version&&a->size==sizeof(Api)&&a->fieldCount==0,"Empty module ABI");auto m=a->create();check(m!=nullptr&&a->refresh(m),"Create/refresh");check(a->step(m,.05)&&std::abs(a->time(m)-.05)<1e-12,"Native step");check(!a->step(m,-1)&&std::abs(a->time(m)-.05)<1e-12,"Failed step must not advance");check(a->setTime(m,2)&&a->time(m)==2,"Set time");a->destroy(m);
#ifdef _WIN32
        FreeLibrary(dll);
#else
        dlclose(dll);
#endif
    }
#ifdef _WIN32
    // Empty plant only: exercise the exact compiler, deployment and trace used by HydraPLANT.
    if(argc==2&&std::string(argv[1])=="--native-smoke"){
        hydra_test::report.group("Deployment");auto root=findRoot();
        Trace trace(root/".hydra"/"logs"/("HydraPLANT-checks-"+std::to_string(GetCurrentProcessId())+".log"));
        try {
            auto artifact=buildPlant(root,blank,{},trace);
            Runtime runtime(trace);runtime.load(artifact);
            check(runtime.snapshot().loaded,"Native deployment failed");
            runtime.singleStep();check(std::abs(runtime.snapshot().time-blank.dt)<1e-12,"Native runtime step failed");check(runtime.snapshot().cycles==1&&runtime.snapshot().lastCycleMs>=0,"Cycle diagnostics missing");
            auto modified=blank;modified.dt=.02;addChart(modified,"Utilities/Empty");
            auto next=buildPlant(root,modified,{},trace);
            check(runtime.snapshot().plant.charts.size()==1,"Prepared charts leaked online");runtime.load(next);check(runtime.snapshot().plant.charts.size()==2,"Activated charts missing");check(std::abs(runtime.snapshot().time-blank.dt)<1e-12,"Native deployment lost time");
            runtime.singleStep();check(std::abs(runtime.snapshot().time-blank.dt-modified.dt)<1e-12,"Native runtime revision step failed");check(runtime.snapshot().cycles==1,"Cycle metrics must reset on deployment");runtime.reset();check(runtime.snapshot().time==0&&runtime.snapshot().cycles==0,"Reset diagnostics");
            auto shipped=loadLibrary(root/"Libraries");for(auto& [name,def]:shipped)check(parseDefinition(serializeDefinition(def)).name==name,"Library definition roundtrip");
            // Build every shipped type plus each example using the same production native compiler path.
            for(auto name:{"All","ChemBasic","Hydraulics","Signals","ThermalMixing","ControlsAndGraphics"}){
                hydra_test::report.group(name);auto plant=std::string(name)=="All"?library_test::allTypes(shipped):parsePlant(read(root/"Examples"/(std::string(name)+".hplant")));
                auto built=buildPlant(root,plant,shipped,trace);auto dll=LoadLibraryW(built.dll.c_str());check(dll!=nullptr,"Library DLL load");auto get=reinterpret_cast<GetApi>(GetProcAddress(dll,"HydraGetApi"));check(get!=nullptr,"Library API export");
                try{if(std::string(name)=="ControlsAndGraphics")palette_test::verify(get());else library_test::verify(get(),std::string(name)=="ChemBasic",std::string(name)=="ThermalMixing");}catch(...){FreeLibrary(dll);throw;}FreeLibrary(dll);if(std::string(name)=="Signals")hydra_test::lifecycleTests(built,trace,[](bool ok,const char* label,std::source_location at=std::source_location::current()){check(ok,label,at);});if(std::string(name)=="ThermalMixing")testExperiments(built,trace,true);trace.log(Severity::info,"Tests",std::string(name)+" native simulation passed");
            }
            hydra_test::report.group("VirtualPLC");auto plc=buildPlant(root,parsePlant(read(root/"Examples/VirtualPLC.hplant")),shipped,trace);testCoupling(plc,trace);testExperiments(plc,trace,false);
            hydra_test::report.group("PLCConnectors");auto connectorBuild=buildPlant(root,parsePlant(read(root/"Examples/PLCConnectors.hplant")),shipped,trace);testPlcConnectors(connectorBuild,trace);
            {hydra_test::report.group("Project library native override");auto folder=fs::temp_directory_path()/libraryTransactionName();struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{folder};auto project=folder/"Plant.hplant";
                auto wired=parsePlant("object Source Constant -1 -1 40 60\nobject Sum ADD -1 -1 260 60\nparam Source Value 7\n");connectChartPins(wired,shipped,{"Source","Y",PinRole::output},{"Sum","X1",PinRole::input});connectChartPins(wired,shipped,{"Source","Y",PinRole::output},{"Sum","X2",PinRole::input});saveProjectWithLibrary({},project,serialize(wired));copyProjectTypes(project,shipped,usedComponentTypes(wired));auto local=effectiveLibrary(root/"Libraries",project);auto c=local.at("Constant");auto src=read(c.directory/c.source);auto pos=src.find("out.Y = par.Value;");check(pos!=std::string::npos,"Override fixture identifies constant calculation");src.replace(pos,std::string("out.Y = par.Value;").size(),"out.Y = par.Value + 1.0;");write(c.directory/c.source,src);auto artifact=buildPlant(root,wired,local,trace);Runtime isolated(trace);isolated.load(artifact);isolated.singleStep();auto values=isolated.snapshot().values;check(std::any_of(values.begin(),values.end(),[](auto& v){return v.object=="Sum"&&v.name=="Y"&&v.role==output&&v.value==16;}),"Production MSVC compiler uses project-local source override");}
            std::cout<<"Windows native compilation, library and deployment smoke tests passed\n";
        } catch(const std::exception& e){
            trace.log(Severity::error,"Tests",e.what());
            std::cerr<<"Native smoke trace: "<<trace.path()<<'\n';throw;
        }
    }
#else
    if(argc==2&&std::string(argv[1])=="--native-smoke")throw std::runtime_error("Native smoke test requires Windows and MSVC");
#endif
    std::cout<<"HydraSIM core tests passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
