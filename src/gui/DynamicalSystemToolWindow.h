#pragma once

#include "imgui.h"
#include <memory>
#include "SettingsWindow.h"
#include "PhaseDiagramWindow.h"
#include "ModelViewerWindow.h"
#include "DynamicalSystem.h"

class DynamicalSystemToolWindow
{
private:
    // ★ 唯一の設定情報 (Single source of truth)
    DiagramSettings m_settings;

    // ★ ウィンドウクラス (m_settings を持たない)
    SettingsWindow m_settingsWindow;
    PhaseDiagramWindow m_phaseDiagramWindow;
    ModelViewerWindow m_modelViewerWindow;

    std::unique_ptr<DynamicalSystem> m_system;

    // ヘルパー関数
    void RunGridSimulation(const DiagramSettings &settings);
    void StartClickAnimation(ImVec2 initial_point);

public:
    DynamicalSystemToolWindow(); // ★ コンストラクタで m_settings を初期化
    void DrawContents();
};

extern DynamicalSystemToolWindow g_DynamicalSystemToolWindow;