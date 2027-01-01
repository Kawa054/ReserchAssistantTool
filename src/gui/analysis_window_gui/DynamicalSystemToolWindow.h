#pragma once

#include "imgui.h"
#include <memory>
#include "SettingsWindow.h"
#include "PhaseDiagramWindow.h"
#include "ModelViewerWindow.h"
#include "BoundaryWindow.h"
#include "DynamicalSystem.h"
#include "OrigamiDataManager.h" // ★ 追加

class DynamicalSystemToolWindow
{
private:
    unsigned m_loadVersion = 0;
    unsigned m_editVersion = 0;
    DiagramSettings m_settings{};

    SettingsWindow m_settingsWindow;
    PhaseDiagramWindow m_phaseDiagramWindow;
    ModelViewerWindow m_modelViewerWindow;
    int m_renderedSystem = 0;
    BoundaryWindow m_boundary;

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
