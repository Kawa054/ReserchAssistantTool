#include "CreasePatternSettingsPanel.h"
#include "LengthLabel.h"
#include "BoundaryWindow.h"
#include "BoundaryDesignIO.h"
#include "LogSystem.h"
#include "imgui.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>
#ifdef __EMSCRIPTEN__
#include "BrowserFiles.h"
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#endif

namespace {
void save(const std::string& name, const std::string& contents) {
    if (contents.empty()) return;
#ifdef __EMSCRIPTEN__
    const std::string path = name;
#else
    wchar_t path[MAX_PATH]{};
    std::copy(name.begin(),name.end(),path);
    bool svg = name.find(".svg") != std::string::npos;
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFile = path;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrFilter = svg ? L"SVG (*.svg)\0*.svg\0" : L"JSON (*.json)\0*.json\0";
    dialog.lpstrDefExt = svg ? L"svg" : L"json";
    dialog.Flags = OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&dialog)) return;
#endif
    std::ofstream file(std::filesystem::path(path),std::ios::binary);
    file << contents;
    file.close();
    if (!file) { g_LogSystem.AddLog("保存に失敗しました。"); return; }
#ifdef __EMSCRIPTEN__
    DownloadBrowserFile(name.c_str());
#endif
    g_LogSystem.AddLog("保存完了  %s",name.c_str());
}

void annotations(OrigamiData& d) {
    d.foldL.resize(d.n,"U");
    d.foldR.resize(d.n,"U");
}
}

CreasePatternSettingsPanel::CreasePatternSettingsPanel(OrigamiDataManager* m) : design(m->design), manager(m) {
    data.n = 3;
    data.N = 12;
    data.l_L = data.l_R = {1.,1.,0.712417};
    data.l_M = {0.620284,std::sqrt(2.),0.620284};
    data.sigma.assign(data.n,"M");
    data.k.assign(data.n,0);
    annotations(data);
    initial = data;
    module = crease::Module::fromLengths(data);
    refresh();
    manager->UpdateData(data);
}

void CreasePatternSettingsPanel::sync() {
    const auto& current = manager->GetData();
    if (loaded != manager->LoadVersion()) {
        loaded = manager->LoadVersion();
        data = current;
        annotations(data);
        initial = data;
        previous.reset();
        selected = 0;
        pending = false;
        module = crease::Module::fromLengths(data);
        refresh();
        ++viewVersion;
    } else if (!pending && (current.N != data.N || current.s != data.s || current.mu != data.mu)) {
        data.N = current.N; data.s = current.s; data.mu = current.mu;
        refresh();
    }
}

void CreasePatternSettingsPanel::refresh() {
    unit = module.build(data,1,1);
    sheet = module.build(data,data.N,rings);
}
void CreasePatternSettingsPanel::remember() {
    if (special()) undoDesign = design;
    else previous = data;
}
void CreasePatternSettingsPanel::apply() {
    data.mu = manager->GetData().mu;
    manager->ApplyDesign(data);
    pending = false;
}
void CreasePatternSettingsPanel::modified(bool lengthsChanged) {
    if (lengthsChanged) {
        module = crease::Module::fromLengths(data);
        ++viewVersion;
    }
    selected = std::clamp(selected,0,data.n-1);
    refresh();
    pending = true;
    if (automatic) apply();
}
void CreasePatternSettingsPanel::applyGeometry() {
    module.measure(data);
    modified(false);
}
void CreasePatternSettingsPanel::changeFold(int i, crease::Side side) {
    remember();
    selected = i;
    auto& value = (side == crease::Side::M ? data.sigma : side == crease::Side::L ? data.foldL : data.foldR)[i];
    value = value=="U" ? "M" : value=="M" ? "V" : side==crease::Side::M ? "M" : "U";
    modified(false);
}
void CreasePatternSettingsPanel::saveJSON() {
    nlohmann::ordered_json j;
    j["metadata"]["description"] = "Origami Tessellation Simulation Data";
    j["parameters"] = {{"n",data.n},{"s",data.s},{"N",data.N},{"mu",data.mu}};
    j["data"] = {{"k",data.k},{"sigma",data.sigma},{"l_L",data.l_L},{"l_M",data.l_M},{"l_R",data.l_R}};
    j["creases"] = {{"L",data.foldL},{"R",data.foldR}};
    save("origami.json",j.dump(4)+"\n");
}
void CreasePatternSettingsPanel::exportSVG(bool full) {
    const auto& m = full ? sheet : unit;
    const std::string prefix = special() ? std::string(m.system)+"-" : "";
    save(prefix+(full ? "crease-pattern" : "module")+(m.reference ? "-schematic.svg" : ".svg"),m.svg());
}

