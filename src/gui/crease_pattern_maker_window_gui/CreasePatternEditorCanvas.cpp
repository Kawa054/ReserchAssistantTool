#include "CreasePatternEditorCanvas.h"
#include "LengthLabel.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace {
ImU32 ink(char c) {
    if (c=='M') return IM_COL32(218,47,65,255);
    if (c=='V') return IM_COL32(23,99,207,255);
    if (c=='B') return IM_COL32(25,35,49,255);
    return IM_COL32(126,139,155,255);
}
const char* foldName(char c) {
    return c=='M' ? "山折り" : c=='V' ? "谷折り" : c=='B' ? "外周" : "未指定";
}
float distance(ImVec2 a, ImVec2 b) { return std::hypot(a.x-b.x,a.y-b.y); }
ImVec2 between(ImVec2 a,ImVec2 b,float t) { return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t}; }
float edgeDistance(ImVec2 p,ImVec2 a,ImVec2 b) {
    float dx=b.x-a.x,dy=b.y-a.y;
    float t=((p.x-a.x)*dx+(p.y-a.y)*dy)/std::max(1e-9f,dx*dx+dy*dy);
    return distance(p,between(a,b,std::clamp(t,0.f,1.f)));
}
void line(ImDrawList* draw,ImVec2 a,ImVec2 b,char type,float w) {
    float len=distance(a,b);
    if (type!='V' || len<7) { draw->AddLine(a,b,ink(type),w); return; }
    int count = std::clamp(int(len/(w*6)),2,150);
    for (int i=0;i<count;++i)
        draw->AddLine(between(a,b,float(i)/count),between(a,b,(i+.66f)/count),ink(type),w);
}

struct Badge {
    int edge;
    ImVec2 min,max;
    bool contains(ImVec2 p,float margin=0) const {
        return p.x>=min.x-margin && p.x<=max.x+margin && p.y>=min.y-margin && p.y<=max.y+margin;
    }
};

std::vector<Badge> placeLabels(const crease::Pattern& pattern,const std::vector<ImVec2>& pts,
                               ImVec2 lo,ImVec2 hi,int selected) {
    std::vector<Badge> placed;
    // Give the selected step first choice of space. Labels never cover a joint.
    for (bool priority : {true,false}) {
        for (int i=0;i<int(pattern.edges.size());++i) {
            const auto& edge=pattern.edges[i];
            if ((edge.step==selected)!=priority) continue;
            const crease::LengthLabel label(edge);
            float w=label.width*.5f+5, h=label.size*.5f+3;
            for (float t : {.5f,.35f,.65f,.2f,.8f}) {
                const auto pos=between(pts[edge.a],pts[edge.b],t);
                Badge b{i,{pos.x-w,pos.y-h},{pos.x+w,pos.y+h}};
                if (b.min.x<lo.x || b.min.y<lo.y || b.max.x>hi.x || b.max.y>hi.y) continue;
                if (std::any_of(pts.begin(),pts.end(),[&](ImVec2 p){return b.contains(p,8);})) continue;
                if (std::any_of(placed.begin(),placed.end(),[&](const Badge& other){
                    return b.min.x<other.max.x+4 && b.max.x>other.min.x-4 &&
                           b.min.y<other.max.y+4 && b.max.y>other.min.y-4;
                })) continue;
                placed.push_back(b);
                break;
            }
        }
    }
    return placed;
}
}

