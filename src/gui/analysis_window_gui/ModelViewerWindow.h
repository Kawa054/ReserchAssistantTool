#pragma once

#include "imgui.h"
#include "SettingsWindow.h" // DiagramSettings を受け取るため

// 3Dモデルビューアの描画とロジックを管理するクラス
class ModelViewerWindow
{
private:
    char m_modelFilePath[256]; // モデルファイルのパス
    float m_rotationSpeed;     // ダミーモデルの回転速度

public:
    ModelViewerWindow();
    void DrawContents(const DiagramSettings &settings);
    void LoadModel(const char *path);
};