void CreasePatternSettingsPanel::refreshBoundary() {
    seen = design.revision;
    crease::BoundaryPatterns patterns(design);
    unit = std::move(patterns.unit);
    sheet = std::move(patterns.sheet);
    completed = patterns.completed;
    issue = std::move(patterns.error);
}

bool CreasePatternSettingsPanel::moveJoint(int i, crease::Point point) {
    if (!crease::moveJoint(design,i,point)) return false;
    ++design.revision;
    refreshBoundary();
    return true;
}

void CreasePatternSettingsPanel::drawBoundary() {
    ImGui::PushID(design.system);
    ImGui::TextDisabled("解析と設定を共有");
    if (ImGui::Button("初期設定に戻す")) {
        remember();
        design.reset();
        ++design.revision;
        ++viewVersion;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!undoDesign);
    if (ImGui::Button("元に戻す")) {
        const auto revision = design.revision;
        design = *undoDesign;
        design.revision = revision+1;
        undoDesign.reset();
        ++viewVersion;
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!(design.tube() ? boundary::validParameters(design.maxwell) :
                                            boundary::validParameters(design.spidron)));
    if (ImGui::Button("JSON 保存",ImVec2(-1,0)))
        save(design.tube() ? "maxwell.json" : "spidron.json",boundary::serialize(design));
    ImGui::EndDisabled();
    ImGui::Separator();
    const auto before = design;
    if (DrawBoundaryInputs(design,true)) {
        undoDesign = before;
        ++design.revision;
    }
    if (seen!=design.revision) refreshBoundary();
    ImGui::Separator();
    ImGui::Text("立体の計算   %d / %d",completed,design.steps());
    if (!issue.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1,.75f,.38f,1));
        ImGui::TextWrapped("%s",issue.c_str());
        ImGui::PopStyleColor();
    }
    if (unit.error.empty()) {
        const auto& p = unit.points;
        if (design.tube() && (design.maxwell.material || !design.maxwell.offsets.empty()))
            ImGui::Text("ℓL = %.6g    ℓR = %.6g",glm::length(p[2]-p[0]),glm::length(p[2]-p[1]));
        else if (design.tube()) ImGui::Text("a = %.5g    b = %.5g",glm::length(p[2]-p[0]),glm::length(p[3]-p[2]));
        else ImGui::Text("r1 = %.5g    r2 = %.5g",glm::length(p[4]-p[0]),glm::length(p[4]-p[1]));
    }
    ImGui::PopID();
}

