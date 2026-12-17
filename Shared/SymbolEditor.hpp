#pragma once
// HydraDEV symbol drawing canvas. Every completed gesture is committed to the component
// definition text, so Save, Publish and the Raw page always show what is on the artboard.
#include "NativeChrome.hpp"
#include "WindowScale.hpp"
#include "SymbolRender.hpp"
#include "PinWiring.hpp"
#include <windowsx.h>
#include <commdlg.h>
#include <functional>
#include <string>
#include <vector>
namespace hydra::ui {
class SymbolEditor {
public:
    std::function<void(const Definition&)> commit;   // throws when the definition is rejected
    std::function<std::optional<Definition>(int)> properties; // form for bindings and captions; returns the edited result
    std::function<void(const std::string&)> report;

    void sync(const Definition* definition,const std::string& view){
        if(dragging_!=Drag::none)return;
        if(view!=view_){view_=view;selected_=-1;node_=-1;pen_={};zoom_=1;panX_=panY_=0;}
        if(!definition){doc_={};have_=false;return;}
        if(definition->name!=doc_.name){undo_.clear();redo_.clear();selected_=-1;node_=-1;pen_={};}
        // Text edited outside the canvas (Raw page, forms) makes the canvas history stale.
        else if(serializeVisuals(*definition)!=serializeVisuals(doc_)){undo_.clear();redo_.clear();node_=-1;}
        doc_=*definition;have_=true;
        if(selected_>=int(doc_.visuals.size())||(selected_>=0&&doc_.visuals[selected_].view!=view_))selected_=-1;
    }

    void paint(HWND h,HDC dc,Chrome& c){
        RECT client{};GetClientRect(h,&client);if(!c.begin(dc,client,dpi(h)))return;
        const RECT r=bounds(h);const float width=float(r.right),height=float(r.bottom);
        c.fill(0,0,width,height,shell);
        if(!have_){c.text(L"Define component properties before designing its symbol.",12,8,width-24,32,muted);c.end();return;}
        arrange(width);layout(width,height);
        const float ax=art_.left,ay=art_.top,aw=art_.right-ax,ah=art_.bottom-ay;
        c.fill(ax,ay,aw,ah,0xFFFFFF);
        for(int i=0;i<=40;++i){const unsigned g=i%4?0xF1F4F6:0xDFE6EA;c.line(ax+aw*i/40,ay,ax+aw*i/40,ay+ah,g);c.line(ax,ay+ah*i/40,ax+aw,ay+ah*i/40,g);}
        c.border(ax,ay,aw,ah,edge);
        const Definition& d=dragging_==Drag::none?doc_:draft_;
        for(const auto& s:d.visuals)if(s.view==view_)drawItem(c,s);
        if(dragging_==Drag::create||dragging_==Drag::pencil)drawItem(c,ghost_);
        if(view_=="basic")for(const auto& p:pins(d)){
            const auto at=screen(p.at);const bool active=tool_==Tool::connector&&p.name==pin_;
            drawPin(c.factory(),c.target(),c.brush(),at,art_,p.input,active,active?0xE78A20:0x167B9D,tool_==Tool::connector?14.f:11.f);
            if(tool_==Tool::connector)c.text(wideText(p.name),float(at.x)+(at.x>ax+aw/2?10.f:-92.f),float(at.y)-9,82,18,muted,false,true);
        }
        drawSelection(c,d);
        if(!pen_.nodes.empty()){
            for(std::size_t i=1;i<pen_.nodes.size();++i){VisualPoint last=screen(pen_.nodes[i-1].p);for(int k=1;k<=16;++k){auto q=screen(cubicPoint(pen_.nodes[i-1],pen_.nodes[i],k/16.0));c.line(float(last.x),float(last.y),float(q.x),float(q.y),accent,1.4f);last=q;}}
            auto from=screen(pen_.nodes.back().p),to=screen(mouse_);c.line(float(from.x),float(from.y),float(to.x),float(to.y),edge);
            for(const auto& n:pen_.nodes)handle(c,screen(n.p),accent);
        }
        toolbar(c,width);
        c.fill(0,height-22,width,22,panel);c.text(hint(),8,height-21,width-16,20,muted);
        c.end();
    }

