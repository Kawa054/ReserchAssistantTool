#pragma once

#include "imgui.h" // ImGui を使うためにインクルード
#include "CreasePatternSettingsPanel.h"
#include "CreasePatternEditorCanvas.h"

class CreasePatternMakerWindow
{
public:
    CreasePatternMakerWindow();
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