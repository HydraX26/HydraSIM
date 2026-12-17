#pragma once
#include "TaskPalette.hpp"
#include "LibraryTests.hpp"
#include "Workspace.hpp"
namespace palette_test {
using namespace hydra;
inline void modelTests(const Library& lib){
    using library_test::require;
    for(auto& item:ui::paletteItems){auto d=lib.find(std::string(item.type));require(d!=lib.end(),"Palette entry has editable component definition");require(!d->second.visuals.empty(),"Palette entry has vector symbol");if(item.page==ui::Palette::graphic)require(d->second.inputs.empty()&&d->second.outputs.empty()&&d->second.states.empty(),"Graphic has no process ports or dynamic state");}
    auto p=parsePlant(read("Examples/ControlsAndGraphics.hplant"));auto old=serialize(p);p.objects[0].caption="Pump #1 \"Feed\" \\ A";p.objects[0].width=330;p.objects[0].height=41;
    auto round=parsePlant(serialize(p));require(round.objects[0].caption==p.objects[0].caption&&round.objects[0].width==330&&round.objects[0].height==41,"Graphic text including quoted hash and dimensions roundtrip");
    require(ui::graphicCaption("GraphicText",p.objects[0].caption,"Text")==p.objects[0].caption,"Renderer uses instance caption");
    EditHistory history;history.reset(old);history.record(serialize(p));require(parsePlant(history.undo()).objects[0].width==420,"Appearance edit undo");require(parsePlant(history.redo()).objects[0].width==330,"Appearance edit redo");
    auto t=exportChartTemplate(p,lib,"Main");auto copy=instantiateChartTemplate(p,lib,t.text,"Copied","Copy");require(copy.objects[p.objects.size()].caption==p.objects[0].caption&&copy.objects[p.objects.size()].width==330,"Chart template retains graphic appearance");
    auto rejects=[](const std::string& s){try{parsePlant(s);return false;}catch(const Error&){return true;}};
    require(rejects("object G GraphicText -1 -1 0 0\nappearance G 0 30 \"invalid\"\n"),"Reject invalid graphic size");require(rejects("object G GraphicText -1 -1 0 0\nappearance G 100 30 \"a\"\nappearance G 100 30 \"b\"\n"),"Reject duplicate appearance");require(rejects("appearance missing 100 30 \"a\"\n"),"Reject orphan appearance");
    require(ui::directControlValue("ControlSwitch",0,.5)==1&&ui::directControlValue("ControlSwitch",1,.5)==0,"Switch toggles");require(ui::directControlValue("ControlStepSwitch",3,.5)==0&&ui::directControlValue("ControlStepSwitch",1,.5)==2,"Step switch wraps");require(ui::directControlValue("ControlSlider",0,1.2)==100&&ui::directControlValue("ControlSlider",0,-.2)==0&&ui::directControlValue("ControlSlider",0,.37)==37,"Slider maps and clamps position");require(!ui::directControlValue("GraphicText",0,.5),"Graphic has no direct control action");
    require(plan(round,lib).plant.objects.size()==p.objects.size(),"Palette chart structural compile");
}
inline void verify(const Api* a){
    using library_test::require;require(a&&a->abi==abi_version&&a->size==sizeof(Api),"Palette native ABI");
    struct Guard{const Api* a;void* model;~Guard(){if(model)a->destroy(model);}}g{a,a->create()};auto m=g.model;require(m&&a->refresh(m),"Palette native initialization");
    auto field=[&](std::string_view o,std::string_view n,unsigned role){for(unsigned i=0;i<a->fieldCount;++i)if(a->fields[i].object==o&&a->fields[i].name==n&&a->fields[i].role==role)return i;throw Error("Missing palette field");};
    auto get=[&](std::string_view o,std::string_view n,unsigned r=output){double v=0;require(a->get(m,field(o,n,r),&v),"Read native palette value");return v;};
    auto set=[&](std::string_view o,std::string_view n,double v){require(a->set(m,field(o,n,parameter),v)&&a->refresh(m),"Apply native palette parameter");};
    require(get("Slider","Y")==50&&get("Analog","Fraction")==.25&&get("Bar","Fraction")==.25,"Slider command drives both display fractions");
    set("Slider","Position",75);require(get("Slider","Y")==150&&get("Analog","Fraction")==.75&&get("Bar","Fraction")==.75,"Live slider propagates through both chart wires");
    set("Switch","Position",1);require(get("Lamp","Active")==1,"Switch lights connected binary display");require(!a->set(m,field("Switch","Position",parameter),.5),"Reject fractional switch enum");set("Switch","Position",0);require(get("Lamp","Active")==0,"Switch turns lamp off");
    require(get("Digital","Value",input)==12.5,"Digital display reads connected signal");set("DigitalInput","Value",-23.75);require(get("Digital","Value",input)==-23.75,"Digital input edits reach display");
    set("Step","Position",3);require(get("Step","Y")==3,"Step switch emits discrete position");require(!a->set(m,field("Step","Position",parameter),4),"Reject out-of-range step position");
    require(get("Button","Y")==0,"Pulse initially inactive");auto t=a->time(m);set("Button","Trigger",1);require(get("PulseLamp","Active")==1&&a->time(m)==t,"Pulse starts without advancing simulation time");require(a->refresh(m)&&get("Button","Y")==1,"Zero-duration refresh preserves pulse");require(a->step(m,.05)&&get("Button","Y")==1,"Pulse remains high during duration");for(int i=0;i<4;++i)require(a->step(m,.05),"Advance timed button");require(get("Button","Y")==0&&get("PulseLamp","Active")==0,"Pulse expires and clears lamp");
    set("Button","Trigger",0);require(get("PulseLamp","Active")==1,"Second press retriggers pulse");
    std::cout<<"Palette native: slider=150, analog=0.75, bar=0.75, digital=-23.75, pulse expired and retriggered\n";
}
}