    LRESULT message(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_GETDLGCODE)return DLGC_WANTALLKEYS;
        if(m==WM_ERASEBKGND)return 1;
        if(!have_)return DefWindowProcW(h,m,w,l);
        const POINT pt=logical(h,POINT{GET_X_LPARAM(l),GET_Y_LPARAM(l)});
        const bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0,alt=(GetKeyState(VK_MENU)&0x8000)!=0;
        switch(m){
        case WM_LBUTTONDOWN:SetFocus(h);down(h,pt,shift);break;
        case WM_LBUTTONDBLCLK:doubleClick(pt);break;
        case WM_MOUSEMOVE:
            if(dragging_==Drag::pan&&GetCapture()==h){panX_+=float(pt.x-last_.x);panY_+=float(pt.y-last_.y);last_=pt;break;}
            mouse_=art(pt,true);if(dragging_!=Drag::none&&GetCapture()==h)move(pt,shift,alt);else if(pen_.nodes.empty())return 0;break;
        case WM_LBUTTONUP:if(dragging_!=Drag::none&&dragging_!=Drag::pan){up();if(GetCapture()==h)ReleaseCapture();}break;
        case WM_MBUTTONDOWN:dragging_=Drag::pan;last_=pt;SetCapture(h);break;
        case WM_MBUTTONUP:if(dragging_==Drag::pan){dragging_=Drag::none;ReleaseCapture();}break;
        case WM_CAPTURECHANGED:if(reinterpret_cast<HWND>(l)!=h)dragging_=Drag::none;break;
        case WM_MOUSEWHEEL:zoom_=std::clamp(zoom_*(GET_WHEEL_DELTA_WPARAM(w)>0?1.2f:1/1.2f),.25f,8.f);break;
        case WM_KEYDOWN:key(w,shift);break;
        default:return DefWindowProcW(h,m,w,l);
        }
        InvalidateRect(h,nullptr,FALSE);return 0;
    }

private:
    enum class Tool{select,nodes,pen,pencil,line,rect,rounded,ellipse,polygon,star,text,connector};
    enum class Drag{none,move,resize,node,handleIn,handleOut,create,pencil,pen,connector,pan};
    enum Action{front=100,back,flipH,flipV,duplicate,erase,undo,redo,snap,edit,thinner,thicker,fillSwatch=200,strokeSwatch=300};
    struct Snapshot{std::vector<VisualShape> visuals;std::vector<VisualAnchor> anchors;};
    struct Button{D2D1_RECT_F r;int id;std::wstring label;long swatch;bool active;};
    struct Pin{std::string name;bool input;VisualPoint at;};
    static constexpr unsigned palette_[9]{0x233746,0x607B91,0xD9E7EC,0xFFFFFF,0x156F82,0x16A34A,0xF59E0B,0xDC2626,0x2563EB};

    Definition doc_,draft_;bool have_=false;std::string view_="basic",pin_;
    Tool tool_=Tool::select;Drag dragging_=Drag::none;
    int selected_=-1,node_=-1,grip_=-1,sides_=6;
    VisualShape ghost_,original_,clipboard_;bool hasClipboard_=false,snap_=true;
    VectorPath pen_;std::vector<VisualPoint> stroke_;
    VisualPoint start_{},mouse_{};POINT last_{};
    bool filled_=true;unsigned fill_=0xD9E7EC;long line_=0x233746;double width_=1.5;
    float zoom_=1,panX_=0,panY_=0;D2D1_RECT_F art_{};float left_=96,top_=60;
    std::vector<Button> buttons_;std::vector<Snapshot> undo_,redo_;

