#include "BoundaryWindow.h"
#include "ModelViewerWindow.h"
#include "SettingsWindow.h"
#include "LogSystem.h"
#include "implot.h"
#include <algorithm>
#include <cmath>

void BoundaryWindow::ShowFrame(ModelViewerWindow& viewer)
{
    if (frame == 0) {
        viewer.SetModelData({}, {});
        return;
    }
    const auto& end = result.frames[frame];
    std::vector<ModelVertex> vertices(end.vertices);
    for (size_t i=0; i<end.vertices; ++i)
        vertices[i] = {glm::vec3(result.vertices[i]),glm::vec3(0)};
    std::vector<unsigned> indices(result.indices.begin(),result.indices.begin()+end.indices);
    for (size_t i=0; i<indices.size(); i+=3) {
        const auto a = indices[i], b = indices[i+1], c = indices[i+2];
        const auto normal = glm::cross(result.vertices[b]-result.vertices[a],
                                       result.vertices[c]-result.vertices[a]);
        if (glm::length(normal) == 0) continue;
        for (auto index : {a,b,c}) vertices[index].Normal += glm::vec3(glm::normalize(normal));
    }
    for (auto& v : vertices)
        if (glm::length(v.Normal) > 0) v.Normal = glm::normalize(v.Normal);
    viewer.SetModelData(vertices,indices);
}

void BoundaryWindow::Recompute(ModelViewerWindow& viewer, bool resetCamera)
{
    playing = false;
    fitPlot = true;
    seen = design.revision;
    result = tube ? boundary::propagate(maxwell,rings) : boundary::propagate(spidron,layers);
    frame = result.completed();
    ShowFrame(viewer);
    if (resetCamera || settings.view_settings.auto_reset_camera) viewer.FrameModel(tube,tube && maxwell.material);
    if (tube && maxwell.material)
        g_LogSystem.AddLog("Maxwell  N=%d   %s   最大境界誤差 %.4g",maxwell.N,
            maxwell.anchored() ? "境界照合" : "倍精度",result.maxReplayError);
    else if (tube)
        g_LogSystem.AddLog("Maxwell  N=%d  α=%.6g deg  R=%.8g  tilt=%.8g  Wave=(%.6g, %.6g, %.6g)",
            maxwell.N,maxwell.alphaDeg,maxwell.radius,maxwell.tilt,maxwell.tiltWave,maxwell.radialWave,maxwell.heightWave);
    else
        g_LogSystem.AddLog("Spidron  s=%.6g  rotation=%.6g  θ=%.8g  I=%.8g",
            spidron.s,spidron.rotation,spidron.theta,spidron.I);
    g_LogSystem.AddLog("Step %d / %d   Faces %zu   %s",frame,tube ? rings : layers,
                       result.indices.size()/3,result.error.c_str());
}

static bool drawSides(boundary::Maxwell& p) {
    bool changed=ImGui::InputInt("セル n",&p.cell);
    p.cell=std::clamp(p.cell,0,p.N-1);
    const boundary::FlatRing flat(p);
    if (!flat.regular()) return changed;
    auto sides=flat.sides(p.cell);
    bool edited=ImGui::DragScalar("左 ℓL",ImGuiDataType_Double,&sides.x,.0001f,nullptr,nullptr,"%.7g");
    edited|=ImGui::DragScalar("右 ℓR",ImGuiDataType_Double,&sides.y,.0001f,nullptr,nullptr,"%.7g");
    if (edited) {
        const auto a=flat.at(0,p.cell),b=flat.at(1,p.cell),z=flat.at(0,p.cell+1);
        const auto axis=glm::normalize(z-a);
        const glm::dvec2 normal(axis.y,-axis.x);
        const double d=glm::length(z-a);
        const double u=(sides.x*sides.x-sides.y*sides.y+d*d)/(2*d);
        const double h2=sides.x*sides.x-u*u;
        if (sides.x>0 && sides.y>0 && h2>0 &&
            p.shiftB(a+u*axis+std::copysign(std::sqrt(h2),glm::dot(b-a,normal))*normal-b))
            changed=true;
        else ImGui::SetTooltip("この辺長では平面の三角形が作れません。");
    }
    if (!p.offsets.empty() && ImGui::Button("全セルの編集を解除")) {
        p.offsets.clear();
        changed=true;
    }
    return changed;
}

