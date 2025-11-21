#include "DynamicalSystemToolWindow.h"
#include "imgui_internal.h"
#include "StandardMap.h" // 不要なら削除
#include "OrigamiMap.h"  // ★ 追加: OrigamiMap を使う
#include "LogSystem.h"

// コンストラクタ
DynamicalSystemToolWindow::DynamicalSystemToolWindow(OrigamiDataManager *manager)
    : m_manager(manager)
{
    // 設定の初期値 (StandardMap用だったものは適宜変更)
    m_settings.domain_x_min = 0.100f; // Pythonコードの d_min に合わせる
    m_settings.domain_x_max = 0.800f; // Pythonコードの d_max に合わせる
    m_settings.domain_y_min = -3.14f; // -PI
    m_settings.domain_y_max = 3.14f;  // +PI

    m_settings.marker_size = 1.0f;
    // m_settings.param_n などは OrigamiData 側が優先されますが、
    // UI上の表示整合性のために合わせておくと良いです。
    // ★ DataManagerから現在のNの値を取得して、UIの初期値として設定します。
    const OrigamiData &initial_data = m_manager->GetData();
    m_settings.param_N = static_cast<float>(initial_data.N);

    m_settings.max_iterations = 200; // Pythonコードの iterations に合わせる
    m_settings.stop_on_error = true;
    m_settings.discard_on_error = true; // 途中でNaNになったら描画しない設定

    m_settings.animation_interval_ms = 60.0f;
    m_settings.current_mode = DrawMode::Grid;
    m_settings.grid_divisions_x = 15;
    m_settings.grid_divisions_y = 15;

    // ★ 力学系の実体を StandardMap から OrigamiMap に変更
    // マネージャを渡して初期化します
    m_system = std::make_unique<OrigamiMap>(m_manager);

    g_LogSystem.AddLog("OrigamiMap システムを初期化しました。");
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

        ImGui::TableSetColumnIndex(0);
        ImGui::BeginChild("ParametersChild", ImVec2(0, 0), true);
        SettingsAction action = m_settingsWindow.DrawContents(m_settings);
        ImGui::EndChild();

        ImGui::TableSetColumnIndex(1);
        std::optional<ImVec2> plot_clicked_point = m_phaseDiagramWindow.DrawContents(m_settings, m_system.get());

        ImGui::TableSetColumnIndex(2);
        ImGui::BeginChild("3DModelChild", ImVec2(0, 0), true);
        m_modelViewerWindow.DrawContents(m_settings);
        ImGui::EndChild();

        ImGui::EndTable();

        switch (action)
        {
        case SettingsAction::RunGrid:
        {
            // ★ UIで設定されたNの値をDataManagerに反映させる
            OrigamiData data = m_manager->GetData();
            data.N = static_cast<int>(m_settings.param_N); // floatからintにキャスト
            m_manager->UpdateData(data);
            g_LogSystem.AddLog("シミュレーションのモジュール数を %d に設定しました。", data.N);
        }
            RunGridSimulation(m_settings);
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

// (ヘルパー関数は変更なし)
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