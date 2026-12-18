#pragma once
#include <algorithm>
#include <array>
#include <set>
#include <iterator>
#include <string>
#include <vector>
namespace hydra::ui {
// Workspaces are views of a single draft, not independent copies of the model.
enum class EditorPage { charts, manager, coupling, portal, hardware, none, distribution, messages, find, check, script };
class EditorWorkspace {
    std::vector<EditorPage> pages_{EditorPage::charts};
    EditorPage active_=EditorPage::charts;
public:
    const auto& pages() const noexcept {return pages_;}
    EditorPage active() const noexcept {return active_;}
    bool contains(EditorPage p) const {return std::find(pages_.begin(),pages_.end(),p)!=pages_.end();}
    void open(EditorPage p){if(p!=EditorPage::none&&!contains(p))pages_.push_back(p);active_=p;}
    void close(EditorPage p){auto it=std::find(pages_.begin(),pages_.end(),p);if(it==pages_.end())return;pages_.erase(it);
        if(active_==p)active_=contains(EditorPage::charts)?EditorPage::charts:pages_.empty()?EditorPage::none:pages_.back();}
    void closeAll(){pages_.clear();active_=EditorPage::none;}
    void reset(){pages_={EditorPage::charts};active_=EditorPage::charts;}
};
// Closed chart tabs are session UI state, never deletion of project charts.
class ChartTabSet {
    std::set<std::string> closed_;
public:
    void reset(){closed_.clear();}
    void retain(const std::vector<std::string>& names){for(auto i=closed_.begin();i!=closed_.end();)if(std::find(names.begin(),names.end(),*i)==names.end())i=closed_.erase(i);else ++i;}
    void open(const std::string& name){closed_.erase(name);}
    std::vector<std::string> visible(const std::vector<std::string>& names)const{std::vector<std::string> v;for(auto& n:names)if(!closed_.count(n))v.push_back(n);return v;}
    std::string close(const std::vector<std::string>& names,const std::string& active){auto v=visible(names);auto i=std::find(v.begin(),v.end(),active);if(v.size()<2||i==v.end())return active;auto next=std::next(i)==v.end()?std::prev(i):std::next(i);auto selected=*next;closed_.insert(active);return selected;}
};
// Same wrapping rule as the native toolbar. Prevent a second row overlapping navigation.
inline int toolbarHeight(int w,bool dev){
    const std::array<int,14> plant{66,66,66,66,86,102,66,66,66,66,47,47,47,47};
    const std::array<int,6> developer{80,80,80,80,80,92};
    int x=w>=1200?122:5,rows=1;
    auto place=[&](int size){if(x+size>w){x=5;++rows;}x+=size+3;};
    if(dev)for(int size:developer)place(size);else for(int size:plant)place(size);
    return rows*30+6;
}
}
