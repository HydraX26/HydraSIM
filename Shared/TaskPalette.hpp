#pragma once
#include <array>
#include <algorithm>
#include <string_view>
#include <string>
#include <cmath>
#include <optional>
namespace hydra::ui {
enum class Palette { components, controls, graphic };
struct PaletteItem {std::string_view type,label,category;Palette page;};
inline constexpr std::array<PaletteItem,16> paletteItems{{
 {"ControlBinaryDisplay","Binary display","Display",Palette::controls},
 {"ControlAnalogDisplay","Analog display","Display",Palette::controls},
 {"ControlDigitalDisplay","Digital display","Display",Palette::controls},
 {"ControlBarGraph","Bar graph display","Display",Palette::controls},
 {"ControlButton","Button (timed pulse)","Input",Palette::controls},
 {"ControlSwitch","Switch","Input",Palette::controls},
 {"ControlStepSwitch","Step switch","Input",Palette::controls},
 {"ControlDigitalInput","Digital input","Input",Palette::controls},
 {"ControlSlider","Slider","Input",Palette::controls},
 {"GraphicText","Text","Graphic elements",Palette::graphic},
 {"GraphicLine","Line","Graphic elements",Palette::graphic},
 {"GraphicRectangle","Rectangle","Graphic elements",Palette::graphic},
 {"GraphicEllipse","Ellipse","Graphic elements",Palette::graphic},
 {"GraphicPolyline","Polyline","Graphic elements",Palette::graphic},
 {"GraphicPolygon","Polygon","Graphic elements",Palette::graphic},
 {"GraphicArc","Ellipse arc","Graphic elements",Palette::graphic}
}};
inline const PaletteItem* paletteItem(std::string_view type){for(const auto& item:paletteItems)if(item.type==type)return &item;return nullptr;}
inline Palette paletteOf(std::string_view type){auto* item=paletteItem(type);return item?item->page:Palette::components;}
inline bool isGraphic(std::string_view type){return paletteOf(type)==Palette::graphic;}
// GraphicText shows its caption; any symbol text written as "$caption" shows the object's caption too (chart labels).
inline std::string graphicCaption(std::string_view type,const std::string& caption,const std::string& fallback){if(fallback=="$caption")return caption;return type=="GraphicText"&&!caption.empty()?caption:fallback;}
inline std::optional<double> directControlValue(std::string_view type,double current,double horizontal){
 if(!std::isfinite(current)||!std::isfinite(horizontal))return {};
 if(type=="ControlSwitch"||type=="ControlButton")return current==0?1.:0.;
 if(type=="ControlStepSwitch")return current>=3?0.:std::floor(std::max(0.,current))+1.;
 if(type=="ControlSlider")return std::round(100*std::clamp(horizontal,0.,1.));
 return {};
}
}
