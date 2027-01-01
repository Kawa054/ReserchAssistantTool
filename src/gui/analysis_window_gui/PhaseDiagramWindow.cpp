#include "PhaseDiagramWindow.h"
#include "implot_internal.h"
#include "LogSystem.h"
#include <cmath>
#include <algorithm> // std::max のため

// --- コンストラクタ ---
PhaseDiagramWindow::PhaseDiagramWindow() : m_last_update_time(0.0) {}

// ★ --- 軌道操作関数の「定義」 --- ★
void PhaseDiagramWindow::AddStaticOrbit(const Orbit &orbit, int group_index)
{
    int index = group_index % NUM_COLOR_GROUPS;
    m_static_x_data[index].insert(m_static_x_data[index].end(), orbit.x_data.begin(), orbit.x_data.end());
    m_static_y_data[index].insert(m_static_y_data[index].end(), orbit.y_data.begin(), orbit.y_data.end());
}

void PhaseDiagramWindow::StartAnimatingOrbit(ImVec2 initial_point)
{
    m_animating_orbits.clear();
    m_animation_stopped_by_error = false;
    m_error_reported = false;
    Orbit new_orbit;
    new_orbit.initial_point = initial_point;
    new_orbit.x_data.push_back(initial_point.x);
    new_orbit.y_data.push_back(initial_point.y);
    m_animating_orbits.push_back(new_orbit);
    m_last_update_time = ImGui::GetTime();
}

bool PhaseDiagramWindow::ConsumeAnimationErrorFlag()
{
    if (m_error_reported) return false;
    bool was_set = m_animation_stopped_by_error;
    m_error_reported = was_set;
    return was_set;
}

void PhaseDiagramWindow::ClearAllOrbits()
{
    for (int i = 0; i < NUM_COLOR_GROUPS; ++i)
    {
        m_static_x_data[i].clear();
        m_static_y_data[i].clear();
    }
    m_animating_orbits.clear();
    m_animation_stopped_by_error = false;
}

// ★ --- アニメーション更新の「定義」 --- ★
void PhaseDiagramWindow::UpdateAnimations(const DiagramSettings &settings, const DynamicalSystem *system)
{
    if (!system || m_animating_orbits.empty() || m_animation_stopped_by_error)
        return;
    double current_time = ImGui::GetTime();
    if ((current_time - m_last_update_time) * 1000.0 < settings.animation_interval_ms)
        return;
    m_last_update_time = current_time;
    for (auto &orbit : m_animating_orbits)
    {
        if (orbit.x_data.size() > settings.max_iterations)
            continue;

        // UI座標 (theta, I)
        ImVec2 last_point_ui = ImVec2(orbit.x_data.back(), orbit.y_data.back());

        // 計算用座標 (d, rho) = (I, theta) に変換して渡す
        ImVec2 last_point_calc(last_point_ui.y, last_point_ui.x);
        ImVec2 next_point_calc = system->mapFunction(last_point_calc, settings);

        // 結果 (d', rho') を UI座標 (theta', I') = (rho', d') に戻す
        ImVec2 next_point_ui(next_point_calc.y, next_point_calc.x);

        bool is_negative_d = (next_point_calc.x < 0.0f);
        bool is_invalid_val = (std::isnan(next_point_ui.x) || std::isnan(next_point_ui.y) ||
                               std::isinf(next_point_ui.x) || std::isinf(next_point_ui.y));

        // 負の値を許容しない設定の場合のみ、d < 0 をエラーとする
        bool has_error = is_invalid_val || (!settings.allow_negative_values && is_negative_d);

        if (has_error)
        {
            g_LogSystem.AddLog("アニメーション軌道で計算エラーが発生しました。");
            if (settings.stop_on_error || settings.discard_on_error)
            {
                m_animation_stopped_by_error = true;
                continue;
            }
        }
        if (!has_error || !settings.discard_on_error)
        {
            orbit.x_data.push_back(next_point_ui.x);
            orbit.y_data.push_back(next_point_ui.y);
        }
    }
}

