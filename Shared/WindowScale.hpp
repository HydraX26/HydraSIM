#pragma once
#include <windows.h>
#include <map>
#include <utility>
namespace hydra::ui {
inline int dpi(HWND h){UINT d=h?GetDpiForWindow(h):96;return d?int(d):96;}
inline int pixels(HWND h,int logical){return MulDiv(logical,dpi(h),96);}
inline int logical(HWND h,int physical){return MulDiv(physical,96,dpi(h));}
inline POINT logical(HWND h,POINT p){return {logical(h,p.x),logical(h,p.y)};}
inline RECT bounds(HWND h){RECT r{};GetClientRect(h,&r);r.right=logical(h,r.right);r.bottom=logical(h,r.bottom);return r;}
inline HFONT scaledFont(HWND h,bool code=false){
    struct Fonts{std::map<std::pair<int,bool>,HFONT> handles;~Fonts(){for(auto [k,v]:handles)if(v)DeleteObject(v);}};
    static Fonts cache;
    auto& font=cache.handles[{dpi(h),code}];
    if(!font)font=CreateFontW(-pixels(h,code?13:12),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,code?FIXED_PITCH:DEFAULT_PITCH,code?L"Courier New":L"Tahoma");
    return font?font:reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
}
// Bold variant of the interface font, for tree folders and headings.
inline HFONT boldFont(HWND h){
    static std::map<int,HFONT> handles;auto& font=handles[dpi(h)];
    if(!font)font=CreateFontW(-pixels(h,12),0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Tahoma");
    return font?font:scaledFont(h);
}
}
