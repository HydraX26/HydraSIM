#pragma once
#include "Companion.hpp"
#include "Verification.hpp"
#include "WindowScale.hpp"
#include <commctrl.h>
#include <shellapi.h>
#include <fstream>
namespace hydra::desktop {
namespace testing {
namespace fs=std::filesystem;
inline std::wstring fromUtf8(const std::string& value){
    int n=MultiByteToWideChar(CP_UTF8,0,value.data(),int(value.size()),nullptr,0);
    std::wstring s(n,0);if(n)MultiByteToWideChar(CP_UTF8,0,value.data(),int(value.size()),s.data(),n);return s;
}
struct Controls {
    HWND owner{},w{},allButton{},clearButton{},list{},speed{},run{},stop{},report{},status{};HANDLE driver{},job{};ULONGLONG lastActivity=0;std::filesystem::file_time_type progressStamp{};bool timedOut=false;unsigned selectedMask{};std::string initialId;fs::path root,folder;
    void message(const std::wstring& s){SetWindowTextW(status,s.c_str());}
    void buttons(){EnableWindow(allButton,!driver);EnableWindow(clearButton,!driver);EnableWindow(list,!driver);EnableWindow(run,!driver);EnableWindow(speed,!driver);EnableWindow(stop,driver!=nullptr);EnableWindow(report,!driver&&!folder.empty()&&fs::exists(folder/"report.html"));}
    void init(){
        auto add=[&](LPCWSTR type,LPCWSTR title,DWORD style,int id,int x,int y,int width,int height){auto h=CreateWindowExW(0,type,title,WS_VISIBLE|WS_CHILD|style,ui::pixels(w,x),ui::pixels(w,y),ui::pixels(w,width),ui::pixels(w,height),w,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);SendMessageW(h,WM_SETFONT,(WPARAM)ui::scaledFont(w),TRUE);return h;};
        list=add(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|WS_TABSTOP,1,12,12,524,263);
        ListView_SetExtendedListViewStyle(list,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
        int column=0;for(auto [text,width]:{std::pair{L"Scenario",380},std::pair{L"Application",136}}){LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=const_cast<wchar_t*>(text);c.cx=ui::pixels(w,width);ListView_InsertColumn(list,column++,&c);}
        for(int i=0;i<int(suite.size());++i){auto s=fromUtf8(std::string(suite[i].id)+"   "+suite[i].label),app=fromUtf8(suite[i].app);LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=i;item.pszText=s.data();ListView_InsertItem(list,&item);ListView_SetItemText(list,i,1,app.data());ListView_SetCheckState(list,i,initialId==suite[i].id);}
        allButton=add(L"BUTTON",L"Select all",WS_TABSTOP,9,12,278,86,26);clearButton=add(L"BUTTON",L"Clear selection",WS_TABSTOP,10,104,278,108,26);
        add(L"BUTTON",L"Only highlighted",WS_TABSTOP,11,217,278,125,26);
        add(L"STATIC",L"Playback",0,8,12,324,68,24);speed=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,2,80,319,156,130);
        for(auto text:{L"Normal",L"Slow   (0.8 s)",L"Very slow   (1.6 s)"})SendMessageW(speed,CB_ADDSTRING,0,(LPARAM)text);SendMessageW(speed,CB_SETCURSEL,1,0);
        run=add(L"BUTTON",L"Run selected",WS_TABSTOP,3,242,319,104,28);stop=add(L"BUTTON",L"Stop",WS_TABSTOP,4,352,319,66,28);report=add(L"BUTTON",L"Open report",WS_TABSTOP,5,424,319,112,28);
        status=add(L"STATIC",L"Tests open visible application windows with a disposable project.",SS_LEFT,6,12,364,525,48);buttons();
    }
    void start(){
        if(driver)return;unsigned mask=0;for(int i=0;i<int(suite.size());++i)if(ListView_GetCheckState(list,i))mask|=1u<<i;
        if(!mask){message(L"Select at least one scenario.");return;}
        folder=root/"TestResults"/("desktop-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));auto fixture=folder/"fixture";
        fs::create_directories(fixture);
        for(auto sub:{"Shared","Libraries","Examples"})fs::copy(root/sub,fixture/sub,fs::copy_options::recursive);
        for(auto name:{L"HydraDEV.exe",L"HydraPLANT.exe",L"HydraTrace.exe"})fs::copy_file(binaryDir()/name,fixture/name);
        std::ofstream(fixture/".acceptance-fixture")<<GetCurrentProcessId()<<' '<<reinterpret_cast<UINT_PTR>(w)<<'\n';
        std::ofstream settings(folder/"selection.txt");selectedMask=mask;writeSelection(settings,{mask,800u*unsigned(SendMessageW(speed,CB_GETCURSEL,0,0))});settings.close();if(!settings)throw std::runtime_error("Cannot save test selection");
        job=CreateJobObjectW(nullptr,nullptr);JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))){
            if(job)CloseHandle(job);job=nullptr;throw std::runtime_error("Cannot supervise test processes");
        }
        try{driver=launch(fixture/L"HydraPLANT.exe",{L"--desktop"},fixture,job);}catch(...){CloseHandle(job);job=nullptr;throw;}
        lastActivity=GetTickCount64();progressStamp={};timedOut=false;buttons();message(L"Opening test workspace...");SetTimer(w,1,250,nullptr);
    }
    void poll(){
        if(!driver)return;if(WaitForSingleObject(driver,0)==WAIT_TIMEOUT){
            std::error_code ec;auto stamp=fs::last_write_time(folder/"progress.txt",ec);
            if(!ec&&stamp!=progressStamp){progressStamp=stamp;lastActivity=GetTickCount64();}
            if(!timedOut&&GetTickCount64()-lastActivity>360000){
                if(!TerminateJobObject(job,4))throw std::runtime_error("Test worker unresponsive. Windows could not terminate its job.");
                timedOut=true;message(L"Worker timed out after six minutes without progress.");return;
            }
            std::ifstream in(folder/"progress.txt");std::string line;if(std::getline(in,line)&&!line.empty())message(fromUtf8(line));return;
        }
        DWORD code=1;GetExitCodeProcess(driver,&code);CloseHandle(driver);driver=nullptr;CloseHandle(job);job=nullptr;KillTimer(w,1);buttons();
        if(timedOut){std::ofstream(folder/"watchdog.txt")<<"Stopped worker job after six minutes without progress.";message(L"Timed out. The last recorded step is in run.log.");return;}
        std::ifstream receipt(folder/"case-matrix.tsv");bool qualified=code==0&&confirmsPass(receipt,selectedMask);
        if(code==0&&!qualified){message(L"Incomplete verification receipt. Inspect case-matrix.tsv in the run folder.");return;}
        message(qualified?L"Passed. Open the report to inspect each action and result.":code==3?L"Stopped. Completed checks are in the report.":L"Failed. Open the report for the first failing action in each scenario.");
    }
    void all(){if(driver)return;for(int i=0;i<int(suite.size());++i)ListView_SetCheckState(list,i,TRUE);SendMessageW(speed,CB_SETCURSEL,1,0);start();}
};
inline Controls control;
inline LRESULT CALLBACK procedure(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto& c=control;
    try{switch(m){
        case WM_CREATE:c.w=w;c.init();return 0;
        case WM_TIMER:c.poll();return 0;
        case WM_COMMAND:switch(LOWORD(wp)){case 3:c.start();break;case 4:if(c.driver){std::ofstream(c.folder/"stop.request")<<"stop";c.message(L"Stopping...");}break;case 9:case 10:if(!c.driver)for(int i=0;i<int(suite.size());++i)ListView_SetCheckState(c.list,i,LOWORD(wp)==9);break;case 11:if(!c.driver){int row=ListView_GetNextItem(c.list,-1,LVNI_SELECTED);if(row<0)c.message(L"Highlight a row first.");else for(int i=0;i<int(suite.size());++i)ListView_SetCheckState(c.list,i,i==row);}break;case 5:ShellExecuteW(w,L"open",(c.folder/"report.html").c_str(),nullptr,nullptr,SW_SHOW);break;}return 0;
        case WM_CLOSE:ShowWindow(w,SW_HIDE);return 0;
        case WM_DESTROY:if(c.driver){std::ofstream(c.folder/"stop.request")<<"stop";CloseHandle(c.job);c.job=nullptr;CloseHandle(c.driver);c.driver=nullptr;}c.w=nullptr;return 0;
    }}catch(const std::exception& e){c.message(fromUtf8(e.what()));return 0;}return DefWindowProcW(w,m,wp,lp);
}
}
inline void showTestControl(HWND owner,const std::filesystem::path& root,bool all){
    if(std::filesystem::exists(root/".acceptance-fixture")){
        DWORD process=0,actual=0;UINT_PTR address=0;std::ifstream marker(root/".acceptance-fixture");marker>>process>>address;
        auto panel=reinterpret_cast<HWND>(address);wchar_t kind[64]{};GetClassNameW(panel,kind,64);GetWindowThreadProcessId(panel,&actual);
        if(process&&process==actual&&std::wstring_view(kind)==L"HydraTestPlayback"){ShowWindow(panel,SW_SHOW);SetForegroundWindow(panel);return;}
        MessageBoxW(owner,L"The command-line runner is controlling this workspace.",L"Test playback",MB_OK);return;
    }
    auto& c=testing::control;
    if(!IsWindow(c.w)){c.root=root;c.owner=owner;wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);auto stem=std::filesystem::path(exe).stem().wstring();
        c.initialId=stem==L"HydraDEV"?"EDITOR-001":stem==L"HydraTrace"?"TRACE-001":"PIN-001";auto instance=GetModuleHandleW(nullptr);WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=testing::procedure;wc.lpszClassName=L"HydraTestPlayback";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&wc);
        auto h=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"Testing | Visible desktop playback",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,ui::pixels(owner,568),ui::pixels(owner,459),owner,nullptr,instance,nullptr);
        if(!h)throw std::runtime_error("Cannot open test selection");
    }
    ShowWindow(c.w,SW_SHOWNORMAL);SetForegroundWindow(c.w);if(all)c.all();
}
}
