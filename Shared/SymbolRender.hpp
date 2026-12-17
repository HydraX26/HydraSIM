#pragma once
// One Direct2D and one GDI renderer for symbol geometry and connector triangles, used by every view.
#include "VectorPath.hpp"
#include <windows.h>
#include <d2d1.h>
#include <vector>
namespace hydra::ui {
inline bool symbolGeometry(const VisualShape& s){return s.kind!="text"&&s.kind!="control";}
// Points of the shape inside a device rectangle, as cubic segments.
inline VectorPath devicePath(const VisualShape& s,float x,float y,float w,float h){
    VectorPath p;
    if(s.kind=="path"){p=parsePath(s.path);mapPath(p,[&](VisualPoint v){return VisualPoint{x+v.x*w/100,y+v.y*h/100};});}
    else if(s.kind=="ellipse")p=ellipsePath(x,y,w,h);
    else if(s.kind=="rect")p=rectanglePath(x,y,w,h);
    else{const bool up=s.kind=="lineup";p.nodes={corner(x,up?y+h:y),corner(x+w,up?y:y+h)};}
    return p;
}
inline void drawShape(ID2D1Factory* factory,ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush,const VisualShape& s,D2D1_RECT_F r,float scale=1){
    const bool line=s.kind=="line"||s.kind=="lineup";
    const auto path=devicePath(s,r.left,r.top,r.right-r.left,r.bottom-r.top);
    ID2D1PathGeometry* geometry=nullptr;ID2D1GeometrySink* sink=nullptr;
    if(FAILED(factory->CreatePathGeometry(&geometry)))return;
    if(SUCCEEDED(geometry->Open(&sink))){
        auto pt=[](VisualPoint v){return D2D1::Point2F(float(v.x),float(v.y));};
        sink->BeginFigure(pt(path.nodes[0].p),!line&&s.filled?D2D1_FIGURE_BEGIN_FILLED:D2D1_FIGURE_BEGIN_HOLLOW);
        const auto n=path.nodes.size();
        for(std::size_t i=0;i<(path.closed?n:n-1);++i){const auto& a=path.nodes[i];const auto& b=path.nodes[(i+1)%n];
            if(samePoint(a.out,a.p)&&samePoint(b.in,b.p))sink->AddLine(pt(b.p));else sink->AddBezier(D2D1::BezierSegment(pt(a.out),pt(b.in),pt(b.p)));}
        sink->EndFigure(path.closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
        if(SUCCEEDED(sink->Close())){
            if(!line&&s.filled){brush->SetColor(D2D1::ColorF(s.color));target->FillGeometry(geometry,brush);}
            const long stroke=s.stroke>=0?s.stroke:line?long(s.color):-1;
            if(stroke>=0){brush->SetColor(D2D1::ColorF(UINT32(stroke)));target->DrawGeometry(geometry,brush,float(s.strokeWidth)*scale);}
        }
        sink->Release();
    }
    geometry->Release();
}
inline COLORREF colorRef(unsigned c){return RGB((c>>16)&255,(c>>8)&255,c&255);}
inline void drawShapeGdi(HDC dc,const VisualShape& s,const RECT& r){
    const bool line=s.kind=="line"||s.kind=="lineup";
    const auto path=devicePath(s,float(r.left),float(r.top),float(r.right-r.left),float(r.bottom-r.top));
    const long stroke=s.stroke>=0?s.stroke:line?long(s.color):s.filled?long(s.color):-1;
    auto brush=!line&&s.filled?CreateSolidBrush(colorRef(s.color)):static_cast<HBRUSH>(GetStockObject(NULL_BRUSH));
    auto pen=stroke>=0?CreatePen(PS_SOLID,std::max(1,int(s.strokeWidth)),colorRef(unsigned(stroke))):static_cast<HPEN>(GetStockObject(NULL_PEN));
    auto ob=SelectObject(dc,brush),op=SelectObject(dc,pen);
    auto pt=[](VisualPoint v){return POINT{LONG(v.x),LONG(v.y)};};
    BeginPath(dc);auto first=pt(path.nodes[0].p);MoveToEx(dc,first.x,first.y,nullptr);const auto n=path.nodes.size();
    for(std::size_t i=0;i<(path.closed?n:n-1);++i){const auto& a=path.nodes[i];const auto& b=path.nodes[(i+1)%n];POINT v[]{pt(a.out),pt(b.in),pt(b.p)};PolyBezierTo(dc,v,3);}
    if(path.closed)CloseFigure(dc);
    EndPath(dc);StrokeAndFillPath(dc);
    SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(pen);DeleteObject(brush);
}
inline void drawPin(ID2D1Factory* factory,ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush,VisualPoint at,D2D1_RECT_F box,bool input,bool connected,unsigned color,float size){
    const auto t=pinTriangle(at,box.left,box.top,box.right-box.left,box.bottom-box.top,input,size);
    ID2D1PathGeometry* geometry=nullptr;ID2D1GeometrySink* sink=nullptr;
    if(FAILED(factory->CreatePathGeometry(&geometry)))return;
    if(SUCCEEDED(geometry->Open(&sink))){
        sink->BeginFigure(D2D1::Point2F(float(t[0].x),float(t[0].y)),D2D1_FIGURE_BEGIN_FILLED);
        for(int i=1;i<3;++i)sink->AddLine(D2D1::Point2F(float(t[i].x),float(t[i].y)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if(SUCCEEDED(sink->Close())){brush->SetColor(D2D1::ColorF(connected?color:0xFFFFFF));target->FillGeometry(geometry,brush);brush->SetColor(D2D1::ColorF(color));target->DrawGeometry(geometry,brush,1.4f);}
        sink->Release();
    }
    geometry->Release();
}
inline void drawPinGdi(HDC dc,VisualPoint at,const RECT& box,bool input,bool connected,unsigned color,float size){
    const auto t=pinTriangle(at,box.left,box.top,box.right-box.left,box.bottom-box.top,input,size);
    POINT v[3];for(int i=0;i<3;++i)v[i]={LONG(t[i].x+.5),LONG(t[i].y+.5)};
    auto brush=CreateSolidBrush(connected?colorRef(color):RGB(255,255,255));auto pen=CreatePen(PS_SOLID,1,colorRef(color));
    auto ob=SelectObject(dc,brush),op=SelectObject(dc,pen);Polygon(dc,v,3);SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(pen);DeleteObject(brush);
}
}