void CreasePatternEditorCanvas::draw(CreasePatternSettingsPanel& e) {
    if (e.viewVersion!=version) {
        version=e.viewVersion;
        cameras[0]={}; cameras[1]={};
        dragging=-1;
        blocked=false;
    }
    const float width=ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(145);
    if (ImGui::Combo("##View",&layout,"並べて表示\0単一モジュール\0全体の折り目\0")) dragging=-1;
    ImGui::SameLine();
    if (ImGui::Button("表示リセット")) { cameras[0]={}; cameras[1]={}; }
    ImGui::SameLine();
    ImGui::Checkbox("辺の記号",&showLabels);
    if (width>660) ImGui::SameLine(width-304);
    ImGui::BeginDisabled(!e.unit.error.empty());
    if (ImGui::Button("単一モジュール SVG",ImVec2(158,0))) e.exportSVG(false);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!e.sheet.error.empty());
    if (ImGui::Button("全体の折り目 SVG",ImVec2(138,0))) e.exportSVG(true);
    ImGui::EndDisabled();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(1,.4f,.45f,1),"山折り M");
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(.36f,.68f,1,1),"谷折り V (破線)");
    ImGui::SameLine();
    ImGui::TextDisabled(e.special() ? "未確定は灰色" : "未指定は灰色");
    ImGui::SameLine();
    if (e.special()) {
        ImGui::TextUnformatted("立体の二面角から山谷を判定");
        ImGui::TextUnformatted(e.design.tube() ?
            (e.design.maxwell.material ? "左の丸をドラッグして左右の辺長を変更   /   編集後は初期境界から倍精度で計算" :
            "左の丸で左右の辺長、中央の丸で α を調整   /   ホイールで拡大   /   右ドラッグで移動") :
            "内側の頂点をドラッグして縮小率と回転を調整   /   ホイールで拡大   /   右ドラッグで移動");
    } else ImGui::Text("段 %d   %s",e.selected,e.data.k[e.selected] ? "g ON   (U1, P, U3)" : "g OFF   (P, U3, P')");
    if (!e.special() && e.module.reference()) {
        if (e.module.periodic) {
            if (ImGui::Button("図の辺長を採用")) {
                e.remember();
                e.module.error=0;
                e.applyGeometry();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("図の寸法から全段の L, M, R を再計算します。");
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1,.76f,.34f,1),"参考図  /  指定辺長との最大差 %.3g %%   採用後に頂点を編集できます。",e.module.error*100);
        } else ImGui::TextColored(ImVec4(1,.76f,.34f,1),"参考図  /  全段 g ON では同じ側だけが進みます。周期接続には g OFF の段が必要です。");
    } else if (e.sheet.reference) {
        ImGui::TextColored(ImVec4(1,.76f,.34f,1),"全体は参考図  /  s が 1 以外のときも同じ幅で接続を表示します。");
    } else if (!e.special()) {
        ImGui::TextUnformatted("頂点ドラッグで変形   /   辺クリックで山谷を変更   /   ホイールで拡大   /   右ドラッグで移動");
    }
    const float h=ImGui::GetContentRegionAvail().y;
    if (h<70) return;
    bool split=layout==0;
    if (layout!=2) drawPattern(e,false,{split ? (width-8)*.53f : width,h});
    if (split) ImGui::SameLine();
    if (layout!=1) drawPattern(e,true,{ImGui::GetContentRegionAvail().x,h});
}

