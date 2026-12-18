#pragma once
// HydraDEV symbol designer: tools on the left, a square grid in chart units, and on the right a
// layer tree and the properties of whatever is selected. Every finished gesture or field edit is
// committed to the component definition text, so Save, Publish and Raw always match the canvas.
#include "NativeChrome.hpp"
#include "WindowScale.hpp"
#include "SymbolRender.hpp"
#include "PinWiring.hpp"
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <cwchar>
#include <functional>
#include <set>
#include <string>
#include <vector>
namespace hydra::ui {
class SymbolEditor {
public:
    std::function<void(const Definition&)> commit;   // throws when the definition is rejected
    std::function<std::optional<Definition>(int)> properties; // bindings and captions dialog
    std::function<long(HWND,long)> askColour; // returns RRGGBB, or -1 when cancelled
    // Tools as named on the CTE Graphic card.
    void chooseTool(const std::string& name){setTool(name=="Text"?Tool::text:name=="Line"?Tool::line:name=="Rectangle"?Tool::rect:name=="Ellipsis"?Tool::ellipse:name=="Polyline"?Tool::polyline:name=="Polygon"?Tool::shape:name=="Ellipse arc"?Tool::arc:Tool::pen);}
    std::function<void(const std::string&)> report;
    std::function<void(const std::string&)> note; // information, not a failure

    void sync(const Definition* definition,const std::string& view){
        if(dragging_!=Drag::none||editor_)return;
        if(view!=view_){view_=view;clearSelection();pen_={};panX_=panY_=0;zoom_=1;}
        if(!definition){doc_={};have_=false;return;}
        if(definition->name!=doc_.name){undo_.clear();redo_.clear();clearSelection();pen_={};panX_=panY_=0;zoom_=1;layerScroll_=propScroll_=0;previewIn_=previewOut_=-1;}
        // Text edited outside the canvas (Raw page, dialogs) makes the canvas history stale.
        else if(serializeDefinition(*definition)!=serializeDefinition(doc_)){undo_.clear();redo_.clear();node_=-1;}
        doc_=*definition;have_=true;prune();
    }

    void paint(HWND h,HDC dc,Chrome& c){
        window_=h;RECT client{};GetClientRect(h,&client);if(!c.begin(dc,client,dpi(h)))return;
        const RECT r=bounds(h);width_px_=float(r.right);height_px_=float(r.bottom);
        c.fill(0,0,width_px_,height_px_,shell);
        buttons_.clear();hits_.clear();
        if(!have_){c.text(L"Define component properties before designing its symbol.",12,8,width_px_-24,32,muted);c.end();return;}
        layout();
        paintCanvas(c);
        paintTopBar(c);paintTools(c);paintLayers(c);paintProperties(c);
        c.fill(0,height_px_-22,width_px_,22,panel);c.text(hover_.empty()?hint():hover_,8,height_px_-21,width_px_-16,20,muted);
        c.end();
    }

    LRESULT message(HWND h,UINT m,WPARAM w,LPARAM l){
        window_=h;
        if(m==WM_GETDLGCODE)return DLGC_WANTALLKEYS;
        if(m==WM_ERASEBKGND)return 1;
        if(!have_)return DefWindowProcW(h,m,w,l);
        POINT pt=logical(h,POINT{GET_X_LPARAM(l),GET_Y_LPARAM(l)});
        const bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0,alt=(GetKeyState(VK_MENU)&0x8000)!=0;
        switch(m){
        case WM_LBUTTONDOWN:finishEdit(true);SetFocus(h);down(h,pt,shift,alt);break;
        case WM_LBUTTONDBLCLK:doubleClick(pt);break;
        case WM_MOUSEMOVE:{
            if(dragging_==Drag::pan&&GetCapture()==h){panX_+=float(pt.x-last_.x);panY_+=float(pt.y-last_.y);last_=pt;break;}
            if(have_)mouse_=art(pt,true);
            if(dragging_!=Drag::none&&GetCapture()==h){move(pt,shift,alt);break;}
            const auto before=hover_;hover_.clear();for(const auto& b:buttons_)if(inside(b.r,pt))hover_=b.tip;
            if(before==hover_&&pen_.nodes.empty())return 0;break;}
        case WM_LBUTTONUP:if(dragging_!=Drag::none&&dragging_!=Drag::pan){up(pt);if(GetCapture()==h)ReleaseCapture();}break;
        case WM_MBUTTONDOWN:finishEdit(true);dragging_=Drag::pan;last_=pt;SetCapture(h);break;
        case WM_MBUTTONUP:if(dragging_==Drag::pan){dragging_=Drag::none;ReleaseCapture();}break;
        case WM_CAPTURECHANGED:if(reinterpret_cast<HWND>(l)!=h)dragging_=Drag::none;break;
        case WM_MOUSEWHEEL:{
            POINT screen{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&screen);pt=logical(h,screen);const int notches=GET_WHEEL_DELTA_WPARAM(w)>0?1:-1;
            finishEdit(true);
            if(inside(layerRect_,pt))layerScroll_=std::max(0,layerScroll_-notches*2);
            else if(inside(propRect_,pt))propScroll_=std::max(0,propScroll_-notches*2);
            else zoomAt(pt,notches>0?1.2f:1/1.2f);
            break;}
        case WM_KEYDOWN:key(w,shift);break;
        default:return DefWindowProcW(h,m,w,l);
        }
        InvalidateRect(h,nullptr,FALSE);return 0;
    }

private:
    enum class Tool{select,nodes,pen,polyline,shape,pencil,line,arc,rect,rounded,ellipse,polygon,star,text,connector};
    enum class Drag{none,move,resize,rotate,marquee,node,handleIn,handleOut,segment,create,pencil,pen,pinMove,railStart,railEnd,layer,pan};
    struct Button{D2D1_RECT_F r;std::function<void()> click;std::wstring tip;};
    struct Hit{D2D1_RECT_F r;int shape;std::string group;bool eye;};
    struct Pin{std::string name;bool input,signal;VisualPoint at;};
    struct Row{std::wstring label,value;std::function<void(const std::string&)> set;std::vector<std::pair<std::wstring,std::function<void()>>> buttons;bool heading=false;};

    static constexpr unsigned palette_[9]{0x233746,0x607B91,0xD9E7EC,0xFFFFFF,0x156F82,0x16A34A,0xF59E0B,0xDC2626,0x2563EB};
    static constexpr int toolCount=15;
    int segment_=-1;double segmentT_=0;bool smoothDrag_=false,mirrorDrag_=false;double otherLength_=0;
    static constexpr float toolWidth=40,topHeight=62,statusHeight=22,rowHeight=22;

    Definition doc_,draft_;bool have_=false;std::string view_="basic",pin_;
    Tool tool_=Tool::select;Drag dragging_=Drag::none;
    std::set<int> selection_;int node_=-1,grip_=-1,sides_=6,layerDrag_=-1,dropAt_=-1;
    std::string layerDragGroup_;
    VisualShape ghost_,original_;std::vector<VisualShape> clipboard_;bool snap_=true;
    VectorPath pen_;std::vector<VisualPoint> stroke_;
    VisualPoint start_{},mouse_{};POINT last_{},pressed_{};
    bool filled_=true;unsigned fill_=0xD9E7EC;long line_=0x233746;double lineWidth_=1.5;
    float zoom_=1,panX_=0,panY_=0,width_px_=800,height_px_=600;int layerScroll_=0,propScroll_=0,previewIn_=-1,previewOut_=-1;
    D2D1_RECT_F art_{},canvas_{},layerRect_{},propRect_{};
    std::vector<Button> buttons_;std::vector<Hit> hits_;std::vector<Definition> undo_,redo_;
    std::wstring hover_;HWND window_{},editor_{};std::function<void(const std::string&)> editDone_;

