#include "CreasePatternMakerWindow.h"
#include <algorithm>

CreasePatternMakerWindow::CreasePatternMakerWindow(OrigamiDataManager* manager)
    : m_settings_panel(manager), m_panel_width(320) {}

CreasePatternMakerWindow::~CreasePatternMakerWindow() = default;

void CreasePatternMakerWindow::draw() {
    auto avail = ImGui::GetContentRegionAvail();
    if (avail.x < 80 || avail.y < 40) return;
    m_panel_width = std::clamp(m_panel_width,300.f,std::max(300.f,avail.x-340));
    if (ImGui::BeginChild("SettingsPanelChild",ImVec2(m_panel_width,0),true))
        m_settings_panel.draw();
    ImGui::EndChild();
    ImGui::SameLine(0,2);
    ImGui::InvisibleButton("vsplitter",ImVec2(6,avail.y));
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (ImGui::IsItemActive()) m_panel_width += ImGui::GetIO().MouseDelta.x;
    ImGui::SameLine(0,2);
    if (ImGui::BeginChild("EditorCanvasChild",ImVec2(0,0),false,
            ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse))
        m_editor_canvas.draw(m_settings_panel);
    ImGui::EndChild();
}
