#pragma once
#include "Progress.h"
#include <cmath>
#include <array>
#include <cctype>

namespace trees {
constexpr int glyphWidth(char c) {
    if (std::string_view("!',.:;i|").find(c)!=std::string_view::npos) return 2;
    if (c=='\x60' || c=='l') return 3;
    if (std::string_view(" \"()*I[]t{}").find(c)!=std::string_view::npos) return 4;
    if (std::string_view("<>fk").find(c)!=std::string_view::npos) return 5;
    return c=='@' || c=='~' ? 7 : 6;
}
constexpr int widthOf(std::string_view text) {
    int width=0;
    for (char c:text) width+=glyphWidth(c);
    return width;
}
template<class Emit> void wrap(std::string_view text,int width, Emit emit) {
    while (!text.empty()) {
        size_t i=0,split=std::string_view::npos;
        int used=0;
        while (i<text.size() && text[i]!='\n') {
            if (text[i]==' ') split=i;
            used+=glyphWidth(text[i]);
            if (used>width) {
                i=split==std::string_view::npos?std::max<size_t>(1,i):split;
                break;
            }
            ++i;
        }
        emit(text.substr(0,i));
        text.remove_prefix(i);
        if (!text.empty() && (text[0]==' ' || text[0]=='\n')) text.remove_prefix(1);
    }
}
template<class Emit> void costs(std::string_view id,Emit emit) {
    if (id=="guard" || id=="parrying" || id=="impact_guard") emit(32,"Impact x guard penalty");
    else if (id=="emergency_escape") emit(42,"5.0s");
    else if (id=="endurance") {emit(42,"12s");emit(32,"30% of current stamina");}
    else if (id=="forbidden_strength") emit(22,"Stamina requirement");
    else if (id=="hypervitality") emit(32,"20% of weapon charge");
    else if (id=="meteor_slam") emit(32,"Fall damage");
    else if (id=="phantom_ascent") emit(42,"0.2s");
}
struct Category { char const* key; int dx,dy; };
constexpr Category category(std::string_view id) {
    if (id=="roll" || id=="step") return {"dodge",3,6};
    if (id=="parrying" || id=="guard" || id=="impact_guard") return {"guard",3,7};
    if (id=="revelation" || id=="meteor_slam") return {"identity",6,6};
    if (id=="phantom_ascent" || id=="demolition_leap") return {"mover",5,5};
    return {"passive",3,3};
}
constexpr std::string_view key(int i) { return std::string_view(nodes[i].skill).substr(10); }
struct View {
    float left=44, top=34;
};
struct Panel {
    int page=0, detail=-1, zoom=0;
    float width=0,height=0,x=0,y=0,guiScale=1;
    std::array<View,2> views{};
    bool dragging=false,selecting=false;
    int cooldown=0, blocked=0;
    std::array<int,3> passives{-1,-1,-1};
    std::array<int,3> wait{};
    bool canChoose(int slot) const {
        return slot>=1 && slot<=3 && wait[slot-1]==0;
    }
    int slotAt() const {
        auto k=std::min({1.f,width/390.f,height/284.f});
        for (int i=0;i<3;++i)
            if (over(width/2+(-84.f+60*i)*k,height/2-40*k,48*k,48*k)) return i+1;
        return 0;
    }
    void back() {
        if (selecting) selecting=false;
        else detail=-1;
        cooldown=blocked=0;
    }
    Progress progress;
    uint32_t equipped{};
    int64_t experience{};
    float drawScale=1.f;
    void resize(float w,float h,float nativeScale) {
        // Keep the HUD settings untouched. Give tree text a two-pixel
        // baseline when the viewport can fit the entire skill book.
        float physicalW=w*nativeScale, physicalH=h*nativeScale;
        guiScale=physicalW>=780 && physicalH>=568 ? std::max(2.f,nativeScale) : nativeScale;
        drawScale=guiScale/nativeScale;
        float nextW=w/drawScale, nextH=h/drawScale;
        if (width!=nextW || height!=nextH) {
            width=nextW; height=nextH;
            x=width/2; y=height/2;
            zoom=0; dragging=false; views={};
        }
    }
    float fitPixels() const {
        // The two pages share a zoom. Include the outer node frames and
        // the AP badges so the last row is reachable before the first pan.
        constexpr auto extents=[]{
            std::array<int,2> result{};
            for (auto const& node:nodes) {
                result[0]=std::max(result[0],node.x+26);
                result[1]=std::max(result[1],node.y+26);
            }
            return result;
        }();
        float fit=std::min((width-44)*guiScale/extents[0],(height-34)*guiScale/extents[1]);
        return std::clamp(std::floor(fit*4)/4,1.f,6.f);
    }
    float scale() const { return (zoom?float(zoom):fitPixels())/guiScale; }
    void zoomBy(int delta) {
        float current=scale()*guiScale;
        int target=delta>0 ? int(std::floor(current))+1 : int(std::ceil(current))-1;
        zoom=std::clamp(target,1,6);
    }
    bool over(float x1,float y1,float w,float h) const {return x>=x1 && x<x1+w && y>=y1 && y<y1+h;}
    float buttonX() const { return 53.f+widthOf(pages[page].name); }
    bool overAction() const {
        float s=std::min({1.f,width/390.f,height/284.f});
        return over(width/2+54*s,height/2+90*s,67*s,21*s);
    }
    int hovered() const {
        if (x<44 || y<34 || detail>=0) return -1;
        auto off=views[page];
        float z=scale();
        for (int i=0;i<count;++i) {
            auto const& n=nodes[i];
            if (n.page==page && over(off.left+(n.x-16)*z,off.top+(n.y-16)*z,32*z,32*z)) return i;
        }
        return -1;
    }
    void focus(int i) {
        if (i<0 || i>=count) return;
        auto origin=nodes[i].origin;
        if (origin!=i) {
            auto const& n=nodes[origin];
            page=n.page;
            views[page]={width/2-n.x*scale(),height/2-n.y*scale()};
        } else detail=i;
        dragging=false;
    }
    void move(float dx,float dy) {
        if (dragging && detail<0) {
            views[page].left+=dx;
            views[page].top+=dy;
        }
        x=std::clamp(x+dx,0.f,width);
        y=std::clamp(y+dy,0.f,height);
    }
};
} // namespace trees
