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
}
