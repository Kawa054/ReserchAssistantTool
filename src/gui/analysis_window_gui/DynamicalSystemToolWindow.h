#pragma once

#include "imgui.h"
#include <memory>
#include "SettingsWindow.h"
#include "PhaseDiagramWindow.h"
#include "ModelViewerWindow.h"
#include "DynamicalSystem.h"
#include "OrigamiDataManager.h" // ★ 追加

class DynamicalSystemToolWindow
{
private:
    DiagramSettings m_settings;

    SettingsWindow m_settingsWindow;
    PhaseDiagramWindow m_phaseDiagramWindow;
    ModelViewerWindow m_modelViewerWindow;

    std::unique_ptr<DynamicalSystem> m_system;

    // ★ マネージャへのポインタ
    OrigamiDataManager *m_manager;

    void RunGridSimulation(const DiagramSettings &settings);
    void StartClickAnimation(ImVec2 initial_point);

public:
    // ★ コンストラクタ変更
    DynamicalSystemToolWindow(OrigamiDataManager *manager);
    void DrawContents();
};