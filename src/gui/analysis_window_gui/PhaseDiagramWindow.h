#pragma once

#include "imgui.h"
#include "implot.h" // ★ implot.h をインクルード
#include <vector>
#include <optional>
#include "SettingsWindow.h"
#include "DynamicalSystem.h"

#define NUM_COLOR_GROUPS 10

class PhaseDiagramWindow
{
private:
    std::vector<float> m_static_x_data[NUM_COLOR_GROUPS];
    std::vector<float> m_static_y_data[NUM_COLOR_GROUPS];
    std::vector<Orbit> m_animating_orbits;
    bool m_animation_stopped_by_error = false;
    bool m_error_reported = false;
    double m_last_update_time;

    void UpdateAnimations(const DiagramSettings &settings, const DynamicalSystem *system);

public:
    PhaseDiagramWindow();

    // ★ 引数を (DiagramSettings& settings) に変更 (const を外す)
    std::optional<ImVec2> DrawContents(DiagramSettings &settings, const DynamicalSystem *system);

    void AddStaticOrbit(const Orbit &orbit, int group_index);
    void StartAnimatingOrbit(ImVec2 initial_point);
    bool ConsumeAnimationErrorFlag();
    void ClearAllOrbits();
};