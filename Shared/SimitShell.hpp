#pragma once
// The engineering shell laid out and coloured like a SIMIT workstation, so an engineer finds every pane where expected.
// Geometry is in logical pixels; painting and hit testing use the same rectangles.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <deque>
#include <functional>
#include <string>
#include "WindowScale.hpp"
#include "WorkspaceLayout.hpp"

namespace hydra::ui::simit {
// Colours sampled from the SIMIT V10 workstation.
inline constexpr unsigned chrome=0x879BAA,   // title, menu and toolbar rows, navigation tab strip
    header=0x738796,                        // pane headers, vertical tab strips, property header
    light=0xCDD9E1,                         // active tabs, empty panes, editor tab strip, card body
    strip=0xE7EFF7,                         // editor toolbars, search strip, popup menus
    tree=0xADBDCB, treeLine=0xBDCDD7,       // project navigation
    section=0xBECDD7,                       // group headings and table headers
    content=0xEBEFF5, content2=0xDFE5ED,    // property grid, table rows, category list
    newRow=0xFAFDFF,                        // empty "new" row of an editable table
    select=0x006487,                        // selected tree item and property category
    accent=0x3B91AF,                        // editor title bar, selected table row, hot menu item
    dark=0x0F1923,                          // bottom bar and pane separators
    inactiveTab=0x9AADBA, sideTab=0xADBECB,
    ink=0x233745, link=0x2D89B9, headText=0xF7F8F9, disabled=0x9CA1A7, background=0x283033;

struct Shell {
    Rect toolbar, leftStrip, navTab, nav, navHead, navTabs, navSearch, navStrip, navBody, leftSplit,
         center, editorHead, editorStrip, editorTools, editorBody, propSplit, props, propsHead, propsBody, propsCats, propsGrid,
         rightSplit, task, taskHead, taskBody, rightStrip, bottom;
};
struct ShellState { int navWidth=265, taskWidth=230, propsHeight=300; bool navOpen=true, taskOpen=true, propsOpen=true, maximized=false, hasProps=true; };

inline Shell shell(int w,int h,const ShellState& s){
    w=std::max(w,640);h=std::max(h,420);Shell r;
    const int top=28,H=h-24-top;
    r.toolbar={0,0,w,top};r.bottom={0,h-24,w,24};
    r.leftStrip={0,top,20,H};r.navTab={0,top+26,20,140};
    const bool nav=s.navOpen&&!s.maximized,task=s.taskOpen&&!s.maximized;
    const int navW=nav?std::clamp(s.navWidth,160,std::max(160,w/3)):0,taskW=task?std::clamp(s.taskWidth,170,std::max(170,w/3)):0;
    int cx=20,cr=w-19;
    if(nav){r.nav={20,top,navW,H};r.leftSplit={20+navW,top,3,H};cx=23+navW;
        r.navHead={20,top,navW,24};r.navTabs={20,top+24,navW,22};r.navSearch={20,top+46,navW,25};r.navStrip={20,top+71,navW,20};r.navBody={20,top+91,navW,std::max(20,H-91)};}
    r.rightStrip={w-19,top,19,H};
    if(task){r.task={w-19-taskW,top,taskW,H};r.rightSplit={r.task.x-3,top,3,H};cr=r.rightSplit.x;
        r.taskHead={r.task.x,top,taskW,24};r.taskBody={r.task.x,top+24,taskW,std::max(20,H-24)};}
    const int cw=std::max(200,cr-cx);r.center={cx,top,cw,H};
    r.editorHead={cx,top,cw,24};r.editorStrip={cx,top+24,cw,24};r.editorTools={cx,top+48,cw,24};
    int bodyBottom=top+H;
    if(s.hasProps){
        if(s.propsOpen){const int ph=std::clamp(s.propsHeight,80,std::max(80,H-180));r.props={cx,top+H-ph,cw,ph};r.propSplit={cx,r.props.y-3,cw,3};bodyBottom=r.propSplit.y;
            r.propsHead={cx,r.props.y,cw,21};r.propsBody={cx,r.props.y+21,cw,ph-21};const int cats=std::clamp(cw/3,150,390);r.propsCats={cx,r.propsBody.y,cats,r.propsBody.h};r.propsGrid={cx+cats+2,r.propsBody.y,cw-cats-2,r.propsBody.h};}
        else{r.propsHead={cx,top+H-21,cw,21};r.props=r.propsHead;r.propSplit={cx,r.propsHead.y-3,cw,3};bodyBottom=r.propSplit.y;}
    }
    r.editorBody={cx,top+72,cw,std::max(20,bodyBottom-top-72)};
    return r;
}
inline bool inside(const Rect& r,POINT p){return r.w>0&&r.h>0&&p.x>=r.x&&p.x<r.x+r.w&&p.y>=r.y&&p.y<r.y+r.h;}

// Owner-drawn menus: chrome-coloured bar with white captions, light popups with a grey icon gutter.
struct MenuText { std::wstring text, keys; bool bar=false, separator=false; };
inline std::deque<MenuText>& menuTexts(){static std::deque<MenuText> texts;return texts;}
inline HBRUSH brush(unsigned c){static std::map<unsigned,HBRUSH> cache;auto& b=cache[c];if(!b)b=CreateSolidBrush(RGB((c>>16)&255,(c>>8)&255,c&255));return b;}
inline COLORREF ref(unsigned c){return RGB((c>>16)&255,(c>>8)&255,c&255);}
inline void ownerDrawMenu(HMENU menu,bool bar){
    MENUINFO info{sizeof(info)};info.fMask=MIM_BACKGROUND;info.hbrBack=brush(bar?chrome:strip);SetMenuInfo(menu,&info);
    for(int i=0,n=GetMenuItemCount(menu);i<n;++i){
        wchar_t buffer[256]{};MENUITEMINFOW item{sizeof(item)};item.fMask=MIIM_FTYPE|MIIM_STRING|MIIM_SUBMENU|MIIM_DATA;item.dwTypeData=buffer;item.cch=255;
        if(!GetMenuItemInfoW(menu,i,TRUE,&item))continue;
        if(item.fType&MFT_OWNERDRAW){if(item.hSubMenu)ownerDrawMenu(item.hSubMenu,false);continue;}
        MenuText t;t.bar=bar;t.separator=(item.fType&MFT_SEPARATOR)!=0;std::wstring label=buffer;
        if(auto tab=label.find(L'\t');tab!=std::wstring::npos){t.keys=label.substr(tab+1);label.resize(tab);}t.text=label;
        menuTexts().push_back(t);
        MENUITEMINFOW set{sizeof(set)};set.fMask=MIIM_FTYPE|MIIM_DATA;set.fType=item.fType|MFT_OWNERDRAW;set.dwItemData=reinterpret_cast<ULONG_PTR>(&menuTexts().back());
        SetMenuItemInfoW(menu,i,TRUE,&set);
        if(item.hSubMenu)ownerDrawMenu(item.hSubMenu,false);
    }
}
inline bool measureMenu(HWND owner,MEASUREITEMSTRUCT& m){
    if(m.CtlType!=ODT_MENU||!m.itemData)return false;auto& t=*reinterpret_cast<const MenuText*>(m.itemData);
    if(t.separator){m.itemWidth=40;m.itemHeight=ui::pixels(owner,5);return true;}
    auto dc=GetDC(owner);auto old=SelectObject(dc,ui::scaledFont(owner));SIZE a{},b{};GetTextExtentPoint32W(dc,t.text.c_str(),int(t.text.size()),&a);if(!t.keys.empty())GetTextExtentPoint32W(dc,t.keys.c_str(),int(t.keys.size()),&b);SelectObject(dc,old);ReleaseDC(owner,dc);
    if(t.bar){m.itemWidth=UINT(a.cx+ui::pixels(owner,6));m.itemHeight=UINT(ui::pixels(owner,19));}
    else{m.itemWidth=UINT(a.cx+(b.cx?b.cx+ui::pixels(owner,32):0)+ui::pixels(owner,46));m.itemHeight=UINT(ui::pixels(owner,24));}
    return true;
}
// icon draws a command glyph into the gutter; it may do nothing.
inline bool drawMenu(HWND owner,const DRAWITEMSTRUCT& d,const std::function<void(HDC,RECT,int,bool)>& icon){
    if(d.CtlType!=ODT_MENU||!d.itemData)return false;auto& t=*reinterpret_cast<const MenuText*>(d.itemData);RECT r=d.rcItem;
    const bool hot=(d.itemState&(ODS_SELECTED|ODS_HOTLIGHT))!=0,off=(d.itemState&(ODS_DISABLED|ODS_GRAYED))!=0;
    SetBkMode(d.hDC,TRANSPARENT);auto old=SelectObject(d.hDC,ui::scaledFont(owner));
    if(t.bar){FillRect(d.hDC,&r,brush(hot?accent:chrome));SetTextColor(d.hDC,ref(off?disabled:0xFFFFFF));DrawTextW(d.hDC,t.text.c_str(),int(t.text.size()),&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|((d.itemState&ODS_NOACCEL)?DT_HIDEPREFIX:0));SelectObject(d.hDC,old);return true;}
    const int gutter=ui::pixels(owner,22);RECT g=r;g.right=g.left+gutter;FillRect(d.hDC,&g,brush(chrome));RECT body=r;body.left+=gutter;
    if(t.separator){FillRect(d.hDC,&body,brush(strip));auto pen=CreatePen(PS_DOT,1,RGB(0,0,0));auto op=SelectObject(d.hDC,pen);const int y=(r.top+r.bottom)/2;MoveToEx(d.hDC,body.left+2,y,nullptr);LineTo(d.hDC,body.right-2,y);SelectObject(d.hDC,op);DeleteObject(pen);SelectObject(d.hDC,old);return true;}
    FillRect(d.hDC,&body,brush(hot&&!off?accent:strip));
    if(icon)icon(d.hDC,g,int(d.itemID),off);
    SetTextColor(d.hDC,ref(off?disabled:hot?0xFFFFFF:0x000000));RECT text=body;text.left+=ui::pixels(owner,9);text.right-=ui::pixels(owner,16);
    DrawTextW(d.hDC,t.text.c_str(),int(t.text.size()),&text,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    if(!t.keys.empty())DrawTextW(d.hDC,t.keys.c_str(),int(t.keys.size()),&text,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    SelectObject(d.hDC,old);return true;
}

// Navigation-style trees: flat background, thin separators, filled triangles, highlight only behind the text.
struct TreeStyle { unsigned back=tree, line=treeLine; bool sections=false; std::function<bool(HTREEITEM)> action, muted; };
inline void paintTriangle(HDC dc,int x,int y,int size,bool down,unsigned c){
    POINT p[3];if(down){p[0]={x,y};p[1]={x+size,y};p[2]={x+size/2,y+size*4/5};}else{p[0]={x,y};p[1]={x+size*4/5,y+size/2};p[2]={x,y+size};}
    auto b=brush(c);auto pen=CreatePen(PS_SOLID,1,ref(c));auto ob=SelectObject(dc,b);auto op=SelectObject(dc,pen);Polygon(dc,p,3);SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(pen);
}
inline LRESULT drawTree(NMTVCUSTOMDRAW& c,const TreeStyle& style){
    auto tree=c.nmcd.hdr.hwndFrom;auto item=reinterpret_cast<HTREEITEM>(c.nmcd.dwItemSpec);
    switch(c.nmcd.dwDrawStage){
    case CDDS_PREPAINT:return CDRF_NOTIFYITEMDRAW;
    case CDDS_ITEMPREPAINT:{
        const bool root=TreeView_GetParent(tree,item)==nullptr;
        if(style.sections&&root){
            // Card section heading: full-width bar with a triangle, like "Basic components".
            RECT r=c.nmcd.rc;FillRect(c.nmcd.hdc,&r,brush(section));wchar_t text[128]{};TVITEMW it{};it.mask=TVIF_TEXT|TVIF_STATE;it.hItem=item;it.pszText=text;it.cchTextMax=127;it.stateMask=TVIS_EXPANDED;TreeView_GetItem(tree,&it);
            const int s=ui::pixels(tree,9);paintTriangle(c.nmcd.hdc,r.left+ui::pixels(tree,6),(r.top+r.bottom-s)/2,s,(it.state&TVIS_EXPANDED)!=0,ink);
            SetBkMode(c.nmcd.hdc,TRANSPARENT);SetTextColor(c.nmcd.hdc,ref(ink));auto old=SelectObject(c.nmcd.hdc,ui::boldFont(tree));RECT tr=r;tr.left+=ui::pixels(tree,22);DrawTextW(c.nmcd.hdc,text,-1,&tr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);SelectObject(c.nmcd.hdc,old);
            return CDRF_SKIPDEFAULT;
        }
        const bool selected=(c.nmcd.uItemState&CDIS_SELECTED)!=0;
        c.clrTextBk=ref(selected?select:style.back);c.clrText=ref(selected?0xFFFFFF:style.muted&&style.muted(item)?disabled:style.action&&style.action(item)?link:0x000000);
        c.nmcd.uItemState&=~CDIS_FOCUS;
        return CDRF_NOTIFYPOSTPAINT;}
    case CDDS_ITEMPOSTPAINT:{
        RECT row=c.nmcd.rc;auto pen=CreatePen(PS_SOLID,1,ref(style.line));auto op=SelectObject(c.nmcd.hdc,pen);MoveToEx(c.nmcd.hdc,row.left,row.bottom-1,nullptr);LineTo(c.nmcd.hdc,row.right,row.bottom-1);SelectObject(c.nmcd.hdc,op);DeleteObject(pen);
        if(TreeView_GetChild(tree,item)){
            RECT text{};*reinterpret_cast<HTREEITEM*>(&text)=item;
            if(SendMessageW(tree,TVM_GETITEMRECT,TRUE,reinterpret_cast<LPARAM>(&text))){
                const int icon=TreeView_GetImageList(tree,TVSIL_NORMAL)?ui::pixels(tree,19):0,indent=int(TreeView_GetIndent(tree));
                RECT button{text.left-icon-indent,row.top,text.left-icon,row.bottom-1};FillRect(c.nmcd.hdc,&button,brush(style.back));
                const bool open=(TreeView_GetItemState(tree,item,TVIS_EXPANDED)&TVIS_EXPANDED)!=0;const int s=ui::pixels(tree,9);
                paintTriangle(c.nmcd.hdc,button.left+(button.right-button.left-s)/2,(row.top+row.bottom-s)/2,s,open,ink);
            }
        }
        return CDRF_DODEFAULT;}
    }
    return CDRF_DODEFAULT;
}

// Tables: light rows with white rules, accent selection, flat bold headers.
struct ListStyle { unsigned row=content, selected=accent, rule=0xFFFFFF; std::function<unsigned(int,int)> cell; };
inline LRESULT drawList(NMLVCUSTOMDRAW& c,const ListStyle& style){
    auto list=c.nmcd.hdr.hwndFrom;const int item=int(c.nmcd.dwItemSpec);
    switch(c.nmcd.dwDrawStage){
    case CDDS_PREPAINT:return CDRF_NOTIFYITEMDRAW;
    case CDDS_ITEMPREPAINT:{
        const bool selected=ListView_GetItemState(list,item,LVIS_SELECTED)&LVIS_SELECTED;
        c.nmcd.uItemState&=~(CDIS_SELECTED|CDIS_FOCUS);
        c.clrTextBk=ref(selected?style.selected:style.row);c.clrText=ref(selected?0xFFFFFF:0x000000);
        return style.cell&&!selected?CDRF_NOTIFYSUBITEMDRAW|CDRF_NOTIFYPOSTPAINT:CDRF_NOTIFYPOSTPAINT;}
    case CDDS_ITEMPREPAINT|CDDS_SUBITEM:{if(style.cell){c.clrTextBk=ref(style.cell(item,c.iSubItem));c.clrText=0;}return CDRF_DODEFAULT;}
    case CDDS_ITEMPOSTPAINT:{
        RECT r{};ListView_GetItemRect(list,item,&r,LVIR_BOUNDS);auto pen=CreatePen(PS_SOLID,1,ref(style.rule));auto op=SelectObject(c.nmcd.hdc,pen);
        MoveToEx(c.nmcd.hdc,r.left,r.bottom-1,nullptr);LineTo(c.nmcd.hdc,r.right,r.bottom-1);
        auto header=ListView_GetHeader(list);for(int i=0,n=Header_GetItemCount(header),x=r.left;i<n;++i){x+=ListView_GetColumnWidth(list,i);MoveToEx(c.nmcd.hdc,x-1,r.top,nullptr);LineTo(c.nmcd.hdc,x-1,r.bottom);}
        SelectObject(c.nmcd.hdc,op);DeleteObject(pen);return CDRF_DODEFAULT;}
    }
    return CDRF_DODEFAULT;
}
// Table headers are drawn flat in the section colour with bold captions.
inline LRESULT CALLBACK headerHost(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR colour){
    if(m==WM_NOTIFY){auto n=reinterpret_cast<NMHDR*>(l);if(n->code==NM_CUSTOMDRAW&&n->hwndFrom==ListView_GetHeader(h)){auto& c=*reinterpret_cast<NMCUSTOMDRAW*>(l);
        if(c.dwDrawStage==CDDS_PREPAINT){RECT all{};GetClientRect(c.hdr.hwndFrom,&all);FillRect(c.hdc,&all,brush(unsigned(colour)));return CDRF_NOTIFYITEMDRAW;}
        if(c.dwDrawStage==CDDS_ITEMPREPAINT){RECT r=c.rc;FillRect(c.hdc,&r,brush(unsigned(colour)));wchar_t text[128]{};HDITEMW it{};it.mask=HDI_TEXT;it.pszText=text;it.cchTextMax=127;Header_GetItem(c.hdr.hwndFrom,int(c.dwItemSpec),&it);
            SetBkMode(c.hdc,TRANSPARENT);SetTextColor(c.hdc,RGB(0,0,0));auto old=SelectObject(c.hdc,ui::boldFont(h));r.left+=ui::pixels(h,4);DrawTextW(c.hdc,text,-1,&r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);SelectObject(c.hdc,old);
            auto pen=CreatePen(PS_SOLID,1,RGB(255,255,255));auto op=SelectObject(c.hdc,pen);MoveToEx(c.hdc,c.rc.right-1,c.rc.top,nullptr);LineTo(c.hdc,c.rc.right-1,c.rc.bottom);SelectObject(c.hdc,op);DeleteObject(pen);return CDRF_SKIPDEFAULT;}}}
    if(m==WM_NCDESTROY)RemoveWindowSubclass(h,headerHost,1);
    return DefSubclassProc(h,m,w,l);
}
inline void styleList(HWND list,unsigned empty,unsigned head=section){
    if(!list)return;ListView_SetBkColor(list,ref(empty));ListView_SetTextBkColor(list,ref(content));
    SetWindowSubclass(list,headerHost,1,head);
    SetWindowLongPtrW(list,GWL_EXSTYLE,GetWindowLongPtrW(list,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);SetWindowPos(list,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
}
inline void styleTree(HWND tree,unsigned back){
    if(!tree)return;TreeView_SetBkColor(tree,ref(back));TreeView_SetTextColor(tree,RGB(0,0,0));TreeView_SetLineColor(tree,ref(back));
    SetWindowLongPtrW(tree,GWL_STYLE,(GetWindowLongPtrW(tree,GWL_STYLE)&~TVS_HASLINES)|TVS_HASBUTTONS|TVS_LINESATROOT|TVS_FULLROWSELECT);
    SetWindowLongPtrW(tree,GWL_EXSTYLE,GetWindowLongPtrW(tree,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);SetWindowPos(tree,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
}

// Caption bar in the chrome colour where Windows allows it (Windows 11).
inline void tintCaption(HWND h){
    using Set=HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD);static auto set=reinterpret_cast<Set>(GetProcAddress(LoadLibraryW(L"dwmapi.dll"),"DwmSetWindowAttribute"));if(!set)return;
    COLORREF caption=ref(chrome),text=RGB(255,255,255),border=ref(chrome);set(h,35,&caption,sizeof(caption));set(h,36,&text,sizeof(text));set(h,34,&border,sizeof(border));
}
}
