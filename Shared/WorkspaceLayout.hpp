#pragma once
#include <algorithm>
#include "EditorWorkspace.hpp"
namespace hydra::ui {
// Pixel-based layout; all painting and hit testing use the same rectangles.
struct Rect {int x=0,y=0,w=0,h=0;};
enum class View { offline, online, split };
struct Layout {Rect toolbar,mode,nav,work,task,properties,trace,status;};
inline Layout layout(int width,int height,int traceHeight,int leftWidth,int rightWidth,bool developer,int propertyHeight=-1){
    const int w=std::max(500,width),h=std::max(360,height);
    const int left=std::clamp(leftWidth,95,std::min(320,w/4));
    const int right=std::clamp(rightWidth,115,std::min(350,w/3));
    const int toolbarHeight=ui::toolbarHeight(w,developer);
    const int modeHeight=!developer&&w<900?56:29;
    const int top=toolbarHeight+modeHeight+4, status=h-25;
    const int trace=traceHeight==0?status:status-std::clamp(traceHeight,std::min(105,h/5),std::max(105,h-top-178));
    const int bottom=trace-5, center=left+5, centerWidth=w-left-right-10;
    int ph=developer?0:std::clamp(propertyHeight<0?std::clamp((bottom-top)/3,45,170):propertyHeight,45,std::max(45,bottom-top-180));
    return {{0,0,w,toolbarHeight},{0,toolbarHeight,w,modeHeight},{0,top,left,bottom-top},
        {center,top,centerWidth,bottom-top-ph-(ph?5:0)},
        {w-right,top,right,bottom-top},
        {center,bottom-ph,centerWidth,ph},
        {0,trace,w,status-trace},{0,status,w,25}};
}
inline Rect chartRect(Rect work,View mode,bool offline){
    if(mode!=View::split)return work;
    int half=(work.w-5)/2;
    return offline?Rect{work.x,work.y,half,work.h}:Rect{work.x+half+5,work.y,work.w-half-5,work.h};
}
inline bool visible(View v,bool offline){return v==View::split||(offline?v==View::offline:v==View::online);}
}