void CreasePatternEditorCanvas::drawPattern(CreasePatternSettingsPanel& e,bool full,ImVec2 size) {
    using crease::Point;
    auto& cam=cameras[full];
    auto& pattern=full ? e.sheet : e.unit;
    const ImVec2 start=ImGui::GetCursorScreenPos();
    const ImVec2 lo(start.x,start.y+28),hi(start.x+size.x,start.y+size.y);
    const ImVec2 center=between(lo,hi,.5f);
    const auto& io=ImGui::GetIO();
    const ImVec2 mouse=io.MousePos;
    ImGui::InvisibleButton(full ? "##Sheet" : "##Module",size,
        ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight|ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered=ImGui::IsItemHovered() && mouse.y>=lo.y;
    const bool active=ImGui::IsItemActive();
    ImDrawList* draw=ImGui::GetWindowDrawList();
    char title[150];
    if (e.special() && e.design.tube()) {
        if (full) std::snprintf(title,sizeof(title),"全体の折り目    N = %d    リング数 %d",e.design.maxwell.N,e.design.rings);
        else std::snprintf(title,sizeof(title),"単一モジュール    セル %d    6段",e.design.maxwell.cell);
    } else if (e.special()) {
        if (full) std::snprintf(title,sizeof(title),"全体の折り目    %d層",e.design.layers);
        else std::snprintf(title,sizeof(title),"単一モジュール    1層    s = %.4f    回転 %.4f rad",e.design.spidron.s,e.design.spidron.rotation);
    } else if (full) std::snprintf(title,sizeof(title),"全体の折り目    N = %d    リング数 %d%s",e.data.N,e.rings,pattern.reference ? "   /   参考図" : "");
    else std::snprintf(title,sizeof(title),"単一モジュール    n = %d%s",e.data.n,pattern.reference ? "   /   参考図" : "");
    draw->AddText({start.x+4,start.y+4},IM_COL32(222,229,239,255),title);
    draw->AddRectFilled(lo,hi,IM_COL32(229,234,240,255),4);
    if (!pattern.error.empty()) {
        draw->AddText({lo.x+12,center.y},ink('M'),pattern.error.c_str());
        return;
    }
    const auto extent=pattern.hi-pattern.lo;
    Point origin=(pattern.hi+pattern.lo)*.5;
    double scale=std::max(1e-12,std::min(std::max(10.f,size.x-56)/extent.x,std::max(10.f,size.y-84)/extent.y))*cam.zoom;
    if (active && (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle))) {
        cam.pan.x+=io.MouseDelta.x; cam.pan.y+=io.MouseDelta.y;
    }
    if (hovered && io.MouseWheel && dragging<0) {
        double z=std::clamp(cam.zoom*std::pow(1.13,io.MouseWheel),0.12,32.);
        double f=z/cam.zoom;
        cam.pan.x+=(mouse.x-center.x-cam.pan.x)*(1-f);
        cam.pan.y+=(mouse.y-center.y-cam.pan.y)*(1-f);
        cam.zoom=z; scale*=f;
    }
    if (!full && dragging>=0) {
        scale=dragScale; origin=dragOrigin;
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left,1.f)) {
            const Point delta=Point(mouse.x-mouseStart.x,mouse.y-mouseStart.y)/scale;
            if (e.special()) blocked=!e.moveJoint(dragging,jointStart+delta);
            else {
                auto trial=original;
                blocked=!trial.move(dragging,delta);
                if (!blocked) {
                    e.module=std::move(trial);
                    e.applyGeometry();
                }
            }
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            // Keep the drawn point under the cursor when the bounds have changed.
            const auto newExtent=pattern.hi-pattern.lo;
            const auto newOrigin=(pattern.hi+pattern.lo)*.5;
            const double fit=std::max(1e-12,std::min(std::max(10.f,size.x-56)/newExtent.x,
                                                    std::max(10.f,size.y-84)/newExtent.y));
            cam.zoom=scale/fit;
            cam.pan.x+=float((newOrigin.x-origin.x)*scale);
            cam.pan.y+=float((newOrigin.y-origin.y)*scale);
            origin=newOrigin;
            dragging=-1; blocked=false;
        }
    }
    const auto screen=[&](Point p) {
        return ImVec2(float(center.x+cam.pan.x+(p.x-origin.x)*scale),float(center.y+cam.pan.y+(p.y-origin.y)*scale));
    };
    std::vector<ImVec2> pts;
    pts.reserve(pattern.points.size());
    for (Point p:pattern.points) pts.push_back(screen(p));
    const bool editable=!full && !e.module.reference();
    std::vector<std::pair<int,ImVec2>> handles;
    if (!full && e.special()) {
        if (e.design.tube()) {
            handles.emplace_back(2,pts[2]);
            if (!e.design.maxwell.material) handles.emplace_back(6,pts[6]);
        }
        else for (int i=4;i<8;++i) handles.emplace_back(i,pts[i]);
    } else if (editable) {
        for (int i=0;i<int(e.module.p.size());++i) {
            Point p=e.module.p[i];
            handles.emplace_back(i,screen(p));
            if (i==0 || (i>=2 && !e.module.replaceB[i-2]))
                handles.emplace_back(i,screen(p+Point(0,e.module.pitch)));
        }
    }
    const bool click=hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    float best=11;
    int handle=-1;
    for (const auto& [id,pos]:handles) {
        const float d=distance(mouse,pos);
        if (hovered && d<best) { handle=id; best=d; }
    }
    if (handle>=0 && click) {
        e.remember();
        dragging=handle; mouseStart=mouse; original=e.module;
        dragScale=scale; dragOrigin=origin;
        if (e.special()) jointStart=pattern.points[handle];
        else if (handle>=2) e.selected=handle-2;
    }
    draw->PushClipRect(lo,hi,true);
    for (auto face:pattern.faces)
        draw->AddTriangleFilled(pts[face[0]],pts[face[1]],pts[face[2]],IM_COL32(255,255,255,255));
    const auto labels=(!full && showLabels) ? placeLabels(pattern,pts,lo,hi,e.selected) : std::vector<Badge>{};
    best=6;
    int hot=-1;
    if (hovered && dragging<0 && handle<0) {
        for (int i=0;i<int(pattern.edges.size());++i) {
            const auto& edge=pattern.edges[i];
            const float d=edgeDistance(mouse,pts[edge.a],pts[edge.b]);
            if (d<best) { best=d; hot=i; }
        }
        for (const auto& badge:labels) if (badge.contains(mouse)) hot=badge.edge;
    }
    auto highlighted=[&](const crease::Edge& edge) {
        if (e.special()) {
            if (hot<0) return false;
            const auto& selected=pattern.edges[hot];
            if (!edge.label || !selected.label) return edge.side==selected.side && edge.step==selected.step;
            return std::string_view(edge.label)==selected.label;
        }
        if (hot>=0)
            return edge.step==pattern.edges[hot].step && edge.side==pattern.edges[hot].side;
        return edge.step==e.selected && (!e.focusedLength || e.focusedLength==edge.side);
    };
    const float pen=full ? std::clamp(float(scale*(e.special() ? 1.4 : e.module.pitch)/28.),.7f,2.f) : 2.4f;
    for (int i=0;i<int(pattern.edges.size());++i) {
        const auto& edge=pattern.edges[i];
        const auto u=pts[edge.a],v=pts[edge.b];
        if (std::max(u.x,v.x)<lo.x || std::min(u.x,v.x)>hi.x ||
            std::max(u.y,v.y)<lo.y || std::min(u.y,v.y)>hi.y) continue;
        if (!full && highlighted(edge))
            draw->AddLine(u,v,IM_COL32(255,188,68,150),9);
        line(draw,u,v,edge.fold,pen+(i==hot ? 2.f : 0.f));
    }
    for (const auto& b:labels) {
        const auto& edge=pattern.edges[b.edge];
        const bool activeLabel=highlighted(edge);
        const crease::LengthLabel label(edge);
        draw->AddRectFilled(b.min,b.max,activeLabel ? IM_COL32(255,231,174,255) : IM_COL32(255,255,255,247),4);
        label.draw(draw,{b.min.x+5,b.min.y+3},edge.fold=='U' ? IM_COL32(66,82,105,255) : ink(edge.fold));
    }
    for (const auto& [id,pos]:handles) {
        draw->AddCircleFilled(pos,e.special() ? 8 : 6,IM_COL32(34,53,80,255));
        draw->AddCircleFilled(pos,e.special() ? 5 : 4,e.special() || id==handle || id==dragging ? IM_COL32(255,188,68,255) : IM_COL32(247,251,255,255));
    }
    draw->PopClipRect();
    if (handle>=0 || dragging>=0) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (!full && blocked) ImGui::SetTooltip("面が反転する位置には移動できません。");
    if (hot>=0) {
        const auto edge=pattern.edges[hot];
        const double len=glm::length(pattern.points[edge.a]-pattern.points[edge.b]);
        if (e.special()) {
            ImGui::SetTooltip("%s   %.8g    %s",edge.label ? edge.label : "辺長",len,edge.fold=='U' ? "未確定" : foldName(edge.fold));
            return;
        }
        const double target=(edge.side==crease::Side::L ? e.data.l_L :
                             edge.side==crease::Side::M ? e.data.l_M : e.data.l_R)[edge.step];
        if (ImGui::BeginTooltip()) {
            const crease::LengthLabel label(edge.step,edge.side);
            label.draw(ImGui::GetWindowDrawList(),ImGui::GetCursorScreenPos(),ImGui::GetColorU32(ImGuiCol_Text));
            ImGui::Dummy({label.width,label.size});
            ImGui::SameLine();
            ImGui::Text("= %.8g    %s",target,foldName(edge.fold));
            if (pattern.reference) ImGui::TextDisabled("参考図の辺長  %.8g",len);
            ImGui::EndTooltip();
        }
        if (edge.fold!='B') {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (click) e.changeFold(edge.step,edge.side);
        }
    }
}