bool DrawBoundaryInputs(boundary::Design& design, bool editor)
{
    const bool tube = design.tube();
    auto& maxwell = design.maxwell;
    auto& spidron = design.spidron;
    ImGui::PushItemWidth(114);
    int& steps = design.steps();
    bool edited = ImGui::InputInt(editor ? (tube ? "リング数" : "層数") : "ステップ数", &steps);
    steps = std::clamp(steps,1,128);
    if (tube && maxwell.material) {
        ImGui::Text("非一様モジュール   N = %d",maxwell.N);
        if (!maxwell.material->checkpoints.empty() && maxwell.offsets.empty()) {
            edited|=ImGui::Checkbox("高精度境界と照合",&maxwell.replay);
            if (maxwell.replay) steps=std::min(steps,int(maxwell.material->checkpoints.size()));
        }
        if (!maxwell.anchored()) ImGui::TextDisabled("倍精度で前進計算");
        if (editor || ImGui::CollapsingHeader("左右の辺長")) edited|=drawSides(maxwell);
    } else if (tube) {
        const int before=maxwell.N;
        edited |= ImGui::InputInt("周方向 N",&maxwell.N);
        maxwell.N = std::clamp(maxwell.N,3,128);
        if (before!=maxwell.N) {
            maxwell.cell=std::min(maxwell.cell,maxwell.N-1);
            if (!maxwell.offsets.empty()) maxwell.offsets.resize(maxwell.N,glm::dvec2(0));
        }
        edited |= ImGui::InputDouble("α (deg)",&maxwell.alphaDeg,0,0,"%.5f");
        if (ImGui::CollapsingHeader("左右の辺長")) edited|=drawSides(maxwell);
        if (editor) ImGui::TextDisabled("立体の初期条件");
        edited |= ImGui::InputDouble("半径 R",&maxwell.radius,0,0,"%.8f");
        edited |= ImGui::InputDouble("傾き (rad)",&maxwell.tilt,0,0,"%.8f");
        ImGui::TextDisabled("非対称成分 (2次)");
        edited |= ImGui::InputDouble("傾きの振幅",&maxwell.tiltWave,0,0,"%.6f");
        edited |= ImGui::InputDouble("半径の振幅",&maxwell.radialWave,0,0,"%.6f");
        edited |= ImGui::InputDouble("高さの振幅",&maxwell.heightWave,0,0,"%.6f");
    } else {
        edited |= ImGui::InputDouble("縮小率 s",&spidron.s,0,0,"%.6f");
        edited |= ImGui::InputDouble("回転 (rad)",&spidron.rotation,0,0,"%.6f");
        ImGui::TextDisabled(editor ? "立体の初期条件" : "初期値 (相図クリック可)");
        edited |= ImGui::InputDouble("θ (rad)",&spidron.theta,0,0,"%.8f");
        edited |= ImGui::InputDouble("I",&spidron.I,0,0,"%.8f");
    }
    ImGui::PopItemWidth();
    return edited;
}

void BoundaryWindow::DrawParameters(bool isTube, bool changed, ModelViewerWindow& viewer)
{
    tube = isTube;
    ImGui::PushID(tube ? "Maxwell" : "Spidron");
    if (DrawBoundaryInputs(design,false)) ++design.revision;
    if (ImGui::Button("初期設定に戻す")) {
        design.reset();
        ++design.revision;
        changed = true;
    }
    if (changed || seen != design.revision) Recompute(viewer,changed);
    ImGui::SameLine();
    if (ImGui::Button("視点リセット")) viewer.FrameModel(tube,tube && maxwell.material);
    ImGui::Separator();
    ImGui::Text("計算完了  %d / %d",result.completed(),design.steps());
    if (tube && maxwell.anchored()) {
        ImGui::Text("境界誤差  %.3g",result.maxReplayError);
        if (result.closed) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(.4f,.9f,.65f,1),"閉合");
        }
    }
    if (!result.error.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1,0.69f,0.38f,1));
        ImGui::TextWrapped("%s",result.error.c_str());
        ImGui::PopStyleColor();
    }
    if (result.completed()) {
        const double delay = tube && maxwell.material ? .08 : .36;
        bool update = false;
        if (ImGui::Button(playing ? "停止" : "再生")) {
            playing = !playing;
            if (playing && frame == result.completed()) {
                frame = 1;
                update = true;
            }
            nextTime = ImGui::GetTime()+delay;
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        if (ImGui::SliderInt("##Step",&frame,1,result.completed(),"Step %d",ImGuiSliderFlags_AlwaysClamp)) {
            playing = false;
            update = true;
        }
        if (playing && ImGui::GetTime() >= nextTime) {
            frame = std::min(frame+1,result.completed());
            playing = frame < result.completed();
            nextTime = ImGui::GetTime()+delay;
            update = true;
        }
        if (update) ShowFrame(viewer);
        if (SettingsWindow::DrawViewerSettings(settings) == SettingsAction::ExportObj)
            viewer.SaveToObj(settings.export_filename);
    }
    ImGui::PopID();
}

