#include "MainWindow.h"

MainWindow::MainWindow()
{
}

void MainWindow::Draw()
{
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDocking |
                                    ImGuiWindowFlags_NoTitleBar |
                                    ImGuiWindowFlags_NoCollapse |
                                    ImGuiWindowFlags_NoResize |
                                    ImGuiWindowFlags_NoMove |
                                    ImGuiWindowFlags_NoBringToFrontOnFocus |
                                    ImGuiWindowFlags_NoNavFocus;

    const float vertical_margin = 5.0f;
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->Pos.y + vertical_margin));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x,
                                    viewport->WorkSize.y - 2 * vertical_margin + (viewport->WorkPos.y - viewport->Pos.y)));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));

    ImGui::Begin("MainDockSpaceHost", nullptr, window_flags);

    ImGuiID dockspace_id = ImGui::GetID("MainDockSpace");
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f),
                     ImGuiDockNodeFlags_PassthruCentralNode | ImGuiDockNodeFlags_NoDockingInCentralNode);

    ImGui::PopStyleVar(3);

    // ===== 上部タブ領域 =====
    ImGui::BeginChild("UpperRegion", ImVec2(0, ImGui::GetWindowHeight() * 0.60f), true);

    if (ImGui::BeginTabBar("MainTabs"))
    {
        if (ImGui::BeginTabItem("Scene"))
        {
            dsGraphWindow.Draw();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Simulation"))
        {
            settingsWindow.Draw();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Settings"))
        {
            settingsWindow.Draw();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::EndChild();

    // ===== 下部コンソール =====
    ImGui::Separator();
    ImGui::BeginChild("ConsoleRegion", ImVec2(0, 0), true);
    ImGui::TextWrapped("Console output will appear here...");
    ImGui::EndChild();

    ImGui::End();
}