void CreasePatternSettingsPanel::draw() {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(4,0));
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo("##System",&design.system,"環状折り紙\0Maxwell チューブ\0スピドロン (C2)\0");
    ImGui::PopStyleVar();
    ImGui::Separator();
    if (activeSystem!=design.system || (special() && seen!=design.revision)) {
        activeSystem = design.system;
        ++viewVersion;
        undoDesign.reset();
        if (special()) refreshBoundary();
        else refresh();
    }
    if (special()) { drawBoundary(); return; }
    sync();
    if (ImGui::Checkbox("解析に自動反映",&automatic) && automatic && pending) apply();
    ImGui::SameLine();
    ImGui::BeginDisabled(!pending);
    if (ImGui::Button("反映")) apply();
    ImGui::EndDisabled();
    if (ImGui::Button("初期設定に戻す")) {
        remember();
        data = initial;
        modified(true);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!previous);
    if (ImGui::Button("元に戻す")) {
        data = *previous;
        previous.reset();
        modified(true);
    }
    ImGui::EndDisabled();
    if (ImGui::Button("JSON 保存",ImVec2(-1,0))) saveJSON();
    ImGui::Separator();
    ImGui::PushItemWidth(108);
    int n = data.n;
    if (ImGui::InputInt("段数 n",&n)) {
        remember();
        data.n = std::clamp(n,1,64);
        data.l_L.resize(data.n,1); data.l_R.resize(data.n,1); data.l_M.resize(data.n,1);
        data.k.resize(data.n,0); data.sigma.resize(data.n,"M");
        annotations(data);
        modified(true);
    }
    int N = data.N;
    if (ImGui::InputInt("周方向 N",&N)) {
        remember();
        data.N = std::clamp(N,3,512);
        modified(false);
    }
    if (ImGui::InputInt("全体のリング数",&rings)) {
        rings = std::clamp(rings,1,128);
        refresh();
        ++viewVersion;
    }
    double scale = data.s;
    if (ImGui::InputDouble("縮小率 s",&scale,0,0,"%.7g") && scale>0 && scale<=100) {
        remember(); data.s=scale; modified(false);
    }
    double height = module.pitch;
    ImGui::BeginDisabled(module.reference());
    if (ImGui::InputDouble("モジュール幅",&height,0,0,"%.7g") && height>1e-6 && height<1e6) {
        remember(); module.resizePitch(height); applyGeometry(); ++viewVersion;
    }
    ImGui::EndDisabled();
    ImGui::PopItemWidth();

    ImGui::Separator();
    focusedLength.reset();
    const float column=(ImGui::GetContentRegionAvail().x-2*ImGui::GetStyle().ItemSpacing.x)/3;
    double* values[] = {&data.l_L[selected],&data.l_M[selected],&data.l_R[selected]};
    ImGui::PushID(selected);
    for (int j=0;j<3;++j) {
        if (j) ImGui::SameLine();
        const auto side=static_cast<crease::Side>(j);
        const crease::LengthLabel label(selected,side);
        ImGui::PushID(j);
        ImGui::BeginGroup();
        const auto pos=ImGui::GetCursorScreenPos();
        ImGui::Dummy({column,ImGui::GetTextLineHeight()});
        const bool labelHovered=ImGui::IsItemHovered();
        ImGui::SetNextItemWidth(column);
        double v = *values[j];
        if (ImGui::InputDouble("##length",&v,0,0,"%.8g") && v>1e-7 && v<=1e6) {
            remember(); *values[j] = v; modified(true);
        }
        if (labelHovered || ImGui::IsItemHovered() || ImGui::IsItemActive()) focusedLength=side;
        label.draw(ImGui::GetWindowDrawList(),pos,
                   focusedLength==side ? IM_COL32(255,199,92,255) : ImGui::GetColorU32(ImGuiCol_Text));
        ImGui::EndGroup();
        ImGui::PopID();
    }
    ImGui::PopID();
    ImGui::TextDisabled("段を選択  /  M 山  V 谷  - 未指定");
    if (ImGui::BeginTable("Steps",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH,
                          ImVec2(0,std::max(116.f,ImGui::GetContentRegionAvail().y)))) {
        for (const auto* col : {"段","g","L","M (σ)","R"}) ImGui::TableSetupColumn(col);
        ImGui::TableSetupScrollFreeze(0,1);
        ImGui::TableHeadersRow();
        for (int i=0;i<data.n;++i) {
            ImGui::PushID(i);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (ImGui::Selectable(std::to_string(i).c_str(),selected==i)) selected=i;
            ImGui::TableSetColumnIndex(1);
            bool g = data.k[i] != 0;
            if (ImGui::Checkbox("##g",&g)) {
                remember(); data.k[i]=g; selected=i; modified(true);
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("ON  U1, P, U3\nOFF  P, U3, P'");
            for (int j=0;j<3;++j) {
                ImGui::TableSetColumnIndex(j+2);
                ImGui::PushID(j);
                const auto& type = (j==0 ? data.foldL : j==1 ? data.sigma : data.foldR)[i];
                ImGui::PushStyleColor(ImGuiCol_Button,type=="M" ? IM_COL32(161,51,66,255) :
                    type=="V" ? IM_COL32(29,95,179,255) : IM_COL32(68,78,91,255));
                if (ImGui::Button(type=="U" ? "-" : type.c_str(),ImVec2(-1,0)))
                    changeFold(i,static_cast<crease::Side>(j));
                ImGui::PopStyleColor();
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}