// --- メインの描画関数 ---
std::optional<ImVec2> PhaseDiagramWindow::DrawContents(DiagramSettings &settings, const DynamicalSystem *system)
{
    std::optional<ImVec2> clicked_point = std::nullopt;

    if (settings.current_mode == DrawMode::Click)
    {
        UpdateAnimations(settings, system);
    }

    // 右ドラッグによるズーム機能の有効/無効を切り替える
    ImPlotFlags flags = ImPlotFlags_NoTitle | ImPlotFlags_NoLegend;
    if (!settings.enable_zoom_by_drag)
    {
        // チェックボックスがオフの場合、ボックス選択（右ドラッグズーム）を無効にする
        flags |= ImPlotFlags_NoBoxSelect;
    }

    if (ImPlot::BeginPlot("Phase Diagram", ImVec2(-1, -1), flags))
    {
        ImPlot::SetupAxes(u8"theta", u8"I");

        // 1. 軸の表示範囲を「常に」設定ウィンドウと同期させる
        ImPlot::SetupAxisLimits(ImAxis_X1, settings.domain_x_min, settings.domain_x_max);
        ImPlot::SetupAxisLimits(ImAxis_Y1, settings.domain_y_min, settings.domain_y_max);

        // --- A. 静的な軌道 (グリッド描画) ---
        for (int i = 0; i < NUM_COLOR_GROUPS; ++i)
        {
            if (m_static_x_data[i].empty())
                continue;
            ImPlotSpec spec;
            spec.LineColor = ImPlot::GetColormapColor(i);
            spec.Marker = ImPlotMarker_Circle;
            spec.MarkerSize = settings.marker_size;
            ImPlot::PlotScatter("StaticOrbit", m_static_x_data[i].data(), m_static_y_data[i].data(), m_static_x_data[i].size(), spec);
        }

        // --- B. アニメーション中の軌道 (クリック描画) ---
        ImVec4 animation_color;
        ImGui::ColorConvertHSVtoRGB(0.166f, 1.0f, 0.7f, animation_color.x, animation_color.y, animation_color.z);
        animation_color.w = 1.0f;
        for (const auto &orbit : m_animating_orbits)
        {
            if (orbit.x_data.empty())
                continue;
            ImPlotSpec spec;
            spec.LineColor = animation_color;
            spec.Marker = ImPlotMarker_Circle;
            spec.MarkerSize = settings.marker_size;
            ImPlot::PlotScatter("AnimOrbit", orbit.x_data.data(), orbit.y_data.data(), orbit.x_data.size(), spec);
            if (orbit.x_data.size() >= 2)
            {
                // ★ 最後の2点が異なる場合のみ矢印を描画する (固定点でのエラー回避)
                const float p1x = orbit.x_data[orbit.x_data.size() - 2];
                const float p1y = orbit.y_data[orbit.y_data.size() - 2];
                const float p2x = orbit.x_data.back();
                const float p2y = orbit.y_data.back();

                if (std::abs(p1x - p2x) > 1e-6 || std::abs(p1y - p2y) > 1e-6)
                {
                    float arrow_x[2] = {p1x, p2x};
                    float arrow_y[2] = {p1y, p2y};
                    ImPlot::PlotLine("##ArrowLine", arrow_x, arrow_y, 2, {ImPlotProp_LineColor, animation_color});
                    spec.Marker = ImPlotMarker_Up;
                    spec.MarkerSize *= 2.5f;
                    ImPlot::PlotScatter("##ArrowHead", &arrow_x[1], &arrow_y[1], 1, spec);
                }
            }
        }

        // --- C. クリックモードの処理 ---
        if (settings.current_mode == DrawMode::Click &&
            ImPlot::IsPlotHovered() &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            ImPlotPoint mouse_pos = ImPlot::GetPlotMousePos(ImAxis_X1, ImAxis_Y1);
            clicked_point = ImVec2((float)mouse_pos.x, (float)mouse_pos.y);
        }

        ImPlotRect current = ImPlot::GetPlotLimits();

        // 前回と比較してズーム・パン検出
        static ImPlotRect prev;
        if (memcmp(&current, &prev, sizeof(ImPlotRect)) != 0)
        {
            settings.domain_x_min = (float)current.X.Min;
            settings.domain_x_max = (float)current.X.Max;
            settings.domain_y_min = (float)current.Y.Min;
            settings.domain_y_max = (float)current.Y.Max;
            prev = current;
        }

        ImPlot::EndPlot();
    }

    return clicked_point;
}
