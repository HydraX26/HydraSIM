#pragma once
#include <windows.h>
namespace hydra::desktop {
// Numeric read-only query on the disposable offline chart. Coordinates are physical client pixels.
inline constexpr UINT queryPaintedPin=WM_APP+74;
inline WPARAM pinQuery(unsigned field,bool output,bool label){
    return MAKEWPARAM(field,(output?1:0)|(label?2:0));
}
}
