#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <filesystem>
#include <algorithm>
#include <string_view>
#include <fstream>
#include <sstream>
#include <functional>
#include <map>
#include <set>
#include <iomanip>
#include <iostream>
#include <cstring>
#include "CommandIds.hpp"
#include "Verification.hpp"
#include "FixtureSurface.hpp"
#include "CheckReport.hpp"
int runCoreTests(int,char**);
#include "TraceCommands.hpp"
#include "Model.hpp"

namespace {
namespace fs=std::filesystem;
using namespace hydra::ui;
using hydra::Error;
using namespace hydra::desktop;
struct Blocked: Error {using Error::Error;};
std::string utf8(std::wstring_view w){
    if(w.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);
    std::string s(n,'\0');WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),s.data(),n,nullptr,nullptr);return s;
}
std::string json(std::string_view s){
    std::ostringstream o;o<<'"';
    for(unsigned char c:s){if(c=='"'||c=='\\')o<<'\\'<<c;else if(c<32)o<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<int(c)<<std::dec;else o<<c;}
    o<<'"';return o.str();
}
std::string readIf(const fs::path& path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
LRESULT send(HWND h,UINT msg,WPARAM w=0,LPARAM l=0){
    DWORD_PTR result{};if(!h||!SendMessageTimeoutW(h,msg,w,l,SMTO_ABORTIFHUNG|SMTO_BLOCK,1500,&result))throw Error("Window did not respond to message "+std::to_string(msg));return static_cast<LRESULT>(result);
}
void post(HWND h,UINT msg,WPARAM w=0,LPARAM l=0){if(!h||!PostMessageW(h,msg,w,l))throw Error("Cannot deliver UI action");}
std::wstring caption(HWND h){if(!h)return {};int n=int(send(h,WM_GETTEXTLENGTH));std::wstring s(n+1,L'\0');s.resize(size_t(send(h,WM_GETTEXT,s.size(),reinterpret_cast<LPARAM>(s.data()))));return s;}
std::wstring cls(HWND h){wchar_t s[128]{};GetClassNameW(h,s,128);return s;}
std::vector<HWND> children(HWND h){
    std::vector<HWND> v;EnumChildWindows(h,[](HWND child,LPARAM p)->BOOL{reinterpret_cast<std::vector<HWND>*>(p)->push_back(child);return TRUE;},(LPARAM)&v);return v;
}
std::string escapeHtml(std::string_view text){
    std::string out;for(char c:text)switch(c){case '&':out+="&amp;";break;case '<':out+="&lt;";break;case '>':out+="&gt;";break;default:out+=c;}return out;
}
bool stopped(){return fs::exists("../stop.request");}
const char* reportStyle="<!doctype html><meta charset=utf-8><style>body{font:16px/1.5 system-ui;max-width:950px;margin:3rem auto;padding:0 2rem;color:#203849}h1{color:#115966}details{padding:.65rem;border-top:1px solid #ccd7dc}pre{white-space:pre-wrap;overflow-wrap:anywhere;background:#eef3f6;padding:1rem}</style>";
struct Record {
    std::ofstream out,index,detail,timeline{"../run.log"};unsigned delay=0,caseNumber=0,mask=0,current=unsigned(suite.size());
    Matrix matrix{};
    void snapshot(){
        std::ofstream receipt("../case-matrix.tsv");writeMatrix(receipt,mask,matrix);receipt.close();
        if(!receipt)throw Error("Cannot write the verification matrix");
    }
    void begin(unsigned i){current=i;matrix[i]={Outcome::running,0};app=suite[i].app;group=suite[i].label;timeline<<GetTickCount64()<<" BEGIN "<<suite[i].id<<" "<<group<<std::endl;snapshot();beginCase();}
    void finishCase(Outcome outcome){
        if(outcome==Outcome::passed&&!matrix[current].observations)throw Error("Case produced no observations");
        timeline<<GetTickCount64()<<" END "<<suite[current].id<<" "<<outcomeName(outcome)<<std::endl;matrix[current].status=outcome;snapshot();current=unsigned(suite.size());
    }
    std::string group,app,actions;
    ULONGLONG since=GetTickCount64();
    bool failed=false;
    std::map<std::string,std::map<int,std::string>> inventory;
    std::map<std::string,std::set<int>> clicked;
    explicit Record(const fs::path& path):out(path){index.open("../report.html");if(!out||!index)throw Error("Cannot create desktop results");index<<reportStyle<<"<title>HydraSIM desktop tests</title><h1>Desktop test results</h1>";}
    void beginCase(){
        fs::create_directories("../cases");auto name=current<suite.size()?std::string(suite[current].id)+".html":"coverage-"+std::to_string(++caseNumber)+".html";detail.close();detail.open(fs::path("../cases")/name);
        if(!detail)throw Error("Cannot create per-case report");
        auto title=escapeHtml(app+" / "+group);index<<"<p><a href='cases/"<<name<<"'>"<<title<<"</a></p>"<<std::flush;
        detail<<reportStyle<<"<title>"<<title<<"</title><p><a href='../report.html'>All results</a></p><h1>"<<title<<"</h1>";}
    void action(std::string s){timeline<<GetTickCount64()<<" ACTION "<<s<<std::endl;if(stopped())throw Error("Stopped by operator");std::ofstream("../progress.txt")<<group<<" | "<<s;
        if(delay)Sleep(delay);if(stopped())throw Error("Stopped by operator");if(!actions.empty())actions+=" > ";actions+=s;}
    void write(std::string name,std::string expected,std::string actual,bool ok){
        auto now=GetTickCount64();if(current<suite.size())++matrix[current].observations;
        out<<"{\"group\":"<<json(group)<<",\"app\":"<<json(app)<<",\"name\":"<<json(name)<<",\"actions\":"<<json(actions)
           <<",\"expected\":"<<json(expected)<<",\"actual\":"<<json(actual)<<",\"status\":"<<json(ok?"PASS":"FAIL")<<",\"ms\":"<<(now-since)<<"}\n"<<std::flush;
        detail<<"<details"<<(ok?"":" open")<<"><summary><b>"<<(ok?"PASS":"FAIL")<<"</b> "<<escapeHtml(name)<<"</summary><p>"<<escapeHtml(actions)<<"</p><b>Expected</b><pre>"<<escapeHtml(expected)<<"</pre><b>Observed</b><pre>"<<escapeHtml(actual)<<"</pre><small>"<<(now-since)<<" ms</small></details>"<<std::flush;
        if(!ok)index<<"<p><b>FAIL</b> "<<escapeHtml(name)<<" &mdash; "<<escapeHtml(actual)<<"</p>"<<std::flush;
        since=now;actions.clear();failed|=!ok;
    }
};
class Session {
    Record& rec;
    HANDLE process{},job{};
    DWORD pid{},tid{};
    uintmax_t logOffset{};
    fs::path logfile;
    void start(){
        auto dir=fs::current_path();
        if(std::string_view(suite[rec.current].id)=="RUNNER-001"){
            auto host=fs::absolute("../controller-host");fs::create_directories(host);
            for(auto name:{"Shared","Libraries","Examples"})fs::copy(dir/name,host/name,fs::copy_options::recursive);
            for(auto name:{"HydraPLANT.exe","HydraDEV.exe","HydraTrace.exe"})fs::copy_file(dir/name,host/name);
            dir=host;
        }
        auto exe=dir/(rec.app+".exe");rec.timeline<<"Launch "<<utf8(exe.wstring())<<" ("<<fs::file_size(exe)<<" bytes)"<<std::endl;
        STARTUPINFOW startup{sizeof(startup)};PROCESS_INFORMATION pi{};
        job=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};lim.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&lim,sizeof(lim)))throw Error("Cannot isolate test processes");
        if(!CreateProcessW(exe.c_str(),nullptr,nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,dir.c_str(),&startup,&pi))throw Error("Cannot launch "+rec.app);
        process=pi.hProcess;pid=pi.dwProcessId;tid=pi.dwThreadId;
        if(!AssignProcessToJobObject(job,process)){TerminateProcess(process,2);CloseHandle(pi.hThread);throw Error("Cannot isolate application in its test job");}
        ResumeThread(pi.hThread);CloseHandle(pi.hThread);
        logfile=dir/".hydra/logs"/(rec.app+"-"+std::to_string(pid)+".log");
        until([&]{bool trace=rec.app=="HydraTrace";main=window(trace?L"HydraTraceMonitor":L"HydraMain");return main&&GetDlgItem(main,trace?int(hydra::monitor::records):414)&&IsWindowVisible(main)&&IsWindowEnabled(main);},"main workspace",20000);
        rec.timeline<<"Fixture PID "<<pid<<", window DPI "<<GetDpiForWindow(main)<<std::endl;inventory();
    }
    void cleanup(){if(job){CloseHandle(job);job=nullptr;}if(process){WaitForSingleObject(process,3000);CloseHandle(process);process=nullptr;}}
