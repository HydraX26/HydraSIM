#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <cmath>
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <algorithm>
#include <string_view>
namespace hydra::ui {
inline constexpr unsigned shell=0xE9EFF1, panel=0xFAFCFC, edge=0xB7C3CD, ink=0x233746, muted=0x526778, offline=0x356B91, online=0x99551A, accent=0x087E8B;
// One target per surface renderer. Direct2D resources are recreated after device loss.
class Chrome {
    ID2D1Factory* factory_{}; ID2D1DCRenderTarget* target_{}; IDWriteFactory* write_{};
    IDWriteTextFormat* regular_{}, *bold_{}, *title_{}, *brand_{}; ID2D1SolidColorBrush* brush_{};
    static void release(auto*& p){if(p){p->Release();p=nullptr;}}
    void discard(){release(brush_);release(target_);}
    bool ensure(){
        if(!factory_&&FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&factory_)))return false;
        if(!write_&&FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(&write_))))return false;
        // Tahoma throughout, as in the SIMIT workstation; titles and the product name are larger and bold.
        if(!regular_&&FAILED(write_->CreateTextFormat(L"Tahoma",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,11.5f,L"en-us",&regular_)))return false;
        if(!title_&&FAILED(write_->CreateTextFormat(L"Tahoma",nullptr,DWRITE_FONT_WEIGHT_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,14.f,L"en-us",&title_)))return false;
        if(!brand_&&FAILED(write_->CreateTextFormat(L"Tahoma",nullptr,DWRITE_FONT_WEIGHT_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,20.f,L"en-us",&brand_)))return false;
        if(!bold_&&FAILED(write_->CreateTextFormat(L"Tahoma",nullptr,DWRITE_FONT_WEIGHT_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,11.5f,L"en-us",&bold_)))return false;
        if(!target_){auto p=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));if(FAILED(factory_->CreateDCRenderTarget(&p,&target_)))return false;}
        if(!brush_&&FAILED(target_->CreateSolidColorBrush(D2D1::ColorF(ink),&brush_)))return false;
        return true;
    }
    void color(unsigned c){brush_->SetColor(D2D1::ColorF(c));}
