#pragma once
#include <ole2.h>
#include <richedit.h>
#include <richole.h>
#include <tom.h>
#include "SourceTools.hpp"

namespace hydra::editor {
inline std::wstring buffer(HWND h) {
    GETTEXTLENGTHEX length{GTL_NUMCHARS|GTL_PRECISE,1200};
    auto n=SendMessageW(h,EM_GETTEXTLENGTHEX,reinterpret_cast<WPARAM>(&length),0);
    std::wstring value(static_cast<size_t>(std::max<LRESULT>(0,n))+1,L'\0');
    GETTEXTEX req{static_cast<DWORD>(value.size()*sizeof(wchar_t)),GT_DEFAULT,1200,nullptr,nullptr};
    auto used=SendMessageW(h,EM_GETTEXTEX,reinterpret_cast<WPARAM>(&req),reinterpret_cast<LPARAM>(value.data()));
    value.resize(static_cast<size_t>(std::max<LRESULT>(0,used)));return value;
}
class SourceEditor {
    HWND h{},popup{};Completion choices{};LONG caretAtOpen{};
    bool changed=true;
    int previousFirst=-1,previousHeight=-1;
    ITextDocument* doc{};
    void paint(long first,long last,COLORREF color){
        ITextRange* r{};ITextFont* f{};
        if(SUCCEEDED(doc->Range(first,last,&r))){
            if(SUCCEEDED(r->GetFont(&f))){f->SetForeColor(color);f->Release();}
            r->Release();
        }
    }
public:
    ~SourceEditor(){if(doc)doc->Release();}
    void attach(HWND control){
        h=control;
        SendMessageW(h,EM_SETEVENTMASK,0,SendMessageW(h,EM_GETEVENTMASK,0,0)|ENM_CHANGE);
        SendMessageW(h,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(12,8));
        IRichEditOle* ole{};
        if(SendMessageW(h,EM_GETOLEINTERFACE,0,reinterpret_cast<LPARAM>(&ole)) && ole){
            ole->QueryInterface(__uuidof(ITextDocument),reinterpret_cast<void**>(&doc));ole->Release();
        }
    }
    void dirty(){changed=true;}
    void highlight(){
        if(!h || !doc || !IsWindowVisible(h))return;
        int line=static_cast<int>(SendMessageW(h,EM_GETFIRSTVISIBLELINE,0,0));
        RECT rect{};GetClientRect(h,&rect);
        if(!changed && line==previousFirst && rect.bottom==previousHeight)return;
        changed=false;previousFirst=line;previousHeight=rect.bottom;
        auto s=buffer(h);
        long first=static_cast<long>(SendMessageW(h,EM_LINEINDEX,line,0));
        long last=static_cast<long>(SendMessageW(h,EM_LINEINDEX,line+rect.bottom/8+8,0));
        if(last<0)last=static_cast<long>(s.size());
        if(first<0 || first>=last)return;
        static constexpr COLORREF colors[]={RGB(35,55,70),RGB(49,62,151),RGB(0,104,111),RGB(148,58,33),RGB(105,59,135),RGB(65,111,71),RGB(119,74,28)};
        bool modified=SendMessageW(h,EM_GETMODIFY,0,0)!=0;
        long count{};doc->Freeze(&count);doc->Undo(tomSuspend,nullptr);
        paint(first,last,colors[0]);
        scan(s,last,[&](size_t a,size_t b,Ink kind){
            if(b>static_cast<size_t>(first))paint(std::max(first,static_cast<long>(a)),std::min(last,static_cast<long>(b)),colors[static_cast<int>(kind)]);
        });
        doc->Undo(tomResume,nullptr);doc->Unfreeze(&count);
        SendMessageW(h,EM_SETMODIFY,modified,0);
        changed=false;
    }
    bool open()const{return popup&&IsWindowVisible(popup);}
    void hide(){if(popup)ShowWindow(popup,SW_HIDE);}
    bool accept(){
        if(!open())return false;
        int i=int(SendMessageW(popup,LB_GETCURSEL,0,0));hide();
        if(i<0||size_t(i)>=choices.words.size())return false;
        CHARRANGE sel{};SendMessageW(h,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&sel));
        if(sel.cpMin!=caretAtOpen||sel.cpMax!=caretAtOpen||choices.end>buffer(h).size())return false;
        sel.cpMin=static_cast<LONG>(choices.start);sel.cpMax=static_cast<LONG>(choices.end);SendMessageW(h,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&sel));
        SendMessageW(h,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(choices.words[i].c_str()));return true;
    }
    bool key(WPARAM vk){
        if(!open())return false;
        if(vk==VK_ESCAPE){hide();return true;}
        if(vk==VK_RETURN||vk==VK_TAB){accept();return true;}
        if(vk==VK_UP||vk==VK_DOWN){
            int i=int(SendMessageW(popup,LB_GETCURSEL,0,0));int n=int(choices.words.size());
            SendMessageW(popup,LB_SETCURSEL,std::clamp(i+(vk==VK_DOWN?1:-1),0,n-1),0);return true;
        }
        if(vk==VK_LEFT||vk==VK_RIGHT||vk==VK_HOME||vk==VK_END)hide();
        return false;
    }
    bool suggest(const Definition* d){
        CHARRANGE sel{};SendMessageW(h,EM_EXGETSEL,0,reinterpret_cast<LPARAM>(&sel));caretAtOpen=sel.cpMin;
        choices=complete(buffer(h),sel.cpMin,d);
        if(choices.words.empty()){hide();return false;}
        if(!popup){
            popup=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,L"LISTBOX",L"Source completion",WS_POPUP|WS_BORDER|WS_VSCROLL|LBS_NOINTEGRALHEIGHT,0,0,1,1,GetAncestor(h,GA_ROOT),nullptr,GetModuleHandleW(nullptr),nullptr);
            if(!popup)return false;
            SetWindowSubclass(popup,[](HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data)->LRESULT{
                auto self=reinterpret_cast<SourceEditor*>(data);
                if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
                if(m==WM_LBUTTONDOWN){auto hit=SendMessageW(w,LB_ITEMFROMPOINT,0,lp);if(!HIWORD(hit)){SendMessageW(w,LB_SETCURSEL,LOWORD(hit),0);self->accept();}return 0;}
                return DefSubclassProc(w,m,wp,lp);
            },1,reinterpret_cast<DWORD_PTR>(this));
        }
        SendMessageW(popup,WM_SETFONT,SendMessageW(h,WM_GETFONT,0,0),FALSE);
        SendMessageW(popup,LB_RESETCONTENT,0,0);
        for(auto& word:choices.words){
            std::wstring row=word;
            if(d)for(const auto* fields:{&d->params,&d->states,&d->inputs,&d->outputs})for(auto& f:*fields)if(std::wstring(f.name.begin(),f.name.end())==word&&!f.unit.empty())row+=L"   ["+std::wstring(f.unit.begin(),f.unit.end())+L"]";
            SendMessageW(popup,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(row.c_str()));
        }
        SendMessageW(popup,LB_SETCURSEL,0,0);
        POINTL pos{};SendMessageW(h,EM_POSFROMCHAR,reinterpret_cast<WPARAM>(&pos),sel.cpMin);
        POINT p{pos.x,pos.y};ClientToScreen(h,&p);MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
        int height=int(SendMessageW(popup,LB_GETITEMHEIGHT,0,0))*int(std::min<size_t>(8,choices.words.size()))+4;
        int width=MulDiv(240,GetDpiForWindow(h),96),line=MulDiv(21,GetDpiForWindow(h),96);
        int y=p.y+line+height<=mi.rcWork.bottom?p.y+line:p.y-height;
        SetWindowPos(popup,HWND_TOPMOST,std::clamp<LONG>(p.x,mi.rcWork.left,std::max(mi.rcWork.left,mi.rcWork.right-width)),std::max<LONG>(y,mi.rcWork.top),width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        return true;
    }
};
}