public:
    HWND main{};
    Session(Record& r):rec(r){try{start();}catch(...){cleanup();throw;}}
    ~Session(){cleanup();}
    HWND window(std::wstring_view klass,std::wstring_view title={})const{
        for(auto h=GetTopWindow(nullptr);h;h=GetWindow(h,GW_HWNDNEXT)){DWORD id{};GetWindowThreadProcessId(h,&id);if(id==pid&&IsWindowVisible(h)&&_wcsicmp(cls(h).c_str(),std::wstring(klass).c_str())==0&&(title.empty()||caption(h)==title))return h;}
        return nullptr;
    }
    template<class P> void until(P predicate,std::string what,unsigned ms=5000)const{
        auto start=GetTickCount64();
        do{if(stopped())throw Error("Stopped by operator");if(WaitForSingleObject(process,0)==WAIT_OBJECT_0)throw Error("Application exited while waiting for "+what);
            if(predicate())return;Sleep(30);
        }while(GetTickCount64()-start<ms);
        auto log=readIf(logfile);if(log.size()>900)log.erase(0,log.size()-900);
        throw Error("Timed out waiting for "+what+". Status: "+utf8(caption(GetDlgItem(main,414)))+". Trace: "+log);
    }
    void check(std::string name,std::string expected,std::string actual,bool condition){
        rec.write(name,expected,actual,condition);if(!condition)throw Error(name+" failed");
    }
    template<class P> void expect(std::string name,P predicate,std::string observed){
        until(predicate,name);rec.write(name,name,observed,true);
    }
    void inventory(){
        for(auto h:children(main))if(GetParent(h)==main&&_wcsicmp(cls(h).c_str(),L"Button")==0)
            rec.inventory[rec.app].try_emplace(GetDlgCtrlID(h),utf8(caption(h)));
    }
    HWND control(int id)const{auto h=GetDlgItem(main,id);if(!h)throw Error("Missing control "+std::to_string(id));return h;}
    void mark(){std::error_code e;auto n=fs::file_size(logfile,e);logOffset=e?0:n;}
    void pointerClick(HWND target,POINT pt,const std::string& action,bool doubleClick=false){
        auto top=GetAncestor(target,GA_ROOT);SetForegroundWindow(top);
        auto deadline=GetTickCount64()+1500;while(GetForegroundWindow()!=top&&GetTickCount64()<deadline)Sleep(25);
        // Never inject a click through another application's window.
        if(!ClientToScreen(target,&pt)||!SetCursorPos(pt.x,pt.y))throw Blocked("Windows input desktop unavailable for "+action);
        rec.action(action+" at screen ("+std::to_string(pt.x)+","+std::to_string(pt.y)+")");
        POINT actual{};DWORD owner{};
        GetWindowThreadProcessId(target,&owner);
        if(owner!=pid||!GetCursorPos(&actual)||actual.x!=pt.x||actual.y!=pt.y||WindowFromPoint(pt)!=target||GetForegroundWindow()!=top)
            throw Blocked("Target is covered, inactive, or pointer moved during "+action);
        INPUT input[4]{};for(int i=0;i<4;++i){input[i].type=INPUT_MOUSE;input[i].mi.dwFlags=i%2?MOUSEEVENTF_LEFTUP:MOUSEEVENTF_LEFTDOWN;}
        UINT count=doubleClick?4:2;auto n=SendInput(count,input,sizeof(INPUT));if(n%2)SendInput(1,&input[1],sizeof(INPUT));
        if(n!=count)throw Blocked("Windows did not accept the mouse input for "+action);
    }
    void dragSignalRowToBlankChart(){
        auto list=control(SIGNALTABLE),canvas=control(418);RECT row{};row.left=LVIR_BOUNDS;
        auto remote=VirtualAllocEx(process,nullptr,sizeof(row),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);if(!remote)throw Error("Cannot allocate list observation buffer");
        struct Free{HANDLE process;void* pointer;~Free(){VirtualFreeEx(process,pointer,0,MEM_RELEASE);}} cleanup{process,remote};
        if(!WriteProcessMemory(process,remote,&row,sizeof(row),nullptr)||!send(list,LVM_GETITEMRECT,0,reinterpret_cast<LPARAM>(remote))||!ReadProcessMemory(process,remote,&row,sizeof(row),nullptr))throw Error("Cannot observe filtered signal row");
        RECT chart{};GetClientRect(canvas,&chart);POINT from{row.left+18,(row.top+row.bottom)/2},to{chart.right/3,chart.bottom/3};
        SetForegroundWindow(main);if(!ClientToScreen(list,&from)||!ClientToScreen(canvas,&to)||WindowFromPoint(from)!=list||WindowFromPoint(to)!=canvas||GetForegroundWindow()!=main)throw Blocked("Signals or chart covered during connector drag");
        if(!SetCursorPos(from.x,from.y))throw Blocked("Pointer unavailable");rec.action("Drag filtered PLC signal row onto empty chart");
        INPUT down{},up{};down.type=up.type=INPUT_MOUSE;down.mi.dwFlags=MOUSEEVENTF_LEFTDOWN;up.mi.dwFlags=MOUSEEVENTF_LEFTUP;
        if(SendInput(1,&down,sizeof(down))!=1)throw Blocked("Windows rejected mouse down");
        struct Release{INPUT up;bool active=true;~Release(){if(active)SendInput(1,&up,sizeof(up));}} release{up};
        Sleep(100);SetCursorPos(from.x+14,from.y);Sleep(150);SetCursorPos(to.x,to.y);Sleep(150);if(SendInput(1,&up,sizeof(up))!=1)throw Blocked("Windows rejected mouse release");release.active=false;
    }
    RECT treeRect(HWND tree,LRESULT item){
        if(!item)throw Error("Tree item missing");send(tree,TVM_ENSUREVISIBLE,0,item);
        // Common-control messages do not marshal pointers across processes. Allocate the RECT in the fixture process.
        RECT r{};static_assert(sizeof(item)<=sizeof(r));std::memcpy(&r,&item,sizeof(item));
        auto remote=VirtualAllocEx(process,nullptr,sizeof(r),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);if(!remote)throw Error("Cannot allocate tree observation buffer");
        struct Free{HANDLE process;void* pointer;~Free(){VirtualFreeEx(process,pointer,0,MEM_RELEASE);}} cleanup{process,remote};
        if(!WriteProcessMemory(process,remote,&r,sizeof(r),nullptr)||!send(tree,TVM_GETITEMRECT,TRUE,reinterpret_cast<LPARAM>(remote))||!ReadProcessMemory(process,remote,&r,sizeof(r),nullptr))throw Error("Cannot observe tree label rectangle");
        return r;
    }
    void treeClick(HWND tree,LRESULT item,const std::string& action,bool doubleClick=false){auto r=treeRect(tree,item);pointerClick(tree,{(r.left+r.right)/2,(r.top+r.bottom)/2},action,doubleClick);}
    void verifyTreeIcon(HWND tree,LRESULT item){
        auto r=treeRect(tree,item);POINT first{r.left-MulDiv(21,GetDpiForWindow(tree),96),r.top},last{r.left-1,r.bottom-1};
        ClientToScreen(tree,&first);ClientToScreen(tree,&last);auto dc=GetDC(nullptr);if(!dc)throw Blocked("Cannot observe desktop tree icon");
        int magenta=0,valid=0;for(int y=first.y;y<=last.y;++y)for(int x=first.x;x<=last.x;++x){auto color=GetPixel(dc,x,y);if(color==CLR_INVALID)continue;++valid;if(color==RGB(255,0,255))++magenta;}ReleaseDC(nullptr,dc);
        if(WindowFromPoint(first)!=tree||WindowFromPoint(last)!=tree||!valid)throw Blocked("Tree icon observation covered or unavailable");
        check("Visible tree icon has no magenta key pixels","0 magenta pixels",std::to_string(magenta)+" / "+std::to_string(valid),magenta==0);
    }
    POINT paintedPin(unsigned object,unsigned field,bool output,const char* name,bool label=false){
        auto canvas=control(418);LRESULT at=0;
        until([&]{at=send(canvas,queryPaintedPin,pinQuery(field,output,label),object);return at!=0;},
              std::string("painted pin ")+name);
        return {LONG(LOWORD(at))-1,LONG(HIWORD(at))-1};
    }
    void chartPin(unsigned object,unsigned field,bool output,const char* name,bool label=false){
        pointerClick(control(418),paintedPin(object,field,output,name,label),std::string("Click chart ")+name);
    }
    void verifyWireInk(bool connected){
        auto a=paintedPin(0,0,true,"Source.Y"),b=paintedPin(1,0,false,"Sum.X1");
        POINT center{(a.x+b.x)/2,(a.y+b.y)/2};auto canvas=control(418);
        if(!ClientToScreen(canvas,&center))throw Error("Cannot locate wire sample on desktop");
        int green=0;
        until([&]{
            POINT low{center.x-4,center.y-4},high{center.x+4,center.y+4};
            if(WindowFromPoint(low)!=canvas||WindowFromPoint(high)!=canvas||WindowFromPoint(center)!=canvas)
                throw Blocked("Another window covers the chart sample");
            auto dc=GetDC(nullptr);if(!dc)throw Blocked("Cannot read the visible desktop");
            green=0;int valid=0;
            for(int y=-4;y<=4;++y)for(int x=-4;x<=4;++x){
                auto color=GetPixel(dc,center.x+x,center.y+y);if(color==CLR_INVALID)continue;
                ++valid;int g=GetGValue(color);if(g-int(GetRValue(color))>30&&g-int(GetBValue(color))>22)++green;
            }
            ReleaseDC(nullptr,dc);if(valid!=81)throw Blocked("Window pixel read was incomplete");
            return connected?green>=2:green==0;
        },connected?"visible signal wire at route midpoint":"empty route midpoint");
        check("Chart pixel sample",connected?"At least two green wire pixels":"No wire pixels",
              std::to_string(green)+" green pixels of 81 at screen ("+std::to_string(center.x)+","+std::to_string(center.y)+")",true);
    }
    void click(int id){
        auto h=control(id);until([&]{return IsWindowEnabled(h)&&IsWindowEnabled(main);},"enabled button "+utf8(caption(h)));
        if(!IsWindowVisible(h)){
            // The SIMIT layout reaches this command from the menu, tree or toolbar icon instead of a visible text button.
            mark();rec.action("Invoke "+utf8(caption(h))+" ["+std::to_string(id)+"]");post(main,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(h));
            trace("Button handler entered ["+std::to_string(id)+"]");rec.clicked[rec.app].insert(id);return;}
        RECT b{};GetClientRect(h,&b);mark();pointerClick(h,{b.right/2,b.bottom/2},"Click "+utf8(caption(h)));
        trace("Button handler entered ["+std::to_string(id)+"]");rec.clicked[rec.app].insert(id);
    }
    std::string caseId()const{return suite[rec.current].id;}
    void evidence(const char* label){
        auto file=fs::path("..")/(caseId()+"-"+label+".bmp");capture(file);
        if(!fs::exists(file)||fs::file_size(file)<=sizeof(BITMAPFILEHEADER)+sizeof(BITMAPINFOHEADER))throw Error("Could not save window capture "+file.string());
        rec.detail<<"<p><a href='../"<<file.filename().string()<<"'>"<<label<<"</a></p>";
    }
    void menu(int id){
        bool exists=false;std::function<void(HMENU)> scan=[&](HMENU m){for(int i=0;i<GetMenuItemCount(m);++i){if(auto sub=GetSubMenu(m,i))scan(sub);else if(GetMenuItemID(m,i)==unsigned(id))exists=true;}};
        scan(GetMenu(main));if(!exists)throw Error("Menu command missing: "+std::to_string(id));mark();
        wchar_t label[160]{};GetMenuStringW(GetMenu(main),id,label,160,MF_BYCOMMAND);
        rec.action("Choose "+utf8(label)+" ["+std::to_string(id)+"]");post(main,WM_COMMAND,id);
    }
    void trace(std::string token,unsigned ms=5000){
        std::string observed;until([&]{std::ifstream f(logfile,std::ios::binary);if(!f)return false;f.seekg(static_cast<std::streamoff>(logOffset));std::string line;while(std::getline(f,line))if(line.find(token)!=line.npos){observed=line;return true;}return false;},"new trace event "+token,ms);
        rec.write("Trace records "+token,token,observed,true);
    }
    HWND dialog(std::wstring title,LPCWSTR klass=L"HydraDockedForm"){
        // Named prompts are tables docked in the window; only the system file pickers are separate windows.
        HWND h{};until([&]{h=title.empty()?window(klass,title):FindWindowExW(main,nullptr,L"HydraDockedForm",title.c_str());return h!=nullptr;},"dialog "+utf8(title));rec.action("Observe "+utf8(caption(h)));return h;
    }
    // Changes one table cell through the same in-place editor a click opens.
    void cellValue(UINT open,int row,int column,bool general,const std::wstring& s){
        post(main,open,WPARAM(row),open==WM_APP+23?MAKELPARAM(column,general):LPARAM(column));
        HWND editor{};until([&]{editor=GetDlgItem(main,CELLEDITOR);return editor!=nullptr;},"cell editor");
        if(_wcsicmp(cls(editor).c_str(),L"ComboBox")==0){auto i=send(editor,CB_FINDSTRINGEXACT,WPARAM(-1),(LPARAM)s.c_str());if(i==CB_ERR)throw Error("Missing choice "+utf8(s));send(editor,CB_SETCURSEL,i);}
        else send(editor,WM_SETTEXT,0,(LPARAM)s.c_str());
        rec.action("Set cell "+std::to_string(column+1)+" = "+utf8(s));post(editor,WM_KEYDOWN,VK_RETURN);
        until([&]{return !IsWindow(editor);},"cell to close");
    }
    void tagCell(int column,const std::wstring& s){cellValue(WM_APP+22,0,column,false,s);}
    void varCell(int row,int column,const std::wstring& s){cellValue(WM_APP+23,row,column,false,s);}
    void value(HWND h,int index,const std::wstring& s){
        auto field=GetDlgItem(h,1000+index);if(!field)throw Error("Missing form field "+std::to_string(index));
        if(_wcsicmp(cls(field).c_str(),L"ComboBox")==0){auto i=send(field,CB_FINDSTRINGEXACT,WPARAM(-1),(LPARAM)s.c_str());if(i==CB_ERR)throw Error("Missing choice "+utf8(s));send(field,CB_SETCURSEL,i);}
        else send(field,WM_SETTEXT,0,(LPARAM)s.c_str());
        rec.action("Set field "+std::to_string(index+1)+" = "+utf8(s));
    }
    void dismiss(HWND h,int id=IDOK){
        auto button=GetDlgItem(h,id);if(!button)throw Error("Missing dialog action "+std::to_string(id));
        rec.action("Click "+utf8(caption(button)));post(button,BM_CLICK);
        until([&]{return !IsWindow(h);},"dialog to close");
    }
    void cancelFile(){auto h=dialog(L"",L"#32770");dismiss(h,IDCANCEL);}
    void file(const fs::path& path){
        auto h=dialog(L"",L"#32770");HWND editor{};
        for(auto child:children(h)){
            if(!IsWindowVisible(child)||_wcsicmp(cls(child).c_str(),L"Edit")!=0)continue;
            if(GetDlgCtrlID(child)==0x480){editor=child;break;}
            for(HWND up=GetParent(child);up&&up!=h;up=GetParent(up))if(GetDlgCtrlID(up)==0x47c){editor=child;break;}
            if(editor)break;
        }
        if(!editor)throw Error("File name field missing");
        auto full=fs::absolute(path).wstring();send(editor,WM_SETTEXT,0,(LPARAM)full.c_str());
        rec.action("Choose "+utf8(path.filename().wstring()));dismiss(h);
    }
    std::string draft(){return utf8(caption(control(415)));}
    void contains(int id,std::wstring value){auto h=control(id);until([&]{return caption(h).find(value)!=std::wstring::npos;},"field contains "+utf8(value));auto s=utf8(caption(h));rec.write("Document or status contains "+utf8(value),utf8(value),s.substr(0,1200),true);}
    void count(int id,UINT msg,int expected){auto h=control(id);until([&]{return send(h,msg)==expected;},"control "+std::to_string(id)+" count "+std::to_string(expected));rec.write("Item count "+std::to_string(id),std::to_string(expected),std::to_string(send(h,msg)),true);}
    void view(int id,bool shown){expect("Control "+std::to_string(id)+(shown?" visible":" hidden"),[&]{return bool(IsWindowVisible(control(id)))==shown;},shown?"visible":"hidden");}
    void devPage(int page){
        auto nav=control(DEVNAV);rec.action("Select component page "+std::to_string(page+1));
        check("Component navigation native tree","SysTreeView32",utf8(cls(nav)),_wcsicmp(cls(nav).c_str(),L"SysTreeView32")==0);
        // Pages as in the CTE tree: 0 General, 1 Connectors, 2 Cyclic calculation, 3..5 Basic symbol / Link / Operating window, 6 raw definition.
        if(page==6){menu(RAWDEF);view(415,true);view(SOURCEGUTTER,false);return;}
        auto child=[&](LRESULT parent,int index){auto item=send(nav,TVM_GETNEXTITEM,TVGN_CHILD,parent);for(int i=0;i<index&&item;++i)item=send(nav,TVM_GETNEXTITEM,TVGN_NEXT,item);return item;};
        auto root=send(nav,TVM_GETNEXTITEM,TVGN_ROOT);
        auto item=page<=1?child(root,page):page==2?child(child(root,3),2):child(child(root,4),page-3);
        if(!item)throw Error("Component navigation page not found");treeClick(nav,item,"Select actual component navigation page "+std::to_string(page+1));
        view(page==0?DEVFORM:page==1?DEVGRID:page==2?417:420,true);
        view(SOURCEGUTTER,page==2);
    }
    void taskPage(int page){
        // Old task tab numbers mapped to the SIMIT cards on the right edge: 0 Components, 1 Signals, 4 Controls, 5 Graphic.
        // Page 3 (the PLC tab) no longer exists; its commands are reached from the Couplings tree, so nothing is selected.
        rec.action("Select task card for page "+std::to_string(page+1));if(page==3)return;
        const int card=page==0?0:page==1?6:page==4?1:page==5?3:page==6?2:0;send(main,WM_APP+31,WPARAM(card));
        view(page==1?SIGNALTABLE:LIBLIST,true);
    }
    void contextMenu(int id,int command){
        auto h=control(id);rec.action("Open keyboard context menu");
        post(h,WM_CONTEXTMENU,(WPARAM)h,MAKELPARAM(-1,-1));HWND menuWindow{};
        until([&]{menuWindow=window(L"#32768");return menuWindow!=nullptr;},"native context menu");
        auto menu=reinterpret_cast<HMENU>(send(menuWindow,0x01E1)); // MN_GETHMENU
        auto flags=GetMenuState(menu,command,MF_BYCOMMAND);
        check("Context has enabled action",std::to_string(command),std::to_string(flags),flags!=UINT(-1)&&!(flags&MF_GRAYED));
        post(main,WM_CANCELMODE);until([&]{return !IsWindowVisible(menuWindow);},"context menu dismissal");
    }
    void capture(const fs::path& path)const{
        HWND target=GetLastActivePopup(main);if(!IsWindowVisible(target))target=main;
        RECT rect{};GetWindowRect(target,&rect);int w=rect.right-rect.left,h=rect.bottom-rect.top;
        if(w<=0||h<=0||w>10000||h>10000)return;
        HDC screen=GetDC(target);HDC dc=CreateCompatibleDC(screen);
        BITMAPINFO info{};auto& hdr=info.bmiHeader;hdr.biSize=sizeof(hdr);hdr.biWidth=w;hdr.biHeight=-h;hdr.biPlanes=1;hdr.biBitCount=32;hdr.biCompression=BI_RGB;
        void* bits{};auto bmp=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(dc&&bmp){auto previous=SelectObject(dc,bmp);
            DWORD_PTR result{};auto responsive=SendMessageTimeoutW(target,WM_NULL,0,0,SMTO_ABORTIFHUNG,300,&result);
            if(responsive&&PrintWindow(target,dc,2)){GdiFlush();BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(hdr);file.bfSize=file.bfOffBits+w*h*4;
                std::ofstream out(path,std::ios::binary);out.write((char*)&file,sizeof(file));out.write((char*)&hdr,sizeof(hdr));out.write((char*)bits,std::streamsize(w)*h*4);}
            SelectObject(dc,previous);}
        if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);ReleaseDC(target,screen);
    }
    void openCompanion(int command,bool graph){
        menu(command);trace("Opened viewer PID ");auto log=readIf(logfile);std::string prefix="Opened viewer PID ";auto where=log.rfind(prefix);
        if(where==log.npos)throw Error("Viewer process not identified");auto viewerPid=std::stoul(log.substr(where+prefix.size()));HWND viewer=nullptr;
        until([&]{for(HWND h=GetTopWindow(nullptr);h;h=GetWindow(h,GW_HWNDNEXT)){DWORD id{};GetWindowThreadProcessId(h,&id);if(id==viewerPid&&cls(h)==L"HydraTraceMonitor"&&IsWindowVisible(h)){viewer=h;return true;}}return false;},"separate HydraTrace window");
        check("Viewer opens independently","Distinct process, enabled host window",std::to_string(viewerPid),viewerPid!=pid&&IsWindowEnabled(main));
        if(graph)expect("Viewer receives live trend",[&]{auto text=caption(GetDlgItem(viewer,hydra::monitor::status));return text.find(L"samples")!=text.npos&&text.find(L"|   0 samples")==text.npos;},"Session trend contains samples");
        else expect("Viewer reads host log",[&]{return send(GetDlgItem(viewer,hydra::monitor::records),LVM_GETITEMCOUNT)>0;},"Session events visible");
        closeOwned(viewer);
    }
    void closeOwned(HWND h){post(h,WM_CLOSE);until([&]{return !IsWindow(h);},"viewer closes");}
    void finish(){
        post(main,WM_CLOSE);auto end=GetTickCount64()+10000;HWND answered{};
        while(WaitForSingleObject(process,30)==WAIT_TIMEOUT&&GetTickCount64()<end){
            auto prompt=window(L"#32770",L"Unsaved changes");
            if(prompt&&prompt!=answered){rec.action("Discard the disposable draft and close");post(GetDlgItem(prompt,IDYES),BM_CLICK);answered=prompt;}
        }
        DWORD code=STILL_ACTIVE;GetExitCodeProcess(process,&code);
        check("Exit cleanly","0",std::to_string(code),code==0);
    }
};
void diagnostics(Session& s){
    namespace view=hydra::monitor;
    auto path=fs::absolute("exports/trace-source.log");
    std::ofstream(path)<<"12:00\t1\tINFO\tApplication\tStarted\n12:01\t2\tERROR\tChart\tTest error\n";
    s.menu(view::openLog);s.file(path);s.count(view::records,LVM_GETITEMCOUNT,2);
    auto filter=s.control(view::filter);send(filter,CB_SETCURSEL,4);send(s.main,WM_COMMAND,MAKEWPARAM(view::filter,CBN_SELCHANGE),(LPARAM)filter);s.count(view::records,LVM_GETITEMCOUNT,1);
    auto search=s.control(view::query);send(search,WM_SETTEXT,0,(LPARAM)L"unmatched");s.count(view::records,LVM_GETITEMCOUNT,0);send(search,WM_SETTEXT,0,(LPARAM)L"");s.count(view::records,LVM_GETITEMCOUNT,1);
    s.menu(view::exportView);s.file("exports/filtered.log");auto output=readIf("exports/filtered.log");s.check("Filtered export","Only error event",output,output.find("Test error")!=output.npos&&output.find("Started")==output.npos);
    s.menu(view::pauseUpdates);s.contains(view::status,L"paused");std::ofstream(path,std::ios::app)<<"12:02\t3\tERROR\tChart\tAnother error\n";s.count(view::records,LVM_GETITEMCOUNT,1);
    s.menu(view::pauseUpdates);s.count(view::records,LVM_GETITEMCOUNT,2);s.menu(view::clearView);s.count(view::records,LVM_GETITEMCOUNT,0);
    std::ofstream("exports/viewer.csv")<<"time_s,value\n0,2\n0.1,4\n";s.menu(view::openTrend);s.file("exports/viewer.csv");s.view(view::records,false);s.contains(view::status,L"2 samples");
    s.menu(view::logs);s.view(view::records,true);s.menu(view::graph);s.view(view::records,false);
}
void playbackMenu(Session& s){
    s.menu(TESTSELECT);auto panel=s.dialog(L"Testing | Visible desktop playback",L"HydraTestPlayback");
    auto item=[&](int id){auto h=GetDlgItem(panel,id);if(!h)throw Error("Playback control missing");return h;};
    auto list=item(1),speed=item(2),status=item(6);
    auto press=[&](int id){post(item(id),BM_CLICK);};
    auto checked=[&](int row){return (send(list,LVM_GETITEMSTATE,row,LVIS_STATEIMAGEMASK)>>12)==2;};
    press(10);s.expect("Clear selection unchecks every scenario",[&]{for(int i=0;i<int(hydra::desktop::suite.size());++i)if(checked(i))return false;return true;},"No scenarios checked");
    press(3);s.expect("Empty selection gives feedback",[&]{return caption(status).find(L"at least one")!=std::wstring::npos;},"Run asks for a selection");
    press(9);s.expect("Select all checks every scenario",[&]{for(int i=0;i<int(hydra::desktop::suite.size());++i)if(!checked(i))return false;return true;},"All scenarios checked");
    press(10);s.until([&]{return !checked(0);},"cleared checkboxes");
    int viewer=0;while(viewer<int(hydra::desktop::suite.size())&&std::string_view(hydra::desktop::suite[viewer].app)!="HydraTrace")++viewer;
    send(list,WM_KEYDOWN,VK_HOME);for(int i=0;i<viewer;++i)send(list,WM_KEYDOWN,VK_DOWN);send(list,WM_KEYDOWN,VK_SPACE);
    s.expect("Only the viewer scenario is selected",[&]{for(int i=0;i<int(hydra::desktop::suite.size());++i)if(checked(i)!=(i==viewer))return false;return true;},"One HydraTrace case checked");
    send(speed,CB_SETCURSEL,0);press(3);s.until([&]{return IsWindowEnabled(item(4));},"runner started");
    s.until([&]{return IsWindowEnabled(item(5));},"selected case finished and report enabled",90000);
    s.check("Selected run passed","Passed",utf8(caption(status)),caption(status).starts_with(L"Passed"));
    auto runs=fs::path("../controller-host/TestResults");auto first=fs::directory_iterator(runs);if(first==fs::directory_iterator{})throw Error("Playback report directory is missing");auto folder=first->path();
    auto report=readIf(folder/"report.html");s.check("Report includes selected case only","HydraTrace case and no plant editing case",report,report.find("Diagnostic filters")!=report.npos&&report.find("Plant editing")==report.npos);
    send(speed,CB_SETCURSEL,2);press(3);s.until([&]{return IsWindowEnabled(item(4));},"second run started");press(4);
    s.until([&]{return caption(status).starts_with(L"Stopped");},"cancelled run completed",30000);
    s.check("Stop restores selection controls","Run enabled, Stop disabled",utf8(caption(status)),IsWindowEnabled(item(3))&&!IsWindowEnabled(item(4)));
    post(panel,WM_CLOSE);
}
void pinClicks(Session& s){
    auto path=fs::path("exports/PinFixture.hplant");
    hydra::write(path,"object Source Constant -1 -1 40 60\nobject Sum ADD -1 -1 260 60\nparam Source Value 7\n");
    s.click(OPEN);s.file(path);s.contains(415,L"param Source Value 7");s.verifyWireInk(false);
    s.chartPin(0,0,true,"Source.Y");s.contains(414,L"From Source.Y");s.chartPin(1,0,false,"Sum.X1");s.contains(415,L"signal Source Y Sum X1");s.verifyWireInk(true);
    s.chartPin(1,1,false,"Sum.X2 label",true);s.contains(414,L"From Sum.X2");s.chartPin(0,0,true,"Source.Y");s.contains(415,L"signal Source Y Sum X2");
    s.evidence("wired-chart");auto before=s.draft();s.chartPin(1,1,false,"Sum.X2");s.contains(414,L"From Sum.X2");s.chartPin(1,0,false,"Sum.X1");s.contains(414,L"one output");send(s.control(418),WM_KEYDOWN,VK_ESCAPE);
    s.check("Incompatible click preserves both wires","Draft identical after two input pins",s.draft(),before==s.draft());
    s.click(UNDO);s.trace("Undo offline edit");s.check("Undo removes second wire","One signal",s.draft(),hydra::parsePlant(s.draft()).signals.size()==1);
    s.click(REDO);s.contains(415,L"signal Source Y Sum X2");s.chartPin(0,0,true,"Source.Y");s.contains(414,L"From Source.Y");send(s.control(418),WM_KEYDOWN,VK_ESCAPE);
    s.chartPin(1,0,false,"Sum.X1");s.contains(414,L"From Sum.X1");send(s.control(418),WM_KEYDOWN,VK_ESCAPE);
    auto savedPath=fs::path("exports")/(s.caseId()+"-connected.hplant");s.click(SAVE);s.file(savedPath);s.trace("Saved offline");
    auto saved=hydra::parsePlant(hydra::read(savedPath));
    s.check("Saved plant contains both connections","Source.Y drives Sum.X1 and Sum.X2",hydra::serialize(saved),
        saved.signals.size()==2&&std::all_of(saved.signals.begin(),saved.signals.end(),[](auto& link){return link.a=="Source"&&link.pa=="Y"&&link.b=="Sum";})&&saved.signals[0].pb=="X1"&&saved.signals[1].pb=="X2");
    // Begin a real pin gesture on Main and finish it on a separate chart, using the tab control.
    auto crossPath=fs::path("exports/CrossChartPinFixture.hplant");
    hydra::write(crossPath,"chart Area/Receiver\nobject Source Constant -1 -1 40 60\nobject Sum ADD -1 -1 260 60\nplace Sum Area/Receiver\nparam Source Value 7\n");
    s.click(OPEN);s.file(crossPath);s.contains(415,L"place Sum Area/Receiver");
    auto tab=s.control(OFFTAB);s.count(OFFTAB,TCM_GETITEMCOUNT,2);
    s.chartPin(0,0,true,"Source.Y");s.contains(414,L"From Source.Y");
    send(tab,WM_KEYDOWN,VK_RIGHT);s.expect("Switch chart with pending wire",[&]{return send(tab,TCM_GETCURSEL)==1;},"Receiver selected");
    s.contains(414,L"From Source.Y");s.chartPin(1,0,false,"Sum.X1");s.contains(415,L"signal Source Y Sum X1");
    s.chartPin(1,1,false,"Sum.X2");send(tab,WM_KEYDOWN,VK_LEFT);s.expect("Return to source chart with pending wire",[&]{return send(tab,TCM_GETCURSEL)==0;},"Main selected");
    s.contains(414,L"From Sum.X2");s.chartPin(0,0,true,"Source.Y");s.contains(415,L"signal Source Y Sum X2");
    send(tab,WM_KEYDOWN,VK_RIGHT);s.expect("Select receiver chart",[&]{return send(tab,TCM_GETCURSEL)==1;},"Receiver selected");
    s.menu(CHARTRENAME);auto rename=s.dialog(L"Rename / move chart");s.value(rename,0,L"Process/Receiver");s.dismiss(rename);s.contains(415,L"place Sum Process/Receiver");
    auto cross=hydra::parsePlant(s.draft());s.check("Cross-chart wiring survives chart rename","Two signals and renamed chart",s.draft(),cross.signals.size()==2&&cross.objects[1].chart=="Process/Receiver");
    s.evidence("cross-chart-receiver");
    auto crossSave=fs::path("exports")/(s.caseId()+"-cross-chart.hplant");s.click(SAVE);s.file(crossSave);s.trace("Saved offline");
    auto reopened=hydra::parsePlant(hydra::read(crossSave));s.check("Cross-chart connections persist","Two signals and renamed chart",hydra::serialize(reopened),reopened.signals.size()==2&&reopened.objects[1].chart=="Process/Receiver");
}
void wireRuntime(Session& s){
    pinClicks(s);
    s.click(COMPILE);s.trace("Prepared revision ready",180000);s.click(LOAD);s.dismiss(s.dialog(L"Native deployment",L"#32770"),IDYES);s.trace("Activated ");
    s.click(VIEWSPLIT);s.menu(RAWTEXT);s.view(416,true);s.click(STEP);s.trace("Single step completed");s.contains(416,L"Sum.Y = 14");std::istringstream lines(utf8(caption(s.control(416))));
    std::string line,observed;bool correct=false;while(std::getline(lines,line)){std::istringstream row(line);unsigned idx;std::string field,equals;double value;
        if(row>>idx>>field>>equals>>value&&field=="Sum.Y"&&equals=="="){observed=line;correct=value==14;break;}}
    s.check("Deployed ADD output","Sum.Y equals 14",observed,correct);s.evidence("online-sum");

}
void plantDocuments(Session& s){
    s.check("Maximized startup","maximized",IsZoomed(s.main)?"maximized":"restored",IsZoomed(s.main)!=FALSE);
    s.expect("Start disabled before deployment",[&]{return !IsWindowEnabled(s.control(START));},"Start disabled");
    s.openCompanion(TRACEOPEN,false);s.click(NEW);s.trace("New offline draft");
    s.click(OPEN);s.file("Examples/Signals.hplant");s.contains(415,L"SourceA");
    s.click(REFRESH);s.trace("Offline chart refreshed: 5 objects");
    s.click(SAVE);fs::path path="exports/signals.hplant";s.file(path);s.trace("Saved offline");
    s.check("File round-trip","5 objects","read back saved .hplant",hydra::parsePlant(hydra::read(path)).objects.size()==5);
    s.click(VIEWON);s.view(419,true);s.view(418,false);s.click(VIEWSPLIT);s.view(418,true);s.view(419,true);s.click(VIEWOFF);s.view(419,false);
    s.click(FITVIEW);s.contextMenu(418,FITVIEW);
    s.click(PLANTWIRE);s.contains(PLANTWIRE,L"ON");s.click(PLANTWIRE);s.trace("Wiring tool disabled");
    s.click(CHARTADD);auto f=s.dialog(L"New chart");s.value(f,0,L"Area/Test");s.dismiss(f);s.trace("Created Area/Test");s.count(OFFTAB,TCM_GETITEMCOUNT,2);
    s.click(UNDO);s.count(OFFTAB,TCM_GETITEMCOUNT,1);s.click(REDO);s.count(OFFTAB,TCM_GETITEMCOUNT,2);
    s.click(PLANTMEDIA);f=s.dialog(L"Plant medium and simulation step");s.value(f,2,L"0");post(GetDlgItem(f,IDOK),BM_CLICK);
    s.expect("Invalid step keeps the form open with a range error",[&]{return IsWindowVisible(f)&&caption(GetDlgItem(f,990)).find(L"Step")!=std::wstring::npos;},"field-specific validation shown");s.dismiss(f,IDCANCEL);auto draft=hydra::parsePlant(s.draft());s.check("Invalid step preserves accepted draft","0.1",std::to_string(draft.dt),draft.dt==.1);
    s.click(PLANTMEDIA);f=s.dialog(L"Plant medium and simulation step");s.value(f,2,L"0.25");s.dismiss(f);s.trace("Offline medium / step updated");s.contains(415,L"step 0.25");
    s.click(ADD);f=s.dialog(L"Insert offline object");s.value(f,0,L"Constant");s.value(f,1,L"TestSource");s.dismiss(f);s.trace("Added offline object TestSource");
    s.click(PLANTPROPERTY);f=s.dialog(L"Offline object properties");s.value(f,3,L"9");s.dismiss(f);s.contains(415,L"param TestSource Value 9");
    s.menu(OBJECTCOPY);s.menu(OBJECTPASTE);s.contains(415,L"TestSource_Copy1");
    s.click(REMOVE);s.dismiss(s.dialog(L"Remove offline object",L"#32770"),IDYES);s.trace("Removed offline object TestSource_Copy1");
    s.expect("Copy removed from draft",[&]{return s.draft().find("TestSource_Copy1")==std::string::npos;},"copy absent");
    s.click(UNDO);s.contains(415,L"TestSource_Copy1");s.click(REDO);s.trace("Redo offline edit");
    // Make and break a signal link through both endpoint dialogs.
    s.click(ADD);f=s.dialog(L"Insert offline object");s.value(f,0,L"ADD");s.value(f,1,L"TestSink");s.dismiss(f);s.trace("Added offline object TestSink");
    for(int id:{PLANTLINK,PLANTUNLINK}){
        s.click(id);f=s.dialog(id==PLANTLINK?L"Connect offline endpoints":L"Disconnect offline endpoints");
        s.value(f,0,L"signal");s.value(f,1,L"TestSource");s.value(f,2,L"TestSink");s.dismiss(f);f=s.dialog(L"Select connectors");s.value(f,0,L"Y");s.value(f,1,L"X1");s.dismiss(f);
        s.trace(id==PLANTLINK?"Connected TestSource.Y":"Disconnected TestSource.Y");
        bool connected=s.draft().find("signal TestSource Y TestSink X1")!=std::string::npos;
        s.check("Signal topology",id==PLANTLINK?"linked":"disconnected",connected?"linked":"disconnected",connected==(id==PLANTLINK));}
    s.click(NEW);f=s.dialog(L"Unsaved changes",L"#32770");s.dismiss(f,IDNO);s.contains(415,L"TestSink");
    s.taskPage(1);s.expect("Signals tab populated",[&]{return send(s.control(SIGNALTABLE),LVM_GETITEMCOUNT)>0;},"rows present");
    s.taskPage(0);auto search=s.control(LIBSEARCH);send(search,WM_SETTEXT,0,(LPARAM)L"Constant");auto lib=s.control(LIBLIST);s.check("Component library native tree","SysTreeView32",utf8(cls(lib)),_wcsicmp(cls(lib).c_str(),L"SysTreeView32")==0);
    auto basic=send(lib,TVM_GETNEXTITEM,TVGN_ROOT);auto category=send(lib,TVM_GETNEXTITEM,TVGN_CHILD,basic);auto leaf=send(lib,TVM_GETNEXTITEM,TVGN_CHILD,category);
    s.check("Filtered Basic library has a category and component leaf","Tree hierarchy",leaf?"Found":"Missing",leaf!=0);s.treeClick(lib,leaf,"Select actual filtered library component");s.expect("Library leaf selected",[&]{return send(lib,TVM_GETNEXTITEM,TVGN_CARET)==leaf;},"Selected leaf");s.verifyTreeIcon(lib,leaf);s.contextMenu(LIBLIST,LIBEDIT);
    for(int page:{4,5}){s.taskPage(page);auto palette=s.control(LIBLIST);auto root=send(palette,TVM_GETNEXTITEM,TVGN_ROOT);auto group=send(palette,TVM_GETNEXTITEM,TVGN_CHILD,root);auto item=send(palette,TVM_GETNEXTITEM,TVGN_CHILD,group);s.check("Palette tree has real insertable leaf","Present",item?"Present":"Missing",item!=0);auto before=hydra::parsePlant(s.draft()).objects.size();s.treeClick(palette,item,"Insert standalone palette object using native mouse",true);s.expect("Palette insertion changes persisted draft",[&]{return hydra::parsePlant(s.draft()).objects.size()==before+1;},"One new chart object");}
    s.taskPage(0);
    s.check("Executable displays release identity","P170-SIMIT-01",utf8(caption(s.main)),caption(s.main).find(L"P170-SIMIT-01")!=std::wstring::npos);
}
void workspaceMatrix(Session& s){
    s.menu(EXAMPLE_SIGNAL);s.contains(415,L"SourceA");
    auto tree=s.control(NAV);auto root=send(tree,TVM_GETNEXTITEM,TVGN_ROOT);auto manager=send(tree,TVM_GETNEXTITEM,TVGN_CHILD,root);auto folder=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,manager);auto station=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,send(tree,TVM_GETNEXTITEM,TVGN_CHILD,folder)); /* first child is "New coupling" */
    s.treeClick(tree,manager,"Double-click project manager in navigation",true);s.view(PROJECTTABLE,true);s.view(418,false);s.click(VIEWOFF);s.view(418,true);
    root=send(tree,TVM_GETNEXTITEM,TVGN_ROOT);manager=send(tree,TVM_GETNEXTITEM,TVGN_CHILD,root);folder=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,manager);station=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,send(tree,TVM_GETNEXTITEM,TVGN_CHILD,folder)); /* first child is "New coupling" */s.treeClick(tree,station,"Double-click station in project navigation",true);s.view(TAGTABLE,true);s.view(418,false);s.click(TAGCLOSE);s.view(418,true);
    // Existing editor windows remain reachable by native tab keyboard navigation.
    s.count(EDITORTABS,TCM_GETITEMCOUNT,2);auto tabs=s.control(EDITORTABS);
    send(tabs,WM_KEYDOWN,VK_RIGHT);s.view(PROJECTTABLE,true);s.view(418,false);
    send(tabs,WM_KEYDOWN,VK_LEFT);s.view(418,true);s.view(PROJECTTABLE,false);
    send(tabs,WM_KEYDOWN,VK_RIGHT);s.view(PROJECTTABLE,true);s.click(EDITORCLOSE);s.view(418,true);s.count(EDITORTABS,TCM_GETITEMCOUNT,1);
    auto portalDraft=s.draft();s.click(PORTAL);s.view(PORTALNEW,true);s.view(418,false);s.click(PORTALPROJECT);s.view(418,true);
    s.check("Portal navigation preserves offline plant","Identical draft",s.draft(),s.draft()==portalDraft);
    s.click(TOGGLEPROPERTIES);s.view(INSPECTOR,false);s.click(TOGGLEPROPERTIES);s.view(INSPECTOR,true);
    s.click(PORTAL);s.click(PORTALNEW);s.expect("Portal creates an empty plant",[&]{return hydra::parsePlant(s.draft()).objects.empty();},"No objects");
    s.click(PORTAL);s.click(PORTALOPEN);s.file("Examples/Signals.hplant");s.contains(415,L"SourceA");
    for(auto [action,file]:std::initializer_list<std::pair<int,const char*>>{{PORTALCONNECTORS,"Examples/PLCConnectors.hplant"},{PORTALCONTROLS,"Examples/ControlsAndGraphics.hplant"},{PORTALCHEM,"Examples/ChemBasic.hplant"},{PORTALTHERMAL,"Examples/ThermalMixing.hplant"},{PORTALPLC,"Examples/VirtualPLC.hplant"},{PORTALSIGNAL,"Examples/Signals.hplant"}}){
        s.click(PORTAL);s.click(action);auto expected=hydra::serialize(hydra::parsePlant(hydra::read(file)));
        s.expect("Portal opens the requested working example",[&]{return hydra::serialize(hydra::parsePlant(s.draft()))==expected;},file);
    }

    for(int from:{VIEWOFF,VIEWON,VIEWSPLIT})for(int to:{VIEWOFF,VIEWON,VIEWSPLIT}){
        s.click(from);s.view(418,from!=VIEWON);s.view(419,from!=VIEWOFF);
        s.click(to);s.view(418,to!=VIEWON);s.view(419,to!=VIEWOFF);
        s.check("View transition preserves model","Five offline objects","Parsed draft after "+std::to_string(from)+" to "+std::to_string(to),hydra::parsePlant(s.draft()).objects.size()==5);
    }
    s.click(VIEWOFF);s.view(418,true);
    auto before=s.draft();s.click(PLANTMEDIA);auto f=s.dialog(L"Plant medium and simulation step");s.value(f,2,L"0.3");s.dismiss(f,IDCANCEL);
    s.check("Cancel preserves source bytes","Original draft",s.draft().substr(0,200),before==s.draft());
    auto chart=s.control(418);RECT area{};GetClientRect(chart,&area);
    // Example fitting positions the first object at (16,16) logical chart units.
    int px=MulDiv(20,GetDpiForWindow(chart),96);
    post(chart,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(px,px));post(chart,WM_LBUTTONUP,0,MAKELPARAM(px,px));
    s.expect("Selecting a chart object enables properties",[&]{return IsWindowEnabled(s.control(PLANTPROPERTY));},"Properties enabled");
    s.click(PLANTPROPERTY);f=s.dialog(L"Offline object properties");s.dismiss(f,IDCANCEL);
    post(chart,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(px,px));post(chart,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(px+45,px+25));post(chart,WM_LBUTTONUP,0,MAKELPARAM(px+45,px+25));
    s.expect("Dragging changes object coordinates",[&]{auto p=hydra::parsePlant(s.draft());return p.objects.front().x!=30||p.objects.front().y!=55;},"SourceA coordinates changed");
    s.click(UNDO);s.trace("Undo offline edit");
    s.check("Undo restores drag origin","30, 55","SourceA coordinates read from raw draft",[&]{auto p=hydra::parsePlant(s.draft());return p.objects.front().x==30&&p.objects.front().y==55;}());
    s.click(FITVIEW);s.menu(HELP);s.dismiss(s.dialog(L"",L"#32770"));
    // Observe the actual native context menu, then exercise its command dispatch.
    s.click(SAVE);s.file("exports/LibraryProject.hplant");s.trace("Saved offline");
    s.taskPage(0);s.contextMenu(LIBLIST,LIBCOPYUSED);post(s.main,WM_COMMAND,LIBCOPYUSED);s.dismiss(s.dialog(L"Project library",L"#32770"));
    auto local=fs::path("exports/LibraryProject.hplant.library");auto used=hydra::parsePlant(s.draft());bool complete=true;for(auto& o:used.objects)complete=complete&&fs::exists(local/o.type/(o.type+".hcomp"));s.check("Used definitions copied to actual project storage","Every used type has local metadata","Inspect sidecar",complete);
    s.click(SAVE);s.file("exports/LibraryProjectCopy.hplant");s.trace("Saved offline");s.check("Save As carries local sources","Constant source exists","Inspect cloned sidecar",fs::exists("exports/LibraryProjectCopy.hplant.library/Constant/Behaviour.hpp"));
    s.click(CHARTADD);f=s.dialog(L"New chart");s.value(f,0,L"CloseTest");s.dismiss(f);s.trace("Created CloseTest");s.count(OFFTAB,TCM_GETITEMCOUNT,2);
    s.contextMenu(OFFTAB,CHARTCLOSETAB);post(s.main,WM_COMMAND,CHARTCLOSETAB);s.count(OFFTAB,TCM_GETITEMCOUNT,1);s.check("Closing a chart tab preserves the chart","Two model charts","Read raw project",hydra::parsePlant(s.draft()).charts.size()==2);
    tree=s.control(NAV);root=send(tree,TVM_GETNEXTITEM,TVGN_ROOT);manager=send(tree,TVM_GETNEXTITEM,TVGN_CHILD,root);folder=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,manager);auto chartFolder=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,folder);auto newChart=send(tree,TVM_GETNEXTITEM,TVGN_CHILD,chartFolder);auto mainChart=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,newChart);auto closedChart=send(tree,TVM_GETNEXTITEM,TVGN_NEXT,mainChart);s.treeClick(tree,closedChart,"Reopen closed chart from navigation");s.count(OFFTAB,TCM_GETITEMCOUNT,2);
}
void staleDeployment(Session& s){
    s.menu(EXAMPLE_SIGNAL);s.contains(415,L"SourceA");
    s.click(COMPILE);s.trace("Prepared revision ready",180000);
    s.click(LOAD);s.dismiss(s.dialog(L"Native deployment",L"#32770"),IDNO);
    s.check("Declining native load keeps runtime offline","Start disabled","Start enabled="+std::to_string(IsWindowEnabled(s.control(START))),!IsWindowEnabled(s.control(START)));
    s.click(CHARTADD);auto f=s.dialog(L"New chart");s.value(f,0,L"Changes/AfterBuild");s.dismiss(f);s.trace("Created Changes/AfterBuild");
    s.click(LOAD);s.dismiss(s.dialog(L"Prepared revision",L"#32770"),IDNO);
    s.check("Declining stale build preserves draft and offline runtime","New chart retained, Start disabled",s.draft().substr(0,380),s.draft().find("Changes/AfterBuild")!=std::string::npos&&!IsWindowEnabled(s.control(START)));
    s.click(LOAD);s.dismiss(s.dialog(L"Prepared revision",L"#32770"),IDYES);s.dismiss(s.dialog(L"Native deployment",L"#32770"),IDYES);s.trace("Activated ");
    s.click(VIEWSPLIT);s.count(OFFTAB,TCM_GETITEMCOUNT,2);s.count(ONTAB,TCM_GETITEMCOUNT,1);
    s.click(COMPILE);s.trace("Prepared revision ready",180000);s.count(ONTAB,TCM_GETITEMCOUNT,1);
    s.click(LOAD);s.dismiss(s.dialog(L"Native deployment",L"#32770"),IDYES);s.trace("Activated ");s.count(ONTAB,TCM_GETITEMCOUNT,2);
}
void runtime(Session& s){
    s.menu(EXAMPLE_PLC);s.contains(415,L"object Ratio DIV");
    s.taskPage(3);s.click(COUPLINGEDITOR);s.view(TAGTABLE,true);s.view(418,false);s.count(TAGTABLE,LVM_GETITEMCOUNT,7);
    // The following tests operate the actual coupling editor before a module is loaded.
    s.click(TAGCONFIG);auto config=s.dialog(L"Local virtual PLC configuration");s.dismiss(config,IDCANCEL);
    s.click(TAGIMPORT);s.cancelFile();
    s.click(TAGCSVIMPORT);s.cancelFile();s.click(TAGCSVEXPORT);s.cancelFile();
    s.click(TAGADD);s.count(TAGTABLE,LVM_GETITEMCOUNT,8);send(s.control(TAGFILTER),WM_SETTEXT,0,(LPARAM)L"Tag1");s.count(TAGTABLE,LVM_GETITEMCOUNT,1);s.tagCell(0,L"FutureCommand");send(s.control(TAGFILTER),WM_SETTEXT,0,(LPARAM)L"FutureCommand");s.tagCell(2,L"BOOL");s.tagCell(1,L"100");s.contains(415,L"plctag FutureCommand command bool 100 - - 3");send(s.control(TAGFILTER),WM_SETTEXT,0,(LPARAM)L"");s.count(TAGTABLE,LVM_GETITEMCOUNT,8);
    s.click(TAGCLOSE);s.click(CHARTADD);auto blank=s.dialog(L"New chart");s.value(blank,0,L"ConnectorFixture");s.dismiss(blank);s.trace("Created ConnectorFixture");s.taskPage(1);
    send(s.control(SIGNALSEARCH),WM_SETTEXT,0,(LPARAM)L"FutureCommand");s.count(SIGNALTABLE,LVM_GETITEMCOUNT,1);s.dragSignalRowToBlankChart();
    s.expect("Actual signal drag creates independent command connector",[&]{auto p=hydra::parsePlant(s.draft());auto tag=std::find_if(p.plcTags.begin(),p.plcTags.end(),[](auto& t){return t.symbol=="FutureCommand";});return tag!=p.plcTags.end()&&hydra::tagBound(*tag)&&std::any_of(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==tag->mapping.object&&o.type=="PLCOutputConnector"&&o.chart=="ConnectorFixture";});},"Placed connector and persisted tag assignment");
    s.click(UNDO);s.click(UNDO);s.check("Undo connector and chart preserves unassigned tag","Three objects and original chart",s.draft(),hydra::parsePlant(s.draft()).objects.size()==3&&hydra::parsePlant(s.draft()).charts.size()==1);
    send(s.control(SIGNALSEARCH),WM_SETTEXT,0,(LPARAM)L"");s.taskPage(3);s.click(COUPLINGEDITOR);s.view(TAGTABLE,true);
    auto pendingFilter=s.control(TAGFILTER);send(pendingFilter,WM_SETTEXT,0,(LPARAM)L"FutureCommand");s.count(TAGTABLE,LVM_GETITEMCOUNT,1);send(s.control(TAGTABLE),WM_KEYDOWN,VK_HOME);s.expect("Unassigned tag selected",[&]{return IsWindowEnabled(s.control(TAGDELETE));},"Delete enabled for unassigned tag");s.click(TAGDELETE);send(pendingFilter,WM_SETTEXT,0,(LPARAM)L"");s.count(TAGTABLE,LVM_GETITEMCOUNT,7);
    auto filter=s.control(TAGFILTER);send(filter,WM_SETTEXT,0,(LPARAM)L"Sum_X1");s.count(TAGTABLE,LVM_GETITEMCOUNT,1);
    auto table=s.control(TAGTABLE);send(table,WM_KEYDOWN,VK_HOME);
    s.expect("Filtered tag selected",[&]{return IsWindowEnabled(s.control(TAGEDIT));},"Edit enabled for one tag");
    s.click(TAGEDIT);s.expect("Edit opens the symbol cell",[&]{return GetDlgItem(s.main,CELLEDITOR)!=nullptr;},"cell editor");post(GetDlgItem(s.main,CELLEDITOR),WM_KEYDOWN,VK_ESCAPE);
    s.click(TAGDELETE);s.count(TAGTABLE,LVM_GETITEMCOUNT,0);s.click(UNDO);s.count(TAGTABLE,LVM_GETITEMCOUNT,1);s.click(REDO);s.count(TAGTABLE,LVM_GETITEMCOUNT,0);
    s.click(TAGADD);s.count(TAGTABLE,LVM_GETITEMCOUNT,1);s.tagCell(0,L"Sum_X1");send(filter,WM_SETTEXT,0,(LPARAM)L"Sum_X1");s.tagCell(3,L"Sum.X1 [input]");s.contains(415,L"plctag Sum_X1 command real32 0 Sum X1 3");
    send(filter,WM_SETTEXT,0,(LPARAM)L"");s.count(TAGTABLE,LVM_GETITEMCOUNT,7);s.evidence("coupling-editor");
    s.click(COMPILE);s.trace("Prepared revision ready",180000);
    s.click(LOAD);s.dismiss(s.dialog(L"Native deployment",L"#32770"),IDYES);s.trace("Activated ");
    s.click(TAGAPPLY);s.trace("Applied project tag table to matching deployed revision");
    s.click(TAGSTART);s.trace("Listening on 127.0.0.1:1502");s.click(PLCSTOP);s.trace("Pending commands discarded");
    s.menu(PLCCLEAR);s.click(TAGCLOSE);s.view(418,true);
    s.click(VIEWSPLIT);s.view(419,true);s.menu(RAWTEXT);s.view(416,true);s.contains(416,L"Cycles: 0 |");
    s.click(STEP);s.contains(416,L"Cycles: 1 |");
    s.menu(SNAPCAPTURE);s.dismiss(s.dialog(L"Capture paused runtime snapshot"));s.trace("Captured Baseline");
    s.menu(TRENDSTART);s.dismiss(s.dialog(L"Record trend"));s.trace("Recording ");
    s.click(START);s.trace("Started/resumed");
    s.expect("Running prevents single-step",[&]{return !IsWindowEnabled(s.control(STEP));},"Step disabled");
    s.click(PAUSE);s.trace("Paused");
    s.openCompanion(TRENDSHOW,true);s.menu(TRENDSTOP);s.trace("Recording stopped");
    s.menu(TRENDEXPORT);s.file("exports/trend.csv");s.trace("Exported trend CSV");auto csv=readIf("exports/trend.csv");
    s.check("Trend contains committed samples","time_s,value and data",csv.substr(0,240),csv.find("time_s,value")!=csv.npos&&std::count(csv.begin(),csv.end(),'\n')>=2);
    s.menu(SNAPRESTORE);s.dismiss(s.dialog(L"Restore snapshot"));s.trace("Restored Baseline");
    s.menu(SNAPDELETE);s.dismiss(s.dialog(L"Delete snapshot"));s.trace("Deleted Baseline");
    s.menu(FORCEINPUT);s.dismiss(s.dialog(L"Override input (pause first)"));auto f=s.dialog(L"Set manual input override");s.value(f,0,L"7");s.dismiss(f);s.trace("manually overridden");
    s.menu(FORCERELEASE);s.dismiss(s.dialog(L"Release input override"));s.trace("Input override released");
    s.taskPage(3);s.click(PLCADD);s.dismiss(s.dialog(L"Mapping direction"),IDCANCEL);
    s.menu(PLCDEMO);s.expect("Example mapping rows loaded",[&]{return send(s.control(PLCTABLE),LVM_GETITEMCOUNT)>0;},"mapping table populated");
    s.click(PLCWRITE);s.dismiss(s.dialog(L"Test a local PLC command"));f=s.dialog(L"Queue command for next step");s.value(f,0,L"8");s.dismiss(f);s.trace("Local command queued");
    s.click(STEP);s.trace("Single step completed");s.contains(416,L"Sum.X1 = 8");
    s.click(RESET);s.contains(416,L"Cycles: 0 |");s.count(PLCTABLE,LVM_GETITEMCOUNT,0);
}
void sourceAssistance(Session& s){
    s.click(OPEN);s.file("Libraries/Hydraulics/Valve/Valve.hcomp");s.contains(415,L"name Valve");
    s.devPage(2);auto editor=s.control(417);
    send(editor,EM_SETSEL,WPARAM(-1),-1);send(editor,EM_REPLACESEL,TRUE,(LPARAM)L"\r\n// completion check p.Man");
    s.menu(SOURCECOMPLETE);auto list=s.dialog(L"",L"ListBox");
    auto n=send(list,LB_GETCOUNT);s.check("Filtered metadata suggestion","one matching Valve parameter",std::to_string(n),n==1);
    post(editor,WM_KEYDOWN,VK_RETURN);s.contains(417,L"p.ManualPosition");
    send(editor,EM_SETSEL,WPARAM(-1),-1);send(editor,EM_REPLACESEL,TRUE,(LPARAM)L" ctx");
    post(editor,WM_CHAR,L'.');list=s.dialog(L"",L"ListBox");
    s.check("Dot offers SDK members","at least 5 SDK suggestions",std::to_string(send(list,LB_GETCOUNT)),send(list,LB_GETCOUNT)>=5);
    auto before=caption(editor);post(editor,WM_KEYDOWN,VK_ESCAPE);
    s.expect("Escape dismisses completion",[&]{return !IsWindowVisible(list);},"completion hidden");
    s.check("Escape preserves source","Exact text retained","Compared UTF-16 source buffer",caption(editor)==before);
}
void templates(Session& s){
    for(auto [id,name]:{std::pair{EXAMPLE_HYDRAULIC,"Hydraulics"},std::pair{EXAMPLE_CHEM,"ChemBasic"},std::pair{EXAMPLE_THERMAL,"ThermalMixing"},std::pair{EXAMPLE_SIGNAL,"Signals"}}){
        s.menu(id);s.trace(std::string(name)+".hplant");auto p=hydra::parsePlant(s.draft());s.check("Example opens","Populated offline chart",std::to_string(p.objects.size())+" objects",!p.objects.empty());
    }
    s.menu(TEMPLATEEXPORT);s.file("exports/process.htpl");s.trace("Exported Main");
    s.menu(TEMPLATEIMPORT);s.file("exports/process.htpl");auto f=s.dialog(L"Insert chart template");s.value(f,0,L"Imported/Signals");s.value(f,1,L"FromTemplate");s.dismiss(f);s.trace("Inserted offline chart");
    auto p=hydra::parsePlant(s.draft());s.check("Template import duplicates internal routing","10 objects, 10 signal links",std::to_string(p.objects.size())+" objects, "+std::to_string(p.signals.size())+" signals",p.objects.size()==10&&p.signals.size()==10);
    s.menu(CHARTREMOVE);s.contains(414,L"Move or remove chart objects first");
    s.menu(GRIDTOGGLE);s.trace("Grid snap disabled");s.menu(GRIDTOGGLE);s.trace("Grid snap enabled");
    s.menu(LIBREFRESH);s.trace("component definitions available");
    s.menu(COMPONENTINFO);s.dismiss(s.dialog(L"Choose component"));s.dismiss(s.dialog(L"Component information",L"#32770"));
}
void enumAuthoring(Session& s){
    s.click(DEVOPENLIB);auto f=s.dialog(L"Edit library component");s.value(f,0,L"Valve");s.dismiss(f);s.trace("Opened editable library component Valve");
    s.menu(DEVDUPLIB);f=s.dialog(L"Edit library component");s.value(f,0,L"Valve");s.dismiss(f);f=s.dialog(L"Duplicate component");s.value(f,0,L"ValveAcceptance");s.dismiss(f);s.trace("Created editable duplicate ValveAcceptance");
    s.menu(DEVENUM);f=s.dialog(L"Choose parameter");s.value(f,0,L"Mode");s.dismiss(f);f=s.dialog(L"Configure parameter choices");s.value(f,0,L"2");s.dismiss(f);
    f=s.dialog(L"Edit labels by numeric code");s.value(f,0,L"Local");s.value(f,1,L"Remote");s.dismiss(f);f=s.dialog(L"Choose default value");s.value(f,0,L"Remote");s.dismiss(f);
    s.contains(415,L"choices Mode Local Remote");auto d=hydra::parseDefinition(s.draft());
    auto mode=std::find_if(d.params.begin(),d.params.end(),[](auto& f){return f.name=="Mode";});s.check("Choice persists numeric code","Remote = 1",mode==d.params.end()?"missing":std::to_string(mode->def),mode!=d.params.end()&&mode->def==1);
    s.click(SAVE);fs::create_directories("exports/valve");s.file("exports/valve/ValveAcceptance.hcomp");s.trace("Saved ");
    s.devPage(2);auto source=s.control(417);auto original=caption(source);
    send(source,WM_SETTEXT,0,(LPARAM)L"#error HydraSIM_desktop_negative_fixture\r\n");
    s.click(COMPILE);s.trace("Native build failed",180000);
    s.check("Failed compile does not publish","No library installation","Checked fixture Libraries/User/ValveAcceptance",!fs::exists("Libraries/User/ValveAcceptance"));
    send(source,WM_SETTEXT,0,(LPARAM)original.c_str());s.click(COMPILE);s.trace("Build result:",180000);
}
void component(Session& s){
    s.check("Maximized startup","maximized",IsZoomed(s.main)?"maximized":"restored",IsZoomed(s.main)!=FALSE);
    s.click(OPEN);s.file("Libraries/Standard/Constant/Constant.hcomp");s.contains(415,L"name Constant");
    s.click(NEW);s.trace("Created component draft NewComponent");
    // General page: the name is edited in place and applied when the field loses focus.
    s.devPage(0);{auto name=s.control(DEVFORM);send(name,WM_SETTEXT,0,(LPARAM)L"DesktopProbe");send(s.main,WM_COMMAND,MAKEWPARAM(DEVFORM,EN_KILLFOCUS),(LPARAM)name);}s.contains(415,L"name DesktopProbe");
    // Connectors grid: the last row is the "*" new row.
    s.devPage(1);s.click(DEVFIELD);s.count(DEVGRID,LVM_GETITEMCOUNT,2);s.varCell(0,3,L"OUT");s.varCell(0,1,L"Y");s.trace("Updated Y");
    s.click(DEVFIELD);s.count(DEVGRID,LVM_GETITEMCOUNT,3);s.varCell(0,1,L"Scratch");s.trace("Updated Scratch");
    send(s.control(DEVGRID),WM_KEYDOWN,VK_HOME);s.click(DEVREMOVE);s.trace("Deleted Scratch");s.count(DEVGRID,LVM_GETITEMCOUNT,2);
    s.devPage(2);s.contains(417,L"Runs every time slice");HWND f=nullptr;s.menu(SOURCEGOTO);f=s.dialog(L"Go to source line");s.value(f,0,L"1");s.dismiss(f);
    s.menu(SOURCEFIND);f=s.dialog(L"Find in C++ behaviour");s.value(f,0,L"slice");s.dismiss(f);
    DWORD a{},b{};send(s.control(417),EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
    s.check("Find selects token","5 UTF-16 characters",std::to_string(b-a),b-a==5);
    s.devPage(3);s.click(DEVVIEWADD);f=s.dialog(L"Vector primitive (coordinates 0..100)");s.value(f,2,L"10 10 40 30");s.dismiss(f);s.contains(415,L"visual basic rect 10 10 40 30");
    s.click(DEVVIEWEDIT);f=s.dialog(L"Select visualization");s.value(f,3,L"1");s.dismiss(f);f=s.dialog(L"Vector primitive (coordinates 0..100)");s.value(f,2,L"15 12 40 30");s.dismiss(f);s.contains(415,L"visual basic rect 15 12 40 30");
    s.click(DEVVIEWANCHOR);f=s.dialog(L"Connector anchor (0..100)");s.value(f,0,L"output.Y");s.value(f,2,L"100");s.value(f,3,L"50");s.value(f,4,L"50");s.dismiss(f);s.contains(415,L"anchor output.Y 100 50 50");
    s.click(DEVVIEWPREVIEW);s.dismiss(s.dialog(L"Select visualization"));auto preview=s.dialog(L"HydraSIM | basic | DesktopProbe",L"HydraVisualPreview");s.closeOwned(preview);
    s.click(DEVVIEWREMOVE);f=s.dialog(L"Select visualization");s.value(f,3,L"1");s.dismiss(f);
    s.expect("Removed shape no longer serialized",[&]{return s.draft().find("visual basic rect")==std::string::npos;},"basic rectangle absent");
    for(int page:{4,5,6})s.devPage(page);
    s.click(REFRESH);s.trace("Definition valid: DesktopProbe");
    s.click(SAVE);s.file("exports/DesktopProbe.hcomp");s.trace("Saved ");
    auto source=readIf("exports/Behaviour.simit");s.check("Saved behaviour retains separate lines","at least four lines",source,std::count(source.begin(),source.end(),'\n')>=4);
    s.click(COMPILE);s.trace("Build result:",180000);
    s.menu(DEVTEST);s.trace("Build result:",180000);
    s.click(PUBLISH);s.trace("Published DesktopProbe",180000);
    s.check("Published binary and source","definition, behaviour and DLL","inspect isolated library",fs::exists("Libraries/User/DesktopProbe/DesktopProbe.dll")&&fs::exists("Libraries/User/DesktopProbe/DesktopProbe.hcomp")&&fs::exists("Libraries/User/DesktopProbe/Behaviour.simit"));
}
}
int runDesktop(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(!fs::exists(".acceptance-fixture")||fs::current_path().filename()!="fixture")throw Error("Launch the desktop suite with run-tests.cmd");
    fs::create_directories("exports");
    Record r("../desktop.jsonl");r.timeline<<"HydraSIM 0.13.0 | "<<
#ifdef _DEBUG
        "Debug"
#else
        "Release"
#endif
        <<" | driver PID "<<GetCurrentProcessId()<<std::endl;
    auto run=[&](unsigned i,auto test){
        r.begin(i);r.since=GetTickCount64();r.actions.clear();
        try{Session s(r);try{test(s);s.finish();r.finishCase(Outcome::passed);}catch(...){auto file=fs::path("..")/("failure-"+std::to_string(GetTickCount64())+".bmp");s.capture(file);if(fs::exists(file)){r.actions+=" | Capture: "+file.filename().string();r.detail<<"<p><a href='../"<<file.filename().string()<<"'>Failure screenshot</a></p>";}throw;}}
        catch(const Blocked& e){r.detail<<"<p>BLOCKED: "<<escapeHtml(e.what())<<"</p>";r.index<<"<p>BLOCKED: "<<escapeHtml(e.what())<<"</p>";r.out<<"{\"group\":"<<json(r.group)<<",\"app\":"<<json(r.app)<<",\"name\":\"Input prerequisite\",\"actual\":"<<json(e.what())<<",\"status\":\"BLOCKED\"}\n";r.failed=true;r.finishCase(Outcome::blocked);}
        catch(const std::exception& e){if(stopped()){r.finishCase(Outcome::stopped);r.detail<<"<p>Playback stopped by operator.</p>";r.out<<"{\"group\":"<<json(r.group)<<",\"app\":"<<json(r.app)<<",\"name\":\"Playback stopped\",\"actions\":"<<json(r.actions)<<",\"expected\":\"Stop at checkpoint\",\"actual\":\"Stopped by operator\",\"status\":\"STOPPED\"}\n";}
            else {r.write("Scenario stopped","All remaining actions complete",e.what(),false);r.finishCase(Outcome::failed);}}
    };
    using namespace hydra::desktop;
    std::ifstream selection("../selection.txt");auto plan=readSelection(selection);unsigned mask=plan.mask;r.mask=mask;r.delay=plan.delay;r.snapshot();
    r.index<<"<p>Windows desktop verification &middot; v0.13.0 &middot; <a href='case-matrix.tsv'>Complete case matrix</a></p>";
    if(mask&1u)run(0,pinClicks);
    if(!stopped()&&(mask&(1u<<nativeIndex))){
        r.begin(nativeIndex);
        r.action("Compile and execute native runtime checks");
        hydra_test::report.collectInMemory();
        hydra_test::report.onGroup=[](const std::string& group){if(stopped())throw Error("Stopped by operator");std::ofstream("../progress.txt")<<"Native engine | "<<group;};
        char app[]="HydraPLANT",option[]="--native-smoke";char* args[]={app,option,nullptr};
        int exitCode=runCoreTests(2,args);hydra_test::report.onGroup=nullptr;
        hydra_test::report.visit([&](auto& phase,auto& file,unsigned line,auto& label,auto& entry){
            r.actions=phase+" / "+file+" line "+std::to_string(line);
            r.write(label,"All observations pass",std::to_string(entry.passed)+" passed, "+std::to_string(entry.failed)+" failed",entry.failed==0);
        });
        r.write("Native suite completed","Exit 0",std::to_string(exitCode),exitCode==0);r.finishCase(stopped()?Outcome::stopped:exitCode==0?Outcome::passed:Outcome::failed);
    }
    using Test=void(*)(Session&);constexpr std::array<Test,nativeIndex> scenarios={pinClicks,plantDocuments,workspaceMatrix,staleDeployment,runtime,templates,component,sourceAssistance,enumAuthoring,diagnostics,playbackMenu,wireRuntime};
    for(size_t i=1;i<scenarios.size()&&!stopped();++i)if(mask&(1u<<i))run(unsigned(i),scenarios[i]);
    if(stopped()){r.index<<"<p>Stopped by operator.</p>";return 3;}
    if((mask&desktopScenarios)==desktopScenarios)for(auto& [app,buttons]:r.inventory){
        r.app=app;r.group="Main-window button coverage";r.beginCase();
        for(auto& [id,name]:buttons){bool hit=r.clicked[app].contains(id);
            r.write(name+" ["+std::to_string(id)+"]","Button activated in an interaction scenario",hit?"Application acknowledged this button in its command handler":"No handler receipt",hit);}
    }
    r.index<<"<p><b>"<<(r.failed?"FAILED":"PASSED")<<"</b></p>";return r.failed?1:0;
}
#endif