public:
    Chrome()=default; Chrome(const Chrome&)=delete; Chrome& operator=(const Chrome&)=delete;
    ~Chrome(){discard();release(regular_);release(bold_);release(title_);release(brand_);release(write_);release(factory_);}
    bool begin(HDC dc,const RECT& rc,float dpi=96){if(rc.right<=rc.left||rc.bottom<=rc.top||!ensure())return false;if(FAILED(target_->BindDC(dc,&rc)))return false;target_->SetDpi(dpi,dpi);target_->BeginDraw();return true;}
    bool end(){auto hr=target_->EndDraw();if(FAILED(hr))discard();return SUCCEEDED(hr);}
    void fill(float x,float y,float w,float h,unsigned c){if(w<=0||h<=0)return;color(c);target_->FillRectangle(D2D1::RectF(x,y,x+w,y+h),brush_);}
    void border(float x,float y,float w,float h,unsigned c){if(w<=1||h<=1)return;color(c);target_->DrawRectangle(D2D1::RectF(x+.5f,y+.5f,x+w-.5f,y+h-.5f),brush_);}
    void line(float x,float y,float xx,float yy,unsigned c,float width=1){color(c);target_->DrawLine(D2D1::Point2F(x,y),D2D1::Point2F(xx,yy),brush_,width);}
    void ellipse(float x,float y,float w,float h,unsigned c){color(c);target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x+w/2,y+h/2),w/2,h/2),brush_);}
    // Filled circle segment from 12 o'clock clockwise over share (0..1) of the full circle.
    void pie(float x,float y,float d,double share,unsigned c){share=share<0?0:share>1?1:share;if(share<=0)return;if(share>=.999){ellipse(x,y,d,d,c);return;}
        ID2D1PathGeometry* g=nullptr;if(FAILED(factory_->CreatePathGeometry(&g)))return;ID2D1GeometrySink* k=nullptr;const float r=d/2,cx=x+r,cy=y+r;const double a=share*6.283185307179586;
        if(SUCCEEDED(g->Open(&k))){k->BeginFigure(D2D1::Point2F(cx,cy),D2D1_FIGURE_BEGIN_FILLED);k->AddLine(D2D1::Point2F(cx,cy-r));
            k->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx+r*float(std::sin(a)),cy-r*float(std::cos(a))),D2D1::SizeF(r,r),0,D2D1_SWEEP_DIRECTION_CLOCKWISE,share>.5?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL));
            k->EndFigure(D2D1_FIGURE_END_CLOSED);k->Close();k->Release();color(c);target_->FillGeometry(g,brush_);}g->Release();}
    ID2D1Factory* factory()const{return factory_;} ID2D1RenderTarget* target()const{return target_;} ID2D1SolidColorBrush* brush()const{return brush_;}
    enum class Font { regular, bold, title, brand };
    void styled(std::wstring_view s,float x,float y,float w,float h,unsigned c,Font f,bool center=false,bool right=false){if(w<=0||h<=0)return;color(c);auto fmt=f==Font::brand?brand_:f==Font::title?title_:f==Font::bold?bold_:regular_;fmt->SetTextAlignment(center?DWRITE_TEXT_ALIGNMENT_CENTER:right?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING);fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};fmt->SetTrimming(&trim,nullptr);target_->DrawText(s.data(),UINT32(s.size()),fmt,D2D1::RectF(x,y,x+w,y+h),brush_);}
    // Text along a vertical tab: up reads bottom to top (left edge), otherwise top to bottom (right edge).
    void vertical(std::wstring_view s,float x,float y,float w,float h,unsigned c,bool up,bool strong=false){if(w<=0||h<=0)return;D2D1_MATRIX_3X2_F old;target_->GetTransform(&old);const float cx=x+w/2,cy=y+h/2;target_->SetTransform(D2D1::Matrix3x2F::Rotation(up?-90.f:90.f,D2D1::Point2F(cx,cy))*old);styled(s,cx-h/2,cy-w/2,h,w,c,strong?Font::bold:Font::regular,true);target_->SetTransform(old);}
    void triangle(float x,float y,float size,int direction,unsigned c){ // 0 right, 1 down, 2 left, 3 up
        ID2D1PathGeometry* g=nullptr;if(FAILED(factory_->CreatePathGeometry(&g)))return;ID2D1GeometrySink* k=nullptr;if(SUCCEEDED(g->Open(&k))){D2D1_POINT_2F p[3];const float s=size;
            if(direction==0)p[0]={x,y},p[1]={x+s*.8f,y+s/2},p[2]={x,y+s};else if(direction==1)p[0]={x,y},p[1]={x+s,y},p[2]={x+s/2,y+s*.8f};else if(direction==2)p[0]={x+s*.8f,y},p[1]={x,y+s/2},p[2]={x+s*.8f,y+s};else p[0]={x,y+s*.8f},p[1]={x+s,y+s*.8f},p[2]={x+s/2,y};
            k->BeginFigure(p[0],D2D1_FIGURE_BEGIN_FILLED);k->AddLines(p+1,2);k->EndFigure(D2D1_FIGURE_END_CLOSED);k->Close();k->Release();color(c);target_->FillGeometry(g,brush_);}g->Release();}
    void text(std::wstring_view s,float x,float y,float w,float h,unsigned c=ink,bool strong=false,bool center=false){if(w<=0||h<=0)return;color(c);auto f=strong?bold_:regular_;f->SetTextAlignment(center?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_LEADING);f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);target_->DrawText(s.data(),static_cast<UINT32>(s.size()),f,D2D1::RectF(x,y,x+w,y+h),brush_,D2D1_DRAW_TEXT_OPTIONS_CLIP);}
};
}
