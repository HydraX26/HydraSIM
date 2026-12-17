#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <array>
#include <deque>
#include <fstream>
#include <sstream>
#include "Companion.hpp"
#include "TrendFile.hpp"
#include "TraceCommands.hpp"
#include "TestControl.hpp"
#include "CommandIds.hpp"
#include "WindowScale.hpp"
#include "BuildIdentity.hpp"

namespace fs=std::filesystem;
using namespace hydra;
namespace {
using namespace hydra::monitor;
std::wstring wide(std::string_view text){
    if(text.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),nullptr,0);
    std::wstring out(n,0);MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),out.data(),n);return out;
}
struct Event {std::array<std::wstring,4> cells;std::string raw;};
fs::path choose(HWND w,bool save,const wchar_t* filters,const wchar_t* ext){
    wchar_t file[32768]{};OPENFILENAMEW of{sizeof(of)};of.hwndOwner=w;of.lpstrFile=file;of.nMaxFile=32768;
    of.lpstrFilter=filters;of.lpstrDefExt=ext;of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return (save?GetSaveFileNameW(&of):GetOpenFileNameW(&of))?fs::path(file):fs::path{};
}
struct Viewer {
    HWND w{},list{},search{},severity{},foot{};fs::path log,trend;bool plotting=false,frozen=false;
    fs::file_time_type trendStamp{};std::streamoff offset=0;monitor::Series series;std::deque<Event> events;
    std::vector<std::string> shown;
    void message(const std::wstring& s){SetWindowTextW(foot,s.c_str());}
    void display(){
        wchar_t needle[256]{};GetWindowTextW(search,needle,256);
        const wchar_t* levels[]={L"",L"DEBUG",L"INFO",L"WARN",L"ERROR"};int selected=int(SendMessageW(severity,CB_GETCURSEL,0,0));
        SendMessageW(list,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(list);shown.clear();
        for(auto& e:events){
            if(selected>0&&selected<5&&e.cells[1]!=levels[selected])continue;
            if(*needle&&wide(e.raw).find(needle)==std::wstring::npos)continue;
            LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=int(shown.size());item.pszText=e.cells[0].data();
            int at=ListView_InsertItem(list,&item);
            for(int j=1;j<4;++j)ListView_SetItemText(list,at,j,e.cells[j].data());shown.push_back(e.raw);
        }
        SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
        if(!shown.empty())ListView_EnsureVisible(list,int(shown.size()-1),FALSE);
    }
    void poll(){
        if(frozen)return;std::error_code ec;
        if(!log.empty()&&fs::exists(log,ec)){
            auto size=fs::file_size(log,ec);
            if(!ec&&size!=uintmax_t(offset)){
                if(size<uintmax_t(offset)){offset=0;events.clear();}
                std::ifstream in(log,std::ios::binary);if(in){
                    if(size-uintmax_t(offset)>1024*1024){in.seekg(std::streamoff(size-1024*1024));std::string skip;std::getline(in,skip);}else in.seekg(offset);
                    std::string line;
                    while(std::getline(in,line)){
                        if(in.eof())break;offset=std::streamoff(in.tellg());if(!line.empty()&&line.back()=='\r')line.pop_back();
                        std::istringstream row(line);std::array<std::string,5> fields;
                        for(int i=0;i<4;i++)std::getline(row,fields[i],'\t');std::getline(row,fields[4]);
                        events.push_back({{wide(fields[0]),wide(fields[2]),wide(fields[3]),wide(fields[4])},line});if(events.size()>5000)events.pop_front();
                    }
                    display();
                }
            }
        }
        if(!trend.empty()){
            auto stamp=fs::last_write_time(trend,ec);
            if(!ec&&stamp!=trendStamp){std::ifstream in(trend);if(in){series=monitor::readSeries(in);trendStamp=stamp;InvalidateRect(w,nullptr,FALSE);}}
        }
        message(plotting?(trend.empty()?L"Open a trend CSV or record a field in HydraPLANT.":trend.filename().wstring()+L"   |   "+std::to_wstring(series.samples.size())+L" samples"):
            (log.empty()?L"Open a session log to inspect diagnostics.":log.filename().wstring()+L"   |   "+std::to_wstring(shown.size())+L" events"));
    }
    void layout(){
        auto r=ui::bounds(w);auto place=[&](HWND h,int x,int y,int width,int height){MoveWindow(h,ui::pixels(w,x),ui::pixels(w,y),ui::pixels(w,std::max(width,1)),ui::pixels(w,std::max(height,1)),TRUE);};
        place(severity,12,10,140,170);place(search,158,10,std::min<int>(380,r.right-175),25);
        place(list,10,45,r.right-20,r.bottom-81);place(foot,12,r.bottom-27,r.right-24,24);
        for(auto h:{search,severity,list})ShowWindow(h,plotting?SW_HIDE:SW_SHOW);
        CheckMenuRadioItem(GetMenu(w),logs,graph,plotting?graph:logs,MF_BYCOMMAND);
        InvalidateRect(w,nullptr,TRUE);
    }
    void init(){
        auto menu=CreateMenu(),file=CreatePopupMenu(),view=CreatePopupMenu();
        AppendMenuW(file,MF_STRING,openLog,L"Open session log...");AppendMenuW(file,MF_STRING,openTrend,L"Open trend CSV...");AppendMenuW(file,MF_STRING,exportView,L"Export filtered events...");AppendMenuW(file,MF_SEPARATOR,0,nullptr);AppendMenuW(file,MF_STRING,quit,L"Close");
        AppendMenuW(view,MF_STRING,logs,L"Diagnostics");AppendMenuW(view,MF_STRING,graph,L"Trend");AppendMenuW(view,MF_SEPARATOR,0,nullptr);AppendMenuW(view,MF_STRING,pauseUpdates,L"Pause updates");AppendMenuW(view,MF_STRING,clearView,L"Clear event view");
        AppendMenuW(menu,MF_POPUP,(UINT_PTR)file,L"File");AppendMenuW(menu,MF_POPUP,(UINT_PTR)view,L"View");
        auto testing=CreatePopupMenu();AppendMenuW(testing,MF_STRING,ui::TESTSELECT,L"Select and run tests...");AppendMenuW(testing,MF_STRING,ui::TESTALL,L"Run all tests slowly");AppendMenuW(menu,MF_POPUP,(UINT_PTR)testing,L"Testing");SetMenu(w,menu);
        auto child=[&](const wchar_t* kind,DWORD style,int id){auto h=CreateWindowExW(0,kind,L"",WS_CHILD|WS_VISIBLE|style,0,0,1,1,w,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);SendMessageW(h,WM_SETFONT,(WPARAM)ui::scaledFont(w),TRUE);return h;};
        severity=child(L"COMBOBOX",CBS_DROPDOWNLIST|WS_TABSTOP,filter);
        for(auto label:{L"All severities",L"Debug",L"Information",L"Warnings",L"Errors"})SendMessageW(severity,CB_ADDSTRING,0,(LPARAM)label);
        SendMessageW(severity,CB_SETCURSEL,0,0);search=child(L"EDIT",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,query);SendMessageW(search,EM_SETCUEBANNER,TRUE,(LPARAM)L"Find text in events");
        list=child(WC_LISTVIEWW,LVS_REPORT|LVS_SHOWSELALWAYS|WS_TABSTOP,records);ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
        int i=0;for(auto [name,width]:std::array<std::pair<const wchar_t*,int>,4>{{{L"Time",170},{L"Severity",84},{L"Source",120},{L"Message",800}}}){LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=const_cast<wchar_t*>(name);c.cx=ui::pixels(w,width);ListView_InsertColumn(list,i++,&c);}
        foot=child(L"STATIC",SS_LEFT,status);layout();SetTimer(w,1,500,nullptr);
    }
    void command(int id,int event){
        if(id==ui::TESTSELECT||id==ui::TESTALL){auto root=desktop::binaryDir();while(!fs::exists(root/"Shared/HydraABI.hpp")){auto parent=root.parent_path();if(parent==root)throw std::runtime_error("Run tests from the extracted solution");root=parent;}desktop::showTestControl(w,root,id==ui::TESTALL);return;}
        if(id==quit){DestroyWindow(w);return;}
        if(id==filter||id==query){if(event==CBN_SELCHANGE||event==EN_CHANGE)display();return;}
        if(id==openLog||id==openTrend){auto p=id==openLog?choose(w,false,L"Session log\0*.log\0All files\0*.*\0",L"log"):choose(w,false,L"Trend data\0*.csv;*.trend\0All files\0*.*\0",L"csv");if(p.empty())return;
            frozen=false;if(id==openLog){log=p;events.clear();offset=0;display();trend=p;trend.replace_extension(L".trend");series={};trendStamp={};}else{trend=p;series={};trendStamp={};}plotting=id==openTrend;
        }else if(id==exportView){auto p=choose(w,true,L"Session log\0*.log\0",L"log");if(p.empty())return;std::ofstream out(p);for(auto& row:shown)out<<row<<'\n';out.close();if(!out)throw std::runtime_error("Could not export events");return;
        }else if(id==pauseUpdates)frozen=!frozen;else if(id==clearView){events.clear();display();}else if(id==logs||id==graph)plotting=id==graph;else return;
        CheckMenuItem(GetMenu(w),pauseUpdates,MF_BYCOMMAND|(frozen?MF_CHECKED:MF_UNCHECKED));layout();poll();if(frozen)message(L"Updates paused");
    }
    void paint(HDC dc){
        if(!plotting)return;RECT r{};GetClientRect(w,&r);SetBkMode(dc,TRANSPARENT);SelectObject(dc,ui::scaledFont(w));SetTextColor(dc,RGB(31,59,76));
        auto P=[&](int n){return ui::pixels(w,n);};auto label=[&](int x,int y,const std::wstring& text){TextOutW(dc,x,y,text.c_str(),int(text.size()));};
        label(P(20),P(16),series.title.empty()?L"Trend":wide(series.title));if(series.samples.empty()){label(P(20),P(54),L"No samples. Open a CSV or start a recording in HydraPLANT.");return;}
        int x=P(90),y=P(54),width=int(r.right)-x-P(30),height=int(r.bottom)-y-P(76);if(width<5||height<5)return;
        auto& data=series.samples;double t0=data.front().time,t1=t0,lo=data.front().value,hi=lo;
        for(auto p:data){lo=std::min(lo,p.value);hi=std::max(hi,p.value);t0=std::min(t0,p.time);t1=std::max(t1,p.time);}
        auto number=[](double n){std::wostringstream s;s<<std::setprecision(5)<<n;return s.str();};
        auto grid=CreatePen(PS_SOLID,1,RGB(214,225,230));auto old=SelectObject(dc,grid);
        for(int i=0;i<=4;++i){int yy=y+i*height/4;MoveToEx(dc,x,yy,nullptr);LineTo(dc,x+width,yy);label(P(8),yy-P(8),number(hi-(hi-lo)*i/4));}
        auto signal=CreatePen(PS_SOLID,P(2),RGB(0,110,124));SelectObject(dc,signal);
        bool first=true;for(auto p:data){int px=x+(t0==t1?0:int((p.time-t0)/(t1-t0)*width)),py=y+(lo==hi?height/2:int((hi-p.value)/(hi-lo)*height));if(first){MoveToEx(dc,px,py,nullptr);SetPixel(dc,px,py,RGB(0,110,124));first=false;}else LineTo(dc,px,py);}
        SelectObject(dc,old);DeleteObject(signal);DeleteObject(grid);label(x,y+height+P(8),number(t0)+L" s");label(x+width-P(55),y+height+P(8),number(t1)+L" s");
    }
};
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    auto* v=reinterpret_cast<Viewer*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(m==WM_NCCREATE){v=static_cast<Viewer*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);v->w=h;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)v);}
    if(!v)return DefWindowProcW(h,m,wp,lp);
    try{switch(m){case WM_CREATE:v->init();return 0;case WM_TIMER:v->poll();return 0;case WM_SIZE:if(v->foot)v->layout();return 0;case WM_COMMAND:v->command(LOWORD(wp),HIWORD(wp));return 0;
      case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);FillRect(dc,&ps.rcPaint,(HBRUSH)(COLOR_WINDOW+1));v->paint(dc);EndPaint(h,&ps);return 0;}case WM_DESTROY:PostQuitMessage(0);return 0;}
    }catch(const std::exception& e){v->message(wide(e.what()));return 0;}return DefWindowProcW(h,m,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);INITCOMMONCONTROLSEX c{sizeof(c),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&c);
    Viewer v;int count=0;auto args=CommandLineToArgvW(GetCommandLineW(),&count);
    for(int i=1;i<count;++i){std::wstring arg=args[i];if(arg==L"--graph")v.plotting=true;else if(i+1<count&&(arg==L"--log"||arg==L"--trend"))(arg==L"--log"?v.log:v.trend)=args[++i];}LocalFree(args);
    if(v.log.empty()&&v.trend.empty()){
        std::error_code ec;auto dir=desktop::binaryDir();
        while(!dir.empty()){
            auto folder=dir/".hydra"/"logs";
            if(fs::is_directory(folder,ec)){fs::file_time_type newest=fs::file_time_type::min();
                for(auto& entry:fs::directory_iterator(folder,ec)){auto name=entry.path().filename().wstring();if(entry.path().extension()!=L".log"||(!name.starts_with(L"HydraPLANT-")&&!name.starts_with(L"HydraDEV-"))||name.starts_with(L"HydraPLANT-checks-"))continue;
                    auto stamp=entry.last_write_time(ec);if(!ec&&stamp>newest){v.log=entry.path();newest=stamp;}}
                if(!v.log.empty()){v.trend=v.log;v.trend.replace_extension(L".trend");}break;}
            auto parent=dir.parent_path();if(parent==dir)break;dir=parent;
        }
    }
    WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=proc;wc.lpszClassName=L"HydraTraceMonitor";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&wc);
    auto title=L"HydraTrace v"+wide(hydra::ui::releaseVersion)+L" ["+wide(hydra::ui::buildId)+L"] | Session monitor";
    auto h=CreateWindowExW(0,wc.lpszClassName,title.c_str(),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1060,640,nullptr,nullptr,instance,&v);if(!h)return 1;
    ShowWindow(h,SW_MAXIMIZE);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){auto testing=desktop::testing::control.w;if(testing&&(msg.hwnd==testing||IsChild(testing,msg.hwnd))&&IsWindowVisible(testing)&&IsDialogMessageW(testing,&msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);}return int(msg.wParam);
}