void BoundaryWindow::DrawPlot(ModelViewerWindow& viewer)
{
    if (tube && result.frames.empty()) {
        ImGui::TextWrapped("%s",result.error.c_str());
        return;
    }
    if (fitPlot && tube) {
        double lo = result.frames[0].minD, hi = result.frames[0].maxD;
        for (const auto& f : result.frames) {
            lo = std::min(lo,f.minD);
            hi = std::max(hi,f.maxD);
        }
        const double pad = std::max(0.001,0.08*(hi-lo));
        const double dx = 0.06*std::max(1,result.completed());
        ImPlot::SetNextAxesLimits(-dx,std::max(1,result.completed())+dx,lo-pad,hi+pad,ImPlotCond_Always);
    }
    if (fitPlot && !tube) {
        double xmin = -1.6, xmax = 0.3, ymin = 0.5, ymax = 0.85;
        for (const auto& f : result.frames) {
            xmin = std::min(xmin,f.x-0.1);
            xmax = std::max(xmax,f.x+0.1);
            ymin = std::min(ymin,f.y-0.02);
            ymax = std::max(ymax,f.y+0.02);
        }
        ImPlot::SetNextAxesLimits(xmin,xmax,ymin,ymax,ImPlotCond_Always);
    }
    fitPlot = false;
    if (!ImPlot::BeginPlot(tube ? "Maxwell" : "Spidron",ImVec2(-1,-1),ImPlotFlags_NoTitle))
        return;
    ImPlot::SetupAxes(tube ? "Step" : "θ (rad)",tube ? "d = |A[n+1] - A[n]| / 2" : "I = |P2 - P0| / (2 side)");
    std::vector<double> x,y,lo,hi;
    for (const auto& f : result.frames) {
        x.push_back(f.x);
        y.push_back(f.y);
        lo.push_back(f.minD);
        hi.push_back(f.maxD);
    }
    const int count = int(x.size());
    ImPlotSpec line;
    line.Marker = ImPlotMarker_Circle;
    line.MarkerSize = 3.5f;
    if (count) {
        ImPlot::PlotLine(tube ? "Mean" : "Orbit",x.data(),y.data(),count,line);
        if (tube) {
            ImPlot::PlotLine("Min",x.data(),lo.data(),count,line);
            ImPlot::PlotLine("Max",x.data(),hi.data(),count,line);
        }
        ImPlotSpec dot;
        dot.Marker = ImPlotMarker_Circle;
        dot.MarkerSize = 6;
        dot.MarkerFillColor = ImVec4(1,0.8f,0.2f,1);
        dot.LineColor = dot.MarkerFillColor;
        ImPlot::PlotScatter("Step",&x[frame],&y[frame],1,dot);
    }
    if (ImPlot::IsPlotHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const auto point = ImPlot::GetPlotMousePos();
        if (tube && result.completed()) {
            playing = false;
            frame = int(std::clamp(std::round(point.x),1.,double(result.completed())));
            ShowFrame(viewer);
        } else if (!tube) {
            spidron.theta = point.x;
            spidron.I = point.y;
            ++design.revision;
            Recompute(viewer,false);
            fitPlot = false; // Preserve the clicked plot's zoom.
        }
    }
    ImPlot::EndPlot();
}