    // ---------- small helpers ----------
    static std::wstring wideText(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);std::wstring w(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),n);return w;}
    static std::string narrow(const std::wstring& s){if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);std::string out(n,'\0');WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),n,nullptr,nullptr);return out;}
    static std::wstring number(double v){wchar_t b[32];std::swprintf(b,32,L"%.6g",std::round(v*100)/100);return b;}
    static double parsed(const std::string& s){std::size_t n=0;double v=0;try{v=std::stod(s,&n);}catch(const std::exception&){throw Error("Enter a number");}if(n!=s.size()||!std::isfinite(v))throw Error("Enter a number");return v;}
    static std::wstring hex(long color){if(color<0)return L"none";wchar_t b[8];std::swprintf(b,8,L"%06lX",color);return b;}
    static long parsedColor(const std::string& s){if(s=="none"||s.empty())return -1;std::size_t n=0;unsigned long v=0;try{v=std::stoul(s,&n,16);}catch(const std::exception&){}if(n!=s.size()||v>0xFFFFFF)throw Error("Colour is RRGGBB or none");return long(v);}
    static bool inside(const D2D1_RECT_F& r,POINT p){return p.x>=r.left&&p.x<r.right&&p.y>=r.top&&p.y<r.bottom;}
    double boxW()const{return doc_.width>0?doc_.width:100;}
    double boxH()const{
        double w=100,h=65;if(componentSize(doc_,countIn(),countOut(),w,h))return h;return 65;
    }
    int countIn()const{return previewIn_>=0?std::clamp(previewIn_,int(doc_.in.min),int(doc_.in.max)):int(doc_.in.def);}
    int countOut()const{return previewOut_>=0?std::clamp(previewOut_,int(doc_.out.min),int(doc_.out.max)):int(doc_.out.def);}
    bool square()const{return view_=="basic";}
    // Size of the drawing box in chart units for the current view.
    double unitsW()const{return view_=="link"?52:view_=="window"?360:boxW();}
    double unitsH()const{return view_=="link"?24:view_=="window"?240:boxH();}

    void layout(){
        const float side=std::clamp(width_px_*.3f,210.f,280.f);
        canvas_=D2D1::RectF(toolWidth,topHeight,width_px_-side,height_px_-statusHeight);
        const float split=topHeight+(height_px_-statusHeight-topHeight)*.36f;
        layerRect_=D2D1::RectF(width_px_-side,topHeight,width_px_,split);
        propRect_=D2D1::RectF(width_px_-side,split,width_px_,height_px_-statusHeight);
        const float w=float(unitsW())*zoom_,h=float(unitsH())*zoom_;
        const float cx=(canvas_.left+canvas_.right)/2+panX_,cy=(canvas_.top+canvas_.bottom)/2+panY_;
        art_=D2D1::RectF(std::floor(cx-w/2),std::floor(cy-h/2),std::floor(cx-w/2)+w,std::floor(cy-h/2)+h);
    }
    VisualPoint screen(VisualPoint p)const{return {art_.left+p.x*(art_.right-art_.left)/100,art_.top+p.y*(art_.bottom-art_.top)/100};}
    VisualPoint units(VisualPoint p)const{return {p.x*unitsW()/100,p.y*unitsH()/100};}
    VisualPoint percent(VisualPoint u)const{return {u.x*100/unitsW(),u.y*100/unitsH()};}
    // Snapping is in chart units, so the grid stays square whatever the box proportions are.
    double snapX(double v)const{return roundUnit(snap_?std::round(v*unitsW()/100/2.5)*2.5*100/unitsW():v);}
    double snapY(double v)const{return roundUnit(snap_?std::round(v*unitsH()/100/2.5)*2.5*100/unitsH():v);}
    VisualPoint art(POINT p,bool grid)const{
        VisualPoint v{(p.x-art_.left)*100.0/std::max(1.f,art_.right-art_.left),(p.y-art_.top)*100.0/std::max(1.f,art_.bottom-art_.top)};
        if(grid)return {snapX(v.x),snapY(v.y)};return {roundUnit(v.x),roundUnit(v.y)};
    }
    void zoomAt(POINT at,float factor){
        const float next=std::clamp(zoom_*factor,.25f,12.f),k=next/zoom_;const float cx=(canvas_.left+canvas_.right)/2,cy=(canvas_.top+canvas_.bottom)/2;
        panX_=float(at.x)-cx-(float(at.x)-cx-panX_)*k;panY_=float(at.y)-cy-(float(at.y)-cy-panY_)*k;zoom_=next;
    }
    void zoomTo(float next){zoom_=std::clamp(next,.25f,12.f);panX_=panY_=0;}
    // Zoom presets as in the CTE zoom list.
    void zoomStep(bool in){static const float steps[]={.25f,.5f,.75f,1,1.5f,2,3,4,6,8,12};if(in){for(float s:steps)if(s>zoom_+.001f){zoomTo(s);return;}}else{for(int i=10;i>=0;--i)if(steps[i]<zoom_-.001f){zoomTo(steps[i]);return;}}}
    void zoomFit(){zoomTo(float(std::min((canvas_.right-canvas_.left-90)/unitsW(),(canvas_.bottom-canvas_.top-60)/unitsH())));}
    bool nearPoint(VisualPoint a,POINT p,double radius=7)const{auto s=screen(a);return std::hypot(s.x-p.x,s.y-p.y)<=radius;}

    // ---------- selection ----------
    void clearSelection(){selection_.clear();node_=-1;pin_.clear();}
    void prune(){for(auto it=selection_.begin();it!=selection_.end();)if(*it>=int(doc_.visuals.size())||doc_.visuals[*it].view!=view_)it=selection_.erase(it);else ++it;}
    int single()const{return selection_.size()==1?*selection_.begin():-1;}
    void select(int i,bool toggle,bool wholeGroup=true){
        std::set<int> add;if(i>=0){add.insert(i);const auto& g=doc_.visuals[i].group;if(wholeGroup&&!g.empty())for(int k=0;k<int(doc_.visuals.size());++k)if(doc_.visuals[k].view==view_&&doc_.visuals[k].group==g)add.insert(k);}
        if(!toggle)selection_=add;else if(i>=0){if(selection_.count(i))for(int k:add)selection_.erase(k);else selection_.insert(add.begin(),add.end());}
        node_=-1;propScroll_=0;
    }
    // The unrotated box around the selection, in artboard percent.
    bool selectionBox(const Definition& d,double& l,double& t,double& r,double& b)const{
        l=t=1e9;r=b=-1e9;for(int i:selection_){if(i>=int(d.visuals.size()))continue;const auto& s=d.visuals[i];l=std::min(l,s.x);t=std::min(t,s.y);r=std::max(r,s.x+s.w);b=std::max(b,s.y+s.h);}return r>=l;
    }
    VisualPoint turned(VisualPoint p,VisualPoint about,double degrees)const{ // rotate in chart units
        const double a=degrees*3.14159265358979323846/180,cs=std::cos(a),sn=std::sin(a);const auto u=units(p),c=units(about);
        return percent({c.x+(u.x-c.x)*cs-(u.y-c.y)*sn,c.y+(u.x-c.x)*sn+(u.y-c.y)*cs});
    }
    static VisualPoint centre(const VisualShape& s){return {s.x+s.w/2,s.y+s.h/2};}
    VisualPoint grip(const VisualShape& s,int i)const{static constexpr double gx[8]{0,.5,1,1,1,.5,0,0},gy[8]{0,0,0,.5,1,1,1,.5};return turned({s.x+s.w*gx[i],s.y+s.h*gy[i]},centre(s),s.rotation);}
    VisualPoint rotateGrip(const Definition& d)const{
        if(single()>=0){const auto& s=d.visuals[single()];auto p=turned({s.x+s.w/2,s.y-22*100/(unitsH()*zoom_)},centre(s),s.rotation);return p;}
        double l,t,r,b;selectionBox(d,l,t,r,b);return {(l+r)/2,t-22*100/(unitsH()*zoom_)};
    }

    // ---------- painting ----------
    static std::wstring layerName(const VisualShape& s){
        if(!s.name.empty())return wideText(s.name);
        if(s.kind=="text"||s.kind=="control")return wideText((s.kind=="text"?"Text ":"Control ")+s.caption);
        if(s.kind=="path")return L"Path";if(s.kind=="rect")return s.radius[0]||s.radius[1]||s.radius[2]||s.radius[3]?L"Rounded rectangle":L"Rectangle";
        if(s.kind=="ellipse")return L"Ellipse";if(s.kind=="polygon")return s.inner<1?L"Star":L"Polygon";return L"Line";
    }
    void drawItem(Chrome& c,const VisualShape& s){
        if(s.hidden)return;
        const auto r=D2D1::RectF(float(s.x*unitsW()/100),float(s.y*unitsH()/100),float((s.x+s.w)*unitsW()/100),float((s.y+s.h)*unitsH()/100));
        if(symbolGeometry(s)){drawShape(c.factory(),c.target(),c.brush(),s,r,1);return;}
        if(s.kind=="control"){c.fill(r.left,r.top,r.right-r.left,r.bottom-r.top,0xE6EFF6);c.border(r.left,r.top,r.right-r.left,r.bottom-r.top,edge);}
        c.text(wideText(s.caption),r.left,r.top,r.right-r.left,r.bottom-r.top,s.color,false,true);
    }
    void handle(Chrome& c,VisualPoint at,unsigned color,bool solid=false){const float x=float(at.x),y=float(at.y);c.fill(x-3.5f,y-3.5f,7,7,color);if(!solid)c.fill(x-2,y-2,4,4,0xFFFFFF);}
    void paintCanvas(Chrome& c){
        c.target()->PushAxisAlignedClip(canvas_,D2D1_ANTIALIAS_MODE_ALIASED);
        c.fill(canvas_.left,canvas_.top,canvas_.right-canvas_.left,canvas_.bottom-canvas_.top,0xFFFFFF);
        // Square grid: 5 chart units (doubled until the cells are readable), heavier every fourth line.
        float cell=5*zoom_;while(cell<7)cell*=2;
        for(int i=int(std::ceil((canvas_.left-art_.left)/cell));art_.left+i*cell<canvas_.right;++i)c.line(art_.left+i*cell,canvas_.top,art_.left+i*cell,canvas_.bottom,i%4?0xF1F4F6:0xDFE6EA);
        for(int i=int(std::ceil((canvas_.top-art_.top)/cell));art_.top+i*cell<canvas_.bottom;++i)c.line(canvas_.left,art_.top+i*cell,canvas_.right,art_.top+i*cell,i%4?0xF1F4F6:0xDFE6EA);
        c.border(art_.left-1,art_.top-1,art_.right-art_.left+2,art_.bottom-art_.top+2,0x9AAAB6);
        const Definition& d=dragging_==Drag::none||dragging_==Drag::layer||dragging_==Drag::marquee?doc_:draft_;
        // Draw in chart units and scale, so text, strokes and pins look exactly as on a chart.
        D2D1_MATRIX_3X2_F old;c.target()->GetTransform(&old);
        c.target()->SetTransform(D2D1::Matrix3x2F::Scale(zoom_,zoom_)*D2D1::Matrix3x2F::Translation(art_.left,art_.top)*old);
        for(const auto& s:d.visuals)if(s.view==view_)drawItem(c,s);
        if(dragging_==Drag::create||dragging_==Drag::pencil)drawItem(c,ghost_);
        c.target()->SetTransform(old);
        // Connector triangles stay a readable size at any zoom, as they do on a chart.
        if(view_=="basic")for(const auto& p:pins(d))drawPin(c.factory(),c.target(),c.brush(),screen(p.at),art_,p.input,p.name==pin_,p.name==pin_?0xE78A20:0x167B9D,9.f*std::clamp(zoom_,1.f,1.8f));
        if(view_=="basic"){
            for(const auto& p:pins(d)){const auto at=screen(p.at);const auto name=p.signal?p.name.substr(p.name.find('.')+1):p.name;
                if(p.name==pin_)c.text(wideText(name),float(at.x)+(p.at.x>50?14.f:-58.f),float(at.y)-9,42,18,tool_==Tool::connector?accent:muted,false,true);}
            if(tool_==Tool::connector)for(const auto& a:d.anchors)if(isRail(a.port)){const auto from=screen({a.x,a.y}),to=screen({a.endX<0?a.x:a.endX,a.endY});
                c.line(float(from.x),float(from.y),float(to.x),float(to.y),0xE78A20,2);handle(c,from,0xE78A20);handle(c,to,0xE78A20,true);}
        }
        drawSelection(c,d);
        if(dragging_==Drag::marquee){const auto a=screen(start_),b=screen(mouse_);c.border(float(std::min(a.x,b.x)),float(std::min(a.y,b.y)),float(std::abs(b.x-a.x))+1,float(std::abs(b.y-a.y))+1,accent);}
        if(!pen_.nodes.empty()&&tool_==Tool::shape&&pen_.nodes.size()>1){VisualPoint last=screen(pen_.nodes.back().p);for(int k=1;k<=16;++k){auto q=screen(cubicPoint(pen_.nodes.back(),pen_.nodes.front(),k/16.0));c.line(float(last.x),float(last.y),float(q.x),float(q.y),muted);last=q;}}
        if(!pen_.nodes.empty()){
            for(std::size_t i=1;i<pen_.nodes.size();++i){VisualPoint last=screen(pen_.nodes[i-1].p);for(int k=1;k<=16;++k){auto q=screen(cubicPoint(pen_.nodes[i-1],pen_.nodes[i],k/16.0));c.line(float(last.x),float(last.y),float(q.x),float(q.y),accent,1.4f);last=q;}}
            auto from=screen(pen_.nodes.back().p),to=screen(mouse_);c.line(float(from.x),float(from.y),float(to.x),float(to.y),edge);
            for(const auto& n:pen_.nodes)handle(c,screen(n.p),accent);
        }
        c.text(number(unitsW())+L" x "+number(unitsH())+L" units   "+number(zoom_*100)+L"%",canvas_.left+8,canvas_.bottom-20,220,18,muted);
        c.target()->PopAxisAlignedClip();
    }
    void drawSelection(Chrome& c,const Definition& d){
        if(selection_.empty()||*selection_.rbegin()>=int(d.visuals.size()))return;
        const int one=single();
        if(tool_==Tool::nodes&&one>=0&&d.visuals[one].kind=="path"){
            const auto p=toArtboard(d.visuals[one]);
            for(int i=0;i<int(p.nodes.size());++i){const auto& n=p.nodes[i];const auto at=screen(n.p);
                if(i==node_)for(auto v:{n.in,n.out})if(!samePoint(v,n.p)){auto q=screen(v);c.line(float(at.x),float(at.y),float(q.x),float(q.y),accent);c.ellipse(float(q.x)-3,float(q.y)-3,6,6,accent);}
                handle(c,at,accent,i==node_);}
            return;
        }
        auto outline=[&](VisualPoint a,VisualPoint b,VisualPoint e,VisualPoint f){VisualPoint v[4]{screen(a),screen(b),screen(e),screen(f)};for(int i=0;i<4;++i)c.line(float(v[i].x),float(v[i].y),float(v[(i+1)%4].x),float(v[(i+1)%4].y),accent);};
        for(int i:selection_){const auto& s=d.visuals[i];outline(grip(s,0),grip(s,2),grip(s,4),grip(s,6));}
        if(tool_!=Tool::select)return;
        if(one>=0)for(int i=0;i<8;++i)handle(c,screen(grip(d.visuals[one],i)),accent);
        else{double l=1e9,t=1e9,r=-1e9,b=-1e9;for(int i:selection_)for(int k:{0,2,4,6}){const auto p=grip(d.visuals[i],k);l=std::min(l,p.x);r=std::max(r,p.x);t=std::min(t,p.y);b=std::max(b,p.y);}outline({l,t},{r,t},{r,b},{l,b});}
        const auto g=screen(rotateGrip(d));c.ellipse(float(g.x)-5,float(g.y)-5,10,10,accent);c.ellipse(float(g.x)-2,float(g.y)-2,4,4,0xFFFFFF);
    }

    // ---------- connectors ----------
    static bool isRail(const std::string& p){return p=="I*"||p=="O*"||p=="input.*"||p=="output.*";}
    bool hasPhysical()const{return doc_.kind=="tank"||doc_.kind=="junction"||doc_.kind=="branch"||doc_.kind=="boundary";}
    std::vector<Pin> pins(const Definition& d)const{
        std::vector<Pin> out;Object o;o.in=countIn();o.out=countOut();
        for(const auto& n:ports(o,d)){auto a=visualAnchor(d,n,o.in,o.out);
            if(!a){const bool right=n=="B"||n[0]=='O';const bool indexed=n.size()>1;const int i=indexed?std::stoi(n.substr(1)):1,count=indexed?std::max(1,right?o.out:o.in):1;a=VisualPoint{right?100.:0.,100.*i/(count+1)};}
            out.push_back({n,inletPort(n),false,*a});}
        for(const bool output:{false,true}){if(!chartSignalPin(d.name,output))continue;const auto& vars=output?d.outputs:d.inputs;
            const int shown=signalPinCount(d,output,o.in,o.out);int index=0;
            for(const auto& v:vars){if(!signalPinExists(d,v.name,output,o.in,o.out))continue;++index;if(output&&std::find(d.quiet.begin(),d.quiet.end(),v.name)!=d.quiet.end())continue;const auto name=std::string(output?"output.":"input.")+v.name;
                auto a=visualAnchor(d,name,o.in,o.out);out.push_back({name,!output,true,a?*a:VisualPoint{output?100.:0.,100.*index/double(shown+1)}});}}
        return out;
    }
    std::vector<std::string> railPorts(bool input)const{
        std::vector<std::string> out;
        if(hasPhysical()&&(input?doc_.in.max:doc_.out.max)>0)out.push_back(input?"I*":"O*");
        if(chartSignalPin(doc_.name,!input)&&!(input?doc_.inputs:doc_.outputs).empty())out.push_back(input?"input.*":"output.*");
        return out;
    }
    // side: 0 left, 1 right, 2 top, 3 bottom, -1 back to the automatic positions.
    void placeRail(bool input,int side){
        Definition next=doc_;
        for(const auto& rail:railPorts(input)){
            const bool signal=rail.size()>2;const std::string prefix=signal?rail.substr(0,rail.size()-1):rail.substr(0,1);
            std::erase_if(next.anchors,[&](const VisualAnchor& a){return a.port==rail||(a.port!=rail&&a.port.rfind(prefix,0)==0&&!isRail(a.port));});
            if(side<0)continue;
            VisualAnchor a{rail,0,10,90,-1};if(side==1)a.x=100;if(side==2)a={rail,10,0,0,90};if(side==3)a={rail,10,100,100,90};
            next.anchors.push_back(a);
        }
        apply(next);
    }

    // ---------- toolbar ----------
    void button(Chrome& c,D2D1_RECT_F r,const std::wstring& label,std::wstring tip,std::function<void()> click,bool active=false,long swatch=-2){
        const float w=r.right-r.left,h=r.bottom-r.top;
        c.fill(r.left,r.top,w,h,swatch>=0?unsigned(swatch):active?0xCDE5E8:0xFFFFFF);c.border(r.left,r.top,w,h,active?accent:edge);
        if(!label.empty())c.text(label,r.left,r.top,w,h,ink,false,true);
        buttons_.push_back({r,std::move(click),std::move(tip)});
    }
    static const char* toolIcon(int t){
        static constexpr const char* icons[toolCount]{
            "M 20 5 L 20 85 L 40 67 L 52 95 L 66 89 L 54 62 L 80 60 Z",
            "M 10 75 C 30 10 70 10 90 75 M 2 67 L 18 67 L 18 83 L 2 83 Z M 82 67 L 98 67 L 98 83 L 82 83 Z M 42 20 L 58 20 L 58 36 L 42 36 Z",
            "M 50 5 L 80 55 L 65 80 L 35 80 L 20 55 Z M 50 5 L 50 45 M 35 95 L 65 95",
            "M 5 85 L 30 30 L 55 70 L 95 15 M 2 82 L 8 82 L 8 88 L 2 88 Z M 27 27 L 33 27 L 33 33 L 27 33 Z M 52 67 L 58 67 L 58 73 L 52 73 Z M 92 12 L 98 12 L 98 18 L 92 18 Z",
            "M 10 80 L 20 20 C 45 5 70 35 90 25 L 75 88 Z M 17 17 L 23 17 L 23 23 L 17 23 Z M 87 22 L 93 22 L 93 28 L 87 28 Z M 72 85 L 78 85 L 78 91 L 72 91 Z",
            "M 10 90 L 20 62 L 72 10 L 90 28 L 38 80 Z M 60 22 L 78 40",
            "M 10 90 L 90 10",
            "M 8 85 C 8 40 30 15 50 15 C 70 15 92 40 92 85",
            "M 8 20 L 92 20 L 92 80 L 8 80 Z",
            "M 30 20 L 70 20 C 84 20 92 28 92 42 L 92 58 C 92 72 84 80 70 80 L 30 80 C 16 80 8 72 8 58 L 8 42 C 8 28 16 20 30 20 Z",
            "M 50 15 C 75 15 95 31 95 50 C 95 69 75 85 50 85 C 25 85 5 69 5 50 C 5 31 25 15 50 15 Z",
            "M 50 5 L 93 30 L 93 70 L 50 95 L 7 70 L 7 30 Z",
            "M 50 5 L 62 37 L 97 37 L 69 58 L 80 93 L 50 72 L 20 93 L 31 58 L 3 37 L 38 37 Z",
            "M 12 15 L 88 15 L 88 30 M 12 30 L 12 15 M 50 15 L 50 88 M 35 88 L 65 88",
            "M 5 50 L 35 50 M 35 25 L 75 50 L 35 75 Z M 75 50 L 95 50"};
        return icons[t];
    }
    void icon(Chrome& c,const char* path,D2D1_RECT_F r,unsigned color){
        // The path language has one outline per shape, so split at each move.
        const std::string all=path;std::size_t at=0;
        while(at<all.size()){auto next=all.find('M',at+1);if(next==std::string::npos)next=all.size();auto part=all.substr(at,next-at);while(!part.empty()&&part.back()==' ')part.pop_back();at=next;
            VisualShape s;s.kind="path";s.path=part;s.filled=false;s.stroke=long(color);s.strokeWidth=1.4;drawShape(c.factory(),c.target(),c.brush(),s,r,1);}
    }
    void paintTools(Chrome& c){
        static const wchar_t* tips[toolCount]{L"Select, move, resize and rotate (V)",L"Edit points and curves (A)",L"Pen / Bezier curve (P)",L"Polyline (Y)",L"Polygon: click points, drag for curves (O)",L"Pencil (N)",L"Line (L)",L"Ellipse arc (W)",L"Rectangle (M)",L"Rounded rectangle (U)",L"Ellipse (E)",L"Regular polygon (G)",L"Star (S)",L"Text (T)",L"Connectors (C)"};
        c.fill(0,topHeight,toolWidth,height_px_-statusHeight-topHeight,panel);
        const float step=std::min(34.f,(height_px_-statusHeight-topHeight-4)/toolCount);
        for(int i=0;i<toolCount;++i){const auto r=D2D1::RectF(4,topHeight+2+i*step,toolWidth-4,topHeight+i*step+step);
            button(c,r,L"",tips[i],[this,i]{setTool(Tool(i));},int(tool_)==i);
            icon(c,toolIcon(i),D2D1::RectF(r.left+7,r.top+(r.bottom-r.top-18)/2,r.right-7,r.top+(r.bottom-r.top+18)/2),ink);}
    }
    void paintTopBar(Chrome& c){
        c.fill(0,0,width_px_,topHeight,panel);
        float x=6,y=4;
        auto add=[&](const std::wstring& label,float w,const std::wstring& tip,std::function<void()> f,bool active=false,long swatch=-2){
            if(x+w>width_px_-4&&y<30){x=6;y+=29;}if(x+w>width_px_-4)return;button(c,D2D1::RectF(x,y,x+w,y+25),label,tip,std::move(f),active,swatch);x+=w+3;};
        auto gap=[&]{x+=8;};
        add(L"Undo",44,L"Undo (Ctrl+Z)",[this]{history(undo_,redo_);});add(L"Redo",44,L"Redo (Ctrl+Y)",[this]{history(redo_,undo_);});gap();
        add(L"Copy",44,L"Copy (Ctrl+C)",[this]{copy();});add(L"Paste",46,L"Paste (Ctrl+V)",[this]{paste();});add(L"Duplicate",66,L"Duplicate (Ctrl+D)",[this]{duplicateSelection();});add(L"Delete",48,L"Delete (Del)",[this]{eraseSelection();});gap();
        add(L"Group",46,L"Group the selection (Ctrl+G)",[this]{group(true);});add(L"Ungroup",60,L"Ungroup (Ctrl+Shift+G)",[this]{group(false);});gap();
        add(L"Turn 90\x00B0",62,L"Rotate 90 degrees (R). Drag the round handle for any angle.",[this]{rotateSelection(90);});add(L"Flip H",44,L"Flip horizontally",[this]{flip(true);});add(L"Flip V",44,L"Flip vertically",[this]{flip(false);});gap();
        add(L"Front",42,L"Bring to front (Ctrl+])",[this]{reorder(2);});add(L"Up",28,L"Forward one (])",[this]{reorder(1);});add(L"Down",42,L"Back one ([)",[this]{reorder(-1);});add(L"Back",38,L"Send to back (Ctrl+[)",[this]{reorder(-2);});gap();
        add(L"-",24,L"Zoom out (-)",[this]{zoomStep(false);});add(L"100%",42,L"Actual size on a chart (0)",[this]{zoomTo(1);},std::abs(zoom_-1)<.01f);add(L"+",24,L"Zoom in (+)",[this]{zoomStep(true);});add(L"Fit",30,L"Fill the window",[this]{zoomFit();});gap();
        add(L"Snap",44,L"Snap to 2.5 chart units",[this]{snap_=!snap_;},snap_);
        // Colour strip: click sets the fill, Shift+click the outline.
        gap();add(L"/",20,L"No fill. Shift+click: no outline",[this]{colour(-1);});
        for(int i=0;i<9;++i)add(L"",18,L"Fill colour. Shift+click: outline colour",[this,i]{colour(long(palette_[i]));},false,long(palette_[i]));
        add(L"...",24,L"Any colour. Shift+click: outline",[this]{chooseColour();});
    }

    // ---------- layer tree ----------
    std::vector<int> viewShapes()const{std::vector<int> v;for(int i=0;i<int(doc_.visuals.size());++i)if(doc_.visuals[i].view==view_)v.push_back(i);return v;}
    void paintLayers(Chrome& c){
        const auto r=layerRect_;const float w=r.right-r.left;
        c.fill(r.left,r.top,w,r.bottom-r.top,0xFFFFFF);c.fill(r.left,r.top,w,rowHeight,0x536879);c.text(L"Layers (top is in front)",r.left+8,r.top+2,w-16,18,0xFFFFFF,true);
        struct Entry{int shape;std::string group;bool child;};std::vector<Entry> list;std::string open;
        const auto shapes=viewShapes();
        for(auto it=shapes.rbegin();it!=shapes.rend();++it){const auto& g=doc_.visuals[*it].group;
            if(g!=open&&!g.empty())list.push_back({*it,g,false});open=g;list.push_back({*it,"",!g.empty()});}
        const int visible=std::max(1,int((r.bottom-r.top-rowHeight)/rowHeight));layerScroll_=std::clamp(layerScroll_,0,std::max(0,int(list.size())-visible));
        float y=r.top+rowHeight;
        for(int k=layerScroll_;k<int(list.size())&&y+rowHeight<=r.bottom+1;++k,y+=rowHeight){
            const auto& e=list[k];const auto& s=doc_.visuals[e.shape];const auto row=D2D1::RectF(r.left,y,r.right-8,y+rowHeight);
            const bool header_=!e.group.empty();
            bool chosen=!header_&&selection_.count(e.shape)>0;
            if(chosen)c.fill(row.left,row.top,w-8,rowHeight,0xCDE5E8);
            if(header_){c.line(r.left+9,y+8,r.left+13,y+13,ink,1.5f);c.line(r.left+13,y+13,r.left+17,y+8,ink,1.5f);c.text(wideText(e.group),r.left+24,y+2,w-30,18,ink,true);hits_.push_back({row,e.shape,e.group,false});continue;}
            const float indent=e.child?22.f:6.f;
            const auto eye=D2D1::RectF(r.left+indent,y+3,r.left+indent+22,y+19);
            c.ellipse(eye.left+6,eye.top+3,10,10,s.hidden?edge:accent);if(s.hidden)c.ellipse(eye.left+8,eye.top+5,6,6,0xFFFFFF);
            c.text(layerName(s),r.left+indent+26,y+2,w-indent-36,18,s.hidden?muted:ink);
            hits_.push_back({eye,e.shape,"",true});hits_.push_back({row,e.shape,"",false});
        }
        if(list.empty())c.text(L"Draw a shape to add a layer.",r.left+8,r.top+rowHeight+4,w-16,18,muted);
        if(int(list.size())>visible){const float track=r.bottom-r.top-rowHeight;c.fill(r.right-6,r.top+rowHeight+track*layerScroll_/list.size(),5,std::max(12.f,track*visible/list.size()),edge);}
        if(dragging_==Drag::layer&&dropAt_>=0)for(const auto& hit:hits_)if(!hit.eye&&hit.shape==dropAt_){c.fill(hit.r.left,hit.r.top-1,w-8,2,0xE78A20);break;}
    }

    // ---------- properties ----------
    void edit(const std::function<void(Definition&,VisualShape&)>& change){
        Definition next=doc_;for(int i:selection_)change(next,next.visuals[i]);apply(next);
    }
    void resize(Definition& d,int i,double x,double y,double w,double h){
        auto& s=d.visuals[i];if(w<0||h<0||x<0||y<0||x+w>100.001||y+h>100.001)throw Error("The shape must stay inside the component box; make the box bigger first");
        s.x=roundUnit(x);s.y=roundUnit(y);s.w=roundUnit(w);s.h=roundUnit(h);
    }
    std::vector<Row> rows(){
        std::vector<Row> out;
        auto heading=[&](std::wstring t){Row r;r.label=std::move(t);r.heading=true;out.push_back(std::move(r));};
        auto value=[&](std::wstring label,std::wstring v,std::function<void(const std::string&)> set){Row r;r.label=std::move(label);r.value=std::move(v);r.set=std::move(set);out.push_back(std::move(r));};
        auto choice=[&](std::wstring label,std::vector<std::pair<std::wstring,std::function<void()>>> b){Row r;r.label=std::move(label);r.buttons=std::move(b);out.push_back(std::move(r));};
        const int one=single();
        if(one>=0){
            const auto& s=doc_.visuals[one];heading(layerName(s));
            if(tool_==Tool::nodes&&s.kind=="path"){
                const auto p=toArtboard(s);
                if(node_>=0&&node_<int(p.nodes.size())){
                    auto setType=[this,one](int type){return [this,one,type]{auto p=toArtboard(doc_.visuals[one]);if(node_<0||node_>=int(p.nodes.size()))return;const int count=int(p.nodes.size());auto& n=p.nodes[node_];
                        if(type==0)n.in=n.out=n.p;
                        else{const auto a=p.nodes[(node_+count-1)%count].p,b=p.nodes[(node_+1)%count].p;double dx=(b.x-a.x)/6,dy=(b.y-a.y)/6;
                            if(type==1&&!samePoint(n.in,n.p)&&!samePoint(n.out,n.p)){const double li=std::hypot(n.in.x-n.p.x,n.in.y-n.p.y),lo=std::hypot(n.out.x-n.p.x,n.out.y-n.p.y),len=std::hypot(dx,dy);if(len>1e-9){n.in={roundUnit(n.p.x-dx/len*li),roundUnit(n.p.y-dy/len*li)};n.out={roundUnit(n.p.x+dx/len*lo),roundUnit(n.p.y+dy/len*lo)};}}
                            else{n.in={roundUnit(n.p.x-dx),roundUnit(n.p.y-dy)};n.out={roundUnit(n.p.x+dx),roundUnit(n.p.y+dy)};}
                            for(auto* v:{&n.in,&n.out})*v={std::clamp(v->x,0.0,100.0),std::clamp(v->y,0.0,100.0)};}
                        const int keep=node_;Definition next=doc_;fitShape(next.visuals[one],p);if(apply(next))node_=keep;};};
                    const auto& n=p.nodes[node_];const bool cornerPoint=samePoint(n.in,n.p)&&samePoint(n.out,n.p);
                    value(L"Point "+std::to_wstring(node_+1)+L" X",number(n.p.x*unitsW()/100),[this,one](const std::string& t){const double v=parsed(t)*100/unitsW();auto p=toArtboard(doc_.visuals[one]);if(node_<0||node_>=int(p.nodes.size()))return;auto& n=p.nodes[node_];const double d=std::clamp(v,0.0,100.0)-n.p.x;for(auto* q:{&n.p,&n.in,&n.out})q->x=std::clamp(q->x+d,0.0,100.0);const int keep=node_;Definition next=doc_;fitShape(next.visuals[one],p);if(apply(next))node_=keep;});
                    value(L"Point "+std::to_wstring(node_+1)+L" Y",number(n.p.y*unitsH()/100),[this,one](const std::string& t){const double v=parsed(t)*100/unitsH();auto p=toArtboard(doc_.visuals[one]);if(node_<0||node_>=int(p.nodes.size()))return;auto& n=p.nodes[node_];const double d=std::clamp(v,0.0,100.0)-n.p.y;for(auto* q:{&n.p,&n.in,&n.out})q->y=std::clamp(q->y+d,0.0,100.0);const int keep=node_;Definition next=doc_;fitShape(next.visuals[one],p);if(apply(next))node_=keep;});
                    choice(cornerPoint?L"Corner":L"Curve",{{L"Corner",setType(0)},{L"Smooth",setType(1)},{L"Symmetric",setType(2)}});
                }else heading(L"Click a point to change it; drag a segment to bend it");
                choice(p.closed?L"Closed path":L"Open path",{{p.closed?L"Open":L"Close",[this,one]{auto p=toArtboard(doc_.visuals[one]);if(!p.closed&&p.nodes.size()<3)return;p.closed=!p.closed;Definition next=doc_;auto& v=next.visuals[one];if(!p.closed)v.filled=false;fitShape(v,p);apply(next);}},
                    {L"Straighten all",[this,one]{auto p=toArtboard(doc_.visuals[one]);for(auto& n:p.nodes)n.in=n.out=n.p;Definition next=doc_;fitShape(next.visuals[one],p);apply(next);}}});
            }
            value(L"Name",wideText(s.name),[this](const std::string& t){edit([&](Definition&,VisualShape& v){v.name=t;});});
            auto geometry=[&](std::wstring label,double current,int field){value(std::move(label),number(current),[this,one,field](const std::string& t){
                const double n=parsed(t);Definition next=doc_;const auto& v=next.visuals[one];double x=v.x,y=v.y,w=v.w,h=v.h;
                if(field==0)x=n*100/unitsW();else if(field==1)y=n*100/unitsH();else if(field==2)w=n*100/unitsW();else h=n*100/unitsH();resize(next,one,x,y,w,h);apply(next);});};
            geometry(L"X",s.x*unitsW()/100,0);geometry(L"Y",s.y*unitsH()/100,1);geometry(L"Width",s.w*unitsW()/100,2);geometry(L"Height",s.h*unitsH()/100,3);
            if(symbolGeometry(s)){
                value(L"Rotation",number(s.rotation),[this](const std::string& t){const double n=std::fmod(parsed(t),360);edit([&](Definition&,VisualShape& v){v.rotation=n;});});
                value(L"Fill",s.filled?hex(long(s.color)):L"none",[this](const std::string& t){const long n=parsedColor(t);edit([&](Definition&,VisualShape& v){v.filled=n>=0;if(n>=0)v.color=unsigned(n);visible(v);});});
                value(L"Outline",hex(s.stroke),[this](const std::string& t){const long n=parsedColor(t);edit([&](Definition&,VisualShape& v){v.stroke=n;visible(v);});});
                value(L"Outline width",number(s.strokeWidth),[this](const std::string& t){const double n=parsed(t);if(n<.5||n>20)throw Error("Width is 0.5 to 20");edit([&](Definition&,VisualShape& v){v.strokeWidth=n;});});
                if(s.kind=="rect"){
                    heading(L"Corner roundness (0-50 %)");
                    value(L"All corners",s.radius[0]==s.radius[1]&&s.radius[1]==s.radius[2]&&s.radius[2]==s.radius[3]?number(s.radius[0]):L"mixed",[this](const std::string& t){const double n=parsed(t);if(n<0||n>50)throw Error("Roundness is 0 to 50");edit([&](Definition&,VisualShape& v){for(auto& k:v.radius)k=n;});});
                    static const wchar_t* corners[]{L"Top left",L"Top right",L"Bottom right",L"Bottom left"};
                    for(int k=0;k<4;++k)value(corners[k],number(s.radius[k]),[this,k](const std::string& t){const double n=parsed(t);if(n<0||n>50)throw Error("Roundness is 0 to 50");edit([&](Definition&,VisualShape& v){v.radius[k]=n;});});
                }
                if(s.kind=="polygon"){
                    value(L"Sides / points",number(s.sides),[this](const std::string& t){const int n=int(parsed(t));if(n<3||n>24)throw Error("3 to 24 sides");edit([&](Definition&,VisualShape& v){v.sides=n;});});
                    value(L"Star depth %",number((1-s.inner)*100),[this](const std::string& t){const double n=parsed(t);if(n<0||n>95)throw Error("0 (polygon) to 95");edit([&](Definition&,VisualShape& v){v.inner=1-n/100;});});
                }
            }else value(L"Text",wideText(s.caption),[this](const std::string& t){edit([&](Definition&,VisualShape& v){v.caption=t;});});
            if(properties)choice(L"Data",{{L"Bindings / colours...",[this,one]{const auto before=doc_;auto result=properties(one);if(result&&serializeDefinition(*result)!=serializeDefinition(before)){undo_.push_back(before);redo_.clear();doc_=*result;}}}});
            return out;
        }
        if(selection_.size()>1){
            heading(std::to_wstring(selection_.size())+L" shapes selected");
            choice(L"Align",{{L"Left",[this]{align(0);}},{L"Centre",[this]{align(1);}},{L"Right",[this]{align(2);}}});
            choice(L"",{{L"Top",[this]{align(3);}},{L"Middle",[this]{align(4);}},{L"Bottom",[this]{align(5);}}});
            choice(L"Group",{{L"Group",[this]{group(true);}},{L"Ungroup",[this]{group(false);}}});
            value(L"Fill",L"",[this](const std::string& t){const long n=parsedColor(t);edit([&](Definition&,VisualShape& v){v.filled=n>=0;if(n>=0)v.color=unsigned(n);visible(v);});});
            value(L"Outline",L"",[this](const std::string& t){const long n=parsedColor(t);edit([&](Definition&,VisualShape& v){v.stroke=n;visible(v);});});
            return out;
        }
        componentRows(out,heading,value,choice);return out;
    }
    template<class H,class V,class C> void componentRows(std::vector<Row>&,H heading,V value,C choice){
        heading(L"Component "+wideText(doc_.name));
        auto component=[this](const std::function<void(Definition&)>& f){Definition next=doc_;f(next);apply(next);};
        value(L"Width",number(boxW()),[this,component](const std::string& t){const double n=parsed(t);component([&](Definition& d){d.width=n;if(d.height<=0)d.height=65;});});
        value(doc_.pitch>0?L"Smallest height":L"Height",number(doc_.height>0?doc_.height:65),[this,component](const std::string& t){const double n=parsed(t);component([&](Definition& d){d.height=n;if(d.width<=0)d.width=100;});});
        value(L"Grow per connector",number(doc_.pitch),[this,component](const std::string& t){const double n=parsed(t);component([&](Definition& d){d.pitch=n;if(d.width<=0){d.width=100;d.height=65;}});});
        for(const bool input:{true,false}){
            const auto rails=railPorts(input);const bool signal=chartSignalPin(doc_.name,!input);const auto& group_=input?doc_.variadicIn:doc_.variadicOut;const auto& vars=input?doc_.inputs:doc_.outputs;
            const bool pipes=doc_.kind=="tank"||doc_.kind=="junction";const Dimension dim=input?doc_.in:doc_.out;
            if(!signal&&rails.empty()&&!pipes)continue;
            heading(input?L"Inputs":L"Outputs");
            if(pipes||!group_.empty()){
                static const wchar_t* names[]{L"fewest",L"new object",L"most"};
                for(int k=0;k<3;++k){const int current=int(k==0?dim.min:k==1?dim.def:dim.max);
                    value(std::wstring(pipes?L"Pipes, ":L"Count, ")+names[k],number(current),[this,input,k](const std::string& t){setDimension(input,k,int(parsed(t)));});}
                const int shown=input?countIn():countOut();
                choice(L"Preview "+std::to_wstring(shown),{{L"-",[this,input,shown]{(input?previewIn_:previewOut_)=std::max(0,shown-1);}},{L"+",[this,input,shown]{(input?previewIn_:previewOut_)=shown+1;}}});
            }
            if(doc_.kind=="signal"&&group_.empty())choice(L"Variable count",{{L"Turn on",[this,input]{makeVariable(input);}}});
            if(doc_.kind=="branch"&&!input&&group_.empty())choice(L"Sensor taps",{{L"Add",[this]{makeTaps();}}});
            if(!rails.empty()){
                choice(L"Put on a line",{{L"Left",[this,input]{placeRail(input,0);}},{L"Right",[this,input]{placeRail(input,1);}}});
                choice(L"",{{L"Top",[this,input]{placeRail(input,2);}},{L"Bottom",[this,input]{placeRail(input,3);}},{L"Auto",[this,input]{placeRail(input,-1);}}});
            }
            if(!signal)continue;
            auto typeRow=[&](const std::string& shown,const std::string& first){
                const auto it=std::find_if(vars.begin(),vars.end(),[&](const Var& v){return v.name==first;});if(it==vars.end())return;
                std::string current;for(const auto& t:it->accepts)current+=(current.empty()?"":"+")+t;if(current.empty())current=input?"any":"float";
                choice(wideText(shown)+(input?L" accepts":L" sends"),{{wideText(current),[this,input,first]{cycleType(input,first);}}});};
            if(!group_.empty()){
                value(L"Group name",wideText(group_),[this,input](const std::string& t){renameGroup(input,t);});
                typeRow(group_+"*",group_+"1");
            }
            for(const auto& v:vars){if(!group_.empty()&&numbered(v.name,group_))continue;const std::string name=v.name;
                value(L"Name",wideText(name),[this,input,name](const std::string& t){renameConnector(input,name,t);});
                typeRow(name,name);
                if(!input&&doc_.kind!="signal"){const bool quiet=std::find(doc_.quiet.begin(),doc_.quiet.end(),name)!=doc_.quiet.end();
                    choice(L"  pin on chart",{{quiet?L"optional":L"always",[this,name]{Definition next=doc_;if(!std::erase(next.quiet,name))next.quiet.push_back(name);apply(next);}}});}
                choice(L"",{{L"Remove "+wideText(name),[this,input,name]{removeConnector(input,name);}}});}
            choice(L"",{{input?L"Add input":L"Add output",[this,input]{addConnector(input);}}});
        }
        heading(L"Size follows");
        for(const bool high:{false,true}){const auto& b=high?doc_.bindHeight:doc_.bindWidth;
            choice(high?L"Height":L"Width",{{b.source.empty()?std::wstring(L"fixed"):wideText(b.source),[this,high]{cycleBinding(high);}}});
            if(b.source.empty())continue;
            value(L"  units per 1",number(b.scale),[this,high,component](const std::string& t){const double n=parsed(t);component([&](Definition& d){(high?d.bindHeight:d.bindWidth).scale=n;});});
            value(L"  plus",number(b.offset),[this,high,component](const std::string& t){const double n=parsed(t);component([&](Definition& d){(high?d.bindHeight:d.bindWidth).offset=n;});});}
    }
    void setDimension(bool input,int which,int n){
        Definition next=doc_;auto& dim=input?next.in:next.out;const auto& base=input?next.variadicIn:next.variadicOut;
        int lo=int(dim.min),def=int(dim.def),hi=int(dim.max);(which==0?lo:which==1?def:hi)=n;
        if(which==0){def=std::max(def,lo);hi=std::max(hi,def);}else if(which==1){lo=std::min(lo,def);hi=std::max(hi,def);}else{def=std::min(def,hi);lo=std::min(lo,def);}
        const int limit=base.empty()?64:32,least=base.empty()||doc_.kind=="branch"?0:1;if(lo<least||hi>limit||hi<1)throw Error("Counts must be "+std::to_string(least)+" to "+std::to_string(limit));
        dim.min=lo;dim.def=def;dim.max=hi;if(!base.empty())regroup(next,input,base,hi);apply(next);
    }
    static bool numbered(const std::string& name,const std::string& base){return name.size()>base.size()&&name.rfind(base,0)==0&&name.find_first_not_of("0123456789",base.size())==std::string::npos;}
    static void regroup(Definition& d,bool input,const std::string& base,int count){
        auto& vars=input?d.inputs:d.outputs;Var sample;sample.name=base+"1";for(const auto& v:vars)if(numbered(v.name,base)){sample=v;break;}
        std::erase_if(vars,[&](const Var& v){return numbered(v.name,base);});
        for(int i=1;i<=count;++i){auto v=sample;v.name=base+std::to_string(i);vars.push_back(v);}
    }
    void makeVariable(bool input){
        Definition next=doc_;const std::string base=input?"X":"Y";auto& vars=input?next.inputs:next.outputs;
        int have=0;for(const auto& v:vars)if(numbered(v.name,base))++have;
        (input?next.variadicIn:next.variadicOut)=base;auto& dim=input?next.in:next.out;dim.min=1;dim.def=std::clamp(have,1,8);dim.max=8;
        regroup(next,input,base,8);std::erase_if(next.anchors,[&](const VisualAnchor& a){return a.port.rfind(input?"input.":"output.",0)==0;});
        if(next.width<=0){next.width=100;next.height=65;}if(next.pitch<=0)next.pitch=14;
        if(apply(next)&&note)note("Variable "+base+" connectors added. In the behaviour code loop over ctx.pins and test pin.exists.");
    }
    // ---------- connectors ----------
    void makeTaps(){
        Definition next=doc_;if(std::any_of(next.outputs.begin(),next.outputs.end(),[](const Var& v){return numbered(v.name,"Tap");})){if(report)report("Outputs named Tap already exist.");return;}
        next.variadicOut="Tap";next.out={1,0,8};Var v;v.name="Tap1";v.accepts={"line"};next.outputs.push_back(v);regroup(next,false,"Tap",8);
        if(next.width<=0){next.width=140;next.height=30;}
        for(int i=1;i<=8;++i){VisualAnchor a;a.port="output.Tap"+std::to_string(i);const double spread[]{50,30,70,40,60,20,80,90};a.x=spread[i-1];a.y=18;a.endY=18;next.anchors.push_back(a);}
        apply(next);
    }
    static bool used(const Definition& d,const std::string& name){
        for(const auto* list:{&d.params,&d.states,&d.inputs,&d.outputs})for(const auto& v:*list)if(v.name==name)return true;
        return false;
    }
    // Moves anchors, bound shapes and flags from one connector name to another ("" removes them).
    static void retarget(Definition& d,bool input,const std::string& from,const std::string& to){
        const std::string side=input?"input.":"output.";
        if(to.empty())std::erase_if(d.anchors,[&](const VisualAnchor& a){return a.port==side+from;});
        else for(auto& a:d.anchors)if(a.port==side+from)a.port=side+to;
        for(auto& v:d.visuals)if(v.field==side+from){if(to.empty()){v.field="-";v.property="none";}else v.field=side+to;}
        if(!input){if(to.empty())std::erase(d.quiet,from);else std::replace(d.quiet.begin(),d.quiet.end(),from,to);}
    }
    void addConnector(bool input){
        Definition next=doc_;const std::string stem=input?"In":"Out";int n=1;while(used(next,stem+std::to_string(n)))++n;
        Var v;v.name=stem+std::to_string(n);(input?next.inputs:next.outputs).push_back(v);
        if(next.width<=0){next.width=100;next.height=65;}
        if(apply(next)&&note)note("Added "+v.name+". Read or set it in the behaviour code by that name.");
    }
    void renameConnector(bool input,const std::string& from,const std::string& to){
        if(to==from)return;Definition next=doc_;
        if(!validEngineeringIdentifier(to)||used(next,to))throw Error("Use an unused name made of letters, digits and _");
        for(auto& v:input?next.inputs:next.outputs)if(v.name==from)v.name=to;
        retarget(next,input,from,to);
        if(apply(next)&&note)note("Renamed "+from+" to "+to+". Update the behaviour code if it uses the old name.");
    }
    void renameGroup(bool input,const std::string& to){
        Definition next=doc_;auto& base=input?next.variadicIn:next.variadicOut;const std::string from=base;if(to==from)return;
        auto& vars=input?next.inputs:next.outputs;
        if(!validEngineeringIdentifier(to))throw Error("Use a name made of letters, digits and _");
        for(auto& v:vars)if(numbered(v.name,from)){const auto renamed=to+v.name.substr(from.size());if(used(doc_,renamed))throw Error(renamed+" already exists");retarget(next,input,v.name,renamed);v.name=renamed;}
        base=to;
        if(apply(next)&&note)note("Connector group renamed to "+to+".");
    }
    void removeConnector(bool input,const std::string& name){
        Definition next=doc_;std::erase_if(input?next.inputs:next.outputs,[&](const Var& v){return v.name==name;});
        retarget(next,input,name,{});
        if(apply(next)&&note)note("Removed "+name+". Undo brings it back.");
    }
    void cycleBinding(bool high){
        Definition next=doc_;auto& b=high?next.bindHeight:next.bindWidth;
        std::vector<std::string> sources{""};for(const auto& v:next.params)sources.push_back(v.name);sources.push_back("Inputs");sources.push_back("Outputs");
        const auto at=std::find(sources.begin(),sources.end(),b.source)-sources.begin();b.source=sources[std::size_t(at+1)%sources.size()];
        if(next.width<=0){next.width=100;next.height=65;}
        if(!b.source.empty()&&b.scale==0){b.scale=10;b.offset=high?next.height:next.width;
            for(const auto& v:next.params)if(v.name==b.source)b.offset-=b.scale*v.def;}
        apply(next);
    }
    void cycleType(bool input,const std::string& name){
        Definition next=doc_;auto& vars=input?next.inputs:next.outputs;const auto& base=input?next.variadicIn:next.variadicOut;
        std::vector<std::string> now;for(const auto& v:vars)if(v.name==name)now=v.accepts;
        std::vector<std::vector<std::string>> order{{},{"bool"},{"int32"}};
        if(input){order.push_back({"float"});order.push_back({"bool","int32"});order.push_back({"int32","float"});if(doc_.kind=="signal")order.push_back({"line"});}
        else if(doc_.kind!="signal")order.push_back({"line"});std::size_t at=0;for(std::size_t i=0;i<order.size();++i)if(order[i]==now)at=i;const auto& picked=order[(at+1)%order.size()];
        const bool grouped=!base.empty()&&numbered(name,base);for(auto& v:vars)if(v.name==name||(grouped&&numbered(v.name,base)))v.accepts=picked;
        apply(next);
    }
    void paintProperties(Chrome& c){
        const auto r=propRect_;const float w=r.right-r.left;
        c.fill(r.left,r.top,w,r.bottom-r.top,0xFFFFFF);c.fill(r.left,r.top,w,rowHeight,0x536879);c.text(L"Properties",r.left+8,r.top+2,w-16,18,0xFFFFFF,true);
        const auto list=rows();
        const int visibleRows=std::max(1,int((r.bottom-r.top-rowHeight)/(rowHeight+2)));propScroll_=std::clamp(propScroll_,0,std::max(0,int(list.size())-visibleRows));
        float y=r.top+rowHeight+2;const float split=r.left+w*.52f;
        for(int k=propScroll_;k<int(list.size())&&y+rowHeight<=r.bottom;++k,y+=rowHeight+2){
            const auto& row=list[k];
            if(row.heading){c.fill(r.left,y,w-8,rowHeight,panel);c.text(row.label,r.left+8,y+2,w-16,18,ink,true);continue;}
            const float from=row.buttons.size()>2?r.left+w*.3f:split;
            c.text(row.label,r.left+8,y+2,from-r.left-10,18,muted);
            if(!row.buttons.empty()){float x=from;const float each=(r.right-10-from)/row.buttons.size();
                for(const auto& b:row.buttons){button(c,D2D1::RectF(x,y+1,x+each-3,y+rowHeight-1),b.first,b.first,b.second);x+=each;}continue;}
            const auto box=D2D1::RectF(split,y+1,r.right-10,y+rowHeight-1);
            if(row.set){c.border(box.left,box.top,box.right-box.left,box.bottom-box.top,edge);const auto set=row.set;const auto text=row.value;
                buttons_.push_back({box,[this,box,text,set]{beginEdit(box,text,set);},L"Click to edit. Enter applies, Esc cancels."});}
            c.text(row.value,box.left+4,box.top+1,box.right-box.left-6,18,row.set?ink:muted);
        }
        if(int(list.size())>visibleRows){const float track=r.bottom-r.top-rowHeight;c.fill(r.right-6,r.top+rowHeight+track*propScroll_/list.size(),5,std::max(12.f,track*visibleRows/list.size()),edge);}
    }

    // ---------- in-place text field ----------
    static LRESULT CALLBACK editProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data){
        auto* self=reinterpret_cast<SymbolEditor*>(data);
        if(m==WM_GETDLGCODE)return DLGC_WANTALLKEYS;
        if(m==WM_KEYDOWN&&(w==VK_RETURN||w==VK_ESCAPE||w==VK_TAB)){self->finishEdit(w!=VK_ESCAPE);SetFocus(self->window_);return 0;}
        if(m==WM_CHAR&&(w==L'\r'||w==27||w==L'\t'))return 0;
        if(m==WM_KILLFOCUS){const auto result=DefSubclassProc(h,m,w,l);self->finishEdit(true);return result;}
        return DefSubclassProc(h,m,w,l);
    }
    void beginEdit(D2D1_RECT_F box,const std::wstring& text,std::function<void(const std::string&)> done){
        finishEdit(true);
        SetWindowLongPtrW(window_,GWL_STYLE,GetWindowLongPtrW(window_,GWL_STYLE)|WS_CLIPCHILDREN);
        editor_=CreateWindowExW(0,L"EDIT",text.c_str(),WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL,pixels(window_,int(box.left)),pixels(window_,int(box.top)),pixels(window_,int(box.right-box.left)),pixels(window_,int(box.bottom-box.top)),window_,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!editor_)return;editDone_=std::move(done);
        SendMessageW(editor_,WM_SETFONT,reinterpret_cast<WPARAM>(scaledFont(window_)),TRUE);SetWindowSubclass(editor_,editProc,1,reinterpret_cast<DWORD_PTR>(this));
        SetFocus(editor_);SendMessageW(editor_,EM_SETSEL,0,-1);
    }
    void finishEdit(bool keep){
        if(!editor_)return;const HWND h=editor_;editor_=nullptr;
        std::wstring text(std::size_t(GetWindowTextLengthW(h))+1,L'\0');text.resize(std::size_t(GetWindowTextW(h,text.data(),int(text.size()))));
        auto done=std::move(editDone_);RemoveWindowSubclass(h,editProc,1);DestroyWindow(h);
        if(keep&&done)try{done(narrow(text));}catch(const std::exception& e){if(report)report(e.what());MessageBeep(MB_ICONWARNING);hover_=wideText(e.what());}
        InvalidateRect(window_,nullptr,FALSE);
    }

    std::wstring hint()const{
        switch(tool_){
        case Tool::select:return L"Drag to move (Shift+click adds to the selection, drag empty space for a box). Handles resize, round handle rotates.";
        case Tool::nodes:return L"Drag points, handles or a segment (bends it). Alt: move one handle only. Double-click a point: corner/smooth; on an edge: add point. Delete removes.";
        case Tool::pen:return L"Click for corners, drag for curves. Click the first point to close, Enter to finish open, Backspace steps back.";
        case Tool::polyline:return L"Click to add straight points (Shift: 45 degree steps). Double-click or Enter finishes, click the first point to close, Backspace steps back.";
        case Tool::shape:return L"Click for corners, drag for a curve at that point. Double-click or Enter closes the shape, Backspace steps back. Edit later with the point tool (A).";
        case Tool::arc:return L"Drag a box: the arc is the upper half of the ellipse in it. Shift makes it circular. Edit the ends with the point tool (A).";
        case Tool::connector:return view_=="basic"?L"Drag a triangle to move one connector, or the ends of an orange line to move a whole side. Delete resets.":L"Connectors are placed on the Basic symbol.";
        default:return L"Drag on the grid. Shift constrains. Wheel zooms, middle button pans.";
        }
    }

    // ---------- changes ----------
    bool apply(const Definition& next){
        const auto before=doc_;
        try{validateVisuals(next);parseDefinition(serializeDefinition(next));if(commit)commit(next);}catch(const std::exception& e){if(report)report(e.what());hover_=wideText(e.what());return false;}
        undo_.push_back(before);if(undo_.size()>100)undo_.erase(undo_.begin());redo_.clear();doc_=next;hover_.clear();prune();return true;
    }
    void history(std::vector<Definition>& from,std::vector<Definition>& to){
        if(from.empty())return;const auto next=from.back();
        try{if(commit)commit(next);}catch(const std::exception& e){if(report)report(e.what());return;}
        from.pop_back();to.push_back(doc_);doc_=next;clearSelection();
    }
    VisualShape styled(const char* kind="path")const{VisualShape s;s.view=view_;s.kind=kind;s.color=fill_;s.filled=filled_;s.stroke=line_;s.strokeWidth=lineWidth_;return s;}
    static void visible(VisualShape& s){if(!s.filled&&s.stroke<0)s.stroke=0x233746;}
    void add(VisualShape s){Definition next=doc_;next.visuals.push_back(std::move(s));if(apply(next))selection_={int(doc_.visuals.size())-1};}
    void setTool(Tool t){if((tool_==Tool::pen||tool_==Tool::polyline||tool_==Tool::shape)&&t!=tool_)finishPen(false);tool_=t;node_=-1;pin_.clear();}
    static VisualPoint angleStep(VisualPoint from,VisualPoint to){const double dx=to.x-from.x,dy=to.y-from.y,len=std::hypot(dx,dy);if(len<1e-9)return to;const double a=std::round(std::atan2(dy,dx)/(3.14159265358979/4))*(3.14159265358979/4);
        return {roundUnit(std::clamp(from.x+len*std::cos(a),0.0,100.0)),roundUnit(std::clamp(from.y+len*std::sin(a),0.0,100.0))};}
    void colour(long color){
        const bool outline=(GetKeyState(VK_SHIFT)&0x8000)!=0;
        if(outline)line_=color;else{filled_=color>=0;if(color>=0)fill_=unsigned(color);}
        if(selection_.empty())return;
        edit([&](Definition&,VisualShape& s){const bool line=s.kind=="line"||s.kind=="lineup";
            if(!symbolGeometry(s)){if(color>=0)s.color=unsigned(color);return;}
            if(outline||line){s.stroke=color;if(line&&color>=0)s.color=unsigned(color);}else{s.filled=color>=0;if(color>=0)s.color=unsigned(color);}visible(s);});
    }
    void chooseColour(){
        const bool outline=(GetKeyState(VK_SHIFT)&0x8000)!=0;
        if(!askColour)return;
        const long color=askColour(GetAncestor(window_,GA_ROOT),outline?long(line_):long(fill_));if(color<0)return;
        if(outline)line_=color;else{fill_=unsigned(color);filled_=true;}
        if(!selection_.empty())edit([&](Definition&,VisualShape& s){if(outline)s.stroke=color;else{s.color=unsigned(color);s.filled=true;}});
    }
    void copy(){clipboard_.clear();for(int i:selection_)clipboard_.push_back(doc_.visuals[i]);}
    void insertCopies(const std::vector<VisualShape>& shapes){
        if(shapes.empty())return;Definition next=doc_;std::set<int> added;
        std::vector<std::pair<std::string,std::string>> renamed;
        double dx=snapX(5*100/unitsW()),dy=snapY(5*100/unitsH());for(const auto& s:shapes){if(s.x+s.w+dx>100)dx=0;if(s.y+s.h+dy>100)dy=0;}
        for(auto s:shapes){if(s.kind=="control"&&view_!="window")continue;s.view=view_;s.x+=dx;s.y+=dy;
            if(!s.group.empty()){auto it=std::find_if(renamed.begin(),renamed.end(),[&](const auto& p){return p.first==s.group;});if(it==renamed.end()){renamed.push_back({s.group,freeGroup(next)});it=renamed.end()-1;}s.group=it->second;}
            next.visuals.push_back(s);added.insert(int(next.visuals.size())-1);}
        if(apply(next))selection_=added;
    }
    void paste(){insertCopies(clipboard_);}
    void duplicateSelection(){std::vector<VisualShape> s;for(int i:selection_)s.push_back(doc_.visuals[i]);insertCopies(s);}
    void eraseSelection(){
        if(selection_.empty())return;Definition next=doc_;for(auto it=selection_.rbegin();it!=selection_.rend();++it)next.visuals.erase(next.visuals.begin()+*it);
        if(apply(next))clearSelection();
    }
    static std::string freeGroup(const Definition& d){for(int n=1;;++n){const auto name="Group "+std::to_string(n);if(std::none_of(d.visuals.begin(),d.visuals.end(),[&](const VisualShape& s){return s.group==name;}))return name;}}
    // Moves the chosen shapes so that they sit together at position "at" of the remaining list.
    bool gather(Definition& next,const std::set<int>& chosen,int at,const std::string* group){
        std::vector<VisualShape> moved,rest;std::set<int> now;int insert=0;
        for(int i=0;i<int(next.visuals.size());++i){if(chosen.count(i))moved.push_back(next.visuals[i]);else{rest.push_back(next.visuals[i]);if(i<at)++insert;}}
        if(group)for(auto& s:moved)s.group=*group;
        for(int i=0;i<int(moved.size());++i)now.insert(insert+i);rest.insert(rest.begin()+insert,moved.begin(),moved.end());next.visuals=std::move(rest);
        if(!apply(next))return false;selection_=now;return true;
    }
    void group(bool on){
        if(selection_.empty()||(on&&selection_.size()<2))return;Definition next=doc_;const auto name=on?freeGroup(next):std::string{};
        gather(next,selection_,*selection_.rbegin()+1,&name);
    }
    void reorder(int how){
        if(selection_.empty())return;Definition next=doc_;const int low=*selection_.begin(),high=*selection_.rbegin();int at=0;
        if(how==2)at=int(next.visuals.size());else if(how==-2)at=0;
        else{std::vector<int> others;for(int i:viewShapes())if(!selection_.count(i))others.push_back(i);
            if(how>0){auto it=std::find_if(others.begin(),others.end(),[&](int i){return i>high;});if(it==others.end())return;at=*it+1;}
            else{auto it=std::find_if(others.rbegin(),others.rend(),[&](int i){return i<low;});if(it==others.rend())return;at=*it;}}
        gather(next,selection_,at,nullptr);
    }
    void flip(bool horizontal){
        double l,t,r,b;if(!selectionBox(doc_,l,t,r,b))return;
        edit([&](Definition&,VisualShape& s){
            if(horizontal)s.x=roundUnit(l+r-s.x-s.w);else s.y=roundUnit(t+b-s.y-s.h);
            if(s.kind=="rect"){if(horizontal){std::swap(s.radius[0],s.radius[1]);std::swap(s.radius[2],s.radius[3]);}else{std::swap(s.radius[0],s.radius[3]);std::swap(s.radius[1],s.radius[2]);}}
            else if(s.kind=="polygon"&&(!horizontal||s.sides%2))bake(s);
            flipShape(s,horizontal);s.rotation=-s.rotation;});
    }
    // Turns any geometric shape into an editable path with the same outline.
    void bake(VisualShape& s)const{
        if(s.kind=="path"&&s.rotation==0)return;if(!symbolGeometry(s))return;
        auto p=shapeOutline(s,s.x*unitsW()/100,s.y*unitsH()/100,s.w*unitsW()/100,s.h*unitsH()/100);
        mapPath(p,[&](VisualPoint v){const auto q=percent(v);return VisualPoint{std::clamp(q.x,0.0,100.0),std::clamp(q.y,0.0,100.0)};});
        const bool line=s.kind=="line"||s.kind=="lineup";if(line){s.filled=false;if(s.stroke<0)s.stroke=long(s.color);}
        s.rotation=0;fitShape(s,p);
    }
    // Rotates shapes about a shared centre; positions are clamped so they stay in the box.
    void turn(Definition& d,const std::set<int>& which,VisualPoint about,double degrees)const{
        for(int i:which){auto& s=d.visuals[i];const auto c=turned(centre(s),about,degrees);
            s.x=roundUnit(std::clamp(c.x-s.w/2,0.0,100-s.w));s.y=roundUnit(std::clamp(c.y-s.h/2,0.0,100-s.h));
            if(symbolGeometry(s))s.rotation=roundUnit(std::fmod(doc_.visuals[i].rotation+degrees,360));}
    }
    void rotateSelection(double degrees){
        double l,t,r,b;if(!selectionBox(doc_,l,t,r,b))return;Definition next=doc_;turn(next,selection_,{(l+r)/2,(t+b)/2},degrees);apply(next);
    }
    void align(int how){
        double l,t,r,b;if(!selectionBox(doc_,l,t,r,b))return;
        edit([&](Definition&,VisualShape& s){if(how==0)s.x=l;if(how==1)s.x=roundUnit((l+r-s.w)/2);if(how==2)s.x=roundUnit(r-s.w);if(how==3)s.y=t;if(how==4)s.y=roundUnit((t+b-s.h)/2);if(how==5)s.y=roundUnit(b-s.h);});
    }

    // ---------- mouse ----------
    void down(HWND h,POINT pt,bool shift,bool alt){
        for(auto it=buttons_.rbegin();it!=buttons_.rend();++it)if(inside(it->r,pt)){const auto click=it->click;click();return;}
        start_=art(pt,true);mouse_=start_;draft_=doc_;last_=pressed_=pt;
        auto begin=[&](Drag d){dragging_=d;SetCapture(h);};
        if(inside(layerRect_,pt)){
            for(const auto& hit:hits_)if(inside(hit.r,pt)){
                if(hit.eye){Definition next=doc_;next.visuals[hit.shape].hidden=!next.visuals[hit.shape].hidden;apply(next);return;}
                const bool wholeGroup=!hit.group.empty();
                if(wholeGroup||!selection_.count(hit.shape)||shift)select(hit.shape,shift,wholeGroup);
                layerDrag_=hit.shape;dropAt_=-1;begin(Drag::layer);return;}
            clearSelection();return;
        }
        if(!inside(canvas_,pt))return;
        const auto raw=art(pt,false);
        auto pick=[&]{for(int i=int(doc_.visuals.size())-1;i>=0;--i){const auto& s=doc_.visuals[i];if(s.view==view_&&!s.hidden&&shapeContains(s,raw,5/zoom_,unitsW(),unitsH()))return i;}return -1;};
        if(tool_==Tool::select){
            if(!selection_.empty()&&nearPoint(rotateGrip(doc_),pt)){start_=raw;begin(Drag::rotate);return;}
            if(single()>=0)for(int i=0;i<8;++i)if(nearPoint(grip(doc_.visuals[single()],i),pt)){grip_=i;original_=doc_.visuals[single()];begin(Drag::resize);return;}
            const int hit=pick();start_=raw;
            if(hit<0){if(!shift)clearSelection();mouse_=raw;begin(Drag::marquee);return;}
            if(shift){select(hit,true,!alt);return;}
            if(!selection_.count(hit)||alt)select(hit,false,!alt);
            begin(Drag::move);
        }else if(tool_==Tool::nodes){
            const int one=single();
            if(one>=0&&doc_.visuals[one].kind=="path"){
                const auto p=toArtboard(doc_.visuals[one]);original_=doc_.visuals[one];
                if(node_>=0&&node_<int(p.nodes.size())){const auto& n=p.nodes[node_];
                    auto shapeOf=[&](VisualPoint moved,VisualPoint other){const double a1=std::atan2(moved.y-n.p.y,moved.x-n.p.x),a2=std::atan2(n.p.y-other.y,n.p.x-other.x);double d=std::fabs(a1-a2);if(d>3.14159265)d=6.2831853-d;
                        const double l1=std::hypot(moved.x-n.p.x,moved.y-n.p.y),l2=std::hypot(other.x-n.p.x,other.y-n.p.y);smoothDrag_=!samePoint(other,n.p)&&d<.06;mirrorDrag_=smoothDrag_&&std::fabs(l1-l2)<.05*std::max(l1,l2);otherLength_=l2;};
                    if(!samePoint(n.out,n.p)&&nearPoint(n.out,pt)){shapeOf(n.out,n.in);begin(Drag::handleOut);return;}
                    if(!samePoint(n.in,n.p)&&nearPoint(n.in,pt)){shapeOf(n.in,n.out);begin(Drag::handleIn);return;}}
                for(int i=0;i<int(p.nodes.size());++i)if(nearPoint(p.nodes[i].p,pt)){node_=i;begin(Drag::node);return;}
                // Grabbing a segment bends it, as in Inkscape.
                {const int count=int(p.nodes.size());double best=6*100.0/(unitsW()*zoom_);segment_=-1;
                 for(int i=0;i<(p.closed?count:count-1);++i)for(int k=1;k<64;++k){const auto q=cubicPoint(p.nodes[i],p.nodes[(i+1)%count],k/64.0);const double d=std::hypot(q.x-raw.x,q.y-raw.y);if(d<best){best=d;segment_=i;segmentT_=k/64.0;}}
                 if(segment_>=0){node_=-1;begin(Drag::segment);return;}}
            }
            const int hit=pick();select(hit,false,false);
            if(hit>=0&&symbolGeometry(doc_.visuals[hit])&&(doc_.visuals[hit].kind!="path"||doc_.visuals[hit].rotation!=0)){Definition next=doc_;bake(next.visuals[hit]);apply(next);}
        }else if(tool_==Tool::pen||tool_==Tool::polyline||tool_==Tool::shape){
            if(pen_.nodes.size()>2&&nearPoint(pen_.nodes.front().p,pt)){pen_.closed=true;finishPen(true);return;}
            if(tool_==Tool::polyline&&shift&&!pen_.nodes.empty())start_=angleStep(pen_.nodes.back().p,start_);
            if(pen_.nodes.size()<maxPathNodes&&(pen_.nodes.empty()||!samePoint(pen_.nodes.back().p,start_)))pen_.nodes.push_back(corner(start_.x,start_.y));
            selection_.clear();begin(Drag::pen);
        }else if(tool_==Tool::pencil){
            stroke_={raw};ghost_=styled();ghost_.filled=false;visible(ghost_);fitShape(ghost_,{{corner(raw.x,raw.y),corner(raw.x,raw.y)},false});selection_.clear();begin(Drag::pencil);
        }else if(tool_==Tool::text){
            auto s=styled("text");s.caption="Text";s.color=line_>=0?unsigned(line_):0x233746;s.filled=true;s.stroke=-1;
            s.w=std::min(100.0,roundUnit(30*100/unitsW()));s.h=std::min(100.0,roundUnit(20*100/unitsH()));s.x=std::clamp(start_.x,0.0,100-s.w);s.y=std::clamp(start_.y,0.0,100-s.h);add(s);setTool(Tool::select);
        }else if(tool_==Tool::connector){
            pin_.clear();if(view_!="basic")return;
            for(const auto& a:doc_.anchors)if(isRail(a.port)){
                if(nearPoint({a.x,a.y},pt,8)){pin_=a.port;begin(Drag::railStart);return;}
                if(nearPoint({a.endX<0?a.x:a.endX,a.endY},pt,8)){pin_=a.port;begin(Drag::railEnd);return;}}
            for(const auto& p:pins(doc_))if(nearPoint(p.at,pt,10)){pin_=p.name;begin(Drag::pinMove);break;}
        }else{
            ghost_=styled("line");ghost_.w=ghost_.h=0;ghost_.x=start_.x;ghost_.y=start_.y;selection_.clear();begin(Drag::create);
        }
    }

    void move(POINT pt,bool shift,bool alt){
        const auto to=art(pt,true),raw=art(pt,false);
        auto edgeSnap=[](VisualPoint v){for(double* c:{&v.x,&v.y}){if(*c<6)*c=0;if(*c>94)*c=100;*c=std::clamp(*c,0.0,100.0);}return v;};
        if(dragging_==Drag::marquee){mouse_=raw;return;}
        if(dragging_==Drag::layer){dropAt_=-1;if(std::abs(pt.y-pressed_.y)>4)for(const auto& hit:hits_)if(!hit.eye&&inside(hit.r,pt))dropAt_=hit.shape;return;}
        if(dragging_==Drag::move){
            double dx=raw.x-start_.x,dy=raw.y-start_.y;if(shift){if(std::abs(dx)>std::abs(dy))dy=0;else dx=0;}
            double l,t,r,b;if(!selectionBox(doc_,l,t,r,b))return;
            dx=std::clamp(snapX(l+dx)-l,-l,100-r);dy=std::clamp(snapY(t+dy)-t,-t,100-b);
            for(int i:selection_){draft_.visuals[i].x=roundUnit(doc_.visuals[i].x+dx);draft_.visuals[i].y=roundUnit(doc_.visuals[i].y+dy);}
        }else if(dragging_==Drag::resize){
            auto& s=draft_.visuals[single()];const auto c=centre(original_);
            const auto local=turned(shift?raw:to,c,-original_.rotation);
            double l=original_.x,t=original_.y,r=l+original_.w,b=t+original_.h;
            const bool west=grip_==0||grip_==6||grip_==7,east=grip_>=2&&grip_<=4,north=grip_<=2,south=grip_>=4&&grip_<=6;
            if(west)l=std::min(local.x,r-.5);if(east)r=std::max(local.x,l+.5);if(north)t=std::min(local.y,b-.5);if(south)b=std::max(local.y,t+.5);
            if(shift&&original_.w>0&&original_.h>0&&(west||east)&&(north||south)){const double k=std::min((r-l)/original_.w,(b-t)/original_.h);
                if(west)l=r-original_.w*k;else r=l+original_.w*k;if(north)t=b-original_.h*k;else b=t+original_.h*k;}
            // Keep the opposite side still when the shape is rotated.
            const auto mid=turned({(l+r)/2,(t+b)/2},c,original_.rotation);
            const double w=std::min(r-l,100.0),h=std::min(b-t,100.0);
            s.x=roundUnit(std::clamp(mid.x-w/2,0.0,100-w));s.y=roundUnit(std::clamp(mid.y-h/2,0.0,100-h));
            s.w=original_.w>0||west||east?roundUnit(w):0;s.h=original_.h>0||north||south?roundUnit(h):0;
        }else if(dragging_==Drag::rotate){
            double l,t,r,b;if(!selectionBox(doc_,l,t,r,b))return;const VisualPoint c{(l+r)/2,(t+b)/2};const auto u=units(raw),o=units(c),s=units(start_);
            double angle=(std::atan2(u.y-o.y,u.x-o.x)-std::atan2(s.y-o.y,s.x-o.x))*180/3.14159265358979323846;
            const double step=shift?15:1;angle=std::round(angle/step)*step;draft_=doc_;turn(draft_,selection_,c,angle);
        }else if(dragging_==Drag::node||dragging_==Drag::handleIn||dragging_==Drag::handleOut){
            auto p=toArtboard(original_);auto& n=p.nodes[node_];
            if(dragging_==Drag::node){const double dx=to.x-n.p.x,dy=to.y-n.p.y;for(auto* v:{&n.in,&n.out})*v={roundUnit(v->x+dx),roundUnit(v->y+dy)};n.p=to;}
            else{auto& moved=dragging_==Drag::handleIn?n.in:n.out;auto& other=dragging_==Drag::handleIn?n.out:n.in;moved=raw;
                // Like an SVG editor: a symmetric point mirrors, a smooth point stays collinear, a corner point moves one side.
                if(!alt&&smoothDrag_&&!samePoint(other,n.p)){const double ux=n.p.x-raw.x,uy=n.p.y-raw.y,len=std::hypot(ux,uy);
                    if(len>1e-9){const double k=mirrorDrag_?1.0:otherLength_/len;other={roundUnit(std::clamp(n.p.x+ux*k,0.0,100.0)),roundUnit(std::clamp(n.p.y+uy*k,0.0,100.0))};}}}
            fitShape(draft_.visuals[single()],p);
        }else if(dragging_==Drag::segment&&segment_>=0){
            auto p=toArtboard(original_);const int count=int(p.nodes.size());auto& a=p.nodes[segment_];auto& b=p.nodes[(segment_+1)%count];
            const double t=segmentT_,c1=3*(1-t)*(1-t)*t,c2=3*(1-t)*t*t,n=c1*c1+c2*c2;
            const auto now=cubicPoint(a,b,t);const double dx=raw.x-now.x,dy=raw.y-now.y;
            auto clampUnit=[](double v){return roundUnit(std::clamp(v,0.0,100.0));};
            a.out={clampUnit(a.out.x+dx*c1/n),clampUnit(a.out.y+dy*c1/n)};b.in={clampUnit(b.in.x+dx*c2/n),clampUnit(b.in.y+dy*c2/n)};
            fitShape(draft_.visuals[single()],p);
        }else if(dragging_==Drag::pen&&!pen_.nodes.empty()&&tool_==Tool::polyline){
        }else if(dragging_==Drag::pen&&!pen_.nodes.empty()){
            auto& n=pen_.nodes.back();
            if(std::hypot(screen(raw).x-screen(n.p).x,screen(raw).y-screen(n.p).y)>4){n.out=raw;n.in={roundUnit(2*n.p.x-raw.x),roundUnit(2*n.p.y-raw.y)};}
        }else if(dragging_==Drag::pencil){
            if(stroke_.size()<4000)stroke_.push_back(raw);
            VectorPath p;for(auto v:stroke_)p.nodes.push_back(corner(std::clamp(v.x,0.0,100.0),std::clamp(v.y,0.0,100.0)));if(p.nodes.size()>1)fitShape(ghost_,p);
        }else if(dragging_==Drag::create)shape(to,shift);
        else if(dragging_==Drag::pinMove){
            const auto v=edgeSnap(to);
            auto it=std::find_if(draft_.anchors.begin(),draft_.anchors.end(),[&](const VisualAnchor& a){return a.port==pin_;});
            const VisualAnchor a{pin_,v.x,v.y,v.y,-1};if(it==draft_.anchors.end())draft_.anchors.push_back(a);else *it=a;
        }else if(dragging_==Drag::railStart||dragging_==Drag::railEnd){
            for(auto& a:draft_.anchors)if(a.port==pin_){auto v=edgeSnap(to);const double endX=a.endX<0?a.x:a.endX;
                const VisualPoint other=dragging_==Drag::railStart?VisualPoint{endX,a.endY}:VisualPoint{a.x,a.y};
                if(shift){if(std::abs(v.x-other.x)<std::abs(v.y-other.y))v.x=other.x;else v.y=other.y;}
                if(dragging_==Drag::railStart){a.endX=endX;a.x=v.x;a.y=v.y;}else{a.endX=v.x;a.endY=v.y;}}
        }
    }
    void shape(VisualPoint to,bool shift){
        to={std::clamp(to.x,0.0,100.0),std::clamp(to.y,0.0,100.0)};
        double dx=to.x-start_.x,dy=to.y-start_.y;const VisualPoint from{std::clamp(start_.x,0.0,100.0),std::clamp(start_.y,0.0,100.0)};
        if(tool_==Tool::arc){
            if(shift){const double side=std::max(std::abs(dx)*unitsW(),std::abs(dy)*unitsH()/1);dx=std::copysign(side/unitsW(),dx);dy=std::copysign(side/2/unitsH(),dy);}
            const double l=std::clamp(std::min(from.x,from.x+dx),0.0,100.0),r=std::clamp(std::max(from.x,from.x+dx),0.0,100.0),t=std::clamp(std::min(from.y,from.y+dy),0.0,100.0),b=std::clamp(std::max(from.y,from.y+dy),0.0,100.0);
            const double cx=(l+r)/2,k=.5523;VectorPath p;
            p.nodes.push_back({{l,b},{l,b},{l,b-(b-t)*k}});p.nodes.push_back({{cx,t},{cx-(cx-l)*k,t},{cx+(r-cx)*k,t}});p.nodes.push_back({{r,b},{r,b-(b-t)*k},{r,b}});
            ghost_=styled();ghost_.filled=false;ghost_.stroke=line_>=0?line_:0x233746;fitShape(ghost_,p);return;
        }
        if(tool_==Tool::line){
            VisualPoint end=to;if(shift){if(std::abs(dx*unitsW())>2*std::abs(dy*unitsH()))end.y=from.y;else if(std::abs(dy*unitsH())>2*std::abs(dx*unitsW()))end.x=from.x;}
            ghost_=styled();ghost_.filled=false;ghost_.stroke=line_>=0?line_:0x233746;fitShape(ghost_,{{corner(from.x,from.y),corner(end.x,end.y)},false});return;
        }
        if(shift){const double side=std::max(std::abs(dx)*unitsW(),std::abs(dy)*unitsH());dx=std::copysign(side/unitsW(),dx);dy=std::copysign(side/unitsH(),dy);}
        const double l=std::clamp(std::min(from.x,from.x+dx),0.0,100.0),r=std::clamp(std::max(from.x,from.x+dx),0.0,100.0);
        const double t=std::clamp(std::min(from.y,from.y+dy),0.0,100.0),b=std::clamp(std::max(from.y,from.y+dy),0.0,100.0);
        const char* kind=tool_==Tool::ellipse?"ellipse":tool_==Tool::polygon||tool_==Tool::star?"polygon":"rect";
        ghost_=styled(kind);visible(ghost_);ghost_.x=roundUnit(l);ghost_.y=roundUnit(t);ghost_.w=roundUnit(r-l);ghost_.h=roundUnit(b-t);
        if(tool_==Tool::rounded)for(auto& k:ghost_.radius)k=20;
        if(tool_==Tool::polygon||tool_==Tool::star){ghost_.sides=sides_;ghost_.inner=tool_==Tool::star?.45:1;}
    }

    void up(POINT pt){
        const auto finished=dragging_;dragging_=Drag::none;
        if(finished==Drag::create){if(ghost_.w>=1||ghost_.h>=1)add(ghost_);}
        else if(finished==Drag::segment){segment_=-1;const Definition current=draft_;if(serializeDefinition(current)!=serializeDefinition(doc_))apply(current);}
        else if(finished==Drag::pencil){auto p=freehandPath(stroke_);if(p.nodes.size()>1){auto s=styled();s.filled=false;visible(s);fitShape(s,p);if(s.w>=1||s.h>=1)add(s);}}
        else if(finished==Drag::marquee){
            const auto b=art(pt,false);const double l=std::min(start_.x,b.x),r=std::max(start_.x,b.x),t=std::min(start_.y,b.y),bt=std::max(start_.y,b.y);
            for(int i:viewShapes()){const auto& s=doc_.visuals[i];if(!s.hidden&&s.x<r&&s.x+s.w>l&&s.y<bt&&s.y+s.h>t)selection_.insert(i);}
            const auto touched=selection_;for(int i:touched)if(!doc_.visuals[i].group.empty())for(int k:viewShapes())if(doc_.visuals[k].group==doc_.visuals[i].group)selection_.insert(k);
        }else if(finished==Drag::layer){
            if(dropAt_>=0&&layerDrag_>=0&&!selection_.count(dropAt_)){
                // Dropping on a row puts the dragged layers just in front of it, inside its group.
                Definition next=doc_;const std::string group=doc_.visuals[dropAt_].group;const bool moveGroup=selection_.size()>1&&!doc_.visuals[layerDrag_].group.empty();
                gather(next,selection_,dropAt_+1,moveGroup?nullptr:&group);
            }
            dropAt_=-1;
        }else if(finished!=Drag::pen&&finished!=Drag::none&&finished!=Drag::pan){
            const Definition current=draft_;
            if(serializeDefinition(current)!=serializeDefinition(doc_))apply(current);
        }
    }
    void finishPen(bool keepClosed){
        if(tool_==Tool::shape&&pen_.nodes.size()>2){pen_.closed=true;keepClosed=true;}
        if(pen_.nodes.size()>1){auto s=styled();s.filled=filled_&&(keepClosed&&pen_.closed);visible(s);fitShape(s,pen_);add(s);}
        pen_={};
    }
    void doubleClick(POINT pt){
        if(!inside(canvas_,pt)&&!inside(layerRect_,pt))return;
        if(inside(layerRect_,pt)){
            for(const auto& hit:hits_)if(!hit.eye&&inside(hit.r,pt)){
                const bool group=!hit.group.empty();const int i=hit.shape;const auto old=group?hit.group:doc_.visuals[i].name;
                beginEdit(D2D1::RectF(hit.r.left+28,hit.r.top+1,hit.r.right-4,hit.r.bottom-1),wideText(old),[this,group,i,old](const std::string& t){
                    Definition next=doc_;if(group){if(t.empty())return;for(auto& s:next.visuals)if(s.group==old)s.group=t;}else next.visuals[i].name=t;apply(next);});return;}
            return;
        }
        if(tool_==Tool::pen||tool_==Tool::polyline||tool_==Tool::shape){
            // The first click of the double-click already added a point at the same place.
            if(pen_.nodes.size()>1&&samePoint(pen_.nodes.back().p,pen_.nodes[pen_.nodes.size()-2].p))pen_.nodes.pop_back();
            finishPen(false);return;}
        const int one=single();if(one<0)return;const auto& s=doc_.visuals[one];
        if(tool_==Tool::select){if(symbolGeometry(s))setTool(Tool::nodes),node_=-1,select(one,false,false);
            if(symbolGeometry(s)&&(s.kind!="path"||s.rotation!=0)){Definition next=doc_;bake(next.visuals[one]);apply(next);}
            if(!symbolGeometry(doc_.visuals[one]))beginEdit(D2D1::RectF(float(screen({s.x,s.y}).x),float(screen({s.x,s.y}).y),float(screen({s.x,s.y}).x)+140,float(screen({s.x,s.y}).y)+22),wideText(s.caption),[this](const std::string& t){edit([&](Definition&,VisualShape& v){v.caption=t;});});
            return;}
        if(tool_!=Tool::nodes||s.kind!="path")return;
        auto p=toArtboard(s);const int count=int(p.nodes.size());
        for(int i=0;i<count;++i)if(nearPoint(p.nodes[i].p,pt)){
            auto& n=p.nodes[i];
            if(samePoint(n.in,n.p)&&samePoint(n.out,n.p)){const auto a=p.nodes[(i+count-1)%count].p,b=p.nodes[(i+1)%count].p;const double dx=(b.x-a.x)/6,dy=(b.y-a.y)/6;
                n.in={roundUnit(n.p.x-dx),roundUnit(n.p.y-dy)};n.out={roundUnit(n.p.x+dx),roundUnit(n.p.y+dy)};}
            else n.in=n.out=n.p;
            Definition next=doc_;fitShape(next.visuals[one],p);if(apply(next))node_=i;return;
        }
        // Split the nearest segment with de Casteljau so its outline does not change.
        const auto raw=art(pt,false);double best=6*100.0/(unitsW()*zoom_),bt=0;int segment=-1;
        for(int i=0;i<(p.closed?count:count-1);++i)for(int k=1;k<64;++k){const auto q=cubicPoint(p.nodes[i],p.nodes[(i+1)%count],k/64.0);const double dist=std::hypot(q.x-raw.x,q.y-raw.y);if(dist<best){best=dist;segment=i;bt=k/64.0;}}
        if(segment<0||p.nodes.size()>=maxPathNodes)return;
        auto& a=p.nodes[segment];auto& b=p.nodes[(segment+1)%count];
        const bool straight=samePoint(a.out,a.p)&&samePoint(b.in,b.p);
        auto mix=[&](VisualPoint u,VisualPoint v){return VisualPoint{roundUnit(u.x+(v.x-u.x)*bt),roundUnit(u.y+(v.y-u.y)*bt)};};
        PathNode n;
        if(straight){const auto q=mix(a.p,b.p);n={q,q,q};}
        else{const auto ab=mix(a.p,a.out),bc=mix(a.out,b.in),cd=mix(b.in,b.p),abc=mix(ab,bc),bcd=mix(bc,cd);n={mix(abc,bcd),abc,bcd};a.out=ab;b.in=cd;}
        p.nodes.insert(p.nodes.begin()+segment+1,n);Definition next=doc_;fitShape(next.visuals[one],p);if(apply(next))node_=segment+1;
    }
    void key(WPARAM k,bool shift){
        const bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
        if(ctrl){
            if(k=='Z'){if(shift)history(redo_,undo_);else history(undo_,redo_);}else if(k=='Y')history(redo_,undo_);else if(k=='D')duplicateSelection();
            else if(k=='C')copy();else if(k=='V')paste();else if(k=='X'){copy();eraseSelection();}
            else if(k=='A'){const auto all=viewShapes();selection_={all.begin(),all.end()};}
            else if(k=='G')group(!shift);else if(k==VK_OEM_6)reorder(2);else if(k==VK_OEM_4)reorder(-2);
            return;
        }
        if(k==VK_ESCAPE){if(dragging_!=Drag::none){dragging_=Drag::none;ReleaseCapture();}pen_={};clearSelection();return;}
        if(k==VK_RETURN){if(tool_==Tool::pen||tool_==Tool::polyline||tool_==Tool::shape)finishPen(false);return;}
        if(k==VK_BACK&&!pen_.nodes.empty()){pen_.nodes.pop_back();return;}
        if(k==VK_DELETE||k==VK_BACK){
            if(tool_==Tool::connector){Definition next=doc_;if(std::erase_if(next.anchors,[&](const VisualAnchor& v){return v.port==pin_;}))apply(next);return;}
            const int one=single();
            if(tool_==Tool::nodes&&one>=0&&node_>=0&&doc_.visuals[one].kind=="path"){auto p=toArtboard(doc_.visuals[one]);
                if(node_<int(p.nodes.size())&&p.nodes.size()>2){p.nodes.erase(p.nodes.begin()+node_);if(p.nodes.size()<3)p.closed=false;Definition next=doc_;fitShape(next.visuals[one],p);if(apply(next))node_=-1;return;}}
            eraseSelection();return;
        }
        if(k==VK_OEM_6){reorder(1);return;}
        if(k==VK_OEM_4){reorder(-1);return;}
        if(k==VK_F2&&single()>=0){const int i=single();for(const auto& hit:hits_)if(!hit.eye&&hit.group.empty()&&hit.shape==i){beginEdit(D2D1::RectF(hit.r.left+28,hit.r.top+1,hit.r.right-4,hit.r.bottom-1),wideText(doc_.visuals[i].name),[this](const std::string& t){edit([&](Definition&,VisualShape& v){v.name=t;});});break;}return;}
        if((tool_==Tool::polygon||tool_==Tool::star)&&(k==VK_UP||k==VK_DOWN)){sides_=std::clamp(sides_+(k==VK_UP?1:-1),3,24);return;}
        if((k==VK_LEFT||k==VK_RIGHT||k==VK_UP||k==VK_DOWN)&&!selection_.empty()){
            const double step=shift?5:1;double l,t,r,b;selectionBox(doc_,l,t,r,b);
            const double dx=std::clamp((k==VK_LEFT?-step:k==VK_RIGHT?step:0)*100/unitsW(),-l,100-r),dy=std::clamp((k==VK_UP?-step:k==VK_DOWN?step:0)*100/unitsH(),-t,100-b);
            edit([&](Definition&,VisualShape& s){s.x=roundUnit(s.x+dx);s.y=roundUnit(s.y+dy);});return;
        }
        if(k=='R'){rotateSelection(shift?-90:90);return;}
        if(k=='0'){zoomTo(1);return;}
        if(k==VK_ADD||k==VK_OEM_PLUS){zoomStep(true);return;}if(k==VK_SUBTRACT||k==VK_OEM_MINUS){zoomStep(false);return;}
        static constexpr char keys[]="VAPYONLWMUEGSTC";
        for(int i=0;i<toolCount;++i)if(k==WPARAM(keys[i])){setTool(Tool(i));return;}
    }
};
}