    static std::wstring wideText(const std::string& s){int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);std::wstring w(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),w.data(),n);return w;}
    void layout(float width,float height){
        const float aspect=view_=="link"?52.f/24:view_=="window"?1.5f:100.f/65;
        const float availableW=std::max(40.f,width-left_-60),availableH=std::max(30.f,height-top_-70);
        float w=std::min(availableW,availableH*aspect)*zoom_,hh=w/aspect;
        const float cx=left_+(width-left_)/2+panX_,cy=top_+(height-top_-22)/2+panY_;
        art_=D2D1::RectF(cx-w/2,cy-hh/2,cx+w/2,cy+hh/2);
    }
    VisualPoint screen(VisualPoint p)const{return {art_.left+p.x*(art_.right-art_.left)/100,art_.top+p.y*(art_.bottom-art_.top)/100};}
    double snapped(double v)const{return roundUnit(snap_?std::round(v/2.5)*2.5:v);}
    VisualPoint art(POINT p,bool grid)const{VisualPoint v{(p.x-art_.left)*100.0/std::max(1.f,art_.right-art_.left),(p.y-art_.top)*100.0/std::max(1.f,art_.bottom-art_.top)};
        if(grid)return {snapped(v.x),snapped(v.y)};return {roundUnit(v.x),roundUnit(v.y)};}
    double pixel()const{return 100.0/std::max(1.f,art_.right-art_.left);}
    bool nearPoint(VisualPoint a,POINT p,double radius=7)const{auto s=screen(a);return std::hypot(s.x-p.x,s.y-p.y)<=radius;}

    void drawItem(Chrome& c,const VisualShape& s){
        const auto a=screen({s.x,s.y}),b=screen({s.x+s.w,s.y+s.h});
        const auto r=D2D1::RectF(float(a.x),float(a.y),float(b.x),float(b.y));
        if(symbolGeometry(s)){drawShape(c.factory(),c.target(),c.brush(),s,r,float(zoom_));return;}
        if(s.kind=="control"){c.fill(r.left,r.top,r.right-r.left,r.bottom-r.top,0xE6EFF6);c.border(r.left,r.top,r.right-r.left,r.bottom-r.top,edge);}
        c.text(wideText(s.caption),r.left,r.top,r.right-r.left,r.bottom-r.top,s.color,false,true);
    }
    void handle(Chrome& c,VisualPoint at,unsigned color,bool solid=false){const float x=float(at.x),y=float(at.y);c.fill(x-3.5f,y-3.5f,7,7,color);if(!solid)c.fill(x-2,y-2,4,4,0xFFFFFF);}
    static VisualPoint grip(const VisualShape& s,int i){static constexpr double gx[8]{0,.5,1,1,1,.5,0,0},gy[8]{0,0,0,.5,1,1,1,.5};return {s.x+s.w*gx[i],s.y+s.h*gy[i]};}
    void drawSelection(Chrome& c,const Definition& d){
        if(selected_<0||selected_>=int(d.visuals.size()))return;const auto& s=d.visuals[selected_];
        if(tool_==Tool::nodes&&s.kind=="path"){
            const auto p=toArtboard(s);
            for(int i=0;i<int(p.nodes.size());++i){const auto& n=p.nodes[i];const auto at=screen(n.p);
                if(i==node_)for(auto v:{n.in,n.out})if(!samePoint(v,n.p)){auto q=screen(v);c.line(float(at.x),float(at.y),float(q.x),float(q.y),accent);c.ellipse(float(q.x)-3,float(q.y)-3,6,6,accent);}
                handle(c,at,accent,i==node_);}
            return;
        }
        const auto a=screen({s.x,s.y}),b=screen({s.x+s.w,s.y+s.h});
        c.border(float(a.x)-1,float(a.y)-1,float(b.x-a.x)+2,float(b.y-a.y)+2,accent);
        if(tool_==Tool::select)for(int i=0;i<8;++i)handle(c,screen(grip(s,i)),accent);
    }
    std::vector<Pin> pins(const Definition& d)const{
        std::vector<Pin> out;Object o;o.in=d.in.def;o.out=d.out.def;
        const auto names=ports(o,d);
        for(const auto& n:names){auto a=visualAnchor(d,n,o.in,o.out);
            if(!a){const bool right=n=="B"||n[0]=='O';const bool indexed=n.size()>1;const int i=indexed?std::stoi(n.substr(1)):1,count=indexed?std::max(1,right?o.out:o.in):1;a=VisualPoint{right?100.:0.,100.*i/(count+1)};}
            out.push_back({n,inletPort(n),*a});}
        for(const bool output:{false,true}){if(!chartSignalPin(d.name,output))continue;const auto& vars=output?d.outputs:d.inputs;
            for(std::size_t i=0;i<vars.size();++i){const auto name=std::string(output?"output.":"input.")+vars[i].name;auto a=visualAnchor(d,name,0,0);
                out.push_back({name,!output,a?*a:VisualPoint{output?100.:0.,100.*double(i+1)/double(vars.size()+1)}});}}
        return out;
    }

    // Button positions are settled before the artboard is sized, so nothing moves on the next repaint.
    void arrange(float width){
        buttons_.clear();
        static const wchar_t* names[]{L"Select  V",L"Nodes  A",L"Pen  P",L"Pencil  N",L"Line  L",L"Rect  M",L"Rounded  U",L"Ellipse  E",L"Polygon  G",L"Star  S",L"Text  T",L"Connector  C"};
        float x=6,row=4;
        auto add=[&](int id,std::wstring label,float w,long swatch=-2,bool active=false){if(x+w>width-4&&x>6){x=6;row+=26;}buttons_.push_back({D2D1::RectF(x,row,x+w,row+22),id,std::move(label),swatch,active});x+=w+3;};
        const bool hasShape=selected_>=0&&selected_<int(doc_.visuals.size());
        const bool filled=hasShape?doc_.visuals[selected_].filled:filled_;
        const long stroke=hasShape?doc_.visuals[selected_].stroke:line_;
        add(-1,L"Fill",30);add(fillSwatch,L"/",22,-2,!filled);
        for(int i=0;i<9;++i)add(fillSwatch+1+i,L"",22,long(palette_[i]));
        add(fillSwatch+10,L"...",26);
        add(-1,L"Stroke",46);add(strokeSwatch,L"/",22,-2,stroke<0);
        for(int i=0;i<9;++i)add(strokeSwatch+1+i,L"",22,long(palette_[i]));
        add(strokeSwatch+10,L"...",26);
        x=6;row+=26;
        add(thinner,L"Width -",54);add(thicker,L"Width +",56);add(front,L"Forward",60);add(back,L"Backward",68);
        add(flipH,L"Flip H",48);add(flipV,L"Flip V",48);add(duplicate,L"Duplicate",68);add(erase,L"Delete",52);
        add(undo,L"Undo",44);add(redo,L"Redo",44);add(snap,snap_?L"Grid snap: on":L"Grid snap: off",96,-2,snap_);add(edit,L"Properties...",84);
        top_=row+28;
        float y=top_+4;
        for(int i=0;i<12;++i){buttons_.push_back({D2D1::RectF(4,y,left_-6,y+24),i,names[i],-2,int(tool_)==i});y+=26;}
    }
    void toolbar(Chrome& c,float width){
        c.fill(0,0,width,top_-2,panel);
        for(const auto& b:buttons_){const float w=b.r.right-b.r.left,hh=b.r.bottom-b.r.top;
            if(b.id==-1){c.text(b.label,b.r.left,b.r.top,w,hh,muted);continue;}
            c.fill(b.r.left,b.r.top,w,hh,b.swatch>=0?unsigned(b.swatch):b.active?0xCDE5E8:0xFFFFFF);
            c.border(b.r.left,b.r.top,w,hh,b.active?accent:edge);
            if(b.swatch<0)c.text(b.label,b.r.left,b.r.top,w,hh,ink,false,true);
        }
    }
    std::wstring hint()const{
        switch(tool_){
        case Tool::select:return L"Drag to move, handles to resize (Shift keeps proportion). Arrows nudge. Ctrl+C/V/D, [ ] order, Ctrl+Z/Y.";
        case Tool::nodes:return L"Drag points or curve handles (Alt: one side). Double-click a point: corner/smooth; on an edge: add point. Delete removes.";
        case Tool::pen:return L"Click for corners, drag for curves. Click the first point to close, Enter to finish open, Backspace steps back.";
        case Tool::polygon:return L"Drag to draw. Up/Down changes the number of sides ("+std::to_wstring(sides_)+L").";
        case Tool::star:return L"Drag to draw. Up/Down changes the number of points ("+std::to_wstring(sides_)+L").";
        case Tool::connector:return view_=="basic"?L"Drag a triangle to place that connector. Delete returns it to its default position.":L"Connectors are placed on the Basic symbol.";
        default:return L"Drag on the artboard. Shift constrains. Wheel zooms, middle button pans.";
        }
    }

    Snapshot capture()const{return {doc_.visuals,doc_.anchors};}
    bool apply(const Definition& next){
        const auto before=capture();
        try{validateVisuals(next);if(commit)commit(next);}catch(const std::exception& e){if(report)report(e.what());return false;}
        undo_.push_back(before);if(undo_.size()>100)undo_.erase(undo_.begin());redo_.clear();doc_=next;return true;
    }
    void history(std::vector<Snapshot>& from,std::vector<Snapshot>& to){
        if(from.empty())return;Definition next=doc_;next.visuals=from.back().visuals;next.anchors=from.back().anchors;const auto current=capture();
        try{if(commit)commit(next);}catch(const std::exception& e){if(report)report(e.what());return;}
        from.pop_back();to.push_back(current);doc_=next;selected_=-1;node_=-1;
    }
    bool chosen()const{return selected_>=0&&selected_<int(doc_.visuals.size());}
    VisualShape styled()const{VisualShape s;s.view=view_;s.kind="path";s.color=fill_;s.filled=filled_;s.stroke=line_;s.strokeWidth=width_;return s;}
    static void visible(VisualShape& s){if(!s.filled&&s.stroke<0)s.stroke=0x233746;}
    void add(VisualShape s){Definition next=doc_;next.visuals.push_back(std::move(s));if(apply(next))selected_=int(doc_.visuals.size())-1;}
    void setTool(Tool t){if(tool_==Tool::pen&&t!=Tool::pen)finishPen(false);tool_=t;node_=-1;pin_.clear();}

    void press(HWND h,int id){
        if(id>=0&&id<12){setTool(Tool(id));return;}
        if(id>=fillSwatch){
            const bool forStroke=id>=strokeSwatch;const int i=id-(forStroke?strokeSwatch:fillSwatch);long color=-1;
            if(i>0&&i<10)color=long(palette_[i-1]);
            if(i==10){static COLORREF custom[16]{};CHOOSECOLORW cc{};cc.lStructSize=sizeof(cc);cc.hwndOwner=GetAncestor(h,GA_ROOT);cc.lpCustColors=custom;cc.Flags=CC_FULLOPEN|CC_RGBINIT;cc.rgbResult=colorRef(forStroke&&line_>=0?unsigned(line_):fill_);
                if(!ChooseColorW(&cc))return;color=(long(GetRValue(cc.rgbResult))<<16)|(long(GetGValue(cc.rgbResult))<<8)|long(GetBValue(cc.rgbResult));}
            if(forStroke)line_=color;else{filled_=color>=0;if(color>=0)fill_=unsigned(color);}
            if(!chosen())return;Definition next=doc_;auto& s=next.visuals[selected_];
            const bool isLine=s.kind=="line"||s.kind=="lineup";
            if(forStroke){s.stroke=color;if(isLine&&color>=0)s.color=unsigned(color);if(s.kind!="path"&&!symbolGeometry(s)&&color>=0)s.color=unsigned(color);}
            else{s.filled=color>=0;if(color>=0)s.color=unsigned(color);}
            visible(s);apply(next);return;
        }
        if(id==thinner||id==thicker){const double delta=id==thicker?.5:-.5;width_=std::clamp((chosen()?doc_.visuals[selected_].strokeWidth:width_)+delta,.5,20.0);
            if(chosen()){Definition next=doc_;next.visuals[selected_].strokeWidth=width_;apply(next);}return;}
        if(id==undo){history(undo_,redo_);return;}
        if(id==redo){history(redo_,undo_);return;}
        if(id==snap){snap_=!snap_;return;}
        if(!chosen())return;
        if(id==edit){const auto before=capture();if(!properties)return;auto result=properties(selected_);
            if(result&&serializeVisuals(*result)!=serializeVisuals(doc_)){undo_.push_back(before);redo_.clear();doc_=*result;}return;}
        Definition next=doc_;auto& v=next.visuals;int at=selected_;
        if(id==erase){v.erase(v.begin()+at);if(apply(next)){selected_=-1;node_=-1;}return;}
        if(id==duplicate){auto s=v[at];s.x=std::min(s.x+2.5,100-s.w);s.y=std::min(s.y+2.5,100-s.h);add(s);return;}
        if(id==flipH||id==flipV){flipShape(v[at],id==flipH);apply(next);return;}
        if(id==front||id==back){const int step=id==front?1:-1;int other=at+step;while(other>=0&&other<int(v.size())&&v[other].view!=view_)other+=step;
            if(other<0||other>=int(v.size()))return;std::swap(v[at],v[other]);if(apply(next))selected_=other;}
    }

    void down(HWND h,POINT pt,bool shift){
        for(const auto& b:buttons_)if(b.id>=0&&pt.x>=b.r.left&&pt.x<b.r.right&&pt.y>=b.r.top&&pt.y<b.r.bottom){press(h,b.id);return;}
        if(pt.y<top_-4||pt.x<left_)return;
        start_=art(pt,true);mouse_=start_;draft_=doc_;last_=pt;
        auto begin=[&](Drag d){dragging_=d;SetCapture(h);};
        const auto raw=art(pt,false);
        auto pick=[&]{for(int i=int(doc_.visuals.size())-1;i>=0;--i)if(doc_.visuals[i].view==view_&&shapeContains(doc_.visuals[i],raw,5*pixel()))return i;return -1;};
        if(tool_==Tool::select){
            if(chosen())for(int i=0;i<8;++i)if(nearPoint(grip(doc_.visuals[selected_],i),pt)){grip_=i;original_=doc_.visuals[selected_];begin(Drag::resize);return;}
            selected_=pick();if(selected_>=0){original_=doc_.visuals[selected_];start_=raw;begin(Drag::move);}
        }else if(tool_==Tool::nodes){
            if(chosen()&&doc_.visuals[selected_].kind=="path"){
                const auto p=toArtboard(doc_.visuals[selected_]);original_=doc_.visuals[selected_];
                if(node_>=0&&node_<int(p.nodes.size())){const auto& n=p.nodes[node_];
                    if(!samePoint(n.out,n.p)&&nearPoint(n.out,pt)){begin(Drag::handleOut);return;}
                    if(!samePoint(n.in,n.p)&&nearPoint(n.in,pt)){begin(Drag::handleIn);return;}}
                for(int i=0;i<int(p.nodes.size());++i)if(nearPoint(p.nodes[i].p,pt)){node_=i;begin(Drag::node);return;}
            }
            selected_=pick();node_=-1;
            if(selected_>=0&&doc_.visuals[selected_].kind!="path"&&symbolGeometry(doc_.visuals[selected_])){
                Definition next=doc_;auto& s=next.visuals[selected_];
                const bool isLine=s.kind=="line"||s.kind=="lineup";
                VectorPath p=devicePath(s,float(s.x),float(s.y),float(s.w),float(s.h));
                if(isLine){s.filled=false;if(s.stroke<0)s.stroke=long(s.color);}
                fitShape(s,p);apply(next);
            }
        }else if(tool_==Tool::pen){
            if(pen_.nodes.size()>2&&nearPoint(pen_.nodes.front().p,pt)){pen_.closed=true;finishPen(true);return;}
            if(pen_.nodes.size()<maxPathNodes&&(pen_.nodes.empty()||!samePoint(pen_.nodes.back().p,start_)))pen_.nodes.push_back(corner(start_.x,start_.y));
            selected_=-1;begin(Drag::pen);
        }else if(tool_==Tool::pencil){
            stroke_={raw};ghost_=styled();ghost_.filled=false;visible(ghost_);fitShape(ghost_,{{corner(raw.x,raw.y),corner(raw.x,raw.y)},false});selected_=-1;begin(Drag::pencil);
        }else if(tool_==Tool::text){
            auto s=styled();s.kind="text";s.caption="Text";s.color=line_>=0?unsigned(line_):0x233746;s.filled=true;s.stroke=-1;s.x=std::min(start_.x,75.0);s.y=std::min(start_.y,85.0);s.w=25;s.h=15;add(s);setTool(Tool::select);
        }else if(tool_==Tool::connector){
            pin_.clear();if(view_=="basic")for(const auto& p:pins(doc_))if(nearPoint(p.at,pt,10)){pin_=p.name;begin(Drag::connector);break;}
        }else{
            ghost_=styled();ghost_.w=ghost_.h=0;ghost_.x=start_.x;ghost_.y=start_.y;ghost_.kind="line";ghost_.color=line_>=0?unsigned(line_):fill_;selected_=-1;begin(Drag::create);
        }
    }

    void move(POINT pt,bool shift,bool alt){
        const auto to=art(pt,true),raw=art(pt,false);
        if(dragging_==Drag::move){
            auto& s=draft_.visuals[selected_];double dx=raw.x-start_.x,dy=raw.y-start_.y;
            if(shift){if(std::abs(dx)>std::abs(dy))dy=0;else dx=0;}
            s.x=std::clamp(snapped(original_.x+dx),0.0,100-original_.w);s.y=std::clamp(snapped(original_.y+dy),0.0,100-original_.h);
        }else if(dragging_==Drag::resize){
            auto& s=draft_.visuals[selected_];double l=original_.x,t=original_.y,r=l+original_.w,b=t+original_.h;
            const bool west=grip_==0||grip_==6||grip_==7,east=grip_>=2&&grip_<=4,north=grip_<=2,south=grip_>=4&&grip_<=6;
            if(west)l=std::min(to.x,r-1);
            if(east)r=std::max(to.x,l+1);
            if(north)t=std::min(to.y,b-1);
            if(south)b=std::max(to.y,t+1);
            if(shift&&original_.w>0&&original_.h>0&&(west||east)&&(north||south)){
                const double k=std::min((r-l)/original_.w,(b-t)/original_.h);
                if(west)l=r-original_.w*k;else r=l+original_.w*k;
                if(north)t=b-original_.h*k;else b=t+original_.h*k;
            }
            s.x=std::max(0.0,l);s.y=std::max(0.0,t);s.w=original_.w>0||west||east?std::min(r,100.0)-s.x:0;s.h=original_.h>0||north||south?std::min(b,100.0)-s.y:0;
        }else if(dragging_==Drag::node||dragging_==Drag::handleIn||dragging_==Drag::handleOut){
            auto p=toArtboard(original_);auto& n=p.nodes[node_];
            if(dragging_==Drag::node){const double dx=to.x-n.p.x,dy=to.y-n.p.y;for(auto* v:{&n.in,&n.out})*v={roundUnit(v->x+dx),roundUnit(v->y+dy)};n.p=to;}
            else{auto& moved=dragging_==Drag::handleIn?n.in:n.out;auto& other=dragging_==Drag::handleIn?n.out:n.in;moved=raw;
                if(!alt&&!samePoint(other,n.p))other={roundUnit(2*n.p.x-raw.x),roundUnit(2*n.p.y-raw.y)};}
            fitShape(draft_.visuals[selected_],p);
        }else if(dragging_==Drag::pen&&!pen_.nodes.empty()){
            auto& n=pen_.nodes.back();
            if(std::hypot(screen(raw).x-screen(n.p).x,screen(raw).y-screen(n.p).y)>4){n.out=raw;n.in={roundUnit(2*n.p.x-raw.x),roundUnit(2*n.p.y-raw.y)};}
        }else if(dragging_==Drag::pencil){
            if(stroke_.size()<4000)stroke_.push_back(raw);
            VectorPath p;for(auto v:stroke_)p.nodes.push_back(corner(v.x,v.y));if(p.nodes.size()>1)fitShape(ghost_,p);
        }else if(dragging_==Drag::create)shape(to,shift);
        else if(dragging_==Drag::connector){
            auto v=to;for(double* c:{&v.x,&v.y}){if(*c<5)*c=0;if(*c>95)*c=100;}
            auto it=std::find_if(draft_.anchors.begin(),draft_.anchors.end(),[&](const VisualAnchor& a){return a.port==pin_;});
            VisualAnchor a{pin_,v.x,v.y,v.y};if(it==draft_.anchors.end())draft_.anchors.push_back(a);else *it=a;
        }
    }
    void shape(VisualPoint to,bool shift){
        double dx=to.x-start_.x,dy=to.y-start_.y;
        if(tool_==Tool::line){
            VisualPoint end=to;if(shift){if(std::abs(dx)>2*std::abs(dy))end.y=start_.y;else if(std::abs(dy)>2*std::abs(dx))end.x=start_.x;}
            ghost_.filled=false;ghost_.stroke=line_>=0?line_:0x233746;fitShape(ghost_,{{corner(start_.x,start_.y),corner(end.x,end.y)},false});return;
        }
        if(shift){const double aspect=double(art_.right-art_.left)/std::max(1.f,art_.bottom-art_.top);const double side=std::max(std::abs(dx),std::abs(dy)/aspect);
            dx=std::copysign(side,dx);dy=std::copysign(side*aspect,dy);}
        const double l=std::clamp(std::min(start_.x,start_.x+dx),0.0,100.0),r=std::clamp(std::max(start_.x,start_.x+dx),0.0,100.0);
        const double t=std::clamp(std::min(start_.y,start_.y+dy),0.0,100.0),b=std::clamp(std::max(start_.y,start_.y+dy),0.0,100.0);
        ghost_.filled=filled_;ghost_.color=fill_;ghost_.stroke=line_;visible(ghost_);
        if(tool_==Tool::rect||tool_==Tool::ellipse){ghost_.kind=tool_==Tool::rect?"rect":"ellipse";ghost_.path.clear();ghost_.x=l;ghost_.y=t;ghost_.w=r-l;ghost_.h=b-t;return;}
        fitShape(ghost_,tool_==Tool::rounded?roundedPath(l,t,r-l,b-t):polygonPath(l,t,r-l,b-t,sides_,tool_==Tool::star?.45:1));
    }

    void up(){
        const auto finished=dragging_;dragging_=Drag::none;
        if(finished==Drag::create){if(ghost_.w>=1||ghost_.h>=1)add(ghost_);}
        else if(finished==Drag::pencil){auto p=freehandPath(stroke_);if(p.nodes.size()>1){auto s=styled();s.filled=false;visible(s);fitShape(s,p);if(s.w>=1||s.h>=1)add(s);}}
        else if(finished!=Drag::pen&&finished!=Drag::none){
            Definition current=draft_;
            if(serializeVisuals(current)!=serializeVisuals(doc_))apply(current);
        }
    }
    void finishPen(bool keepClosed){
        if(pen_.nodes.size()>1){auto s=styled();s.filled=filled_&&(keepClosed&&pen_.closed);visible(s);fitShape(s,pen_);add(s);}
        pen_={};
    }
    void doubleClick(POINT pt){
        if(tool_==Tool::pen){finishPen(false);return;}
        if(!chosen())return;const auto& s=doc_.visuals[selected_];
        if(tool_==Tool::select){if(!symbolGeometry(s))press(nullptr,edit);else if(s.kind=="path")tool_=Tool::nodes;return;}
        if(tool_!=Tool::nodes||s.kind!="path")return;
        auto p=toArtboard(s);const int count=int(p.nodes.size());
        for(int i=0;i<count;++i)if(nearPoint(p.nodes[i].p,pt)){
            auto& n=p.nodes[i];
            if(samePoint(n.in,n.p)&&samePoint(n.out,n.p)){const auto a=p.nodes[(i+count-1)%count].p,b=p.nodes[(i+1)%count].p;const double dx=(b.x-a.x)/6,dy=(b.y-a.y)/6;
                n.in={roundUnit(n.p.x-dx),roundUnit(n.p.y-dy)};n.out={roundUnit(n.p.x+dx),roundUnit(n.p.y+dy)};}
            else n.in=n.out=n.p;
            Definition next=doc_;fitShape(next.visuals[selected_],p);if(apply(next))node_=i;return;
        }
        // Split the nearest segment with de Casteljau so its outline does not change.
        const auto raw=art(pt,false);double best=6*pixel(),bt=0;int segment=-1;
        for(int i=0;i<(p.closed?count:count-1);++i)for(int k=1;k<64;++k){const auto q=cubicPoint(p.nodes[i],p.nodes[(i+1)%count],k/64.0);const double dist=std::hypot(q.x-raw.x,q.y-raw.y);if(dist<best){best=dist;segment=i;bt=k/64.0;}}
        if(segment<0||p.nodes.size()>=maxPathNodes)return;
        auto& a=p.nodes[segment];auto& b=p.nodes[(segment+1)%count];
        const bool straight=samePoint(a.out,a.p)&&samePoint(b.in,b.p);
        auto mix=[&](VisualPoint u,VisualPoint v){return VisualPoint{roundUnit(u.x+(v.x-u.x)*bt),roundUnit(u.y+(v.y-u.y)*bt)};};
        PathNode n;
        if(straight){const auto q=mix(a.p,b.p);n={q,q,q};}
        else{const auto ab=mix(a.p,a.out),bc=mix(a.out,b.in),cd=mix(b.in,b.p),abc=mix(ab,bc),bcd=mix(bc,cd);n={mix(abc,bcd),abc,bcd};a.out=ab;b.in=cd;}
        p.nodes.insert(p.nodes.begin()+segment+1,n);Definition next=doc_;fitShape(next.visuals[selected_],p);if(apply(next))node_=segment+1;
    }
    void key(WPARAM k,bool shift){
        const bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
        if(ctrl){
            if(k=='Z')press(nullptr,shift?redo:undo);else if(k=='Y')press(nullptr,redo);else if(k=='D')press(nullptr,duplicate);
            else if(k=='C'&&chosen()){clipboard_=doc_.visuals[selected_];hasClipboard_=true;}
            else if(k=='V'&&hasClipboard_){auto s=clipboard_;s.view=view_;if(s.kind=="control"&&view_!="window")return;add(s);}
            return;
        }
        if(k==VK_ESCAPE){if(dragging_!=Drag::none){dragging_=Drag::none;ReleaseCapture();}pen_={};selected_=-1;node_=-1;pin_.clear();return;}
        if(k==VK_RETURN){if(tool_==Tool::pen)finishPen(false);return;}
        if(k==VK_BACK&&!pen_.nodes.empty()){pen_.nodes.pop_back();return;}
        if(k==VK_DELETE||k==VK_BACK){
            if(tool_==Tool::connector){Definition next=doc_;auto& a=next.anchors;auto it=std::find_if(a.begin(),a.end(),[&](const VisualAnchor& v){return v.port==pin_;});if(it!=a.end()){a.erase(it);apply(next);}return;}
            if(tool_==Tool::nodes&&chosen()&&node_>=0&&doc_.visuals[selected_].kind=="path"){auto p=toArtboard(doc_.visuals[selected_]);
                if(node_<int(p.nodes.size())&&p.nodes.size()>2){p.nodes.erase(p.nodes.begin()+node_);if(p.nodes.size()<3)p.closed=false;Definition next=doc_;fitShape(next.visuals[selected_],p);if(apply(next))node_=-1;return;}}
            press(nullptr,erase);return;
        }
        if(k==VK_OEM_6){press(nullptr,front);return;}
        if(k==VK_OEM_4){press(nullptr,back);return;}
        if((tool_==Tool::polygon||tool_==Tool::star)&&(k==VK_UP||k==VK_DOWN)){sides_=std::clamp(sides_+(k==VK_UP?1:-1),3,24);return;}
        if((k==VK_LEFT||k==VK_RIGHT||k==VK_UP||k==VK_DOWN)&&chosen()){
            const double step=shift?5:.5;Definition next=doc_;auto& s=next.visuals[selected_];
            s.x=std::clamp(s.x+(k==VK_LEFT?-step:k==VK_RIGHT?step:0),0.0,100-s.w);s.y=std::clamp(s.y+(k==VK_UP?-step:k==VK_DOWN?step:0),0.0,100-s.h);apply(next);return;
        }
        static constexpr char keys[]="VAPNLMUEGSTC";
        for(int i=0;i<12;++i)if(k==WPARAM(keys[i])){setTool(Tool(i));return;}
    }
};
}
