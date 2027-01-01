#include "DynamicalSystemToolWindow.h"
#include "imgui_internal.h"
#include "OrigamiMap.h"
#include "LogSystem.h"
#include <cmath>

// コンストラクタ
DynamicalSystemToolWindow::DynamicalSystemToolWindow(OrigamiDataManager *manager)
    : m_modelViewerWindow(manager), m_boundary(manager->design), m_manager(manager)
{
    // 設定の初期値
    m_settings.domain_x_min = -3.14f;
    m_settings.domain_x_max = 3.14f;
    m_settings.domain_y_min = 0.0f;
    m_settings.domain_y_max = 1.0f;

    m_settings.marker_size = 1.0f;

    const OrigamiData &initial_data = m_manager->GetData();
    m_settings.param_N = initial_data.N;
    m_settings.param_s = initial_data.s;
    m_settings.param_mu = initial_data.mu;

    m_settings.max_iterations = 20;
    m_settings.stop_on_error = true;
    m_settings.discard_on_error = true;
    m_settings.stop_modeling_on_error = true;
    m_settings.allow_negative_values = false;

    m_settings.animation_interval_ms = 60.0f;
    m_settings.current_mode = DrawMode::Grid;
    m_settings.grid_divisions_x = 15;
    m_settings.grid_divisions_y = 15;

    m_system = std::make_unique<OrigamiMap>(m_manager);

    g_LogSystem.AddLog("OrigamiMap システムを初期化しました。");
}

