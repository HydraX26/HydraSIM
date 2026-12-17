#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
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
    IDWriteTextFormat* regular_{}, *bold_{}; ID2D1SolidColorBrush* brush_{};
    static void release(auto*& p){if(p){p->Release();p=nullptr;}}
    void discard(){release(brush_);release(target_);}
    bool ensure(){
        if(!factory_&&FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&factory_)))return false;
        if(!write_&&FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(&write_))))return false;
        if(!regular_&&FAILED(write_->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,12,L"en-us",&regular_)))return false;
        if(!bold_&&FAILED(write_->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,12,L"en-us",&bold_)))return false;
        if(!target_){auto p=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));if(FAILED(factory_->CreateDCRenderTarget(&p,&target_)))return false;}
        if(!brush_&&FAILED(target_->CreateSolidColorBrush(D2D1::ColorF(ink),&brush_)))return false;
        return true;
    }
    void color(unsigned c){brush_->SetColor(D2D1::ColorF(c));}
public:
    Chrome()=default; Chrome(const Chrome&)=delete; Chrome& operator=(const Chrome&)=delete;
    ~Chrome(){discard();release(regular_);release(bold_);release(write_);release(factory_);}
    bool begin(HDC dc,const RECT& rc,float dpi=96){if(rc.right<=rc.left||rc.bottom<=rc.top||!ensure())return false;if(FAILED(target_->BindDC(dc,&rc)))return false;target_->SetDpi(dpi,dpi);target_->BeginDraw();return true;}
    bool end(){auto hr=target_->EndDraw();if(FAILED(hr))discard();return SUCCEEDED(hr);}
    void fill(float x,float y,float w,float h,unsigned c){if(w<=0||h<=0)return;color(c);target_->FillRectangle(D2D1::RectF(x,y,x+w,y+h),brush_);}
    void border(float x,float y,float w,float h,unsigned c){if(w<=1||h<=1)return;color(c);target_->DrawRectangle(D2D1::RectF(x+.5f,y+.5f,x+w-.5f,y+h-.5f),brush_);}
    void line(float x,float y,float xx,float yy,unsigned c,float width=1){color(c);target_->DrawLine(D2D1::Point2F(x,y),D2D1::Point2F(xx,yy),brush_,width);}
    void ellipse(float x,float y,float w,float h,unsigned c){color(c);target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x+w/2,y+h/2),w/2,h/2),brush_);}
    ID2D1Factory* factory()const{return factory_;} ID2D1RenderTarget* target()const{return target_;} ID2D1SolidColorBrush* brush()const{return brush_;}
    void text(std::wstring_view s,float x,float y,float w,float h,unsigned c=ink,bool strong=false,bool center=false){if(w<=0||h<=0)return;color(c);auto f=strong?bold_:regular_;f->SetTextAlignment(center?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_LEADING);f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);target_->DrawText(s.data(),static_cast<UINT32>(s.size()),f,D2D1::RectF(x,y,x+w,y+h),brush_,D2D1_DRAW_TEXT_OPTIONS_CLIP);}
};
}
