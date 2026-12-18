#pragma once
// SIMIT scripts (Automatic Control Interface, SIMIT manual chapter 6).
// A script is compiled into an instruction list and runs in its time slice, before the model of that slice.
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>
namespace hydra {

// What a running script may do with the simulation. Signals are "Source/signal name".
struct ScriptHost {
    virtual ~ScriptHost()=default;
    virtual double get(const std::string& source,const std::string& name)=0;   // throws Error when unknown
    virtual bool binary(const std::string& source,const std::string& name)=0;
    virtual void set(const std::string& source,const std::string& name,double value)=0;
    virtual void fix(const std::string& source,const std::string& name,bool on)=0;
    virtual double timeMs()=0;
    virtual bool running()=0;
    virtual void init()=0; virtual void start()=0; virtual void stop()=0; virtual void step()=0;
    virtual void saveSnapshot(const std::string& name)=0; virtual void loadSnapshot(const std::string& name)=0;
    virtual void resetTime()=0;
    virtual std::string projectVersion(){return "";}
    virtual void message(const std::string&){}   // status line / trace
};

struct ScriptExpr;
struct ScriptInstruction {
    enum Op { Break, Quit, Dialog, Init, Start, Stop, Step, GoTo, GoFor, GoN, GoUntil, SaveIc, LoadIc, SimtimeReset,
        OpenLog, CloseLog, Print, Printf, Plot, PlotCycle, OpenPlot, ClosePlot, Assign, Fix, Unfix, Ramp, If, Jump, Return } op{};
    int line=0; std::string script;           // for error messages: Script '...', Row ...
    std::string text;                          // file names, dialog text, format string
    std::vector<std::string> signals;          // signal operands ("Source/name")
    std::shared_ptr<ScriptExpr> a,b,c;         // value, condition, timeout, ramp from/to
    double number=0; int mode=0; int target=-1; bool hasFrom=false;
};

struct CompiledScript {
    std::string name; int cycle=2; bool blockGui=false;
    std::vector<ScriptInstruction> code;
};
// Reads a script ("META_CYCLE = n" / "META_BLOCKGUI = True" in its first lines). include(name) returns the text of
// an INCLUDE'd script (name relative to the calling one, without .script). Throws Error "Script '...', Row n: ...".
CompiledScript compileScript(const std::string& name,const std::string& text,const std::function<std::string(const std::string&)>& include);
// Splits "Source/name" at the last unescaped slash and removes the \" and \/ escapes.
std::pair<std::string,std::string> splitScriptSignal(const std::string& quoted);
// Script file properties: the META lines of a script text.
int scriptCycle(const std::string& text); bool scriptBlocksGui(const std::string& text);
std::string setScriptMeta(const std::string& text,int cycle,bool blockGui);

class ScriptRun {
public:
    enum class Status { running, waiting, dialog, finished, failed };
    explicit ScriptRun(CompiledScript s);
    ~ScriptRun();
    // One script cycle: runs instructions until one waits. Call before the model step of the script time slice.
    Status tick(ScriptHost& host,double cycleMs);
    // Answer to DIALOG: 1 Yes, 0 No, 2 OK, -1 Cancel.
    void answer(ScriptHost& host,int button);
    void abort(const std::string& why);
    Status status()const{return status_;}
    const std::string& error()const{return error_;}
    const std::string& dialogText()const{return dialogText_;}
    int dialogMode()const{return dialogMode_;}   // 0 YESNOCANCEL, 1 OKCANCEL, 2 YESNO, 3 OK
    const CompiledScript& script()const{return s_;}
    int line()const;
private:
    struct Ramp { std::string source,name; double from,to,startMs,durationMs; };
    CompiledScript s_; std::size_t pc_=0; Status status_=Status::running; std::string error_,dialogText_; int dialogMode_=0;
    bool result_=false, ok_=true;
    // waiting state
    enum class Wait { none, time, ticks, until, ramps } wait_=Wait::none; double waitUntilMs_=0; long long waitTicks_=0; std::shared_ptr<ScriptExpr> waitCond_;
    std::vector<Ramp> ramps_;
    std::string logPath_, log_; bool logOpen_=false;
    std::vector<std::string> plotSignals_; double plotCycleMs_=0, nextPlotMs_=0; std::ofstream plot_; bool plotOpen_=false;
    double eval(ScriptHost& host,const ScriptExpr& e);
    std::string format(ScriptHost& host,const ScriptInstruction& in);
    void fail(const ScriptInstruction& in,const std::string& what);
    bool exec(ScriptHost& host,double cycleMs);   // false: wait
    void updateRamps(ScriptHost& host);
    void writePlot(ScriptHost& host,bool force);
    void closeFiles();
    friend struct ScriptEval;
};
}