void DynamicalSystemToolWindow::DrawContents()
{
    // データロード等を検知して設定に反映
    if (m_loadVersion != m_manager->LoadVersion() || m_editVersion != m_manager->EditVersion())
    {
        const bool edited = m_editVersion != m_manager->EditVersion();
        m_editVersion = m_manager->EditVersion();
        m_loadVersion = m_manager->LoadVersion();
        m_renderedSystem = 0;
        m_phaseDiagramWindow.ClearAllOrbits();
        m_modelViewerWindow.StopAnimation();
        m_modelViewerWindow.SetModelData({}, {});
        const OrigamiData &data = m_manager->GetData();
        m_settings.param_N = static_cast<float>(data.N);
        m_settings.param_s = data.s;
        m_settings.param_mu = data.mu;

        bool is_symmetric = true;
        for (int i = 0; i < data.n; ++i)
        {
            if (std::abs(data.l_L[i] - data.l_R[i]) > 1e-6)
            {
                is_symmetric = false;
                break;
            }
        }

        g_LogSystem.AddLog("%s  N=%d, s=%.4f, mu=%.4f", edited ? "折り目を反映" : "データロード", data.N, data.s, data.mu);
        if (is_symmetric)
        {
            g_LogSystem.AddLog("読み込まれたシステムは【対称系】です。");
        }
        else
        {
            g_LogSystem.AddLog("読み込まれたシステムは【非対称系】です。");
        }
    }

    ImGuiTableFlags flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;
    if (ImGui::BeginTable("SplitView", 3, flags))
    {
        ImGui::TableSetupColumn("Parameters", ImGuiTableColumnFlags_WidthFixed, 250.0f);
        ImGui::TableSetupColumn("MainView", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("3DModelView", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();

        ImGui::TableSetColumnIndex(0);
        ImGui::BeginChild("ParametersChild", ImVec2(0, 0), true);
        ImGui::SetNextItemWidth(-1);
        int& selected = m_manager->design.system;
        ImGui::Combo("##System", &selected,
            "環状折り紙\0Maxwell チューブ\0スピドロン (C2)\0");
        const bool changed = selected != m_renderedSystem;
        m_renderedSystem = selected;
        if (changed) {
            m_phaseDiagramWindow.ClearAllOrbits();
            m_modelViewerWindow.StopAnimation();
            m_modelViewerWindow.SetModelData({}, {});
        }
        if (selected != 0) {
            m_boundary.DrawParameters(selected == 1, changed, m_modelViewerWindow);
            ImGui::EndChild();
            ImGui::TableSetColumnIndex(1);
            m_boundary.DrawPlot(m_modelViewerWindow);
            ImGui::TableSetColumnIndex(2);
            ImGui::BeginChild("3DModelChild", ImVec2(0, 0), true);
            m_modelViewerWindow.DrawContents(m_boundary.settings,false);
            ImGui::EndChild();
            ImGui::EndTable();
            return;
        }
        SettingsAction action = m_settingsWindow.DrawContents(m_settings);
        ImGui::EndChild();

        // パラメータ(N, s, mu)がUIで変更されたら、即座にデータマネージャに反映する
        OrigamiData current_data = m_manager->GetData();
        bool param_changed = false;
        if (static_cast<int>(m_settings.param_N) != current_data.N)
        {
            current_data.N = static_cast<int>(m_settings.param_N);
            param_changed = true;
        }
        if (m_settings.param_s != current_data.s)
        {
            current_data.s = m_settings.param_s;
            param_changed = true;
        }
        if (m_settings.param_mu != current_data.mu)
        {
            current_data.mu = m_settings.param_mu;
            param_changed = true;
        }

        if (param_changed)
        {
            m_phaseDiagramWindow.ClearAllOrbits();
            m_modelViewerWindow.StopAnimation();
            m_modelViewerWindow.SetModelData({}, {});
            m_manager->UpdateData(current_data);
            g_LogSystem.AddLog("パラメータ変更: N=%d, s=%.4f, mu=%.4f", current_data.N, current_data.s, current_data.mu);
        }

        ImGui::TableSetColumnIndex(1);
        std::optional<ImVec2> plot_clicked_point = m_phaseDiagramWindow.DrawContents(m_settings, m_system.get());

        if (m_phaseDiagramWindow.ConsumeAnimationErrorFlag())
        {
            if (m_settings.stop_modeling_on_error)
            {
                m_modelViewerWindow.StopAnimation();
                g_LogSystem.AddLog("相図計算エラーのため、モデリングを停止しました。");
            }
        }

        ImGui::TableSetColumnIndex(2);
        ImGui::BeginChild("3DModelChild", ImVec2(0, 0), true);
        m_modelViewerWindow.DrawContents(m_settings);
        ImGui::EndChild();

        ImGui::EndTable();

        switch (action)
        {
        case SettingsAction::RunGrid:
        {
            OrigamiData data = m_manager->GetData();
            data.N = m_settings.param_N;
            m_manager->UpdateData(data);
            g_LogSystem.AddLog("シミュレーションのモジュール数を %d に設定しました。", data.N);
        }
            RunGridSimulation(m_settings);
            break;
        case SettingsAction::ClearGrid:
            m_phaseDiagramWindow.ClearAllOrbits();
            g_LogSystem.AddLog("静的軌道をクリアしました。");
            break;
        case SettingsAction::ExportObj:
            m_modelViewerWindow.SaveToObj(m_settings.export_filename);
            break;
        case SettingsAction::StopModeling:
            m_modelViewerWindow.StopAnimation();
            g_LogSystem.AddLog("モデリングを停止しました。");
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

void DynamicalSystemToolWindow::RunGridSimulation(const DiagramSettings &settings)
{
    if (!m_system)
        return;
#ifdef __EMSCRIPTEN__
    const double points = (1.0 + settings.grid_divisions_x) * (1.0 + settings.grid_divisions_y) * settings.max_iterations;
    if (points > 500000 || points * m_manager->GetData().n > 3000000) {
        g_LogSystem.AddLog("Web: grid too large. Reduce XY divisions or iterations.");
        return;
    }
#endif
    m_phaseDiagramWindow.ClearAllOrbits();
    const float dx = (settings.domain_x_max - settings.domain_x_min) / (float)settings.grid_divisions_x;
    const float dy = (settings.domain_y_max - settings.domain_y_min) / (float)settings.grid_divisions_y;
    int orbit_count = 0;
    for (int i = 0; i <= settings.grid_divisions_x; ++i)
    {
        for (int j = 0; j <= settings.grid_divisions_y; ++j)
        {
            ImVec2 initial_point_ui = ImVec2(
                settings.domain_x_min + i * dx,
                settings.domain_y_min + j * dy);

            // 計算エンジンには (d, rho) = (I, theta) の順で渡す必要があるため入れ替える
            ImVec2 initial_point_calc(initial_point_ui.y, initial_point_ui.x);
            Orbit orbit = m_system->generateOrbit(initial_point_calc, settings);

            // 結果は (d, rho) で返ってくるので、UI表示用 (theta, I) = (rho, d) に入れ替える
            std::swap(orbit.x_data, orbit.y_data);
            m_phaseDiagramWindow.AddStaticOrbit(orbit, orbit_count++);
        }
    }
}

void DynamicalSystemToolWindow::StartClickAnimation(ImVec2 initial_point)
{
#ifdef __EMSCRIPTEN__
    const auto &data = m_manager->GetData();
    if (1.0 * data.n * data.N * m_settings.max_iterations > 150000) {
        g_LogSystem.AddLog("Web: mesh too large. Reduce N or iterations.");
        return;
    }
#endif
    m_phaseDiagramWindow.ClearAllOrbits();
    g_LogSystem.AddLog("クリック軌道 (%.3f, %.3f) のアニメーションを開始...", initial_point.x, initial_point.y);

    m_phaseDiagramWindow.StartAnimatingOrbit(initial_point);

    // 軸変更対応: 横軸(x)=theta(rho), 縦軸(y)=I(d) なので、
    // StartAnimation(d0, rho0, ...) には (y, x) の順で渡す
    m_modelViewerWindow.StartAnimation((double)initial_point.y, (double)initial_point.x, m_settings);
}
