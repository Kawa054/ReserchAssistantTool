#pragma once

#include "imgui.h"
#include "CreasePatternSettingsPanel.h"
#include "CreasePatternEditorCanvas.h"
#include "OrigamiDataManager.h" // ★ 追加

class CreasePatternMakerWindow
{
public:
    // ★ コンストラクタ変更: マネージャを受け取るようにする
    CreasePatternMakerWindow(OrigamiDataManager *manager);
    ~CreasePatternMakerWindow();

    /**
     * @brief メインの描画関数
     * SettingsPanel と EditorCanvas をスプリッターで配置する
     */
    void draw();

private:
    // --- UIコンポーネント ---
    CreasePatternSettingsPanel m_settings_panel;
    CreasePatternEditorCanvas m_editor_canvas;

    // --- レイアウト用 ---
    float m_panel_width; // 左側パネルの幅
};