#pragma once
#include "NativeChrome.hpp"
#include "CommandIds.hpp"

namespace hydra::ui {
// Symbols use the same local 16-unit coordinate space on both toolbars.
inline bool commandIcon(Chrome& c,int id,float x,float y,unsigned color) {
    auto line=[&](float a,float b,float d,float e){c.line(x+a,y+b,x+d,y+e,color,1.5f);};
    auto box=[&](float a,float b,float w,float h){c.border(x+a,y+b,w,h,color);};
    switch(id){
    case NEW:box(3,1,10,14);line(6,7,10,7);line(8,5,8,9);break;
    case TAGCSVIMPORT:case OPEN:line(1,12,1,4);line(1,4,6,4);line(6,4,8,6);line(8,6,14,6);line(14,6,15,8);line(15,8,13,13);line(13,13,1,13);line(1,13,4,8);line(4,8,15,8);break;
    case TAGCSVEXPORT:case SAVE:box(1,1,14,14);box(4,2,7,4);box(4,9,8,5);break;
    case REFRESH:line(2,8,4,4);line(4,4,9,2);line(9,2,13,5);line(13,1,13,6);line(13,6,8,6);line(14,9,12,13);line(12,13,7,15);line(7,15,2,12);break;
    case COMPILE:line(5,3,1,8);line(1,8,5,13);line(11,3,15,8);line(15,8,11,13);line(9,3,7,13);break;
    case LOAD:case PUBLISH:{bool up=id==PUBLISH;float tip=up?2.f:10.f,arm=6.f;line(8,up?10.f:1.f,8,tip);line(4,arm,8,tip);line(8,tip,12,arm);line(2,10,2,14);line(2,14,14,14);line(14,14,14,10);break;}
    case START:case STEP:line(3,2,12,8);line(12,8,3,14);line(3,14,3,2);if(id==STEP)line(14,2,14,14);break;
    case PAUSE:c.fill(x+3,y+2,3,12,color);c.fill(x+10,y+2,3,12,color);break;
    case RESET:line(2,7,5,3);line(5,3,10,3);line(10,3,14,7);line(14,7,13,12);line(13,12,8,14);line(8,14,4,12);line(2,2,2,7);line(2,7,7,7);break;
    case TAGADD:case CHARTADD:line(3,8,13,8);line(8,3,8,13);break;
    case TAGDELETE:box(4,5,8,9);line(2,4,14,4);line(6,2,10,2);break;
    case TAGEDIT:line(3,13,12,4);line(5,14,14,5);line(3,13,3,15);line(3,15,5,14);break;
    case PROJECTMANAGER:case TAGCONFIG:box(2,2,12,12);line(4,5,12,5);line(4,8,12,8);line(4,11,12,11);break;
    case PROJECTCHECK:case TAGAPPLY:line(2,8,6,12);line(6,12,14,3);break;
    case TAGSTART:case COUPLINGEDITOR:box(2,2,12,9);line(8,11,8,15);line(4,15,12,15);break;
    case PLCSTOP:c.fill(x+3,y+3,10,10,color);break;
    default:return false;
    }
    return true;
}

// Coloured toolbar and menu glyphs in the SIMIT style; anything else falls back to the outline set.
inline bool simitIcon(Chrome& c,int id,float x,float y,bool off){
    auto col=[&](unsigned v){return off?0xA9B3BC:v;};
    auto fill=[&](float a,float b,float w,float h,unsigned v){c.fill(x+a,y+b,w,h,col(v));};
    auto edge=[&](float a,float b,float w,float h,unsigned v){c.border(x+a,y+b,w,h,col(v));};
    auto line=[&](float a,float b,float d,float e,unsigned v,float w=1.5f){c.line(x+a,y+b,x+d,y+e,col(v),w);};
    auto star=[&](float a,float b){line(a,b-2.5f,a,b+2.5f,0xF2B632,1.6f);line(a-2.5f,b,a+2.5f,b,0xF2B632,1.6f);line(a-1.8f,b-1.8f,a+1.8f,b+1.8f,0xF2B632,1.2f);line(a-1.8f,b+1.8f,a+1.8f,b-1.8f,0xF2B632,1.2f);};
    switch(id){
    case NEW:case PORTALNEW:fill(2,5,10,9,0x4F8FC0);fill(2,5,10,2,0x9CC6E4);edge(2,5,10,9,0x24557D);star(12.5f,3.5f);break;
    case OPEN:case PORTALOPEN:case TAGCSVIMPORT:case HWIMPORT:fill(1,4,6,2,0xD9A22E);fill(1,6,14,8,0xF2C04A);edge(1,6,14,8,0xA97A1C);break;
    case SAVECURRENT:case SAVE:case TAGCSVEXPORT:fill(2,2,12,12,0x2F6DB5);fill(4,2,8,4,0xFFFFFF);fill(4,9,8,5,0x1A3F6B);break;
    case CUTCMD:line(4,1,11,11,0x4A5866);line(12,1,5,11,0x4A5866);edge(2,10,4,4,0xB13A3A);edge(9,10,4,4,0xB13A3A);break;
    case COPYCMD:fill(1,1,9,11,0xFFFFFF);edge(1,1,9,11,0x5B6B79);fill(6,5,9,10,0xFFFFFF);edge(6,5,9,10,0x5B6B79);break;
    case PASTECMD:fill(2,2,11,13,0xA0743A);fill(5,1,5,3,0x5B6B79);fill(6,5,9,10,0xFFFFFF);edge(6,5,9,10,0x5B6B79);break;
    case START:case SIMSTART:case PORTALPROJECT:{ID2D1PathGeometry* g=nullptr;c.factory()->CreatePathGeometry(&g);if(g){ID2D1GeometrySink* k=nullptr;g->Open(&k);k->BeginFigure(D2D1::Point2F(x+3,y+1),D2D1_FIGURE_BEGIN_FILLED);D2D1_POINT_2F p[2]={D2D1::Point2F(x+14,y+8),D2D1::Point2F(x+3,y+15)};k->AddLines(p,2);k->EndFigure(D2D1_FIGURE_END_CLOSED);k->Close();k->Release();c.brush()->SetColor(D2D1::ColorF(col(0x1D6FA3)));c.target()->FillGeometry(g,c.brush());g->Release();}break;}
    case SIMINIT:fill(1,2,2,12,0x1D6FA3);line(4,8,9,3,0x1D6FA3,2);line(4,8,9,13,0x1D6FA3,2);line(9,8,14,3,0x1D6FA3,2);line(9,8,14,13,0x1D6FA3,2);break;
    case PAUSE:fill(3,2,3,12,0x1D6FA3);fill(10,2,3,12,0x1D6FA3);break;
    case STEP:case MULTISTEP:line(2,2,10,8,0x1D6FA3,2);line(10,8,2,14,0x1D6FA3,2);fill(12,2,2,12,0x1D6FA3);if(id==MULTISTEP)fill(8,2,2,12,0x1D6FA3);break;
    case SIMEXIT:case PLCSTOP:fill(3,3,10,10,0x4A6175);break;
    case SNAPCAPTURE:case SNAPSHOTS:fill(1,4,14,10,0x6E7E89);fill(5,2,6,3,0x6E7E89);c.ellipse(x+5,y+6,6,6,col(0xDCE4EA));c.ellipse(x+6.5f,y+7.5f,3,3,col(0x3B4B58));break;
    case REFRESH:case LIBREFRESH:line(3,9,4,4,0x2D89B9);line(4,4,9,2,0x2D89B9);line(9,2,13,5,0x2D89B9);line(13,1,13,6,0x2D89B9);line(13,6,8,6,0x2D89B9);line(13,8,12,12,0x2D89B9);line(12,12,7,14,0x2D89B9);line(7,14,3,11,0x2D89B9);line(3,15,3,10,0x2D89B9);line(3,10,8,10,0x2D89B9);break;
    case UNDO:line(3,6,12,6,0x2D89B9,2);line(12,6,14,9,0x2D89B9,2);line(14,9,12,12,0x2D89B9,2);line(3,6,6,3,0x2D89B9,2);line(3,6,6,9,0x2D89B9,2);break;
    case REDO:line(13,6,4,6,0x2D89B9,2);line(4,6,2,9,0x2D89B9,2);line(2,9,4,12,0x2D89B9,2);line(13,6,10,3,0x2D89B9,2);line(13,6,10,9,0x2D89B9,2);break;
    case GRIDTOGGLE:for(int i=0;i<4;++i)for(int j=0;j<4;++j)fill(2.f+i*4,2.f+j*4,1.5f,1.5f,0x3B5A73);break;
    case ZOOMIN:case ZOOMOUT:c.border(x+1,y+1,10,10,col(0x2B4A63));line(10,10,15,15,0x2B4A63,2.5f);line(3.5f,6,8.5f,6,0x2B4A63);if(id==ZOOMIN)line(6,3.5f,6,8.5f,0x2B4A63);break;
    case FITVIEW:case ZOOMRESET:line(1,5,1,1,0x2B4A63);line(1,1,5,1,0x2B4A63);line(11,1,15,1,0x2B4A63);line(15,1,15,5,0x2B4A63);line(15,11,15,15,0x2B4A63);line(15,15,11,15,0x2B4A63);line(5,15,1,15,0x2B4A63);line(1,15,1,11,0x2B4A63);break;
    case PRINTCHART:fill(4,1,8,5,0xFFFFFF);edge(4,1,8,5,0x5B6B79);fill(1,6,14,6,0x6E7E89);fill(4,10,8,5,0xFFFFFF);edge(4,10,8,5,0x5B6B79);break;
    case ROWDELETE:case TAGDELETE:case HWREMOVE:line(3,3,13,13,0x2D89B9,2.2f);line(13,3,3,13,0x2D89B9,2.2f);break;
    case ROWUP:line(3,2,13,2,0x2D89B9,2);line(8,14,8,5,0x2D89B9,2);line(4,9,8,5,0x2D89B9,2);line(8,5,12,9,0x2D89B9,2);break;
    case ROWDOWN:line(3,14,13,14,0x2D89B9,2);line(8,2,8,11,0x2D89B9,2);line(4,7,8,11,0x2D89B9,2);line(8,11,12,7,0x2D89B9,2);break;
    case FINDPAGE:case SOURCEFIND:case FINDRUN:fill(1,4,6,9,0x1E4F7A);fill(9,4,6,9,0x1E4F7A);fill(6,6,4,3,0x1E4F7A);fill(2,2,4,3,0x1E4F7A);fill(10,2,4,3,0x1E4F7A);break;
    case CHARTADD:case TAGADD:case TEMPLATENEW:case LISTNEW:fill(3,2,9,13,0xFFFFFF);edge(3,2,9,13,0x5B6B79);star(12.5f,3.5f);break;
    case PLANTWIRE:line(1,13,6,13,0x1E4F7A,2);line(6,13,6,3,0x1E4F7A,2);line(6,3,15,3,0x1E4F7A,2);c.ellipse(x,y+11.5f,3,3,col(0x2CA24A));c.ellipse(x+13,y+1.5f,3,3,col(0xD13A3A));break;
    case HWADDTAG:fill(2,2,12,12,0xFFFFFF);edge(2,2,12,12,0x5B6B79);line(5,8,11,8,0x2CA24A,2);line(8,5,8,11,0x2CA24A,2);break;
    case HWCONNECT:case TAGSTART:line(1,8,6,8,0x1E4F7A,2);fill(6,4,4,8,0x1E4F7A);line(10,6,15,6,0x1E4F7A,1.5f);line(10,10,15,10,0x1E4F7A,1.5f);break;
    case HWDISCONNECT:line(1,8,5,8,0x6E7E89,2);fill(5,4,3,8,0x6E7E89);fill(10,4,3,8,0x6E7E89);line(13,8,15,8,0x6E7E89,2);break;
    default:return false;
    }
    return true;
}
}
