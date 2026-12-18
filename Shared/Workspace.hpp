#pragma once
#include "Model.hpp"
#include <algorithm>
#include <cmath>
#include <deque>
#include <optional>
#include <utility>
namespace hydra {
// Engineering-only history. Active and prepared native modules never reference it.
class EditHistory {
    std::deque<std::string> past_, future_;
    std::string current_;
    static constexpr size_t limit_=64;
public:
    void reset(std::string text){current_=std::move(text);past_.clear();future_.clear();}
    bool record(std::string text){if(text==current_)return false;past_.push_back(current_);if(past_.size()>limit_)past_.pop_front();current_=std::move(text);future_.clear();return true;}
    const std::string& current()const{return current_;}
    bool canUndo()const{return !past_.empty();} bool canRedo()const{return !future_.empty();}
    std::string undo(){if(canUndo()){future_.push_back(current_);current_=std::move(past_.back());past_.pop_back();}return current_;}
    std::string redo(){if(canRedo()){past_.push_back(current_);current_=std::move(future_.back());future_.pop_back();}return current_;}
};
struct Viewport {
    double zoom=1, x=12, y=12;
    void zoomAt(double px,double py,double factor){double next=std::clamp(zoom*factor,.15,4.0);x=px-(px-x)*next/zoom;y=py-(py-y)*next/zoom;zoom=next;}
    double worldX(double px)const{return (px-x)/zoom;} double worldY(double py)const{return (py-y)/zoom;}
};
// Remember zoom/pan separately for each editor. The first visit is fitted by the UI.
class ChartViewCache {
    std::map<std::string,Viewport> views_;
public:
    void remember(const std::string& chart,const Viewport& v){views_[chart]=v;}
    std::optional<Viewport> recall(const std::string& chart)const{auto it=views_.find(chart);return it==views_.end()?std::nullopt:std::optional<Viewport>(it->second);}
    void clear(){views_.clear();}
    void retain(const std::vector<std::string>& charts){std::erase_if(views_,[&](const auto& entry){return std::find(charts.begin(),charts.end(),entry.first)==charts.end();});}
};
inline double snapCoordinate(double value,bool enabled){return std::clamp(enabled?std::round(value/10)*10:value,-1e6,1e6);}
inline void addChart(Plant& p,const std::string& name){if(!validChartPath(name))throw Error("Invalid chart path (names separated by /, no quotes or #)");if(name=="Main"||std::find(p.charts.begin(),p.charts.end(),name)!=p.charts.end())throw Error("Chart already exists");auto next=p;next.charts.push_back(name);p=parsePlant(serialize(next));}
inline void removeChart(Plant& p,const std::string& name){if(name=="Main")throw Error("Main chart cannot be removed");if(std::any_of(p.objects.begin(),p.objects.end(),[&](auto& o){return o.chart==name;}))throw Error("Move or remove chart objects first");if(!std::erase(p.charts,name))throw Error("Chart not found");}
inline void moveToChart(Plant& p,const std::string& id,const std::string& chart){if(std::find(p.charts.begin(),p.charts.end(),chart)==p.charts.end())throw Error("Chart not found");auto it=std::find_if(p.objects.begin(),p.objects.end(),[&](auto& o){return o.id==id;});if(it==p.objects.end())throw Error("Object not found");it->chart=chart;}
}
