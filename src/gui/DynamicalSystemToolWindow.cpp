#include "DynamicalSystemToolWindow.h"
#include "imgui_internal.h"
#include "StandardMap.h"
#include "LogSystem.h"

// コンストラクタ: m_settings の初期化をここで行う
DynamicalSystemToolWindow::DynamicalSystemToolWindow()
{
    // ★ SettingsWindow から初期化ロジックを移動
    m_settings.domain_x_min = 0.0f;
    m_settings.domain_x_max = 6.28f; // 2*PI
    m_settings.domain_y_min = 0.0f;
    m_settings.domain_y_max = 6.28f; // 2*PI
    m_settings.marker_size = 2.0f;
    m_settings.param_d = 0.97f;
    m_settings.param_n = 10;
    m_settings.max_iterations = 200;
    m_settings.stop_on_error = true;
    m_settings.discard_on_error = false;
    m_settings.animation_interval_ms = 200.0f;
    m_settings.current_mode = DrawMode::Grid;
    m_settings.grid_divisions_x = 10;
    m_settings.grid_divisions_y = 10;

    // 力学系を初期化
    m_system = std::make_unique<StandardMap>();
    g_LogSystem.AddLog("StandardMap システムを初期化しました。");
}

void DynamicalSystemToolWindow::DrawContents()
{
    ImGuiTableFlags flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;
    if (ImGui::BeginTable("SplitView", 3, flags))
    {
        ImGui::TableSetupColumn("Parameters", ImGuiTableColumnFlags_WidthFixed, 250.0f);
        ImGui::TableSetupColumn("MainView", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("3DModelView", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();

        // --- 1列目 (Settings) ---
        ImGui::TableSetColumnIndex(0);
        ImGui::BeginChild("ParametersChild", ImVec2(0, 0), true);
        // ★ m_settings を参照で渡す
        SettingsAction action = m_settingsWindow.DrawContents(m_settings);
        ImGui::EndChild();

        // --- 2列目 (Phase Diagram) ---
        ImGui::TableSetColumnIndex(1);
        // ★ m_settings を参照で渡す
        std::optional<ImVec2> plot_clicked_point = m_phaseDiagramWindow.DrawContents(m_settings, m_system.get());

        // --- 3列目 (3D Model Viewer) ---
        ImGui::TableSetColumnIndex(2);
        ImGui::BeginChild("3DModelChild", ImVec2(0, 0), true);
        // ★ m_settings を const参照で渡す
        m_modelViewerWindow.DrawContents(m_settings);
        ImGui::EndChild();

        ImGui::EndTable();

        // === イベントの処理 ===
        switch (action)
        {
        case SettingsAction::RunGrid:
            RunGridSimulation(m_settings); // ★ メンバー変数を渡す
            break;
        case SettingsAction::ClearGrid:
            m_phaseDiagramWindow.ClearAllOrbits();
            g_LogSystem.AddLog("静的軌道をクリアしました。");
            break;
        case SettingsAction::None:
        default:
            break;
        }

        if (m_settings.current_mode == DrawMode::Click && plot_clicked_point.has_value())
        {
            StartClickAnimation(plot_clicked_point.value());
        }
    }
}

// ★ --- ヘルパー関数の「定義」 (これが無いとエラーになる) --- ★

void DynamicalSystemToolWindow::RunGridSimulation(const DiagramSettings &settings)
{
    if (!m_system)
        return;
    m_phaseDiagramWindow.ClearAllOrbits();
    const float dx = (settings.domain_x_max - settings.domain_x_min) / (float)settings.grid_divisions_x;
    const float dy = (settings.domain_y_max - settings.domain_y_min) / (float)settings.grid_divisions_y;
    int orbit_count = 0;
    for (int i = 0; i <= settings.grid_divisions_x; ++i)
    {
        for (int j = 0; j <= settings.grid_divisions_y; ++j)
        {
            ImVec2 initial_point = ImVec2(
                settings.domain_x_min + i * dx,
                settings.domain_y_min + j * dy);
            Orbit orbit = m_system->generateOrbit(initial_point, settings);
            m_phaseDiagramWindow.AddStaticOrbit(orbit, orbit_count++);
        }
    }
}

void DynamicalSystemToolWindow::StartClickAnimation(ImVec2 initial_point)
{
    m_phaseDiagramWindow.ClearAllOrbits();
    g_LogSystem.AddLog("クリック軌道 (%.3f, %.3f) のアニメーションを開始...", initial_point.x, initial_point.y);
    m_phaseDiagramWindow.StartAnimatingOrbit(initial_point);
}