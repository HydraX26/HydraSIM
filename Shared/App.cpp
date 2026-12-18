#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <charconv>
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include "SimitShell.hpp"
#include "S7Process.hpp"
#include "HardwareImport.hpp"
#include "Runtime.hpp"
#include "Engineering.hpp"
#include "SimitLang.hpp"
#include "Script.hpp"
#include "Workspace.hpp"
#include "WorkspaceLayout.hpp"
#include "SymbolEditor.hpp"
#include "NativeChrome.hpp"
#include "CommandIds.hpp"
#include "PinWiring.hpp"
#include "Companion.hpp"
#include "TestControl.hpp"
#include "FixtureSurface.hpp"
#include "CommandIcons.hpp"
#include "WindowScale.hpp"
#include "SourceEditor.hpp"
#include "ShellTree.hpp"
#include "TaskPalette.hpp"
#include "BuildIdentity.hpp"
#include "EditorWorkspace.hpp"
#include "ProjectLibrary.hpp"
#include "ProjectArchive.hpp"
#include <fstream>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <set>
#include <tuple>
#include <array>
#include <string_view>
#include <cctype>
#include <algorithm>
#include <future>
#include <sstream>
#include <iomanip>
#include <optional>
#include <cwchar>
#include <cmath>
#include <chrono>
#include <initializer_list>
#include <cstddef>
using namespace hydra;
namespace {
constexpr UINT ID_TIMER=1;
using namespace hydra::ui;
std::wstring wide(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);std::wstring o(n,L'\0');if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),o.data(),n);return o;}
std::string narrow(const std::wstring& s){if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);std::string o(n,'\0');if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),o.data(),n,nullptr,nullptr);return o;}
std::wstring wtext(HWND h){int n=GetWindowTextLengthW(h);std::wstring s(n+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
std::string text(HWND h){if(!h)return {};wchar_t className[32]{};GetClassNameW(h,className,32);auto s=narrow(_wcsicmp(className,L"RICHEDIT50W")==0?hydra::editor::buffer(h):wtext(h));std::string value;value.reserve(s.size());
    for(size_t i=0;i<s.size();++i){if(s[i]=='\r'){value+='\n';if(i+1<s.size()&&s[i+1]=='\n')++i;}else value+=s[i];}return value;}
void put(HWND h,const std::string& s){std::string t;for(char c:s){if(c=='\n')t+='\r';t+=c;}SetWindowTextW(h,wide(t).c_str());}
void putw(HWND h,const std::wstring& s){SetWindowTextW(h,s.c_str());}
void drawText(HDC dc,int x,int y,const std::wstring& s){TextOutW(dc,x,y,s.c_str(),(int)s.size());}
HFONT font(){static HFONT f=CreateFontW(-13,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");return f?f:(HFONT)GetStockObject(DEFAULT_GUI_FONT);}
// Shortest text that reads back as the same value: 0.05 and 1e-06, not 0.050000000000000003.
std::string num(double d){char b[64];const double m=std::abs(d);const bool plain=m==0||(m>=1e-4&&m<1e15);
    auto r=plain?std::to_chars(b,b+sizeof(b),d,std::chars_format::fixed):std::to_chars(b,b+sizeof(b),d);return {b,r.ptr};}
// Calculated values are rounded for reading; editable ones keep every digit.
std::string brief(double d){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(6)<<d;return s.str();}
int integer(const std::string& s){size_t pos=0;int x=0;try{x=std::stoi(s,&pos);}catch(const std::logic_error&){throw Error("'"+s+"' is not a whole number");}if(pos!=s.size())throw Error("Expected integer");return x;}
double number(const std::string& s){size_t pos=0;double x=0;try{x=std::stod(s,&pos);}catch(const std::logic_error&){throw Error("'"+s+"' is not a number");}if(pos!=s.size()||!std::isfinite(x))throw Error("Expected finite numeric value");return x;}
// Every finite choice is a non-editable combo box; text fields are only for free values.
struct FormField {
    std::wstring label; std::string value;
    std::vector<std::pair<std::string,std::string>> choices; // stored value, display label
    std::function<void(const std::string&)> validate;
    FormField(std::wstring l,std::string v):label(std::move(l)),value(std::move(v)){}
};
FormField decimalField(std::wstring label,double value,double low,double high,bool openLow=false){
    FormField f(std::move(label),num(value));
    f.validate=[low,high,openLow](const std::string& raw){double v=number(raw);if((openLow?v<=low:v<low)||v>high)throw Error("Enter a value "+std::string(openLow?"greater than ":"at least ")+num(low)+" and at most "+num(high));};return f;
}
FormField countField(std::wstring label,int value,int low,int high){
    FormField f(std::move(label),std::to_string(value));
    f.validate=[low,high](const std::string& raw){int n=integer(raw);if(n<low||n>high)throw Error("Enter an integer between "+std::to_string(low)+" and "+std::to_string(high));};return f;
}
FormField pick(std::wstring label,std::string value,const std::vector<std::string>& choices){FormField f(std::move(label),std::move(value));for(auto& x:choices)f.choices.emplace_back(x,x);if(f.choices.empty())throw Error("No available choices");return f;}
FormField parameterField(const Var& v,double value,std::wstring label={}){FormField f(label.empty()?wide(v.name+(v.unit.empty()?"":" ("+v.unit+")")):std::move(label),num(value));f.validate=[v](const std::string& raw){if(!validParameter(v,number(raw)))throw Error("Allowed range: "+num(v.min)+" to "+num(v.max));};for(size_t i=0;i<v.choices.size();++i)f.choices.emplace_back(num(static_cast<double>(i)),v.choices[i]);return f;}
const Var* parameterDef(const Library& lib,const Plant& plant,const std::string& object,const std::string& name,std::uint32_t role=parameter){for(auto& o:plant.objects)if(o.id==object){auto d=lib.find(o.type);if(d!=lib.end()){const auto& vars=role==parameter?d->second.params:role==input?d->second.inputs:role==output?d->second.outputs:d->second.states;for(auto& v:vars)if(v.name==name)return &v;}}return nullptr;}
FormField liveParameterField(const OnlineSnapshot& snapshot,const OnlineValue& value){if(auto* v=parameterDef(snapshot.library,snapshot.plant,value.object,value.name))return parameterField(*v,value.value);return {wide(value.name),num(value.value)};}
std::string parameterDisplay(const Var* v,double value){if(v&&!v->choices.empty()&&validParameter(*v,value))return v->choices[static_cast<size_t>(value)];return num(value)+(v&&!v->unit.empty()?" "+v->unit:"");}
// Input is entered in a table docked inside the window that asked for it, never in a separate dialog.
HWND openPanel=nullptr; // the docked table currently waiting for Apply or Cancel
struct Form {
    HWND window{},owner{}; std::vector<HWND> controls; std::vector<FormField> fields; std::vector<int> lines;
    std::wstring title,message,okText=L"Apply",cancelText=L"Cancel"; bool accepted=false,done=false; int contentHeight=0,okId=IDOK,cancelId=IDCANCEL;
    void place(){
        RECT area{};GetClientRect(owner,&area);const int height=std::min<int>(ui::pixels(owner,contentHeight),std::max<int>(ui::pixels(owner,160),area.bottom*3/4));
        SetWindowPos(window,HWND_TOP,0,area.bottom-height,area.right,height,SWP_NOACTIVATE);
    }
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Form*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(m==WM_NCCREATE){self=static_cast<Form*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));self->window=h;}
        if(!self)return DefWindowProcW(h,m,w,l);
        if(m==WM_CREATE){
            int y=40;auto add=[&](const wchar_t* cls,const wchar_t* value,DWORD style,int x,int yy,int width,int height,int id){auto c=CreateWindowExW(0,cls,value,WS_CHILD|WS_VISIBLE|style,ui::pixels(h,x),ui::pixels(h,yy),ui::pixels(h,width),ui::pixels(h,height),h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(ui::scaledFont(h)),TRUE);return c;};
            auto measureText=[&](const std::wstring& t,int width){RECT r{0,0,ui::pixels(h,width),0};auto dc=GetDC(h);auto old=SelectObject(dc,ui::scaledFont(h));DrawTextW(dc,t.c_str(),-1,&r,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,old);ReleaseDC(h,dc);return std::max(20,MulDiv(r.bottom,96,ui::dpi(h))+4);};
            add(L"STATIC",self->title.c_str(),SS_LEFT|SS_NOPREFIX,12,9,700,22,991);
            if(!self->message.empty()){const int height=measureText(self->message,760);add(L"STATIC",self->message.c_str(),SS_LEFT|SS_NOPREFIX,12,y+4,760,height,992);y+=height+10;}
            for(auto& field:self->fields){
                const int labelHeight=measureText(field.label,270);const bool longText=field.choices.empty()&&field.value.size()>70;const int inputHeight=longText?70:22;
                self->lines.push_back(y);
                add(L"STATIC",field.label.c_str(),SS_LEFT|SS_NOPREFIX,12,y+5,270,labelHeight,0);
                if(field.choices.empty())self->controls.push_back(add(L"EDIT",wide(field.value).c_str(),WS_TABSTOP|WS_BORDER|(longText?ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL:ES_AUTOHSCROLL),296,y+3,440,inputHeight,1000+int(self->controls.size())));
                else{auto combo=add(L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,296,y+2,440,220,1000+int(self->controls.size()));SendMessageW(combo,CB_SETDROPPEDWIDTH,ui::pixels(h,440),0);int selected=-1;for(size_t i=0;i<field.choices.size();++i){auto& choice=field.choices[i];SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wide(choice.second).c_str()));if(choice.first==field.value)selected=static_cast<int>(i);}if(selected<0)selected=0;SendMessageW(combo,CB_SETCURSEL,selected,0);self->controls.push_back(combo);}
                y+=std::max(labelHeight,inputHeight)+8;
            }
            if(!self->fields.empty())self->lines.push_back(y);
            add(L"STATIC",L"",SS_LEFT|SS_NOPREFIX,12,y+6,440,36,990);
            add(L"BUTTON",self->okText.c_str(),WS_TABSTOP|(self->cancelText.empty()||!self->message.empty()?0:BS_DEFPUSHBUTTON),540,y+8,94,27,self->okId);
            if(!self->cancelText.empty())add(L"BUTTON",self->cancelText.c_str(),WS_TABSTOP|(self->message.empty()?0:BS_DEFPUSHBUTTON),642,y+8,94,27,self->cancelId);
            self->contentHeight=y+48;return 0;
        }
        if(m==WM_SIZE){RECT r{};GetClientRect(h,&r);SCROLLINFO si{sizeof(si),SIF_RANGE|SIF_PAGE,0,ui::pixels(h,self->contentHeight)-1,static_cast<UINT>(std::max<LONG>(1,r.bottom))};SetScrollInfo(h,SB_VERT,&si,TRUE);return 0;}
        if(m==WM_PAINT){
            PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);const int shift=GetScrollPos(h,SB_VERT);
            RECT bar{0,-shift,r.right,ui::pixels(h,36)-shift};auto head=CreateSolidBrush(RGB(214,226,236));FillRect(dc,&bar,head);DeleteObject(head);
            auto pen=CreatePen(PS_SOLID,1,RGB(176,190,202));auto old=SelectObject(dc,pen);const int right=ui::pixels(h,746);
            for(int line:self->lines){const int yy=ui::pixels(h,line)-shift;MoveToEx(dc,ui::pixels(h,6),yy,nullptr);LineTo(dc,right,yy);}
            if(self->lines.size()>1)for(int x:{6,288,746}){MoveToEx(dc,ui::pixels(h,x),ui::pixels(h,self->lines.front())-shift,nullptr);LineTo(dc,ui::pixels(h,x),ui::pixels(h,self->lines.back())-shift);}
            MoveToEx(dc,0,0,nullptr);LineTo(dc,r.right,0);SelectObject(dc,old);DeleteObject(pen);EndPaint(h,&ps);return 0;
        }
        if(m==WM_VSCROLL||m==WM_MOUSEWHEEL){
            SCROLLINFO si{sizeof(si),SIF_ALL};GetScrollInfo(h,SB_VERT,&si);int old=si.nPos;
            if(m==WM_MOUSEWHEEL)si.nPos-=GET_WHEEL_DELTA_WPARAM(w)/WHEEL_DELTA*ui::pixels(h,48);
            else switch(LOWORD(w)){case SB_LINEUP:si.nPos-=ui::pixels(h,22);break;case SB_LINEDOWN:si.nPos+=ui::pixels(h,22);break;case SB_PAGEUP:si.nPos-=si.nPage;break;case SB_PAGEDOWN:si.nPos+=si.nPage;break;case SB_THUMBTRACK:si.nPos=si.nTrackPos;break;}
            si.fMask=SIF_POS;SetScrollInfo(h,SB_VERT,&si,TRUE);int pos=GetScrollPos(h,SB_VERT);ScrollWindowEx(h,0,old-pos,nullptr,nullptr,nullptr,nullptr,SW_SCROLLCHILDREN|SW_INVALIDATE|SW_ERASE);return 0;
        }
        if(m==WM_CTLCOLORSTATIC){auto dc=reinterpret_cast<HDC>(w);const int id=GetDlgCtrlID(reinterpret_cast<HWND>(l));SetBkMode(dc,TRANSPARENT);if(id==990)SetTextColor(dc,RGB(167,45,43));if(id==991){SetBkColor(dc,RGB(214,226,236));static HBRUSH head=CreateSolidBrush(RGB(214,226,236));return reinterpret_cast<LRESULT>(head);}return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));}
        if(m==WM_COMMAND&&(LOWORD(w)==IDOK||LOWORD(w)==IDCANCEL||LOWORD(w)==IDYES||LOWORD(w)==IDNO)){
            if(LOWORD(w)==IDOK||LOWORD(w)==IDYES){for(size_t i=0;i<self->fields.size();++i){auto& f=self->fields[i];
                    if(f.choices.empty())f.value=text(self->controls[i]);
                    else{auto selection=SendMessageW(self->controls[i],CB_GETCURSEL,0,0);if(selection==CB_ERR||static_cast<size_t>(selection)>=f.choices.size()){putw(GetDlgItem(h,990),f.label+L" — select a value");return 0;}f.value=f.choices[static_cast<size_t>(selection)].first;}
                    if(f.validate)try{f.validate(f.value);}catch(const std::exception& e){putw(GetDlgItem(h,990),f.label+L" — "+wide(e.what()));SetFocus(self->controls[i]);SendMessageW(self->controls[i],EM_SETSEL,0,-1);return 0;}
                }self->accepted=true;}
            self->done=true;return 0;
        }
        if(m==WM_CLOSE){self->done=true;return 0;}
        return DefWindowProcW(h,m,w,l);
    }
    bool run(HWND asked){
        if(openPanel){MessageBeep(MB_ICONWARNING);SetFocus(openPanel);return false;} // one table at a time
        owner=GetAncestor(asked,GA_ROOT);
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;wc.lpszClassName=L"HydraDockedForm";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);RegisterClassW(&wc);
        // The rest of the window stays visible but cannot be used until the table is applied or cancelled.
        std::vector<HWND> blocked;for(auto c=GetWindow(owner,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){SetWindowLongPtrW(c,GWL_STYLE,GetWindowLongPtrW(c,GWL_STYLE)|WS_CLIPSIBLINGS);if(IsWindowEnabled(c)){blocked.push_back(c);EnableWindow(c,FALSE);}}
        const auto focus=GetFocus();
        window=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,title.c_str(),WS_CHILD|WS_VSCROLL|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,0,0,800,200,owner,nullptr,wc.hInstance,this);
        if(!window){for(auto c:blocked)EnableWindow(c,TRUE);throw Error("Cannot create the input table");}
        openPanel=window;place();ShowWindow(window,SW_SHOW);
        SetFocus(!controls.empty()?controls.front():GetDlgItem(window,cancelText.empty()?okId:cancelId));
        RECT size{};GetClientRect(owner,&size);MSG msg{};
        while(!done&&IsWindow(window)){
            const int result=GetMessageW(&msg,nullptr,0,0);if(result<=0){if(result==0)PostQuitMessage(static_cast<int>(msg.wParam));break;}
            if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
            RECT now{};GetClientRect(owner,&now);if(!done&&!EqualRect(&now,&size)){size=now;place();}
        }
        openPanel=nullptr;if(IsWindow(window))DestroyWindow(window);
        for(auto c:blocked)if(IsWindow(c))EnableWindow(c,TRUE);
        if(IsWindow(focus))SetFocus(focus);
        RedrawWindow(owner,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_FRAME);
        return accepted;
    }
};
std::optional<std::vector<std::string>> form(HWND owner,const wchar_t* title,std::vector<FormField> fields){
    Form f;f.title=title;f.fields=std::move(fields);if(!f.run(owner))return {};std::vector<std::string> values;for(auto& x:f.fields)values.push_back(x.value);return values;
}
// Confirmations and information use the same docked strip as input does.
int notice(HWND owner,const wchar_t* message,const wchar_t* title,UINT flags){
    Form f;f.title=title;f.message=message;const bool question=(flags&MB_TYPEMASK)==MB_YESNO;
    f.okText=question?L"Yes":L"OK";f.cancelText=question?L"No":L"";if(question){f.okId=IDYES;f.cancelId=IDNO;}
    const bool yes=f.run(owner);return question?(yes?IDYES:IDNO):IDOK;
}
std::string lower(std::string s){for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
// A native modal preview, shared by authoring and the online operating window.
COLORREF rgb(unsigned c){return RGB((c>>16)&255,(c>>8)&255,c&255);}
RECT visualRect(const VisualShape& s,const RECT& box){double w=box.right-box.left,h=box.bottom-box.top;return {LONG(box.left+s.x*w/100),LONG(box.top+s.y*h/100),LONG(box.left+(s.x+s.w)*w/100),LONG(box.top+(s.y+s.h)*h/100)};}
void drawVisualGdi(HDC dc,const VisualShape& s,const RECT& box){auto r=visualRect(s,box);if(s.kind=="text"||s.kind=="control"){if(s.kind=="control"){auto b=CreateSolidBrush(RGB(230,239,247));FillRect(dc,&r,b);DeleteObject(b);FrameRect(dc,&r,(HBRUSH)GetStockObject(GRAY_BRUSH));}SetTextColor(dc,rgb(s.color));SetBkMode(dc,TRANSPARENT);auto w=wide(s.caption);DrawTextW(dc,w.c_str(),int(w.size()),&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);return;}ui::drawShapeGdi(dc,s,r);}
bool drawVisualDirect(ui::Chrome& c,const Definition& d,const std::string& view,const RECT& b,int ni,int no,const VisualLookup& lookup,bool editing){
    const float x=float(b.left),y=float(b.top),w=float(b.right-b.left),h=float(b.bottom-b.top);
    c.fill(x,y,w,h,0xFFFFFF);c.border(x,y,w,h,ui::edge);
    for(auto& shape:d.visuals){if(shape.view!=view)continue;auto v=resolveVisual(shape,lookup,&d);if(!editing&&!v.visible)continue;const auto& a=editing?shape:v.shape;
        const float ax=x+float(a.x*w/100),ay=y+float(a.y*h/100),aw=float(a.w*w/100),ah=float(a.h*h/100);
        if(ui::symbolGeometry(a))ui::drawShape(c.factory(),c.target(),c.brush(),a,D2D1::RectF(ax,ay,ax+aw,ay+ah));
        else if(a.kind=="text"||a.kind=="control"){if(a.kind=="control"){c.fill(ax,ay,aw,ah,0xE6EFF6);c.border(ax,ay,aw,ah,ui::edge);}c.text(wide(a.caption),ax,ay,aw,ah,a.color,false,true);}}
    if(view=="basic"){Object o;o.in=ni;o.out=no;for(auto& n:ports(o,d)){auto a=visualAnchor(d,n,ni,no);if(!a){bool right=n=="B"||n[0]=='O';int i=n.size()>1?std::stoi(n.substr(1)):1,count=n.size()>1?std::max(1,right?no:ni):1;a=VisualPoint{right?100.:0.,100.*i/(count+1)};}float px=x+float(w*a->x/100),py=y+float(h*a->y/100);ui::drawPin(c.factory(),c.target(),c.brush(),{px,py},D2D1::RectF(x,y,x+w,y+h),inletPort(n),false,ui::accent,9);c.text(wide(n),px+6,py-10,32,20);}}
    return true;
}
struct VisualPreview {
    Definition definition;std::string view;int ni=0,no=0;VisualLookup lookup;std::function<void(const std::string&,double)> tune;std::function<void()> refresh;std::function<void(const std::string&)> error;bool done=false;int selected=-1;bool editing=false;ui::Chrome chrome;
    static RECT area(HWND h){RECT r{};GetClientRect(h,&r);return {20,35,std::max<LONG>(21,r.right-20),std::max<LONG>(36,r.bottom-32)};}
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){auto p=reinterpret_cast<VisualPreview*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_NCCREATE){p=static_cast<VisualPreview*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));}if(!p)return DefWindowProcW(h,m,w,l);try{
        if(m==WM_CREATE){if(p->refresh)SetTimer(h,1,250,nullptr);return 0;}
        if(m==WM_TIMER){p->refresh();InvalidateRect(h,nullptr,FALSE);return 0;}
        if(m==WM_SIZE){InvalidateRect(h,nullptr,FALSE);return 0;}
        if(m==WM_PAINT){PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);if(p->chrome.begin(dc,r)){p->chrome.fill(0,0,float(r.right),float(r.bottom),ui::panel);p->chrome.text(wide(p->definition.name+" / "+p->view),20,4,float(r.right-40),26,ui::ink,true);drawVisualDirect(p->chrome,p->definition,p->view,area(h),p->ni,p->no,p->lookup,p->editing);p->chrome.text(p->editing?L"Select a primitive to edit":p->tune?L"Click an editable control to change an online parameter":L"Preview using component defaults",20,float(r.bottom-28),float(r.right-40),24);if(p->chrome.end()){EndPaint(h,&ps);return 0;}}FillRect(dc,&r,(HBRUSH)(COLOR_WINDOW+1));SelectObject(dc,font());SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(55,75,90));auto b=area(h);FrameRect(dc,&b,(HBRUSH)GetStockObject(GRAY_BRUSH));drawText(dc,20,10,wide(p->definition.name+" / "+p->view));for(auto& s:p->definition.visuals)if(s.view==p->view){auto v=resolveVisual(s,p->lookup,&p->definition);if(p->editing)drawVisualGdi(dc,s,b);else if(v.visible)drawVisualGdi(dc,v.shape,b);}if(p->view=="basic"){Object o;o.in=p->ni;o.out=p->no;for(auto& n:ports(o,p->definition)){auto a=visualAnchor(p->definition,n,p->ni,p->no);if(!a){bool right=n=="B"||n[0]=='O';int i=1,count=1;if(n.size()>1){i=std::stoi(n.substr(1));count=std::max(1,right?p->no:p->ni);}a=VisualPoint{right?100.:0.,100.*i/(count+1)};}int x=int(b.left+(b.right-b.left)*a->x/100),y=int(b.top+(b.bottom-b.top)*a->y/100);auto brush=CreateSolidBrush(RGB(22,123,157));auto old=SelectObject(dc,brush);SelectObject(dc,old);DeleteObject(brush);ui::drawPinGdi(dc,{double(x),double(y)},b,inletPort(n),false,0x167B9D,9);drawText(dc,x+6,y-8,wide(n));}}
        SetTextColor(dc,RGB(55,75,90));drawText(dc,20,r.bottom-22,p->editing?L"Click a primitive to select it for editing (topmost wins).":p->tune?L"Click an editable control to change an online parameter.":L"Preview using component defaults / test dimensions.");EndPaint(h,&ps);return 0;}
        if(m==WM_LBUTTONDOWN&&(p->tune||p->editing)){POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};auto b=area(h);for(size_t i=p->definition.visuals.size();i>0;--i){auto& s=p->definition.visuals[i-1];if(s.view!=p->view||(!p->editing&&s.kind!="control"))continue;auto v=resolveVisual(s,p->lookup,&p->definition);auto r=visualRect(p->editing?s:v.shape,b);if(s.kind=="line"||s.kind=="lineup")InflateRect(&r,5,5);if((!p->editing&&!v.visible)||!PtInRect(&r,pt))continue;if(p->editing){p->selected=int(i-1);p->done=true;DestroyWindow(h);return 0;}auto current=p->lookup(s.field);if(!current)throw Error("Live field unavailable");auto f=std::find_if(p->definition.params.begin(),p->definition.params.end(),[&](const Var& v){return s.field=="param."+v.name;});if(f==p->definition.params.end())throw Error("Unknown parameter");auto a=form(h,L"Online parameter",{parameterField(*f,*current)});if(a){p->tune(s.field,number((*a)[0]));p->refresh();InvalidateRect(h,nullptr,FALSE);}return 0;}}
        if(m==WM_CLOSE){p->done=true;DestroyWindow(h);return 0;}if(m==WM_DESTROY){KillTimer(h,1);p->done=true;return 0;}
    }catch(const std::exception& e){if(p->error)p->error(e.what());if(m!=WM_PAINT&&m!=WM_TIMER)notice(h,wide(e.what()).c_str(),L"HydraSIM visual editor",MB_ICONERROR);}return DefWindowProcW(h,m,w,l);}
    int show(HWND owner){WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=proc;c.lpszClassName=L"HydraVisualPreview";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&c);auto title=wide("HydraSIM | "+view+" | "+definition.name);auto h=CreateWindowExW(WS_EX_DLGMODALFRAME,c.lpszClassName,title.c_str(),WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME,CW_USEDEFAULT,CW_USEDEFAULT,600,440,owner,nullptr,c.hInstance,this);if(!h)throw Error("Cannot create visual preview");EnableWindow(owner,FALSE);ShowWindow(h,SW_SHOW);MSG msg{};while(!done){int r=GetMessageW(&msg,nullptr,0,0);if(r<=0){if(!r)PostQuitMessage(int(msg.wParam));break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(IsWindow(h))DestroyWindow(h);EnableWindow(owner,TRUE);SetActiveWindow(owner);return selected;}
};

struct App {
    fs::path root,path;Trace trace;std::unique_ptr<Runtime> runtime;Library library;Plant offline;OnlineSnapshot online;std::optional<BuildArtifact> prepared;std::future<BuildArtifact> build;std::future<fs::path> devBuild;std::string buildText,activeText,lastError;bool wireMode=false;
    std::vector<RoutePoint> wireBends;std::vector<ChartPin> wireTargets;std::string wireError;POINT wireDown{};bool wirePress=false;std::optional<ChartPin> wireStart;POINT wireMouse{};std::string selectedObject,dragObject;POINT dragOrigin{},dragCurrent{};double dragScale=1;HWND win{},editor{},source{},status{},offlineCanvas{},onlineCanvas{},onlineText{},objectId{},inCount{},outCount{},typeBox{},fieldIndex{},fieldValue{},offlineLabel{},onlineLabel{},sourceLabel{},idLabel{},inLabel{},outLabel{},typeLabel{},fieldLabel{},valueLabel{};std::map<int,HWND> buttons;HFONT mono{};
    EditHistory history; std::string offChart="Main",onChart="Main",navKey,tabKey,devKey,libDrag;
    Viewport offView,onView; ChartViewCache offlineViews,onlineViews; ui::ChartTabSet offChartTabs,onChartTabs; bool snap=true,rawVisible=false,panning=false; POINT panOrigin{}; HWND panCanvas{};
    HWND nav{},offTabs{},onTabs{},libList{},libSearch{},libLabel{},navLabel{},devGrid{},gridLabel{},inspector{},inspectorLabel{};
    std::string onlineSelected,inspectorKey;bool inspectOnline=false;
    bool refreshingNav=false; std::map<HTREEITEM,std::string> navCharts;std::map<HTREEITEM,std::string> navOnlineCharts;
    ID2D1Factory* d2d{}; ID2D1HwndRenderTarget* chartTargets[2]{}; IDWriteFactory* dw{}; IDWriteTextFormat* format{}; bool renderFallbackLogged=false;
    ui::Chrome chrome,buttonChrome,devChrome;ui::Layout geometry;ui::View viewMode=ui::View::offline;
    HWND plcTable{},plcLabel{},plcAdd{},plcTest{}; HWND tagTable{},tagTitle{},tagHint{},tagFilter{},libraryPreview{},openCoupling{}; std::vector<HWND> tagTools; bool couplingEditor=false,projectEditor=false; HWND projectTable{},projectTitle{},projectHint{},libraryScope{}; std::vector<std::pair<int,std::string>> projectRows; std::string projectKey; std::string tagDrag; std::vector<std::string> signalTags; HWND signalSearch{},signalOrigin{},signalDirection{},signalType{},signalHint{}; HTREEITEM couplingNode{},newChartNode{},settingsNode{},monitorNode{},snapshotNode{}; std::map<HTREEITEM,int> navActions; std::map<HTREEITEM,std::string> navNodeKeys; std::map<std::string,bool> navExpanded; std::map<std::string,std::string> navSelection; std::string navContext; std::map<HTREEITEM,std::string> libraryLeaves,libraryNodeKeys; std::map<std::string,bool> libraryExpanded; bool libraryWasFiltered=false; std::array<HTREEITEM,15> devNodes{}; bool refreshingLibrary=false,refreshingDev=false; std::string tagKey;int tagSort=-1;bool tagAscending=true;std::string plcKey;
    HWND viewOff{},viewOn{},viewSplit{},devNav{},devPreview{},devHelp{},taskTabs{},taskInfo{},signalTable{},devGeneralGrid{},leftSplitter{},rightSplitter{};
    std::vector<HWND> devActions,chartTools;std::vector<std::pair<HWND,ui::Rect>> headings;int devPage=0,taskPage=0,leftWidth=267,rightWidth=231;std::string signalKey,devGeneralKey;std::wstring devTreeTitle;bool blankComponent=true,inspectorShown=true;HWND devLibraryStart{};bool chromeFailure=false;
    hydra::editor::SourceEditor codeEditor;
    std::string compileType,compiledSource,compiledDefinition;unsigned long long compileSequence{};
    std::string savedDraft,savedSource;std::wstring documentTitle;bool testPlayback=false;
    std::optional<Object> copiedObject;
    POINT insertPoint{40,40};
    HWND tip{};
    ui::EditorWorkspace editors; HWND editorTabs{},closeEditor{},portalTitle{},portalHint{},portalToggle{},propertyToggle{},propertySplitter{};
    ui::Rect devBody{}; HWND devTabs{},sourceGutter{}; int gutterFirst=-1,gutterCount=-1,gutterCaret=-1;
    std::vector<HWND> portalTools; std::vector<ui::EditorPage> renderedEditors; bool portalEditor=false,noEditor=false,hardwareEditor=false; std::unique_ptr<S7Link> s7; std::vector<std::size_t> hwRows; HWND hwJoin{},hwAdd{},hwConnect{},hwDisconnect{},hwScale{},hwLow{},hwHigh{},hwTitle{},hwHint{},hwFilter{},hwTable{},hwImport{},hwRemove{}; std::string stationShown; std::map<HTREEITEM,std::string> navStations;
    // SIMIT snapshots live in the project folder (Snapshots/*.hsnap) and in the running simulation; backtracks only in the simulation.
    std::map<HTREEITEM,std::string> navSnapshots; std::map<HTREEITEM,std::size_t> navBacktracks; std::vector<std::string> snapFiles; std::string snapFilesFor="\x01";
    fs::path snapshotDir()const{return path.empty()?fs::path():path.parent_path()/"Snapshots";}
    const std::vector<std::string>& snapshotFiles(){const auto d=snapshotDir().string();if(d!=snapFilesFor){snapFilesFor=d;snapFiles.clear();std::error_code ec;if(!d.empty()&&fs::is_directory(d,ec))for(auto& f:fs::directory_iterator(d,ec))if(f.path().extension()==".hsnap")snapFiles.push_back(f.path().stem().string());std::sort(snapFiles.begin(),snapFiles.end());}return snapFiles;}
    std::vector<std::string> allSnapshots(){auto r=snapshotFiles();if(runtime&&online.loaded)for(auto& n:runtime->snapshotNames())if(std::find(r.begin(),r.end(),n)==r.end())r.push_back(n);std::sort(r.begin(),r.end());return r;}
    void takeSnapshot(){
        if(!online.loaded)throw Error("Initialize or start the simulation before taking a snapshot");
        std::time_t now=std::time(nullptr);std::tm tm{};localtime_s(&tm,&now);char b[40];std::strftime(b,sizeof b,"%Y-%m-%d %H.%M.%S",&tm);std::string name=b;
        {auto existing=allSnapshots();for(int k=2;std::find(existing.begin(),existing.end(),name)!=existing.end();++k)name=std::string(b)+" ("+std::to_string(k)+")";}
        runtime->captureSnapshot(name);
        if(!snapshotDir().empty()){fs::create_directories(snapshotDir());write(snapshotDir()/(name+".hsnap"),runtime->stateText());snapFilesFor="\x01";}
        trace.log(Severity::info,"Snapshot","Saved snapshot "+name+(snapshotDir().empty()?" (save the project to keep snapshots)":""));navKey.clear();updateNav();
    }
    void loadSnapshot(const std::string& name){
        if(!online.loaded)throw Error("Initialize or start the simulation before loading a snapshot");
        auto names=runtime->snapshotNames();if(std::find(names.begin(),names.end(),name)!=names.end())runtime->restoreSnapshot(name,true);
        else{auto f=snapshotDir()/(name+".hsnap");if(snapshotDir().empty()||!fs::exists(f))throw Error("Snapshot not found: "+name);runtime->applyStateText(read(f),true);}
        startCouplings();setMode(ui::View::online);
    }
    void removeSnapshot(const std::string& name){
        std::error_code ec;if(!snapshotDir().empty())fs::remove(snapshotDir()/(name+".hsnap"),ec);
        if(runtime&&online.loaded){auto names=runtime->snapshotNames();if(std::find(names.begin(),names.end(),name)!=names.end())runtime->deleteSnapshot(name);}
        snapFilesFor="\x01";navKey.clear();updateNav();trace.log(Severity::info,"Snapshot","Deleted snapshot "+name);
    } HWND propertyTabs{},cellEditor{}; std::string cellObject,cellStart; std::function<void(const std::string&)> cellCheck; bool cellChoice=false,cellOnline=false; LPARAM cellSerial=0; std::vector<std::string> cellValues; HWND emptyHint{},closeAll{}; int propertyHeight=-1;
    // ---- SIMIT shell: panes, cards, editor tabs, property categories ----
    struct Caption{ui::Rect r;std::wstring text;int style;};std::vector<Caption> captions;
    std::vector<ui::Rect> cardTabs;
    struct BottomTab{ui::Rect r;std::wstring label;ui::TreeIcon icon;bool active;};std::vector<BottomTab> bottomTabs;
    struct EditorEntry{std::wstring label;ui::TreeIcon icon;bool active;std::function<void()> open;};
    ui::simit::ShellState shellState;ui::simit::Shell frame;int card=0;bool propsDiagnostics=false,splitHorizontal=false,pendingInit=false,pendingStart=false,devShown=true;
    std::vector<std::pair<ui::Rect,std::function<void()>>> zones;
    HWND diagList{},realTime{},templateList{},projectList{},signalName{},signalReset{},zoomBox{};std::vector<HWND> topTools;std::set<HWND> iconTools,flatTools;
    bool distributionEditor=false,messagesEditor=false,findEditor=false,checkEditor=false,otherEditor=false;
    // SIMIT scripts: Scripts/*.script in the project folder, edited in the script editor and run by the runtime.
    bool scriptEditor=false;HWND scriptEdit{},scriptState{};std::vector<HWND> scriptTools,scriptAnswers;std::string scriptShown,scriptStatusShown,scriptRuntimeShown;std::map<HTREEITEM,std::string> navScripts;
    fs::path scriptDir()const{return path.empty()?fs::path():path.parent_path()/"Scripts";}
    std::vector<std::string> scriptNames()const{std::vector<std::string> r;std::error_code ec;if(!scriptDir().empty()&&fs::is_directory(scriptDir(),ec))for(auto& f:fs::directory_iterator(scriptDir(),ec))if(f.path().extension()==".script")r.push_back(f.path().stem().string());std::sort(r.begin(),r.end());return r;}
    void saveScriptEdit(){if(!scriptEdit||scriptShown.empty()||scriptDir().empty())return;if(!SendMessageW(scriptEdit,EM_GETMODIFY,0,0))return;std::string t;for(char c:text(scriptEdit))if(c!='\r')t+=c;fs::create_directories(scriptDir());write(scriptDir()/(scriptShown+".script"),t);SendMessageW(scriptEdit,EM_SETMODIFY,FALSE,0);}
    std::string scriptText(){std::string t;for(char c:text(scriptEdit))if(c!='\r')t+=c;return t;}
    void openScript(const std::string& name){saveScriptEdit();scriptShown=name;const auto f=scriptDir()/(name+".script");std::string t;for(char c:fs::exists(f)?read(f):std::string())if(c!='\r')t+=c;put(scriptEdit,t);SendMessageW(scriptEdit,EM_SETMODIFY,FALSE,0);openWorkspace(ui::EditorPage::script);}
    CompiledScript compileShownScript(){if(scriptShown.empty())throw Error("Open a script first");saveScriptEdit();const auto dir=scriptDir();
        try{auto c=compileScript(scriptShown,scriptText(),[dir](const std::string& n){fs::path p(n);if(!p.is_absolute())p=dir/p;p+=".script";if(!fs::exists(p))throw Error("Script file not found: "+p.string());return read(p);});
            scriptStatusShown="Syntax correct ("+std::to_string(c.code.size())+" instructions)";SetWindowTextW(scriptState,wide(scriptStatusShown).c_str());return c;}
        catch(const std::exception& e){scriptStatusShown=e.what();SetWindowTextW(scriptState,wide(scriptStatusShown).c_str());throw;}}
    void setScriptProperty(int cycle,int block){auto t=scriptText();const int c=cycle?cycle:scriptCycle(t);const bool b=block<0?scriptBlocksGui(t):block==1;t=setScriptMeta(t,c,b);put(scriptEdit,t);SendMessageW(scriptEdit,EM_SETMODIFY,TRUE,0);saveScriptEdit();refreshInspector();}HWND distList{},msgList{},findBox{},replaceBox{},resultList{},checkList{},hwOutTable{},hwOutFilter{};std::vector<HWND> distTools,msgTools,findTools,checkTools;std::vector<std::size_t> hwOutRows;std::vector<std::pair<std::string,std::string>> findHits;int lastColumns=-1;std::string msgKey;
    fs::path openRequest;HIMAGELIST largeImages{};
    std::set<HTREEITEM> navMuted;std::vector<std::string> openCharts;std::vector<int> devOpen{0};std::string diagKey;std::map<HTREEITEM,fs::path> templateFiles,projectFiles;
    // S7-1500 stations run in PLCSIM Advanced; S7-300/400 in classic PLCSIM.
    std::string plcsimName()const{return std::any_of(offline.stations.begin(),offline.stations.end(),[](const auto& s){return s.family.find("1500")!=std::string::npos||s.cpu.find("15")==4;})?"PLCSIM Advanced":"PLCSIM";}
    std::vector<std::wstring> cardNames()const{
#ifdef HYDRA_DEV
        if(devPage==PG_GENERAL)return {L"Components",L"Enumeration types",L"Connection types"};
        if(devPage==PG_CONNECTORS)return {L"Connection types",L"Components"};
        if(devPage==PG_PARAMETER)return {L"Enumeration types",L"Components"};
        if(devPage>=PG_INIT&&devPage<=PG_TOPOLOGY)return {L"Signals",L"Enumeration types",L"Components"};
        if(devPage>=PG_BASIC&&devPage<=PG_WINDOW)return {L"Graphic",L"Controls",L"Signals",L"Components"};
        return {L"Components"};
#else
        // As in SIMIT the cards follow the active editor.
        if(noEditor||portalEditor||!editorOpen())return {L"Macros",L"Templates",L"Projects"};
        if(distributionEditor)return {L"Projects"};
        if(hardwareEditor||couplingEditor)return {L"Signals"};
        if(projectEditor)return {L"Templates",L"Projects"};
        if(otherEditor)return {L"Macros",L"Templates",L"Projects"};
        return {L"Components",L"Controls",L"Macros",L"Graphic",L"Templates",L"Projects",L"Signals"};
#endif
    }
    std::wstring cardWanted;std::vector<std::wstring> lastCards;
    void applyCard(){
        card=std::clamp(card,0,int(cardNames().size())-1);
#ifdef HYDRA_DEV
        refreshDevCard();
#else
        const auto name=cardNames()[size_t(card)];static const std::vector<std::pair<std::wstring,int>> pages{{L"Components",0},{L"Controls",4},{L"Macros",6},{L"Graphic",5},{L"Templates",7},{L"Projects",8},{L"Signals",1}};
        for(auto& [n,pg]:pages)if(n==name)taskPage=pg;libraryWasFiltered=true;
        if(name==L"Components"||name==L"Controls"||name==L"Macros"||name==L"Graphic")refreshLibList();if(name==L"Templates")refreshTemplates();if(name==L"Projects")refreshProjects();if(name==L"Signals"){signalKey.clear();refreshSignalTable();}
#endif
    }
    bool editorOpen()const{
#ifdef HYDRA_DEV
        return devShown;
#else
        return !noEditor&&!(editors.active()==ui::EditorPage::charts&&openCharts.empty()&&!portalEditor);
#endif
    }
    static std::string leaf(const std::string& chart){auto at=chart.rfind('/');return at==std::string::npos?chart:chart.substr(at+1);}
    std::vector<EditorEntry> editorList(){
        std::vector<EditorEntry> v;
#ifdef HYDRA_DEV
        for(int page:devOpen)v.push_back({pageName(page),pageIcon(page),devShown&&page==devPage,[this,page]{devShown=true;setDevPage(page);}});
#else
        for(auto page:editors.pages()){
            if(page==ui::EditorPage::portal||page==ui::EditorPage::none)continue;
            if(page==ui::EditorPage::charts){const bool sim=viewMode==ui::View::online;for(auto& chart:openCharts){const bool act=editors.active()==page&&!noEditor&&chart==(sim?onChart:offChart);v.push_back({wide(leaf(chart)),ui::TreeIcon::chart,act,[this,chart]{openChart(chart);}});}continue;}
            std::wstring label=page==ui::EditorPage::script?wide(scriptShown):page==ui::EditorPage::distribution?L"Distribution":page==ui::EditorPage::messages?L"Messages":page==ui::EditorPage::find?L"Find & replace":page==ui::EditorPage::check?L"Consistency check":page==ui::EditorPage::manager?L"Project manager":page==ui::EditorPage::coupling?wide(offline.couplingName):page==ui::EditorPage::hardware?wide(stationShown.empty()?std::string("PLC"):stationShown):L"Editor";
            v.push_back({label,page==ui::EditorPage::manager?ui::TreeIcon::manager:ui::TreeIcon::coupling,editors.active()==page&&!noEditor,[this,page]{openWorkspace(page);}});
        }
#endif
        return v;
    }
    std::wstring editorTitle(){
#ifdef HYDRA_DEV
        return pageName(devPage);
#else
        if(portalEditor)return L"Portal";if(projectEditor)return L"Project manager";if(distributionEditor)return L"Distribution";if(messagesEditor)return L"Messages";if(findEditor)return L"Find & replace";if(checkEditor)return L"Consistency check";if(scriptEditor)return wide(scriptShown+" (Script)");if(couplingEditor)return wide(offline.couplingName+" (Modbus TCP)");
        if(hardwareEditor){auto* s=shownStation();return wide((s?s->name:std::string("PLC"))+(s&&s->family.rfind("S7",0)==0&&s->order.rfind("6ES7 5",0)!=0?" (PLCSIM V5.x)":" ("+plcsimName()+")"));}
        if(viewMode==ui::View::split)return wide(offChart+"  |  "+onChart+" (simulation)");
        return wide(viewMode==ui::View::online?onChart:offChart);
#endif
    }
    std::vector<std::wstring> categoryNames()const{
#ifdef HYDRA_DEV
        return {L"General"};
#else
        if(projectEditor||couplingEditor||hardwareEditor||portalEditor||otherEditor)return {L"General"};
        if((inspectOnline?onlineSelected:selectedObject).empty())return {L"General"}; // a chart: General only, as in SIMIT
        return {L"General",L"Input",L"Output",L"Parameter",L"State"};
#endif
    }
    void selectCategory(int i){
#ifndef HYDRA_DEV
        finishCellEdit(true);if(propertyTabs){TabCtrl_SetCurSel(propertyTabs,i);refreshInspector();}
#endif
        (void)i;InvalidateRect(win,nullptr,FALSE);
    }
    int currentCategory()const{return propertyTabs?std::max(0,int(TabCtrl_GetCurSel(propertyTabs))):0;}
    std::wstring propsTitle(){
#ifdef HYDRA_DEV
        if(auto* r=selectedDevRow())return wide(r->name);
        return wide(text(editor).empty()?std::string("Component"):[&]{try{return parseDefinition(text(editor)).name;}catch(const std::exception&){return std::string("Component");}}());
#else
        if(distributionEditor){auto* s=selectedDistributionStation();return s?wide(s->name):L"Localhost";}
        if(!projectEditor&&!couplingEditor&&!hardwareEditor&&!otherEditor&&!portalEditor){if(inspectOnline&&!onlineSelected.empty())return wide(onlineSelected);if(!inspectOnline&&!selectedObject.empty())return wide(selectedObject);}
        return editorTitle();
#endif
    }
    void openChart(const std::string& chart){
#ifndef HYDRA_DEV
        if(std::find(openCharts.begin(),openCharts.end(),chart)==openCharts.end())openCharts.push_back(chart);
        const bool sim=viewMode==ui::View::online&&online.loaded&&std::find(online.plant.charts.begin(),online.plant.charts.end(),chart)!=online.plant.charts.end();
        activateEditor(ui::EditorPage::charts);selectChart(!sim,chart);relayout();
#else
        (void)chart;
#endif
    }
    void closeActiveEditor(){
#ifdef HYDRA_DEV
        auto it=std::find(devOpen.begin(),devOpen.end(),devPage);if(it!=devOpen.end())devOpen.erase(it);
        if(devOpen.empty())devShown=false;else setDevPage(devOpen.back());relayout();
#else
        if(editors.active()==ui::EditorPage::charts&&!noEditor){const auto current=viewMode==ui::View::online?onChart:offChart;std::erase(openCharts,current);
            if(!openCharts.empty()){openChart(openCharts.back());return;}}
        command(EDITORCLOSE);
#endif
    }
    void minimizeEditor(){
#ifdef HYDRA_DEV
        devShown=false;relayout();
#else
        activateEditor(ui::EditorPage::none);relayout();
#endif
    }
    void refreshDiagnostics(){
        if(!diagList||!IsWindowVisible(diagList))return;const auto rev=std::to_string(trace.revision())+"|"+wtextNarrow(propsTitle());if(rev==diagKey)return;diagKey=rev;
        const auto subject=wtextNarrow(propsTitle());auto entries=trace.snapshot();std::vector<const TraceEntry*> shown;
        for(auto it=entries.rbegin();it!=entries.rend()&&shown.size()<300;++it)if(it->severity!=Severity::debug&&(subject.empty()||it->message.find(subject)!=std::string::npos||it->severity>=Severity::warning))shown.push_back(&*it);
        SendMessageW(diagList,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(diagList);int row=0;
        for(auto* e:shown){setCell(diagList,row,0,e->severity==Severity::error?"Error":e->severity==Severity::warning?"Warning":"Info");setCell(diagList,row,1,e->source);setCell(diagList,row,2,e->message);++row;}
        SendMessageW(diagList,WM_SETREDRAW,TRUE,0);InvalidateRect(diagList,nullptr,FALSE);
    }
    static std::string wtextNarrow(const std::wstring& s){if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);std::string r(size_t(n),'\0');WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);return r;}
    void refreshTemplates(){
#ifndef HYDRA_DEV
        if(!templateList)return;SendMessageW(templateList,WM_SETREDRAW,FALSE,0);TreeView_DeleteAllItems(templateList);templateFiles.clear();
        auto group=[&](const std::string& title,const fs::path& folder,bool canCreate){auto top=treeItem(templateList,TVI_ROOT,title,ui::TreeIcon::folder);
            std::error_code e;if(fs::is_directory(folder,e))for(auto& f:fs::recursive_directory_iterator(folder,e))if(f.path().extension()==".htpl"){auto node=treeItem(templateList,top,f.path().stem().string(),ui::TreeIcon::chart);templateFiles[node]=f.path();}
            if(canCreate)templateFiles[treeItem(templateList,top,"New template",ui::TreeIcon::add)]=fs::path();TreeView_Expand(templateList,top,TVE_EXPAND);};
        group("Basic templates",root/"Libraries"/"Templates",false);group("User templates",root/"Libraries"/"Global"/"Templates",true);if(!path.empty())group("Project templates",path.parent_path()/"Templates",true);
        SendMessageW(templateList,WM_SETREDRAW,TRUE,0);
#endif
    }
    void refreshProjects(){
#ifndef HYDRA_DEV
        if(!projectList)return;SendMessageW(projectList,WM_SETREDRAW,FALSE,0);TreeView_DeleteAllItems(projectList);projectFiles.clear();
        auto examples=treeItem(projectList,TVI_ROOT,"Example projects",ui::TreeIcon::folder);std::error_code e;
        for(auto& f:fs::directory_iterator(root/"Examples",e))if(f.path().extension()==".hplant")projectFiles[treeItem(projectList,examples,f.path().stem().string(),ui::TreeIcon::project)]=f.path();
        TreeView_Expand(projectList,examples,TVE_EXPAND);
        if(!path.empty()&&path.parent_path()!=root/"Examples"){auto here=treeItem(projectList,TVI_ROOT,"Current folder",ui::TreeIcon::folder);for(auto& f:fs::directory_iterator(path.parent_path(),e))if(f.path().extension()==".hplant")projectFiles[treeItem(projectList,here,f.path().stem().string(),ui::TreeIcon::project)]=f.path();TreeView_Expand(projectList,here,TVE_EXPAND);}
        SendMessageW(projectList,WM_SETREDRAW,TRUE,0);
#endif
    }
    bool shellClick(POINT logicalPoint){
        // Property categories change with the selection, so they are hit-tested live.
        if(editorOpen()&&inspectorShown&&!propsDiagnostics&&ui::simit::inside(frame.propsCats,logicalPoint)){const int i=(logicalPoint.y-frame.propsCats.y-4)/21;const auto names=categoryNames();if(i>=0&&i<int(names.size())){selectCategory(i);return true;}}
        for(auto& [r,act]:zones)if(ui::simit::inside(r,logicalPoint)){auto run=act;try{run();}catch(const std::exception& e){lastError=e.what();trace.log(Severity::error,"Workspace",e.what());}return true;}return false;}
    bool paintMenu(const DRAWITEMSTRUCT& d){
        return ui::simit::drawMenu(win,d,[this](HDC dc,RECT r,int id,bool off){RECT box{r.left+(r.right-r.left-ui::pixels(win,16))/2,r.top+(r.bottom-r.top-ui::pixels(win,16))/2,0,0};box.right=box.left+ui::pixels(win,16);box.bottom=box.top+ui::pixels(win,16);
            if(buttonChrome.begin(dc,box,ui::dpi(win))){buttonChrome.fill(0,0,16,16,ui::simit::chrome);ui::simitIcon(buttonChrome,id,0,0,off);buttonChrome.end();}});
    }
    void refreshEditorTabs(){if(!editorTabs)return;auto pages=editors.pages();if(pages!=renderedEditors){TabCtrl_DeleteAllItems(editorTabs);renderedEditors=pages;for(auto page:pages){const wchar_t* name=page==ui::EditorPage::charts?L"Charts":page==ui::EditorPage::manager?L"Project manager":page==ui::EditorPage::hardware?L"PLC hardware":page==ui::EditorPage::coupling?L"PLC configuration":L"Portal";TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(name);SendMessageW(editorTabs,TCM_INSERTITEMW,TabCtrl_GetItemCount(editorTabs),reinterpret_cast<LPARAM>(&item));}}auto it=std::find(pages.begin(),pages.end(),editors.active());TabCtrl_SetCurSel(editorTabs,int(it-pages.begin()));EnableWindow(closeEditor,editors.active()!=ui::EditorPage::none);EnableWindow(closeAll,!editors.pages().empty());}
    void activateEditor(ui::EditorPage page){if(cellEditor)PostMessageW(win,WM_APP+21,TRUE,cellSerial);editors.open(page);couplingEditor=page==ui::EditorPage::coupling;projectEditor=page==ui::EditorPage::manager;portalEditor=page==ui::EditorPage::portal;hardwareEditor=page==ui::EditorPage::hardware;distributionEditor=page==ui::EditorPage::distribution;messagesEditor=page==ui::EditorPage::messages;findEditor=page==ui::EditorPage::find;checkEditor=page==ui::EditorPage::check;if(scriptEditor&&page!=ui::EditorPage::script)saveScriptEdit();scriptEditor=page==ui::EditorPage::script;otherEditor=distributionEditor||messagesEditor||findEditor||checkEditor||scriptEditor;noEditor=page==ui::EditorPage::none;if(page!=ui::EditorPage::charts){viewMode=ui::View::offline;inspectOnline=false;cancelWire();}refreshEditorTabs();}
    void openWorkspace(ui::EditorPage page){activateEditor(page);updateNav();refreshInspector();refreshSignalTable();relayout();if(noEditor){refreshingNav=true;TreeView_SelectItem(nav,nullptr);refreshingNav=false;}}

    std::vector<std::unique_ptr<std::wstring>> hints;
    fs::path layoutFile()const{return root/".hydra"/(runtime?"plant-layout.ini":"dev-layout.ini");}
    bool dirty()const{return text(editor)!=savedDraft || (source && fullSource()!=savedSource);}
    void markSaved(){savedDraft=text(editor);savedSource=source?fullSource():"";}
    bool discardDraft(){return !dirty() || notice(win,L"Discard unsaved document changes?",L"Unsaved changes",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES;}
    HBRUSH shellBrush=CreateSolidBrush(rgb(ui::shell));HIMAGELIST navigationImages{};
    std::string previewKey;std::optional<Definition> previewDefinition;std::string previewError;

    App():root(findRoot()),trace(root/".hydra"/"logs"/(
#ifdef HYDRA_DEV
    "HydraDEV-"
#else
    "HydraPLANT-"
#endif
    +std::to_string(GetCurrentProcessId())+".log")){
#ifndef HYDRA_DEV
    runtime=std::make_unique<Runtime>(trace);
#endif
    testPlayback=fs::exists(root/".acceptance-fixture");trace.log(Severity::info,"Application",std::string("Started HydraSIM ")+ui::releaseVersion+" | build "+ui::buildId+" | executable: "+(desktop::binaryDir()/(runtime?"HydraPLANT.exe":"HydraDEV.exe")).string()+" | root: "+root.string());}
    ~App(){if(format)format->Release();if(dw)dw->Release();for(auto* t:chartTargets)if(t)t->Release();if(d2d)d2d->Release();if(shellBrush)DeleteObject(shellBrush);if(navigationImages)ImageList_Destroy(navigationImages);}
    HWND ctrl(const wchar_t* cls,const wchar_t* label,DWORD style,int id=0,DWORD ex=0){auto h=CreateWindowExW(ex,cls,label,WS_CHILD|WS_VISIBLE|style,0,0,0,0,win,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);if(!h)throw Error("Failed to create UI control");SendMessageW(h,WM_SETFONT,(WPARAM)ui::scaledFont(win),TRUE);return h;}
    HWND label(const wchar_t* s){return ctrl(L"STATIC",s,SS_LEFT);}
    void updateFonts(){
        mono=ui::scaledFont(win,true);codeEditor.dirty();
        for(HWND child=GetWindow(win,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
            bool code=child==source||child==editor||child==onlineText;
            SendMessageW(child,WM_SETFONT,(WPARAM)ui::scaledFont(win,code),TRUE);
        }
    }
    HWND edit(bool readonly=false,bool multi=true){auto h=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|(multi?(ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|WS_HSCROLL):0)|(readonly?ES_READONLY:0)|WS_TABSTOP,0,WS_EX_CLIENTEDGE);SendMessageW(h,EM_SETLIMITTEXT,8*1024*1024,0);if(multi&&mono)SendMessageW(h,WM_SETFONT,(WPARAM)mono,TRUE);return h;}
    HWND tool(const wchar_t* s,int id){
        auto h=ctrl(L"BUTTON",s,BS_OWNERDRAW|WS_TABSTOP,id);
        std::wstring hint=s;
        switch(id){
            case COMPILE:hint=L"Compile a snapshot of the current draft using MSVC";break;
            case LOAD:hint=L"Deploy the prepared revision to the online runtime";break;
            case STEP:hint=L"Advance a paused simulation by one configured time step";break;
            case RESET:hint=L"Restore compiled initial values and clear experiments";break;
            case ADD:hint=L"Insert a component on the active offline chart";break;
            case PLANTWIRE:hint=L"Click an input and an output in either order, or click two compatible physical ports";break;
            case TRACECLEAR:hint=L"Clear displayed events and keep the persistent log";break;
            case PUBLISH:hint=L"Compile the component and publish its source and binary";break;
        }
        hints.push_back(std::make_unique<std::wstring>(std::move(hint)));
        TOOLINFOW info{sizeof(info)};info.uFlags=TTF_IDISHWND|TTF_SUBCLASS;info.hwnd=win;info.uId=reinterpret_cast<UINT_PTR>(h);info.lpszText=hints.back()->data();
        SendMessageW(tip,TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&info));return h;
    }
    void button(const wchar_t* s,int id){buttons.emplace(id,tool(s,id));}
    HTREEITEM treeItem(HWND tree,HTREEITEM parent,const std::string& name,ui::TreeIcon icon){
        auto caption=wide(name); TVINSERTSTRUCTW item{};item.hParent=parent;item.hInsertAfter=TVI_LAST;
        item.item.mask=TVIF_TEXT|TVIF_IMAGE|TVIF_SELECTEDIMAGE;item.item.pszText=caption.data();if(parent==TVI_ROOT){item.item.mask|=TVIF_STATE;item.item.stateMask=TVIS_BOLD;item.item.state=TVIS_BOLD;}
        item.item.iImage=item.item.iSelectedImage=static_cast<int>(icon);
        return reinterpret_cast<HTREEITEM>(SendMessageW(tree,TVM_INSERTITEMW,0,reinterpret_cast<LPARAM>(&item)));
    }
    void makeNavIcons(){
        // Use an explicit 32-bit alpha channel, never a color-keyed magenta bitmap.
        const int size=std::max(1,ui::pixels(win,16));
        auto images=ImageList_Create(size,size,ILC_COLOR32,static_cast<int>(ui::TreeIcon::count),0);
        if(!images)return;
        for(int i=0;i<static_cast<int>(ui::TreeIcon::count);++i){
            BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=size;info.bmiHeader.biHeight=-size;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
            void* bits=nullptr;auto bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&bits,nullptr,0);
            if(!bitmap||!bits){if(bitmap)DeleteObject(bitmap);ImageList_Destroy(images);return;}
            auto pixels=ui::iconPixels(static_cast<ui::TreeIcon>(i));auto dst=static_cast<std::uint32_t*>(bits);
            for(int y=0;y<size;++y)for(int x=0;x<size;++x)dst[y*size+x]=pixels[(y*16/size)*16+x*16/size];
            auto added=ImageList_Add(images,bitmap,nullptr);DeleteObject(bitmap);if(added!=i){ImageList_Destroy(images);return;}
        }
        auto old=navigationImages;navigationImages=images;
        for(auto tree:{nav,libList,devNav})if(tree){TreeView_SetImageList(tree,images,TVSIL_NORMAL);TreeView_SetItemHeight(tree,ui::pixels(win,22));TreeView_SetBkColor(tree,RGB(246,249,251));TreeView_SetTextColor(tree,rgb(ui::ink));}
        if(old)ImageList_Destroy(old);
    }
    std::string selectedLibraryType()const{if(!libList)return {};auto at=libraryLeaves.find(TreeView_GetSelection(libList));return at==libraryLeaves.end()?std::string{}:at->second;}
    void listColumns(HWND list,std::initializer_list<std::pair<const wchar_t*,int>> columns){int i=0;for(auto& [name,width]:columns){LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=const_cast<wchar_t*>(name);c.cx=ui::pixels(win,width);SendMessageW(list,LVM_INSERTCOLUMNW,i++,reinterpret_cast<LPARAM>(&c));}ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);}
    void setMode(ui::View mode){activateEditor(ui::EditorPage::charts);viewMode=mode;wireMode=false;cancelWire();lastError.clear();if(buttons.count(PLANTWIRE))putw(buttons.at(PLANTWIRE),L"Wire mode");if(mode==ui::View::offline)inspectOnline=false;if(mode==ui::View::online)inspectOnline=true;updateNav();refreshInspector();refreshSignalTable();relayout();for(auto h:{viewOff,viewOn,viewSplit})if(h)InvalidateRect(h,nullptr,FALSE);}
    void changeCaption(HWND h,const std::wstring& value){if(h&&wtext(h)!=value){putw(h,value);for(auto& [label,b]:headings)if(label==h){RECT r{ui::pixels(win,b.x),ui::pixels(win,b.y),ui::pixels(win,b.x+b.w),ui::pixels(win,b.y+b.h)};InvalidateRect(win,&r,FALSE);}}}
    void refreshGeneralGrid(){if(!devGeneralGrid)return;auto key=text(editor);if(key==devGeneralKey)return;devGeneralKey=key;ListView_DeleteAllItems(devGeneralGrid);std::vector<std::pair<std::string,std::string>> fields;bool blank=false;try{auto d=parseDefinition(key);fields={{"Name",d.name},{"Kind",d.kind},{"Version",d.version},{"Behaviour source",d.source},{"Default cycle multiple",std::to_string(d.rate)}};{const bool pipes=d.kind=="tank"||d.kind=="junction";for(const bool out:{false,true}){const auto dim=out?d.out:d.in;if(!pipes&&(out?d.variadicOut:d.variadicIn).empty())continue;const std::string what=pipes?(out?"outlet pipes":"inlet pipes"):(out?"signal outputs":"signal inputs");fields.push_back({"New object: "+what,std::to_string(dim.def)});fields.push_back({"Fewest "+what,std::to_string(dim.min)});fields.push_back({"Most "+what,std::to_string(dim.max)});}}}catch(const std::exception&){blank=true;}if(blankComponent!=blank){blankComponent=blank;relayout();}int i=0;for(auto& [a,b]:fields){setCell(devGeneralGrid,i,0,a);setCell(devGeneralGrid,i++,1,b);}}
    void refreshSignalTable(){
        if(!signalTable||taskPage!=1)return;
        struct Row{std::string name,kind,type,address,value,tag;};std::vector<Row> rows;
        auto query=lower(text(signalSearch)),nameQuery=signalName?lower(text(signalName)):std::string();int origin=int(SendMessageW(signalOrigin,CB_GETCURSEL,0,0)),direction=int(SendMessageW(signalDirection,CB_GETCURSEL,0,0)),type=int(SendMessageW(signalType,CB_GETCURSEL,0,0));
        auto add=[&](Row row,bool coupling,bool out){if((origin==1&&coupling)||(origin==2&&!coupling)||(direction==1&&out)||(direction==2&&!out))return;static const std::array<std::string,6> types{"","REAL32","UINT16","INT16","BOOL","Model number"};if(type>0&&size_t(type)<types.size()&&row.type!=types[size_t(type)])return;{const auto dot=row.name.find('.');const auto source=lower(row.name.substr(0,dot)),field=lower(dot==std::string::npos?row.name:row.name.substr(dot+1));if(!query.empty()&&source.find(query)==std::string::npos)return;if(!nameQuery.empty()&&field.find(nameQuery)==std::string::npos)return;}rows.push_back(std::move(row));};
        const auto& plant=inspectOnline?online.plant:offline;
        if(inspectOnline){for(auto& f:online.values)if(f.role==input||f.role==output){auto o=std::find_if(plant.objects.begin(),plant.objects.end(),[&](const auto& x){return x.id==f.object;});if(o!=plant.objects.end()&&chartSignalPin(o->type,f.role==output))add({f.object+"."+f.name,f.role==input?"Model IN":"Model OUT","Model number","",num(f.value),""},false,f.role==output);}}
        else for(auto& o:offline.objects){auto d=library.find(o.type);if(d==library.end())continue;for(auto& f:d->second.inputs)if(chartSignalPin(o.type,false))add({o.id+"."+f.name,"Model IN","Model number","",num(f.def),""},false,false);for(auto& f:d->second.outputs)if(chartSignalPin(o.type,true))add({o.id+"."+f.name,"Model OUT","Model number","",num(f.def),""},false,true);}
        for(auto& t:plant.plcTags){auto& m=t.mapping;bool cmd=m.direction==Direction::command;std::string value=tagBound(t)?m.object+"."+m.name:"Unassigned";if(inspectOnline&&tagBound(t))for(auto& f:online.values)if(f.object==m.object&&f.name==m.name&&f.role==m.role){value=num(f.value);break;}add({plant.couplingName+"."+t.symbol,cmd?"PLC Q":"PLC I",registerLabel(m.type),(cmd?"HR ":"IR ")+std::to_string(m.address),value,t.symbol},true,cmd);}
        std::string key;for(auto& a:rows)key+=a.name+'\t'+a.kind+'\t'+a.type+'\t'+a.address+'\t'+a.value+'\n';if(key==signalKey)return;signalKey=key;
        int selected=ListView_GetNextItem(signalTable,-1,LVNI_SELECTED);auto old=selected>=0?cell(signalTable,selected,0)+"."+cell(signalTable,selected,1):std::string{};auto oldKind=selected>=0?cell(signalTable,selected,5):std::string{};
        SendMessageW(signalTable,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(signalTable);signalTags.clear();int row=0;for(auto& a:rows){signalTags.push_back(a.tag);const auto dot=a.name.find('.');setCell(signalTable,row,0,a.name.substr(0,dot));setCell(signalTable,row,1,dot==std::string::npos?a.name:a.name.substr(dot+1));setCell(signalTable,row,5,a.kind);setCell(signalTable,row,2,a.type);setCell(signalTable,row,3,a.address);setCell(signalTable,row,4,a.value);if(a.name==old&&a.kind==oldKind)ListView_SetItemState(signalTable,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);++row;}SendMessageW(signalTable,WM_SETREDRAW,TRUE,0);InvalidateRect(signalTable,nullptr,FALSE);
    }
    void refreshPreview(){if(!devPreview)return;auto t=text(editor);if(t==previewKey)return;previewKey=t;previewDefinition.reset();previewError.clear();try{previewDefinition=parseDefinition(t);}catch(const std::exception& e){previewError=e.what();}InvalidateRect(devPreview,nullptr,FALSE);}
    ui::SymbolEditor symbols;
    void paintDevPreview(HWND h,HDC dc){symbols.sync(previewDefinition?&*previewDefinition:nullptr,devView());symbols.paint(h,dc,devChrome);}
    void bindSymbolEditor(){
        symbols.commit=[this](const Definition& d){visualCommit(d);refreshPreview();};
        symbols.askColour=[this](HWND owner,long current)->long{char start[8];std::snprintf(start,sizeof(start),"%06lX",current&0xFFFFFFL);FormField field(L"Colour (RRGGBB)",start);
            field.validate=[](const std::string& raw){if(raw.size()!=6||raw.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)throw Error("Enter six hexadecimal digits");};
            auto a=form(owner,L"Custom colour",{field});return a?long(std::stoul((*a)[0],nullptr,16)):-1L;};
        symbols.properties=[this](int index){authorVisual(VISEDIT,index);refreshPreview();return previewDefinition;};
        symbols.report=[this](const std::string& e){lastError=e;trace.log(Severity::error,"Symbol designer",e);};symbols.note=[this](const std::string& e){trace.log(Severity::info,"Symbol designer",e);changeCaption(status,wide(e));};
    }
    void paintShell(HDC dc){
        namespace S=ui::simit;using F=ui::Chrome::Font;RECT client{};GetClientRect(win,&client);
        if(!chrome.begin(dc,client,ui::dpi(win))){FillRect(dc,&client,S::brush(S::chrome));return;}
        auto& c=chrome;const auto& f=frame;const bool open=editorOpen();
        auto box=[&](ui::Rect a,unsigned col){c.fill(float(a.x),float(a.y),float(a.w),float(a.h),col);};
        auto write=[&](ui::Rect a,std::wstring_view s,unsigned col,F font,bool center=false,bool right=false){c.styled(s,float(a.x),float(a.y),float(a.w),float(a.h),col,font,center,right);};
        const auto b=ui::bounds(win);box({0,0,int(b.right),int(b.bottom)},S::dark);
        // Toolbar row and product name, aligned with the task card like the SIMIT name.
        box(f.toolbar,S::chrome);{const int x=f.task.w?f.task.x+2:std::max(300,f.toolbar.w-250);write({x-150,0,140,28},L"HydraSIM",0xFFFFFF,F::title,false,true);write({x,0,240,28},runtime?L"HydraPLANT":L"HydraDEV",S::ink,F::brand);}
        // Left: vertical tab strip and the navigation pane.
        box(f.leftStrip,S::header);box(f.navTab,f.nav.w?S::light:S::sideTab);c.vertical(runtime?L"Project navigation":L"Navigation",float(f.navTab.x),float(f.navTab.y),float(f.navTab.w),float(f.navTab.h),0x000000,true,true);
        if(f.nav.w){box(f.navHead,S::header);c.triangle(float(f.navHead.x+9),float(f.navHead.y+7),10,2,0xFFFFFF);write({f.navHead.x+28,f.navHead.y,f.navHead.w-30,24},runtime?L"Project navigation":L"Navigation",S::headText,F::title);
            box(f.navTabs,S::chrome);
            if(runtime){const bool sim=viewMode==ui::View::online;ui::Rect p{f.navTabs.x+1,f.navTabs.y+1,88,21},s{f.navTabs.x+90,f.navTabs.y+1,88,21};box(p,sim?S::inactiveTab:S::light);box(s,sim?S::light:S::inactiveTab);
                write(p,L"Project",sim?0x4F5F6B:0x000000,F::bold,true);write(s,L"Simulation",sim?0x000000:online.loaded?0x3A4A57:0x6E7E89,F::bold,true);}
            else{ui::Rect p{f.navTabs.x+1,f.navTabs.y+1,94,21};box(p,S::light);write(p,L"Component",0x000000,F::bold,true);}
            box(f.navSearch,S::strip);box(f.navStrip,S::light);box(f.navBody,S::tree);}
        // Right: task card and its vertical tabs.
        box(f.rightStrip,S::header);{auto names=cardNames();for(size_t i=0;i<cardTabs.size()&&i<names.size();++i){const auto& a=cardTabs[i];const bool active=int(i)==card&&f.task.w;box(a,active?S::light:S::sideTab);c.vertical(names[i],float(a.x),float(a.y),float(a.w),float(a.h),S::ink,false,active);}}
        if(f.task.w){auto names=cardNames();box(f.taskHead,S::header);write({f.taskHead.x+8,f.taskHead.y,f.taskHead.w-30,24},names[size_t(std::clamp(card,0,int(names.size())-1))],S::headText,F::title);c.triangle(float(f.taskHead.x+f.taskHead.w-16),float(f.taskHead.y+7),10,0,0xFFFFFF);box(f.taskBody,S::content2);}
        // Centre: editor window, or the quiet backdrop when nothing is open.
        if(open){const auto& e=f.editorHead;box(e,S::accent);write({e.x+8,e.y,e.w-100,24},editorTitle(),0xFFFFFF,F::title);
            const float bx=float(e.x+e.w),by=float(e.y);const unsigned wc=0xFFFFFF;
            c.line(bx-74,by+16,bx-66,by+16,wc,2);                                                     // minimise
            c.border(bx-56,by+8,8,8,0xC9D9E4);c.line(bx-53,by+11,bx-49,by+7,0xC9D9E4,1.5f);            // undock (not available)
            c.border(bx-35,by+9,8,7,wc);c.line(bx-33,by+7,bx-26,by+7,wc,1.5f);c.line(bx-26,by+7,bx-26,by+13,wc,1.5f); // maximise
            c.line(bx-15,by+7,bx-7,by+15,wc,2);c.line(bx-7,by+7,bx-15,by+15,wc,2);                     // close
            box(f.editorStrip,S::light);box(f.editorTools,S::strip);box(f.editorBody,S::light);}
        else{ui::Rect a{f.center.x,f.center.y,f.center.w,(f.propSplit.h?f.propSplit.y:f.center.y+f.center.h)-f.center.y};box(a,S::background);
            // Original backdrop: soft rings and a fine diagonal grid.
            for(int i=0;i<3;++i){const float cx=float(a.x+a.w*(0.28f+0.24f*i)),cy=float(a.y+a.h*(i==1?0.42f:0.62f));for(int k=1;k<=4;++k){c.target()->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx,cy),float(28*k+i*14),float(28*k+i*14)),(c.brush()->SetColor(D2D1::ColorF(0x313B40)),c.brush()),2.f);}}
            c.target()->PushAxisAlignedClip(D2D1::RectF(float(a.x),float(a.y),float(a.x+a.w),float(a.y+a.h)),D2D1_ANTIALIAS_MODE_ALIASED);for(int x=-a.h;x<a.w;x+=46)c.line(float(a.x+x),float(a.y+a.h),float(a.x+x+a.h),float(a.y),0x2C3538,1);c.target()->PopAxisAlignedClip();}
        // Property pane.
        if(f.propsHead.w){const auto& p=f.propsHead;box(p,S::header);
            if(open){write({p.x+8,p.y,p.w-220,21},propsTitle(),S::light,F::bold);
                ui::Rect props{p.x+p.w-22-95-86,p.y+1,86,20},diag{p.x+p.w-22-95,p.y+1,95,20};box(props,propsDiagnostics?S::light:S::content);box(diag,propsDiagnostics?S::content:S::light);
                write(props,L"Properties",propsDiagnostics?0x3A4A57:0x000000,F::bold,true);write(diag,L"Diagnostics",propsDiagnostics?0x000000:0x3A4A57,F::bold,true);}
            c.triangle(float(p.x+p.w-17),float(p.y+6),10,inspectorShown?1:3,S::light);
            if(inspectorShown&&f.propsBody.h>0){
                if(!open)box(f.propsBody,S::light);
                else if(!propsDiagnostics){box(f.propsCats,S::content2);box(f.propsGrid,S::content);box({f.propsCats.x+f.propsCats.w,f.propsCats.y,2,f.propsCats.h},S::light);
                    auto names=categoryNames();const int sel=currentCategory();for(size_t i=0;i<names.size();++i){ui::Rect row{f.propsCats.x+18,f.propsCats.y+4+int(i)*21,f.propsCats.w-20,21};
                        if(int(i)==sel){const int width=int(names[i].size())*7+6;box({row.x-2,row.y+2,width,17},S::select);write({row.x+1,row.y,width,21},names[i],0xFFFFFF,F::regular);}else write(row,names[i],0x000000,F::regular);}
                    if(!inspector||!IsWindowVisible(inspector)){box({f.propsGrid.x,f.propsGrid.y,f.propsGrid.w,20},S::content2);write({f.propsGrid.x+4,f.propsGrid.y,146,20},L"Property",0x000000,F::bold);write({f.propsGrid.x+154,f.propsGrid.y,146,20},L"Value",0x000000,F::bold);}}}}
        // Bottom bar: portal view and one tab per open editor.
        box(f.bottom,S::dark);
        if(runtime){c.triangle(float(f.bottom.x+30),float(f.bottom.y+7),10,2,0xFFFFFF);write({f.bottom.x+48,f.bottom.y,110,24},L"Portal view",0xFFFFFF,F::title);}
        for(auto& t:bottomTabs){box(t.r,t.active?0xFFFFFF:S::light);write({t.r.x+24,t.r.y,t.r.w-28,t.r.h},t.label,0x000000,F::bold,true);}
        write({f.bottom.w-546,f.bottom.y,510,24},wtext(status),S::light,F::regular,false,true);
#ifndef HYDRA_DEV
        // Simulation load (SIMIT 1.7.2.2): a circle in the lower right; the green segment is the load, full circle = 100 %.
        if(online.loaded){const float d=16,x=float(f.bottom.w-26),y=float(f.bottom.y+4);c.ellipse(x,y,d,d,0x5A6670);c.pie(x,y,d,online.load/100,online.load>=100?0xE0402A:online.load>=50?0xE8B020:0x3CC850);}
#endif
        for(auto& cap:captions){if(cap.style==4){write(cap.r,cap.text,0x000000,F::bold);c.line(float(cap.r.x),float(cap.r.y+cap.r.h),float(cap.r.x+cap.r.w),float(cap.r.y+cap.r.h),0x000000,1);continue;}
            if(cap.style==5||cap.style==6){box(cap.r,cap.style==5?S::content2:S::inactiveTab);write(cap.r,cap.text,cap.style==5?0x000000:0x4F5F6B,F::bold,true);continue;}
            if(cap.style==1){box(cap.r,S::section);c.triangle(float(cap.r.x+7),float(cap.r.y+7),9,1,S::ink);write({cap.r.x+22,cap.r.y,cap.r.w-24,cap.r.h},cap.text,S::ink,F::bold);}
            else write(cap.r,cap.text,S::ink,cap.style==0?F::bold:F::regular,false,cap.style==3);}
        if(!chrome.end()&&!chromeFailure){chromeFailure=true;trace.log(Severity::warning,"Graphics","Direct2D workspace draw failed");}
        if(navigationImages)for(auto& t:bottomTabs)ImageList_Draw(navigationImages,int(t.icon),dc,ui::pixels(win,t.r.x+4),ui::pixels(win,t.r.y+1),ILD_TRANSPARENT);
    }
    void refreshGutter(){if(!sourceGutter||!IsWindowVisible(sourceGutter))return;int first=int(SendMessageW(source,EM_GETFIRSTVISIBLELINE,0,0)),count=int(SendMessageW(source,EM_GETLINECOUNT,0,0)),caret=int(SendMessageW(source,EM_LINEFROMCHAR,-1,0));if(first!=gutterFirst||count!=gutterCount||caret!=gutterCaret){gutterFirst=first;gutterCount=count;gutterCaret=caret;InvalidateRect(sourceGutter,nullptr,FALSE);}}
    void paintGutter(HWND h,HDC dc){RECT bounds{};GetClientRect(h,&bounds);auto fill=CreateSolidBrush(RGB(233,239,243));FillRect(dc,&bounds,fill);DeleteObject(fill);if(!source)return;auto old=SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(source,WM_GETFONT,0,0)));SetBkMode(dc,TRANSPARENT);int first=int(SendMessageW(source,EM_GETFIRSTVISIBLELINE,0,0)),count=int(SendMessageW(source,EM_GETLINECOUNT,0,0)),caret=int(SendMessageW(source,EM_LINEFROMCHAR,-1,0));TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);for(int line=std::max(0,first);line<count;++line){auto index=SendMessageW(source,EM_LINEINDEX,line,0);if(index<0)break;POINTL pos{};SendMessageW(source,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&pos),index);POINT pt{0,pos.y};MapWindowPoints(source,h,&pt,1);if(pt.y>=bounds.bottom)break;if(pt.y+tm.tmHeight<0)continue;SetTextColor(dc,line==caret?RGB(35,55,70):RGB(101,123,138));auto label=std::to_wstring(line+1);RECT row{2,pt.y,bounds.right-5,pt.y+tm.tmHeight};DrawTextW(dc,label.c_str(),int(label.size()),&row,DT_RIGHT|DT_SINGLELINE|DT_NOPREFIX);}SelectObject(dc,old);}
    bool paintButton(const DRAWITEMSTRUCT& d){
        if(d.CtlType!=ODT_BUTTON)return false;namespace S=ui::simit;RECT r=d.rcItem;
        if(!buttonChrome.begin(d.hDC,r,ui::dpi(win))){auto b=r;DrawFrameControl(d.hDC,&b,DFC_BUTTON,DFCS_BUTTONPUSH|((d.itemState&ODS_SELECTED)?DFCS_PUSHED:0)|((d.itemState&ODS_DISABLED)?DFCS_INACTIVE:0));auto t=wtext(d.hwndItem);SetBkMode(d.hDC,TRANSPARENT);DrawTextW(d.hDC,t.c_str(),int(t.size()),&b,DT_CENTER|DT_VCENTER|DT_SINGLELINE);return true;}
        auto& c=buttonChrome;const float w=float(ui::logical(win,r.right-r.left)),h=float(ui::logical(win,r.bottom-r.top));
        const bool off=(d.itemState&ODS_DISABLED)!=0,down=(d.itemState&ODS_SELECTED)!=0;const int id=int(d.CtlID);auto title=wtext(d.hwndItem);
        const bool active=(id==PLANTWIRE&&wireMode)||(id==GRIDTOGGLE&&snap);
        if(iconTools.count(d.hwndItem)){
            // Toolbar glyph buttons, flat on the toolbar colour.
            const bool top=std::find(topTools.begin(),topTools.end(),d.hwndItem)!=topTools.end();const unsigned back=top?S::chrome:S::strip;
            c.fill(0,0,w,h,down||active?(top?0x6E8292:S::light):back);if(active)c.border(0,0,w,h,S::accent);
            if(!ui::simitIcon(c,id,w/2-8,h/2-8,off))ui::commandIcon(c,id,w/2-8,h/2-8,off?S::disabled:S::ink);
        }else if(flatTools.count(d.hwndItem)){
            // Editor toolbar: icon and caption on the light strip.
            c.fill(0,0,w,h,down||active?S::light:S::strip);if(active)c.border(0,0,w,h,S::accent);
            float x=4;if(ui::simitIcon(c,id,4,h/2-8,off)||ui::commandIcon(c,id,4,h/2-8,off?S::disabled:S::ink))x=24;
            c.styled(title,x,0,w-x-2,h,off?S::disabled:0x000000,ui::Chrome::Font::regular);
        }else{
            // Ordinary command buttons, like SIMIT's "Reset filter".
            c.fill(0,0,w,h,down?S::light:S::content2);c.border(0,0,w,h,off?0xB4C0CA:S::chrome);
            float x=0;if(w>110&&(ui::simitIcon(c,id,8,h/2-8,off)||ui::commandIcon(c,id,8,h/2-8,off?S::disabled:S::ink)))x=22;
            c.styled(title,x,0,w-x,h,off?S::disabled:0x000000,ui::Chrome::Font::regular,true);
        }
        if((d.itemState&ODS_FOCUS)&&!iconTools.count(d.hwndItem))c.border(2,2,w-4,h-4,S::accent);
        if(c.end())return true;auto b=r;DrawFrameControl(d.hDC,&b,DFC_BUTTON,DFCS_BUTTONPUSH);SetBkMode(d.hDC,TRANSPARENT);DrawTextW(d.hDC,title.c_str(),int(title.size()),&b,DT_CENTER|DT_VCENTER|DT_SINGLELINE);return true;
    }

    void menus(){
        // SIMIT menu bar: the same menus in the same order; HydraSIM extras sit at the end of the closest menu.
        HMENU bar=CreateMenu();
        auto popup=[&](HMENU parent,const wchar_t* title){HMENU m=CreatePopupMenu();AppendMenuW(parent,MF_POPUP,reinterpret_cast<UINT_PTR>(m),title);return m;};
        auto item=[](HMENU m,int id,const wchar_t* text){AppendMenuW(m,MF_STRING,id,text);};
        auto sep=[](HMENU m){AppendMenuW(m,MF_SEPARATOR,0,nullptr);};
#ifdef HYDRA_DEV
        auto component=popup(bar,L"Component");item(component,NEW,L"New...");item(component,OPEN,L"Open...");item(component,DEVOPENLIB,L"Open library component...");item(component,PROJECTCLOSE,L"Close");sep(component);
        item(component,SAVECURRENT,L"Save\tCtrl+S");item(component,SAVE,L"Save as...");sep(component);
        item(component,REFRESH,L"Check definition");item(component,COMPILE,L"Compile");item(component,DEVTEST,L"Test component defaults");item(component,PUBLISH,L"Save to library (compile and publish)");item(component,PUBLISHGLOBAL,L"Publish new type to Global library");sep(component);
        item(component,DEVNEWLIB,L"New component wizard...");item(component,DEVDUPLIB,L"Duplicate library component...");sep(component);item(component,EXITAPP,L"Exit");
        auto edit=popup(bar,L"Edit");item(edit,CUTCMD,L"Cut\tCtrl+X");item(edit,COPYCMD,L"Copy\tCtrl+C");item(edit,PASTECMD,L"Paste\tCtrl+V");sep(edit);
        item(edit,SOURCECOMPLETE,L"Complete word\tCtrl+Space");item(edit,SOURCEFIND,L"Find...\tCtrl+F");item(edit,SOURCEGOTO,L"Go to line...\tCtrl+G");sep(edit);
        item(edit,DEVGENERAL,L"Component properties...");item(edit,DEVFIELD,L"Add variable");item(edit,DEVREMOVE,L"Remove variable");item(edit,DEVENUM,L"Configure parameter choices...");
        auto visuals=popup(edit,L"Visualization");item(visuals,VISADD,L"Add primitive...");item(visuals,VISEDIT,L"Select and edit primitive...");item(visuals,VISREMOVE,L"Select and remove primitive...");item(visuals,VISANCHOR,L"Set / remove connector anchor...");item(visuals,VISPREVIEW,L"Preview symbol / operating window...");
        auto window=popup(bar,L"Window");item(window,SPLITH,L"Split horizontally");item(window,SPLITV,L"Split vertically");item(window,UNSPLIT,L"Unsplit");item(window,EDITORCLOSEALL,L"Close all");
        auto options=popup(bar,L"Options");item(options,RAWDEF,L"Component definition source");item(options,COMPONENTINFO,L"Component information...");sep(options);item(options,TRACEOPEN,L"Open session in HydraTrace...");item(options,TRACEDETAIL,L"Go to latest compiler diagnostic");
#else
        auto project=popup(bar,L"Project");item(project,NEW,L"New project...");item(project,OPEN,L"Open...");item(project,PROJECTCLOSE,L"Close");sep(project);
        item(project,SAVECURRENT,L"Save all\tCtrl+Shift+S");item(project,SAVE,L"Save as...");sep(project);item(project,ARCHIVE,L"Archive");item(project,RETRIEVE,L"Retrieve");item(project,PRINTCHART,L"Print chart...\tCtrl+P");sep(project);item(project,ANALYSIS,L"Analysis");sep(project);item(project,EXITAPP,L"Exit");
        auto edit=popup(bar,L"Edit");item(edit,CUTCMD,L"Cut\tCtrl+X");item(edit,COPYCMD,L"Copy\tCtrl+C");item(edit,PASTECMD,L"Paste\tCtrl+V");sep(edit);item(edit,UNDO,L"Undo\tCtrl+Z");item(edit,REDO,L"Redo\tCtrl+Y");sep(edit);
        item(edit,OBJECTRENAME,L"Rename\tF2");item(edit,REMOVE,L"Delete\tDel");
        auto chart=popup(edit,L"Chart");item(chart,ADD,L"Insert component by name...");item(chart,OBJECTCOPY,L"Copy component");item(chart,OBJECTPASTE,L"Paste component");item(chart,PORTS,L"Connector count of selected component...");item(chart,PLANTPROPERTY,L"Component parameters...");
        item(chart,PLANTLINK,L"Connect...");item(chart,PLANTUNLINK,L"Disconnect...");item(chart,PLANTWIRE,L"Physical wiring tool");sep(chart);item(chart,CHARTADD,L"New chart...");item(chart,CHARTRENAME,L"Rename / move chart...");item(chart,CHARTREMOVE,L"Delete empty chart");item(chart,CHARTMOVE,L"Move component to chart...");sep(chart);
        item(chart,GRIDTOGGLE,L"Snap to grid");item(chart,FITVIEW,L"Fit chart");item(chart,RAWTEXT,L"Show plant source");item(chart,REFRESH,L"Refresh chart");item(chart,LIBREFRESH,L"Refresh component libraries");item(chart,COMPONENTINFO,L"Component information...");item(chart,VISWINDOW,L"Open operating window");
        auto sim=popup(bar,L"Simulation");item(sim,SIMINIT,L"Initialize");item(sim,START,L"Start");item(sim,PAUSE,L"Pause");item(sim,STEP,L"Single step\tF12");item(sim,MULTISTEP,L"Multi step\tShift+F12");item(sim,SIMEXIT,L"Exit");sep(sim);item(sim,SNAPCAPTURE,L"Snapshot");sep(sim);item(sim,SNAPSHOTS,L"Backtracks...");sep(sim);
        auto trend=popup(sim,L"Trends");item(trend,TRENDSTART,L"Record trend...");item(trend,TRENDSHOW,L"Show trend in HydraTrace");item(trend,TRENDSTOP,L"Stop recording");item(trend,TRENDEXPORT,L"Export trend CSV...");
        auto snaps=popup(sim,L"Snapshots");item(snaps,SNAPRESTORE,L"Load selected snapshot");item(snaps,SNAPDELETE,L"Delete selected snapshot");
        auto force=popup(sim,L"Input overrides");item(force,FORCEINPUT,L"Override unconnected input...");item(force,FORCERELEASE,L"Release override...");item(force,FORCESTATUS,L"Active overrides...");
        auto build=popup(sim,L"Build");item(build,COMPILE,L"Compile only");item(build,LOAD,L"Load compiled revision");item(build,RESET,L"Reset to initial values");
        auto window=popup(bar,L"Window");item(window,SPLITH,L"Split horizontally");item(window,SPLITV,L"Split vertically");item(window,UNSPLIT,L"Unsplit");item(window,EDITORCLOSEALL,L"Close all");
        auto model=popup(bar,L"Automatic modelling");item(model,TEMPLATEIMPORT,L"Instantiate templates");item(model,HWIMPORT,L"Automated import");sep(model);item(model,TAGCSVIMPORT,L"Bulk engineering import");item(model,TEMPLATEEXPORT,L"Export chart as template...");
        auto options=popup(bar,L"Options");auto zoom=popup(options,L"Zoom");item(zoom,ZOOMIN,L"Zoom in");item(zoom,ZOOMOUT,L"Zoom out");item(zoom,ZOOMRESET,L"100 %");item(zoom,FITVIEW,L"Fit chart");
        item(options,SUADMIN,L"SU administration...");item(options,COUPLINGEDITOR,L"Assign coupling signals");item(options,PLANTMEDIA,L"Settings");sep(options);item(options,LINEVARS,L"Line variables...");
        auto legacy=popup(options,L"Modbus coupling");item(legacy,PLCADD,L"Add signal mapping...");item(legacy,PLCREMOVE,L"Remove signal mapping...");item(legacy,PLCCLEAR,L"Clear all mappings / stop listener");item(legacy,PLCSAVE,L"Save mapping file...");item(legacy,PLCOPEN,L"Load mapping file...");item(legacy,PLCDEMO,L"Load virtual PLC example mappings");sep(legacy);
        item(legacy,PLCSTART,L"Start local Modbus TCP server...");item(legacy,PLCSTOP,L"Stop server / discard queued writes");item(legacy,PLCWRITE,L"Test command locally...");item(legacy,PLCSTATUS,L"Signal mapping and diagnostics");
        item(options,TRACEOPEN,L"Open session in HydraTrace...");
#endif
        auto help=popup(bar,L"Help");item(help,HELP,L"Show help\tF1");
#ifndef HYDRA_DEV
        auto resources=popup(help,L"HydraSIM resources");item(resources,PORTAL,L"Portal view");item(resources,EXAMPLE_SIGNAL,L"Signal example");item(resources,EXAMPLE_HYDRAULIC,L"Hydraulic example");item(resources,EXAMPLE_CHEM,L"Liquid process example");item(resources,EXAMPLE_THERMAL,L"Thermal mixing example");item(resources,EXAMPLE_PLC,L"Virtual PLC example");
#endif
        item(help,LICENSEINFO,L"License");item(help,ABOUT,L"About");sep(help);auto testing=popup(help,L"Acceptance tests");item(testing,TESTSELECT,L"Select and run tests...");item(testing,TESTALL,L"Run all tests slowly");
        ui::simit::ownerDrawMenu(bar,true);{MENUINFO mi{sizeof(mi)};mi.fMask=MIM_BACKGROUND;mi.hbrBack=ui::simit::brush(ui::simit::chrome);SetMenuInfo(bar,&mi);}SetMenu(win,bar);DrawMenuBar(win);
    }
    void init(){
        int l{},r{};std::ifstream settings(layoutFile());
        if(settings>>l>>r){leftWidth=std::clamp(l,145,320);rightWidth=std::clamp(r,180,350);int ph=-1,shown=1;if(settings>>ph>>shown){propertyHeight=std::clamp(ph,-1,1000);inspectorShown=shown!=0;}}
        tip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,0,0,0,0,win,nullptr,GetModuleHandleW(nullptr),nullptr);
        mono=ui::scaledFont(win,true);menus();
#ifdef HYDRA_DEV
    button(L"New",NEW);button(L"Open",OPEN);button(L"Save as",SAVE);button(L"Validate",REFRESH);button(L"Compile",COMPILE);button(L"Publish",PUBLISH);offlineLabel=label(L"COMPONENT DEFINITION (.hcomp)");sourceLabel=label(L"NATIVE C++ BEHAVIOUR (.hpp)");editor=edit();
    if(!LoadLibraryW(L"Msftedit.dll"))throw Error("Windows Rich Edit is unavailable");
    source=ctrl(L"RICHEDIT50W",L"",ES_MULTILINE|ES_WANTRETURN|ES_AUTOHSCROLL|ES_AUTOVSCROLL|WS_VSCROLL|WS_HSCROLL|WS_TABSTOP,417,WS_EX_CLIENTEDGE);
    SendMessageW(source,EM_EXLIMITTEXT,0,8*1024*1024);SendMessageW(source,WM_SETFONT,(WPARAM)mono,TRUE);codeEditor.attach(source);put(editor,"# New component definition. Use Component properties and Add / edit variable. See in-app Help for C++ signatures.\n");put(source,"// Write your own native C++ behaviour here.\n");SetWindowLongPtrW(editor,GWLP_ID,415);gridLabel=label(L"VARIABLES | click a cell to change it");devGrid=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,DEVGRID,WS_EX_CLIENTEDGE);ListView_SetExtendedListViewStyle(devGrid,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);const wchar_t* cols[]={L"Role",L"Name",L"Default",L"Minimum",L"Maximum",L"Online",L"Unit",L"Data type"};int widths[]={60,150,75,80,80,55,60,80};for(int i=0;i<8;++i){LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=const_cast<wchar_t*>(cols[i]);c.cx=ui::pixels(win,widths[i]);SendMessageW(devGrid,LVM_INSERTCOLUMNW,i,reinterpret_cast<LPARAM>(&c));}
#else
    button(L"New",NEW);button(L"Open",OPEN);button(L"Save as",SAVE);button(L"Refresh",REFRESH);button(L"Compile",COMPILE);button(L"Load online",LOAD);button(L"Start",START);button(L"Pause",PAUSE);button(L"Step",STEP);button(L"Reset",RESET);
    offlineLabel=label(L"OFFLINE | Editable plant");onlineLabel=label(L"ONLINE | No loaded revision");editor=edit();SetWindowLongPtrW(editor,GWLP_ID,415);onlineText=edit(true);SetWindowLongPtrW(onlineText,GWLP_ID,416);offlineCanvas=ctrl(L"HydraChart",L"Offline chart",WS_BORDER|WS_TABSTOP,418);onlineCanvas=ctrl(L"HydraChart",L"Online chart",WS_BORDER|WS_TABSTOP,419);typeLabel=label(L"Library type");typeBox=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);idLabel=label(L"Object ID");objectId=edit(false,false);inLabel=label(L"In ports");inCount=edit(false,false);outLabel=label(L"Out ports");outCount=edit(false,false);fieldLabel=label(L"Field #");fieldIndex=edit(false,false);valueLabel=label(L"Value");fieldValue=edit(false,false);button(L"Add object",ADD);button(L"Remove object",REMOVE);put(editor,serialize(offline));history.reset(text(editor));navLabel=label(L"Project navigation");nav=ctrl(WC_TREEVIEWW,L"",TVS_HASBUTTONS|TVS_HASLINES|TVS_LINESATROOT|TVS_SHOWSELALWAYS|WS_TABSTOP,NAV,WS_EX_CLIENTEDGE);offTabs=ctrl(WC_TABCONTROLW,L"",WS_CLIPSIBLINGS|WS_TABSTOP,OFFTAB);onTabs=ctrl(WC_TABCONTROLW,L"",WS_CLIPSIBLINGS|WS_TABSTOP,ONTAB);libLabel=label(L"Task cards");libSearch=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,LIBSEARCH,WS_EX_CLIENTEDGE);SendMessageW(libSearch,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Filter components..."));libList=ctrl(WC_TREEVIEWW,L"",TVS_HASBUTTONS|TVS_HASLINES|TVS_LINESATROOT|TVS_SHOWSELALWAYS|WS_TABSTOP,LIBLIST,WS_EX_CLIENTEDGE);inspectorLabel=label(L"PROPERTIES / ONLINE VALUES");propertyTabs=ctrl(WC_TABCONTROLW,L"",WS_CLIPSIBLINGS|WS_TABSTOP,PROPERTYTABS);{int i=0;for(auto* name:{L"General",L"Input",L"Output",L"Parameter",L"State"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(name);SendMessageW(propertyTabs,TCM_INSERTITEMW,i++,reinterpret_cast<LPARAM>(&item));}}inspector=ctrl(WC_LISTVIEWW,L"",WS_CLIPSIBLINGS|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,INSPECTOR,WS_EX_CLIENTEDGE);ListView_SetExtendedListViewStyle(inspector,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);listColumns(inspector,{{L"Name",135},{L"Value",110},{L"Unit",65},{L"Source / connection",135},{L"Access",85}});configureInspector();
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&d2d);if(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(&dw))))dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,12,L"en-us",&format);trace.log(d2d&&format?Severity::info:Severity::warning,"Graphics",d2d&&format?"Direct2D HWND renderer and DirectWrite initialized":"Direct2D unavailable; using GDI fallback");renderFallbackLogged=!(d2d&&format);try{refreshLibrary();}catch(const std::exception& e){trace.log(Severity::error,"Library",e.what());}
#endif
    #ifdef HYDRA_DEV
    // Page-specific actions appear in the engineering tools pane.
#else
    button(L"Properties",PLANTPROPERTY);button(L"Connect",PLANTLINK);button(L"Disconnect",PLANTUNLINK);button(L"Medium / step",PLANTMEDIA);button(L"Wire mode",PLANTWIRE);
#endif
    status=label(L"Ready");SetWindowLongPtrW(status,GWLP_ID,414);if(nav)TreeView_SetItemHeight(nav,ui::pixels(win,23));
#ifdef HYDRA_DEV
    navLabel=label(L"Component workspace");devNav=ctrl(WC_TREEVIEWW,L"",TVS_HASBUTTONS|TVS_HASLINES|TVS_LINESATROOT|TVS_SHOWSELALWAYS|WS_TABSTOP,DEVNAV,WS_EX_CLIENTEDGE);makeNavIcons();makeDevTree();devTabs=ctrl(WC_TABCONTROLW,L"",TCS_MULTILINE|WS_TABSTOP,DEVTABS);for(auto name:{L"General",L"Variables",L"C++ behaviour",L"Basic symbol",L"Link symbol",L"Operating window",L"Raw"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(name);SendMessageW(devTabs,TCM_INSERTITEMW,TabCtrl_GetItemCount(devTabs),reinterpret_cast<LPARAM>(&item));}TabCtrl_SetCurSel(devTabs,devPage);sourceGutter=ctrl(L"HydraSourceGutter",L"Line numbers",0,SOURCEGUTTER);devGeneralGrid=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,DEVGENERALGRID,WS_EX_CLIENTEDGE);listColumns(devGeneralGrid,{{L"Property",240},{L"Value",350}});bindSymbolEditor();devPreview=ctrl(L"HydraDevPreview",L"Symbol designer",WS_BORDER|WS_TABSTOP,420);devHelp=ctrl(L"STATIC",L"",SS_LEFT);libLabel=label(L"Engineering tools");for(auto [name,id]:std::initializer_list<std::pair<const wchar_t*,int>>{{L"Component properties",DEVGENERAL},{L"Add variable",DEVFIELD},{L"Remove variable",DEVREMOVE},{L"Add primitive",DEVVIEWADD},{L"Edit primitive",DEVVIEWEDIT},{L"Remove primitive",DEVVIEWREMOVE},{L"Connector anchors",DEVVIEWANCHOR},{L"Preview / test view",DEVVIEWPREVIEW}})devActions.push_back(tool(name,id));devLibraryStart=tool(L"Open library component...",DEVOPENLIB);
#else
    viewOff=tool(L"Project",VIEWOFF);viewOn=tool(L"Simulation",VIEWON);viewSplit=tool(L"Compare",VIEWSPLIT);taskTabs=ctrl(WC_TABCONTROLW,L"",TCS_MULTILINE|WS_TABSTOP,TASKTABS);for(auto* name:{L"Components",L"Signals",L"Project",L"PLC",L"Controls",L"Graphic"}){TCITEMW i{};i.mask=TCIF_TEXT;i.pszText=const_cast<wchar_t*>(name);SendMessageW(taskTabs,TCM_INSERTITEMW,TabCtrl_GetItemCount(taskTabs),reinterpret_cast<LPARAM>(&i));}taskInfo=ctrl(L"STATIC",L"",SS_LEFT);signalTable=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,SIGNALTABLE,WS_EX_CLIENTEDGE);listColumns(signalTable,{{L"Source",95},{L"Name",130},{L"Type",0},{L"Address",0},{L"Target / value",0},{L"Kind",0}});signalSearch=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,SIGNALSEARCH,WS_EX_CLIENTEDGE);SendMessageW(signalSearch,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Filter name, address or target"));signalOrigin=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,SIGNALORIGIN);signalDirection=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,SIGNALDIRECTION);signalType=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,SIGNALTYPE);auto fillSignalCombo=[&](HWND h,std::initializer_list<const wchar_t*> names){for(auto name:names)SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));SendMessageW(h,CB_SETCURSEL,0,0);};fillSignalCombo(signalOrigin,{L"All origins",L"Model",L"Coupling"});fillSignalCombo(signalDirection,{L"All directions",L"Inputs (IN / PLC I)",L"Outputs (OUT / PLC Q)"});fillSignalCombo(signalType,{L"All data types",L"REAL32",L"UINT16",L"INT16",L"BOOL",L"Model number"});signalHint=ctrl(L"STATIC",L"Drag a PLC tag to empty chart space for a connector, or onto a compatible pin for direct assignment.",SS_LEFT);plcLabel=ctrl(L"STATIC",L"",SS_LEFT);plcTable=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,PLCTABLE,WS_EX_CLIENTEDGE);listColumns(plcTable,{{L"Register",70},{L"Signal",130},{L"Value",100},{L"Status",85}});plcAdd=tool(L"Add mapping",PLCADD);plcTest=tool(L"Test write",PLCWRITE);openCoupling=tool(L"PLC configuration / tags",COUPLINGEDITOR);
    hwTitle=label(L"PLC hardware");hwHint=label(L"");hwFilter=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,HWFILTER,WS_EX_CLIENTEDGE);SendMessageW(hwFilter,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Filter by symbol, address, module or comment..."));hwTable=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SHOWSELALWAYS|WS_TABSTOP,HWTABLE,WS_EX_CLIENTEDGE);ListView_SetExtendedListViewStyle(hwTable,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);listColumns(hwTable,{{L"Symbol",190},{L"Address",90},{L"Data type",80},{L"PLC direction",100},{L"Device",150},{L"Module",180},{L"Comment",300}});hwImport=tool(L"Import...",HWIMPORT);hwRemove=tool(L"Remove station",HWREMOVE);hwAdd=tool(L"Add to PLC tags",HWADDTAG);hwConnect=tool(L"Connect PLCSIM",HWCONNECT);hwDisconnect=tool(L"Disconnect",HWDISCONNECT);hwScale=label(L"Analog range of added words:");hwLow=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,HWLOW,WS_EX_CLIENTEDGE);SendMessageW(hwLow,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"at 0"));hwHigh=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,HWHIGH,WS_EX_CLIENTEDGE);hwJoin=ctrl(L"BUTTON",L"Join word pairs as DWORD",BS_AUTOCHECKBOX|WS_TABSTOP,HWJOIN);SendMessageW(hwHigh,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"at 27648"));projectTitle=label(L"Project manager");projectHint=label(L"Double-click an entry to open its editor.");projectTable=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,PROJECTTABLE,WS_EX_CLIENTEDGE);listColumns(projectTable,{{L"Project item",210},{L"Details",310}});libraryScope=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,LIBSCOPE);for(auto name:{L"All components",L"Basic components",L"User components",L"Global components",L"Project components"})SendMessageW(libraryScope,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));SendMessageW(libraryScope,CB_SETCURSEL,0,0);tagTitle=label(L"Coupling editor");tagHint=label(L"");tagFilter=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,TAGFILTER,WS_EX_CLIENTEDGE);SendMessageW(tagFilter,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Filter symbols, addresses or targets..."));tagTable=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,TAGTABLE,WS_EX_CLIENTEDGE);listColumns(tagTable,{{L"Symbol",150},{L"Register",80},{L"Data type",80},{L"Model signal",200},{L"Direction",100},{L"PLC address",100}});for(auto [name,id]:std::initializer_list<std::pair<const wchar_t*,int>>{{L"Add tag",TAGADD},{L"Edit",TAGEDIT},{L"Delete",TAGDELETE},{L"Settings",TAGCONFIG},{L"Import CSV",TAGCSVIMPORT},{L"Export CSV",TAGCSVEXPORT},{L"Import map",TAGIMPORT},{L"Apply",TAGAPPLY},{L"Listen",TAGSTART},{L"Stop",PLCSTOP},{L"Close",TAGCLOSE}})tagTools.push_back(tool(name,id));libraryPreview=ctrl(L"HydraLibraryPreview",L"",0,432);for(auto [name,id]:std::initializer_list<std::pair<const wchar_t*,int>>{{L"Undo",UNDO},{L"Redo",REDO},{L"+ Chart",CHARTADD},{L"Fit",FITVIEW}})chartTools.push_back(tool(name,id));makeNavIcons();refreshLibList();updateNav();
#endif
    leftSplitter=ctrl(L"HydraSplitter",L"",0);rightSplitter=ctrl(L"HydraSplitter",L"",0);
#ifndef HYDRA_DEV
    editorTabs=ctrl(WC_TABCONTROLW,L"",WS_CLIPSIBLINGS|WS_TABSTOP,EDITORTABS);closeEditor=tool(L"Close editor",EDITORCLOSE);closeAll=tool(L"Close all",EDITORCLOSEALL);emptyHint=label(L"No editor is open. Open a chart or editor from the project navigation.");portalToggle=tool(L"Portal",PORTAL);propertyToggle=tool(L"Properties",TOGGLEPROPERTIES);propertySplitter=ctrl(L"HydraSplitter",L"",0);portalTitle=label(L"HydraSIM | Getting started");portalHint=label(L"Create or open a plant, explore a working example, or continue to the project workspace.");
    for(auto [name,id]:std::initializer_list<std::pair<const wchar_t*,int>>{{L"Create project",PORTALNEW},{L"Open project",PORTALOPEN},{L"Open signal example",PORTALSIGNAL},{L"Open liquid process example",PORTALCHEM},{L"Open thermal example",PORTALTHERMAL},{L"Open virtual PLC example",PORTALPLC},{L"Open controls and graphics example",PORTALCONTROLS},{L"Open PLC connector example",PORTALCONNECTORS},{L"Project view",PORTALPROJECT}})portalTools.push_back(tool(name,id));
    activateEditor(testPlayback?ui::EditorPage::charts:ui::EditorPage::portal);
#endif

        // SIMIT shell: toolbar row, styled panes, cards and diagnostics.
        ui::simit::tintCaption(win);namespace S=ui::simit;
        auto icon=[&](const wchar_t* hint,int id){auto h=tool(hint,id);putw(h,hint);iconTools.insert(h);return h;};
        auto existing=[&](int id,const wchar_t* hint){auto h=buttons.at(id);putw(h,hint);iconTools.insert(h);return h;};
#ifdef HYDRA_DEV
        topTools={existing(NEW,L"New component"),existing(OPEN,L"Open component"),icon(L"Save",SAVECURRENT),nullptr,icon(L"Cut",CUTCMD),icon(L"Copy",COPYCMD),icon(L"Paste",PASTECMD),nullptr,existing(REFRESH,L"Check definition")};
        {auto field=[&](bool readOnly){auto h=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP|(readOnly?ES_READONLY:0),DEVFORM,WS_EX_CLIENTEDGE);devForm.push_back(h);return h;};
         fName=field(false);fVersion=field(false);fKind=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,DEVFORM);for(auto k:{L"signal",L"branch",L"boundary",L"tank",L"junction"})SendMessageW(fKind,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(k));devForm.push_back(fKind);
         fLanguage=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,DEVFORM);for(auto k:{L"SIMIT behavior description",L"C++"})SendMessageW(fLanguage,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(k));devForm.push_back(fLanguage);
         fFamily=field(true);fLocation=field(true);fUid=field(true);fExtendible=field(true);fConnector=field(true);fRate=field(false);
         fChanges=ctrl(L"EDIT",L"",ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|ES_WANTRETURN|WS_TABSTOP,DEVFORM,WS_EX_CLIENTEDGE);devForm.push_back(fChanges);
         docEdit=ctrl(L"EDIT",L"",ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|ES_WANTRETURN|WS_TABSTOP,DEVFORM,WS_EX_CLIENTEDGE);
         rowTools={icon(L"Delete row",ROWDELETE),icon(L"Move up",ROWUP),icon(L"Move down",ROWDOWN)};codeTools={icon(L"Undo",UNDO),icon(L"Redo",REDO),icon(L"Find",SOURCEFIND)};
         devCard=ctrl(WC_TREEVIEWW,L"",TVS_HASBUTTONS|TVS_LINESATROOT|TVS_SHOWSELALWAYS|WS_TABSTOP,DEVCARD);TreeView_SetImageList(devCard,navigationImages,TVSIL_NORMAL);TreeView_SetItemHeight(devCard,ui::pixels(win,21));S::styleTree(devCard,S::content2);
         devSignals=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|LVS_NOCOLUMNHEADER|WS_TABSTOP,DEVSIGNALS);listColumns(devSignals,{{L"Name",210},{L"Signal type",0},{L"Data type",0}});S::styleList(devSignals,S::content2,S::content2);
         devSigName=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,SIGNALNAME,WS_EX_CLIENTEDGE);devSigType=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,SIGNALTYPE);for(auto k:{L"All",L"Input",L"Output",L"Parameter",L"State"})SendMessageW(devSigType,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(k));SendMessageW(devSigType,CB_SETCURSEL,0,0);devSigReset=tool(L"Reset filter",FILTERRESET);
         inspector=ctrl(WC_LISTVIEWW,L"",WS_CLIPSIBLINGS|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,INSPECTOR);listColumns(inspector,{{L"Property",170},{L"Value",260},{L"",0},{L"",0},{L"",0}});S::styleList(inspector,S::content);
         {static HIMAGELIST rows=ImageList_Create(1,ui::pixels(win,20),ILC_COLOR32,1,0);for(auto l:{devGrid,inspector,devSignals})if(l)ListView_SetImageList(l,rows,LVSIL_SMALL);}
         makeDevTree();}
        S::styleTree(devNav,S::tree);S::styleList(devGrid,S::light);S::styleList(devGeneralGrid,S::light);TreeView_SetItemHeight(devNav,ui::pixels(win,21));
#else
        realTime=ctrl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,REALTIME);for(auto s:{L"10 %",L"25 %",L"50 %",L"Real-time (100%)",L"200 %",L"500 %",L"1000 %",L"As fast as possible"})SendMessageW(realTime,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));SendMessageW(realTime,CB_SETCURSEL,3,0);
        topTools={existing(NEW,L"New project"),existing(OPEN,L"Open project"),icon(L"Save all",SAVECURRENT),nullptr,icon(L"Cut",CUTCMD),icon(L"Copy",COPYCMD),icon(L"Paste",PASTECMD),nullptr,existing(START,L"Start simulation"),icon(L"Snapshot",SNAPCAPTURE),realTime,icon(L"Exit simulation",SIMEXIT)};
        {std::map<int,HWND> have;for(auto t:chartTools)have[GetDlgCtrlID(t)]=t;auto get=[&](int id,const wchar_t* hint){HWND h=have.count(id)?have[id]:tool(hint,id);putw(h,hint);iconTools.insert(h);return h;};
         chartTools={get(UNDO,L"Undo"),get(REDO,L"Redo"),get(GRIDTOGGLE,L"Snap to grid"),get(ZOOMOUT,L"Zoom out"),get(ZOOMIN,L"Zoom in"),get(FITVIEW,L"Fit chart"),get(CHARTADD,L"New chart"),existing(PLANTWIRE,L"Physical wiring tool")};}
        for(auto a:tagTools)flatTools.insert(a);for(auto a:{hwImport,hwRemove,hwAdd,hwConnect,hwDisconnect})flatTools.insert(a);
        signalName=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,SIGNALNAME,WS_EX_CLIENTEDGE);signalReset=tool(L"Reset filter",FILTERRESET);
        templateList=ctrl(WC_TREEVIEWW,L"",TVS_HASBUTTONS|TVS_LINESATROOT|TVS_SHOWSELALWAYS|WS_TABSTOP,TEMPLATELIST);projectList=ctrl(WC_TREEVIEWW,L"",TVS_HASBUTTONS|TVS_LINESATROOT|TVS_SHOWSELALWAYS|WS_TABSTOP,PROJECTLIST);
        for(auto tree:{templateList,projectList}){TreeView_SetImageList(tree,navigationImages,TVSIL_NORMAL);TreeView_SetItemHeight(tree,ui::pixels(win,21));}
        S::styleTree(nav,S::tree);S::styleTree(libList,S::content2);S::styleTree(templateList,S::content2);S::styleTree(projectList,S::content2);TreeView_SetItemHeight(nav,ui::pixels(win,21));TreeView_SetItemHeight(libList,ui::pixels(win,21));
        for(auto list:{inspector,tagTable,hwTable,projectTable,plcTable})S::styleList(list,S::content);S::styleList(signalTable,S::content2,S::content2);
        ListView_SetExtendedListViewStyle(signalTable,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
#endif
#ifndef HYDRA_DEV
        {const int size=ui::pixels(win,32);largeImages=ImageList_Create(size,size,ILC_COLOR32,int(ui::TreeIcon::count),0);
         for(int i=0;i<int(ui::TreeIcon::count);++i){BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=size;bi.bmiHeader.biHeight=-size;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;void* bits=nullptr;auto bmp=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&bits,nullptr,0);if(!bmp)break;auto px=ui::iconPixels(ui::TreeIcon(i));auto dst=static_cast<std::uint32_t*>(bits);for(int y=0;y<size;++y)for(int x=0;x<size;++x)dst[y*size+x]=px[size_t((y*16/size)*16+x*16/size)];ImageList_Add(largeImages,bmp,nullptr);DeleteObject(bmp);}}
        auto tiles=[&](HWND list){SetWindowLongPtrW(list,GWL_STYLE,(GetWindowLongPtrW(list,GWL_STYLE)&~LVS_TYPEMASK)|LVS_ICON|LVS_AUTOARRANGE);ListView_SetImageList(list,largeImages,LVSIL_NORMAL);ListView_SetBkColor(list,S::ref(S::content));ListView_SetTextBkColor(list,S::ref(S::content));ListView_SetIconSpacing(list,ui::pixels(win,86),ui::pixels(win,74));};
        tiles(projectTable);ListView_EnableGroupView(inspector,FALSE);
        distList=ctrl(WC_LISTVIEWW,L"",LVS_ICON|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,TILES);tiles(distList);
        distTools={tool(L"New host",COUPLINGNEW),tool(L"Refresh",DISTRIBUTION)};msgTools={tool(L"Clear",TRACECLEAR),tool(L"Open in HydraTrace",TRACEOPEN)};
        scriptTools={tool(L"Start script",SCRIPTSTART),tool(L"Stop script",SCRIPTSTOP),tool(L"Check syntax",SCRIPTCHECK)};scriptAnswers={tool(L"Yes",SCRIPTYES),tool(L"No",SCRIPTNO),tool(L"OK",SCRIPTOK),tool(L"Cancel",SCRIPTCANCEL)};scriptEdit=edit();scriptState=label(L"");
        for(auto& list:{scriptTools,scriptAnswers})for(auto a:list)flatTools.insert(a);findTools={tool(L"Find",FINDRUN),tool(L"Replace",REPLACERUN)};checkTools={tool(L"Check",CHECKRUN)};
        for(auto& list:{distTools,msgTools,findTools,checkTools})for(auto a:list)flatTools.insert(a);
        msgList=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_NOSORTHEADER|WS_TABSTOP,0);listColumns(msgList,{{L"Severity",80},{L"Source",130},{L"Message",900}});S::styleList(msgList,0xFFFFFF,S::content2);
        findBox=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,FINDBOX,WS_EX_CLIENTEDGE);replaceBox=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,REPLACEBOX,WS_EX_CLIENTEDGE);
        resultList=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,RESULTLIST);listColumns(resultList,{{L"Chart",160},{L"Component",180},{L"Found in",120},{L"Text",500}});S::styleList(resultList,S::content);
        checkList=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_NOSORTHEADER|WS_TABSTOP,0);listColumns(checkList,{{L"Result",80},{L"Where",180},{L"Message",800}});S::styleList(checkList,S::content);
        {auto columns=[&](HWND list,std::initializer_list<std::pair<const wchar_t*,int>> cols){while(ListView_DeleteColumn(list,0)){}listColumns(list,cols);};
         columns(hwTable,{{L"Default",60},{L"Symbol name",200},{L"Address",80},{L"Data type",80},{L"Device",120},{L"Module",150},{L"Comment",220},{L"Scaling",90},{L"Lower",60},{L"Upper",60},{L"Assigned to",160}});
         hwOutTable=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SHOWSELALWAYS|WS_TABSTOP,0);listColumns(hwOutTable,{{L"Symbol name",200},{L"Address",80},{L"Data type",80},{L"Device",120},{L"Module",150},{L"Comment",220},{L"Scaling",90},{L"Lower",60},{L"Upper",60},{L"Assigned to",160}});
         S::styleList(hwOutTable,S::section);S::styleList(hwTable,S::section);hwOutFilter=ctrl(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,HWFILTER,WS_EX_CLIENTEDGE);
         for(auto e:{hwFilter,hwOutFilter})SendMessageW(e,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Filter"));}
#endif
        diagList=ctrl(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_NOSORTHEADER|WS_TABSTOP,DIAGLIST);listColumns(diagList,{{L"Severity",80},{L"Source",120},{L"Message",900}});S::styleList(diagList,0xFFFFFF,S::content2);ShowWindow(diagList,SW_HIDE);
        applyCard();
    markSaved();SetTimer(win,ID_TIMER,250,nullptr);trace.log(Severity::info,"Graphics","HydraSIM engineering workspace initialized");}
    void refreshLibrary(){library=effectiveLibrary(root/"Libraries",path);updateLibraryControls();}
    void updateLibraryControls(){inspectorKey.clear();signalKey.clear();tagKey.clear();projectKey.clear();SendMessageW(typeBox,CB_RESETCONTENT,0,0);for(auto& [key,v]:library)SendMessageW(typeBox,CB_ADDSTRING,0,(LPARAM)wide(key).c_str());if(!library.empty())SendMessageW(typeBox,CB_SETCURSEL,0,0);refreshLibList();if(runtime)validateOfflineSelection();trace.log(Severity::info,"Library",std::to_string(library.size())+" component definitions available");}
    void layout(int w,int h){
        w=ui::logical(win,w);h=ui::logical(win,h);
        shellState.navWidth=leftWidth;shellState.taskWidth=rightWidth;shellState.propsHeight=propertyHeight<0?300:propertyHeight;shellState.propsOpen=inspectorShown;shellState.hasProps=true;
#ifdef HYDRA_DEV
        if((devPage==PG_GENERAL||docPage())&&cardEnum.empty()&&cardConn.empty())shellState.propsOpen=false; // SIMIT CTE: the General and documentation pages have no properties
#endif

        frame=ui::simit::shell(w,h,shellState);const auto& f=frame;zones.clear();captions.clear();headings.clear();
        auto move=[&](HWND a,int x,int y,int ww,int hh){if(a){MoveWindow(a,ui::pixels(win,x),ui::pixels(win,y),ui::pixels(win,std::max(1,ww)),ui::pixels(win,std::max(1,hh)),TRUE);ShowWindow(a,SW_SHOWNA);}};
        auto hide=[](HWND a){if(a)ShowWindow(a,SW_HIDE);};
        auto place=[&](HWND a,ui::Rect r){if(r.w>0&&r.h>0)move(a,r.x,r.y,r.w,r.h);else hide(a);};
        auto zone=[&](ui::Rect r,std::function<void()> act){zones.push_back({r,std::move(act)});};
        auto caption=[&](ui::Rect r,std::wstring text,int style){captions.push_back({r,std::move(text),style});};
        for(auto [id,b]:buttons)hide(b);
        for(auto a:{typeLabel,typeBox,idLabel,objectId,inLabel,inCount,outLabel,outCount,fieldLabel,fieldIndex,valueLabel,fieldValue,status,navLabel,libLabel,inspectorLabel,propertyTabs,offlineLabel,onlineLabel,sourceLabel,gridLabel,devTabs,taskTabs,editorTabs,closeEditor,closeAll,emptyHint,portalToggle,propertyToggle,offTabs,onTabs})hide(a);
        // Toolbar row: icon buttons, then the simulation speed box.
        {int x=4;for(auto t:topTools){if(!t){x+=8;continue;}if(t==realTime){move(t,x,3,128,320);x+=132;continue;}move(t,x,2,24,24);x+=25;}}
        place(leftSplitter,f.leftSplit);place(rightSplitter,f.rightSplit);place(propertySplitter,shellState.propsOpen?f.propSplit:ui::Rect{});
        // Panes open and close from their headers and their vertical tabs, as in SIMIT.
        zone(f.navTab,[this]{shellState.navOpen=!shellState.navOpen;shellState.maximized=false;relayout();});
        if(f.nav.w){zone({f.navHead.x,f.navHead.y,26,24},[this]{shellState.navOpen=false;relayout();});
#ifndef HYDRA_DEV
            zone({f.navTabs.x+1,f.navTabs.y,88,22},[this]{setMode(ui::View::offline);});
            zone({f.navTabs.x+90,f.navTabs.y,88,22},[this]{if(runtime&&online.loaded)setMode(ui::View::online);else{MessageBeep(MB_ICONINFORMATION);changeCaption(status,L"Start the simulation to see its online view");}});
#endif
        }
        if(f.task.w)zone({f.taskHead.x+f.taskHead.w-24,f.taskHead.y,24,24},[this]{shellState.taskOpen=false;relayout();});
        cardTabs.clear();{auto names=cardNames();
#ifndef HYDRA_DEV
         {int want=0;for(size_t i=0;i<names.size();++i)if(names[i]==cardWanted)want=int(i);if(want!=card||lastCards!=names){card=want;lastCards=names;applyCard();}}
#endif
int y=f.rightStrip.y+8;for(size_t i=0;i<names.size();++i){const int len=int(names[i].size())*7+18;ui::Rect r{f.rightStrip.x,y,f.rightStrip.w,len};cardTabs.push_back(r);zone(r,[this,i,names]{if(card==int(i)&&shellState.taskOpen)shellState.taskOpen=false;else{card=int(i);cardWanted=names[i];shellState.taskOpen=true;shellState.maximized=false;applyCard();}relayout();});y+=len+2;}}
        const bool open=editorOpen();
        if(open){const auto& e=f.editorHead;
            zone({e.x+e.w-20,e.y,20,24},[this]{closeActiveEditor();});
            zone({e.x+e.w-40,e.y,20,24},[this]{shellState.maximized=!shellState.maximized;relayout();});
            zone({e.x+e.w-80,e.y,20,24},[this]{minimizeEditor();});}
        if(f.propsHead.w){const auto& p=f.propsHead;
            zone({p.x+p.w-22,p.y,22,21},[this]{inspectorShown=!inspectorShown;relayout();});
            if(open){zone({p.x+p.w-22-95,p.y,95,21},[this]{propsDiagnostics=true;diagKey.clear();relayout();});zone({p.x+p.w-22-95-86,p.y,86,21},[this]{propsDiagnostics=false;relayout();});}
            if(open&&inspectorShown&&!propsDiagnostics){auto names=categoryNames();for(size_t i=0;i<names.size();++i)zone({f.propsCats.x,f.propsCats.y+4+int(i)*21,f.propsCats.w,21},[this,i]{selectCategory(int(i));});}}
        bottomTabs.clear();{int x=runtime?172:4;for(auto& t:editorList()){const int tw=std::max(115,36+int(t.label.size())*7);if(x+tw>f.bottom.w-90)break;ui::Rect r{x,f.bottom.y+3,tw,19};bottomTabs.push_back({r,t.label,t.icon,t.active});zone(r,t.open);x+=tw+2;}}
        if(runtime)zone({0,f.bottom.y,150,24},[this]{command(PORTAL);});
        if(diagList){if(open&&inspectorShown&&propsDiagnostics){place(diagList,f.propsBody);refreshDiagnostics();}else hide(diagList);}
        const auto& body=f.editorBody;const auto& tools=f.editorTools;const auto& t=f.taskBody;
        auto flatRow=[&](const std::vector<HWND>& list,int x){for(auto a:list){if(!a)continue;const int width=iconTools.count(a)?24:std::max(48,int(wtext(a).size())*7+30);move(a,x,tools.y+1,width,22);x+=width+2;}return x;};
#ifdef HYDRA_DEV
        place(devNav,f.navBody);
        for(auto a:{editor,source,devGrid,devPreview,devGeneralGrid,sourceGutter,devLibraryStart,devHelp,docEdit,devCard,devSignals,devSigName,devSigType,devSigReset})hide(a);for(auto a:devActions)hide(a);for(auto a:devForm)hide(a);for(auto a:rowTools)hide(a);for(auto a:codeTools)hide(a);
        if(open){
            if(devPage==PG_GENERAL){
                if(blankComponent){move(devActions[0],body.x+28,body.y+40,208,30);move(devLibraryStart,body.x+28,body.y+78,208,30);}
                else{const int x=body.x+22,w=std::max(300,body.w-44),label=150;int y=body.y+18;
                    auto heading=[&](const wchar_t* t){caption({x,y,w,20},t,4);y+=30;};
                    auto row=[&](const wchar_t* t,HWND h,int width){caption({x,y,label,22},t,3);move(h,x+label+6,y+1,width,20);y+=23;};
                    heading(L"Administration");row(L"Name",fName,255);row(L"Version",fVersion,55);row(L"Kind",fKind,160);row(L"Behavior language",fLanguage,220);row(L"Library family",fFamily,255);row(L"Storage location",fLocation,std::min(520,w-label-10));row(L"UID:",fUid,160);y+=18;
                    heading(L"Specifics");row(L"Extendible component",fExtendible,55);row(L"Extendible connector",fConnector,255);row(L"Cycle multiple",fRate,55);y+=18;
                    heading(L"Change comments");move(fChanges,x+10,y,w-20,std::max(60,body.y+body.h-y-14));refreshDevForm();}}
            else if(devPage==PG_RAW)place(editor,body);
            else if(gridPage()){place(devGrid,body);flatRow(rowTools,tools.x+4);refreshDevGrid();{const int n=Header_GetItemCount(ListView_GetHeader(devGrid));if(n>1){int used=0;for(int c=0;c<n-1;++c)used+=ListView_GetColumnWidth(devGrid,c);ListView_SetColumnWidth(devGrid,n-1,std::max(ui::pixels(win,80),ui::pixels(win,body.w)-used-ui::pixels(win,22)));}}
                if(devPage==PG_PARAMETER){const auto& st=f.editorStrip;ui::Rect a{st.x+2,st.y+2,74,22},b{st.x+78,st.y+2,86,22};caption(a,L"Primary",paramSecondary?6:5);caption(b,L"Secondary",paramSecondary?5:6);
                    zone(a,[this]{paramSecondary=false;devKey.clear();refreshDevGrid();relayout();});zone(b,[this]{paramSecondary=true;devKey.clear();refreshDevGrid();relayout();});}}
            else if(codePage()){move(sourceGutter,body.x,body.y,44,body.h);move(source,body.x+44,body.y,body.w-44,body.h);flatRow(codeTools,tools.x+4);InvalidateRect(sourceGutter,nullptr,FALSE);}
            else if(devPage==PG_DATARECORD||devPage==PG_TOPOLOGY){flatRow(codeTools,tools.x+4);caption({body.x+16,body.y+14,body.w-32,22},devPage==PG_DATARECORD?L"HydraSIM components have no separate data record handler: acyclic data reaches a component through its connectors.":L"The flow-network topology follows the component kind on the General page (signal, branch, boundary, tank or junction).",2);}
            else if(docPage())place(docEdit,body);
            else place(devPreview,body);
        }
        if(t.w){const auto names=cardNames();const auto name=names[size_t(std::clamp(card,0,int(names.size())-1))];
            if(name==L"Signals"){int y=t.y+6;caption({t.x+8,y,t.w-16,16},L"Name",0);move(devSigName,t.x+6,y+18,t.w-26,20);y+=44;caption({t.x+8,y,t.w-16,16},L"Signal type",0);move(devSigType,t.x+6,y+17,t.w-26,200);y+=44;
                move(devSigReset,t.x+t.w-86,y,76,22);y+=30;caption({t.x,y,t.w,22},L"Search results",1);y+=22;const int info=80;move(devSignals,t.x,y,t.w,std::max(40,t.y+t.h-info-y));ListView_SetColumnWidth(devSignals,0,ui::pixels(win,t.w)-ui::pixels(win,4));caption({t.x,t.y+t.h-info,t.w,22},L"Info",1);move(devHelp,t.x+10,t.y+t.h-info+26,t.w-20,info-30);}
            else place(devCard,t);}
        if(inspector){if(open&&inspectorShown&&!propsDiagnostics&&(gridPage()||codePage()||symbolPage()||devPage==PG_DATARECORD||devPage==PG_TOPOLOGY||!cardEnum.empty()||!cardConn.empty())){place(inspector,f.propsGrid);refreshInspector();}else{finishCellEdit(true);hide(inspector);}}
#else
        place(nav,f.navBody);
        for(auto h:{plcTable,plcLabel,plcAdd,plcTest,openCoupling,libraryPreview,tagTable,tagTitle,tagHint,tagFilter,projectTable,projectTitle,projectHint,libraryScope,signalSearch,signalName,signalReset,signalOrigin,signalDirection,signalType,signalHint,libSearch,libList,taskInfo,signalTable,templateList,projectList,portalTitle,portalHint,hwOutTable,hwOutFilter,hwTitle,hwHint,hwFilter,hwTable,hwImport,hwRemove,hwAdd,hwConnect,hwDisconnect,hwScale,hwLow,hwHigh,hwJoin,zoomBox})hide(h);
        for(auto a:tagTools)hide(a);for(auto a:portalTools)hide(a);for(auto a:chartTools)hide(a);
        // Right task card.
        if(t.w){
            const auto cardName=cardNames()[size_t(std::clamp(card,0,int(cardNames().size())-1))];
            if(cardName==L"Components"||cardName==L"Controls"||cardName==L"Macros"||cardName==L"Graphic"){const bool preview=cardName==L"Components";place(libList,{t.x,t.y,t.w,t.h-(preview?150:0)});if(preview){caption({t.x,t.y+t.h-150,t.w,22},L"Preview",1);move(libraryPreview,t.x,t.y+t.h-128,t.w,128);}}
            else if(cardName==L"Templates")place(templateList,t);else if(cardName==L"Projects")place(projectList,t);
            else{const int half=(t.w-14)/2;int y=t.y+6;caption({t.x+8,y,half,16},L"Source",0);caption({t.x+10+half,y,half,16},L"Name",0);move(signalSearch,t.x+6,y+18,half,20);move(signalName,t.x+8+half,y+18,half,20);y+=46;
                for(auto [label,combo]:std::initializer_list<std::pair<const wchar_t*,HWND>>{{L"Origin",signalOrigin},{L"Signal type",signalDirection},{L"Data type",signalType}}){caption({t.x+8,y,t.w-16,16},label,0);move(combo,t.x+6,y+17,t.w-26,200);y+=44;}
                move(signalReset,t.x+t.w-86,y,76,22);y+=30;caption({t.x,y,t.w,22},L"Search results",1);y+=22;const int info=96;move(signalTable,t.x,y,t.w,std::max(40,t.y+t.h-info-y));caption({t.x,t.y+t.h-info,t.w,22},L"Info",1);move(signalHint,t.x+10,t.y+t.h-info+26,t.w-20,info-30);refreshSignalTable();}
        }
        const bool charts=open&&!couplingEditor&&!projectEditor&&!portalEditor&&!hardwareEditor&&!otherEditor;
        for(bool off:{true,false}){HWND canvas=off?offlineCanvas:onlineCanvas,raw=off?editor:onlineText;if(!charts||!ui::visible(viewMode,off)){hide(canvas);hide(raw);continue;}
            auto a=ui::chartRect(body,viewMode,off);if(viewMode==ui::View::split&&splitHorizontal){const int half=(body.h-3)/2;a=off?ui::Rect{body.x,body.y,body.w,half}:ui::Rect{body.x,body.y+half+3,body.w,body.h-half-3};}int textH=rawVisible?std::max(35,a.h/3):0;move(canvas,a.x,a.y,a.w,a.h-textH);if(rawVisible)move(raw,a.x,a.y+a.h-textH,a.w,textH);else hide(raw);bool& pending=off?fitOff:fitOn;if(pending){pending=false;fit(canvas);}}
        if(charts){int x=flatRow(chartTools,tools.x+4);(void)x;}
        if(portalEditor&&open){move(portalTitle,body.x+24,body.y+20,body.w-48,30);move(portalHint,body.x+24,body.y+54,body.w-48,40);int yy=body.y+104;int colWidth=std::max(90,std::min(340,(body.w-58)/2));for(size_t i=0;i<portalTools.size();++i)move(portalTools[i],body.x+24+int(i%2)*(colWidth+10),yy+int(i/2)*44,colWidth,36);}
        if(hardwareEditor&&open){int x=flatRow({hwImport,hwRemove,hwAdd,hwConnect,hwDisconnect},tools.x+4);move(hwJoin,x+8,tools.y+1,180,22);move(hwScale,x+194,tools.y+4,240,18);move(hwLow,x+438,tools.y+1,70,22);move(hwHigh,x+512,tools.y+1,70,22);
            move(hwHint,f.editorStrip.x+8,f.editorStrip.y+4,f.editorStrip.w-16,18);
            const int half=(body.h-52)/2;int y=body.y;caption({body.x,y,body.w,24},L"Inputs",1);move(hwFilter,body.x+90,y+2,220,20);y+=24;move(hwTable,body.x,y,body.w,half);y+=half+2;
            caption({body.x,y,body.w,24},L"Outputs",1);move(hwOutFilter,body.x+90,y+2,220,20);y+=24;move(hwOutTable,body.x,y,body.w,body.y+body.h-y);refreshHardware();}
        for(auto h:{distList,msgList,findBox,replaceBox,resultList,checkList,scriptEdit,scriptState})hide(h);for(auto& list:{distTools,msgTools,findTools,checkTools,scriptTools,scriptAnswers})for(auto a:list)hide(a);
        if(scriptEditor&&open){int x=flatRow(scriptTools,tools.x+4);const bool asking=online.scriptStatus=="Dialog";if(asking){const int mode=online.scriptDialogMode;std::vector<HWND> shown;if(mode==0||mode==2){shown.push_back(scriptAnswers[0]);shown.push_back(scriptAnswers[1]);}if(mode==1||mode==3)shown.push_back(scriptAnswers[2]);if(mode==0||mode==1)shown.push_back(scriptAnswers[3]);x=flatRow(shown,x+16);}
            move(scriptState,x+12,tools.y+4,std::max(100,tools.x+tools.w-x-16),18);move(scriptEdit,body.x,body.y,body.w,body.h);}
        if(projectEditor&&open){move(projectTable,body.x,body.y,body.w,body.h);refreshProjectManager();}
        if(distributionEditor&&open){flatRow(distTools,tools.x+4);caption({body.x+2,body.y+2,body.w-4,22},wide("Localhost ("+hostAddress()+")"),1);move(distList,body.x,body.y+26,body.w,body.h-26);refreshDistribution();}
        if(messagesEditor&&open){flatRow(msgTools,tools.x+4);move(msgList,body.x,body.y,body.w,body.h);msgKey.clear();refreshMessages();}
        if(findEditor&&open){caption({tools.x+6,tools.y,40,24},L"Find",2);move(findBox,tools.x+44,tools.y+2,220,20);caption({tools.x+272,tools.y,70,24},L"Replace with",2);move(replaceBox,tools.x+352,tools.y+2,180,20);flatRow(findTools,tools.x+540);move(resultList,body.x,body.y,body.w,body.h);}
        if(checkEditor&&open){flatRow(checkTools,tools.x+4);move(checkList,body.x,body.y,body.w,body.h);}
        if(couplingEditor&&open){flatRow(tagTools,tools.x+4);move(tagHint,body.x+8,body.y+4,body.w-16,34);move(tagFilter,body.x+6,body.y+40,std::min(420,body.w-12),22);move(tagTable,body.x,body.y+66,body.w,std::max(30,body.h-66));refreshTags();}
        if(inspector){if(open&&(charts||pageMode())&&inspectorShown&&!propsDiagnostics){place(inspector,f.propsGrid);refreshInspector();}else{finishCellEdit(true);hide(inspector);}}
#endif
        InvalidateRect(win,nullptr,FALSE);
    }
    void relayout(){RECT r{};GetClientRect(win,&r);layout(r.right,r.bottom);}
    void resizeSide(HWND handle,int screenX,int screenY){POINT pt{screenX,screenY};ScreenToClient(win,&pt);pt=ui::logical(win,pt);RECT r=ui::bounds(win);
        if(handle==propertySplitter)propertyHeight=std::clamp(int(frame.center.y+frame.center.h-pt.y),80,std::max(80,frame.center.h-180));
        else if(handle==leftSplitter)leftWidth=std::clamp<int>(pt.x-20,160,std::max(160,int(r.right)/3));
        else rightWidth=std::clamp<int>(int(r.right)-19-pt.x,170,std::max(170,int(r.right)/3));relayout();}
    void setCell(HWND list,int row,int col,const std::string& value){auto w=wide(value);LVITEMW item{};item.iSubItem=col;item.pszText=w.data();if(col==0){item.mask=LVIF_TEXT;item.iItem=row;SendMessageW(list,LVM_INSERTITEMW,0,reinterpret_cast<LPARAM>(&item));}else SendMessageW(list,LVM_SETITEMTEXTW,row,reinterpret_cast<LPARAM>(&item));}
    std::string cell(HWND list,int row,int col){if(row<0)return {};wchar_t b[256]{};LVITEMW item{};item.iSubItem=col;item.pszText=b;item.cchTextMax=256;SendMessageW(list,LVM_GETITEMTEXTW,row,reinterpret_cast<LPARAM>(&item));return narrow(b);}
    void refreshLibList(){
        if(!libList)return;auto selected=selectedLibraryType();const auto query=text(libSearch);const auto palette=taskPage==4?ui::Palette::controls:taskPage==5?ui::Palette::graphic:ui::Palette::components;
        if(!libraryWasFiltered)for(auto& [node,key]:libraryNodeKeys)if(TreeView_GetChild(libList,node))libraryExpanded[key]=(TreeView_GetItemState(libList,node,TVIS_EXPANDED)&TVIS_EXPANDED)!=0;
        libraryWasFiltered=!query.empty();
        refreshingLibrary=true;SendMessageW(libList,WM_SETREDRAW,FALSE,0);TreeView_DeleteAllItems(libList);libraryLeaves.clear();libraryNodeKeys.clear();
        auto scope=libraryScope?int(SendMessageW(libraryScope,CB_GETCURSEL,0,0)):0;
        std::vector<ui::LibraryEntry> entries;const bool macros=taskPage==6;for(auto& [name,d]:library){if(ui::paletteOf(name)!=palette)continue;auto rel=d.directory.lexically_relative(root/"Libraries");auto it=rel.begin();auto first=it==rel.end()?std::string{}:it->string();if((first=="Macros")!=macros)continue;if(!path.empty()){auto local=d.directory.lexically_relative(projectLibraryPath(path));if(!local.empty()&&*local.begin()!=".."&&!local.is_absolute())first="Project";}bool used=std::any_of(offline.objects.begin(),offline.objects.end(),[&](auto& o){return o.type==name;});entries.push_back({name,first,first=="Project"?path.stem().string():d.directory.parent_path().filename().string(),d.kind+" "+d.description,used});}
        auto groups=ui::libraryGroups(entries,scope,query);if(macros){ui::LibraryGroup g;g.name="Basic macros";for(auto& e:entries)g.categories["Signal generators"].push_back(e.name);groups={std::move(g)};}if(palette!=ui::Palette::components){ui::LibraryGroup group;group.name=palette==ui::Palette::controls?"Controls":"Graphic";for(auto& item:ui::paletteItems){if(item.page!=palette||!library.count(std::string(item.type)))continue;auto search=ui::folded(std::string(item.label)+" "+std::string(item.type)+" "+std::string(item.category)+" "+library.at(std::string(item.type)).description);if(!query.empty()&&search.find(ui::folded(query))==std::string::npos)continue;group.categories[std::string(item.category)].push_back(std::string(item.type));}groups={std::move(group)};}HTREEITEM restore=nullptr;
        for(auto& group:groups){auto rootNode=treeItem(libList,TVI_ROOT,group.name,ui::TreeIcon::folder);libraryNodeKeys[rootNode]=group.name;
            for(auto& [category,types]:group.categories){auto node=treeItem(libList,rootNode,category,ui::TreeIcon::count);TreeView_SetItemState(libList,node,TVIS_BOLD,TVIS_BOLD);auto key=group.name+"/"+category;libraryNodeKeys[node]=key;
                for(auto& type:types){auto* item=ui::paletteItem(type);auto leaf=treeItem(libList,node,item?std::string(item->label):type,ui::TreeIcon::component);libraryLeaves[leaf]=type;if(type==selected&&!restore)restore=leaf;}
                if(palette!=ui::Palette::components||!query.empty()||(libraryExpanded.count(key)&&libraryExpanded.at(key)))TreeView_Expand(libList,node,TVE_EXPAND);
            }
            if(!query.empty()||!libraryExpanded.count(group.name)||libraryExpanded.at(group.name))TreeView_Expand(libList,rootNode,TVE_EXPAND);
        }
        if(restore)TreeView_SelectItem(libList,restore);
        SendMessageW(libList,WM_SETREDRAW,TRUE,0);refreshingLibrary=false;InvalidateRect(libList,nullptr,FALSE);if(libraryPreview)InvalidateRect(libraryPreview,nullptr,FALSE);
    }
    void paintLibraryPreview(HWND h,HDC dc){RECT rc{};GetClientRect(h,&rc);if(!devChrome.begin(dc,rc,ui::dpi(h))){FillRect(dc,&rc,(HBRUSH)(COLOR_WINDOW+1));return;}auto r=ui::bounds(h);devChrome.fill(0,0,float(r.right),float(r.bottom),ui::simit::content2);auto it=library.find(selectedLibraryType());if(it!=library.end()){auto& d=it->second;RECT box{std::max(36,int(r.right/2)-43),24,std::max(122,int(r.right/2)+43),85};drawVisualDirect(devChrome,d,"basic",box,d.in.def,d.out.def,defaultLookup(d),false);if(d.kind=="signal"){for(bool out:{false,true}){auto& vars=out?d.outputs:d.inputs;for(size_t i=0;i<vars.size();++i){auto a=visualAnchor(d,std::string(out?"output.":"input.")+vars[i].name,0,0);float x=out?float(box.right):float(box.left),y=float(box.top)+(a?float(a->y/100):float(i+1)/float(vars.size()+1))*float(box.bottom-box.top);ui::drawPin(devChrome.factory(),devChrome.target(),devChrome.brush(),{x,y},D2D1::RectF(float(box.left),float(box.top),float(box.right),float(box.bottom)),!out,false,out?0xB34C49:0x278B54,8);devChrome.text(wide(vars[i].name),out?x+5:x-35,y-8,30,16,ui::muted,false,true);}}}auto* palette=ui::paletteItem(d.name);devChrome.text(wide((palette?std::string(palette->label):d.name)+"  |  v"+d.version),7,87,float(r.right-14),20,ui::ink,true);devChrome.text(wide(d.directory.parent_path().filename().string()+" · "+std::to_string(d.inputs.size())+" in / "+std::to_string(d.outputs.size())+" out"),7,107,float(r.right-14),20,ui::muted);}else devChrome.text(L"Select a component",7,33,float(r.right-14),23,ui::muted);devChrome.end();}
    static std::string registerLabel(RegisterType t){auto n=registerName(t);for(auto& c:n)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));return n;}
    std::string hostAddress(){static const std::string a=localHostAddress();return a;}
    const PlcStation* selectedDistributionStation()const{if(!distList)return nullptr;const int i=ListView_GetNextItem(distList,-1,LVNI_SELECTED);if(i<0||size_t(i)>=offline.stations.size())return nullptr;return &offline.stations[size_t(i)];}
    // The signal selected in the coupling editor (inputs table first unless the outputs table has the focus).
    const PlcSignal* selectedHwSignal()const{auto* st=shownStation();if(!st||!hwTable)return nullptr;
        for(int pass=0;pass<2;++pass){const bool outFirst=GetFocus()==hwOutTable;const bool out=outFirst?pass==0:pass==1;HWND table=out?hwOutTable:hwTable;const auto& rows=out?hwOutRows:hwRows;
            const int r=ListView_GetNextItem(table,-1,LVNI_SELECTED);if(r>=0&&size_t(r)<rows.size()&&rows[size_t(r)]<st->signals.size())return &st->signals[rows[size_t(r)]];}
        return nullptr;}
    void pushSignalProperties(){if(!s7||!s7->running()||!online.loaded)return;auto* st=shownStation();if(!st)return;Plant p=online.plant;for(auto& x:p.stations)if(x.name==st->name)x.signals=st->signals;try{s7->update(s7Bindings(p,st->name));}catch(const std::exception& e){lastError=e.what();}}
    const PlcStation* shownStation()const{
        for(const auto& s:offline.stations)if(s.name==stationShown)return &s;
        return offline.stations.empty()?nullptr:&offline.stations.front();
    }
    static bool a1(const PlcSignal* g){PlcAddress a;return parsePlcAddress(g->address,a)&&a.width==1;}
    void refreshHardware(){
        if(!hwTable||!hardwareEditor)return;
        const auto* station=shownStation();
        std::string hint="No station yet. Import an HWCNExport .xml file made from your TIA Portal or STEP 7 project (Automatic modelling > Automated import).";
        std::string keepIn,keepOut;if(station){for(auto [table,rows,keep]:{std::tuple<HWND,std::vector<std::size_t>*,std::string*>{hwTable,&hwRows,&keepIn},{hwOutTable,&hwOutRows,&keepOut}}){const int r=ListView_GetNextItem(table,-1,LVNI_SELECTED);if(r>=0&&size_t(r)<rows->size()&&(*rows)[size_t(r)]<station->signals.size())*keep=station->signals[(*rows)[size_t(r)]].address;}}
        std::vector<const PlcSignal*> ins,outs;hwRows.clear();hwOutRows.clear();
        if(station){
            auto match=[](const PlcSignal& g,std::string wanted){for(auto& c:wanted)c=char(std::tolower(static_cast<unsigned char>(c)));auto all=g.symbol+'\n'+g.address+'\n'+g.type+'\n'+g.device+'\n'+g.module+'\n'+g.comment;for(auto& c:all)c=char(std::tolower(static_cast<unsigned char>(c)));return all.find(wanted)!=all.npos;};
            const auto inFilter=text(hwFilter),outFilter=text(hwOutFilter);
            for(const auto& g:station->signals){PlcAddress a;if(!parsePlcAddress(g.address,a))continue;const auto index=std::size_t(&g-station->signals.data());
                if(a.area=='I'&&match(g,inFilter)){ins.push_back(&g);hwRows.push_back(index);}else if(a.area=='Q'&&match(g,outFilter)){outs.push_back(&g);hwOutRows.push_back(index);}}
            hint=station->cpu+"  "+station->order+(station->ip.empty()?"":"  |  IP "+station->ip)+"  |  "+std::to_string(ins.size())+" inputs, "+std::to_string(outs.size())+" outputs";if(s7&&!s7->status().empty())hint+="  |  "+s7->status();
        }
        changeCaption(hwHint,wide(hint));
        for(auto [table,rows]:{std::pair<HWND,std::vector<const PlcSignal*>*>{hwTable,&ins},{hwOutTable,&outs}}){
            SendMessageW(table,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(table);int i=0;
            for(const auto* g:*rows){const PlcTag* tag=nullptr;for(const auto& t:offline.plcTags)if(station&&t.station==station->name&&t.source==g->address)tag=&t;
                std::string kind=g->type;for(auto& c:kind)c=char(std::toupper(static_cast<unsigned char>(c)));const bool analog=kind=="WORD"||kind=="INT";
                const bool legacy=g->scaling==0&&tag&&tag->low!=tag->high;const std::string scaling=analog?(legacy?std::string("Unipolar"):std::string(scalingType(g->scaling).name)):"";
                const std::string lower=legacy?num(tag->low):analog&&g->scaling?num(g->physLow):"",upper=legacy?num(tag->high):analog&&g->scaling?num(g->physHigh):"";
                const std::string preset=g->fixed?"Fixed "+(a1(g)?std::string(g->fixValue!=0?"1":"0"):num(g->fixValue)):g->hasDefault?(a1(g)?std::string(g->defaultValue!=0?"1":"0"):num(g->defaultValue)):std::string(kind=="REAL"?"0.0":"0");
                const std::string assigned=tag?(tagBound(*tag)?tag->mapping.object+"."+tag->mapping.name:std::string("Not assigned")):"";
                int col=0;for(const auto& value:{table==hwTable?preset:g->symbol,table==hwTable?g->symbol:g->address,table==hwTable?g->address:g->type,table==hwTable?g->type:g->device,table==hwTable?g->device:g->module,table==hwTable?g->module:g->comment,table==hwTable?g->comment:scaling,table==hwTable?scaling:lower,table==hwTable?lower:upper,table==hwTable?upper:assigned,table==hwTable?assigned:std::string()})setCell(table,i,col++,value);++i;}
            {const auto& keep=table==hwTable?keepIn:keepOut;if(!keep.empty())for(int r=0;r<int(rows->size());++r)if((*rows)[size_t(r)]->address==keep){ListView_SetItemState(table,r,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);break;}}
            SendMessageW(table,WM_SETREDRAW,TRUE,0);InvalidateRect(table,nullptr,TRUE);}
    }
    void addSignalTags(){
        syncDraft();const auto* station=shownStation();if(!station)return;
        double low=0,high=0;const auto lo=text(hwLow),hi=text(hwHigh);
        if(!lo.empty()||!hi.empty()){low=number(lo);high=number(hi);if(low==high)throw Error("Give two different analog range values, or leave both empty");}
        auto candidate=offline;unsigned added=0,skipped=0;
        for(auto [table,rowsOf]:{std::pair<HWND,const std::vector<std::size_t>*>{hwTable,&hwRows},{hwOutTable,&hwOutRows}})for(int row=ListView_GetNextItem(table,-1,LVNI_SELECTED);row>=0;row=ListView_GetNextItem(table,row,LVNI_SELECTED)){
            if(size_t(row)>=rowsOf->size())break;
            const auto& g=station->signals.at((*rowsOf)[size_t(row)]);PlcAddress a;
            if(!parsePlcAddress(g.address,a)||a.area=='M'){++skipped;continue;}
            std::string source=g.address,kind=g.type;
            // Two selected neighbouring words become one double word, high word first as the PLC stores it.
            if(a.width==16&&SendMessageW(hwJoin,BM_GETCHECK,0,0)==BST_CHECKED){
                const int next=ListView_GetNextItem(table,row,LVNI_SELECTED);PlcAddress b;
                if(next>=0&&size_t(next)<rowsOf->size()&&parsePlcAddress(station->signals.at((*rowsOf)[size_t(next)]).address,b)&&b.area==a.area&&b.width==16&&b.first==a.first+16){
                    source=std::string(a.area=='I'?"PED":"PAD")+std::to_string(a.first/8);a.width=32;kind="DWORD";row=next;
                }
            }
            const bool exists=std::any_of(candidate.plcTags.begin(),candidate.plcTags.end(),[&](const auto& t){PlcAddress o;return t.station==station->name&&parsePlcAddress(t.source,o)&&o.area==a.area&&o.first<a.first+a.width&&a.first<o.first+o.width;});
            if(exists){++skipped;continue;}for(auto& c:kind)c=char(std::toupper(static_cast<unsigned char>(c)));
            auto type=a.width==1?RegisterType::boolean:a.width==32?(kind=="REAL"?RegisterType::real32:kind=="DINT"||kind=="TIME"?RegisterType::int32:RegisterType::uint32):kind=="INT"?RegisterType::int16:RegisterType::uint16;
            const bool scaled=(kind=="INT"||kind=="WORD")&&a.width==16&&low!=high;if(scaled)type=RegisterType::real32;
            std::string symbol=g.symbol.empty()?source:g.symbol;for(auto& c:symbol)if(!std::isalnum(static_cast<unsigned char>(c))||static_cast<unsigned char>(c)>127)c='_';
            if(!std::isalpha(static_cast<unsigned char>(symbol.front())))symbol="S_"+symbol;if(symbol.size()>56)symbol.resize(56);
            const auto base=symbol;for(unsigned n=2;std::any_of(candidate.plcTags.begin(),candidate.plcTags.end(),[&](const auto& t){return t.symbol==symbol;});++n)symbol=base+"_"+std::to_string(n);
            const auto direction=a.area=='Q'?Direction::command:Direction::feedback;
            unsigned next=0;for(const auto& t:candidate.plcTags)if(t.mapping.direction==direction)next=std::max(next,t.mapping.address+registerWidth(t.mapping.type));
            candidate.plcTags.push_back({symbol,Mapping{"-","-",direction,type,next,direction==Direction::command?unsigned(input):unsigned(output)},station->name,source,scaled?low:0,scaled?high:0});++added;
        }
        if(!added)throw Error("Select input or output signals that are not already PLC tags");
        validatePlcTags(candidate,library);commit(candidate);refreshTags();refreshSignalTable();
        trace.log(Severity::info,"Coupling","Added "+std::to_string(added)+" PLC tags"+(skipped?", skipped "+std::to_string(skipped):std::string())+". Drag them from the Signals card onto a chart, then compile and load.");
    }
    void connectPlcsim(){
        const auto* station=shownStation();if(!station)return;
        if(!runtime||!online.loaded)throw Error("Compile and load the project before connecting");
        if(station->order.rfind("6ES7 5",0)==0)throw Error("Classic S7-PLCSIM cannot simulate an S7-1500");
        auto bindings=s7Bindings(online.plant,station->name);
        if(bindings.empty())throw Error("No tag of this station is placed on a chart in the loaded simulation");
        std::vector<Mapping> maps;for(const auto& b:bindings)maps.push_back(b.mapping);
        if(s7)s7->stop();else s7=std::make_unique<S7Link>();
        runtime->configureCoupling(maps);
        wchar_t self[32768]{};GetModuleFileNameW(nullptr,self,32768);
        try{s7->start(fs::path(self).parent_path()/L"HydraS7Bridge.exe",*runtime,std::move(bindings),station->name,online.plant.dt);}
        catch(...){runtime->clearCoupling();throw;}
        trace.log(Severity::info,"Coupling","Connected to PLCSIM for "+station->name);refreshHardware();
    }
    void startCouplings(){
        if(!runtime||!online.loaded||(s7&&s7->running()))return;
        for(const auto& s:online.plant.stations){const bool classic=s.order.rfind("6ES7 3",0)==0||s.order.rfind("6ES7 4",0)==0;if(!classic)continue;
            if(std::none_of(online.plant.plcTags.begin(),online.plant.plcTags.end(),[&](const auto& t){return t.station==s.name&&tagBound(t);}))continue;
            const bool wasRunning=runtime->snapshot().running;if(wasRunning)runtime->pause();online=runtime->snapshot();stationShown=s.name;
            try{connectPlcsim();}catch(const std::exception& e){trace.log(Severity::warning,"Coupling","PLCSIM coupling for "+s.name+" not started: "+e.what());}
            if(wasRunning)runtime->start();break;}
    }
    void watchLink(){
        if(!s7)return;
        const auto error=s7->takeError();
        if(!error.empty()){s7->stop();if(runtime)runtime->clearCoupling();trace.log(Severity::error,"Coupling","PLCSIM link stopped: "+error);lastError="PLCSIM link stopped: "+error;}
        if(hardwareEditor&&(s7->running()||!error.empty()))refreshHardwareHint();
    }
    void refreshHardwareHint(){
        const auto* station=shownStation();if(!station||!hwHint)return;
        auto hint=station->cpu+"  "+station->order+(station->ip.empty()?"":"  |  IP "+station->ip)+"\r\n";
        hint+=s7&&!s7->status().empty()?s7->status():std::string("PLCSIM not connected");
        changeCaption(hwHint,wide(hint));
    }
    void importStations(){
        auto file=choose(false,L"HWCNExport hardware\0*.xml\0",L"xml");if(file.empty())return;
        const auto imported=importHardware(read(file));
        syncDraft();auto candidate=offline;addStations(candidate,imported);commit(candidate);
        std::size_t count=0;for(const auto& s:imported.stations)count+=s.signals.size();
        stationShown=imported.stations.front().name;if(hwFilter)putw(hwFilter,L"");openWorkspace(ui::EditorPage::hardware);
        trace.log(Severity::info,"Coupling","Imported "+std::to_string(imported.stations.size())+" station(s), "+std::to_string(count)+" signals; "+std::to_string(imported.skippedSymbols)+" block, timer and counter symbols left out");
    }
    void refreshProjectManager(){if(!projectTable||!projectEditor)return;auto key=serialize(offline)+path.string()+online.revision;if(key==projectKey)return;projectKey=key;
        ListView_DeleteAllItems(projectTable);ListView_RemoveAllGroups(projectTable);ListView_EnableGroupView(projectTable,TRUE);projectRows.clear();int gid=0;std::map<std::string,int> groups;
        auto group=[&](const std::string& title){auto it=groups.find(title);if(it!=groups.end())return it->second;auto w=wide(title);LVGROUP g{};g.cbSize=sizeof(g);g.mask=LVGF_HEADER|LVGF_GROUPID|LVGF_STATE;g.pszHeader=w.data();g.iGroupId=gid;g.stateMask=LVGS_COLLAPSIBLE;g.state=LVGS_COLLAPSIBLE;ListView_InsertGroup(projectTable,-1,&g);return groups[title]=gid++;};
        auto tile=[&](const std::string& title,const std::string& name,ui::TreeIcon icon,int cmd,std::string chart={}){const int g=group(title);int i=int(projectRows.size());projectRows.emplace_back(cmd,std::move(chart));auto w=wide(name);LVITEMW item{};item.mask=LVIF_TEXT|LVIF_GROUPID|LVIF_IMAGE;item.iItem=i;item.pszText=w.data();item.iGroupId=g;item.iImage=int(icon);SendMessageW(projectTable,LVM_INSERTITEMW,0,reinterpret_cast<LPARAM>(&item));};
        if(offline.stations.empty()||std::any_of(offline.plcTags.begin(),offline.plcTags.end(),[](const auto& t){return t.station.empty();}))tile("Couplings",offline.couplingName,ui::TreeIcon::coupling,COUPLINGEDITOR);if(!offline.stations.empty())tile("Couplings",plcsimName(),ui::TreeIcon::coupling,DISTRIBUTION);
        for(const auto& c:offline.charts){if(c=="Main"&&offline.charts.size()>1&&std::none_of(offline.objects.begin(),offline.objects.end(),[](const auto& o){return o.chart=="Main";}))continue;auto at=c.rfind('/');tile(at==std::string::npos?std::string("Charts"):c.substr(0,at),leaf(c),ui::TreeIcon::chart,0,c);}
        tile("Monitoring","Messages",ui::TreeIcon::table,MESSAGES);tile("Monitoring","Archive",ui::TreeIcon::trace,TRACEOPEN);
        tile("Snapshots","Snapshots",ui::TreeIcon::snapshot,SNAPSHOTS);tile("Tools","Find & replace",ui::TreeIcon::table,FINDPAGE);tile("Tools","Consistency check",ui::TreeIcon::check,PROJECTCHECK);}
    std::vector<size_t> visibleTags;
    void refreshTags(){if(!tagTable||!couplingEditor)return;changeCaption(tagTitle,wide(offline.couplingName+" | Coupling editor"));changeCaption(tagHint,wide("Modbus TCP | 127.0.0.1:"+std::to_string(offline.couplingPort)+" | "+std::to_string(offline.plcTags.size())+" tags | "+std::to_string(std::count_if(offline.plcTags.begin(),offline.plcTags.end(),[](auto& t){return !tagBound(t);})) +" unassigned\r\nClick a cell to change it. Drag a tag from Signals to blank chart space to place a connector, or to a pin to assign directly."));auto q=lower(text(tagFilter));auto key=serialize(offline)+"|"+q;if(key==tagKey)return;tagKey=key;auto selected=cell(tagTable,ListView_GetNextItem(tagTable,-1,LVNI_SELECTED),0);SendMessageW(tagTable,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(tagTable);ListView_RemoveAllGroups(tagTable);ListView_EnableGroupView(tagTable,TRUE);for(int g=0;g<2;++g){LVGROUP group{};group.cbSize=sizeof(group);group.mask=LVGF_HEADER|LVGF_GROUPID;group.pszHeader=const_cast<wchar_t*>(g==0?L"Inputs — Plant to PLC":L"Outputs — PLC to plant");group.iGroupId=g;ListView_InsertGroup(tagTable,-1,&group);}visibleTags.clear();std::vector<size_t> sorted;for(size_t i=0;i<offline.plcTags.size();++i)sorted.push_back(i);auto less=[&](size_t a,size_t b){auto& x=offline.plcTags[a];auto& y=offline.plcTags[b];if(tagSort==1)return x.mapping.address<y.mapping.address;if(tagSort==2)return registerName(x.mapping.type)<registerName(y.mapping.type);if(tagSort==3)return std::tie(x.mapping.object,x.mapping.name)<std::tie(y.mapping.object,y.mapping.name);if(tagSort==4)return x.mapping.direction<y.mapping.direction;if(tagSort==5)return x.source<y.source;return lower(x.symbol)<lower(y.symbol);};if(tagSort>=0)std::stable_sort(sorted.begin(),sorted.end(),[&](size_t a,size_t b){return tagAscending?less(a,b):less(b,a);});for(size_t i:sorted){auto& t=offline.plcTags[i];auto& m=t.mapping;std::string addr=(m.direction==Direction::command?"HR ":"IR ")+std::to_string(m.address),target=tagBound(t)?m.object+"."+m.name:"Unassigned";if(!q.empty()&&lower(t.symbol+" "+addr+" "+target+" "+registerLabel(m.type)).find(q)==std::string::npos)continue;int row=static_cast<int>(visibleTags.size());visibleTags.push_back(i);auto w=wide(t.symbol);LVITEMW item{};item.mask=LVIF_TEXT|LVIF_GROUPID;item.iItem=row;item.pszText=w.data();item.iGroupId=m.direction==Direction::feedback?0:1;SendMessageW(tagTable,LVM_INSERTITEMW,0,reinterpret_cast<LPARAM>(&item));setCell(tagTable,row,1,addr);setCell(tagTable,row,2,registerLabel(m.type));setCell(tagTable,row,3,target);setCell(tagTable,row,4,m.direction==Direction::command?"PLC output":"PLC input");setCell(tagTable,row,5,t.source);if(t.symbol==selected)ListView_SetItemState(tagTable,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);}SendMessageW(tagTable,WM_SETREDRAW,TRUE,0);InvalidateRect(tagTable,nullptr,FALSE);}
    std::optional<size_t> selectedTag(){if(!tagTable)return {};int i=ListView_GetNextItem(tagTable,-1,LVNI_SELECTED);if(i<0||size_t(i)>=visibleTags.size())return {};auto symbol=cell(tagTable,i,0);auto t=std::find_if(offline.plcTags.begin(),offline.plcTags.end(),[&](const auto& tag){return tag.symbol==symbol;});if(t==offline.plcTags.end())return {};return static_cast<size_t>(t-offline.plcTags.begin());}
    // Tags are declared and changed in the table itself.
    std::string tagError;
    unsigned freeRegister(const Plant& p,Direction d,const PlcTag* skip){unsigned address=0;for(;address<=65532;++address){bool used=false;for(const auto& o:p.plcTags)if(&o!=skip&&o.mapping.direction==d&&o.mapping.address<address+2&&address<o.mapping.address+registerWidth(o.mapping.type)){used=true;break;}if(!used)break;}return address;}
    void addTag(){
        finishCellEdit(true);syncDraft();auto p=offline;unsigned n=1;std::string name;
        do name="Tag"+std::to_string(n++);while(std::any_of(p.plcTags.begin(),p.plcTags.end(),[&](const auto& x){return x.symbol==name;}));
        p.plcTags.push_back({name,Mapping{"-","-",Direction::command,RegisterType::real32,freeRegister(p,Direction::command,nullptr),input}});
        validatePlcTags(p,library);commit(p);if(tagFilter)putw(tagFilter,L"");tagKey.clear();refreshTags();
        for(int row=0;row<int(visibleTags.size());++row)if(cell(tagTable,row,0)==name){PostMessageW(win,WM_APP+22,WPARAM(row),0);break;}
    }
    void editTagCell(int row,int column){
        finishCellEdit(true);if(row<0||size_t(row)>=visibleTags.size())return;
        syncDraft();const auto symbol=cell(tagTable,row,0);
        auto t=std::find_if(offline.plcTags.begin(),offline.plcTags.end(),[&](const auto& x){return x.symbol==symbol;});if(t==offline.plcTags.end())return;
        const bool cmd=t->mapping.direction==Direction::command;
        std::vector<Mapping> targets;FormField field(L"",t->symbol);
        if(column==1)field.value=std::to_string(t->mapping.address);
        else if(column==2)field=pick(L"",registerLabel(t->mapping.type),{"BOOL","UINT16","INT16","UINT32","INT32","REAL32"});
        else if(column==3){
            field.value="0";field.choices.emplace_back("0","Unassigned");targets.push_back({"-","-",t->mapping.direction,t->mapping.type,0,unsigned(cmd?input:output)});
            for(const auto& o:offline.objects){auto def=library.find(o.type);if(def==library.end())continue;auto add=[&](const std::vector<Var>& vars,unsigned role){for(const auto& v:vars){
                        const bool current=o.id==t->mapping.object&&v.name==t->mapping.name&&role==t->mapping.role;
                        if(!current){if(!plcConnectorMapping(o.type,t->mapping.direction,role,v.name))continue;if(cmd&&role==parameter&&!v.online)continue;if(cmd&&role==input&&std::any_of(offline.signals.begin(),offline.signals.end(),[&](const auto& l){return l.b==o.id&&l.pb==v.name;}))continue;}
                        const auto n=std::to_string(targets.size());if(current)field.value=n;field.choices.emplace_back(n,o.id+"."+v.name+(role==parameter?" [parameter]":role==input?" [input]":" [output]"));targets.push_back({o.id,v.name,t->mapping.direction,t->mapping.type,0,role});}};
                if(cmd){add(def->second.inputs,input);add(def->second.params,parameter);}else add(def->second.outputs,output);}
        }
        else if(column==4)field=pick(L"",cmd?"PLC output":"PLC input",{"PLC input","PLC output"});
        else if(column==5)field.value=t->source;
        else if(column!=0)return;
        openCell(tagTable,row,column,field,symbol,[this,symbol,column,targets](const std::string& value){
            syncDraft();auto p=offline;auto t=std::find_if(p.plcTags.begin(),p.plcTags.end(),[&](const auto& x){return x.symbol==symbol;});if(t==p.plcTags.end())throw Error("Tag no longer exists");
            auto& m=t->mapping;
            if(column==0){if(std::any_of(p.plcTags.begin(),p.plcTags.end(),[&](const auto& x){return x.symbol==value;}))throw Error("Another tag already uses this name");t->symbol=value;}
            else if(column==1){const int address=integer(value);if(address<0||address>65535)throw Error("Register address must be 0..65535");m.address=unsigned(address);}
            else if(column==2){m.type=parseRegisterType(lower(value));const bool overlaps=std::any_of(p.plcTags.begin(),p.plcTags.end(),[&](const auto& o){return &o!=&*t&&o.mapping.direction==m.direction&&o.mapping.address<m.address+registerWidth(m.type)&&m.address<o.mapping.address+registerWidth(o.mapping.type);});if(overlaps)m.address=freeRegister(p,m.direction,&*t);}
            else if(column==3){const auto& chosen=targets.at(size_t(integer(value)));m.object=chosen.object;m.name=chosen.name;m.role=chosen.role;}
            else if(column==4){const auto d=value=="PLC output"?Direction::command:Direction::feedback;if(d!=m.direction){m.direction=d;m.object="-";m.name="-";m.role=d==Direction::command?input:output;m.address=freeRegister(p,d,&*t);t->station.clear();t->source.clear();t->low=t->high=0;}}
            else{
                if(value.empty()){t->station.clear();t->source.clear();t->low=t->high=0;}
                else{PlcAddress a;std::string upper=value;for(auto& c:upper)c=char(std::toupper(static_cast<unsigned char>(c)));
                    if(!parsePlcAddress(upper,a)||a.area!=(m.direction==Direction::command?'Q':'I'))throw Error(std::string("Enter a PLC ")+(m.direction==Direction::command?"output (A, AW, PAW, PAD)":"input (E, EW, PEW, PED)")+" address");
                    if(t->station.empty()){if(p.stations.size()!=1&&stationShown.empty())throw Error("Import a hardware export and open the station first");t->station=stationShown.empty()?p.stations.front().name:stationShown;}
                    t->source=upper;}
            }
            const auto renamed=t->symbol;validatePlcTags(p,library);commit(p);tagKey.clear();refreshTags();trace.log(Severity::info,"Coupling","Updated tag "+renamed);
        });
    }
    struct PropertyRow {
        std::string name,value,unit,origin,access;
        int group=0,field=-1;
        bool editable=false,resettable=false;
        bool operator==(const PropertyRow&)const=default;
    };
    std::vector<PropertyRow> propertyRows; PropertyRow cellRow;
    // ---- SIMIT property grid helpers ----
    std::map<std::string,std::pair<FormField,std::function<void(const std::string&)>>> pageEdits;
    bool pageMode()const{
#ifdef HYDRA_DEV
        return true;
#else
        return projectEditor||couplingEditor||hardwareEditor||distributionEditor||scriptEditor;
#endif
    }
    void setInspectorColumns(int cat){
        const int key=pageMode()?100:cat;if(key==lastColumns||!inspector)return;lastColumns=key;
        struct Col{const wchar_t* name;int width;};std::array<Col,5> cols{{{L"Property",170},{L"Value",260},{L"",0},{L"",0},{L"",0}}};
        if(key==1||key==2)cols={{{L"Name",150},{L"Value/signal",260},{L"Unit",60},{L"Source",110},{L"",0}}};
        else if(key==3)cols={{{L"Name",170},{L"Value",170},{L"Unit",70},{L"Origin",140},{L"",0}}};
        else if(key==4)cols={{{L"Name",170},{L"Value",170},{L"Unit",70},{L"",0},{L"",0}}};
        for(int i=0;i<5;++i){LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=const_cast<wchar_t*>(cols[size_t(i)].name);c.cx=ui::pixels(win,cols[size_t(i)].width);SendMessageW(inspector,LVM_SETCOLUMNW,i,reinterpret_cast<LPARAM>(&c));}
        propertyRows.clear();ListView_DeleteAllItems(inspector);
    }
    std::vector<PropertyRow> pageRows(){
        std::vector<PropertyRow> rows;pageEdits.clear();
#ifdef HYDRA_DEV
        return devPageRows();
#endif
        auto ro=[&](std::string n,std::string v){rows.push_back({std::move(n),std::move(v),"","","Read only"});};
        auto ed=[&](std::string n,std::string v,FormField f,std::function<void(const std::string&)> apply){f.value=v;rows.push_back({n,v,"","","Edit",0,-1,true});pageEdits.insert_or_assign(n,std::make_pair(std::move(f),std::move(apply)));};
        auto change=[this](auto edit){return [this,edit](const std::string& v){syncDraft();auto p=offline;edit(p,v);commit(p);};};
        if(projectEditor){
            ro("Project location",path.empty()?"Not saved yet":path.string());ro("Charts",std::to_string(offline.charts.size()));ro("Components",std::to_string(offline.objects.size()));
            // SIMIT project manager: Times & operating modes, Backtracking.
            ed("Base cycle / single step (ms)",num(offline.dt*1000),decimalField(L"Base cycle",offline.dt*1000,1,1000),change([](Plant& p,const std::string& v){p.dt=number(v)/1000;}));
            for(int k=0;k<8;++k)ed("Time slice "+std::to_string(k+1)+" (ms)",num(offline.slices[size_t(k)]*1000),decimalField(L"Time slice",offline.slices[size_t(k)]*1000,1,3600000),change([k](Plant& p,const std::string& v){p.slices[size_t(k)]=number(v)/1000;}));
            ed("Operating mode",offline.mode,pick(L"",offline.mode,{"asynchronous","synchronous","isochronous"}),change([](Plant& p,const std::string& v){p.mode=v;}));
            ed("Multi step number",std::to_string(offline.multiStep),countField(L"Multi step",offline.multiStep,1,10000),change([](Plant& p,const std::string& v){p.multiStep=unsigned(integer(v));}));
            ed("Backtracking active",offline.backtracking?"Yes":"No",pick(L"",offline.backtracking?"Yes":"No",{"Yes","No"}),change([](Plant& p,const std::string& v){p.backtracking=v=="Yes";}));
            ed("Backtracking interval (s)",num(offline.backtrackInterval),decimalField(L"Interval",offline.backtrackInterval,30,1e6),change([](Plant& p,const std::string& v){p.backtrackInterval=number(v);}));
            ed("Maximum number of backtracks",std::to_string(offline.backtrackMax),countField(L"Backtracks",offline.backtrackMax,10,1000),change([](Plant& p,const std::string& v){p.backtrackMax=unsigned(integer(v));}));
            ed("Medium",offline.mediumName,FormField(L"Medium",""),change([](Plant& p,const std::string& v){p.mediumName=v;}));
            ed("Density (kg/m3)",num(offline.density),decimalField(L"Density",offline.density,0,1e100,true),change([](Plant& p,const std::string& v){p.density=number(v);}));
            ed("Viscosity (Pa s)",num(offline.viscosity),decimalField(L"Viscosity",offline.viscosity,0,1e100,true),change([](Plant& p,const std::string& v){p.viscosity=number(v);}));
            ro("Line variables",std::to_string(offline.lineVars.size()));
        }else if(couplingEditor){
            ed("Name",offline.couplingName,FormField(L"Name",""),change([](Plant& p,const std::string& v){p.couplingName=v;}));
            ed("TCP port",std::to_string(offline.couplingPort),countField(L"TCP port",offline.couplingPort,1,65535),change([](Plant& p,const std::string& v){p.couplingPort=integer(v);}));
            ro("Host address","127.0.0.1");ro("Protocol","Modbus TCP");ro("Tags",std::to_string(offline.plcTags.size()));
        }else if(distributionEditor){
            // As in SIMIT: the host when nothing is selected, the PLC instance when one is.
            if(auto* s=selectedDistributionStation()){ro("Name",s->name);ro("Simatic project name",s->project);ro("Simatic station name",s->name);ro("Simatic project path","");ro("Instance number (VC)","1");ro("Managed by HydraSIM","No");ro("Instance name",s->name);}
            else{ro("Host address",hostAddress());ro("Communication interface","TCPIP");}
        }else if(scriptEditor&&!scriptShown.empty()){
            const auto t=scriptText();std::vector<std::string> slices;for(int k=1;k<=8;++k)slices.push_back(std::to_string(k)+" ("+num(offline.slices[size_t(k-1)]*1000)+" ms)");
            ro("Name",scriptShown);ed("Time slice",slices[size_t(scriptCycle(t)-1)],pick(L"",slices[size_t(scriptCycle(t)-1)],slices),[this](const std::string& v){setScriptProperty(std::stoi(v),-1);});
            ed("Block interface",scriptBlocksGui(t)?"Yes":"No",pick(L"",scriptBlocksGui(t)?"Yes":"No",{"Yes","No"}),[this](const std::string& v){setScriptProperty(0,v=="Yes"?1:0);});
            ro("State",online.script==scriptShown?online.scriptStatus:std::string("Not started"));if(online.script==scriptShown&&!online.scriptError.empty())ro("Error",online.scriptError);
        }else if(hardwareEditor&&shownStation()&&selectedHwSignal()){
            // SIMIT coupling editor: properties of the selected signal (manual 2.15).
            const auto* g=selectedHwSignal();const std::string station=shownStation()->name,address=g->address;PlcAddress a;parsePlcAddress(address,a);const bool input=a.area=='I';
            std::string kind=g->type;for(auto& c:kind)c=char(std::toupper(static_cast<unsigned char>(c)));const bool analog=kind=="WORD"||kind=="INT";const bool binary=a.width==1;
            auto edit=[this,station,address](auto fn){return [this,station,address,fn](const std::string& v){syncDraft();auto p=offline;for(auto& st:p.stations)if(st.name==station)for(auto& x:st.signals)if(x.address==address)fn(x,v);commit(p);refreshHardware();pushSignalProperties();};};
            auto yesNo=[](bool b){return std::string(b?"Yes":"No");};
            ro("Symbol name",g->symbol);ro("Address",g->address);ro("Data type",g->type);ro("Comment",g->comment);
            if(input)ed("Default",g->hasDefault?(binary?yesNo(g->defaultValue!=0):num(g->defaultValue)):"",binary?pick(L"","",{"","Yes","No"}):FormField(L"",""),edit([binary](PlcSignal& x,const std::string& v){x.hasDefault=!v.empty();x.defaultValue=v.empty()?0:binary?double(v=="Yes"):number(v);}));
            ed("Fixed",yesNo(g->fixed),pick(L"",yesNo(g->fixed),{"Yes","No"}),edit([](PlcSignal& x,const std::string& v){x.fixed=v=="Yes";}));
            ed("Fixed value",binary?yesNo(g->fixValue!=0):num(g->fixValue),binary?pick(L"",yesNo(g->fixValue!=0),{"Yes","No"}):FormField(L"",""),edit([binary](PlcSignal& x,const std::string& v){x.fixValue=binary?double(v=="Yes"):number(v);}));
            if(analog){std::vector<std::string> names;for(int t=0;t<(input?scalingTypeCount:4);++t)names.push_back(scalingType(t).name);
                ed("Scaling",scalingType(g->scaling).name,pick(L"",scalingType(g->scaling).name,names),edit([](PlcSignal& x,const std::string& v){for(int t=0;t<scalingTypeCount;++t)if(v==scalingType(t).name){setScaling(x,t);return;}throw Error("Unknown scaling type");}));
                if(g->scaling>=1&&g->scaling<=3){ed("Lower physical value",num(g->physLow),FormField(L"",""),edit([](PlcSignal& x,const std::string& v){x.physLow=number(v);}));ed("Upper physical value",num(g->physHigh),FormField(L"",""),edit([](PlcSignal& x,const std::string& v){x.physHigh=number(v);}));}
                else if(g->scaling>3){ro("Lower physical value",num(g->physLow));ro("Upper physical value",num(g->physHigh));}
                if(g->scaling==3){ed("Lower raw value",num(g->rawLow),FormField(L"",""),edit([](PlcSignal& x,const std::string& v){x.rawLow=number(v);if(x.rawLow==x.rawHigh)throw Error("Raw values must differ");}));ed("Upper raw value",num(g->rawHigh),FormField(L"",""),edit([](PlcSignal& x,const std::string& v){x.rawHigh=number(v);if(x.rawLow==x.rawHigh)throw Error("Raw values must differ");}));}
                else if(g->scaling>0){ro("Lower raw value",num(g->rawLow));ro("Upper raw value",num(g->rawHigh));}}
            if(!binary){ed("Limiting",yesNo(g->limit),pick(L"",yesNo(g->limit),{"Yes","No"}),edit([](PlcSignal& x,const std::string& v){x.limit=v=="Yes";}));
                if(g->limit){ed("Lower limit",num(g->limitLow),FormField(L"",""),edit([](PlcSignal& x,const std::string& v){const double y=number(v);if(y>x.limitHigh)throw Error("Lower limit above upper limit");x.limitLow=y;}));ed("Upper limit",num(g->limitHigh),FormField(L"",""),edit([](PlcSignal& x,const std::string& v){const double y=number(v);if(y<x.limitLow)throw Error("Upper limit below lower limit");x.limitHigh=y;}));}
                ed("Unit",g->unit,FormField(L"",""),edit([](PlcSignal& x,const std::string& v){if(v.find('"')!=std::string::npos)throw Error("Units cannot contain quotes");x.unit=v;}));}
        }else if(hardwareEditor&&shownStation()){
            auto* s=shownStation();ro("Time slice","2");ro("Mnemonic","I/Q");ro("Simatic project name",s->project);ro("Simatic station name",s->name);ro("Simatic project path","");
            ro("CPU",s->cpu);ro("Order number",s->order);ro("Signals",std::to_string(s->signals.size()));
        }else if(auto* s=shownStation()){
            const bool classic=s->order.rfind("6ES7 3",0)==0||s->order.rfind("6ES7 4",0)==0;
            ro("Name",s->name);ro("Family",s->family);ro("CPU",s->cpu);ro("Order number",s->order);ro("IP address",s->ip);ro("Subnet mask",s->mask);ro("Router",s->gateway);ro("Project",s->project);
            ro("Signals",std::to_string(s->signals.size()));ro("Simulated by",classic?"S7-PLCSIM V5.x (S7ProSim)":"Not supported yet");ro("Link",s7&&s7->running()?wtextNarrow(wide(s7->status())):"Starts with the simulation");
        }else ro("Station","No hardware imported");
        return rows;
    }
    // Choices for an input or output's Value/signal cell: constant, existing tags, or a signal of an imported station.
    FormField signalField(const Object& o,const PropertyRow& row){
        const unsigned role=row.group==1?input:output;const auto dir=role==input?Direction::command:Direction::feedback;const char area=role==input?'Q':'I';
        FormField f(L"Value/signal","-");f.choices.emplace_back("-","None (constant)");
        for(const auto& t:offline.plcTags){if(t.mapping.direction!=dir)continue;const bool mine=tagBound(t)&&t.mapping.object==o.id&&t.mapping.name==row.name&&t.mapping.role==role;if(tagBound(t)&&!mine)continue;
            f.choices.emplace_back("tag:"+t.symbol,(t.station.empty()?offline.couplingName:t.station)+" | "+t.symbol+(t.source.empty()?"":" ("+t.source+")"));if(mine)f.value="tag:"+t.symbol;}
        for(const auto& s:offline.stations)for(const auto& g:s.signals){PlcAddress a;if(!parsePlcAddress(g.address,a)||a.area!=area)continue;
            if(std::any_of(offline.plcTags.begin(),offline.plcTags.end(),[&](const auto& t){return t.station==s.name&&t.source==g.address;}))continue;
            f.choices.emplace_back("hw:"+s.name+"\t"+g.address,s.name+" | "+(g.symbol.empty()?g.address:g.symbol+" ("+g.address+")"));}
        return f;
    }
    PlcTag stationTag(const Plant& p,const PlcStation& station,const PlcSignal& g){
        PlcAddress a;if(!parsePlcAddress(g.address,a)||a.area=='M')throw Error("Only inputs and outputs can be coupled");
        std::string kind=g.type;for(auto& c:kind)c=char(std::toupper(static_cast<unsigned char>(c)));
        const auto type=a.width==1?RegisterType::boolean:a.width==32?(kind=="REAL"?RegisterType::real32:kind=="DINT"||kind=="TIME"?RegisterType::int32:RegisterType::uint32):kind=="INT"?RegisterType::int16:RegisterType::uint16;
        std::string symbol=g.symbol.empty()?g.address:g.symbol;for(auto& c:symbol)if(!std::isalnum(static_cast<unsigned char>(c))||static_cast<unsigned char>(c)>127)c='_';
        if(!std::isalpha(static_cast<unsigned char>(symbol.front())))symbol="S_"+symbol;if(symbol.size()>56)symbol.resize(56);
        const auto base=symbol;for(unsigned n=2;std::any_of(p.plcTags.begin(),p.plcTags.end(),[&](const auto& t){return t.symbol==symbol;});++n)symbol=base+"_"+std::to_string(n);
        const auto direction=a.area=='Q'?Direction::command:Direction::feedback;unsigned next=0;for(const auto& t:p.plcTags)if(t.mapping.direction==direction)next=std::max(next,t.mapping.address+registerWidth(t.mapping.type));
        return {symbol,Mapping{"-","-",direction,type,next,direction==Direction::command?unsigned(input):unsigned(output)},station.name,g.address,0,0};
    }
    void assignSignal(Plant& p,const std::string& object,const std::string& field,unsigned role,const std::string& choice){
        for(const auto& t:p.plcTags)if(tagBound(t)&&t.mapping.object==object&&t.mapping.name==field&&t.mapping.role==role){unbindEngineeringTag(p,library,t.symbol);break;}
        if(choice=="-")return;std::string symbol;
        if(choice.rfind("tag:",0)==0)symbol=choice.substr(4);
        else if(choice.rfind("hw:",0)==0){const auto tab=choice.find('\t');const auto station=choice.substr(3,tab-3),address=choice.substr(tab+1);
            auto s=std::find_if(p.stations.begin(),p.stations.end(),[&](const auto& x){return x.name==station;});if(s==p.stations.end())throw Error("Station no longer exists");
            auto g=std::find_if(s->signals.begin(),s->signals.end(),[&](const auto& x){return x.address==address;});if(g==s->signals.end())throw Error("Signal no longer exists");
            auto t=stationTag(p,*s,*g);symbol=t.symbol;p.plcTags.push_back(std::move(t));}
        bindPlcTag(p,library,symbol,object,field,role);
    }
    // ---- HydraDEV laid out as the SIMIT component type editor (CTE) ----
    static constexpr int PG_GENERAL=0,PG_CONNECTORS=1,PG_PARAMETER=2,PG_STATES=3,PG_INIT=4,PG_CYCLIC=5,PG_DATARECORD=6,PG_FUNCTIONS=7,PG_TOPOLOGY=8,PG_BASIC=9,PG_LINK=10,PG_WINDOW=11,PG_DOC_DE=12,PG_DOC_EN=13,PG_RAW=14,PG_COUNT=15;
    static const wchar_t* pageName(int p){static const wchar_t* n[]={L"General",L"Connectors",L"Parameter",L"States",L"Initialization",L"Cyclic calculation",L"Data record handler",L"Functions",L"Topology",L"Basic symbol",L"Link",L"Operating window",L"German",L"English",L"Component definition"};return n[std::clamp(p,0,PG_COUNT-1)];}
    static ui::TreeIcon pageIcon(int p){return p==PG_GENERAL?ui::TreeIcon::settings:p<=PG_STATES?ui::TreeIcon::table:p<=PG_TOPOLOGY||p==PG_RAW?ui::TreeIcon::code:p==PG_WINDOW?ui::TreeIcon::window:p<=PG_LINK?ui::TreeIcon::chart:ui::TreeIcon::folder;}
    bool gridPage()const{return devPage==PG_CONNECTORS||devPage==PG_PARAMETER||devPage==PG_STATES;}
    bool codePage()const{return devPage==PG_INIT||devPage==PG_CYCLIC||devPage==PG_FUNCTIONS;}
    bool symbolPage()const{return devPage==PG_BASIC||devPage==PG_LINK||devPage==PG_WINDOW;}
    bool docPage()const{return devPage==PG_DOC_DE||devPage==PG_DOC_EN;}
    bool paramSecondary=false;std::string behaviour,devRootName,devFormKey,docKey;int shownSection=-1;HWND docEdit{},devCard{},devSignals{},devSigName{},devSigType{},devSigReset{},devNote{};std::vector<HWND> devForm,rowTools,codeTools;std::map<HTREEITEM,std::function<void()>> devCardActions;
    HWND fName{},fVersion{},fKind{},fLanguage{},fFamily{},fLocation{},fUid{},fExtendible{},fConnector{},fRate{},fChanges{};
    struct DevRow{std::string role,name;bool group=false;};std::vector<DevRow> devRows;
    static std::string escapeLines(std::string s){std::string r;for(size_t i=0;i<s.size();++i){if(s[i]=='\r')continue;if(s[i]=='\n')r+="\\n";else if(s[i]=='\\')r+="\\\\";else r+=s[i];}return r;}
    static std::string unescapeLines(const std::string& s){std::string r;for(size_t i=0;i<s.size();++i){if(s[i]=='\\'&&i+1<s.size()){if(s[i+1]=='n'){r+="\r\n";++i;continue;}if(s[i+1]=='\\'){r+='\\';++i;continue;}}r+=s[i];}return r;}
    std::optional<Definition> devDefinition()const{try{return parseDefinition(text(editor),path.empty()?fs::path():path.parent_path());}catch(const std::exception&){return std::nullopt;}}
    // Behaviour sections: "//#section <name>" markers split one C++ file into the CTE's code pages.
    static const char* sectionOf(int page){return page==PG_INIT?"Initialization":page==PG_CYCLIC?"Cyclic calculation":page==PG_FUNCTIONS?"Functions":nullptr;}
    static bool sectioned(const std::string& c){return c.find("//#section ")!=std::string::npos;}
    static std::pair<size_t,size_t> sectionSpan(const std::string& c,const char* name,bool bodyOnly){
        const auto mark=c.find(std::string("//#section ")+name);if(mark==std::string::npos)return {std::string::npos,std::string::npos};
        size_t start=c.find('\n',mark);start=start==std::string::npos?c.size():start+1;size_t end=c.find("//#section ",start);if(end==std::string::npos)end=c.find("//#end",start);if(end==std::string::npos)end=c.size();
        if(!bodyOnly)return {start,end};
        auto open=c.find('{',start);if(open==std::string::npos||open>=end)return {start,end};auto line=c.find('\n',open);if(line==std::string::npos||line>=end)return {start,end};
        auto close=c.rfind('}',end);if(close==std::string::npos||close<=line)return {start,end};while(close>line&&c[close-1]!='\n')--close;return {line+1,close};
    }
    std::string fullSource()const{if(!source)return {};auto shown=text(source);if(shownSection<0)return shownSection==-2?behaviour:shown;
        auto [a,b]=sectionSpan(behaviour,sectionOf(shownSection),shownSection!=PG_FUNCTIONS&&!simitCode());if(a==std::string::npos)return behaviour;if(!shown.empty()&&shown.back()!='\n')shown+="\r\n";std::string next=behaviour;next.replace(a,b-a,shown);return next;}
    void showSection(int page){
        if(!source)return;behaviour=fullSource();
        if(page==PG_INIT||page==PG_CYCLIC||page==PG_FUNCTIONS){
            if(sectioned(behaviour)){auto [a,b]=sectionSpan(behaviour,sectionOf(page),page!=PG_FUNCTIONS&&!simitCode());if(a!=std::string::npos){shownSection=page;put(source,behaviour.substr(a,b-a));SendMessageW(source,EM_SETREADONLY,FALSE,0);codeEditor.dirty();return;}}
            if(page==PG_CYCLIC){shownSection=-1;put(source,behaviour);SendMessageW(source,EM_SETREADONLY,FALSE,0);codeEditor.dirty();return;}
            shownSection=-2;put(source,std::string("// This behaviour is one C++ file without CTE sections.\r\n// Edit it on the Cyclic calculation page, or create the component with New to get\r\n// separate Functions, Initialization and Cyclic calculation pages.\r\n"));SendMessageW(source,EM_SETREADONLY,TRUE,0);codeEditor.dirty();return;}
        if(shownSection!=-1){shownSection=-1;put(source,behaviour);SendMessageW(source,EM_SETREADONLY,FALSE,0);}
    }
    void setSource(const std::string& code){if(!source)return;shownSection=-1;put(source,code);behaviour=code;if(codePage())showSection(devPage);}
    bool simitCode()const{auto d=devDefinition();return d&&d->language=="simit";}
    static std::string newBehaviour(const Definition& d){
        if(d.language=="simit")return joinSimitSections({"// FUNCTION Name (analog y) : (analog x)\n//   y = x;\n// END_FUNCTION\n","// Runs once when the simulation is initialized. Example: Level = 0.5;\n","// Runs every time slice. Example: Y = Gain * X;\n"});
        std::string code="namespace component_"+d.name+" {\n";
        if(d.kind=="signal")code+="//#section Functions\n// Helper functions shared by the initialization and the cyclic calculation.\n\n//#section Initialization\nvoid initialize(Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {\n    // Runs once when the simulation is initialized.\n}\n//#section Cyclic calculation\nvoid calculate(const Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {\n    // Runs every time slice.\n}\n//#end\n";
        else if(d.kind=="branch")code+="hydra::BranchLaw law(const Parameters&, const State&, const hydra::Context&) { return {0,0,0}; }\nvoid update(const Parameters&, State&, Outputs&, const hydra::Context&, double pA, double pB, double flow) {}\n";
        else{if(d.kind!="junction")code+="double pressure(const Parameters&, const State&, const hydra::Context&) { return 0; }\n";code+="void update(const Parameters&, State&, Outputs&, const hydra::Context&, double pressure, double netFlow) {}\n";}
        return code+"}\n";
    }
    void makeDevTree(){
        refreshingDev=true;TreeView_DeleteAllItems(devNav);devNodes.fill(nullptr);navMuted.clear();
        auto d=devDefinition();devRootName=d?d->name:std::string("Component");auto top=treeItem(devNav,TVI_ROOT,devRootName,ui::TreeIcon::component);
        auto leafAt=[&](HTREEITEM parent,int page){auto w=pageName(page);int n=WideCharToMultiByte(CP_UTF8,0,w,-1,nullptr,0,nullptr,nullptr);std::string s(size_t(std::max(0,n-1)),'\0');WideCharToMultiByte(CP_UTF8,0,w,-1,s.data(),n,nullptr,nullptr);devNodes[size_t(page)]=treeItem(devNav,parent,s,pageIcon(page));};
        auto folder=[&](const char* name){auto f=treeItem(devNav,top,name,ui::TreeIcon::folder);TreeView_SetItemState(devNav,f,TVIS_BOLD,TVIS_BOLD);return f;};
        leafAt(top,PG_GENERAL);leafAt(top,PG_CONNECTORS);leafAt(top,PG_PARAMETER);
        auto behavior=folder("Behavior");for(int p:{PG_STATES,PG_INIT,PG_CYCLIC,PG_DATARECORD,PG_FUNCTIONS,PG_TOPOLOGY})leafAt(behavior,p);navMuted.insert(devNodes[PG_DATARECORD]);navMuted.insert(devNodes[PG_TOPOLOGY]);
        auto visual=folder("Visualization");for(int p:{PG_BASIC,PG_LINK,PG_WINDOW})leafAt(visual,p);
        auto docs=folder("Documentation");leafAt(docs,PG_DOC_DE);leafAt(docs,PG_DOC_EN);
        for(auto a:{top,behavior,visual,docs})TreeView_Expand(devNav,a,TVE_EXPAND);
        if(devNodes[size_t(devPage)])TreeView_SelectItem(devNav,devNodes[size_t(devPage)]);refreshingDev=false;
    }
    void setDevPage(int page){
        if(page!=devPage){cardEnum.clear();cardConn.clear();}
        codeEditor.hide();finishCellEdit(true);applyDocEdit();const int next=std::clamp(page,0,PG_COUNT-1);
        if(source)showSection(next);devPage=next;devShown=true;if(std::find(devOpen.begin(),devOpen.end(),devPage)==devOpen.end())devOpen.push_back(devPage);
        if(int(cardNames().size())<=card)card=0;
        if(devNav&&devNodes[size_t(devPage)]){refreshingDev=true;TreeView_SelectItem(devNav,devNodes[size_t(devPage)]);refreshingDev=false;}
        devKey.clear();refreshDevGrid();devFormKey.clear();refreshDevForm();loadDocEdit();refreshDevCard();propertyRows.clear();if(inspector)ListView_DeleteAllItems(inspector);
        relayout();refreshInspector();if(devPreview)InvalidateRect(devPreview,nullptr,FALSE);
    }
    std::string devView()const{return devPage==PG_LINK?"link":devPage==PG_WINDOW?"window":"basic";}
    // Grids: Connectors, Parameter (primary / secondary) and States with SIMIT's columns.
    static std::string connectionType(const Var& v){if(!v.ctype.empty())return v.ctype;if(v.accepts.empty())return "analog";std::string r;for(auto& t:v.accepts)r+=(r.empty()?"":"/")+std::string(t=="float"?"analog":t=="bool"?"binary":t=="int32"?"integer":t=="line"?"PIPE (line)":t);return r;}
    static std::string fromConnectionType(const std::string& t){return t=="analog"?"float":t=="binary"?"bool":t=="integer"?"int32":t=="PIPE (line)"?"line":t;}
    static std::string paramType(const Var& v){if(!v.dtype.empty())return v.dtype;return !v.choices.empty()?"enumeration":v.min==0&&v.max==1?"binary":"analog";}
    static std::string stateType(const Var& v){if(!v.dtype.empty())return v.dtype;return v.min==0&&v.max==1?"binary":"analog";}
    static bool textual(const Var& v){return v.dtype=="text"||v.dtype=="characteristic";}
    // Data types offered by the CTE: basic types plus this component's enumeration types.
    static std::vector<std::string> dataTypes(const Definition& d,bool parameter){std::vector<std::string> r{"analog","binary","integer","byte"};if(parameter)for(const char* t:{"dimension","text","characteristic"})r.push_back(t);for(const auto& e:d.enums)r.push_back(e.first);return r;}
    static std::vector<std::string> connectionTypes(const Definition& d){std::vector<std::string> r{"analog","binary","integer","word","dword","PIPE (line)"};for(const auto& t:d.connectionTypes)r.push_back(t.name);return r;}
    static void setDataType(const Definition& d,Var& x,const std::string& t){
        const bool wasBinary=x.min==0&&x.max==1;x.choices.clear();x.dtype.clear();
        auto e=std::find_if(d.enums.begin(),d.enums.end(),[&](auto& y){return y.first==t;});
        if(e!=d.enums.end()){x.choices=e->second;x.min=0;x.max=double(e->second.size()-1);x.def=std::clamp(std::floor(x.def),0.0,x.max);x.dtype=t;return;}
        auto widen=[&]{if(wasBinary||x.min>=0&&x.max<=256){x.min=-1e100;x.max=1e100;}};
        if(t=="binary"){x.min=0;x.max=1;x.def=x.def!=0;x.dtype="binary";}
        else if(t=="integer"){widen();x.def=std::floor(x.def);x.dtype="integer";}
        else if(t=="byte"){x.min=0;x.max=255;x.def=std::clamp(std::floor(x.def),0.0,255.0);x.dtype="byte";}
        else if(t=="dimension"){x.min=1;x.max=256;x.def=std::clamp(std::floor(x.def),1.0,256.0);x.dtype="dimension";}
        else if(t=="text"||t=="characteristic"){x.min=x.max=x.def=0;x.dtype=t;x.online=false;}
        else{if(wasBinary){x.min=-1e100;x.max=1e100;}}
    }
    // Enumeration and connection types selected in the task card are edited in the Properties pane.
    std::string cardEnum,cardConn;
    static std::string signalList(const ConnectionType& t,bool backward){std::string r;for(const auto& s:t.signals)if(s.backward==backward)r+=(r.empty()?"":", ")+s.type+" "+s.name;return r;}
    static std::vector<ConnectionSignal> parseSignalList(const std::string& text,bool backward){std::vector<ConnectionSignal> r;std::string item;std::istringstream all(text);
        while(std::getline(all,item,',')){std::istringstream w(item);std::string type,name;if(!(w>>type))continue;if(!(w>>name))throw Error("Signals are written as: type Name, type Name");if(type!="analog"&&type!="binary"&&type!="integer")throw Error("Signal types are analog, binary or integer");r.push_back({name,type,backward});}return r;}
    void selectCardType(bool enumeration,const std::string& name){if(devGrid)ListView_SetItemState(devGrid,-1,0,LVIS_SELECTED);cardEnum=enumeration?name:std::string();cardConn=enumeration?std::string():name;inspectorShown=true;relayout();refreshInspector();InvalidateRect(win,nullptr,FALSE);}
    void editEnumType(const std::string& name,const std::string& what,const std::string& value){
        auto d=devDefinition();if(!d)throw Error("Definition is not valid");auto e=std::find_if(d->enums.begin(),d->enums.end(),[&](auto& x){return x.first==name;});if(e==d->enums.end())throw Error("Enumeration type no longer exists");
        auto users=[&](auto fn){for(auto* list:{&d->params,&d->states})for(auto& v:*list)if(v.dtype==name)fn(v);};
        if(what=="name"){if(value.empty()||std::isdigit(std::uint8_t(value[0]))||value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)throw Error("Names use letters, digits and _");for(auto& x:d->enums)if(x.first==value&&&x!=&*e)throw Error("Enumeration type exists: "+value);users([&](Var& v){v.dtype=value;});e->first=value;cardEnum=value;}
        else if(what=="elements"){std::istringstream w(value);std::vector<std::string> els;std::string x;while(w>>x)els.push_back(x);if(els.empty())throw Error("An enumeration type needs at least one element");e->second=els;users([&](Var& v){setDataType(*d,v,name);});}
        else if(what=="delete"){if(value!="Yes")return;bool used=false;users([&](Var&){used=true;});if(used)throw Error("Enumeration type "+name+" is still used by a parameter or state");d->enums.erase(e);cardEnum.clear();}
        writeDefinition(*d);devKey.clear();refreshDevGrid();refreshDevCard();refreshInspector();trace.log(Severity::info,"Engineering","Updated enumeration type "+(what=="name"?value:name));
    }
    void editConnType(const std::string& name,const std::string& what,const std::string& value){
        auto d=devDefinition();if(!d)throw Error("Definition is not valid");auto t=std::find_if(d->connectionTypes.begin(),d->connectionTypes.end(),[&](auto& x){return x.name==name;});if(t==d->connectionTypes.end())throw Error("Connection type no longer exists");
        auto users=[&](auto fn){for(auto* list:{&d->inputs,&d->outputs})for(auto& v:*list)if(v.complex&&v.ctype==name)fn(v);};
        if(what=="name"){if(value.empty()||std::isdigit(std::uint8_t(value[0]))||value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)throw Error("Names use letters, digits and _");for(auto& x:d->connectionTypes)if(x.name==value&&&x!=&*t)throw Error("Connection type exists: "+value);users([&](Var& v){v.ctype=value;});t->name=value;cardConn=value;}
        else if(what=="uid")t->uid=value;
        else if(what=="multiple")t->multiple=value=="Yes";
        else if(what=="forward"||what=="backward"){auto keep=parseSignalList(signalList(*t,what=="forward"),what=="forward");auto fresh=parseSignalList(value,what=="backward");t->signals=what=="forward"?fresh:keep;for(auto& s:what=="forward"?keep:fresh)t->signals.push_back(s);if(t->signals.empty())throw Error("A connection type needs at least one signal");}
        else if(what=="delete"){if(value!="Yes")return;bool used=false;users([&](Var&){used=true;});if(used)throw Error("Connection type "+name+" is still used by a connector");d->connectionTypes.erase(t);cardConn.clear();}
        writeDefinition(*d);devKey.clear();refreshDevGrid();refreshDevCard();refreshInspector();trace.log(Severity::info,"Engineering","Updated connection type "+(what=="name"?value:name));
    }
    void newCardType(bool enumeration){
        auto d=devDefinition();if(!d)throw Error("Create the component first (Component > New)");std::string name;int n=1;
        if(enumeration){do name="Enumeration"+std::to_string(n++);while(std::any_of(d->enums.begin(),d->enums.end(),[&](auto& x){return x.first==name;}));d->enums.push_back({name,{"Off","On"}});}
        else{do name="ConnectionType"+std::to_string(n++);while(std::any_of(d->connectionTypes.begin(),d->connectionTypes.end(),[&](auto& x){return x.name==name;}));ConnectionType t;t.name=name;t.signals={{"Value","analog",false}};d->connectionTypes.push_back(t);}
        writeDefinition(*d);refreshDevCard();selectCardType(enumeration,name);trace.log(Severity::info,"Engineering","Created "+name);
    }
    int devColumns=-1;
    void setDevColumns(){
        if(!devGrid||devColumns==devPage)return;devColumns=devPage;while(ListView_DeleteColumn(devGrid,0)){}
        if(devPage==PG_CONNECTORS)listColumns(devGrid,{{L"",0},{L"Name",200},{L"Connection type",125},{L"Direction",125},{L"Number",150},{L"Default",120},{L"Unit",80}});
        else if(devPage==PG_PARAMETER)listColumns(devGrid,{{L"",0},{L"Name",200},{L"Data type",150},{L"Number",150},{L"Default",160},{L"Unit",80}});
        else listColumns(devGrid,{{L"",0},{L"Name",200},{L"State type",125},{L"Data type",125},{L"Number",150},{L"Default",120},{L"Unit",80}});
    }
    void refreshDevGrid(){
        if(!devGrid||!gridPage())return;setDevColumns();auto t=text(editor)+"|"+std::to_string(devPage)+(paramSecondary?"s":"p");if(t==devKey)return;devKey=t;
        SendMessageW(devGrid,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(devGrid);devRows.clear();int i=0;auto d=devDefinition();
        if(d){
            auto row=[&](const std::string& role,const Var& v,bool group,const std::string& name){devRows.push_back({role,name,group});setCell(devGrid,i,0,role);setCell(devGrid,i,1,name);
                const std::string number=group?(role=="input"?std::to_string(d->in.def)+" ("+std::to_string(d->in.min)+".."+std::to_string(d->in.max)+")":std::to_string(d->out.def)+" ("+std::to_string(d->out.min)+".."+std::to_string(d->out.max)+")"):"1";
                if(devPage==PG_CONNECTORS){setCell(devGrid,i,2,connectionType(v));setCell(devGrid,i,3,role=="input"?"IN":"OUT");setCell(devGrid,i,4,number);setCell(devGrid,i,5,num(v.def));setCell(devGrid,i,6,v.unit);}
                else if(devPage==PG_PARAMETER){setCell(devGrid,i,2,paramType(v));setCell(devGrid,i,3,number);setCell(devGrid,i,4,textual(v)?v.text:!v.choices.empty()?parameterDisplay(&v,v.def):v.min==0&&v.max==1?std::string(v.def!=0?"True":"False"):num(v.def));setCell(devGrid,i,5,v.unit);}
                else{setCell(devGrid,i,2,v.continuous?"Continuous":"Time-discrete");setCell(devGrid,i,3,stateType(v));setCell(devGrid,i,4,number);setCell(devGrid,i,5,num(v.def));setCell(devGrid,i,6,v.unit);}++i;};
            auto members=[&](const std::vector<Var>& vars,const std::string& role,const std::string& base){bool shown=false;for(auto& v:vars){if(!v.member.empty())continue;const bool member=!base.empty()&&v.name.rfind(base,0)==0&&v.name.size()>base.size()&&v.name.find_first_not_of("0123456789",base.size())==std::string::npos;if(member){if(!shown){row(role,v,true,base);shown=true;}continue;}row(role,v,false,v.name);}};
            if(devPage==PG_CONNECTORS){members(d->inputs,"input",d->variadicIn);members(d->outputs,"output",d->variadicOut);}
            else if(devPage==PG_PARAMETER){for(auto& v:d->params)if(v.secondary==paramSecondary)row("param",v,false,v.name);}
            else for(auto& v:d->states)row("state",v,false,v.name);
        }
        setCell(devGrid,i,0,"new");setCell(devGrid,i,1,"*");devRows.push_back({"new","",false});
        SendMessageW(devGrid,WM_SETREDRAW,TRUE,0);InvalidateRect(devGrid,nullptr,FALSE);
    }
    void addDevRow(){
        finishCellEdit(true);auto d=devDefinition();if(!d)throw Error("Create the component first (Component > New)");unsigned n=1;std::string name;
        auto used=[&](const std::string& x){for(const auto* list:{&d->params,&d->inputs,&d->outputs,&d->states})for(const auto& v:*list)if(v.name==x)return true;return false;};
        const char* base=devPage==PG_CONNECTORS?"Connector":devPage==PG_STATES?"State":"Parameter";do name=base+std::to_string(n++);while(used(name));
        Var v;v.name=name;if(devPage==PG_PARAMETER){v.secondary=paramSecondary;d->params.push_back(v);}else if(devPage==PG_STATES)d->states.push_back(v);else d->inputs.push_back(v);
        writeDefinition(*d);refreshDevGrid();for(int row=0;row<int(devRows.size());++row)if(devRows[size_t(row)].name==name){ListView_SetItemState(devGrid,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);PostMessageW(win,WM_APP+23,WPARAM(row),MAKELPARAM(1,0));break;}
        trace.log(Severity::info,"Engineering","Added "+name);
    }
    void moveDevRow(int step){
        const int row=ListView_GetNextItem(devGrid,-1,LVNI_SELECTED);if(row<0||size_t(row)>=devRows.size()||devRows[size_t(row)].role=="new")return;auto r=devRows[size_t(row)];auto d=devDefinition();if(!d)return;auto& list=variables(*d,r.role);
        auto it=std::find_if(list.begin(),list.end(),[&](const auto& v){return v.name==r.name;});if(it==list.end())return;
        if(step==0){if(r.group){(r.role=="input"?d->variadicIn:d->variadicOut).clear();std::erase_if(list,[&](const auto& v){return v.name.rfind(r.name,0)==0;});}else list.erase(it);writeDefinition(*d);refreshDevGrid();trace.log(Severity::info,"Engineering","Deleted "+r.name);return;}
        auto other=step<0?(it==list.begin()?list.end():std::prev(it)):std::next(it);if(other==list.end())return;std::iter_swap(it,other);writeDefinition(*d);refreshDevGrid();
        for(int i=0;i<int(devRows.size());++i)if(devRows[size_t(i)].name==r.name)ListView_SetItemState(devGrid,i,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    }
    void editVariableCell(int row,int column){
        finishCellEdit(true);if(row<0||size_t(row)>=devRows.size())return;const auto r=devRows[size_t(row)];if(r.role=="new"){addDevRow();return;}
        auto d=devDefinition();if(!d)return;auto& list=variables(*d,r.role);auto v=std::find_if(list.begin(),list.end(),[&](const auto& x){return r.group?x.name.rfind(r.name,0)==0:x.name==r.name;});if(v==list.end())return;
        FormField field(L"",r.name);std::string what;
        if(column==1){if(r.group)return;what="name";}
        else if(devPage==PG_CONNECTORS&&column==2){what="type";field=pick(L"",connectionType(*v),connectionTypes(*d));}
        else if(devPage==PG_STATES&&column==2){what="continuous";field=pick(L"",v->continuous?"Continuous":"Time-discrete",{"Time-discrete","Continuous"});}
        else if(devPage==PG_STATES&&column==3){what="dtype";field=pick(L"",stateType(*v),dataTypes(*d,false));}
        else if(devPage==PG_CONNECTORS&&column==3){if(r.group)return;what="direction";field=pick(L"",r.role=="input"?"IN":"OUT",{"IN","OUT"});}
        else if((devPage==PG_CONNECTORS&&column==5)||(devPage==PG_STATES&&column==5)||(devPage==PG_PARAMETER&&column==4)){what="default";if(textual(*v))field.value=v->text;else if(v->choices.empty())field.value=num(v->def);else field=parameterField(*v,v->def);}
        else if(devPage==PG_PARAMETER&&column==2){what="dtype";field=pick(L"",paramType(*v),dataTypes(*d,true));if(!v->choices.empty()&&v->dtype.empty())return;}
        else if((devPage!=PG_PARAMETER&&column==6)||(devPage==PG_PARAMETER&&column==5)){what="unit";field.value=v->unit;}
        else return;
        openCell(devGrid,row,column,field,r.name,[this,r,what](const std::string& value){applyDevVariable(r,what,value);});
    }
    void applyDevVariable(const DevRow& r,const std::string& what,const std::string& value){
        auto d=devDefinition();if(!d)throw Error("Definition is not valid");auto& list=variables(*d,r.role);
        auto v=std::find_if(list.begin(),list.end(),[&](const auto& x){return r.group?x.name.rfind(r.name,0)==0:x.name==r.name;});if(v==list.end())throw Error("Variable no longer exists");
        auto each=[&](auto fn){for(auto& x:list)if(r.group?x.name.rfind(r.name,0)==0:x.name==r.name)fn(x);};
        if(what=="name"){if(value.empty()||std::isdigit(std::uint8_t(value[0]))||value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)throw Error("Names use letters, digits and _");v->name=value;}
        else if(what=="type"){const bool complex=std::any_of(d->connectionTypes.begin(),d->connectionTypes.end(),[&](auto& c){return c.name==value;});const auto t=fromConnectionType(value);
            each([&](Var& x){x.complex=complex;x.ctype=complex?value:std::string();x.accepts={complex?std::string("float"):t};});}
        else if(what=="dtype"){if(r.role=="state"&&(value=="text"||value=="characteristic"||value=="dimension"))throw Error("States are analog, binary, integer, byte or an enumeration");setDataType(*d,*v,value);if(r.role=="state"&&v->continuous&&!v->dtype.empty())v->continuous=false;}
        else if(what=="continuous"){v->continuous=value=="Continuous";if(v->continuous&&!v->dtype.empty()&&v->dtype!="analog")throw Error("Only analog states can be continuous");}
        else if(what=="visible"){std::erase(d->quiet,v->name);if(value=="Hidden")d->quiet.push_back(v->name);}
        else if(what=="direction"){if((value=="IN")!=(r.role=="input")){Var moved=*v;list.erase(v);(value=="IN"?d->inputs:d->outputs).push_back(moved);}}
        else if(what=="default"&&textual(*v)){if(value.size()>4000||value.find_first_of("\r\n")!=std::string::npos)throw Error("Text values are one line of up to 4000 characters");v->text=value;}
        else if(what=="default"){const double x=number(value);each([&](Var& y){y.def=x;});}
        else if(what=="ptype"){if(value=="binary"){v->min=0;v->max=1;v->def=v->def!=0;}else if(v->min==0&&v->max==1){v->min=-1e100;v->max=1e100;}}
        else if(what=="unit")each([&](Var& x){x.unit=value;});
        else if(what=="comment")each([&](Var& x){x.comment=value;});
        else if(what=="online")v->online=value=="Yes";
        else if(what=="min")v->min=number(value);else if(what=="max")v->max=number(value);
        else if(what=="secondary")v->secondary=value=="Yes";
        else if(what=="choices"){std::istringstream words(value);std::vector<std::string> labels;std::string w;while(words>>w)labels.push_back(w);v->choices=labels;if(!labels.empty()){v->min=0;v->max=double(labels.size()-1);v->def=std::clamp(std::floor(v->def),0.0,v->max);}}
        writeDefinition(*d);devKey.clear();refreshDevGrid();refreshInspector();trace.log(Severity::info,"Engineering","Updated "+(what=="name"?value:r.name));
    }
    const DevRow* selectedDevRow()const{if(!devGrid||!gridPage())return nullptr;const int row=ListView_GetNextItem(devGrid,-1,LVNI_SELECTED);if(row<0||size_t(row)>=devRows.size()||devRows[size_t(row)].role=="new")return nullptr;return &devRows[size_t(row)];}
    // Properties of the selected row or page, as in the CTE's lower pane.
    std::vector<PropertyRow> devPageRows(){
        std::vector<PropertyRow> rows;auto d=devDefinition();if(!d)return rows;
        auto ro=[&](std::string n,std::string v){rows.push_back({std::move(n),std::move(v),"","","Read only"});};
        auto ed=[&](std::string n,std::string v,FormField f,std::function<void(const std::string&)> apply){f.value=v;rows.push_back({n,v,"","","Edit",0,-1,true});pageEdits.insert_or_assign(n,std::make_pair(std::move(f),std::move(apply)));};
        if(!cardEnum.empty()&&!selectedDevRow()){auto e=std::find_if(d->enums.begin(),d->enums.end(),[&](auto& x){return x.first==cardEnum;});
            if(e!=d->enums.end()){const auto name=e->first;std::string els;for(auto& x:e->second)els+=(els.empty()?"":" ")+x;
                auto apply=[this,name](const char* what){return [this,name,what](const std::string& value){editEnumType(name,what,value);};};
                ed("Enumeration type",name,FormField(L"",""),apply("name"));ed("Elements (value 0, 1, ...)",els,FormField(L"",""),apply("elements"));
                std::string users;for(auto* list:{&d->params,&d->states})for(auto& v:*list)if(v.dtype==name)users+=(users.empty()?"":", ")+v.name;ro("Used by",users.empty()?"-":users);
                ed("Delete enumeration type","No",pick(L"","No",{"No","Yes"}),apply("delete"));return rows;}
            cardEnum.clear();}
        if(!cardConn.empty()&&!selectedDevRow()){auto t=std::find_if(d->connectionTypes.begin(),d->connectionTypes.end(),[&](auto& x){return x.name==cardConn;});
            if(t!=d->connectionTypes.end()){const auto name=t->name;auto apply=[this,name](const char* what){return [this,name,what](const std::string& value){editConnType(name,what,value);};};
                ed("Connection type",name,FormField(L"",""),apply("name"));ed("UID",t->uid,FormField(L"",""),apply("uid"));
                ed("Multiple connections",t->multiple?"Yes":"No",pick(L"",t->multiple?"Yes":"No",{"Yes","No"}),apply("multiple"));
                ed("Forward signals",signalList(*t,false),FormField(L"",""),apply("forward"));ed("Backward signals",signalList(*t,true),FormField(L"",""),apply("backward"));
                std::string users;for(auto* list:{&d->inputs,&d->outputs})for(auto& v:*list)if(v.complex&&v.ctype==name)users+=(users.empty()?"":", ")+v.name;ro("Used by",users.empty()?"-":users);
                ed("Delete connection type","No",pick(L"","No",{"No","Yes"}),apply("delete"));return rows;}
            cardConn.clear();}
        if(auto* r=selectedDevRow()){auto& list=variables(*d,r->role);auto v=std::find_if(list.begin(),list.end(),[&](const auto& x){return r->group?x.name.rfind(r->name,0)==0:x.name==r->name;});if(v==list.end())return rows;const DevRow row=*r;
            auto apply=[this,row](const char* what){return [this,row,what](const std::string& value){applyDevVariable(row,what,value);};};
            if(devPage==PG_PARAMETER){ed("Modifiable online",v->online?"Yes":"No",pick(L"",v->online?"Yes":"No",{"Yes","No"}),apply("online"));
                if(v->choices.empty()){ed("Minimum",num(v->min),FormField(L"",""),apply("min"));ed("Maximum",num(v->max),FormField(L"",""),apply("max"));}
                std::string labels;for(auto& c:v->choices)labels+=(labels.empty()?"":" ")+c;ed("Enumeration labels",labels,FormField(L"",""),apply("choices"));
                ed("Secondary",v->secondary?"Yes":"No",pick(L"",v->secondary?"Yes":"No",{"Yes","No"}),apply("secondary"));}
            if(devPage==PG_CONNECTORS){ro("Direction",r->role=="input"?"IN":"OUT");ro("Number",r->group?"Extendible connector":"1");ed("Connection type",connectionType(*v),pick(L"",connectionType(*v),connectionTypes(*d)),apply("type"));
                const bool hidden=std::find(d->quiet.begin(),d->quiet.end(),v->name)!=d->quiet.end();ed("Default visibility",hidden?"Hidden":"Visible",pick(L"",hidden?"Hidden":"Visible",{"Visible","Hidden"}),apply("visible"));
                if(v->complex)if(auto t=std::find_if(d->connectionTypes.begin(),d->connectionTypes.end(),[&](auto& c){return c.name==v->ctype;});t!=d->connectionTypes.end()){std::string sig;for(auto& s:t->signals)sig+=(sig.empty()?"":", ")+v->name+"."+s.name+((s.backward==(r->role=="output"))?" (in)":" (out)");ro("Signals",sig);}}
            if(devPage==PG_STATES){ed("State type",v->continuous?"Continuous":"Time-discrete",pick(L"",v->continuous?"Continuous":"Time-discrete",{"Time-discrete","Continuous"}),apply("continuous"));ed("Data type",stateType(*v),pick(L"",stateType(*v),dataTypes(*d,false)),apply("dtype"));}
            if(devPage==PG_PARAMETER)ed("Data type",paramType(*v),pick(L"",paramType(*v),dataTypes(*d,true)),apply("dtype"));
            if(textual(*v)){ed(v->dtype=="text"?"Default text":"Characteristic (x y; x y ...)",v->text,FormField(L"",""),apply("default"));ed("Unit",v->unit,FormField(L"",""),apply("unit"));ed("Comment",v->comment,FormField(L"",""),apply("comment"));return rows;}
            ed("Default",num(v->def),FormField(L"",""),apply("default"));ed("Unit",v->unit,FormField(L"",""),apply("unit"));ed("Comment",v->comment,FormField(L"",""),apply("comment"));
            return rows;}
        if(codePage()||devPage==PG_DATARECORD||devPage==PG_TOPOLOGY){ro("Highlight syntax","Yes");ro("Language",simitCode()?"SIMIT behavior description (translated to C++20)":"C++20 (HydraSIM component SDK)");return rows;}
        if(devPage==PG_BASIC){auto size=[this](bool height){return [this,height](const std::string& value){auto d=devDefinition();if(!d)return;const double v=number(value);if(v<10||v>2000)throw Error("Size 10 to 2000");if(d->width<=0)d->width=100;if(d->height<=0)d->height=65;(height?d->height:d->width)=v;writeDefinition(*d);refreshInspector();};};
            ed("Width",num(d->width>0?d->width:100),FormField(L"",""),size(false));ed("Height",num(d->height>0?d->height:65),FormField(L"",""),size(true));ro("Show connector names","No");ro("Scale","1 pix : 1 mm");return rows;}
        if(devPage==PG_LINK){ro("Width","52");ro("Height","24");return rows;}
        if(devPage==PG_WINDOW){ro("Width","360");ro("Height","240");return rows;}
        return rows;
    }
    // General page: a form like the CTE's Administration / Specifics / Change comments.
    void refreshDevForm(){
        if(!fName||devPage!=PG_GENERAL)return;auto key=text(editor);if(key==devFormKey)return;for(auto h:devForm)if(GetFocus()==h)return;devFormKey=key;auto d=devDefinition();if(!d)return;
        put(fName,d->name);put(fVersion,d->version);SendMessageW(fKind,CB_SELECTSTRING,WPARAM(-1),reinterpret_cast<LPARAM>(wide(d->kind).c_str()));SendMessageW(fLanguage,CB_SETCURSEL,d->language=="simit"?0:1,0);
        put(fFamily,path.empty()?std::string("User components"):path.parent_path().parent_path().filename().string());put(fLocation,path.empty()?std::string("Not saved yet"):path.string());
        {std::uint32_t h=2166136261u;for(char c:d->name+d->version)h=(h^std::uint8_t(c))*16777619u;char b[32];std::snprintf(b,sizeof(b),"h_%08x",unsigned(h));put(fUid,b);}
        const bool ext=!d->variadicIn.empty()||!d->variadicOut.empty();put(fExtendible,ext?"Yes":"No");put(fConnector,d->variadicIn.empty()?d->variadicOut:d->variadicIn);put(fRate,std::to_string(d->rate));put(fChanges,unescapeLines(d->changes));
    }
    void applyDevForm(){
        auto d=devDefinition();if(!d)return;const auto before=serializeDefinition(*d);
        d->name=text(fName);d->version=text(fVersion);const auto k=SendMessageW(fKind,CB_GETCURSEL,0,0);static const char* kinds[]={"signal","branch","boundary","tank","junction"};if(k>=0&&k<5)d->kind=kinds[k];
        {const auto lang=SendMessageW(fLanguage,CB_GETCURSEL,0,0);if(lang==0||lang==1){d->language=lang==0?"simit":"cpp";if(d->language=="simit"&&d->kind!="signal")d->language="cpp";d->source=fs::path(d->source).stem().string()+(d->language=="simit"?".simit":".hpp");}}
        try{const int r=integer(text(fRate));if(r<1||r>1000)throw Error("Cycle multiple 1 to 1000");d->rate=unsigned(r);}catch(const std::exception& e){lastError=e.what();}
        d->changes=escapeLines(text(fChanges));if(serializeDefinition(*d)==before)return;
        {auto old=devDefinition();if(old&&old->name!=d->name&&source){auto code=fullSource();const auto from="component_"+old->name,to="component_"+d->name;bool changed=false;
            for(size_t at=0;(at=code.find(from,at))!=std::string::npos;){const size_t end=at+from.size();const bool word=(at==0||!(std::isalnum(std::uint8_t(code[at-1]))||code[at-1]=='_'))&&(end>=code.size()||!(std::isalnum(std::uint8_t(code[end]))||code[end]=='_'));if(word){code.replace(at,from.size(),to);at+=to.size();changed=true;}else at=end;}
            if(changed)setSource(code);}}
        {auto old=devDefinition();if(old&&old->language!=d->language){auto code=fullSource(),fresh=newBehaviour(*old);std::string a,b;for(char ch:code)if(ch!='\r')a+=ch;for(char ch:fresh)if(ch!='\r')b+=ch;
            if(a==b)setSource(newBehaviour(*d));else{lastError="Behavior language changed: the existing code was kept and has to be rewritten in "+std::string(d->language=="simit"?"SIMIT syntax":"C++");trace.log(Severity::warning,"Engineering",lastError);}}}
        {auto old=devDefinition();if(old&&old->language==d->language&&(old->kind!=d->kind||old->name!=d->name)){auto code=fullSource(),fresh=newBehaviour(*old);for(auto& ch:fresh)(void)ch;std::string a,b;for(char ch:code)if(ch!='\r')a+=ch;for(char ch:fresh)if(ch!='\r')b+=ch;
            if(a==b){if((d->kind=="tank"||d->kind=="junction")&&d->in.max==0){d->in={1,0,16};d->out={1,1,16};}setSource(newBehaviour(*d));}}}
        try{writeDefinition(*d);devFormKey=text(editor);if(d->name!=devRootName)makeDevTree();trace.log(Severity::info,"Engineering","Updated component "+d->name);}catch(const std::exception& e){lastError=e.what();trace.log(Severity::error,"Engineering",e.what());}
    }
    void loadDocEdit(){if(!docEdit||!docPage())return;auto d=devDefinition();if(!d)return;docKey=std::to_string(devPage);put(docEdit,unescapeLines(devPage==PG_DOC_DE?d->docGerman:d->description));}
    void applyDocEdit(){if(!docEdit||docKey.empty())return;const int page=std::stoi(docKey);auto d=devDefinition();if(!d)return;auto value=escapeLines(text(docEdit));auto& field=page==PG_DOC_DE?d->docGerman:d->description;if(field==value)return;
        if(page==PG_DOC_EN&&value.size()>1000)value.resize(1000);field=value;try{writeDefinition(*d);}catch(const std::exception& e){lastError=e.what();}}
    // Right-hand cards of the CTE.
    void refreshDevCard(){
        if(!devCard)return;auto names=cardNames();const auto name=names[size_t(std::clamp(card,0,int(names.size())-1))];
        SendMessageW(devCard,WM_SETREDRAW,FALSE,0);TreeView_DeleteAllItems(devCard);devCardActions.clear();auto d=devDefinition();
        auto section=[&](const char* title){auto n=treeItem(devCard,TVI_ROOT,title,ui::TreeIcon::folder);return n;};
        auto item=[&](HTREEITEM parent,const std::string& label,ui::TreeIcon icon,std::function<void()> act={}){auto n=treeItem(devCard,parent,label,icon);if(act)devCardActions[n]=std::move(act);return n;};
        auto applyToRow=[this](const char* what,std::string value){return [this,what,value]{if(auto* r=selectedDevRow()){applyDevVariable(*r,what,value);}else{MessageBeep(MB_ICONWARNING);changeCaption(status,L"Select a row in the table first");}};};
        if(name==L"Connection types"){auto basic=section("Basic connection types");auto b=item(basic,"BASIC",ui::TreeIcon::count);TreeView_SetItemState(devCard,b,TVIS_BOLD,TVIS_BOLD);
            for(const char* t:{"analog","binary","integer","word","dword"})item(b,t,ui::TreeIcon::component,applyToRow("type",t));
            auto f=item(basic,"FLOWNET",ui::TreeIcon::count);TreeView_SetItemState(devCard,f,TVIS_BOLD,TVIS_BOLD);item(f,"PIPE (line)",ui::TreeIcon::component,applyToRow("type","PIPE (line)"));
            auto user=section("User connection types");item(user,"New connection type",ui::TreeIcon::component,[this]{newCardType(false);});
            if(d)for(const auto& t:d->connectionTypes){const auto name=t.name;auto n=item(user,name+(t.uid.empty()?"":"  ("+t.uid+")"),ui::TreeIcon::count,[this,name]{if(devPage==PG_CONNECTORS&&selectedDevRow()){auto r=*selectedDevRow();applyDevVariable(r,"type",name);}else selectCardType(false,name);});
                for(const auto& s:t.signals)item(n,std::string(s.backward?"backward  ":"forward  ")+s.type+"  "+s.name,ui::TreeIcon::component,[this,name]{selectCardType(false,name);});}
            section("From component types");}
        else if(name==L"Enumeration types"){auto basic=section("Basic enumeration types");std::set<std::string> seen;
            for(const auto& [type,def]:loadLibrary(root/"Libraries"))for(const auto& p:def.params)if(!p.choices.empty()){std::string labels;for(auto& c:p.choices)labels+=(labels.empty()?"":" ")+c;if(!seen.insert(labels).second)continue;item(basic,p.name+" ("+labels+")",ui::TreeIcon::table,applyToRow("choices",labels));}
            auto user=section("User enumeration types");item(user,"New enumeration type",ui::TreeIcon::table,[this]{newCardType(true);});
            if(d)for(const auto& [ename,els]:d->enums){std::string labels;for(auto& c:els)labels+=(labels.empty()?"":" ")+c;const auto name=ename;
                item(user,name+" ("+labels+")",ui::TreeIcon::table,[this,name]{if((devPage==PG_PARAMETER||devPage==PG_STATES)&&selectedDevRow()){auto r=*selectedDevRow();applyDevVariable(r,"dtype",name);}else selectCardType(true,name);});}
            if(d)for(const auto& p:d->params)if(!p.choices.empty()&&p.dtype.empty()){std::string labels;for(auto& c:p.choices)labels+=(labels.empty()?"":" ")+c;item(user,p.name+" ("+labels+")",ui::TreeIcon::table,applyToRow("choices",labels));}}
        else if(name==L"Graphic"){auto tools=section("Graphic tools");for(const char* t:{"Text","Line","Rectangle","Ellipsis","Polyline","Polygon","Ellipse arc","Bezier curve"})item(tools,t,ui::TreeIcon::chart,[this,t]{symbols.chooseTool(t);if(devPreview){SetFocus(devPreview);InvalidateRect(devPreview,nullptr,FALSE);}});section("Info");}
        else if(name==L"Controls"){auto controls=section("Controls");item(controls,"Input / output field",ui::TreeIcon::window,[this]{command(DEVVIEWADD);});item(controls,"Connector anchors",ui::TreeIcon::component,[this]{command(DEVVIEWANCHOR);});item(controls,"Preview / test",ui::TreeIcon::window,[this]{command(DEVVIEWPREVIEW);});}
        else{auto basic=section("Basic components");std::map<std::string,HTREEITEM> folders;
            for(const auto& [type,def]:loadLibrary(root/"Libraries")){auto folder=def.directory.parent_path().filename().string();if(!folders.count(folder)){folders[folder]=item(basic,folder,ui::TreeIcon::count);TreeView_SetItemState(devCard,folders[folder],TVIS_BOLD,TVIS_BOLD);}
                const auto file=def.directory;item(folders[folder],type,ui::TreeIcon::component,[this,file]{if(!discardDraft())return;for(auto& f:fs::directory_iterator(file))if(f.path().extension()==".hcomp"){openComponent(f.path());break;}});}
            section("User components");section("Project components");}
        for(auto n=TreeView_GetRoot(devCard);n;n=TreeView_GetNextSibling(devCard,n))TreeView_Expand(devCard,n,TVE_EXPAND);
        SendMessageW(devCard,WM_SETREDRAW,TRUE,0);InvalidateRect(devCard,nullptr,FALSE);refreshDevSignals();
    }
    // Splits an older one-piece behaviour file into the CTE sections. Returns the input unchanged when the layout is unusual.
    static std::string withSections(const std::string& code,const Definition& d){
        if(d.language=="simit")return sectioned(code)?code:joinSimitSections(splitSimitSections(code));
        if(d.kind!="signal"||sectioned(code))return code;
        const std::string open="namespace component_"+d.name;auto ns=code.find(open);if(ns==std::string::npos)return code;auto body=code.find('{',ns);if(body==std::string::npos)return code;auto afterOpen=code.find('\n',body);if(afterOpen==std::string::npos)return code;++afterOpen;
        auto matching=[&](size_t brace)->size_t{int depth=0;for(size_t i=brace;i<code.size();++i){const char c=code[i];
            if(c=='/'&&i+1<code.size()&&code[i+1]=='/'){i=code.find('\n',i);if(i==std::string::npos)return std::string::npos;continue;}
            if(c=='/'&&i+1<code.size()&&code[i+1]=='*'){i=code.find("*/",i+2);if(i==std::string::npos)return std::string::npos;++i;continue;}
            if(c=='"'||c=='\''){for(++i;i<code.size()&&code[i]!=c;++i)if(code[i]=='\\')++i;continue;}
            if(c=='{')++depth;else if(c=='}'&&--depth==0)return i;}return std::string::npos;};
        const auto nsEnd=matching(body);if(nsEnd==std::string::npos)return code;
        auto function=[&](const char* head)->std::pair<size_t,size_t>{auto at=code.find(head,afterOpen);if(at==std::string::npos||at>nsEnd)return {std::string::npos,0};while(at>afterOpen&&code[at-1]!='\n')--at;
            auto brace=code.find('{',at);if(brace==std::string::npos||brace>nsEnd)return {std::string::npos,0};auto close=matching(brace);if(close==std::string::npos)return {std::string::npos,0};auto end=code.find('\n',close);end=end==std::string::npos||end>nsEnd?close+1:end+1;return {at,end};};
        const auto calc=function("void calculate(");if(calc.first==std::string::npos)return code;
        const auto init=function("void initialize(");
        for(size_t i=calc.second;i<nsEnd;++i)if(!std::isspace(std::uint8_t(code[i])))return code;
        if(init.first!=std::string::npos&&init.first>calc.first)return code;
        std::string functions=init.first==std::string::npos?code.substr(afterOpen,calc.first-afterOpen):code.substr(afterOpen,init.first-afterOpen)+code.substr(init.second,calc.first-init.second);
        const std::string initialize=init.first==std::string::npos?std::string("void initialize(Inputs& in, Outputs& out, const Parameters& par, State& st, const hydra::Context& ctx) {\n    // Runs once when the simulation is initialized.\n}\n"):code.substr(init.first,init.second-init.first);
        return code.substr(0,afterOpen)+"//#section Functions\n"+functions+"//#section Initialization\n"+initialize+"//#section Cyclic calculation\n"+code.substr(calc.first,calc.second-calc.first)+"//#end\n"+code.substr(calc.second);
    }
    void openComponent(const fs::path& file){auto t=read(file);auto d=parseDefinition(t,file.parent_path());auto code=withSections(read(file.parent_path()/d.source),d);put(editor,t);setSource(code);path=file;markSaved();blankComponent=false;makeDevTree();devFormKey.clear();setDevPage(PG_GENERAL);trace.log(Severity::info,"Engineering","Opened "+file.string());}
    void refreshDevSignals(){
        if(!devSignals)return;auto d=devDefinition();SendMessageW(devSignals,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(devSignals);if(!d){SendMessageW(devSignals,WM_SETREDRAW,TRUE,0);return;}
        const auto q=lower(text(devSigName));const int kind=int(SendMessageW(devSigType,CB_GETCURSEL,0,0));int row=0;
        auto add=[&](const char* prefix,const char* type,int k,const std::vector<Var>& vars){if(kind>0&&kind!=k)return;for(auto& v:vars){auto name=std::string(prefix)+v.name;if(!q.empty()&&lower(name).find(q)==std::string::npos)continue;setCell(devSignals,row,0,name);setCell(devSignals,row,1,type);setCell(devSignals,row,2,v.choices.empty()?(v.min==0&&v.max==1?"binary":"analog"):"enumeration");++row;}};
        if(d->language=="simit"){for(const auto& sig:simitSignals(*d)){const int k=sig.kind=="Input"?1:sig.kind=="Output"?2:sig.kind=="Parameter"?3:4;if(kind>0&&kind!=k)continue;if(!q.empty()&&lower(sig.name).find(q)==std::string::npos)continue;setCell(devSignals,row,0,sig.name);setCell(devSignals,row,1,sig.kind);setCell(devSignals,row,2,sig.type);++row;}}
        else{add("in.","Input",1,d->inputs);add("out.","Output",2,d->outputs);add("par.","Parameter",3,d->params);add("st.","State",4,d->states);}
        SendMessageW(devSignals,WM_SETREDRAW,TRUE,0);InvalidateRect(devSignals,nullptr,FALSE);
    }
    // ---- Pages: distribution, messages, find & replace, consistency check, coupling signals ----
    void refreshDistribution(){
        if(!distList||!distributionEditor)return;ListView_DeleteAllItems(distList);ListView_RemoveAllGroups(distList);ListView_EnableGroupView(distList,TRUE);
        LVGROUP g{};g.cbSize=sizeof(g);g.mask=LVGF_HEADER|LVGF_GROUPID;const auto header=wide("Localhost ("+hostAddress()+")");g.pszHeader=const_cast<wchar_t*>(header.c_str());g.iGroupId=0;ListView_InsertGroup(distList,-1,&g);
        int i=0;for(const auto& s:offline.stations){auto w=wide(s.name);LVITEMW it{};it.mask=LVIF_TEXT|LVIF_GROUPID|LVIF_IMAGE;it.iItem=i++;it.pszText=w.data();it.iGroupId=0;it.iImage=int(ui::TreeIcon::coupling);SendMessageW(distList,LVM_INSERTITEMW,0,reinterpret_cast<LPARAM>(&it));if(s.name==stationShown)ListView_SetItemState(distList,it.iItem,LVIS_SELECTED,LVIS_SELECTED);}
    }
    void refreshMessages(){
        if(!msgList||!messagesEditor)return;const auto key=std::to_string(trace.revision());if(key==msgKey)return;msgKey=key;auto entries=trace.snapshot();
        SendMessageW(msgList,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(msgList);int row=0;
        for(auto it=entries.rbegin();it!=entries.rend()&&row<2000;++it){if(it->severity==Severity::debug)continue;setCell(msgList,row,0,it->severity==Severity::error?"Error":it->severity==Severity::warning?"Warning":"Info");setCell(msgList,row,1,it->source);setCell(msgList,row,2,it->message);++row;}
        SendMessageW(msgList,WM_SETREDRAW,TRUE,0);InvalidateRect(msgList,nullptr,FALSE);
    }
    void runFind(){
        syncDraft();auto needle=lower(text(findBox));findHits.clear();ListView_DeleteAllItems(resultList);if(needle.empty())return;int row=0;
        auto hit=[&](const std::string& chart,const std::string& object,const std::string& where,const std::string& match){setCell(resultList,row,0,chart);setCell(resultList,row,1,object);setCell(resultList,row,2,where);setCell(resultList,row,3,match);findHits.push_back({chart,object});++row;};
        for(const auto& o:offline.objects){if(lower(o.id).find(needle)!=std::string::npos)hit(o.chart,o.id,"Name",o.id);if(lower(o.type).find(needle)!=std::string::npos)hit(o.chart,o.id,"Type",o.type);if(lower(o.caption).find(needle)!=std::string::npos)hit(o.chart,o.id,"Text",o.caption);
            for(const auto& [k,v]:o.params)if(lower(k).find(needle)!=std::string::npos)hit(o.chart,o.id,"Parameter",k+" = "+num(v));}
        for(const auto& t:offline.plcTags)if(lower(t.symbol+" "+t.source).find(needle)!=std::string::npos)hit("",tagBound(t)?t.mapping.object:std::string(),"Coupling signal",t.symbol+(t.source.empty()?"":" ("+t.source+")"));
        changeCaption(status,wide(std::to_string(row)+" matches"));
    }
    void runReplace(){
        syncDraft();const auto from=text(findBox),to=text(replaceBox);if(from.empty())throw Error("Enter the text to find");auto p=offline;int renamed=0;
        std::vector<std::string> ids;for(const auto& o:p.objects)if(o.id.find(from)!=std::string::npos)ids.push_back(o.id);
        for(const auto& id:ids){auto next=id;for(size_t at=next.find(from);at!=std::string::npos;at=next.find(from,at+to.size()))next.replace(at,from.size(),to);if(next!=id){renameEngineeringObject(p,library,id,next);++renamed;}}
        commit(p);trace.log(Severity::info,"Engineering","Replaced in "+std::to_string(renamed)+" component names");runFind();
    }
    void runCheck(){
        syncDraft();ListView_DeleteAllItems(checkList);int row=0;auto add=[&](const char* kind,const std::string& where,const std::string& message){setCell(checkList,row,0,kind);setCell(checkList,row,1,where);setCell(checkList,row,2,message);++row;};
        try{auto checked=plan(offline,library);add("OK","Project","Network, signals and settings are consistent ("+std::to_string(checked.plant.objects.size())+" components)");}catch(const std::exception& e){add("Error","Project",e.what());}
        for(const auto& t:offline.plcTags)if(!tagBound(t))add("Warning","Coupling "+offline.couplingName,"Signal "+t.symbol+" is not assigned to a component");
        for(const auto& o:offline.objects){auto d=library.find(o.type);if(d==library.end()){add("Error",o.chart,"Unknown component type "+o.type+" ("+o.id+")");continue;}
            for(const auto& f:d->second.inputs){if(!signalPinExists(d->second,f.name,false,o.in,o.out)||!chartSignalPin(o.type,false))continue;const bool wired=std::any_of(offline.signals.begin(),offline.signals.end(),[&](const auto& l){return l.b==o.id&&l.pb==f.name;})||std::any_of(offline.plcTags.begin(),offline.plcTags.end(),[&](const auto& t){return tagBound(t)&&t.mapping.object==o.id&&t.mapping.name==f.name;});
                if(!wired&&d->second.kind=="signal")add("Info",o.chart,o.id+"."+f.name+" uses its constant default "+num(f.def));}}
        trace.log(Severity::info,"Engineering","Consistency check: "+std::to_string(row)+" results");
    }
    void configureInspector(){
        static const wchar_t* groups[]={L"General",L"Inputs",L"Outputs",L"Parameters",L"Dimensions",L"State",L"Diagnostics"};
        ListView_EnableGroupView(inspector,TRUE);
        for(int i=0;i<7;++i){LVGROUP g{};g.cbSize=sizeof(g);g.mask=LVGF_GROUPID|LVGF_HEADER|LVGF_STATE;
            g.iGroupId=i;g.pszHeader=const_cast<wchar_t*>(groups[i]);g.stateMask=LVGS_COLLAPSIBLE;g.state=LVGS_COLLAPSIBLE;ListView_InsertGroup(inspector,-1,&g);}
    }
    void refreshInspector(){
        if(!inspector)return;
        if(pageMode()){setInspectorColumns(0);displayRows(pageRows());return;}
        setInspectorColumns(currentCategory());
        std::vector<PropertyRow> rows;
        auto bindings=inspectOnline&&runtime?runtime->couplingStatus().fields:std::vector<BoundMapping>{};
        const auto& plant=inspectOnline?online.plant:offline;
        const auto& lib=inspectOnline?online.library:library;
        const auto& selected=inspectOnline?onlineSelected:selectedObject;
        auto at=std::find_if(plant.objects.begin(),plant.objects.end(),[&](auto& o){return o.id==selected && o.chart==(inspectOnline?onChart:offChart);});
        
        if(at!=plant.objects.end()){
            const auto& o=*at;rows.push_back({"Name",o.id,"",o.chart,inspectOnline?"Read only":"Edit",0,-1,!inspectOnline});
            auto d=lib.find(o.type);
            if(d!=lib.end()){
                const auto& def=d->second;
                if(def.kind=="tank"||def.kind=="junction"){
                    rows.push_back({"Inlet count",std::to_string(o.in<0?def.in.def:o.in),"","Port dimensions",inspectOnline?"Read only":"Edit",4,-1,!inspectOnline});
                    rows.push_back({"Outlet count",std::to_string(o.out<0?def.out.def:o.out),"","Port dimensions",inspectOnline?"Read only":"Edit",4,-1,!inspectOnline});
                }
                for(const bool out:{false,true})if(!(out?def.variadicOut:def.variadicIn).empty()){const auto dim=out?def.out:def.in;rows.push_back({def.kind=="branch"?"Sensor taps":out?"Output count":"Input count",std::to_string(out?(o.out<0?dim.def:o.out):(o.in<0?dim.def:o.in)),"",num(dim.min)+" to "+num(dim.max),inspectOnline?"Read only":"Edit",4,-1,!inspectOnline});}
                if(ui::isGraphic(o.type)){if(o.type=="GraphicText")rows.push_back({"Graphic text",o.caption.empty()?"Text":o.caption,"","Appearance",inspectOnline?"Read only":"Edit",4,-1,!inspectOnline});}
                if(!ui::isGraphic(o.type)){rows.push_back({"Time slice",o.slice?std::to_string(o.slice):o.rate>1?"x"+std::to_string(o.rate)+" base cycle":std::string("Base cycle"),"","General",inspectOnline?"Read only":"Edit",4,-1,!inspectOnline});
                    rows.push_back({"Sub-time slice",std::string(1,o.subSlice),"","General",inspectOnline?"Read only":"Edit",4,-1,!inspectOnline});}
                {const bool e=!inspectOnline;for(auto [n,v]:{std::pair<const char*,double>{"Position X",o.x},{"Position Y",o.y},{"Width",o.width},{"Height",o.height}})rows.push_back({n,num(v),"","Layout",e?"Edit":"Read only",4,-1,e});}
                // After SIMIT's rows: the type and the connectors that are hidden until wired (shown on the symbol when Present).
                rows.push_back({"Type",o.type,"","Library","Read only"});
                for(const auto& n:def.quiet)if((chartSignalPin(o.type,true)&&signalPinExists(def,n,true,o.in,o.out))||(chartSignalPin(o.type,false)&&signalPinExists(def,n,false,o.in,o.out)))rows.push_back({"Pin: "+n,pinPresent(def,o,n)?"Present":"Not present","","Optional pins",inspectOnline?"Read only":"Edit",4,-1,!inspectOnline});
                auto field=[&](const Var& f,unsigned role,double value,int idx,bool edit){
                    int group=role==input?1:role==output?2:role==parameter?3:5;
                    std::string origin=inspectOnline?"Accepted runtime":"Library default",signal,kind;
                    if(!inspectOnline&&role==parameter&&o.params.contains(f.name))origin="Object override";
                    // Value/signal as in SIMIT: "source | signal" when the connector is wired or coupled, else its value.
                    if(role==input){auto link=std::find_if(plant.signals.begin(),plant.signals.end(),[&](auto& l){return l.b==o.id&&l.pb==f.name;});if(link!=plant.signals.end()){signal=link->a+" | "+link->pa+(link->pick.empty()?std::string{}:"."+link->pick);kind="Chart";}}
                    for(auto& t:plant.plcTags)if(tagBound(t)&&t.mapping.object==o.id&&t.mapping.name==f.name&&t.mapping.role==role){signal=t.station.empty()?plant.couplingName+" | "+t.symbol:t.station+" | "+t.symbol+" ("+t.source+")";kind="Coupling";origin="PLC: "+plant.couplingName+"."+t.symbol;break;}
                    if(inspectOnline&&role==parameter){for(auto& binding:bindings)if(binding.field==static_cast<unsigned>(idx)&&binding.mapping.direction==Direction::command){edit=false;origin="PLC mapping (release before tuning)";break;}}
                    auto display=!f.choices.empty()?parameterDisplay(&f,value):(role==state&&f.min==0&&f.max==1)?std::string(value!=0?"True":"False"):edit?num(value):brief(value);
                    if(role==input||role==output){const bool assign=!inspectOnline&&kind!="Chart"&&chartSignalPin(o.type,role==output);rows.push_back({f.name,signal.empty()?display:signal,f.unit,signal.empty()?(inspectOnline?"Value":"Constant"):kind,assign?"Edit":"Read only",group,idx,assign});return;}
                    rows.push_back({f.name,display,f.unit,origin,edit?(inspectOnline?"Tune":"Edit"):"Read only",group,idx,edit,!inspectOnline&&role==parameter&&o.params.contains(f.name)});
                };
                if(inspectOnline){for(auto& v:online.values)if(v.object==o.id){if(auto* f=parameterDef(lib,plant,o.id,v.name,v.role))field(*f,v.role,v.value,int(v.index),v.role==parameter&&v.tunable);else if(v.name.rfind("Line_",0)==0){Var line;line.name=v.name;for(const auto& x:plant.lineVars)if("Line_"+x.name==v.name){line.unit=x.unit;line.choices=x.choices;}field(line,v.role,v.value,int(v.index),v.role==parameter&&v.tunable);}}}
                else{
                    if(def.kind=="boundary"||def.kind=="tank")for(const auto& v:plant.lineVars){auto it=o.line.find(v.name);const double value=it==o.line.end()?v.def:it->second;Var shown;shown.choices=v.choices;rows.push_back({"Line: "+v.name,v.choices.empty()?num(value):parameterDisplay(&shown,value),v.unit,def.kind=="tank"?"Initial contents":"Supplied to the line","Edit",3,-1,true,it!=o.line.end()});}
                    for(auto& f:def.params)field(f,parameter,o.params.contains(f.name)?o.params.at(f.name):f.def,-1,true);
                    for(auto& f:def.inputs)if(signalPinExists(def,f.name,false,o.in,o.out))field(f,input,f.def,-1,false);
                    for(auto& f:def.outputs)if(signalPinExists(def,f.name,true,o.in,o.out))field(f,output,f.def,-1,false);
                    for(auto& f:def.states)field(f,state,f.def,-1,false);
                }
            }
        }
        if(at==plant.objects.end()){
            rows.push_back({"Name",inspectOnline?onChart:offChart,"","Selected chart","Read only"});
            rows.push_back({"Objects",std::to_string(std::count_if(plant.objects.begin(),plant.objects.end(),[&](const auto& o){return o.chart==(inspectOnline?onChart:offChart); })),"","Chart","Read only"});
            rows.push_back({"Revision",inspectOnline?(online.loaded?online.revision:"Not loaded"):"Offline draft","","Project","Read only"});
            rows.push_back({"Step",num(plant.dt),"s","Project settings","Read only"});
        }
        const bool hasObject=at!=plant.objects.end();
        if(hasObject&&propertyTabs){static const int tabOf[]={0,1,2,3,0,4,0};const int tab=std::max(0,TabCtrl_GetCurSel(propertyTabs));std::erase_if(rows,[&](const PropertyRow& r){return tabOf[r.group]!=tab;});}
        displayRows(std::move(rows));
    }
    void displayRows(std::vector<PropertyRow> rows){
        if(rows==propertyRows)return;
        auto sameStructure=rows.size()==propertyRows.size();
        if(sameStructure)for(size_t i=0;i<rows.size();++i)if(rows[i].name!=propertyRows[i].name||rows[i].group!=propertyRows[i].group){sameStructure=false;break;}
        SendMessageW(inspector,WM_SETREDRAW,FALSE,0);
        if(!sameStructure){if(cellEditor&&cellList==inspector)PostMessageW(win,WM_APP+21,TRUE,cellSerial);ListView_DeleteAllItems(inspector);}
        for(size_t i=0;i<rows.size();++i){
            auto& row=rows[i];
            if(!sameStructure){auto w=wide(row.name);LVITEMW item{};item.mask=LVIF_TEXT|LVIF_GROUPID;item.iItem=int(i);item.iGroupId=row.group;item.pszText=w.data();SendMessageW(inspector,LVM_INSERTITEMW,0,(LPARAM)&item);}
            int col=1;for(auto val:{&PropertyRow::value,&PropertyRow::unit,&PropertyRow::origin,&PropertyRow::access}){
                if(!sameStructure||row.*val!=propertyRows[i].*val)setCell(inspector,int(i),col,row.*val);++col;
            }
        }
        propertyRows=std::move(rows);SendMessageW(inspector,WM_SETREDRAW,TRUE,0);InvalidateRect(inspector,nullptr,FALSE);InvalidateRect(win,nullptr,FALSE);
    }
    const PropertyRow* selectedProperty()const{
        int row=inspector?ListView_GetNextItem(inspector,-1,LVNI_SELECTED):-1;
        return row>=0&&size_t(row)<propertyRows.size()?&propertyRows[row]:nullptr;
    }
    // Values are edited where they are shown. Enter or leaving the cell applies, Esc cancels.
    HWND cellList{}; std::function<void(const std::string&)> cellApply; std::string cellName;
    void openCell(HWND list,int index,int column,const FormField& field,std::string name,std::function<void(const std::string&)> apply){
        finishCellEdit(true);
        ListView_SetItemState(list,index,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);ListView_EnsureVisible(list,index,FALSE);
        RECT r{};if(column)ListView_GetSubItemRect(list,index,column,LVIR_BOUNDS,&r);else{ListView_GetItemRect(list,index,&r,LVIR_LABEL);r.right=r.left+ListView_GetColumnWidth(list,0);}
        MapWindowPoints(list,win,reinterpret_cast<POINT*>(&r),2);
        cellChoice=!field.choices.empty();
        const DWORD style=WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|(cellChoice?CBS_DROPDOWNLIST|WS_VSCROLL:ES_AUTOHSCROLL|WS_BORDER);
        cellEditor=CreateWindowExW(0,cellChoice?L"COMBOBOX":L"EDIT",L"",style,r.left,r.top-1,std::max<LONG>(r.right-r.left,ui::pixels(win,70)),cellChoice?ui::pixels(win,260):r.bottom-r.top+2,win,reinterpret_cast<HMENU>(static_cast<INT_PTR>(CELLEDITOR)),GetModuleHandleW(nullptr),nullptr);
        if(!cellEditor)throw Error("Failed to create the value editor");
        SendMessageW(cellEditor,WM_SETFONT,reinterpret_cast<WPARAM>(ui::scaledFont(win)),TRUE);SetWindowPos(cellEditor,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
        cellList=list;cellName=std::move(name);cellStart=field.value;cellCheck=field.validate;cellApply=std::move(apply);++cellSerial;
        if(cellChoice){int at=0,current=0;for(const auto& [value,shown]:field.choices){SendMessageW(cellEditor,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wide(shown).c_str()));if(value==field.value||shown==field.value){current=at;cellStart=value;}++at;}
            cellValues.clear();for(const auto& choice:field.choices)cellValues.push_back(choice.first);SendMessageW(cellEditor,CB_SETCURSEL,current,0);SetFocus(cellEditor);SendMessageW(cellEditor,CB_SHOWDROPDOWN,TRUE,0);}
        else{putw(cellEditor,wide(field.value));SetFocus(cellEditor);SendMessageW(cellEditor,EM_SETSEL,0,-1);}
    }
    void beginCellEdit(int index){
        finishCellEdit(true);
        if(index<0||size_t(index)>=propertyRows.size())return;
        const auto row=propertyRows[index];if(!row.editable)return;
        if(pageMode()){auto it=pageEdits.find(row.name);if(it==pageEdits.end())return;openCell(inspector,index,1,it->second.first,row.name,it->second.second);return;}
        const auto field=cellField(row);const bool live=inspectOnline;const auto object=live?onlineSelected:selectedObject;
        openCell(inspector,index,1,field,row.name,[this,row,object,live](const std::string& value){applyProperty(row,object,live,value);});
        cellRow=row;cellOnline=live;cellObject=object;
    }
    void finishCellEdit(bool apply){
        if(!cellEditor)return;
        const auto control=cellEditor;cellEditor=nullptr;++cellSerial;
        std::string value;
        if(cellChoice){const auto at=SendMessageW(control,CB_GETCURSEL,0,0);if(at>=0&&size_t(at)<cellValues.size())value=cellValues[size_t(at)];}
        else value=text(control);
        const bool focused=GetFocus()==control;DestroyWindow(control);if(focused)SetFocus(cellList);
        if(!apply||value==cellStart)return;
        const auto change=cellApply;
        try{if(cellCheck)cellCheck(value);change(value);lastError.clear();}
        catch(const std::exception& e){trace.log(Severity::error,"Engineering",cellName+": "+e.what());lastError=cellName+": "+e.what();MessageBeep(MB_ICONWARNING);if(cellList==inspector)changeCaption(inspectorLabel,wide("Not applied  |  "+lastError).c_str());else if(cellList==tagTable)changeCaption(tagHint,wide("Not applied  |  "+lastError));}
    }
    FormField cellField(const PropertyRow& row){
        if(inspectOnline){
            auto field=std::find_if(online.values.begin(),online.values.end(),[&](auto& f){return int(f.index)==row.field&&f.object==onlineSelected;});
            if(field==online.values.end()||field->role!=parameter||!field->tunable)throw Error("Online field changed");
            return liveParameterField(online,*field);
        }
        syncDraft();auto it=std::find_if(offline.objects.begin(),offline.objects.end(),[&](auto& o){return o.id==selectedObject;});if(it==offline.objects.end())throw Error("Select an offline object");
        if(row.group==1||row.group==2)return signalField(*it,row);
        if(row.name=="Time slice"){std::vector<std::string> c{"Base cycle"};for(int k=1;k<=8;++k)c.push_back(std::to_string(k));return pick(L"Time slice",it->slice?std::to_string(it->slice):"Base cycle",c);}
        if(row.name=="Sub-time slice")return pick(L"Sub-time slice",std::string(1,it->subSlice),{"A","B","C","D","E","F","G","H"});
        if(row.name.rfind("Line: ",0)==0){const auto name=row.name.substr(6);auto v=std::find_if(offline.lineVars.begin(),offline.lineVars.end(),[&](const auto& x){return x.name==name;});if(v==offline.lineVars.end())throw Error("Line variable no longer exists");
            Var shown;shown.name=name;shown.def=v->def;shown.choices=v->choices;if(!v->choices.empty()){shown.min=0;shown.max=double(v->choices.size()-1);}return parameterField(shown,it->line.count(name)?it->line.at(name):v->def);}
        if(row.name.rfind("Pin: ",0)==0)return pick(wide(row.name),row.value,{"Present","Not present"});
        if(auto* param=parameterDef(library,offline,it->id,row.name))return parameterField(*param,it->params.contains(row.name)?it->params.at(row.name):param->def);
        return FormField(wide(row.name),row.value);
    }
    void applyProperty(const PropertyRow& row,const std::string& object,bool live,const std::string& value){
        if(live){
            if(!runtime||runtime->snapshot().revision!=online.revision)throw Error("Online revision changed");
            auto field=std::find_if(online.values.begin(),online.values.end(),[&](auto& f){return int(f.index)==row.field&&f.object==object;});
            if(field==online.values.end()||field->role!=parameter||!field->tunable)throw Error("Online field changed");
            runtime->setParameter(row.field,number(value));trace.log(Severity::info,"Engineering","Tuned online "+object+"."+row.name);return;
        }
        syncDraft();auto candidate=offline;auto it=std::find_if(candidate.objects.begin(),candidate.objects.end(),[&](auto& o){return o.id==object;});if(it==candidate.objects.end())throw Error("Select an offline object");
        if(row.group==0&&row.name=="Name"){renameEngineeringObject(candidate,library,object,value);commit(candidate);selectedObject=value;trace.log(Severity::info,"Engineering","Renamed "+object+" to "+value);return;}
        if(row.group==1||row.group==2){assignSignal(candidate,object,row.name,row.group==1?input:output,value);commit(candidate);trace.log(Severity::info,"Coupling","Signal of "+object+"."+row.name+" changed");return;}
        if(row.name=="Position X"||row.name=="Position Y"){(row.name=="Position X"?it->x:it->y)=number(value);commit(candidate);return;}
        if(row.name=="Width"||row.name=="Height"){const double v=number(value);if(v<10||v>2000)throw Error("Size 10 to 2000");(row.name=="Width"?it->width:it->height)=v;commit(candidate);return;}
        if(row.name=="Time slice"){if(value=="Base cycle"){it->slice=0;it->rate=0;}else{const int n=integer(value);if(n<1||n>8)throw Error("Time slice 1 to 8");(void)sliceRate(candidate,n);it->slice=n;}commit(candidate);return;}
        if(row.name=="Sub-time slice"){if(value.size()!=1||value[0]<'A'||value[0]>'H')throw Error("Sub-time slice A to H");it->subSlice=value[0];commit(candidate);return;}
        if(row.name.rfind("Line: ",0)==0)it->line[row.name.substr(6)]=number(value);
        else if(row.name.rfind("Pin: ",0)==0){const auto name=row.name.substr(5);std::erase(it->pins,name);
            if(value=="Present")it->pins.push_back(name);
            else if(pinConnected(candidate,it->id,name,PinRole::output))throw Error("Disconnect "+it->id+"."+name+" first");
            applyComponentSize(library.at(it->type),*it);}
        else{const auto& def=library.at(it->type);
            if(row.name=="Inlet count"||row.name=="Outlet count"||row.name=="Input count"||row.name=="Output count"||row.name=="Sensor taps"){int ni=it->in<0?def.in.def:it->in,no=it->out<0?def.out.def:it->out;if(row.name=="Inlet count"||row.name=="Input count")ni=integer(value);else no=integer(value);changeDimensions(candidate,library,it->id,ni,no);}
            else if(row.name=="Graphic width")it->width=number(value);else if(row.name=="Graphic height")it->height=number(value);else if(row.name=="Graphic text")it->caption=value;
            else if(row.name=="Cycle multiple (0=default)"){int n=integer(value);if(n<0||n>1000)throw Error("Cycle multiple must be 0..1000");it->rate=n;}
            else changeParameter(candidate,library,it->id,row.name,number(value));
        }
        commit(candidate);trace.log(Severity::info,"Engineering","Updated offline property "+row.name);
    }
    void editProperty(bool restore){
        auto selected=selectedProperty();if(!selected||!selected->editable)return;
        if(!restore){beginCellEdit(ListView_GetNextItem(inspector,-1,LVNI_SELECTED));return;}
        finishCellEdit(false);if(inspectOnline)return;
        const auto row=*selected;syncDraft();auto candidate=offline;auto it=std::find_if(candidate.objects.begin(),candidate.objects.end(),[&](auto& o){return o.id==selectedObject;});if(it==candidate.objects.end())throw Error("Select an offline object");
        if(row.name.rfind("Line: ",0)==0)it->line.erase(row.name.substr(6));
        else{if(!row.resettable)return;auto* def=parameterDef(library,candidate,it->id,row.name);if(!def)throw Error("Parameter no longer exists");changeParameter(candidate,library,it->id,row.name,def->def);it->params.erase(row.name);}
        commit(candidate);trace.log(Severity::info,"Engineering","Restored default for "+row.name);
    }
    void showParameters(){inspectorShown=true;TabCtrl_SetCurSel(propertyTabs,3);relayout();refreshInspector();}
    static std::vector<Var>& variables(Definition& d,const std::string& role){return role=="input"?d.inputs:role=="output"?d.outputs:role=="state"?d.states:d.params;}
    void writeDefinition(const Definition& d){auto t=serializeDefinition(d);parseDefinition(t);put(editor,t);}
    void editGeneralCell(int row){
        finishCellEdit(true);if(row<0||row>=ListView_GetItemCount(devGeneralGrid))return;
        const auto property=cell(devGeneralGrid,row,0);auto d=parseDefinition(text(editor));
        FormField field(L"",cell(devGeneralGrid,row,1));
        if(property=="Kind")field=pick(L"",d.kind,{"signal","branch","boundary","tank","junction"});
        openCell(devGeneralGrid,row,1,field,property,[this,property](const std::string& value){
            auto d=parseDefinition(text(editor));
            if(property=="Name")d.name=value;else if(property=="Kind")d.kind=value;else if(property=="Version")d.version=value;else if(property=="Behaviour source")d.source=value;else if(property=="Default cycle multiple")d.rate=integer(value);
            else{const bool out=property.find("outlet")!=std::string::npos||property.find("output")!=std::string::npos;auto& dim=out?d.out:d.in;
                if(property.rfind("New object: ",0)==0)dim.def=integer(value);else if(property.rfind("Fewest ",0)==0)dim.min=integer(value);else if(property.rfind("Most ",0)==0)dim.max=integer(value);else throw Error("This property is not editable here");}
            writeDefinition(d);refreshGeneralGrid();trace.log(Severity::info,"Engineering","Updated "+property);
        });
    }
    void updateNav(){
        if(!nav)return;std::erase_if(openCharts,[&](const std::string& c){return std::find(offline.charts.begin(),offline.charts.end(),c)==offline.charts.end()&&std::find(online.plant.charts.begin(),online.plant.charts.end(),c)==online.plant.charts.end();});
        std::string key=path.string()+"|"+offline.couplingName+"|"+std::to_string(int(viewMode))+"|";for(const auto& s:offline.stations)key+=s.name+';';key+='|';
        for(auto& c:offline.charts)key+=c+';';key+='|';key+=online.loaded?online.revision:"none";for(auto& c:online.plant.charts)key+=c+';';key+='|';for(auto& s:allSnapshots())key+=s+';';key+='|';for(auto& s:scriptNames())key+=s+';';key+="|"+std::to_string(online.backtracks);
        if(key!=navKey){
            // Capture expanded and selected nodes before rebuilding; never keep invalid HTREEITEM handles.
            for(auto& [node,id]:navNodeKeys)if(TreeView_GetChild(nav,node))navExpanded[id]=(TreeView_GetItemState(nav,node,TVIS_EXPANDED)&TVIS_EXPANDED)!=0;
            if(auto old=navNodeKeys.find(TreeView_GetSelection(nav));old!=navNodeKeys.end())navSelection[navContext]=old->second;
            navContext=std::to_string(int(viewMode));navKey=key;refreshingNav=true;SendMessageW(nav,WM_SETREDRAW,FALSE,0);TreeView_DeleteAllItems(nav);navCharts.clear();navOnlineCharts.clear();navActions.clear();navStations.clear();navSnapshots.clear();navScripts.clear();navBacktracks.clear();navNodeKeys.clear();navMuted.clear();couplingNode=newChartNode=settingsNode=monitorNode=snapshotNode=nullptr;
            auto add=[&](HTREEITEM parent,const std::string& label,ui::TreeIcon icon,int action=0,bool bold=false){auto node=treeItem(nav,parent,label,icon);if(action)navActions[node]=action;if(bold)TreeView_SetItemState(nav,node,TVIS_BOLD,TVIS_BOLD);
                if(parent==TVI_ROOT)navNodeKeys[node]=icon==ui::TreeIcon::project?"project":"simulation";else navNodeKeys[node]=navNodeKeys.at(parent)+"/"+label;return node;};
            // The SIMIT project tree: couplings, charts, monitoring, scripting, lists, snapshots, then the project-wide tools.
            auto group=[&](bool off,const std::vector<std::string>& charts,auto& map){
                auto title=path.empty()?std::string("Untitled project"):path.stem().string();
                auto top=add(TVI_ROOT,title,off?ui::TreeIcon::project:ui::TreeIcon::runtime,0,true);
                settingsNode=add(top,"Project manager",ui::TreeIcon::manager,PROJECTMANAGER);
                auto couplings=add(top,"Couplings",ui::TreeIcon::folder,0,true);
                if(off)add(couplings,"New coupling",ui::TreeIcon::add,COUPLINGNEW);
                // The VirtualPLC coupling appears when the project uses it: no stations, or tags without a station.
                const bool virtualUsed=offline.stations.empty()||std::any_of(offline.plcTags.begin(),offline.plcTags.end(),[](const auto& t){return t.station.empty();});
                couplingNode=virtualUsed?add(couplings,offline.couplingName,ui::TreeIcon::coupling,COUPLINGEDITOR,true):nullptr;
                if(!offline.stations.empty()){auto plcsim=add(couplings,plcsimName(),ui::TreeIcon::coupling,0,true);add(plcsim,"Distribution",ui::TreeIcon::manager,DISTRIBUTION);for(const auto& s:offline.stations)navStations[add(plcsim,s.name,ui::TreeIcon::coupling)]=s.name;TreeView_Expand(nav,plcsim,TVE_EXPAND);}
                auto chartRoot=add(top,"Charts",ui::TreeIcon::folder,0,true);if(off)newChartNode=add(chartRoot,"New chart",ui::TreeIcon::add,CHARTADD);
                std::map<std::string,HTREEITEM> nodes;
                for(auto& chart:charts){if(chart=="Main"&&charts.size()>1&&std::none_of(offline.objects.begin(),offline.objects.end(),[](const auto& o){return o.chart=="Main";}))continue;std::istringstream ss(chart);std::string part,full;auto parent=chartRoot;while(std::getline(ss,part,'/')){if(!full.empty())full+='/';full+=part;if(!nodes.count(full))nodes[full]=add(parent,part,full==chart?ui::TreeIcon::chart:ui::TreeIcon::folder,0,full!=chart);parent=nodes[full];}map[parent]=chart;}
                auto monitoring=add(top,"Monitoring",ui::TreeIcon::folder,0,true);monitorNode=add(monitoring,"Messages",ui::TreeIcon::table,MESSAGES);add(monitoring,"Archive",ui::TreeIcon::trace,TRACEOPEN);add(monitoring,"New trend",ui::TreeIcon::add,TRENDNEW);
                auto scripting=add(top,"Scripting",ui::TreeIcon::folder,0,true);{auto n=add(scripting,"New script",ui::TreeIcon::add,SCRIPTNEW);if(scriptDir().empty())navMuted.insert(n);}
                for(const auto& s:scriptNames())navScripts[add(scripting,s,ui::TreeIcon::table)]=s;
                auto lists=add(top,"Lists",ui::TreeIcon::folder,0,true);navMuted.insert(add(lists,"New list",ui::TreeIcon::add,LISTNEW));
                snapshotNode=add(top,"Snapshots",ui::TreeIcon::snapshot,SNAPSHOTS,true);
                for(const auto& s:allSnapshots())navSnapshots[add(snapshotNode,s,ui::TreeIcon::snapshot)]=s;
                if(!off&&online.loaded&&online.backtracks){auto bt=add(snapshotNode,"Backtracks",ui::TreeIcon::folder,0,true);const auto times=runtime->backtracks();for(std::size_t k=times.size();k-- >0;)navBacktracks[add(bt,"t = "+num(times[k])+" s",ui::TreeIcon::trace)]=k;}
                add(top,"Find & replace",ui::TreeIcon::table,FINDPAGE);add(top,"Consistency check",ui::TreeIcon::check,PROJECTCHECK);add(top,"Start",ui::TreeIcon::runtime,SIMSTART);
                for(auto a:{top,couplings,chartRoot,monitoring,scripting,lists})TreeView_Expand(nav,a,TVE_EXPAND);
            };
            if(viewMode!=ui::View::online)group(true,offline.charts,navCharts);if(viewMode!=ui::View::offline)group(false,online.loaded?online.plant.charts:std::vector<std::string>{},navOnlineCharts);
            for(auto& [node,id]:navNodeKeys)if(auto prior=navExpanded.find(id);prior!=navExpanded.end()&&TreeView_GetChild(nav,node))TreeView_Expand(nav,node,prior->second?TVE_EXPAND:TVE_COLLAPSE);
            bool selected=false;if(auto prior=navSelection.find(navContext);prior!=navSelection.end())for(auto& [node,id]:navNodeKeys)if(id==prior->second&&(!navCharts.count(node)||navCharts.at(node)==offChart)&&(!navOnlineCharts.count(node)||navOnlineCharts.at(node)==onChart)){TreeView_SelectItem(nav,node);selected=true;break;}
            if(!selected){auto& current=inspectOnline?navOnlineCharts:navCharts;for(auto& [node,chart]:current)if(chart==(inspectOnline?onChart:offChart)){TreeView_SelectItem(nav,node);break;}}
            SendMessageW(nav,WM_SETREDRAW,TRUE,0);refreshingNav=false;InvalidateRect(nav,nullptr,FALSE);
        }
    auto fill=[&](HWND tab,const std::vector<std::string>& names,std::string& selected){if(std::find(names.begin(),names.end(),selected)==names.end())selected=names.empty()?"Main":names.front();TabCtrl_DeleteAllItems(tab);int i=0;for(auto& n:names){auto w=wide(n);TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=w.data();SendMessageW(tab,TCM_INSERTITEMW,i,reinterpret_cast<LPARAM>(&item));if(n==selected)TabCtrl_SetCurSel(tab,i);++i;}};offChartTabs.retain(offline.charts);onChartTabs.retain(online.plant.charts);offChartTabs.open(offChart);onChartTabs.open(onChart);auto offNames=offChartTabs.visible(offline.charts),onNames=online.loaded?onChartTabs.visible(online.plant.charts):std::vector<std::string>{};std::string tk;for(auto& c:offNames)tk+=c+';';tk+='|';tk+=online.loaded?"loaded":"unloaded";for(auto& c:onNames)tk+=c+';';if(tk!=tabKey){tabKey=tk;fill(offTabs,offNames,offChart);fill(onTabs,onNames,onChart);} }
    void selectChart(bool off,std::string chart){if(std::find(openCharts.begin(),openCharts.end(),chart)==openCharts.end()){openCharts.push_back(chart);if(editors.active()==ui::EditorPage::charts)relayout();}if(noEditor||couplingEditor||projectEditor||portalEditor||hardwareEditor||otherEditor){activateEditor(ui::EditorPage::charts);relayout();}auto& selected=off?offChart:onChart;auto& view=off?offView:onView;auto& cache=off?offlineViews:onlineViews;bool switched=selected!=chart;if(switched){cache.remember(selected,view);selected=chart;}auto& tabs=off?offChartTabs:onChartTabs;tabs.open(chart);updateNav();auto names=tabs.visible(off?offline.charts:online.plant.charts);auto it=std::find(names.begin(),names.end(),chart);if(it!=names.end())TabCtrl_SetCurSel(off?offTabs:onTabs,int(it-names.begin()));if(off){inspectOnline=false;selectedObject.clear();if(wireStart&&!chartPinExists(offline,library,*wireStart))cancelWire();put(objectId,"");refreshingNav=true;for(auto& [item,name]:navCharts)if(name==chart){TreeView_SelectItem(nav,item);break;}refreshingNav=false;}else{inspectOnline=true;onlineSelected.clear();refreshingNav=true;for(auto& [item,name]:navOnlineCharts)if(name==chart){TreeView_SelectItem(nav,item);break;}refreshingNav=false;}if(switched){if(auto previous=cache.recall(selected))view=*previous;else fit(off?offlineCanvas:onlineCanvas);}refreshInspector();refreshSignalTable();InvalidateRect(off?offlineCanvas:onlineCanvas,nullptr,FALSE);}
    void validateOfflineSelection(){offlineViews.retain(offline.charts);if(!selectedObject.empty()&&std::none_of(offline.objects.begin(),offline.objects.end(),[&](const Object& o){return o.id==selectedObject&&o.chart==offChart;})){selectedObject.clear();put(objectId,"");}if(wireStart&&!chartPinExists(offline,library,*wireStart))cancelWire();}
    void syncDraft(){auto t=text(editor);auto p=parsePlant(t);history.record(t);offline=std::move(p);if(std::find(offline.charts.begin(),offline.charts.end(),offChart)==offline.charts.end())offChart="Main";validateOfflineSelection();updateNav();}
    bool fitOff=false,fitOn=false;
    void fit(HWND h){if(!IsWindowVisible(h)||ui::bounds(h).right<60||ui::bounds(h).bottom<60){(h==offlineCanvas?fitOff:fitOn)=true;return;}auto& v=h==offlineCanvas?offView:onView;auto& p=h==offlineCanvas?offline:online.plant;auto& chart=h==offlineCanvas?offChart:onChart;RECT rc=ui::bounds(h);double l=1e6,t=1e6,r=-1e6,b=-1e6;bool any=false;for(auto& o:p.objects)if(o.chart==chart){any=true;l=std::min(l,o.x);t=std::min(t,o.y);r=std::max(r,o.x+o.width);b=std::max(b,o.y+o.height);}v=Viewport{};if(any){v.zoom=std::clamp(std::min((rc.right-32.0)/std::max(1.0,r-l),(rc.bottom-32.0)/std::max(1.0,b-t)),.15,1.0);v.x=16-l*v.zoom;v.y=16-t*v.zoom;}InvalidateRect(h,nullptr,FALSE);}
    void dropTag(const std::string& symbol,POINT point){try{
        syncDraft();auto p=offline;auto t=std::find_if(p.plcTags.begin(),p.plcTags.end(),[&](auto& x){return x.symbol==symbol;});if(t==p.plcTags.end())throw Error("Tag no longer exists");
        auto role=t->mapping.direction==Direction::command?PinRole::input:PinRole::output;auto pins=pickPins(point,role);ChartGeometry g(offView);
        if(pins.empty()&&pickPins(point).empty()){
            auto hit=std::find_if(p.objects.rbegin(),p.objects.rend(),[&](const auto& o){auto q=g.pos(o);return o.chart==offChart&&point.x>=q.x&&point.x<=q.x+g.width(o)&&point.y>=q.y&&point.y<=q.y+g.height(o);});
            if(hit!=p.objects.rend()){
                if(!isPlcConnector(hit->type)||!plcConnectorMapping(hit->type,t->mapping.direction,role==PinRole::input?input:output,"Value"))throw Error("Drop onto empty chart space or a compatible pin");
                if(connectorTag(p,*hit)&&connectorTag(p,*hit)->symbol!=symbol)throw Error("Connector already has a different PLC tag");
                if(tagBound(*t)&&t->mapping.object!=hit->id)throw Error("Unassign the tag before attaching it to an existing connector");
                auto id=hit->id;bindPlcTag(p,library,symbol,id,"Value",role==PinRole::input?input:output);commit(p);selectedObject=id;inspectOnline=false;put(objectId,id);refreshInspector();InvalidateRect(offlineCanvas,nullptr,FALSE);return;
            }
            if(tagBound(*t)&&notice(win,L"Convert the existing direct binding into a movable connector and a chart wire? Existing connector objects cannot be duplicated. Parameter mappings and commands to physical components or nonzero input defaults cannot be converted.",L"Place PLC connector",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
            auto id=placePlcConnector(p,library,symbol,offChart,snapCoordinate(offView.worldX(point.x),snap),snapCoordinate(offView.worldY(point.y),snap));commit(p);selectedObject=id;inspectOnline=false;put(objectId,id);refreshInspector();InvalidateRect(offlineCanvas,nullptr,FALSE);trace.log(Severity::info,"Coupling","Placed connector "+id+" for "+symbol);return;
        }
        if(pins.size()!=1)throw Error("Drop on exactly one compatible signal pin (zoom in to separate overlapping pins)");
        if(tagBound(*t)){auto prior=std::find_if(p.objects.begin(),p.objects.end(),[&](const auto& o){return o.id==t->mapping.object;});if(prior!=p.objects.end()&&isPlcConnector(prior->type))throw Error("Tag already belongs to a connector; wire its chart pin instead");if((t->mapping.object!=pins[0].object||t->mapping.name!=pins[0].name||t->mapping.role!=(role==PinRole::input?input:output))&&notice(win,wide("Move tag "+symbol+" from "+t->mapping.object+"."+t->mapping.name+" to "+pins[0].object+"."+pins[0].name+"?").c_str(),L"Reassign PLC tag",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;}
        bindPlcTag(p,library,symbol,pins[0].object,pins[0].name,role==PinRole::input?input:output);commit(p);trace.log(Severity::info,"Coupling","Bound "+symbol+" to "+pins[0].object+"."+pins[0].name);
    }catch(const std::exception& e){trace.log(Severity::error,"Coupling",e.what());notice(win,wide(e.what()).c_str(),L"Bind PLC tag",MB_OK|MB_ICONERROR);}}
    // ---- Drawing chart polylines and polygons point by point, like SIMIT ----
    std::string drawType;VectorPath drawPath;POINT drawMouse{},drawDown{};bool drawPress=false;
    VisualPoint drawWorld(POINT m)const{return {snapCoordinate(offView.worldX(m.x),snap),snapCoordinate(offView.worldY(m.y),snap)};}
    void beginChartDraw(const std::string& type){
        if(noEditor||couplingEditor||projectEditor||portalEditor||hardwareEditor||otherEditor){activateEditor(ui::EditorPage::charts);relayout();}
        cancelWire();drawType=type;drawPath={};drawPress=false;
        changeCaption(status,type=="GraphicPolygon"?L"Polygon: click for corners, drag for a curve at a point. Double-click, Enter or the first point closes it. Backspace / right-click steps back, Esc cancels.":L"Polyline: click points (Shift: 45 degree steps). Double-click or Enter finishes, the first point closes it. Backspace / right-click steps back, Esc cancels.");
        if(offlineCanvas){SetFocus(offlineCanvas);InvalidateRect(offlineCanvas,nullptr,FALSE);}
    }
    void cancelChartDraw(){drawType.clear();drawPath={};drawPress=false;if(offlineCanvas&&GetCapture()==offlineCanvas)ReleaseCapture();if(offlineCanvas)InvalidateRect(offlineCanvas,nullptr,FALSE);}
    void chartDrawDown(POINT m,bool shift){
        auto v=drawWorld(m);
        if(drawPath.nodes.size()>2){const auto f=drawPath.nodes.front().p;if(std::hypot((f.x-v.x)*offView.zoom,(f.y-v.y)*offView.zoom)<9){finishChartDraw(true);return;}}
        if(shift&&!drawPath.nodes.empty()){const auto a=drawPath.nodes.back().p;const double dx=v.x-a.x,dy=v.y-a.y,len=std::hypot(dx,dy),ang=std::round(std::atan2(dy,dx)/(3.14159265358979/4))*(3.14159265358979/4);v={a.x+len*std::cos(ang),a.y+len*std::sin(ang)};}
        if(drawPath.nodes.empty()||!samePoint(drawPath.nodes.back().p,v))drawPath.nodes.push_back({v,v,v});
        drawPress=true;drawDown=m;drawMouse=m;SetCapture(offlineCanvas);InvalidateRect(offlineCanvas,nullptr,FALSE);
    }
    void chartDrawMove(POINT m){
        drawMouse=m;
        if(drawPress&&drawType=="GraphicPolygon"&&!drawPath.nodes.empty()&&std::hypot(double(m.x-drawDown.x),double(m.y-drawDown.y))>4){
            auto& n=drawPath.nodes.back();const VisualPoint out{offView.worldX(m.x),offView.worldY(m.y)};n.out=out;n.in={2*n.p.x-out.x,2*n.p.y-out.y};}
        InvalidateRect(offlineCanvas,nullptr,FALSE);
    }
    void chartDrawUp(){drawPress=false;if(GetCapture()==offlineCanvas)ReleaseCapture();}
    void chartDrawBack(){if(drawPath.nodes.empty())cancelChartDraw();else{drawPath.nodes.pop_back();InvalidateRect(offlineCanvas,nullptr,FALSE);}}
    void finishChartDraw(bool close){
        const bool polygon=drawType=="GraphicPolygon";auto path=drawPath;const auto type=drawType;
        if(path.nodes.size()>1&&samePoint(path.nodes.back().p,path.nodes[path.nodes.size()-2].p))path.nodes.pop_back();
        if(path.nodes.size()<(polygon?3u:2u)){changeCaption(status,polygon?L"A polygon needs at least three points":L"A polyline needs at least two points");return;}
        path.closed=polygon||(close&&path.nodes.size()>2);cancelChartDraw();
        double l=1e300,t=1e300,r=-1e300,b=-1e300;for(const auto& n:path.nodes)for(auto v:{n.p,n.in,n.out}){l=std::min(l,v.x);t=std::min(t,v.y);r=std::max(r,v.x);b=std::max(b,v.y);}l=std::floor(l);t=std::floor(t);r=std::ceil(r);b=std::ceil(b);
        if(r-l<10){const double c=(l+r)/2;l=c-5;r=c+5;}if(b-t<10){const double c=(t+b)/2;t=c-5;b=c+5;}
        if(r-l>2000||b-t>2000){changeCaption(status,L"The shape is larger than 2000 units");return;}
        for(auto& n:path.nodes)for(auto* v:{&n.p,&n.in,&n.out})*v={std::round(std::clamp((v->x-l)*100/(r-l),0.0,100.0)*100)/100,std::round(std::clamp((v->y-t)*100/(b-t),0.0,100.0)*100)/100};
        try{syncDraft();auto p=offline;Object o;o.type=type;o.chart=offChart;int n=1;do{o.id=type.substr(7)+"_"+std::to_string(n++);}while(std::any_of(p.objects.begin(),p.objects.end(),[&](auto& a){return a.id==o.id;}));
            o.x=l;o.y=t;o.width=r-l;o.height=b-t;o.caption=formatPath(path);if(o.caption.size()>4000)throw Error("Too many points for one shape");
            p.objects.push_back(o);commit(p);selectedObject=o.id;inspectOnline=false;put(objectId,o.id);refreshInspector();trace.log(Severity::info,"Engineering","Added "+o.id+" to "+offChart);}
        catch(const std::exception& e){trace.log(Severity::error,"Chart",e.what());}
    }
    void dropType(const std::string& type,int px,int py){if(type=="GraphicPolyline"||type=="GraphicPolygon"){beginChartDraw(type);return;}try{if(noEditor||couplingEditor||projectEditor||portalEditor||hardwareEditor||otherEditor){activateEditor(ui::EditorPage::charts);relayout();}syncDraft();if(!library.count(type))throw Error("Component type unavailable");auto p=offline;Object o;o.type=type;o.chart=offChart;int n=1;do{o.id=type+"_"+std::to_string(n++);}while(std::any_of(p.objects.begin(),p.objects.end(),[&](auto& a){return a.id==o.id;}));o.x=snapCoordinate(offView.worldX(px),snap);o.y=snapCoordinate(offView.worldY(py),snap);componentSize(library.at(type),-1,-1,o.width,o.height);if(isPlcConnector(type)){o.width=160;o.height=32;}else if(type=="GraphicText"){o.width=180;o.height=32;o.caption="Text";}else if(type=="GraphicLine"){o.width=160;o.height=20;}else if(type=="GraphicArc"){o.width=120;o.height=60;}p.objects.push_back(o);commit(p);selectedObject=o.id;inspectOnline=false;put(objectId,o.id);refreshInspector();trace.log(Severity::info,"Engineering","Added "+o.id+" to "+offChart);}catch(const std::exception& e){trace.log(Severity::error,"Chart",e.what());}}
    LRESULT customDraw(NMHDR* n){
        namespace S=ui::simit;
        if(n->hwndFrom==nav||n->hwndFrom==devNav){S::TreeStyle style;style.action=[this](HTREEITEM i){if(!navActions.count(i))return false;wchar_t t[16]{};TVITEMW it{};it.mask=TVIF_TEXT;it.hItem=i;it.pszText=t;it.cchTextMax=15;TreeView_GetItem(nav,&it);return std::wstring_view(t).rfind(L"New ",0)==0||std::wstring_view(t)==L"Start";};style.muted=[this](HTREEITEM i){return navMuted.count(i)>0;};return S::drawTree(*reinterpret_cast<NMTVCUSTOMDRAW*>(n),style);}
        if(n->hwndFrom==libList||n->hwndFrom==templateList||n->hwndFrom==projectList||(n->hwndFrom==devCard&&devCard)){S::TreeStyle style;style.back=S::content2;style.line=S::content2;style.sections=true;style.action=[this](HTREEITEM i){return templateFiles.count(i)&&templateFiles.at(i).empty();};return S::drawTree(*reinterpret_cast<NMTVCUSTOMDRAW*>(n),style);}
        wchar_t kind[32]{};GetClassNameW(n->hwndFrom,kind,32);
        if(_wcsicmp(kind,WC_LISTVIEWW)==0){S::ListStyle style;
#ifndef HYDRA_DEV
            if(n->hwndFrom==inspector)style.cell=[this](int row,int column){return column==1&&row>=0&&size_t(row)<propertyRows.size()&&propertyRows[size_t(row)].editable?0xFFFFFFu:S::content;};
#endif
            if(n->hwndFrom==diagList)style.row=0xFFFFFF;
#ifdef HYDRA_DEV
            if(n->hwndFrom==devGrid)style.cell=[this](int row,int){return row>=0&&size_t(row)<devRows.size()&&devRows[size_t(row)].role=="new"?S::newRow:S::content;};
#endif
            return S::drawList(*reinterpret_cast<NMLVCUSTOMDRAW*>(n),style);}
        return CDRF_DODEFAULT;
    }
    void notify(NMHDR* n){
#ifdef HYDRA_DEV
        if(n->hwndFrom==devCard&&devCard&&n->code==NM_DBLCLK){auto item=TreeView_GetSelection(devCard);if(auto it=devCardActions.find(item);it!=devCardActions.end()){auto act=it->second;try{act();}catch(const std::exception& e){lastError=e.what();trace.log(Severity::error,"Engineering",e.what());}}return;}
        if(n->hwndFrom==devSignals&&devSignals){const int i=ListView_GetNextItem(devSignals,-1,LVNI_SELECTED);if(i<0)return;const auto name=cell(devSignals,i,0);
            if(n->code==LVN_ITEMCHANGED)putw(devHelp,wide("Signal type:  "+cell(devSignals,i,1)+"\r\nData type:  "+cell(devSignals,i,2)));
            if(n->code==NM_DBLCLK&&codePage()&&shownSection!=-2){auto w=wide(name);SendMessageW(source,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(w.c_str()));SetFocus(source);}return;}
        if(n->hwndFrom==devGrid&&devGrid&&n->code==LVN_ITEMCHANGED){if(ListView_GetNextItem(devGrid,-1,LVNI_SELECTED)>=0){cardEnum.clear();cardConn.clear();}refreshInspector();InvalidateRect(win,nullptr,FALSE);}
#endif
        if(n->hwndFrom==signalTable&&signalTable&&n->code==LVN_ITEMCHANGED){const int i=ListView_GetNextItem(signalTable,-1,LVNI_SELECTED);if(i>=0){const auto kind=cell(signalTable,i,5);putw(signalHint,wide("Origin:  "+std::string(kind.rfind("PLC",0)==0?"Coupling":"Model")+"\r\nSignal type:  "+(kind.find("OUT")!=std::string::npos||kind=="PLC I"?"Output":"Input")+"\r\nData type:  "+cell(signalTable,i,2)));}}
#ifndef HYDRA_DEV
        if((n->hwndFrom==hwTable||n->hwndFrom==hwOutTable)&&n->hwndFrom&&n->code==LVN_ITEMCHANGED){refreshInspector();InvalidateRect(win,nullptr,FALSE);return;}
        if(n->hwndFrom==distList&&distList){const int i=ListView_GetNextItem(distList,-1,LVNI_SELECTED);if(i>=0&&size_t(i)<offline.stations.size()){stationShown=offline.stations[size_t(i)].name;if(n->code==NM_DBLCLK)openWorkspace(ui::EditorPage::hardware);}if(n->code==LVN_ITEMCHANGED){refreshInspector();InvalidateRect(win,nullptr,FALSE);}return;}
        if(n->hwndFrom==resultList&&resultList&&n->code==NM_DBLCLK){const int i=ListView_GetNextItem(resultList,-1,LVNI_SELECTED);if(i>=0&&size_t(i)<findHits.size()&&!findHits[size_t(i)].first.empty()){auto hit=findHits[size_t(i)];setMode(ui::View::offline);openChart(hit.first);selectedObject=hit.second;refreshInspector();InvalidateRect(offlineCanvas,nullptr,FALSE);}return;}
        if((n->hwndFrom==templateList||n->hwndFrom==projectList)&&n->code==NM_DBLCLK){auto item=TreeView_GetSelection(n->hwndFrom);
            if(n->hwndFrom==projectList&&projectFiles.count(item)){if(discardDraft()){openRequest=projectFiles.at(item);command(OPEN);refreshProjects();}return;}
            if(n->hwndFrom==templateList&&templateFiles.count(item)){auto file=templateFiles.at(item);if(file.empty()){command(TEMPLATENEW);return;}syncDraft();auto name=file.stem().string();std::string chart=name;for(int k=2;std::find(offline.charts.begin(),offline.charts.end(),chart)!=offline.charts.end();++k)chart=name+std::to_string(k);
                auto result=instantiateChartTemplate(offline,library,read(file),chart,chart+"_");commit(std::move(result));setMode(ui::View::offline);openChart(chart);trace.log(Severity::info,"Template","Instantiated "+name+" as chart "+chart);return;}}
#endif
        if(n->idFrom==PROPERTYTABS){if(n->code==TCN_SELCHANGE){finishCellEdit(true);refreshInspector();}return;}if(n->idFrom==INSPECTOR&&n->code==NM_CLICK){LVHITTESTINFO hit{};hit.pt=reinterpret_cast<NMITEMACTIVATE*>(n)->ptAction;if(ListView_SubItemHitTest(inspector,&hit)>=0&&hit.iSubItem==1)PostMessageW(win,WM_APP+20,WPARAM(hit.iItem),0);return;}if(n->idFrom==INSPECTOR&&n->code==LVN_BEGINSCROLL){finishCellEdit(true);return;}if(n->idFrom==DEVTABS&&n->code==TCN_SELCHANGE){auto i=TabCtrl_GetCurSel(devTabs);if(i>=0&&i<7)setDevPage(i);return;}if(n->idFrom==EDITORTABS&&n->code==TCN_SELCHANGE){int i=TabCtrl_GetCurSel(editorTabs);if(i>=0&&size_t(i)<renderedEditors.size())openWorkspace(renderedEditors[size_t(i)]);return;}if(n->idFrom==NAV&&n->code==TVN_SELCHANGEDW&&!refreshingNav){auto item=reinterpret_cast<NMTREEVIEWW*>(n)->itemNew.hItem;if(navStations.count(item)){syncDraft();stationShown=navStations.at(item);openWorkspace(ui::EditorPage::hardware);}else if(navCharts.count(item)){auto chart=navCharts.at(item);if(viewMode==ui::View::online)setMode(ui::View::offline);openChart(chart);}else if(navOnlineCharts.count(item)){auto chart=navOnlineCharts.at(item);if(viewMode==ui::View::offline)setMode(ui::View::online);openChart(chart);}}else if(n->idFrom==NAV&&n->code==NM_DBLCLK){auto node=TreeView_GetSelection(nav);
            if(navScripts.count(node)){openScript(navScripts.at(node));return;}
            if(navSnapshots.count(node)){try{loadSnapshot(navSnapshots.at(node));}catch(const std::exception& e){lastError=e.what();trace.log(Severity::error,"Snapshot",e.what());}return;}
            if(navBacktracks.count(node)){try{runtime->restoreBacktrack(navBacktracks.at(node),true);startCouplings();setMode(ui::View::online);navKey.clear();}catch(const std::exception& e){lastError=e.what();trace.log(Severity::error,"Backtracking",e.what());}return;}if(navCharts.count(node)){openChart(navCharts.at(node));return;}if(navOnlineCharts.count(node)){openChart(navOnlineCharts.at(node));return;}if(auto action=navActions.find(node);action!=navActions.end())command(action->second);}else if(n->idFrom==SIGNALTABLE&&n->code==LVN_BEGINDRAG&&!inspectOnline&&!noEditor&&!couplingEditor&&!projectEditor&&!portalEditor&&!hardwareEditor&&!otherEditor&&!otherEditor){auto i=reinterpret_cast<NMLISTVIEW*>(n)->iItem;if(i>=0&&size_t(i)<signalTags.size()&&!signalTags[size_t(i)].empty()){tagDrag=signalTags[size_t(i)];SetCapture(win);SetCursor(LoadCursorW(nullptr,IDC_CROSS));}}else if(n->idFrom==PROJECTTABLE&&n->code==NM_DBLCLK){int row=ListView_GetNextItem(projectTable,-1,LVNI_SELECTED);if(row>=0&&size_t(row)<projectRows.size()){auto [cmd,chart]=projectRows[size_t(row)];if(cmd==0){setMode(ui::View::offline);selectChart(true,chart);}else command(cmd);}}else if(n->idFrom==TAGTABLE&&n->code==LVN_COLUMNCLICK){int col=reinterpret_cast<NMLISTVIEW*>(n)->iSubItem;if(tagSort==col)tagAscending=!tagAscending;else{tagSort=col;tagAscending=true;}tagKey.clear();refreshTags();}else if(n->idFrom==TAGTABLE&&n->code==NM_CLICK){LVHITTESTINFO hit{};hit.pt=reinterpret_cast<NMITEMACTIVATE*>(n)->ptAction;if(ListView_SubItemHitTest(tagTable,&hit)>=0)PostMessageW(win,WM_APP+22,WPARAM(hit.iItem),hit.iSubItem);}else if(n->idFrom==TAGTABLE&&n->code==LVN_BEGINSCROLL)finishCellEdit(true);else if((n->idFrom==DEVGRID||n->idFrom==DEVGENERALGRID)&&n->code==NM_CLICK){LVHITTESTINFO hit{};hit.pt=reinterpret_cast<NMITEMACTIVATE*>(n)->ptAction;if(ListView_SubItemHitTest(n->hwndFrom,&hit)>=0)PostMessageW(win,WM_APP+23,WPARAM(hit.iItem),MAKELPARAM(hit.iSubItem,n->idFrom==DEVGENERALGRID));}else if((n->idFrom==DEVGRID||n->idFrom==DEVGENERALGRID)&&n->code==LVN_BEGINSCROLL)finishCellEdit(true);else if(n->idFrom==LIBLIST&&n->code==TVN_SELCHANGEDW&&!refreshingLibrary){if(libraryPreview)InvalidateRect(libraryPreview,nullptr,FALSE);}else if(n->idFrom==DEVNAV&&n->code==TVN_SELCHANGEDW&&!refreshingDev){auto node=reinterpret_cast<NMTREEVIEWW*>(n)->itemNew.hItem;for(int i=0;i<PG_COUNT;++i)if(devNodes[size_t(i)]==node){setDevPage(i);break;}}else if(n->idFrom==TASKTABS&&n->code==TCN_SELCHANGE){taskPage=TabCtrl_GetCurSel(taskTabs);if(taskPage==0||taskPage==4||taskPage==5){put(libSearch,"");SendMessageW(libSearch,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(taskPage==0?L"Filter components...":taskPage==4?L"Filter controls...":L"Filter graphics..."));refreshLibList();}relayout();}else if(n->idFrom==PLCTABLE&&n->code==NM_DBLCLK)command(PLCSTATUS);else if((n->idFrom==OFFTAB||n->idFrom==ONTAB)&&n->code==TCN_SELCHANGE){bool off=n->idFrom==OFFTAB;auto names=(off?offChartTabs:onChartTabs).visible(off?offline.charts:online.plant.charts);int i=TabCtrl_GetCurSel(n->hwndFrom);if(i>=0&&size_t(i)<names.size())selectChart(off,names[i]);}else if(n->idFrom==LIBLIST&&(n->code==TVN_BEGINDRAGW||n->code==NM_DBLCLK)){auto node=n->code==TVN_BEGINDRAGW?reinterpret_cast<NMTREEVIEWW*>(n)->itemNew.hItem:TreeView_GetSelection(libList);auto at=libraryLeaves.find(node);if(at==libraryLeaves.end())return;auto type=at->second;if(viewMode==ui::View::online)setMode(ui::View::offline);if(n->code==NM_DBLCLK)dropType(type,40,40);else{libDrag=type;SetCapture(win);SetCursor(LoadCursorW(nullptr,IDC_CROSS));}}else if(n->idFrom==DEVGENERALGRID&&n->code==NM_DBLCLK)command(DEVGENERAL);else if(n->idFrom==DEVGRID&&n->code==NM_DBLCLK)command(DEVGRIDEDIT);else if(n->idFrom==INSPECTOR&&n->code==NM_DBLCLK)command(PROPERTYPANEL);}
    // Prints the visible chart, scaled to the page (SIMIT: Project > Print).
    void printChart(){
        HWND canvas=onlineCanvas&&IsWindowVisible(onlineCanvas)&&viewMode==ui::View::online?onlineCanvas:offlineCanvas;if(!canvas||!IsWindowVisible(canvas))throw Error("Open a chart to print");
        RECT rc{};GetClientRect(canvas,&rc);if(rc.right<=0||rc.bottom<=0)throw Error("The chart is not visible");
        HDC screen=GetDC(canvas);HDC copy=CreateCompatibleDC(screen);HBITMAP image=CreateCompatibleBitmap(screen,rc.right,rc.bottom);auto old=SelectObject(copy,image);BitBlt(copy,0,0,rc.right,rc.bottom,screen,0,0,SRCCOPY);SelectObject(copy,old);ReleaseDC(canvas,screen);
        PRINTDLGW pd{};pd.lStructSize=sizeof(pd);pd.hwndOwner=win;pd.Flags=PD_RETURNDC|PD_NOSELECTION|PD_NOPAGENUMS;
        if(!PrintDlgW(&pd)||!pd.hDC){DeleteDC(copy);DeleteObject(image);if(pd.hDevMode)GlobalFree(pd.hDevMode);if(pd.hDevNames)GlobalFree(pd.hDevNames);return;}
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=rc.right;bi.bmiHeader.biHeight=-rc.bottom;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        std::vector<std::uint32_t> pixels(size_t(rc.right)*size_t(rc.bottom));GetDIBits(copy,image,0,UINT(rc.bottom),pixels.data(),&bi,DIB_RGB_COLORS);DeleteDC(copy);DeleteObject(image);
        const auto title=wide((viewMode==ui::View::online?onChart:offChart)+(path.empty()?std::string():" - "+path.filename().string()));DOCINFOW di{};di.cbSize=sizeof(di);di.lpszDocName=title.c_str();
        bool ok=StartDocW(pd.hDC,&di)>0&&StartPage(pd.hDC)>0;
        if(ok){const int pw=GetDeviceCaps(pd.hDC,HORZRES),ph=GetDeviceCaps(pd.hDC,VERTRES),margin=pw/20;const int top=margin+ph/30;
            const double k=std::min(double(pw-2*margin)/rc.right,double(ph-top-margin)/rc.bottom);const int w=int(rc.right*k),h=int(rc.bottom*k);
            TextOutW(pd.hDC,margin,margin,title.c_str(),int(title.size()));SetStretchBltMode(pd.hDC,HALFTONE);
            StretchDIBits(pd.hDC,margin,top,w,h,0,0,rc.right,rc.bottom,pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);ok=EndPage(pd.hDC)>0&&EndDoc(pd.hDC)>0;}
        else AbortDoc(pd.hDC);
        DeleteDC(pd.hDC);if(pd.hDevMode)GlobalFree(pd.hDevMode);if(pd.hDevNames)GlobalFree(pd.hDevNames);
        if(!ok)throw Error("Printing failed");trace.log(Severity::info,"Project","Printed chart "+std::string(viewMode==ui::View::online?onChart:offChart));
    }
    fs::path choose(bool save,const wchar_t* filterName,const wchar_t* ext){wchar_t file[32768]{};OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=win;of.lpstrFilter=filterName;of.lpstrFile=file;of.nMaxFile=32768;of.lpstrDefExt=ext;of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);if(save?GetSaveFileNameW(&of):GetOpenFileNameW(&of))return file;return {};}
    void refreshOfflineViews(){validateOfflineSelection();refreshHardware();updateNav();refreshInspector();refreshTags();refreshProjectManager();refreshSignalTable();if(libraryScope&&(SendMessageW(libraryScope,CB_GETCURSEL,0,0)==0||SendMessageW(libraryScope,CB_GETCURSEL,0,0)==4))refreshLibList();}
    void refreshOffline(){syncDraft();refreshOfflineViews();InvalidateRect(offlineCanvas,nullptr,TRUE);trace.log(Severity::info,"Engineering","Offline chart refreshed: "+std::to_string(offline.objects.size())+" objects");}
    void commit(Plant p){cancelWire();normalizePins(p,library);offline=parsePlant(serialize(p));auto t=serialize(offline);history.record(t);put(editor,t);if(std::find(offline.charts.begin(),offline.charts.end(),offChart)==offline.charts.end())offChart="Main";validateOfflineSelection();updateNav();refreshInspector();refreshTags();refreshProjectManager();refreshSignalTable();if(libraryScope&&(SendMessageW(libraryScope,CB_GETCURSEL,0,0)==0||SendMessageW(libraryScope,CB_GETCURSEL,0,0)==4))refreshLibList();InvalidateRect(offlineCanvas,nullptr,FALSE);}
    bool busy(){return build.valid()||devBuild.valid();}
    void visualCommit(const Definition& d){auto t=serializeDefinition(d);parseDefinition(t);put(editor,t);trace.log(Severity::info,"Visualization","Updated visual resources for "+d.name);}
    VisualLookup defaultLookup(const Definition& d,const Object* o=nullptr){return [&d,o](const std::string& f)->std::optional<double>{if(o&&f.rfind("param.",0)==0){auto it=o->params.find(f.substr(6));if(it!=o->params.end())return it->second;}return visualDefault(d,f);};}
    static std::uint32_t colorInput(const std::string& t){size_t n=0;auto v=std::stoul(t,&n,16);if(n!=t.size()||v>0xffffff)throw Error("RGB must be a hexadecimal RRGGBB value");return static_cast<std::uint32_t>(v);}
    static std::string colorText(unsigned c){std::ostringstream o;o<<std::hex<<std::setfill('0')<<std::setw(6)<<c;return o.str();}
    void authorVisual(int cmd,int initial=-1){auto d=parseDefinition(text(editor));if(cmd==VISANCHOR){std::vector<std::string> anchors;Object obj;obj.in=d.in.max;obj.out=d.out.max;anchors=ports(obj,d);if(d.in.max>0)anchors.push_back("I*");if(d.out.max>0)anchors.push_back("O*");for(auto& v:d.inputs)anchors.push_back("input."+v.name);for(auto& v:d.outputs)anchors.push_back("output."+v.name);auto a=form(win,L"Connector anchor (0..100)",{pick(L"Connector","",anchors),pick(L"Operation","set",{"set","remove"}),{L"X","0"},{L"Start Y","20"},{L"End Y (same for exact port)","80"}});if(!a)return;auto& v=*a;auto it=std::find_if(d.anchors.begin(),d.anchors.end(),[&](const auto& x){return x.port==v[0];});if(v[1]=="remove"){if(it==d.anchors.end())throw Error("Anchor not found");d.anchors.erase(it);}else if(v[1]=="set"){VisualAnchor x{v[0],number(v[2]),number(v[3]),number(v[4])};if(it==d.anchors.end())d.anchors.push_back(x);else *it=x;}else throw Error("Use set or remove");visualCommit(d);return;}
        int index=initial;VisualShape s;s.view=devView();if(index>=0)s=d.visuals.at(index);else if(cmd!=VISADD){auto a=form(win,L"Select visualization",{pick(L"View",devView(),{"basic","link","window"}),{L"Preview inlet count",std::to_string(d.in.def)},{L"Preview outlet count",std::to_string(d.out.def)},{L"Primitive index (1-based; 0 = select visually)","0"}});if(!a)return;auto& v=*a;if(v[0]!="basic"&&v[0]!="link"&&v[0]!="window")throw Error("Unknown visual view");int ni=integer(v[1]),no=integer(v[2]);if(ni<d.in.min||ni>d.in.max||no<d.out.min||no>d.out.max)throw Error("Preview dimensions outside permitted range");VisualPreview preview;preview.definition=d;preview.view=v[0];preview.ni=ni;preview.no=no;preview.lookup=defaultLookup(d);preview.editing=cmd!=VISPREVIEW;preview.error=[this](const std::string& e){trace.log(Severity::error,"Visualization",e);};int requested=integer(v[3]);if(requested<0||requested>int(d.visuals.size()))throw Error("Primitive index outside range");if(requested&&cmd!=VISPREVIEW){index=requested-1;if(d.visuals[index].view!=v[0])throw Error("Primitive belongs to a different view");}else index=preview.show(win);if(index<0)return;if(cmd==VISREMOVE){d.visuals.erase(d.visuals.begin()+index);visualCommit(d);return;}s=d.visuals.at(index);}
        std::vector<std::string> bindingFields{"-"};auto addFields=[&](const char* role,const auto& fields){for(auto& v:fields)bindingFields.push_back(std::string(role)+"."+v.name);};addFields("param",d.params);addFields("input",d.inputs);addFields("output",d.outputs);addFields("state",d.states);auto a=form(win,L"Vector primitive (coordinates 0..100)",{pick(L"View",s.view,{"basic","link","window"}),pick(L"Primitive kind",s.kind,{"rect","ellipse","line","lineup","text","control","path"}),{L"Geometry: X Y Width Height",num(s.x)+" "+num(s.y)+" "+num(s.w)+" "+num(s.h)},{L"RGB (hex)",colorText(s.color)},{L"Alternate RGB (hex)",colorText(s.alternate)},{L"Caption / value prefix",s.caption},pick(L"Binding",s.property,{"none","visible","color","width","height","text"}),pick(L"Bound variable",s.field,bindingFields),{L"Range: low high",num(s.low)+" "+num(s.high)}});if(!a)return;auto& v=*a;s.view=v[0];s.kind=v[1];std::istringstream geom(v[2]),range(v[8]);std::string extra;if(!(geom>>s.x>>s.y>>s.w>>s.h)||geom>>extra)throw Error("Enter four geometry values");if(!(range>>s.low>>s.high)||range>>extra)throw Error("Enter two range values");s.color=colorInput(v[3]);s.alternate=colorInput(v[4]);s.caption=v[5];s.property=v[6];s.field=v[7];if(s.kind!="path")s.path.clear();if(index<0)d.visuals.push_back(s);else d.visuals.at(index)=s;visualCommit(d);
    }
    void openOperatingWindow(){if(!runtime||onlineSelected.empty())throw Error("Select an online object first");auto snapshot=runtime->snapshot();auto it=std::find_if(snapshot.plant.objects.begin(),snapshot.plant.objects.end(),[&](const auto& o){return o.id==onlineSelected;});if(it==snapshot.plant.objects.end())throw Error("Online object no longer exists");auto object=it->id,revision=snapshot.revision;auto d=snapshot.library.at(it->type);if(std::none_of(d.visuals.begin(),d.visuals.end(),[](const auto& s){return s.view=="window";}))throw Error("No published operating window; use the online inspector");VisualPreview p;p.definition=d;p.view="window";p.lookup=[&](const std::string& f)->std::optional<double>{for(auto& x:snapshot.values){auto role=x.role==parameter?"param":x.role==state?"state":x.role==input?"input":"output";if(x.object==object&&f==std::string(role)+"."+x.name)return x.value;}return {};};p.refresh=[&]{snapshot=runtime->snapshot();if(snapshot.revision!=revision)throw Error("Operating window revision changed");};p.tune=[&](const std::string& f,double value){p.refresh();for(auto& x:snapshot.values)if(x.object==object&&x.role==parameter&&x.tunable&&f=="param."+x.name){runtime->setParameter(x.index,value);return;}throw Error("Parameter not available or not online-tunable");};p.error=[this](const std::string& e){trace.log(Severity::error,"OperatingWindow",e);};trace.log(Severity::info,"OperatingWindow","Opened "+object+" in "+revision);p.show(win);trace.log(Severity::debug,"OperatingWindow","Closed "+object);}
    void refreshCouplingTable(){if(!plcTable||!runtime)return;auto c=runtime->couplingStatus();std::string status=(runtime->modbusListening()?"127.0.0.1:"+std::to_string(runtime->modbusPort()):"Local loopback / server stopped")+std::string(runtime->modbusConnected()?" | Connected":" | No TCP client")+"\r\n"+(c.configured?(online.running?"Running":"Paused / last accepted values"):"No online mappings; open PLC configuration / tags")+"\r\nRequests: "+std::to_string(c.requests)+" | Failed: "+std::to_string(c.rejected+c.failed);if(wtext(plcLabel)!=wide(status))putw(plcLabel,wide(status));std::vector<std::array<std::string,4>> rows;std::string key;for(auto& f:c.fields){auto* def=parameterDef(online.library,online.plant,f.mapping.object,f.mapping.name,f.mapping.role);auto display=parameterDisplay(def,f.value);std::string quality=f.pending?"Queued":!registerValueValid(f.mapping.type,f.value)?"Bad encoding":online.running?"Accepted":"Held";std::array<std::string,4> row{(f.mapping.direction==Direction::command?"HR ":"IR ")+std::to_string(f.mapping.address),f.mapping.object+"."+f.mapping.name,display,quality};for(auto& v:row)key+=v+'\t';rows.push_back(std::move(row));}if(key==plcKey)return;plcKey=key;int selected=ListView_GetNextItem(plcTable,-1,LVNI_SELECTED);SendMessageW(plcTable,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(plcTable);for(size_t i=0;i<rows.size();++i)for(int j=0;j<4;++j)setCell(plcTable,static_cast<int>(i),j,rows[i][static_cast<size_t>(j)]);if(selected>=0&&static_cast<size_t>(selected)<rows.size())ListView_SetItemState(plcTable,selected,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);SendMessageW(plcTable,WM_SETREDRAW,TRUE,0);InvalidateRect(plcTable,nullptr,FALSE);}
    std::vector<Mapping> currentMappings(){std::vector<Mapping> m;for(auto& f:runtime->couplingStatus().fields)m.push_back(f.mapping);return m;}
    std::string couplingSummary(){auto c=runtime->couplingStatus();std::ostringstream s;s<<"Local Modbus TCP: "<<(runtime->modbusListening()?"127.0.0.1:"+std::to_string(runtime->modbusPort()):"Stopped")<<"\r\nClient: "<<(runtime->modbusConnected()?"Connected":"None")<<"\r\nRevision: "<<(c.configured?c.revision:"Not mapped")<<"\r\nRequests: "<<c.requests<<" | rejected: "<<c.rejected<<"\r\nAccepted writes: "<<c.accepted<<"\r\nApplied batches: "<<c.applied<<" | failed: "<<c.failed<<"\r\n\r\nZero-based addresses | high word first\r\n";for(auto& f:c.fields)s<<(f.mapping.direction==Direction::command?"HR ":"IR ")<<f.mapping.address<<" "<<f.mapping.object<<"."<<f.mapping.name<<" = "<<f.value<<(f.pending?" [queued]":"")<<"\r\n";return s.str();}
    void couplingDetails(){auto c=runtime->couplingStatus();FormField list(L"Mapped signals","");if(plcTable){int row=ListView_GetNextItem(plcTable,-1,LVNI_SELECTED);if(row>=0&&static_cast<size_t>(row)<c.fields.size())list.value=std::to_string(row);}for(size_t i=0;i<c.fields.size();++i){auto& f=c.fields[i];list.choices.emplace_back(std::to_string(i),(f.mapping.direction==Direction::command?"HR ":"IR ")+std::to_string(f.mapping.address)+" "+f.mapping.object+"."+f.mapping.name+" = "+num(f.value));}if(list.choices.empty()){notice(win,wide(couplingSummary()).c_str(),L"Coupling status",MB_OK);return;}auto selected=form(win,L"Coupling signals (select for details)",{list});if(!selected)return;auto& f=c.fields.at(static_cast<size_t>(integer((*selected)[0])));auto summary=couplingSummary();std::string detail=summary.substr(0,summary.find("Zero-based"));detail+=f.mapping.object+"."+f.mapping.name+"\nAddress: "+std::to_string(f.mapping.address)+"\nEncoding: "+(registerWidth(f.mapping.type)==2?"32 bit, high word first":"16 bit")+"\nAccepted value: "+num(f.value)+"\nPending: "+(f.pending?num(*f.pending):"None");notice(win,wide(detail).c_str(),L"Mapped signal details",MB_OK|MB_ICONINFORMATION);}
    bool showDiagnosticSource(const TraceEntry& e){
        if(!source||e.source!="Compiler"||e.severity<Severity::warning||compileType.empty())return false;
        auto file="component_"+compileType+".hpp(";auto pos=e.message.find(file);if(pos==e.message.npos)return false;
        if(e.seq<=compileSequence||fullSource()!=compiledSource||text(editor)!=compiledDefinition)throw Error("This diagnostic belongs to an earlier draft. Compile the current component to refresh locations.");
        auto start=pos+file.size(),end=e.message.find_first_not_of("0123456789",start);
        if(end==start||end==std::string::npos||(e.message[end]!=','&&e.message[end]!=')'))return false;
        int line=integer(e.message.substr(start,end-start));if(line<1)return false;
        auto cp=SendMessageW(source,EM_LINEINDEX,line-1,0);if(cp<0)return false;setDevPage(2);SetFocus(source);
        auto len=SendMessageW(source,EM_LINELENGTH,cp,0);SendMessageW(source,EM_SETSEL,cp,cp+len);SendMessageW(source,EM_SCROLLCARET,0,0);
        trace.log(Severity::info,"Editor","Opened behaviour line "+std::to_string(line));return true;
    }
    void completeSource(){
        if(!source)return;
        try{auto d=parseDefinition(text(editor));codeEditor.suggest(&d);}
        catch(const Error&){codeEditor.suggest(nullptr);}
    }
    bool available(int id){
        const bool engineering=viewMode!=ui::View::online;
#ifdef HYDRA_DEV
        if(id==UNDO||id==REDO)return codePage();
#endif
        if(id==HWIMPORT)return true;
        if(id==HWREMOVE||id==HWADDTAG)return shownStation()!=nullptr;
        if(id==HWCONNECT)return shownStation()!=nullptr&&runtime&&online.loaded&&!(s7&&s7->running());
        if(id==HWDISCONNECT)return s7&&s7->running();
        switch(id){
            case COMPILE:case PUBLISH:case PUBLISHGLOBAL:case DEVTEST:return !busy();
            case LOAD:return prepared.has_value()&&!busy();
            case START:return runtime&&!busy()&&!online.running&&(online.loaded||!offline.objects.empty());
            case STEP:return online.loaded&&!online.running;
            case PAUSE:return online.running;
            case RESET:case PARAM:case TRENDSTART:return online.loaded;
            case SNAPCAPTURE:return online.loaded;
            case SNAPRESTORE:return online.loaded&&nav&&navSnapshots.count(TreeView_GetSelection(nav))>0;
            case SNAPDELETE:return nav&&navSnapshots.count(TreeView_GetSelection(nav))>0;
            case FORCEINPUT:case FORCERELEASE:
            case PLCADD:case PLCREMOVE:return online.loaded&&!online.running;
            case PLCWRITE:return online.loaded&&runtime&&runtime->couplingStatus().configured;
            case ADD:case PLANTWIRE:case PLANTMEDIA:case LINEVARS:case CHARTADD:return engineering;
            case PLANTLINK:case PLANTUNLINK:return engineering&&!offline.objects.empty();
            case OBJECTRENAME:case OBJECTCOPY:case REMOVE:case PORTS:case PLANTPROPERTY:case CHARTMOVE:return engineering&&!inspectOnline&&!selectedObject.empty()&&std::any_of(offline.objects.begin(),offline.objects.end(),[&](const Object& o){return o.id==selectedObject&&o.chart==offChart;});
            case OBJECTPASTE:return engineering&&copiedObject.has_value();
            case CHARTRENAME:case CHARTREMOVE:return engineering&&!inspectOnline&&offChart!="Main";
            case CHARTCLOSETAB:return runtime&&(inspectOnline?onChartTabs.visible(online.plant.charts).size():offChartTabs.visible(offline.charts).size())>1;
            case UNDO:return engineering&&(history.canUndo()||(rawVisible&&text(editor)!=history.current()));
            case REDO:return engineering&&history.canRedo();
            case VISWINDOW:return online.loaded&&!onlineSelected.empty();
            case PROPERTYPANEL:return selectedProperty()&&selectedProperty()->editable;
            case PROPERTYDEFAULT:return selectedProperty()&&selectedProperty()->resettable;
            case EDITORCLOSE:return runtime&&editors.active()!=ui::EditorPage::none;
#ifdef HYDRA_DEV
            case EDITORCLOSEALL:return devShown&&!devOpen.empty();
#else
            case EDITORCLOSEALL:return runtime&&!editors.pages().empty()&&editorOpen();
#endif
            case PORTAL:case TOGGLEPROPERTIES:case PORTALNEW:case PORTALOPEN:case PORTALSIGNAL:case PORTALCHEM:case PORTALTHERMAL:case PORTALPLC:case PORTALCONTROLS:case PORTALCONNECTORS:case PORTALPROJECT:return runtime!=nullptr;
            case TAGEDIT:case TAGDELETE:return couplingEditor&&selectedTag().has_value();
            case TAGUNBIND:{auto i=selectedTag();return couplingEditor&&i&&tagBound(offline.plcTags[*i]);}
            case TAGAPPLY:return online.loaded&&!online.running&&runtime&&!runtime->modbusListening()&&!offline.plcTags.empty()&&text(editor)==activeText&&std::all_of(offline.plcTags.begin(),offline.plcTags.end(),tagBound);
            case TAGSTART:{if(!online.loaded||!runtime||runtime->modbusListening()||offline.plcTags.empty()||text(editor)!=activeText)return false;auto state=runtime->couplingStatus();if(!state.configured||state.fields.size()!=offline.plcTags.size())return false;for(size_t i=0;i<state.fields.size();++i)if(state.fields[i].mapping!=offline.plcTags[i].mapping)return false;return true;}
            case PLCSTOP:return runtime&&(runtime->modbusListening()||runtime->couplingStatus().configured);
            case LIBEDIT:case INSERTTYPE:return libList&&!selectedLibraryType().empty();
            case LIBCOPYPROJECT:return runtime&&engineering&&!path.empty()&&!selectedLibraryType().empty();
            case LIBCOPYUSED:return runtime&&engineering&&!path.empty()&&!offline.objects.empty();
            case ARCHIVE:return !path.empty();case RETRIEVE:return true;case PRINTCHART:return offlineCanvas&&IsWindowVisible(offlineCanvas)||onlineCanvas&&IsWindowVisible(onlineCanvas);
            case SCRIPTNEW:return !scriptDir().empty();case SCRIPTSTART:return online.loaded&&scriptEditor&&online.scriptStatus!="Running"&&online.scriptStatus!="Waiting"&&online.scriptStatus!="Dialog";case SCRIPTSTOP:return online.scriptStatus=="Running"||online.scriptStatus=="Waiting"||online.scriptStatus=="Dialog";
            case ANALYSIS:case SUADMIN:case LISTNEW:case MACRONEW:return false;
            case ROWUP:case ROWDOWN:case ROWDELETE:return gridPage()&&selectedDevRow()!=nullptr;
            case SIMINIT:case SIMSTART:return runtime&&!busy()&&!offline.objects.empty();
            case SIMEXIT:case MULTISTEP:return online.loaded&&(id==SIMEXIT||!online.running);
            case UNSPLIT:return viewMode==ui::View::split;case SPLITH:case SPLITV:return runtime&&online.loaded;
            case ZOOMIN:case ZOOMOUT:case ZOOMRESET:return runtime&&!noEditor&&editors.active()==ui::EditorPage::charts;
            case CUTCMD:case COPYCMD:case PASTECMD:return editorOpen();
            default:return true;
        }
    }
    void menuState(HMENU menu){
        for(int i=0;i<GetMenuItemCount(menu);++i){
            auto id=GetMenuItemID(menu,i);
            if(id>=NEW&&id<CMD_END)EnableMenuItem(menu,i,MF_BYPOSITION|(available(id)?MF_ENABLED:MF_GRAYED));
        }
    }
    bool context(HWND target,POINT screen){
        bool keyboard=screen.x==-1&&screen.y==-1;
        POINT local=screen;
        if(keyboard){RECT r{};GetClientRect(target,&r);local={r.right/2,r.bottom/2};screen=local;ClientToScreen(target,&screen);}
        else ScreenToClient(target,&local);
        using Item=std::pair<int,const wchar_t*>;
        std::vector<Item> items;
        if(tagTable&&target==tagTable){if(!keyboard){LVHITTESTINFO hit{};hit.pt=local;int row=ListView_HitTest(target,&hit);ListView_SetItemState(target,-1,0,LVIS_SELECTED|LVIS_FOCUSED);if(row>=0)ListView_SetItemState(target,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);}items={{TAGADD,L"Add tag..."},{TAGEDIT,L"Edit tag..."},{TAGUNBIND,L"Remove model assignment"},{TAGDELETE,L"Delete tag"},{TAGCSVIMPORT,L"Import tag CSV..."},{TAGCSVEXPORT,L"Export tag CSV..."},{TAGAPPLY,L"Apply to online revision"}};}else if(target==offlineCanvas||target==onlineCanvas){local=ui::logical(target,local);
            bool off=target==offlineCanvas;contextLink.reset();contextPort.clear();if(!keyboard)hitConnection(off,local);
            if(!keyboard){
                auto& p=off?offline:online.plant;
                auto& selected=off?selectedObject:onlineSelected;selected.clear();
                ChartGeometry g(off?offView:onView);
                for(auto it=p.objects.rbegin();it!=p.objects.rend();++it){auto q=g.pos(*it);if(it->chart==(off?offChart:onChart)&&local.x>=q.x&&local.y>=q.y&&local.x<=q.x+g.width(*it)&&local.y<=q.y+g.height(*it)){selected=it->id;break;}}
                if(off)put(objectId,selected);
            }
            inspectOnline=!off;insertPoint=local;refreshInspector();InvalidateRect(target,nullptr,FALSE);
            if(off && !selectedObject.empty())items={{PLANTPROPERTY,L"Object properties..."},{OBJECTRENAME,L"Rename object..."},{OBJECTCOPY,L"Copy object"},{CHARTMOVE,L"Move to chart..."},{COMPONENTINFO,L"Component information..."},{REMOVE,L"Remove object"}};
            else if(off)items={{ADD,L"Insert component..."},{OBJECTPASTE,L"Paste object here"},{CHARTADD,L"New chart..."},{GRIDTOGGLE,L"Toggle snap to grid"},{FITVIEW,L"Fit chart"}};
            else items={{VISWINDOW,L"Operating window..."},{PARAM,L"Tune parameter..."},{TRENDSTART,L"Record trend..."},{FITVIEW,L"Fit chart"}};
            if(!contextPort.empty())items.insert(items.begin(),{PORTINFO,L"Port details..."});
            if(contextLink){items.insert(items.begin(),{LINKINFO,L"Connection details..."});if(off)items.insert(items.begin()+1,{UNLINKHIT,L"Disconnect this connection"});}
        }else if(target==devGrid||target==inspector||target==devGeneralGrid||target==plcTable||target==tagTable||target==projectTable){
            int row=ListView_GetNextItem(target,-1,LVNI_SELECTED);
            if(!keyboard){LVHITTESTINFO hit{};hit.pt=local;row=ListView_HitTest(target,&hit);ListView_SetItemState(target,-1,0,LVIS_SELECTED|LVIS_FOCUSED);if(row>=0)ListView_SetItemState(target,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);}
            if(target==devGrid){if(row>=0)items.push_back({DEVGRIDEDIT,L"Edit selected field..."});items.push_back({DEVFIELD,L"Add field..."});}
            else if(target==tagTable)items={{TAGADD,L"Add tag..."},{TAGEDIT,L"Edit tag..."},{TAGUNBIND,L"Remove model assignment"},{TAGDELETE,L"Delete tag"},{TAGCSVIMPORT,L"Import tag CSV..."},{TAGCSVEXPORT,L"Export tag CSV..."}};
            else if(target==projectTable)items={{PROJECTCHECK,L"Consistency check"},{PLANTMEDIA,L"Project settings..."},{LINEVARS,L"Line variables..."},{COUPLINGEDITOR,L"Open PLC configuration"},{CHARTADD,L"New chart..."}};
            else if(target==devGeneralGrid)items={{DEVGENERAL,L"Component properties..."}};
            
            else if(target==inspector){if(row>=0)items.push_back({PROPERTYPANEL,L"Edit value"});if(!inspectOnline)items.push_back({PROPERTYDEFAULT,L"Restore library default"});items.push_back({COMPONENTINFO,L"Component information..."});}
            else items={{PLCSTATUS,L"Mapping details..."},{PLCADD,L"Add mapping..."},{PLCWRITE,L"Test command..."}};
        }else if(target==libList){
            if(!keyboard){TVHITTESTINFO hit{};hit.pt=local;auto node=TreeView_HitTest(libList,&hit);TreeView_SelectItem(libList,node);}
            items={{INSERTTYPE,L"Insert selected component"},{LIBEDIT,L"Open in HydraDEV..."},{LIBCOPYPROJECT,L"Copy selected type to project"},{LIBCOPYUSED,L"Copy all used types to project"},{LIBREFRESH,L"Refresh library"}};
        }else if(target==nav||target==offTabs||target==onTabs){
            if(!keyboard && target==nav){TVHITTESTINFO hit{};hit.pt=local;if(auto node=TreeView_HitTest(nav,&hit))TreeView_SelectItem(nav,node);}
            if(target!=nav){TCHITTESTINFO hit{};hit.pt=local;int i=keyboard?TabCtrl_GetCurSel(target):TabCtrl_HitTest(target,&hit);auto charts=(target==offTabs?offChartTabs:onChartTabs).visible(target==offTabs?offline.charts:online.plant.charts);if(i>=0&&size_t(i)<charts.size())selectChart(target==offTabs,charts[i]);}
            if((target==hwTable||target==hwOutTable)&&shownStation())items={{HWSIGEXPORT,L"Export signal table..."},{HWSIGIMPORT,L"Import signal table..."}};else
            if(target==nav&&navScripts.count(TreeView_GetSelection(nav))){openScript(navScripts.at(TreeView_GetSelection(nav)));items={{SCRIPTSTART,L"Start script"},{SCRIPTSTOP,L"Stop script"}};}else
            if(target==nav&&navSnapshots.count(TreeView_GetSelection(nav)))items={{SNAPRESTORE,L"Load snapshot"},{SNAPDELETE,L"Delete"}};else if(target==nav&&TreeView_GetSelection(nav)==snapshotNode)items={{SNAPCAPTURE,L"Take snapshot"}};else
            if(target==nav&&TreeView_GetSelection(nav)==couplingNode)items={{COUPLINGEDITOR,L"Open coupling editor"},{TAGCONFIG,L"Coupling settings..."},{TAGAPPLY,L"Apply tags to online"}};else if(target==nav&&TreeView_GetSelection(nav)==settingsNode)items={{PROJECTMANAGER,L"Open project manager"},{PLANTMEDIA,L"Project settings..."},{LINEVARS,L"Line variables..."},{PROJECTCHECK,L"Consistency check"}};else if(target==nav&&TreeView_GetSelection(nav)==monitorNode)items={{TRACEOPEN,L"Open HydraTrace"}};else if(target==nav&&TreeView_GetSelection(nav)==snapshotNode)items={{SNAPCAPTURE,L"Capture snapshot..."}};else if(target==nav&&navActions.count(TreeView_GetSelection(nav))){auto id=navActions.at(TreeView_GetSelection(nav));const wchar_t* name=id==TAGCONFIG?L"Station settings...":id==COUPLINGEDITOR?L"Open PLC tags":id==PROJECTCHECK?L"Run consistency check":id==PLANTMEDIA?L"Project settings...":id==COMPILE?L"Compile project":id==LOAD?L"Load prepared revision":id==START?L"Start simulation":id==PAUSE?L"Pause simulation":id==SNAPCAPTURE?L"Capture snapshot...":id==SNAPRESTORE?L"Restore snapshot...":id==TRENDSTART?L"Record trend...":id==TRENDSHOW?L"View recorded trend":id==TRACEOPEN?L"Open HydraTrace":id==CHARTADD?L"New chart...":L"Open";items={{id,name}};}else items={{FITVIEW,L"Fit chart"},{VIEWSPLIT,L"Compare revisions"}};
            if(target==offTabs||target==onTabs)items.insert(items.begin(),{CHARTCLOSETAB,L"Close chart tab (keep chart)"});
            if(target!=onTabs&&!inspectOnline&&(target!=nav||navCharts.count(TreeView_GetSelection(nav))||TreeView_GetSelection(nav)==newChartNode)){items.push_back({CHARTADD,L"New chart..."});items.push_back({CHARTRENAME,L"Rename / move chart..."});items.push_back({CHARTREMOVE,L"Remove empty chart"});}
        }else if(target==editorTabs){if(!keyboard){TCHITTESTINFO hit{};hit.pt=local;int i=TabCtrl_HitTest(target,&hit);if(i>=0&&size_t(i)<renderedEditors.size())openWorkspace(renderedEditors[size_t(i)]);}items={{EDITORCLOSE,L"Close active editor"},{PORTAL,L"Open portal"},{PROJECTMANAGER,L"Open project manager"},{COUPLINGEDITOR,L"Open PLC configuration"}};}else if(target==devPreview)items={{DEVVIEWADD,L"Add primitive..."},{DEVVIEWEDIT,L"Edit primitive..."},{DEVVIEWREMOVE,L"Remove primitive..."},{DEVVIEWPREVIEW,L"Preview..."}};
        else if(target==devNav)items={{DEVOPENLIB,L"Edit library component..."},{DEVNEWLIB,L"New component..."},{DEVDUPLIB,L"Duplicate component..."}};
        else return false;
        auto menu=CreatePopupMenu();if(!menu)return false;
        for(auto [id,label]:items)AppendMenuW(menu,MF_STRING|(available(id)?MF_ENABLED:MF_GRAYED),id,label);
        int selected=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,screen.x,screen.y,win,nullptr);DestroyMenu(menu);
        if(selected)command(selected);return true;
    }
    bool shareTrend=false;
    std::uint64_t publishedTrend=0;
    fs::path liveTrendPath()const{auto p=trace.path();return p.replace_extension(".trend");}
    void publishTrend(){
        if(!runtime||!shareTrend)return;
        auto serial=runtime->trendSerial();if(serial==publishedTrend)return;
        auto series=runtime->trend();auto target=liveTrendPath();auto temp=target;temp+=L".tmp";
        std::ofstream out(temp,std::ios::binary);out.imbue(std::locale::classic());out<<"# "<<series.label<<(series.recording?"  [recording]":"  [stopped]")<<"\ntime_s,value\n"<<std::setprecision(17);
        for(auto& p:series.samples)out<<p.time<<','<<p.value<<'\n';out.close();
        if(!out)throw Error("Cannot write the live trend file");
        if(MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING))publishedTrend=serial;
    }
    void openTrace(bool graph){
        std::vector<std::wstring> args{L"--log",trace.path().wstring()};
        if(runtime){shareTrend=true;publishTrend();args.insert(args.end(),{L"--trend",liveTrendPath().wstring()});}
        if(graph)args.push_back(L"--graph");
        auto process=desktop::launch(desktop::binaryDir()/L"HydraTrace.exe",args,root);trace.log(Severity::info,"HydraTrace","Opened viewer PID "+std::to_string(GetProcessId(process)));CloseHandle(process);
    }
    
    void command(int id){
    finishCellEdit(true);
#ifdef HYDRA_DEV
    if((id==UNDO||id==REDO)&&source){SendMessageW(source,id==UNDO?EM_UNDO:EM_REDO,0,0);return;}
#endif
    switch(id){case PORTALNEW:id=NEW;break;case PORTALOPEN:id=OPEN;break;case PORTALSIGNAL:id=EXAMPLE_SIGNAL;break;case PORTALCHEM:id=EXAMPLE_CHEM;break;case PORTALTHERMAL:id=EXAMPLE_THERMAL;break;case PORTALPLC:id=EXAMPLE_PLC;break;case PORTALCONTROLS:id=EXAMPLE_CONTROLS;break;case PORTALCONNECTORS:id=EXAMPLE_CONNECTORS;break;case PORTALPROJECT:id=VIEWOFF;break;default:break;}
    lastError.clear();try{
    if(!available(id))return;
    if((id==NEW||id==OPEN||id==DEVNEWLIB||id==DEVOPENLIB||id==DEVDUPLIB||id==EXAMPLE_CONNECTORS||id==EXAMPLE_CONTROLS||id==EXAMPLE_PLC||id==EXAMPLE_THERMAL||id==EXAMPLE_CHEM||id==EXAMPLE_HYDRAULIC||id==EXAMPLE_SIGNAL)&&!discardDraft())return;
    switch(id){
    case SOURCECOMPLETE:case SOURCEFIND:case SOURCEGOTO:{
        if(!codePage()||shownSection==-2)setDevPage(PG_CYCLIC);SetFocus(source);
        if(id==SOURCECOMPLETE){std::optional<Definition> d;try{d=parseDefinition(text(editor));}catch(const Error&){}if(!codeEditor.suggest(d?&*d:nullptr))throw Error("No completions for this prefix");}
        else if(id==SOURCEGOTO){auto v=form(win,L"Go to source line",{{L"Line (starting at 1)","1"}});if(v){int line=integer(v->front());if(line<1||line>SendMessageW(source,EM_GETLINECOUNT,0,0))throw Error("Line is outside this document");auto pos=SendMessageW(source,EM_LINEINDEX,line-1,0);SendMessageW(source,EM_SETSEL,pos,pos);SendMessageW(source,EM_SCROLLCARET,0,0);}}
        else{auto v=form(win,L"Find in C++ behaviour",{{L"Text to find",""}});if(v&&!v->front().empty()){auto buf=hydra::editor::buffer(source),term=wide(v->front());CHARRANGE r{};SendMessageW(source,EM_EXGETSEL,0,(LPARAM)&r);auto pos=buf.find(term,r.cpMax);if(pos==buf.npos)pos=buf.find(term);if(pos==buf.npos)throw Error("Text was not found");SendMessageW(source,EM_SETSEL,pos,pos+term.size());SendMessageW(source,EM_SCROLLCARET,0,0);}}
        break;}
    case PORTINFO:if(!contextPort.empty())notice(win,wide(contextPort).c_str(),L"Physical port",MB_OK);break;
    case LINKINFO:if(contextLink){auto& l=contextLink->link;auto description=std::string(contextLink->signal?"Signal":"Physical connection")+"\n"+l.a+"."+l.pa+"  →  "+l.b+"."+l.pb;notice(win,wide(description).c_str(),L"Connection details",MB_OK);}break;
    case UNLINKHIT:if(contextLink&&!inspectOnline){syncDraft();auto p=offline;editConnection(p,library,contextLink->link,contextLink->signal,true);commit(p);trace.log(Severity::info,"Engineering","Disconnected selected offline connection");contextLink.reset();}break;
    case OBJECTRENAME:{syncDraft();auto old=selectedObject;auto v=form(win,L"Rename offline object",{{L"Object name",old}});if(!v||v->front()==old)break;auto p=offline;renameEngineeringObject(p,library,old,v->front());selectedObject=v->front();put(objectId,selectedObject);commit(p);trace.log(Severity::info,"Engineering","Renamed "+old+" to "+selectedObject);break;}
    case CHARTCLOSETAB:{bool off=!inspectOnline;auto& tabs=off?offChartTabs:onChartTabs;auto next=tabs.close(off?offline.charts:online.plant.charts,off?offChart:onChart);selectChart(off,next);break;}
    case CHARTRENAME:{syncDraft();auto old=offChart;auto v=form(win,L"Rename / move chart",{{L"Chart path",old}});if(!v||v->front()==old)break;auto p=offline;renameEngineeringChart(p,old,v->front());offChart=v->front();commit(p);selectChart(true,offChart);trace.log(Severity::info,"Chart","Renamed "+old+" to "+offChart);break;}
    case OBJECTCOPY:{syncDraft();auto it=std::find_if(offline.objects.begin(),offline.objects.end(),[&](auto& o){return o.id==selectedObject;});if(it!=offline.objects.end())copiedObject=*it;break;}
    case OBJECTPASTE:{syncDraft();auto p=offline;auto o=*copiedObject;o.chart=offChart;int suffix=1;do{o.id=copiedObject->id+"_Copy"+std::to_string(suffix++);}while(std::any_of(p.objects.begin(),p.objects.end(),[&](auto& a){return a.id==o.id;}));o.x=snapCoordinate(offView.worldX(insertPoint.x),snap);o.y=snapCoordinate(offView.worldY(insertPoint.y),snap);p.objects.push_back(o);commit(p);selectedObject=o.id;put(objectId,o.id);refreshInspector();break;}
    case PROJECTMANAGER:syncDraft();projectKey.clear();openWorkspace(ui::EditorPage::manager);break;
    case PORTAL:openWorkspace(ui::EditorPage::portal);break;
    case HWIMPORT:importStations();break;
    case HWSIGEXPORT:{auto* st=shownStation();if(!st)throw Error("Open a station first");auto f=choose(true,L"SIMIT signal table\0*.txt\0All files\0*.*\0",L"txt");if(f.empty())break;write(f,exportSignalTable(*st,plcsimName()+"/"+st->name));trace.log(Severity::info,"Coupling","Exported "+std::to_string(st->signals.size())+" signals to "+f.string());break;}
    case HWSIGIMPORT:{auto* st=shownStation();if(!st)throw Error("Open a station first");auto f=choose(false,L"SIMIT signal table\0*.txt\0All files\0*.*\0",L"txt");if(f.empty())break;syncDraft();auto p=offline;std::size_t n=0;for(auto& x:p.stations)if(x.name==st->name)n=importSignalTable(x,read(f));commit(p);refreshHardware();pushSignalProperties();trace.log(Severity::info,"Coupling","Signal table applied to "+std::to_string(n)+" signals");break;}
    case HWADDTAG:addSignalTags();break;
    case HWCONNECT:connectPlcsim();break;
    case HWDISCONNECT:if(s7){s7->stop();s7.reset();if(runtime)runtime->clearCoupling();trace.log(Severity::info,"Coupling","PLCSIM disconnected");refreshHardware();}break;
    case HWREMOVE:{syncDraft();auto candidate=offline;if(const auto* s=shownStation()){const auto gone=s->name;std::erase_if(candidate.stations,[&](const auto& x){return x.name==gone;});stationShown.clear();commit(candidate);refreshHardware();trace.log(Severity::info,"Coupling","Removed station "+gone);}break;}
#ifndef HYDRA_DEV
    case DISTRIBUTION:syncDraft();openWorkspace(ui::EditorPage::distribution);refreshDistribution();break;
    case SCRIPTNEW:{if(scriptDir().empty())throw Error("Save the project before creating a script");fs::create_directories(scriptDir());std::string name;int n=1;do name="Script"+std::to_string(n++);while(fs::exists(scriptDir()/(name+".script")));
        write(scriptDir()/(name+".script"),"META_BLOCKGUI = False\nMETA_CYCLE = 2\n// SIMIT script: \"Source/signal\" = value, GO-FOR ms, IF ... THEN ... ENDIF, PRINTF ...\n");navKey.clear();updateNav();openScript(name);trace.log(Severity::info,"Script","Created "+name);break;}
    case SCRIPTCHECK:{auto c=compileShownScript();trace.log(Severity::info,"Script",scriptShown+": syntax correct, "+std::to_string(c.code.size())+" instructions, time slice "+std::to_string(c.cycle));break;}
    case SCRIPTSTART:{if(!online.loaded)throw Error("A script can only be executed when the simulation is running");auto c=compileShownScript();runtime->startScript(std::move(c),{snapshotDir(),""});startCouplings();online=runtime->snapshot();relayout();break;}
    case SCRIPTSTOP:runtime->stopScript();online=runtime->snapshot();relayout();break;
    case SCRIPTYES:case SCRIPTNO:case SCRIPTOK:case SCRIPTCANCEL:runtime->answerScript(id==SCRIPTYES?1:id==SCRIPTNO?0:id==SCRIPTOK?2:-1);online=runtime->snapshot();relayout();break;
    case MESSAGES:msgKey.clear();openWorkspace(ui::EditorPage::messages);refreshMessages();break;
    case FINDPAGE:openWorkspace(ui::EditorPage::find);SetFocus(findBox);break;
    case FINDRUN:runFind();break;case REPLACERUN:runReplace();break;
    case PROJECTCHECK:openWorkspace(ui::EditorPage::check);runCheck();break;case CHECKRUN:runCheck();break;
#endif
    case CUTCMD:case COPYCMD:case PASTECMD:{auto focus=GetFocus();wchar_t kind[32]{};if(focus)GetClassNameW(focus,kind,32);
        if(focus&&(_wcsicmp(kind,L"Edit")==0||_wcsnicmp(kind,L"RichEdit",8)==0||_wcsicmp(kind,L"ComboBox")==0)){SendMessageW(focus,id==CUTCMD?WM_CUT:id==COPYCMD?WM_COPY:WM_PASTE,0,0);break;}
#ifndef HYDRA_DEV
        if(id==PASTECMD){if(available(OBJECTPASTE))command(OBJECTPASTE);break;}if(available(OBJECTCOPY)){command(OBJECTCOPY);if(id==CUTCMD)command(REMOVE);}
#endif
        break;}
#ifndef HYDRA_DEV
    case SIMINIT:case SIMSTART:{const bool start=id==SIMSTART;
        if(online.loaded&&text(editor)==activeText){if(online.running)runtime->pause();runtime->reset();if(start)runtime->start();setMode(ui::View::online);break;}
        pendingInit=true;pendingStart=start;command(COMPILE);changeCaption(status,L"Initializing: compiling the project");break;}
    case MULTISTEP:{const unsigned n=online.loaded?online.plant.multiStep:offline.multiStep;for(unsigned i=0;i<n&&online.loaded&&!online.running;++i)runtime->singleStep();break;}
    case SIMEXIT:if(online.loaded){if(online.running)runtime->pause();runtime->reset();}pendingInit=pendingStart=false;setMode(ui::View::offline);trace.log(Severity::info,"Runtime","Simulation exited; initial values restored");break;
    case SPLITH:case SPLITV:splitHorizontal=id==SPLITH;setMode(ui::View::split);break;
    case UNSPLIT:setMode(online.running?ui::View::online:ui::View::offline);break;
    case ZOOMIN:case ZOOMOUT:case ZOOMRESET:{HWND canvas=viewMode==ui::View::online?onlineCanvas:offlineCanvas;auto& v=canvas==onlineCanvas?onView:offView;auto r=ui::bounds(canvas);if(id==ZOOMRESET)v=Viewport{};else v.zoomAt(r.right/2,r.bottom/2,id==ZOOMIN?1.25:0.8);InvalidateRect(canvas,nullptr,FALSE);break;}
    case TRENDNEW:command(TRENDSTART);break;
    case COUPLINGNEW:command(HWIMPORT);break;
    case TEMPLATENEW:command(TEMPLATEEXPORT);refreshTemplates();break;
    case SNAPSHOTS:if(online.loaded)takeSnapshot();else if(snapshotNode)TreeView_Expand(nav,snapshotNode,TVE_EXPAND);break;
#endif
    case PROJECTCLOSE:if(discardDraft())command(NEW);break;
    case ARCHIVE:{if(path.empty())throw Error("Save the project before archiving it");syncDraft();if(dirty())throw Error("Save the project before archiving it");
        auto target=choose(true,L"HydraSIM project archive (.zip)\0*.zip\0",L"zip");if(target.empty())break;
        auto entries=projectArchive(path,text(editor),library,root/"Libraries");writeArchive(target,entries);
        trace.log(Severity::info,"Project","Archived "+std::to_string(entries.size())+" files to "+target.string());changeCaption(status,wide("Archived "+std::to_string(entries.size())+" files to "+target.filename().string()));break;}
    case RETRIEVE:{if(!discardDraft())break;auto source=choose(false,L"HydraSIM project archive (.zip)\0*.zip\0",L"zip");if(source.empty())break;auto entries=readArchive(source);
        notice(win,L"Next, choose where the project goes: the name you type becomes a new folder that receives the plant and its components.",L"Retrieve project",MB_OK);
        auto where=choose(true,L"Folder name\0*.*\0",L"");if(where.empty())break;auto folder=where.parent_path()/where.stem();if(fs::exists(folder)&&!fs::is_empty(folder))throw Error("Choose a new or empty folder: "+folder.string()+" is not empty");
        fs::create_directories(folder);auto plant=retrieveArchive(entries,folder);trace.log(Severity::info,"Project","Retrieved "+std::to_string(entries.size())+" files into "+folder.string());openRequest=plant;command(OPEN);break;}
    case PRINTCHART:printChart();break;
    case RAWDEF:setDevPage(PG_RAW);break;
    case FILTERRESET:if(devSigName){putw(devSigName,L"");SendMessageW(devSigType,CB_SETCURSEL,0,0);refreshDevSignals();}for(auto e:{signalSearch,signalName})if(e)putw(e,L"");for(auto c:{signalOrigin,signalDirection,signalType})if(c)SendMessageW(c,CB_SETCURSEL,0,0);signalKey.clear();refreshSignalTable();break;
    case LICENSEINFO:notice(win,L"HydraSIM is free software under the Apache License 2.0. See the LICENSE file in the installation folder.",L"License",MB_OK);break;
    case ABOUT:notice(win,wide(std::string(runtime?"HydraPLANT":"HydraDEV")+" "+ui::releaseVersion+"  |  build "+ui::buildId+"\nPart of HydraSIM, a process simulation workstation.").c_str(),L"About",MB_OK);break;
    case EDITORCLOSE:editors.close(editors.active());openWorkspace(editors.active());break;
    case EDITORCLOSEALL:
#ifdef HYDRA_DEV
        codeEditor.hide();finishCellEdit(true);devOpen.clear();devShown=false;relayout();InvalidateRect(win,nullptr,FALSE);break;
#else
        editors.closeAll();openWorkspace(ui::EditorPage::none);break;
#endif
    case TOGGLEPROPERTIES:inspectorShown=!inspectorShown;relayout();break;
    case TAGCSVIMPORT:{syncDraft();auto file=choose(false,L"Hydra tag CSV\0*.csv\0",L"csv");if(file.empty())break;auto p=offline;auto tags=importTagCsv(read(file));p.plcTags.insert(p.plcTags.end(),tags.begin(),tags.end());validatePlcTags(p,library);commit(p);refreshTags();trace.log(Severity::info,"Coupling","Imported "+std::to_string(tags.size())+" tags");break;}
    case TAGCSVEXPORT:{syncDraft();auto file=choose(true,L"Hydra tag CSV\0*.csv\0",L"csv");if(!file.empty())write(file,exportTagCsv(offline.plcTags));break;}
    case COUPLINGEDITOR:syncDraft();tagKey.clear();openWorkspace(ui::EditorPage::coupling);break;
    case TAGCLOSE:editors.close(ui::EditorPage::coupling);openWorkspace(ui::EditorPage::charts);break;
    case TAGADD:addTag();break;
    case TAGEDIT:{const int row=ListView_GetNextItem(tagTable,-1,LVNI_SELECTED);editTagCell(row,0);}break;
    case TAGUNBIND:{syncDraft();auto idx=selectedTag();if(!idx)break;auto p=offline;auto symbol=p.plcTags[*idx].symbol;unbindEngineeringTag(p,library,symbol);commit(p);refreshTags();trace.log(Severity::info,"Coupling","Unassigned tag "+symbol);break;}
    case TAGDELETE:{syncDraft();auto idx=selectedTag();if(!idx)break;auto p=offline;p.plcTags.erase(p.plcTags.begin()+static_cast<std::ptrdiff_t>(*idx));commit(p);refreshTags();break;}
    case TAGCONFIG:{syncDraft();auto p=offline;auto f=form(win,L"Local virtual PLC configuration",{{L"Coupling name",p.couplingName},{L"TCP port (127.0.0.1)",std::to_string(p.couplingPort)}});if(!f)break;p.couplingName=(*f)[0];int port=integer((*f)[1]);if(port<1||port>65535)throw Error("TCP port must be 1..65535");p.couplingPort=unsigned(port);validatePlcTags(p,library);commit(p);refreshTags();break;}
    case TAGIMPORT:{syncDraft();auto file=choose(false,L"Hydra coupling map\0*.hcpl\0",L"hcpl");if(file.empty())break;auto p=offline;auto maps=parseMappings(read(file));for(auto& m:maps){std::string base=m.object+"_"+m.name,name=base;int suffix=1;while(std::any_of(p.plcTags.begin(),p.plcTags.end(),[&](auto& t){return t.symbol==name;}))name=base+std::to_string(suffix++);p.plcTags.push_back({name,m});}validatePlcTags(p,library);commit(p);refreshTags();break;}
    case TAGAPPLY:{syncDraft();if(text(editor)!=activeText)throw Error("Compile and load the current offline draft before applying its tags");runtime->configureProjectCoupling();trace.log(Severity::info,"Coupling","Applied project tag table to matching deployed revision");break;}
    case TAGSTART:{if(text(editor)!=activeText)throw Error("Compile and load the current draft first");std::vector<Mapping> maps;for(auto& t:offline.plcTags)maps.push_back(t.mapping);if(currentMappings()!=maps)throw Error("Apply project tags before listening");runtime->startModbus(offline.couplingPort);break;}
    case LIBCOPYPROJECT:case LIBCOPYUSED:{syncDraft();auto names=id==LIBCOPYUSED?usedComponentTypes(offline):std::set<std::string>{selectedLibraryType()};refreshLibrary();auto count=copyProjectTypes(path,library,names);refreshLibrary();refreshOfflineViews();trace.log(Severity::info,"Library",std::to_string(count)+" type(s) copied into "+projectLibraryPath(path).string()+"; existing local definitions preserved. Recompile to use these sources.");notice(win,wide(std::to_string(count)+" component type(s) copied to Project components.\n\nLocal definitions take precedence over shared definitions. Right-click a local type to edit it in HydraDEV.").c_str(),L"Project library",MB_OK|MB_ICONINFORMATION);break;}
    case LIBEDIT:{auto found=library.find(selectedLibraryType());if(found==library.end())break;for(auto& file:fs::directory_iterator(found->second.directory))if(file.path().extension()==".hcomp"&&parseDefinition(read(file.path())).name==found->first){auto proc=desktop::launch(desktop::binaryDir()/L"HydraDEV.exe",{L"--open-component",fs::absolute(file.path()).wstring()},root);CloseHandle(proc);trace.log(Severity::info,"Library","Opened "+found->first+" in HydraDEV");break;}break;}
    case INSERTTYPE:{auto type=selectedLibraryType();if(!type.empty()){setMode(ui::View::offline);dropType(type,40,40);}break;}
    case EXITAPP:PostMessageW(win,WM_CLOSE,0,0);return;
    case COMPONENTINFO:{Definition d;
#ifdef HYDRA_DEV
        d=parseDefinition(text(editor));
#else
        auto& p=inspectOnline?online.plant:offline;auto& l=inspectOnline?online.library:library;auto idstr=inspectOnline?onlineSelected:selectedObject;auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](const Object& o){return o.id==idstr;});if(it!=p.objects.end())d=l.at(it->type);else{std::vector<std::string> types;for(auto& [name,def]:library)types.push_back(name);auto f=form(win,L"Choose component",{pick(L"Type","",types)});if(!f)break;d=library.at((*f)[0]);}
#endif
        std::string info=d.name+" / "+d.kind+" / v"+d.version+"\n\n"+d.description+"\n\n";auto add=[&](const char* title,const std::vector<Var>& fields){if(fields.empty())return;info+=std::string(title)+":\n";for(auto& f:fields)info+="  "+f.name+(f.unit.empty()?"":" ["+f.unit+"]")+" (default "+parameterDisplay(&f,f.def)+")\n";};add("Parameters",d.params);add("Inputs",d.inputs);add("Outputs",d.outputs);add("States",d.states);notice(win,wide(info).c_str(),L"Component information",MB_OK|MB_ICONINFORMATION);break;}
    case HELP:
#ifdef HYDRA_DEV
    notice(win,L"1. New > Component properties: choose a kind and name.\n2. Add / edit variable: define inputs, outputs, parameters and states.\n3. Configure parameter choices: define labels and choose a default.\n4. C++ behaviour: write functions inside namespace component_Name. The runtime generates Parameters, State, Inputs and Outputs.\n\nSignal: void calculate(const Inputs&, Outputs&, const Parameters&, State&, const hydra::Context&).\nBranch: hydra::BranchLaw law(const Parameters&, const State&, const hydra::Context&); void update(const Parameters&, State&, Outputs&, const hydra::Context&, double pA, double pB, double flow).\nTank/boundary: double pressure(const Parameters&, const State&, const hydra::Context&); void update(const Parameters&, State&, Outputs&, const hydra::Context&, double pressure, double netFlow). Junction only needs update. Tank topology: select shared or separate in Component properties; separate requires double pressureAt(const Parameters&, const State&, const hydra::Context&, std::size_t port). Optional ADL hooks: sourceTemperature(par,st,ctx,port) for tank/boundary; hydra::ThermalLaw thermalLaw(par,st,ctx,signedFlow) for branches. Return {retention,offsetK}; Tout=retention*Tin+offsetK. ctx.ports contains signed flow, pressure and transported temperature after solve.\n\nUse ctx.dt for elapsed seconds; dt=0 must not advance state. Physical objects read declared signal commands with ctx.input(\"Position\"); commands are sampled from the previous accepted tick. Compile checks native code; Engineering > Test component defaults runs a native smoke test; Publish creates a library. Errors appear in Trace. File > Edit library component opens any starter with editable source. File > New component wizard generates a starting C++ template. File > Duplicate library component creates a separate editable type. Publish can replace an existing component after confirmation. New types go to User components. Engineering > Publish new type to Global library shares a new type across projects. A project-local component opened from HydraPLANT publishes into its own project library.",L"HydraDEV | Engineering help",MB_OK|MB_ICONINFORMATION);
#else
    notice(win,L"1. Create a plant or open a starter example from File.\n2. Drag a component, control or graphic from its task card to the offline chart. Open the controls and graphics example from the startup portal. Connect input and output pins as usual. On Simulation, double-click a switch, step switch or pulse button to operate it; click the slider track to set its value, or double-click the slider or digital input for numeric entry. Double-click an offline graphic to edit its size, style or text.\n3. Double-click an object or property to configure it.\n4. Click an output and then an input, or start at the input. You may switch offline chart tabs between clicks. Press Esc to cancel. Right-click a component or chart tab to rename it; references are preserved. Close a chart tab without deleting the chart; reopen it in project navigation.\nSave the plant, then right-click the Components tree to copy selected or all used types to Project components. Open local types in HydraDEV; use Refresh after editing. Keep the .hplant.library folder beside the .hplant file when moving a project. Save As copies that folder.\n5. Compile offline, then Load online. The active plant remains unchanged until loading.\n6. Start / Pause / Step / Reset; Online shows live values. Double-click a tunable parameter to change it.\n\nPhysical branches have two ports. Junctions and tanks have configurable port counts. Medium / step sets SI fluid properties. Open the liquid process example, Compile, Load online and Start. Valve and pump modes are dropdowns; automatic mode reads linked signals from the preceding tick. Pressure is Pa, flow m3/s, mass kg, temperature K. Liquid only, constant density and heat capacity. File > Open thermal mixing example shows heating, mixing and tank temperature. Tank nozzle heights are parameters; -1 inherits group elevation. No gas, steam or phase change. Trace reports validation, compiler, deployment and numerical errors. Virtual PLC: double-click the coupling in project navigation; configure tags offline, or open the virtual PLC example from File. Assign a tag by dragging it from Signals to a compatible component pin. Compile and Load online, then Apply and Listen in the coupling editor. Test command locally or connect a local virtual Modbus TCP client (127.0.0.1:1502), then Start or Step. PLC writes apply at the next cycle, holding registers are accepted command values, input registers are feedback. Addresses are zero-based; REAL32 high word first. Reset/load clears the mapping and stops the server. No physical controllers.\n\nSimulation menu: Start trend recording, View live trend, Stop and Export CSV. Pause to capture or restore a named snapshot (clear PLC mappings and input overrides first). Snapshots are in-memory and reset/load clears them. Manual input overrides are for unconnected inputs only; release them before mapping the input to a PLC. Chart > Export offline chart template saves the selected chart with its internal connections; Insert chart from template creates a new chart and prefixed object IDs. Reconnect external links, compile and load normally.",L"HydraPLANT | Engineering help",MB_OK|MB_ICONINFORMATION);
#endif
    break;
    case TESTSELECT:case TESTALL:desktop::showTestControl(win,root,id==TESTALL);break;
    case TRACEDETAIL:{auto entries=trace.snapshot();bool opened=false;for(auto it=entries.rbegin();it!=entries.rend();++it)if(it->seq>compileSequence&&showDiagnosticSource(*it)){opened=true;break;}if(!opened)throw Error("No source location in the latest compiler diagnostics");break;}
    case TRACEOPEN:openTrace(false);break;
#ifdef HYDRA_DEV
    case DEVVIEWADD:authorVisual(VISADD);break;case DEVVIEWEDIT:authorVisual(VISEDIT);break;case DEVVIEWREMOVE:authorVisual(VISREMOVE);break;case DEVVIEWANCHOR:authorVisual(VISANCHOR);break;case DEVVIEWPREVIEW:authorVisual(VISPREVIEW);break;case VISADD:case VISEDIT:case VISREMOVE:case VISANCHOR:case VISPREVIEW:authorVisual(id);break;
    case DEVGENERAL:if(!blankComponent&&devDefinition()){setDevPage(PG_GENERAL);if(fName)SetFocus(fName);break;}command(NEW);break;
    case DEVGENERAL+100000:{Definition d;d.kind="signal";d.version="1.0";d.source="Behaviour.hpp";try{d=parseDefinition(text(editor));}catch(const Error&){if(text(editor).find("name ")!=std::string::npos)throw;}auto v=form(win,L"Component properties",{{L"Name",d.name},pick(L"Component kind",d.kind,{"signal","tank","junction","branch","boundary"}),{L"Version",d.version},{L"Source filename",d.source},{L"Variable inputs / inlet pipes: for a new object (0 = none)",std::to_string(d.in.def)},{L"Variable inputs / inlet pipes: fewest allowed (0 = none)",std::to_string(d.in.min)},{L"Variable inputs / inlet pipes: most allowed (0 = none)",std::to_string(d.in.max)},{L"Variable outputs / outlet pipes: for a new object (0 = none)",std::to_string(d.out.def)},{L"Variable outputs / outlet pipes: fewest allowed (0 = none)",std::to_string(d.out.min)},{L"Variable outputs / outlet pipes: most allowed (0 = none)",std::to_string(d.out.max)},{L"Signal cycle multiple",std::to_string(d.rate)},{L"Component description",d.description},pick(L"Tank pressure topology",d.separatePorts?"separate":"shared",{"shared","separate"})});if(!v)break;auto& a=*v;d.name=a[0];d.kind=a[1];d.version=a[2];d.source=a[3];d.in={integer(a[4]),integer(a[5]),integer(a[6])};d.out={integer(a[7]),integer(a[8]),integer(a[9])};d.rate=static_cast<unsigned>(integer(a[10]));d.description=a[11];d.separatePorts=a[12]=="separate";auto t=serializeDefinition(d);parseDefinition(t);put(editor,t);trace.log(Severity::info,"Engineering","Updated component metadata: "+d.name);break;}
    case DEVENUM:{auto d=parseDefinition(text(editor));std::vector<std::string> names;for(auto& v:d.params)names.push_back(v.name);if(names.empty())throw Error("Create a parameter first using Engineering > Add / edit variable.");auto a=form(win,L"Choose parameter",{pick(L"Parameter","",names)});if(!a)break;auto it=std::find_if(d.params.begin(),d.params.end(),[&](const auto& v){return v.name==(*a)[0];});auto libraries=loadLibrary(root/"Libraries");if(!path.empty()&&path.parent_path().parent_path().extension()==".library"){auto locals=loadLibrary(path.parent_path().parent_path());for(auto& [name,def]:locals)libraries.insert_or_assign(name,def);}size_t pinned=0;
        if(auto published=libraries.find(d.name);published!=libraries.end()){auto& vars=published->second.params;auto old=std::find_if(vars.begin(),vars.end(),[&](auto& f){return f.name==it->name;});if(old!=vars.end())pinned=old->choices.size();}
        auto size=form(win,L"Configure parameter choices",{countField(L"Number of codes",int(std::max<size_t>(2,it->choices.size())),int(std::max<size_t>(2,pinned)),64)});if(!size)break;
        std::vector<FormField> codes;int total=integer(size->front());for(int i=0;i<total;++i)codes.emplace_back(L"Code "+std::to_wstring(i),size_t(i)<it->choices.size()?it->choices[i]:"Choice"+std::to_string(i));
        auto b=form(win,L"Edit labels by numeric code",std::move(codes));if(!b)break;auto values=*b;std::set<std::string> seen;
        for(auto& label:values)if(label.empty()||label.find_first_of(" \t\n\r")!=label.npos||!seen.insert(label).second)throw Error("Use one unique identifier for each code");it->choices=values;it->min=0;it->max=static_cast<double>(values.size()-1);if(!validParameter(*it,it->def))it->def=0;auto c=form(win,L"Choose default value",{parameterField(*it,it->def,L"Default choice")});if(!c)break;it->def=number((*c)[0]);auto t=serializeDefinition(d);parseDefinition(t);put(editor,t);trace.log(Severity::info,"Engineering","Configured parameter choices: "+it->name);break;}
    case DEVGRIDEDIT:{const int row=ListView_GetNextItem(devGrid,-1,LVNI_SELECTED);editVariableCell(row,1);break;}
    case DEVFIELD:if(!gridPage())setDevPage(PG_CONNECTORS);addDevRow();break;
    case DEVREMOVE:case ROWDELETE:if(!gridPage())throw Error("Open Connectors, Parameter or States and select a row");moveDevRow(0);break;
    case ROWUP:moveDevRow(-1);break;case ROWDOWN:moveDevRow(1);break;
    case NEW:case DEVNEWLIB:{if(!discardDraft())break;Definition d;{auto lib=loadLibrary(root/"Libraries");int n=1;do d.name="NewComponent"+std::to_string(n++);while(lib.count(d.name));}d.kind="signal";d.version="1.0";d.language="simit";d.source="Behaviour.simit";if(d.kind=="tank"||d.kind=="junction"){d.in={1,0,16};d.out={1,1,16};}auto t=serializeDefinition(d);parseDefinition(t);auto code=newBehaviour(d);put(editor,t);setSource(code);path.clear();blankComponent=false;makeDevTree();setDevPage(PG_GENERAL);trace.log(Severity::info,"Engineering","Created component draft "+d.name);break;}
    case DEVDUPLIB:case DEVOPENLIB:{auto l=loadLibrary(root/"Libraries");std::vector<std::string> names;for(auto& [n,d]:l)names.push_back(n);auto v=form(win,L"Edit library component",{pick(L"Component","",names)});if(!v)break;auto& d=l.at((*v)[0]);for(auto& f:fs::directory_iterator(d.directory))if(f.path().extension()==".hcomp"&&parseDefinition(read(f.path())).name==d.name){auto definition=d;auto code=read(d.directory/d.source);if(id==DEVDUPLIB){auto a=form(win,L"Duplicate component",{{L"New unique type name",d.name+"Copy"}});if(!a)break;definition.name=(*a)[0];if(l.count(definition.name))throw Error("Component name already exists");definition.version="1.0";auto metadata=serializeDefinition(definition);parseDefinition(metadata);auto from="component_"+d.name,to="component_"+definition.name;for(size_t pos=0;(pos=code.find(from,pos))!=std::string::npos;pos+=to.size())code.replace(pos,from.size(),to);put(editor,metadata);setSource(withSections(code,parseDefinition(metadata)));path.clear();blankComponent=false;makeDevTree();setDevPage(PG_GENERAL);trace.log(Severity::info,"Engineering","Created editable duplicate "+definition.name+"; Publish to add to library");}else{put(editor,read(f.path()));setSource(code);path=f.path();markSaved();trace.log(Severity::info,"Engineering","Opened editable library component "+d.name);}break;}break;}

    case OPEN:{if(!discardDraft())break;auto p=choose(false,L"Hydra component\0*.hcomp\0All files\0*.*\0",L"hcomp");if(p.empty())break;openComponent(p);break;}
    case SAVECURRENT:case SAVE:{auto d=parseDefinition(text(editor));auto p=id==SAVECURRENT&&!path.empty()?path:choose(true,L"Hydra component\0*.hcomp\0",L"hcomp");if(p.empty())break;validateComponentSave(p,d);write(p,text(editor));write(p.parent_path()/d.source,fullSource());path=p;markSaved();trace.log(Severity::info,"Engineering","Saved "+p.string());break;}
    case REFRESH:{auto d=parseDefinition(text(editor));trace.log(Severity::info,"Validation","Definition valid: "+d.name+"; in/out default "+std::to_string(d.in.def)+"/"+std::to_string(d.out.def));
        if(d.language=="simit"&&source){auto r=translateSimit(d,fullSource());for(const auto& e:r.errors)trace.log(Severity::error,"Behavior",e.section+"("+std::to_string(e.line)+"): "+e.message);if(r.errors.empty())trace.log(Severity::info,"Behavior","SIMIT behavior description translated without errors");else lastError=std::to_string(r.errors.size())+" error(s) in the behavior description; see the trace";}break;}
    case DEVTEST:case COMPILE:case PUBLISH:case PUBLISHGLOBAL:{if(busy())throw Error("Build already running");auto def=text(editor),src=fullSource();auto d=parseDefinition(def);bool publish=id==PUBLISH||id==PUBLISHGLOBAL;bool test=id==DEVTEST;fs::path target;if(publish){target=componentPublishTarget(root/"Libraries",path,d,id==PUBLISHGLOBAL);if(fs::exists(target)&&notice(win,L"Replace this library component after a successful compilation? The existing source and binary will be archived. Active plants are unaffected until recompiled and loaded.",L"Publish replacement",MB_YESNO|MB_ICONWARNING)!=IDYES)break;}compileType=d.name;compiledSource=src;compiledDefinition=def;compileSequence=trace.revision();devBuild=std::async(std::launch::async,[this,def,src,publish,test,target]{return publishComponent(root,def,src,trace,publish,test,target);});trace.log(Severity::info,"Engineering",publish?"Publishing requested to "+target.string():test?"Default test requested":"Compile check requested");break;}
#else
    case TRENDSTART:{auto snap=runtime->snapshot();FormField f(L"Online field","");for(auto& v:snap.values)f.choices.emplace_back(std::to_string(v.index),v.object+"."+v.name+(v.role==input?" [input]":v.role==output?" [output]":v.role==parameter?" [parameter]":" [state]"));if(f.choices.empty())throw Error("Load a plant with signals first");auto a=form(win,L"Record trend",{f,{L"Sample every N cycles","1"}});if(a){shareTrend=true;runtime->startTrend(static_cast<unsigned>(integer((*a)[0])),static_cast<unsigned>(integer((*a)[1])));publishTrend();}break;}
    case TRENDSTOP:runtime->stopTrend();break;
    case TRENDSHOW:openTrace(true);break;
    case TRENDEXPORT:{auto p=choose(true,L"CSV trend\0*.csv\0",L"csv");if(!p.empty()){write(p,runtime->trendCsv());trace.log(Severity::info,"Trend","Exported trend CSV: "+p.string());}break;}
    case SNAPCAPTURE:takeSnapshot();break;
    case SNAPRESTORE:case SNAPDELETE:{auto node=nav?TreeView_GetSelection(nav):nullptr;if(!navSnapshots.count(node)){if(snapshotNode){TreeView_Expand(nav,snapshotNode,TVE_EXPAND);TreeView_SelectItem(nav,snapshotNode);}throw Error("Select a snapshot in the Snapshots folder of the project navigation");}
        const auto name=navSnapshots.at(node);if(id==SNAPRESTORE)loadSnapshot(name);else removeSnapshot(name);break;}
    case FORCEINPUT:{auto snap=runtime->snapshot();FormField f(L"Unconnected input","");for(auto& v:snap.values)if(v.role==input&&std::none_of(snap.plant.signals.begin(),snap.plant.signals.end(),[&](const Link& l){return l.b==v.object&&l.pb==v.name;}))f.choices.emplace_back(std::to_string(v.index),v.object+"."+v.name);if(f.choices.empty())throw Error("No unconnected input available");auto a=form(win,L"Override input (pause first)",{f});if(!a)break;auto i=static_cast<unsigned>(integer((*a)[0]));auto v=std::find_if(snap.values.begin(),snap.values.end(),[&](const OnlineValue& f){return f.index==i;});if(v==snap.values.end())throw Error("Input disappeared");auto b=form(win,L"Set manual input override",{{L"Value",num(v->value)}});if(b)runtime->forceInput(i,number((*b)[0]));break;}
    case FORCERELEASE:{auto snap=runtime->snapshot();FormField f(L"Override","");for(auto& a:runtime->overrides())for(auto& v:snap.values)if(v.index==a.index)f.choices.emplace_back(std::to_string(a.index),v.object+"."+v.name);if(f.choices.empty())throw Error("No active overrides");auto a=form(win,L"Release input override",{f});if(a)runtime->releaseInput(static_cast<unsigned>(integer((*a)[0])));break;}
    case FORCESTATUS:{auto snap=runtime->snapshot();std::string info;for(auto& a:runtime->overrides())for(auto& v:snap.values)if(v.index==a.index)info+=v.object+"."+v.name+" = "+num(a.value)+" (original "+num(a.previous)+")\n";notice(win,wide(info.empty()?"No active input overrides":info).c_str(),L"Input overrides",MB_OK);break;}
    case PLCADD:{auto snap=runtime->snapshot();if(!snap.loaded||snap.running)throw Error("Load a plant and pause before mapping signals");auto d=form(win,L"Mapping direction",{pick(L"Direction","PLC to plant",{"PLC to plant","Plant to PLC"})});if(!d)break;bool cmd=(*d)[0]=="PLC to plant";FormField choice(L"Deployed signal","");for(auto& f:snap.values){bool allowed=cmd?((f.role==parameter&&f.tunable)||(f.role==input&&std::none_of(snap.plant.signals.begin(),snap.plant.signals.end(),[&](const Link& l){return l.b==f.object&&l.pb==f.name;}))):f.role==output;if(allowed)choice.choices.emplace_back(std::to_string(f.index),f.object+"."+f.name+(f.role==parameter?" [parameter]":f.role==input?" [input]":" [output]"));}if(choice.choices.empty())throw Error("No eligible deployed fields");auto a=form(win,L"Map virtual PLC signal",{choice});if(!a)break;auto idx=static_cast<unsigned>(integer((*a)[0]));auto f=std::find_if(snap.values.begin(),snap.values.end(),[&](const OnlineValue& v){return v.index==idx;});if(f==snap.values.end())throw Error("Field unavailable");auto* def=parameterDef(snap.library,snap.plant,f->object,f->name,f->role);bool en=cmd&&def&&!def->choices.empty();auto v=form(win,L"Register properties",{{L"Zero-based address","0"},pick(L"Encoding",en?"UInt16":"REAL32",en?std::vector<std::string>{"UInt16"}:std::vector<std::string>{"REAL32","UInt16"})});if(!v)break;int address=integer((*v)[0]);if(address<0||address>65535)throw Error("Register address 0..65535");auto maps=currentMappings();maps.push_back({f->object,f->name,cmd?Direction::command:Direction::feedback,(*v)[1]=="REAL32"?RegisterType::real32:RegisterType::uint16,static_cast<unsigned>(address),f->role});runtime->configureCoupling(maps);break;}
    case PLCREMOVE:{auto maps=currentMappings();FormField list(L"Mapping","");for(size_t i=0;i<maps.size();++i)list.choices.emplace_back(std::to_string(i),(maps[i].direction==Direction::command?"HR ":"IR ")+std::to_string(maps[i].address)+" "+maps[i].object+"."+maps[i].name);if(list.choices.empty())throw Error("No mappings");if(runtime->snapshot().running||runtime->modbusListening())throw Error("Pause and stop Modbus before editing mappings");auto v=form(win,L"Remove signal mapping",{list});if(!v)break;maps.erase(maps.begin()+integer((*v)[0]));if(maps.empty())runtime->clearCoupling();else runtime->configureCoupling(maps);break;}
    case PLCCLEAR:runtime->clearCoupling();break;
    case PLCSAVE:{auto maps=currentMappings();if(maps.empty())throw Error("No mapping to save");auto p=choose(true,L"Hydra coupling map\0*.hcpl\0",L"hcpl");if(!p.empty())write(p,serializeMappings(maps));break;}
    case PLCOPEN:case PLCDEMO:{auto p=id==PLCDEMO?root/"Examples/VirtualPLC.hcpl":choose(false,L"Hydra coupling map\0*.hcpl\0",L"hcpl");if(!p.empty())runtime->configureCoupling(parseMappings(read(p)));break;}
    case PLCSTART:{auto a=form(win,L"Local virtual PLC server (127.0.0.1 only)",{{L"TCP port","1502"}});if(!a)break;int port=integer((*a)[0]);if(port<1||port>65535)throw Error("TCP port must be 1..65535");runtime->startModbus(static_cast<unsigned>(port));break;}
    case PLCSTOP:runtime->stopModbus();break;
    case PLCSTATUS:couplingDetails();break;
    case PLCWRITE:{auto c=runtime->couplingStatus();FormField list(L"Command signal","");for(size_t i=0;i<c.fields.size();++i)if(c.fields[i].mapping.direction==Direction::command)list.choices.emplace_back(std::to_string(i),c.fields[i].mapping.object+"."+c.fields[i].mapping.name);if(list.choices.empty())throw Error("Map a command first");auto a=form(win,L"Test a local PLC command",{list});if(!a)break;auto& f=c.fields.at(static_cast<size_t>(integer((*a)[0])));auto snap=runtime->snapshot();auto* def=parameterDef(snap.library,snap.plant,f.mapping.object,f.mapping.name,f.mapping.role);auto v=form(win,L"Queue command for next step",{def?parameterField(*def,f.value):FormField(L"Value",num(f.value))});if(!v)break;auto reply=runtime->loopback(commandPdu(f.mapping,number((*v)[0])));if(reply.empty()||reply[0]!=16)throw Error("Local command rejected; check encoding, bounds and mapping");trace.log(Severity::info,"Coupling","Local command queued; apply on Start or Step");break;}
    case VISWINDOW:openOperatingWindow();break;
    case PROPERTYPANEL:case PROPERTYDEFAULT:editProperty(id==PROPERTYDEFAULT);break;
    case UNDO:case REDO:{syncDraft();auto t=id==UNDO?history.undo():history.redo();offline=parsePlant(t);put(editor,t);if(std::find(offline.charts.begin(),offline.charts.end(),offChart)==offline.charts.end())offChart="Main";selectedObject.clear();cancelWire();lastError.clear();put(objectId,"");updateNav();refreshTags();refreshHardware();refreshProjectManager();refreshInspector();refreshSignalTable();if(libraryScope&&(SendMessageW(libraryScope,CB_GETCURSEL,0,0)==0||SendMessageW(libraryScope,CB_GETCURSEL,0,0)==4))refreshLibList();InvalidateRect(offlineCanvas,nullptr,FALSE);trace.log(Severity::info,"Engineering",id==UNDO?"Undo offline edit":"Redo offline edit");break;}
    case TEMPLATEEXPORT:{syncDraft();auto t=exportChartTemplate(offline,library,offChart);if(t.omittedLinks&&notice(win,wide(std::to_string(t.omittedLinks)+" cross-chart connections will not be exported. Reconnect these after insertion. Continue?").c_str(),L"Template export",MB_YESNO|MB_ICONWARNING)!=IDYES)break;auto p=choose(true,L"Hydra chart template\0*.htpl\0",L"htpl");if(!p.empty()){write(p,t.text);trace.log(Severity::info,"Template","Exported "+offChart+"; omitted external links: "+std::to_string(t.omittedLinks));}break;}
    case TEMPLATEIMPORT:{syncDraft();auto p=choose(false,L"Hydra chart template\0*.htpl\0",L"htpl");if(p.empty())break;auto a=form(win,L"Insert chart template",{{L"New chart path","Area/Copy"},{L"Object ID prefix","Copy"}});if(!a)break;auto result=instantiateChartTemplate(offline,library,read(p),(*a)[0],(*a)[1]);offChart=(*a)[0];commit(std::move(result));selectChart(true,offChart);setMode(ui::View::offline);trace.log(Severity::info,"Template","Inserted offline chart "+offChart+"; compile and load to activate");break;}
    case CHARTADD:{syncDraft();auto v=form(win,L"New chart",{{L"Path (e.g. Area/Chart)",""}});if(v){auto p=offline;addChart(p,(*v)[0]);offChart=(*v)[0];commit(p);selectChart(true,offChart);trace.log(Severity::info,"Chart","Created "+offChart);}break;}
    case CHARTREMOVE:{syncDraft();auto p=offline;removeChart(p,offChart);commit(p);selectChart(true,"Main");trace.log(Severity::info,"Chart","Removed empty chart");break;}
    case CHARTMOVE:{syncDraft();auto v=form(win,L"Move object to chart",{{L"Object ID",text(objectId)},pick(L"Target chart",offChart,offline.charts)});if(v){auto p=offline;moveToChart(p,(*v)[0],(*v)[1]);commit(p);trace.log(Severity::info,"Chart","Moved "+(*v)[0]+" to "+(*v)[1]);}break;}
    case GRIDTOGGLE:snap=!snap;trace.log(Severity::info,"Chart",snap?"Grid snap enabled":"Grid snap disabled");InvalidateRect(offlineCanvas,nullptr,FALSE);break;
    case FITVIEW:if(ui::visible(viewMode,true))fit(offlineCanvas);if(ui::visible(viewMode,false))fit(onlineCanvas);break;
    case VIEWOFF:setMode(ui::View::offline);break;case VIEWON:setMode(ui::View::online);break;case VIEWSPLIT:setMode(ui::View::split);break;
    case RAWTEXT:rawVisible=!rawVisible;relayout();break;
    case PLANTWIRE:wireMode=!wireMode;cancelWire();putw(buttons.at(PLANTWIRE),wireMode?L"Wire: ON":L"Wire mode");InvalidateRect(offlineCanvas,nullptr,FALSE);trace.log(Severity::info,"Engineering",wireMode?"Wiring tool: click two signal pins or physical ports":"Wiring tool disabled");break;
    case LINEVARS:{refreshOffline();auto p=offline;const std::string fresh="(new variable)";std::vector<std::string> names{fresh};for(const auto& v:p.lineVars)names.push_back(v.name);
        auto which=form(win,L"Line variables: every pipe carries these",{pick(L"Variable",fresh,names),pick(L"Action","Add or change",{"Add or change","Remove"})});if(!which)break;
        auto at=std::find_if(p.lineVars.begin(),p.lineVars.end(),[&](const auto& v){return v.name==(*which)[0];});
        if((*which)[1]=="Remove"){if(at==p.lineVars.end())throw Error("Choose a variable to remove");const auto gone=at->name;for(const auto& l:p.signals)if(l.pick==gone)throw Error("Disconnect "+l.a+"."+l.pa+"."+gone+" from "+l.b+"."+l.pb+" first");for(auto& o:p.objects)o.line.erase(gone);p.lineVars.erase(at);commit(p);trace.log(Severity::info,"Engineering","Removed line variable "+gone);break;}
        const bool existing=at!=p.lineVars.end();LineVar v=existing?*at:LineVar{};std::string labels;for(const auto& c:v.choices)labels+=(labels.empty()?"":" ")+c;
        std::vector<FormField> fields;if(!existing)fields.push_back({L"Name (letters, digits, _)",""});
        fields.push_back(pick(L"When lines mix",v.dominant?"keep the largest inflow":"average by flow",{"average by flow","keep the largest inflow"}));fields.push_back({L"Default value (label number if labelled)",num(v.def)});fields.push_back({L"Unit",v.unit});fields.push_back({L"Labels, space separated (optional, e.g. Water Oil)",labels});
        auto a=form(win,existing?L"Change line variable":L"New line variable",fields);if(!a)break;size_t k=0;if(!existing)v.name=(*a)[k++];
        v.dominant=(*a)[k++]=="keep the largest inflow";v.def=number((*a)[k++]);v.unit=(*a)[k++];v.choices.clear();std::istringstream words((*a)[k]);std::string word;while(words>>word)v.choices.push_back(word);if(!v.choices.empty())v.dominant=true;
        if(existing)*at=v;else{if(!validEngineeringIdentifier(v.name))throw Error("Use a name made of letters, digits and _");p.lineVars.push_back(v);}
        commit(p);trace.log(Severity::info,"Engineering","Line variable "+v.name+" saved");break;}
    case PLANTMEDIA:{refreshOffline();auto p=offline;auto v=form(win,L"Plant medium and simulation step",{decimalField(L"Density (kg/m³)",p.density,0,1e100,true),decimalField(L"Dynamic viscosity (Pa·s)",p.viscosity,0,1e100,true),decimalField(L"Step (seconds)",p.dt,.001,1),{L"Medium name (identifier)",p.mediumName},{L"Temperature (K)",num(p.temperature)},{L"Specific heat (J/kg K)",num(p.specificHeat)},{L"Thermal conductivity (W/m K)",num(p.thermalConductivity)},{L"Solver maximum iterations",std::to_string(p.solverIterations)},{L"Absolute flow tolerance (m³/s)",num(p.solverAbsolute)},{L"Relative flow tolerance",num(p.solverRelative)}});if(!v)break;p.density=number((*v)[0]);p.viscosity=number((*v)[1]);p.dt=number((*v)[2]);p.mediumName=(*v)[3];p.temperature=number((*v)[4]);p.specificHeat=number((*v)[5]);p.thermalConductivity=number((*v)[6]);p.solverIterations=static_cast<unsigned>(integer((*v)[7]));p.solverAbsolute=number((*v)[8]);p.solverRelative=number((*v)[9]);commit(p);trace.log(Severity::info,"Engineering","Offline medium / step updated; online unchanged");break;}
    case PLANTPROPERTY:{refreshOffline();auto p=offline;auto idstr=text(objectId);auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==idstr;});if(it==p.objects.end())throw Error("Select an offline object first");auto& d=library.at(it->type);if(ui::isGraphic(it->type)){std::vector<FormField> appearance={{L"Width (chart units)",num(it->width)},{L"Height (chart units)",num(it->height)}};if(it->type=="GraphicText")appearance.emplace_back(L"Text",it->caption.empty()?"Text":it->caption);auto style=std::find_if(d.params.begin(),d.params.end(),[](const Var& f){return f.name=="Style";});if(style!=d.params.end())appearance.push_back(parameterField(*style,it->params.contains("Style")?it->params.at("Style"):style->def));auto values=form(win,L"Graphic appearance",appearance);if(!values)break;it->width=number((*values)[0]);it->height=number((*values)[1]);size_t k=2;if(it->type=="GraphicText")it->caption=(*values)[k++];if(style!=d.params.end())changeParameter(p,library,it->id,"Style",number((*values)[k]));commit(p);trace.log(Severity::info,"Engineering","Updated graphic appearance "+idstr);break;}std::vector<FormField> fields={countField(L"Inlet count",it->in<0?d.in.def:it->in,d.in.min,d.in.max),countField(L"Outlet count",it->out<0?d.out.def:it->out,d.out.min,d.out.max),countField(L"Signal cycle multiple (0=default)",int(it->rate),0,d.kind=="signal"?1000:1)};for(auto& f:d.params)fields.push_back(parameterField(f,it->params.count(f.name)?it->params.at(f.name):f.def));if(fields.size()>12){std::vector<std::string> names{"Dimensions_and_rate"};for(auto& f:d.params)names.push_back(f.name);auto choice=form(win,L"Object properties",{pick(L"Select property","",names)});if(!choice)break;if((*choice)[0]=="Dimensions_and_rate"){fields.erase(fields.begin()+3,fields.end());auto dims=form(win,L"Dimensions and cycle",fields);if(!dims)break;changeDimensions(p,library,idstr,integer((*dims)[0]),integer((*dims)[1]));it->rate=static_cast<unsigned>(integer((*dims)[2]));if(it->rate>1000||(d.kind!="signal"&&it->rate>1))throw Error("Invalid cycle multiple; physical objects use base step");}else{auto f=std::find_if(d.params.begin(),d.params.end(),[&](const Var& v){return v.name==(*choice)[0];});if(f==d.params.end())throw Error("Unknown parameter");auto value=form(win,L"Edit parameter",{parameterField(*f,it->params.count(f->name)?it->params.at(f->name):f->def)});if(!value)break;changeParameter(p,library,idstr,f->name,number((*value)[0]));}commit(p);trace.log(Severity::info,"Engineering","Updated offline properties of "+idstr+"; online unchanged");break;}auto v=form(win,L"Offline object properties",fields);if(!v)break;changeDimensions(p,library,idstr,integer((*v)[0]),integer((*v)[1]));it->rate=static_cast<unsigned>(integer((*v)[2]));if(it->rate>1000||(d.kind!="signal"&&it->rate>1))throw Error("Invalid cycle multiple; physical objects use base step");for(size_t i=0;i<d.params.size();++i){auto& f=d.params[i];double value=number((*v)[i+3]);if(value!= (it->params.count(f.name)?it->params.at(f.name):f.def))changeParameter(p,library,idstr,f.name,value);}commit(p);trace.log(Severity::info,"Engineering","Updated offline properties of "+idstr+"; online unchanged");break;}
    case PLANTLINK:case PLANTUNLINK:{refreshOffline();if(offline.objects.empty())throw Error("Insert components before connecting them");auto p=offline;std::vector<std::string> ids;for(auto& o:p.objects)ids.push_back(o.id);auto v=form(win,id==PLANTLINK?L"Connect offline endpoints":L"Disconnect offline endpoints",{pick(L"Connection kind","physical",{"physical","signal"}),pick(L"From object",text(objectId),ids),pick(L"To object","",ids)});if(!v)break;auto& a=*v;bool signal=a[0]=="signal";auto endpoints=[&](const std::string& name,bool sourceSide){std::vector<std::string> names;for(auto& o:p.objects)if(o.id==name){auto& def=library.at(o.type);if(signal){if(chartSignalPin(o.type,sourceSide))for(auto& f:(sourceSide?def.outputs:def.inputs))names.push_back(f.name);}else names=ports(o,def);}return names;};auto portsForm=form(win,L"Select connectors",{pick(L"From port / output","",endpoints(a[1],true)),pick(L"To port / input","",endpoints(a[2],false))});if(!portsForm)break;auto& b=*portsForm;Link chosen{a[1],b[0],a[2],b[1]};if(signal&&id==PLANTLINK&&needsLinePick(p,library,{a[1],b[0],PinRole::output},{a[2],b[1],PinRole::input})){auto which=form(win,L"Read which line variable?",{pick(L"Line variable","Temperature",lineFields(p))});if(!which)break;chosen.pick=(*which)[0];}editConnection(p,library,chosen,signal,id==PLANTUNLINK);commit(p);trace.log(Severity::info,"Engineering",std::string(id==PLANTLINK?"Connected ":"Disconnected ")+a[1]+"."+b[0]+" to "+a[2]+"."+b[1]);break;}
    case NEW:editors.reset();activateEditor(ui::EditorPage::charts);relayout();selectedObject.clear();inspectOnline=false;put(objectId,"");cancelWire();offline=Plant{};put(editor,serialize(offline));history.reset(text(editor));offChart="Main";offView=Viewport{};offlineViews.clear();offChartTabs.reset();path.clear();navSelection.clear();refreshLibrary();refreshOfflineViews();markSaved();setMode(ui::View::offline);InvalidateRect(offlineCanvas,nullptr,TRUE);trace.log(Severity::info,"Engineering","New offline draft; online unchanged");break;
    case EXAMPLE_CONNECTORS:case EXAMPLE_CONTROLS:case EXAMPLE_PLC:case EXAMPLE_THERMAL:case EXAMPLE_CHEM:case EXAMPLE_SIGNAL:case EXAMPLE_HYDRAULIC:case OPEN:{auto p=id==EXAMPLE_CONNECTORS?root/"Examples/PLCConnectors.hplant":id==EXAMPLE_CONTROLS?root/"Examples/ControlsAndGraphics.hplant":id==EXAMPLE_PLC?root/"Examples/VirtualPLC.hplant":id==EXAMPLE_THERMAL?root/"Examples/ThermalMixing.hplant":id==EXAMPLE_CHEM?root/"Examples/ChemBasic.hplant":id==EXAMPLE_SIGNAL?root/"Examples/Signals.hplant":id==EXAMPLE_HYDRAULIC?root/"Examples/Hydraulics.hplant":!openRequest.empty()?std::exchange(openRequest,fs::path()):choose(false,L"Hydra plant\0*.hplant\0All files\0*.*\0",L"hplant");if(p.empty())break;auto t=read(p);auto next=parsePlant(t);auto nextLibrary=effectiveLibrary(root/"Libraries",p);{unsigned resized=0;for(auto& o:next.objects){auto d=nextLibrary.find(o.type);if(d!=nextLibrary.end()&&o.width==100&&o.height==65&&applyComponentSize(d->second,o))++resized;}{const auto before=serialize(next);normalizePins(next,nextLibrary);if(serialize(next)!=before&&!resized)t=serialize(next);}if(resized){t=serialize(next);trace.log(Severity::info,"Engineering","Updated "+std::to_string(resized)+" objects to their component size");}}editors.reset();activateEditor(ui::EditorPage::charts);offline=std::move(next);navSelection.clear();selectedObject.clear();inspectOnline=false;put(objectId,"");cancelWire();put(editor,t);history.reset(t);offChart="Main";offView=Viewport{};offlineViews.clear();offChartTabs.reset();path=p;library=std::move(nextLibrary);updateLibraryControls();refreshOfflineViews();markSaved();setMode(ui::View::offline);fit(offlineCanvas);InvalidateRect(offlineCanvas,nullptr,TRUE);trace.log(Severity::info,"Engineering","Opened offline "+p.string()+"; online unchanged");break;}
    case SAVECURRENT:case SAVE:{auto p=id==SAVECURRENT&&!path.empty()?path:choose(true,L"Hydra plant\0*.hplant\0",L"hplant");if(p.empty())break;auto t=text(editor);saveProjectWithLibrary(path,p,t);path=p;refreshLibrary();refreshOfflineViews();markSaved();trace.log(Severity::info,"Engineering","Saved offline "+p.string());break;}
    case REFRESH:refreshLibrary();refreshOffline();break;
    case LIBREFRESH:refreshLibrary();refreshOfflineViews();InvalidateRect(offlineCanvas,nullptr,FALSE);break;
    case ADD:{if(viewMode==ui::View::online||noEditor||portalEditor||hardwareEditor||projectEditor||couplingEditor)setMode(ui::View::offline);refreshOffline();std::vector<std::string> libraryNames;for(auto& [name,def]:library)libraryNames.push_back(name);auto f=form(win,L"Insert offline object",{pick(L"Published component type",text(typeBox),libraryNames),{L"Unique object ID", ""}});if(!f)break;auto t=(*f)[0],idstr=(*f)[1];if(!library.count(t))throw Error("Select a published component library type");if(!validEngineeringIdentifier(idstr))throw Error("Enter a valid unique object ID (letters, digits and underscore)");auto p=offline;Object o;o.id=idstr;o.type=t;o.chart=offChart;auto n=std::count_if(p.objects.begin(),p.objects.end(),[&](auto& existing){return existing.chart==offChart;});o.x=snapCoordinate(20.0+static_cast<double>(n%4)*130.0,snap);o.y=snapCoordinate(35.0+static_cast<double>(n/4)*105.0,snap);p.objects.push_back(o);commit(p);selectedObject=idstr;put(objectId,idstr);refreshInspector();trace.log(Severity::info,"Engineering","Added offline object "+idstr);break;}
    case PORTS:{refreshOffline();auto p=offline;auto idstr=text(objectId);auto f=form(win,L"Configure port dimensions",{{L"Object ID",idstr},{L"Inlet count",text(inCount)},{L"Outlet count",text(outCount)}});if(!f)break;idstr=(*f)[0];changeDimensions(p,library,idstr,integer((*f)[1]),integer((*f)[2]));commit(p);trace.log(Severity::info,"Engineering",idstr+": changed offline port counts");break;}
    case REMOVE:{syncDraft();auto idstr=text(objectId);auto p=offline;auto impact=removalImpact(p,idstr);auto prompt="Remove "+idstr+"?\n\nPhysical connections: "+std::to_string(impact.physical)+"\nSignal connections: "+std::to_string(impact.signals)+"\nPLC tags to unassign (not delete): "+std::to_string(impact.tags)+"\n\nUndo restores the object and connections.";if(notice(win,wide(prompt).c_str(),L"Remove offline object",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)break;removeEngineeringObject(p,library,idstr);selectedObject.clear();put(objectId,"");commit(p);trace.log(Severity::info,"Engineering","Removed offline object "+idstr+"; incident wires removed, PLC declarations retained");break;}
    case COMPILE:{if(busy())throw Error("Build already running");refreshOffline();refreshLibrary();prepared.reset();buildText=text(editor);auto p=offline;auto l=library;build=std::async(std::launch::async,[this,p,l]{return buildPlant(root,p,l,trace);});trace.log(Severity::info,"Engineering","Offline revision captured for native compilation");break;}
    case LOAD:{if(busy())throw Error("Wait for the current compiler operation to finish");if(!prepared)throw Error("Compile offline changes first");if(text(editor)!=buildText&&notice(win,L"The offline draft changed after compilation. Load the older prepared revision anyway?",L"Prepared revision",MB_YESNO|MB_ICONWARNING)!=IDYES)break;if(notice(win,L"Load this trusted native module into the runtime? Native component code has full process privileges.",L"Native deployment",MB_YESNO|MB_ICONWARNING)!=IDYES)break;runtime->load(*prepared);onlineViews.clear();onChartTabs.reset();onView=Viewport{};activeText=buildText;prepared.reset();break;}
    case START:if(!online.loaded||text(editor)!=activeText){command(SIMSTART);break;}startCouplings();runtime->start();setMode(ui::View::online);break;case PAUSE:runtime->pause();break;case STEP:runtime->singleStep();break;case RESET:runtime->reset();break;
    case PARAM:{auto snapshot=runtime->snapshot();FormField choice(L"Online parameter","");for(auto& f:snapshot.values)if(f.role==parameter&&f.tunable)choice.choices.emplace_back(std::to_string(f.index),f.object+"."+f.name);if(choice.choices.empty())throw Error("No online-tunable parameters. Load a plant with tunable parameters first.");auto selected=form(win,L"Select online parameter",{choice});if(!selected)break;auto idx=static_cast<unsigned>(integer((*selected)[0]));auto f=std::find_if(snapshot.values.begin(),snapshot.values.end(),[&](const auto& v){return v.index==idx;});if(f==snapshot.values.end())throw Error("Parameter unavailable");auto value=form(win,L"Tune online parameter",{liveParameterField(snapshot,*f)});if(value){if(runtime->snapshot().revision!=snapshot.revision)throw Error("Online revision changed");runtime->setParameter(idx,number((*value)[0]));}break;}
#endif
    default:break;} }catch(const std::exception& e){trace.log(Severity::error,"Operation",e.what());lastError=e.what();if((id>=COUPLINGEDITOR&&id<=TAGCLOSE)||id==TAGCSVIMPORT||id==TAGCSVEXPORT||id==PROJECTCHECK)notice(win,wide(lastError).c_str(),L"Coupling configuration",MB_OK|MB_ICONWARNING);}tick();}
    void tick(){refreshDiagnostics();
#ifdef HYDRA_DEV
        if(devNav){auto d=devDefinition();if(d&&d->name!=devRootName)makeDevTree();}
#endif
        std::wstring title=path.empty()?(runtime?L"Untitled project":L"Untitled component"):path.stem().wstring();
        if(dirty())title+=L"*";if(testPlayback){std::ifstream progress(root.parent_path()/"progress.txt");std::string step;if(std::getline(progress,step))title+=L"   |   Testing   "+wide(step);}
        if(documentTitle!=title){documentTitle=title;putw(win,title);InvalidateRect(win,nullptr,FALSE);}
        try{if(build.valid()&&build.wait_for(std::chrono::seconds(0))==std::future_status::ready){prepared=build.get();trace.log(Severity::info,"Deployment","Prepared revision ready; select Load online");if(pendingInit&&runtime){pendingInit=false;runtime->load(*prepared);onlineViews.clear();onChartTabs.reset();onView=Viewport{};activeText=buildText;prepared.reset();trace.log(Severity::info,"Runtime","Simulation initialized");if(pendingStart){pendingStart=false;runtime->start();}startCouplings();setMode(ui::View::online);}}if(devBuild.valid()&&devBuild.wait_for(std::chrono::seconds(0))==std::future_status::ready){auto p=devBuild.get();trace.log(Severity::info,"Engineering","Build result: "+p.string());}}catch(const std::exception& e){trace.log(Severity::error,"Build",e.what());lastError=e.what();}
#ifndef HYDRA_DEV
    online=runtime->snapshot();updateNav();
    if(scriptEditor){const bool active=online.scriptStatus=="Running"||online.scriptStatus=="Waiting"||online.scriptStatus=="Dialog";std::string st=online.script.empty()?std::string("Script not started"):"Script "+online.script+": "+online.scriptStatus+(online.scriptStatus=="Dialog"?"  -  "+online.scriptDialog:"")+(online.scriptError.empty()?"":"  -  "+online.scriptError)+(active?"  (line "+std::to_string(online.scriptLine)+")":"");
        if(st!=scriptRuntimeShown){scriptRuntimeShown=st;scriptStatusShown=st;SetWindowTextW(scriptState,wide(st).c_str());relayout();refreshInspector();}}if(!onlineSelected.empty()&&std::none_of(online.plant.objects.begin(),online.plant.objects.end(),[&](auto& o){return o.id==onlineSelected&&o.chart==onChart;}))onlineSelected.clear();refreshInspector();changeCaption(offlineLabel,online.loaded?(text(editor)==activeText?L"OFFLINE | Matches deployed draft":L"OFFLINE | Undeployed changes"):L"OFFLINE | Editable plant");changeCaption(onlineLabel,online.loaded?L"ONLINE | "+std::wstring(online.running?L"Running":L"Paused")+L" | t="+wide(num(online.time))+L" s | "+wide(num(online.lastCycleMs))+L" ms/cycle":L"ONLINE | No loaded revision");std::ostringstream s;if(online.loaded){s<<"Revision: "<<online.revision<<"\nCycles: "<<online.cycles<<" | Overruns: "<<online.overruns<<" | Last/max ms: "<<online.lastCycleMs<<" / "<<online.maxCycleMs<<"\n";for(auto& f:online.values)s<<f.index<<"  "<<f.object<<'.'<<f.name<<" = "<<num(f.value)<<(f.tunable&&f.role==parameter?" [tunable]":"")<<"\n";}else s<<"Compile an offline plant, then Load online.\n";if(rawVisible){auto t=s.str();if(text(onlineText)!=t)put(onlineText,t);}if(onlineCanvas&&IsWindowVisible(onlineCanvas))InvalidateRect(onlineCanvas,nullptr,FALSE);changeCaption(status,wide(busy()?"Compiling offline; existing runtime continues":prepared?"Prepared revision ready to load":online.running?"Online  |  Running  |  Load "+std::to_string(int(std::lround(online.load)))+" %"+(online.omitted?"  |  "+std::to_string(online.omitted)+" cycles omitted":std::string())+(online.scriptStatus=="Running"||online.scriptStatus=="Waiting"?"  |  Script "+online.script+" running":std::string()):online.scriptStatus=="Dialog"?"Online  |  Paused by script "+online.script:online.loaded?"Online  |  Paused  |  "+online.revision:"Offline  |  Edit the plant, then compile to prepare a revision"));refreshSignalTable();if(taskInfo&&taskPage==2){auto message="Offline charts: "+std::to_string(offline.charts.size())+"\r\nObjects: "+std::to_string(offline.objects.size())+"\r\nLibraries: "+std::to_string(library.size())+"\r\n\r\nOnline: "+(online.loaded?online.revision:"not loaded")+"\r\nCycles: "+std::to_string(online.cycles)+"\r\nOverruns: "+std::to_string(online.overruns);if(wtext(taskInfo)!=wide(message))putw(taskInfo,wide(message));}if(taskPage==3)refreshCouplingTable();
#else
    if(GetFocus()!=source||!IsWindowVisible(source))codeEditor.hide();codeEditor.highlight();refreshGutter();refreshDevGrid();refreshGeneralGrid();refreshPreview();if(devNav){auto rootNode=TreeView_GetRoot(devNav);auto title=path.empty()?L"Component type":path.stem().wstring();if(previewDefinition)title=wide(previewDefinition->name);if(title!=devTreeTitle){devTreeTitle=title;TVITEMW item{};item.mask=TVIF_TEXT;item.hItem=rootNode;item.pszText=title.data();TreeView_SetItem(devNav,&item);}}changeCaption(status,wide(busy()?"MSVC compilation in progress":"HydraDEV ready | Define, compile and publish components"));
#endif
    for(auto [id,b]:buttons)EnableWindow(b,available(id));for(auto b:chartTools)EnableWindow(b,available(GetDlgCtrlID(b)));for(auto b:tagTools)EnableWindow(b,available(GetDlgCtrlID(b)));for(auto b:portalTools)EnableWindow(b,available(GetDlgCtrlID(b)));if(couplingEditor)refreshTags();if(projectEditor)refreshProjectManager();if(plcAdd)EnableWindow(plcAdd,available(PLCADD));if(plcTest)EnableWindow(plcTest,available(PLCWRITE));if(wireStart)changeCaption(status,wide(wireHint()));if(!lastError.empty())changeCaption(status,wide("Error: "+lastError));try{publishTrend();}catch(const std::exception& e){shareTrend=false;trace.log(Severity::error,"HydraTrace",e.what());lastError=e.what();}}
    static float pinSize(double zoom){return float(9*std::clamp(zoom,.25,1.8));}
    struct ChartGeometry {
        double minX=0,minY=0,scale=1;
        ChartGeometry(const Viewport& v):minX(-v.x/v.zoom),minY(-v.y/v.zoom),scale(v.zoom){}
        int width(const Object& o)const{return std::max(3,int(o.width*scale));}
        int height(const Object& o)const{return std::max(3,int(o.height*scale));}
        POINT pos(const Object& o)const{return {LONG((o.x-minX)*scale),LONG((o.y-minY)*scale)};}
        POINT at(const Object& o,VisualPoint a)const{auto q=pos(o);return {q.x+LONG(width(o)*a.x/100),q.y+LONG(height(o)*a.y/100)};}
        POINT port(const Object& o,const Definition& d,const std::string& name)const{double w=o.width,h=o.height;const auto pins=pinLayout(d,o,w,h);auto found=pins.find(name);return at(o,found==pins.end()?VisualPoint{50,50}:found->second);}
    };
    struct ChartHit {bool signal=false;Link link;};
    std::optional<ChartHit> contextLink;
    std::string contextPort;
    POINT endpoint(const ChartGeometry& g,const Library& lib,const Object& o,const std::string& pn,bool signal,bool output)const{
        auto q=g.pos(o);auto d=lib.find(o.type);if(d==lib.end())return q;
        if(!signal)return g.port(o,d->second,pn);
        double w=o.width,h=o.height;const auto pins=pinLayout(d->second,o,w,h);
        auto found=pins.find(std::string(output?"output.":"input.")+pn);
        return found!=pins.end()?g.at(o,found->second):POINT{q.x+(output?g.width(o):0),q.y+g.height(o)/2};
    }
    struct PaintedPin { ChartPin pin; POINT point; };
    std::vector<PaintedPin> paintedPins;
    LRESULT fixturePin(HWND canvas,WPARAM query,LPARAM objectIndex){
        if(!testPlayback||canvas!=offlineCanvas||!IsWindowVisible(canvas)||objectIndex<0||size_t(objectIndex)>=offline.objects.size())return 0;
        UpdateWindow(canvas);
        const auto& object=offline.objects[size_t(objectIndex)];
        auto def=library.find(object.type);if(def==library.end())return 0;
        bool output=(HIWORD(query)&1)!=0;
        const auto& fields=output?def->second.outputs:def->second.inputs;
        if(LOWORD(query)>=fields.size())return 0;
        ChartPin wanted{object.id,fields[LOWORD(query)].name,output?PinRole::output:PinRole::input};
        for(auto& pin:paintedPins)if(pin.pin==wanted){
            auto p=pin.point;
            p={ui::pixels(canvas,p.x),ui::pixels(canvas,p.y)};RECT client{};GetClientRect(canvas,&client);
            if(!PtInRect(&client,p)||p.x>=32766||p.y>=32766)return 0;
            return MAKELONG(p.x+1,p.y+1);
        }
        return 0;
    }
    static std::vector<RoutePoint> screenBends(const ChartGeometry& g,const std::vector<VisualPoint>& world){std::vector<RoutePoint> out;for(const auto& v:world)out.push_back({LONG((v.x-g.minX)*g.scale),LONG((v.y-g.minY)*g.scale)});return out;}
    void hitConnection(bool off,POINT pt){
        contextLink.reset();contextPort.clear();const auto& p=off?offline:online.plant;const auto& lib=off?library:online.library;const auto& chart=off?offChart:onChart;ChartGeometry g(off?offView:onView);
        for(auto& o:p.objects)if(o.chart==chart){auto d=lib.find(o.type);if(d==lib.end())continue;
            for(auto& name:ports(o,d->second)){auto at=g.port(o,d->second,name);if(std::abs(at.x-pt.x)<=5&&std::abs(at.y-pt.y)<=5){contextPort=o.id+"."+name;break;}}}
        auto object=[&](const std::string& name){return std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==name;});};
        for(bool signal:{true,false})for(auto& l:signal?p.signals:p.links){
            auto a=object(l.a),b=object(l.b);if(a==p.objects.end()||b==p.objects.end())continue;
            auto pa=endpoint(g,lib,*a,l.pa,signal,true),pb=endpoint(g,lib,*b,l.pb,signal,false);
            if(hitChartRoute({pt.x,pt.y},{pa.x,pa.y},{pb.x,pb.y},a->chart==chart,b->chart==chart,screenBends(g,l.bends))){contextLink=ChartHit{signal,l};return;}
        }
    }
    std::vector<ChartPin> pickPins(POINT mouse,std::optional<PinRole> required={})const{
        ChartGeometry geometry(offView);int best=10000;std::vector<ChartPin> found;
        for(auto it=offline.objects.rbegin();it!=offline.objects.rend();++it){
            if(it->chart!=offChart)continue;
            auto d=library.find(it->type);if(d==library.end())continue;
            auto visit=[&](const std::string& name,PinRole role){
                if(required&&role!=*required)return;
                if(role!=PinRole::physical&&!chartSignalPin(it->type,role==PinRole::output))return;
                auto p=endpoint(geometry,library,*it,name,role!=PinRole::physical,role==PinRole::output);
                auto hit=pinHit(mouse.x-p.x,mouse.y-p.y);
                if(!hit||*hit>best)return;
                if(*hit<best){best=*hit;found.clear();}
                found.push_back({it->id,name,role});
            };
            for(auto& port:ports(*it,d->second))visit(port,PinRole::physical);
            for(auto& f:d->second.inputs)if(signalPinExists(d->second,f.name,false,it->in,it->out))visit(f.name,PinRole::input);
            for(auto& f:d->second.outputs)if(pinShown(d->second,*it,f.name,true))visit(f.name,PinRole::output);
        }
        return found;
    }
    void cancelWire(){wireStart.reset();wireBends.clear();wireTargets.clear();wireError.clear();wirePress=false;lastError.clear();}
    void hoverPin(const ChartPin& pin){
        if(wireStart||!status)return;auto text=pin.object+"."+pin.name;
        for(const auto& l:offline.signals)if(!l.pick.empty()&&((l.a==pin.object&&l.pa==pin.name&&pin.role==PinRole::output)||(l.b==pin.object&&l.pb==pin.name&&pin.role==PinRole::input)))text+="  "+l.a+"."+l.pa+" > "+l.b+"."+l.pb+": "+l.pick;
        if(text!=hovered){hovered=text;changeCaption(status,wide(text));}
    }
    std::string hovered;
    std::string pinLabel(const ChartPin& pin)const{return pin.object+"."+pin.name;}
    // Pins that would accept the wire being drawn. They are ringed on the chart.
    void findWireTargets(){
        wireTargets.clear();if(!wireStart||offline.objects.size()>200)return;
        for(const auto& o:offline.objects){auto d=library.find(o.type);if(d==library.end()||o.chart!=offChart)continue;
            auto test=[&](const std::string& name,PinRole role){if((role==PinRole::physical)!=(wireStart->role==PinRole::physical))return;try{auto draft=offline;ChartPin pin{o.id,name,role};if(role!=PinRole::physical&&needsLinePick(draft,library,*wireStart,pin)){connectChartPins(draft,library,*wireStart,pin,"Temperature");wireTargets.push_back(pin);return;}connectChartPins(draft,library,*wireStart,pin);wireTargets.push_back(pin);}catch(const std::exception&){}};
            for(auto& name:ports(o,d->second))test(name,PinRole::physical);
            for(auto& f:d->second.inputs)test(f.name,PinRole::input);
            for(auto& f:d->second.outputs)if(pinShown(d->second,o,f.name,true))test(f.name,PinRole::output);}
    }
    void startWire(const ChartPin& pin,POINT mouse){
        cancelWire();wireStart=pin;wireMouse=mouse;selectedObject=pin.object;put(objectId,selectedObject);refreshInspector();findWireTargets();changeCaption(status,wide(wireHint()));
    }
    // Which variable of a line should the destination read? Empty when the menu is dismissed.
    std::string chooseLineField(const Plant& p){
        const auto names=lineFields(p);auto menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING|MF_DISABLED,0,L"Read which line variable?");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        for(size_t i=0;i<names.size();++i){auto title=names[i];for(const auto& v:p.lineVars)if(v.name==names[i]&&!v.unit.empty())title+=" ["+v.unit+"]";AppendMenuW(menu,MF_STRING,i+1,wide(title).c_str());}
        POINT at;GetCursorPos(&at);int choice=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY,at.x,at.y,win,nullptr);DestroyMenu(menu);
        return choice?names[size_t(choice-1)]:std::string{};
    }
    void finishWire(const ChartPin& pin){
        if(!wireStart)return;
        try{auto draft=offline;const auto first=*wireStart;std::string pick;if(needsLinePick(draft,library,first,pin)){pick=chooseLineField(draft);if(pick.empty())return;}connectChartPins(draft,library,first,pin,pick);
            auto& added=first.role==PinRole::physical?draft.links.back():draft.signals.back();
            added.bends.clear();for(const auto& v:wireBends)added.bends.push_back({double(v.x),double(v.y)});
            if(first.role==PinRole::input)std::reverse(added.bends.begin(),added.bends.end());
            commit(std::move(draft));cancelWire();trace.log(Severity::info,"Chart","Connected "+pinLabel(first)+" and "+pinLabel(pin));}
        catch(const std::exception& e){wireError=e.what();lastError=e.what();changeCaption(status,wide("Error: "+lastError));trace.log(Severity::error,"Chart",e.what());}
    }
    const Object* objectAt(POINT pt)const{
        ChartGeometry g(offView);for(auto it=offline.objects.rbegin();it!=offline.objects.rend();++it){if(it->chart!=offChart)continue;auto q=g.pos(*it);if(pt.x>=q.x-4&&pt.x<=q.x+g.width(*it)+4&&pt.y>=q.y-4&&pt.y<=q.y+g.height(*it)+4)return &*it;}
        return nullptr;
    }
    std::optional<size_t> choosePin(const std::vector<ChartPin>& pins,POINT mouse){
        if(pins.size()<2)return pins.empty()?std::optional<size_t>{}:std::optional<size_t>{0};
        auto menu=CreatePopupMenu();
        for(size_t i=0;i<pins.size();++i){auto& p=pins[i];auto title=p.object+"."+p.name+(p.role==PinRole::physical?" (physical)":p.role==PinRole::input?" (input)":" (output)");AppendMenuW(menu,MF_STRING,i+1,wide(title).c_str());}
        POINT screen{ui::pixels(offlineCanvas,mouse.x),ui::pixels(offlineCanvas,mouse.y)};ClientToScreen(offlineCanvas,&screen);
        int choice=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY,screen.x,screen.y,win,nullptr);DestroyMenu(menu);if(!choice)return {};
        return size_t(choice-1);
    }
    // A click or release while a wire is being drawn: a pin or a component finishes it, empty chart adds a corner.
    void continueWire(POINT mouse){
        ChartGeometry g(offView);auto pins=pickPins(mouse);
        if(pins.size()==1&&pins.front()==*wireStart)return;
        if(pins.empty()){
            if(auto* object=objectAt(mouse)){
                if(object->id==wireStart->object)return;
                for(const auto& t:wireTargets)if(t.object==object->id)pins.push_back(t);
                if(pins.empty()){wireError=object->id+" has no free connector that accepts "+pinLabel(*wireStart);return;}
            }else{
                if(wireBends.size()<32)wireBends.push_back({LONG(snapCoordinate(offView.worldX(mouse.x),snap)),LONG(snapCoordinate(offView.worldY(mouse.y),snap))});
                wireError.clear();return;
            }
        }
        if(auto i=choosePin(pins,mouse))finishWire(pins[*i]);
    }
    bool clickPin(POINT mouse){
        if(wireStart){continueWire(mouse);}
        else{auto pins=pickPins(mouse);if(pins.empty())return false;auto i=choosePin(pins,mouse);if(!i)return true;startWire(pins[*i],mouse);}
        if(wireStart){wirePress=true;wireDown=mouse;SetCapture(offlineCanvas);}
        InvalidateRect(offlineCanvas,nullptr,FALSE);return true;
    }
    // Press on a pin, drag, release on the target.
    void releaseWire(POINT mouse){
        if(!wirePress)return;wirePress=false;if(GetCapture()==offlineCanvas)ReleaseCapture();
        if(!wireStart||std::hypot(double(mouse.x-wireDown.x),double(mouse.y-wireDown.y))<8)return;
        auto pins=pickPins(mouse);if(!pins.empty()||objectAt(mouse))continueWire(mouse);
        InvalidateRect(offlineCanvas,nullptr,FALSE);
    }
    void backWire(){if(!wireBends.empty())wireBends.pop_back();else cancelWire();}
    std::string wireHint()const{
        return wireStart?"From "+pinLabel(*wireStart)+": click a ringed pin or component. Click empty space for a corner. Right-click steps back, Esc cancels.":"";
    }
    std::optional<POINT> wireOrigin()const{
        if(!wireStart)return {};
        for(auto& o:offline.objects)if(o.chart==offChart&&o.id==wireStart->object)return endpoint(ChartGeometry(offView),library,o,wireStart->name,wireStart->role!=PinRole::physical,wireStart->role==PinRole::output);
        return {};
    }
    bool operateChartControl(HWND h,POINT pt,bool doubleClick){
        if(h!=onlineCanvas||!runtime||onlineSelected.empty())return false;
        auto snapshot=runtime->snapshot();if(!snapshot.loaded||snapshot.revision!=online.revision)return false;
        auto it=std::find_if(snapshot.plant.objects.begin(),snapshot.plant.objects.end(),[&](const Object& o){return o.id==onlineSelected&&o.chart==onChart;});if(it==snapshot.plant.objects.end())return false;
        bool slider=it->type=="ControlSlider";bool pulse=it->type=="ControlButton";bool toggle=it->type=="ControlSwitch"||it->type=="ControlStepSwitch"||pulse;
        if(!slider&&!toggle)return false;if(slider&&doubleClick)return false;if(toggle&&!doubleClick)return false;
        ChartGeometry g(onView);auto q=g.pos(*it);double x=double(pt.x-q.x)/g.width(*it),y=double(pt.y-q.y)/g.height(*it);
        if(x<0||x>1||y<0||y>1)return false;if(slider&&(y<.38||y>.64))return false;
        auto name=pulse?"Trigger":"Position";
        try{for(auto& f:snapshot.values)if(f.object==it->id&&f.role==parameter&&f.tunable&&f.name==name){auto value=ui::directControlValue(it->type,f.value,(x-.08)/.84);if(!value)return false;runtime->setParameter(f.index,*value);online=runtime->snapshot();refreshInspector();InvalidateRect(h,nullptr,FALSE);return true;}throw Error("Control parameter unavailable in this revision");}catch(const std::exception& e){trace.log(Severity::error,"Chart control",e.what());notice(win,wide(e.what()).c_str(),L"Chart control",MB_OK|MB_ICONERROR);return true;}
    }
    void pickChart(HWND h,int px,int py){if(h!=offlineCanvas){inspectOnline=true;onlineSelected.clear();ChartGeometry g(onView);for(auto it=online.plant.objects.rbegin();it!=online.plant.objects.rend();++it){if(it->chart!=onChart)continue;auto q=g.pos(*it);if(px>=q.x&&px<=q.x+g.width(*it)&&py>=q.y&&py<=q.y+g.height(*it)){onlineSelected=it->id;break;}}refreshInspector();InvalidateRect(h,nullptr,FALSE);operateChartControl(h,{px,py},false);return;}try{syncDraft();inspectOnline=false;ChartGeometry g(offView);
        if(clickPin({px,py}))return;
        cancelWire();if(wireMode){InvalidateRect(h,nullptr,FALSE);return;}
        selectedObject.clear();put(objectId,"");for(auto it=offline.objects.rbegin();it!=offline.objects.rend();++it){auto& o=*it;if(o.chart!=offChart)continue;auto q=g.pos(o);if(px>=q.x&&px<=q.x+g.width(o)&&py>=q.y&&py<=q.y+g.height(o)){selectedObject=o.id;put(objectId,o.id);if(library.count(o.type)){auto& d=library.at(o.type);put(inCount,std::to_string(o.in<0?d.in.def:o.in));put(outCount,std::to_string(o.out<0?d.out.def:o.out));}dragObject=o.id;dragOrigin={px,py};dragCurrent=dragOrigin;dragScale=g.scale;SetCapture(h);break;}}refreshInspector();InvalidateRect(h,nullptr,FALSE);
    }catch(const std::exception& e){lastError=e.what();changeCaption(status,wide(lastError));trace.log(Severity::error,"Chart",e.what());InvalidateRect(h,nullptr,FALSE);}}
    void releaseChart(HWND h,int px,int py){if(h==offlineCanvas&&wirePress){releaseWire({px,py});return;}if(h!=offlineCanvas||dragObject.empty())return;auto id=dragObject;dragObject.clear();if(GetCapture()==h)ReleaseCapture();if(std::abs(px-dragOrigin.x)<3&&std::abs(py-dragOrigin.y)<3)return;try{auto p=parsePlant(text(editor));auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});if(it==p.objects.end())throw Error("Moved object no longer exists");it->x=snapCoordinate(it->x+double(px-dragOrigin.x)/dragScale,snap);it->y=snapCoordinate(it->y+double(py-dragOrigin.y)/dragScale,snap);commit(p);trace.log(Severity::debug,"Chart","Moved offline object "+id);}catch(const std::exception& e){trace.log(Severity::error,"Chart",e.what());}}
    bool paintDirect(HWND h,HDC dc){
        (void)dc;if(!d2d||!format)return false;RECT rc{};GetClientRect(h,&rc);if(rc.right<=0||rc.bottom<=0)return true;auto& slot=chartTargets[h==offlineCanvas?0:1];auto size=D2D1::SizeU(static_cast<UINT32>(rc.right),static_cast<UINT32>(rc.bottom));if(!slot){auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(),96,96);if(FAILED(d2d->CreateHwndRenderTarget(props,D2D1::HwndRenderTargetProperties(h,size),&slot)))return false;}else{auto old=slot->GetPixelSize();if(old.width!=size.width||old.height!=size.height)if(FAILED(slot->Resize(size))){slot->Release();slot=nullptr;return false;}}auto* target=slot;auto d=static_cast<float>(ui::dpi(h));target->SetDpi(d,d);rc=ui::bounds(h);
        ID2D1SolidColorBrush* brush=nullptr;if(FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0x536879),&brush)))return false;
        bool off=h==offlineCanvas;const auto& p=off?offline:online.plant;const auto& lib=off?library:online.library;const auto& chart=off?offChart:onChart;const auto& v=off?offView:onView;ChartGeometry g(v);
        auto color=[&](unsigned c){brush->SetColor(D2D1::ColorF(c));};auto point=[](POINT a){return D2D1::Point2F(float(a.x),float(a.y));};auto line=[&](POINT a,POINT b,unsigned c,float width=1){color(c);target->DrawLine(point(a),point(b),brush,width);};auto txt=[&](float x,float y,const std::string& str,unsigned c=0x304657,float width=200){auto w=wide(str);color(c);target->DrawText(w.c_str(),UINT32(w.size()),format,D2D1::RectF(x,y,x+width,y+19),brush,D2D1_DRAW_TEXT_OPTIONS_CLIP);};
        std::map<std::pair<std::string,std::string>,double> liveValues;if(!off)for(auto& f:online.values){auto role=f.role==parameter?"param":f.role==state?"state":f.role==input?"input":"output";liveValues[{f.object,std::string(role)+"."+f.name}]=f.value;}
        const double v_scale=std::clamp(g.scale,.5,3.0);auto drawSymbol=[&](const Object& o,const Definition& d,const std::string& view,D2D1_RECT_F bounds){bool any=false;for(auto& original:d.visuals){if(original.view!=view)continue;any=true;auto s=original;if(s.kind=="path"&&(o.type=="GraphicPolyline"||o.type=="GraphicPolygon")&&!o.caption.empty())s.path=o.caption;auto v=resolveVisual(s,[&](const std::string& field)->std::optional<double>{if(off){if(s.property=="text"&&(field.rfind("output.",0)==0||field.rfind("state.",0)==0))return std::optional<double>{-std::numeric_limits<double>::infinity()};return defaultLookup(d,&o)(field);}auto it=liveValues.find({o.id,field});if(it!=liveValues.end())return it->second;return {};},&d);if(!v.visible)continue;auto& a=v.shape;float w=bounds.right-bounds.left,h=bounds.bottom-bounds.top;auto r=D2D1::RectF(bounds.left+float(a.x*w/100),bounds.top+float(a.y*h/100),bounds.left+float((a.x+a.w)*w/100),bounds.top+float((a.y+a.h)*h/100));if(ui::symbolGeometry(a))ui::drawShape(d2d,target,brush,a,r,float(view=="basic"?v_scale:1));else if(a.kind=="text"){color(a.color);auto t=wide(ui::graphicCaption(o.type,o.caption,a.caption));target->DrawText(t.c_str(),UINT32(t.size()),format,r,brush,D2D1_DRAW_TEXT_OPTIONS_CLIP);}}return any;};
        target->BeginDraw();target->Clear(D2D1::ColorF(off?0xFFFFFF:0xFFFCF6));double spacing=10*v.zoom;if(spacing>=7){color(0xE2E9ED);for(double x=std::fmod(v.x,spacing);x<rc.right;x+=spacing)for(double y=std::fmod(v.y,spacing);y<rc.bottom;y+=spacing)target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(float(x),float(y)),.65f,.65f),brush);}if(spacing>=7){const double major=spacing*5;color(0xEEF1F3);for(double x=std::fmod(v.x,major);x<rc.right;x+=major)target->DrawLine(D2D1::Point2F(float(x),0),D2D1::Point2F(float(x),float(rc.bottom)),brush,.6f);for(double y=std::fmod(v.y,major);y<rc.bottom;y+=major)target->DrawLine(D2D1::Point2F(0,float(y)),D2D1::Point2F(float(rc.right),float(y)),brush,.6f);}
        auto locate=[&](const std::string& id)->const Object*{for(auto& o:p.objects)if(o.id==id)return &o;return nullptr;};auto endpoint=[&](const Object& o,const std::string& pn,bool signal,bool output){return this->endpoint(g,lib,o,pn,signal,output);};
        auto links=[&](const auto& items,bool signal){unsigned c=signal?0x000000:0x167B9D; /* SIMIT draws signal connections as thin black lines */for(auto& l:items){auto a=locate(l.a),b=locate(l.b);if(!a||!b)continue;bool av=a->chart==chart,bv=b->chart==chart;if(!av&&!bv)continue;auto pa=endpoint(*a,l.pa,signal,true),pb=endpoint(*b,l.pb,signal,false);if(av&&bv){const auto route=routeThrough({pa.x,pa.y},screenBends(g,l.bends),{pb.x,pb.y});for(size_t k=1;k<route.size();++k)line({route[k-1].x,route[k-1].y},{route[k].x,route[k].y},c,signal?1.0f:1.5f);}else{POINT local=av?pa:pb;auto remote=av?b:a;LONG x=local.x+(av?34:-34);line(local,{x,local.y},c,2);auto def=lib.find(remote->type);if(def!=lib.end())drawSymbol(*remote,def->second,"link",D2D1::RectF(float(x+(av?3:-55)),float(local.y-12),float(x+(av?55:-3)),float(local.y+12)));txt(float(x+(av?3:-155)),float(local.y-29),remote->chart+"/"+remote->id,c,155);}}};links(p.links,false);links(p.signals,true);
        if(g.scale>.7)for(auto& t:p.plcTags){auto& m=t.mapping;if(!tagBound(t)||m.role==parameter)continue;auto o=locate(m.object);if(!o||o->chart!=chart||isPlcConnector(o->type))continue;if(auto td=lib.find(o->type);td!=lib.end()&&!pinPresent(td->second,*o,m.name))continue;bool out=m.direction==Direction::feedback;auto pt=endpoint(*o,m.name,true,out);LONG x=pt.x+(out?48:-48);unsigned col=out?0x278B54:0xB34C49;line(pt,{x,pt.y},col,1.3f);float w=std::min(190.0f,std::max(54.0f,float(t.symbol.size())*7+14));float left=out?float(x):float(x)-w;color(out?0xE2F2E6:0xF9E3E1);target->FillRectangle(D2D1::RectF(left,float(pt.y-9),left+w,float(pt.y+9)),brush);color(col);target->DrawRectangle(D2D1::RectF(left,float(pt.y-9),left+w,float(pt.y+9)),brush,1);txt(left+3,float(pt.y-8),t.symbol,col,w-6);}

        bool any=false;for(auto& o:p.objects){if(o.chart!=chart)continue;any=true;auto q=g.pos(o);if(q.x>rc.right||q.y>rc.bottom||q.x+g.width(o)<0||q.y+g.height(o)<0)continue;auto r=D2D1::RectF(float(q.x),float(q.y),float(q.x+g.width(o)),float(q.y+g.height(o)));auto def=lib.find(o.type);bool custom=def!=lib.end()&&drawSymbol(o,def->second,"basic",r);if(!custom){color(off?0xE4EFF6:0xFFEBD7);target->FillRectangle(r,brush);}bool selected=off?o.id==selectedObject:o.id==onlineSelected;color(selected?0x2176B8:0x738999);if(selected||!custom)target->DrawRectangle(r,brush,selected?2.0f:1.0f);if(isPlcConnector(o.type)){auto tag=connectorTag(p,o);auto label=tag?p.couplingName+"."+tag->symbol:"Unassigned";txt(float(q.x+4),float(q.y+4),label,o.type=="PLCOutputConnector"?0x993F3F:0x277349,float(std::max(1,g.width(o)-8)));}else if(g.scale>=.45&&!ui::isGraphic(o.type)&&!(lib.count(o.type)&&lib.at(o.type).hideName)){if(custom){const float est=float(o.id.size())*6.6f;txt(float(q.x)+float(g.width(o))/2-est/2,float(q.y-17),o.id,0x3D8CB4,est+20);}else txt(float(q.x+4),float(q.y+3),o.id,0x263F51,float(g.width(o)-5));if(!custom&&g.height(o)>32)txt(float(q.x+4),float(q.y+19),o.type,0x526A7A,float(g.width(o)-5));}auto d=lib.find(o.type);if(d!=lib.end()){auto signalPins=[&](const std::vector<Var>& fields,bool output){if(!chartSignalPin(o.type,output))return;for(size_t k=0;k<fields.size();++k){auto& f=fields[k];if(!pinShown(d->second,o,f.name,output))continue;auto pt=endpoint(o,f.name,true,output);if(off&&testPlayback)paintedPins.push_back({{o.id,f.name,output?PinRole::output:PinRole::input},pt});unsigned pc=output?0x245E8A:0x19796D;ui::drawPin(d2d,target,brush,{double(pt.x),double(pt.y)},r,!output,pinConnected(p,o.id,f.name,output?PinRole::output:PinRole::input),pc,pinSize(g.scale));}};signalPins(d->second.inputs,false);signalPins(d->second.outputs,true);auto names=ports(o,d->second);for(auto& pn:names){auto pt=g.port(o,d->second,pn);bool first=off&&wireStart&&wireStart->object==o.id&&wireStart->name==pn&&wireStart->role==PinRole::physical;color(first?0xE78A20:0x167B9D);ui::drawPin(d2d,target,brush,{double(pt.x),double(pt.y)},r,inletPort(pn),pinConnected(p,o.id,pn,PinRole::physical),first?0xE78A20:0x167B9D,pinSize(g.scale));}} }
        if(off&&!drawType.empty()&&!drawPath.nodes.empty()){
            auto scr=[&](VisualPoint v){return POINT{LONG((v.x-g.minX)*g.scale),LONG((v.y-g.minY)*g.scale)};};const unsigned ink=0x087E8B;
            for(size_t i=1;i<drawPath.nodes.size();++i){POINT last=scr(drawPath.nodes[i-1].p);for(int k=1;k<=16;++k){auto q=scr(cubicPoint(drawPath.nodes[i-1],drawPath.nodes[i],k/16.0));line(last,q,ink,2);last=q;}}
            const auto& n=drawPath.nodes.back();line(scr(n.p),drawMouse,ink,1);
            if(drawType=="GraphicPolygon"&&drawPath.nodes.size()>1){line(drawMouse,scr(drawPath.nodes.front().p),0x9CA1A7,1);if(!samePoint(n.in,n.p))line(scr(n.in),scr(n.out),0x3B91AF,1);}
            for(const auto& k:drawPath.nodes){auto q=scr(k.p);color(0xFFFFFF);target->FillRectangle(D2D1::RectF(float(q.x-3),float(q.y-3),float(q.x+3),float(q.y+3)),brush);color(ink);target->DrawRectangle(D2D1::RectF(float(q.x-3),float(q.y-3),float(q.x+3),float(q.y+3)),brush,1);}
        }
        if(off&&wireStart){
            POINT from{wireMouse.x,wireMouse.y};
            if(auto start=wireOrigin()){from=*start;color(0x087E8B);target->DrawEllipse(D2D1::Ellipse(point(*start),7,7),brush,2);}
            std::vector<VisualPoint> world;for(const auto& v:wireBends)world.push_back({double(v.x),double(v.y)});const auto corners=screenBends(g,world);
            POINT last=from;for(const auto& c:corners){line(last,{c.x,last.y},0x087E8B,2);line({c.x,last.y},{c.x,c.y},0x087E8B,2);last={c.x,c.y};}
            line(last,{wireMouse.x,last.y},0x087E8B,2);line({wireMouse.x,last.y},wireMouse,0x087E8B,2);
            for(const auto& t:wireTargets)for(const auto& o:p.objects)if(o.id==t.object&&o.chart==chart){color(0xE78A20);target->DrawEllipse(D2D1::Ellipse(point(endpoint(o,t.name,t.role!=PinRole::physical,t.role==PinRole::output)),8,8),brush,2);}
            const bool bad=!wireError.empty();color(bad?0xFDE4E1:0xE3F3F4);target->FillRectangle(D2D1::RectF(6,6,float(rc.right-6),28),brush);
            txt(12,8,bad?wireError:wireHint(),bad?0x9B1C13:0x164E57,float(std::max<LONG>(1,rc.right-24)));
        }
        if(off&&!dragObject.empty()){for(auto& o:p.objects)if(o.id==dragObject){auto q=g.pos(o);float dx=float(dragCurrent.x-dragOrigin.x),dy=float(dragCurrent.y-dragOrigin.y);color(0x087E8B);target->DrawRectangle(D2D1::RectF(float(q.x)+dx,float(q.y)+dy,float(q.x+g.width(o))+dx,float(q.y+g.height(o))+dy),brush,2);break;}}
        if(!any)txt(12,12,off?"Drag a component, control or graphic here, or double-click its task-card entry.":online.loaded?"No objects in this online chart.":"No active runtime. Compile offline, then Load online.",0x536879,float(std::max<LONG>(1,rc.right-24)));
        txt(8,float(std::max<LONG>(0,rc.bottom-20)),std::to_string(int(v.zoom*100))+"%"+(off?(snap?" | Snap 10":" | Snap off"):" | Online"),0x536879);HRESULT hr=target->EndDraw();brush->Release();if(FAILED(hr)){slot->Release();slot=nullptr;}return SUCCEEDED(hr);
    }
    void paintChart(HWND h,HDC dc){if(h==offlineCanvas)paintedPins.clear();if(paintDirect(h,dc))return;if(h==offlineCanvas)paintedPins.clear();
        SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,96,96,nullptr);SetViewportExtEx(dc,ui::dpi(h),ui::dpi(h),nullptr);if(!renderFallbackLogged){renderFallbackLogged=true;trace.log(Severity::warning,"Graphics","Direct2D draw failed; using GDI fallback");}RECT rc=ui::bounds(h);FillRect(dc,&rc,(HBRUSH)(COLOR_WINDOW+1));SelectObject(dc,font());SetBkMode(dc,TRANSPARENT);bool off=h==offlineCanvas;auto& p=off?offline:online.plant;const auto& chartLibrary=off?library:online.library;SetTextColor(dc,RGB(43,75,94));if(p.objects.empty()){drawText(dc,12,12,off?L"Drag a component here or double-click a type in the library.":L"No objects in the active runtime.");return;}
        auto& chart=off?offChart:onChart;ChartGeometry g(off?offView:onView);auto locate=[&](const std::string& id)->const Object*{for(auto& o:p.objects)if(o.id==id)return &o;return nullptr;};auto endpoint=[&](const Object& o,const std::string& pn){auto d=chartLibrary.find(o.type);if(d!=chartLibrary.end())return g.port(o,d->second,pn);return g.pos(o);};
        auto drawRoutes=[&](const std::vector<Link>& links,bool signal){auto pen=CreatePen(PS_SOLID,signal?1:2,signal?RGB(47,145,78):RGB(20,120,155));auto old=SelectObject(dc,pen);for(auto& l:links){auto a=locate(l.a),b=locate(l.b);if(!a||!b)continue;bool av=a->chart==chart,bv=b->chart==chart;if(!av&&!bv)continue;auto pa=this->endpoint(g,chartLibrary,*a,l.pa,signal,true),pb=this->endpoint(g,chartLibrary,*b,l.pb,signal,false);if(av&&bv){LONG mid=(pa.x+pb.x)/2;MoveToEx(dc,pa.x,pa.y,nullptr);LineTo(dc,mid,pa.y);LineTo(dc,mid,pb.y);LineTo(dc,pb.x,pb.y);}else{auto pt=av?pa:pb;MoveToEx(dc,pt.x,pt.y,nullptr);LineTo(dc,pt.x+(av?34:-34),pt.y);drawText(dc,pt.x+(av?35:-155),pt.y-20,wide((av?b:a)->chart+"/"+(av?b:a)->id));}}SelectObject(dc,old);DeleteObject(pen);};drawRoutes(p.links,false);drawRoutes(p.signals,true);
        for(auto& o:p.objects){if(o.chart!=chart)continue;auto q=g.pos(o);RECT r{q.x,q.y,q.x+g.width(o),q.y+g.height(o)};HBRUSH brush=nullptr;auto visualDef=chartLibrary.find(o.type);bool custom=false;if(visualDef!=chartLibrary.end())for(auto& shape:visualDef->second.visuals)if(shape.view=="basic"){custom=true;auto resolved=resolveVisual(shape,[&](const std::string& field)->std::optional<double>{if(off)return defaultLookup(visualDef->second,&o)(field);for(auto& f:online.values){auto role=f.role==parameter?"param":f.role==state?"state":f.role==input?"input":"output";if(f.object==o.id&&field==std::string(role)+"."+f.name)return f.value;}return {};},&visualDef->second);if(resolved.visible){resolved.shape.caption=ui::graphicCaption(o.type,o.caption,resolved.shape.caption);drawVisualGdi(dc,resolved.shape,r);}}if(!custom){brush=CreateSolidBrush(off?RGB(225,237,245):RGB(255,235,213));FillRect(dc,&r,brush);DeleteObject(brush);}if(off&&o.id==selectedObject){brush=CreateSolidBrush(RGB(32,105,173));FrameRect(dc,&r,brush);InflateRect(&r,1,1);FrameRect(dc,&r,brush);DeleteObject(brush);}else if(!custom)FrameRect(dc,&r,(HBRUSH)GetStockObject(GRAY_BRUSH));SetTextColor(dc,RGB(43,75,94));if(isPlcConnector(o.type)){auto tag=connectorTag(p,o);drawText(dc,q.x+3,q.y+4,wide(tag?p.couplingName+"."+tag->symbol:"Unassigned"));}else if(!ui::isGraphic(o.type)&&!(chartLibrary.count(o.type)&&chartLibrary.at(o.type).hideName))drawText(dc,custom?q.x+g.width(o)/2-int(o.id.size()*13/4):q.x+3,q.y+(custom?-17:3),wide(o.id));if(!custom&&g.height(o)>35)drawText(dc,q.x+3,q.y+19,wide(o.type));auto d=chartLibrary.find(o.type);if(d!=chartLibrary.end()){auto names=ports(o,d->second);if(!custom&&g.height(o)>50)drawText(dc,q.x+3,q.y+35,wide(std::to_string(names.size())+" ports"));for(auto& pn:names){auto pt=g.port(o,d->second,pn);bool first=off&&wireStart&&wireStart->object==o.id&&wireStart->name==pn&&wireStart->role==PinRole::physical;ui::drawPinGdi(dc,{double(pt.x),double(pt.y)},r,inletPort(pn),pinConnected(p,o.id,pn,PinRole::physical),first?0xF59114:0x147896,pinSize(g.scale));}}}
        for(auto& o:p.objects)if(o.chart==chart){auto d=chartLibrary.find(o.type);if(d==chartLibrary.end())continue;
            for(bool output:{false,true})if(chartSignalPin(o.type,output))for(auto& f:output?d->second.outputs:d->second.inputs){if(!pinShown(d->second,o,f.name,output))continue;auto pt=this->endpoint(g,chartLibrary,o,f.name,true,output);if(off&&testPlayback)paintedPins.push_back({{o.id,f.name,output?PinRole::output:PinRole::input},pt});auto q=g.pos(o);ui::drawPinGdi(dc,{double(pt.x),double(pt.y)},RECT{q.x,q.y,q.x+g.width(o),q.y+g.height(o)},!output,pinConnected(p,o.id,f.name,output?PinRole::output:PinRole::input),output?0x9E5628:0x177570,pinSize(g.scale));if(g.scale>.7){for(auto& t:p.plcTags)if(tagBound(t)&&t.mapping.object==o.id&&t.mapping.name==f.name&&t.mapping.role==(output?hydra::output:input)){SetTextColor(dc,output?RGB(39,139,84):RGB(179,76,73));drawText(dc,output?pt.x+48:pt.x-48-static_cast<int>(t.symbol.size())*7,pt.y-8,wide(t.symbol));SetTextColor(dc,RGB(43,75,94));}}}}
        if(off)if(auto start=wireOrigin()){auto dash=CreatePen(PS_DASH,1,RGB(8,126,139));auto prev=SelectObject(dc,dash);MoveToEx(dc,start->x,start->y,nullptr);LineTo(dc,wireMouse.x,start->y);LineTo(dc,wireMouse.x,wireMouse.y);SelectObject(dc,prev);DeleteObject(dash);}

    }

};
App* app=nullptr;
LRESULT CALLBACK splitterProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_ERASEBKGND){RECT r{};GetClientRect(h,&r);FillRect(reinterpret_cast<HDC>(w),&r,ui::simit::brush(ui::simit::dark));return 1;}if(m==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,app&&h==app->propertySplitter?IDC_SIZENS:IDC_SIZEWE));return TRUE;}if(m==WM_LBUTTONDOWN){SetCapture(h);return 0;}if(m==WM_MOUSEMOVE&&GetCapture()==h&&app){POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&p);app->resizeSide(h,p.x,p.y);return 0;}if(m==WM_LBUTTONUP&&GetCapture()==h){ReleaseCapture();return 0;}return DefWindowProcW(h,m,w,l);}
LRESULT CALLBACK chartProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==desktop::queryPaintedPin&&app)return app->fixturePin(h,w,l);auto mouse=ui::logical(h,POINT{GET_X_LPARAM(l),GET_Y_LPARAM(l)});if(m==WM_SETCURSOR&&app&&h==app->offlineCanvas&&LOWORD(l)==HTCLIENT){POINT pt;GetCursorPos(&pt);ScreenToClient(h,&pt);if(const auto over=app->pickPins(ui::logical(h,pt));!over.empty()){app->hoverPin(over.front());SetCursor(LoadCursorW(nullptr,IDC_CROSS));return TRUE;}}if(m==WM_ERASEBKGND)return 1;if(m==WM_MOUSEWHEEL&&app){POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);p=ui::logical(h,p);auto& v=h==app->offlineCanvas?app->offView:app->onView;v.zoomAt(p.x,p.y,std::pow(1.15,GET_WHEEL_DELTA_WPARAM(w)/120.0));InvalidateRect(h,nullptr,FALSE);return 0;}if(m==WM_MBUTTONDOWN&&app){app->panning=true;app->panCanvas=h;app->panOrigin=mouse;SetCapture(h);return 0;}if(m==WM_MOUSEMOVE&&app&&app->panning&&app->panCanvas==h){POINT p=mouse;auto& v=h==app->offlineCanvas?app->offView:app->onView;v.x+=p.x-app->panOrigin.x;v.y+=p.y-app->panOrigin.y;app->panOrigin=p;InvalidateRect(h,nullptr,FALSE);return 0;}if(m==WM_MOUSEMOVE&&app&&h==app->offlineCanvas&&!app->dragObject.empty()&&GetCapture()==h){app->dragCurrent=mouse;InvalidateRect(h,nullptr,FALSE);return 0;}if(app&&h==app->offlineCanvas&&!app->drawType.empty()){if(m==WM_MOUSEMOVE){app->chartDrawMove(mouse);return 0;}if(m==WM_LBUTTONDOWN){SetFocus(h);app->chartDrawDown(mouse,(w&MK_SHIFT)!=0);return 0;}if(m==WM_LBUTTONUP){app->chartDrawUp();return 0;}if(m==WM_LBUTTONDBLCLK){app->finishChartDraw(false);return 0;}if(m==WM_RBUTTONDOWN||(m==WM_KEYDOWN&&w==VK_BACK)){app->chartDrawBack();return 0;}if(m==WM_KEYDOWN&&w==VK_RETURN){app->finishChartDraw(false);return 0;}if(m==WM_KEYDOWN&&w==VK_ESCAPE){app->cancelChartDraw();return 0;}if(m==WM_CAPTURECHANGED){app->drawPress=false;return 0;}if(m==WM_SETCURSOR&&LOWORD(l)==HTCLIENT){SetCursor(LoadCursorW(nullptr,IDC_CROSS));return TRUE;}}
if(app&&h==app->offlineCanvas&&app->wireStart){if(m==WM_MOUSEMOVE){app->wireMouse=mouse;InvalidateRect(h,nullptr,FALSE);return 0;}if(m==WM_KEYDOWN&&w==VK_ESCAPE){app->cancelWire();InvalidateRect(h,nullptr,FALSE);return 0;}if(m==WM_RBUTTONDOWN||(m==WM_KEYDOWN&&w==VK_BACK)){app->backWire();InvalidateRect(h,nullptr,FALSE);return 0;}}
if((m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_MBUTTONDOWN||m==WM_MOUSEWHEEL)&&app)app->finishCellEdit(true);if(m==WM_MBUTTONUP&&app&&app->panning){app->panning=false;ReleaseCapture();return 0;}if(m==WM_LBUTTONDBLCLK&&app){if(h==app->offlineCanvas){if(!app->pickPins(mouse).empty()){return 0;}else if(!app->wireMode&&!app->selectedObject.empty())app->showParameters();}else if(h==app->onlineCanvas&&!app->onlineSelected.empty()){if(!app->operateChartControl(h,mouse,true)){auto it=app->online.library.find([&](){for(auto& o:app->online.plant.objects)if(o.id==app->onlineSelected)return o.type;return std::string{};}());if(it!=app->online.library.end()&&std::any_of(it->second.visuals.begin(),it->second.visuals.end(),[](const auto& v){return v.view=="window";}))app->command(VISWINDOW);}}return 0;}if(m==WM_LBUTTONDOWN&&app){SetFocus(h);app->pickChart(h,mouse.x,mouse.y);return 0;}if(m==WM_LBUTTONUP&&app){app->releaseChart(h,mouse.x,mouse.y);return 0;}if(m==WM_CAPTURECHANGED&&app){app->dragObject.clear();app->panning=false;app->wirePress=false;InvalidateRect(h,nullptr,FALSE);return 0;}if(m==WM_PAINT&&app){PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);try{app->paintChart(h,dc);}catch(const std::exception& e){drawText(dc,8,8,wide(e.what()));}EndPaint(h,&ps);return 0;}return DefWindowProcW(h,m,w,l);}
LRESULT CALLBACK sourceGutterProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_ERASEBKGND)return 1;if(m==WM_PAINT&&app){PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);app->paintGutter(h,dc);EndPaint(h,&ps);return 0;}return DefWindowProcW(h,m,w,l);}
LRESULT CALLBACK libraryPreviewProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_ERASEBKGND)return 1;if(m==WM_PAINT&&app){PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);app->paintLibraryPreview(h,dc);EndPaint(h,&ps);return 0;}return DefWindowProcW(h,m,w,l);}
LRESULT CALLBACK devPreviewProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_PAINT&&app){PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);try{app->paintDevPreview(h,dc);}catch(const std::exception& e){drawText(dc,8,8,wide(e.what()));}EndPaint(h,&ps);return 0;}
    if(app){try{return app->symbols.message(h,m,w,l);}catch(const std::exception& e){app->trace.log(Severity::error,"Symbol designer",e.what());return 0;}}
    return DefWindowProcW(h,m,w,l);}
LRESULT CALLBACK mainProc(HWND h,UINT m,WPARAM w,LPARAM l){if(openPanel&&GetParent(openPanel)==h){if(m==WM_COMMAND&&(!l||GetParent(reinterpret_cast<HWND>(l))==h)&&LOWORD(w)!=CELLEDITOR)return 0;if(m==WM_CLOSE){SendMessageW(openPanel,WM_CLOSE,0,0);return 0;}}switch(m){case WM_APP+13:if(app&&GetFocus()==app->source&&app->source)app->completeSource();return 0;case WM_INITMENUPOPUP:if(app&&!HIWORD(l))app->menuState(reinterpret_cast<HMENU>(w));break;
case WM_CONTEXTMENU:if(app&&app->context(reinterpret_cast<HWND>(w),{GET_X_LPARAM(l),GET_Y_LPARAM(l)}))return 0;break;
case WM_ERASEBKGND:return 1;case WM_PAINT:if(app){PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);app->paintShell(dc);EndPaint(h,&ps);return 0;}break;case WM_MEASUREITEM:if(app&&ui::simit::measureMenu(h,*reinterpret_cast<MEASUREITEMSTRUCT*>(l)))return TRUE;break;case WM_DRAWITEM:if(app&&(app->paintMenu(*reinterpret_cast<DRAWITEMSTRUCT*>(l))||app->paintButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l))))return TRUE;break;case WM_LBUTTONDOWN:if(app&&app->shellClick(ui::logical(h,POINT{GET_X_LPARAM(l),GET_Y_LPARAM(l)})))return 0;break;case WM_CTLCOLORSTATIC:if(app){auto dc=reinterpret_cast<HDC>(w);RECT r{};GetWindowRect(reinterpret_cast<HWND>(l),&r);POINT p{(r.left+r.right)/2,(r.top+r.bottom)/2};ScreenToClient(h,&p);const bool card=ui::simit::inside(app->frame.task,ui::logical(h,p));const unsigned back=card?ui::simit::content2:ui::simit::light;SetBkColor(dc,ui::simit::ref(back));SetTextColor(dc,ui::simit::ref(ui::simit::ink));return reinterpret_cast<LRESULT>(ui::simit::brush(back));}break;case WM_CREATE:try{app->win=h;app->init();return 0;}catch(const std::exception& e){MessageBoxW(h,wide(e.what()).c_str(),L"Initialization failed",MB_ICONERROR);return -1;}case WM_SIZE:if(app&&app->status)app->layout(LOWORD(l),HIWORD(l));return 0;case WM_DPICHANGED:{auto r=reinterpret_cast<RECT*>(l);SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);if(app&&app->status){app->updateFonts();app->makeNavIcons();app->relayout();}return 0;}
case WM_GETMINMAXINFO:{auto p=(MINMAXINFO*)l;MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);p->ptMinTrackSize={std::min<LONG>(ui::pixels(h,730),mi.rcWork.right-mi.rcWork.left),std::min<LONG>(ui::pixels(h,520),mi.rcWork.bottom-mi.rcWork.top)};return 0;}case WM_NOTIFY:if(app){auto n=reinterpret_cast<NMHDR*>(l);if(n->code==NM_CUSTOMDRAW)return app->customDraw(n);if(n->code==NM_RCLICK){DWORD pos=GetMessagePos();if(app->context(n->hwndFrom,{GET_X_LPARAM(pos),GET_Y_LPARAM(pos)}))return TRUE;}
app->notify(n);}return 0;case WM_LBUTTONUP:if(app&&!app->tagDrag.empty()){auto name=app->tagDrag;app->tagDrag.clear();ReleaseCapture();POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&p);RECT r{};GetWindowRect(app->offlineCanvas,&r);if(IsWindowVisible(app->offlineCanvas)&&PtInRect(&r,p)){ScreenToClient(app->offlineCanvas,&p);p=ui::logical(app->offlineCanvas,p);app->dropTag(name,p);}return 0;}if(app&&!app->libDrag.empty()){auto type=app->libDrag;app->libDrag.clear();ReleaseCapture();POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&p);RECT r{};GetWindowRect(app->offlineCanvas,&r);if(IsWindowVisible(app->offlineCanvas)&&PtInRect(&r,p)){ScreenToClient(app->offlineCanvas,&p);p=ui::logical(app->offlineCanvas,p);app->dropType(type,p.x,p.y);}return 0;}break;case WM_CAPTURECHANGED:if(app){app->libDrag.clear();app->tagDrag.clear();}break;case WM_APP+20:if(app){try{app->beginCellEdit(int(w));}catch(const std::exception& e){app->trace.log(Severity::error,"Engineering",e.what());}}return 0;case WM_APP+22:if(app){try{app->editTagCell(int(w),int(l));}catch(const std::exception& e){app->trace.log(Severity::error,"Coupling",e.what());}}return 0;case WM_APP+32:if(app){app->fitOff=false;app->offView=Viewport{};app->offView.x=double(int(w)-100000);app->offView.y=double(int(l)-100000);if(app->offlineCanvas)InvalidateRect(app->offlineCanvas,nullptr,FALSE);}return 0; // automation: offline viewport at 100 % with origin (w,l)-100000
case WM_APP+31:if(app){static const wchar_t* all[]={L"Components",L"Controls",L"Macros",L"Graphic",L"Templates",L"Projects",L"Signals"};app->cardWanted=all[std::min<WPARAM>(w,6)];auto names=app->cardNames();for(size_t i=0;i<names.size();++i)if(names[i]==app->cardWanted)app->card=int(i);app->applyCard();app->relayout();InvalidateRect(h,nullptr,FALSE);}return 0;
case WM_APP+23:if(app){try{if(HIWORD(l)){if(LOWORD(l)==1)app->editGeneralCell(int(w));}else app->editVariableCell(int(w),LOWORD(l));}catch(const std::exception& e){app->trace.log(Severity::error,"Engineering",e.what());}}return 0;case WM_APP+21:if(app&&l==app->cellSerial)app->finishCellEdit(w!=0);return 0;case WM_COMMAND:if(app&&LOWORD(w)==CELLEDITOR){if(app->cellEditor&&reinterpret_cast<HWND>(l)==app->cellEditor&&(app->cellChoice?(HIWORD(w)==CBN_SELENDOK||HIWORD(w)==CBN_KILLFOCUS):HIWORD(w)==EN_KILLFOCUS))PostMessageW(h,WM_APP+21,TRUE,app->cellSerial);return 0;}if(app&&reinterpret_cast<HWND>(l)==app->source&&l&&HIWORD(w)==EN_CHANGE){app->codeEditor.dirty();return 0;}if(app&&((LOWORD(w)==SIGNALSEARCH&&HIWORD(w)==EN_CHANGE)||((LOWORD(w)==SIGNALORIGIN||LOWORD(w)==SIGNALDIRECTION||LOWORD(w)==SIGNALTYPE)&&HIWORD(w)==CBN_SELCHANGE))){app->refreshSignalTable();return 0;}if(app&&LOWORD(w)==TAGFILTER&&HIWORD(w)==EN_CHANGE){app->refreshTags();return 0;}if(app&&LOWORD(w)==HWFILTER&&HIWORD(w)==EN_CHANGE){app->refreshHardware();return 0;}if(app&&LOWORD(w)==REALTIME&&HIWORD(w)==CBN_SELCHANGE){static const double factors[]{.1,.25,.5,1,2,5,10,0};const auto i=SendMessageW(app->realTime,CB_GETCURSEL,0,0);if(i>=0&&i<8&&app->runtime)try{app->runtime->setSpeed(factors[i]);}catch(const std::exception& e){app->trace.log(Severity::error,"Runtime",e.what());}return 0;}if(app&&((LOWORD(w)==SIGNALNAME&&HIWORD(w)==EN_CHANGE)||(LOWORD(w)==SIGNALTYPE&&HIWORD(w)==CBN_SELCHANGE))){app->refreshSignalTable();app->refreshDevSignals();return 0;}if(app&&LOWORD(w)==DEVFORM&&(HIWORD(w)==EN_KILLFOCUS||HIWORD(w)==CBN_SELCHANGE)){if(reinterpret_cast<HWND>(l)==app->docEdit)app->applyDocEdit();else app->applyDevForm();return 0;}if(app&&LOWORD(w)==FINDBOX&&HIWORD(w)==EN_CHANGE){app->runFind();return 0;}if(app&&LOWORD(w)==LIBSCOPE&&HIWORD(w)==CBN_SELCHANGE){app->refreshLibList();return 0;}if(app&&LOWORD(w)==LIBSEARCH&&HIWORD(w)==EN_CHANGE){app->refreshLibList();return 0;}if(app&&HIWORD(w)==0&&LOWORD(w)>=NEW&&LOWORD(w)<CMD_END){if(app->testPlayback&&l&&IsWindowEnabled(reinterpret_cast<HWND>(l))&&GetDlgCtrlID(reinterpret_cast<HWND>(l))==LOWORD(w)&&app->available(LOWORD(w))){
    wchar_t kind[32]{};GetClassNameW(reinterpret_cast<HWND>(l),kind,32);
    if(_wcsicmp(kind,L"Button")==0)app->trace.log(Severity::debug,"Verification","Button handler entered ["+std::to_string(LOWORD(w))+"]");
}app->command(LOWORD(w));return 0;}break;case WM_TIMER:if(app&&w==ID_TIMER){app->tick();app->watchLink();}return 0;case WM_CLOSE:if(app&&app->busy()){notice(h,L"A compiler process is active. Close after it completes.",L"HydraSIM",MB_OK);return 0;}if(app&&!app->discardDraft())return 0;if(app){std::ofstream settings(app->layoutFile());settings<<app->leftWidth<<" "<<app->rightWidth<<" "<<app->propertyHeight<<" "<<app->inspectorShown;}DestroyWindow(h);return 0;case WM_DESTROY:KillTimer(h,ID_TIMER);PostQuitMessage(0);return 0;}return DefWindowProcW(h,m,w,l);}
}
#ifndef HYDRA_DEV
int runCoreTests(int,char**);
#endif
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR commandLine,int){
#ifndef HYDRA_DEV
// desktop::launch quotes every argument, so accept the quoted and unquoted forms.
std::wstring_view mode(commandLine);if(mode.size()>1&&mode.front()==L'"'&&mode.back()==L'"')mode=mode.substr(1,mode.size()-2);
if(mode==L"--desktop"||mode==L"--native-smoke"){char desktop[]="--desktop",smoke[]="--native-smoke",name[]="HydraPLANT";char* args[]={name,mode==L"--desktop"?desktop:smoke,nullptr};return runCoreTests(2,args);}
#endif
SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);struct ComApartment{HRESULT hr=OleInitialize(nullptr);~ComApartment(){if(SUCCEEDED(hr))OleUninitialize();}} apartment;try{INITCOMMONCONTROLSEX c{sizeof(c),ICC_STANDARD_CLASSES|ICC_WIN95_CLASSES};InitCommonControlsEx(&c);App a;app=&a;WNDCLASSW wc{};wc.hInstance=instance;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);wc.lpfnWndProc=mainProc;wc.lpszClassName=L"HydraMain";RegisterClassW(&wc);wc.lpfnWndProc=splitterProc;wc.lpszClassName=L"HydraSplitter";RegisterClassW(&wc);wc.style=CS_DBLCLKS;wc.lpfnWndProc=chartProc;wc.lpszClassName=L"HydraChart";wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&wc);wc.lpfnWndProc=devPreviewProc;wc.lpszClassName=L"HydraDevPreview";RegisterClassW(&wc);wc.lpfnWndProc=libraryPreviewProc;wc.lpszClassName=L"HydraLibraryPreview";RegisterClassW(&wc);wc.lpfnWndProc=sourceGutterProc;wc.lpszClassName=L"HydraSourceGutter";RegisterClassW(&wc);
#ifdef HYDRA_DEV
const wchar_t* const windowTitle = L"HydraDEV v0.17.0 [P170-SIMIT-01] | Component engineering";
#else
const wchar_t* const windowTitle = L"HydraPLANT v0.17.0 [P170-SIMIT-01] | Project engineering";
#endif
// CreateWindowW is a Windows SDK macro; do not put preprocessor directives in its arguments.
auto h=CreateWindowW(L"HydraMain",windowTitle,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1280,850,nullptr,nullptr,instance,nullptr);if(!h)return 1;ShowWindow(h,SW_MAXIMIZE);UpdateWindow(h);
#ifdef HYDRA_DEV
if(*commandLine){int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(args){std::vector<std::wstring> values;for(int i=0;i<argc;++i)values.emplace_back(args[i]);LocalFree(args);if(values.size()==3&&values[1]==L"--open-component"){auto file=fs::path(values[2]);if(file.extension()!=L".hcomp")throw Error("Expected a Hydra component definition");auto metadata=read(file);auto d=parseDefinition(metadata,file.parent_path());auto code=App::withSections(read(file.parent_path()/d.source),d);put(a.editor,metadata);a.setSource(code);a.path=file;a.markSaved();a.blankComponent=false;a.makeDevTree();a.setDevPage(0);a.trace.log(Severity::info,"Engineering","Opened editable library component "+d.name);}}}
#else
{int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);if(args){std::vector<std::wstring> values;for(int i=0;i<argc;++i)values.emplace_back(args[i]);LocalFree(args);
 // HydraPLANT.exe "<project>.hplant" opens the project, as double-clicking a project file does.
 if(values.size()==2&&fs::path(values[1]).extension()==L".hplant"){try{a.openRequest=values[1];a.command(OPEN);}catch(const std::exception& e){a.trace.log(Severity::error,"Project",e.what());}}}}
#endif
MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){
auto testing=desktop::testing::control.w;if(testing&&(msg.hwnd==testing||IsChild(testing,msg.hwnd))&&IsWindowVisible(testing)&&IsDialogMessageW(testing,&msg))continue;
#ifndef HYDRA_DEV
if(msg.message==WM_KEYDOWN&&(GetKeyState(VK_CONTROL)&0x8000)&&(msg.wParam=='Z'||msg.wParam=='Y')&&GetFocus()!=a.editor&&GetFocus()!=a.objectId&&GetFocus()!=a.libSearch&&GetFocus()!=a.tagFilter&&GetFocus()!=a.fieldIndex&&GetFocus()!=a.fieldValue&&GetFocus()!=a.inCount&&GetFocus()!=a.outCount&&IsWindowEnabled(h)){a.command(msg.wParam=='Z'?UNDO:REDO);continue;}
#endif
if(a.source && msg.hwnd==a.source){
    if(msg.message==WM_LBUTTONDOWN||msg.message==WM_PASTE||msg.message==WM_CUT)a.codeEditor.hide();
    if(msg.message==WM_KEYDOWN&&a.codeEditor.key(msg.wParam))continue;
    if(msg.message==WM_CHAR&&(msg.wParam=='.'||msg.wParam==':'||a.codeEditor.open())){DispatchMessageW(&msg);PostMessageW(h,WM_APP+13,0,0);continue;}
}
if(msg.message==WM_KEYDOWN&&a.cellEditor&&GetFocus()==a.cellEditor&&(msg.wParam==VK_RETURN||msg.wParam==VK_ESCAPE||msg.wParam==VK_TAB)){a.finishCellEdit(msg.wParam!=VK_ESCAPE);continue;}if(msg.message==WM_KEYDOWN && IsWindowEnabled(h)){
    bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
    int action=0;auto focus=GetFocus();
    if(ctrl){if(msg.wParam=='W'&&a.runtime)action=EDITORCLOSE;else if(msg.wParam=='O')action=OPEN;else if(msg.wParam=='N')action=NEW;else if(msg.wParam=='S')action=SAVECURRENT;else if(msg.wParam=='P'&&a.runtime)action=PRINTCHART;
        else if(focus==a.source&&focus)action=msg.wParam==VK_SPACE?SOURCECOMPLETE:msg.wParam=='F'?SOURCEFIND:msg.wParam=='G'?SOURCEGOTO:0;
        else if(focus==a.offlineCanvas&&focus)action=msg.wParam=='C'?OBJECTCOPY:msg.wParam=='V'?OBJECTPASTE:0;}
    if(msg.wParam==VK_ESCAPE&&!a.tagDrag.empty()){a.tagDrag.clear();ReleaseCapture();continue;}
    if((msg.wParam==VK_ESCAPE||msg.wParam==VK_RETURN||msg.wParam==VK_BACK)&&!a.drawType.empty()&&a.offlineCanvas&&msg.message==WM_KEYDOWN){if(msg.wParam==VK_ESCAPE)a.cancelChartDraw();else if(msg.wParam==VK_RETURN)a.finishChartDraw(false);else a.chartDrawBack();continue;}
    if(msg.wParam==VK_ESCAPE&&a.wireStart&&a.offlineCanvas){a.cancelWire();a.lastError.clear();InvalidateRect(a.offlineCanvas,nullptr,FALSE);continue;}
    if(msg.wParam==VK_F2&&focus==a.offlineCanvas&&a.available(OBJECTRENAME))action=OBJECTRENAME;
    if(msg.wParam==VK_F2&&focus==a.offTabs&&a.available(CHARTRENAME))action=CHARTRENAME;
    if(msg.wParam==VK_F1)action=HELP;
    if(msg.wParam==VK_DELETE&&focus&&focus==a.offlineCanvas)action=REMOVE;
    if(msg.wParam==VK_DELETE&&focus&&focus==a.tagTable&&a.available(TAGDELETE))action=TAGDELETE;
    if(msg.wParam==VK_F12&&a.runtime&&a.available(STEP))action=STEP;
    if(action){a.command(action);continue;}
    if(msg.wParam==VK_TAB && focus!=a.source && focus!=a.editor){auto next=GetNextDlgTabItem(h,focus,(GetKeyState(VK_SHIFT)&0x8000)!=0);if(next){SetFocus(next);continue;}}}
TranslateMessage(&msg);DispatchMessageW(&msg);}a.trace.log(Severity::info,"Application","Closed");return (int)msg.wParam;}catch(const std::exception& e){MessageBoxW(nullptr,wide(e.what()).c_str(),L"HydraSIM error",MB_ICONERROR);return 1;}}
