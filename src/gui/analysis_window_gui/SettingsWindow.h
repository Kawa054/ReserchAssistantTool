#pragma once
#include "imgui.h"

// (DrawMode, SettingsAction Enumは変更なし)
enum class DrawMode
{
    Grid,
    Click
};
enum class SettingsAction
{
    None,
    RunGrid,
    ClearGrid
};

// (DiagramSettings 構造体は変更なし)
struct DiagramSettings
{
    float domain_x_min, domain_x_max, domain_y_min, domain_y_max;
    float marker_size;
    float param_N;
    int param_n;
    int max_iterations;
    bool stop_on_error, discard_on_error;
    float animation_interval_ms;
    bool enable_zoom_by_drag = false; // 右ドラッグによるズーム機能 (デフォルトはオフ)
    DrawMode current_mode;
    int grid_divisions_x, grid_divisions_y;
};

class SettingsWindow
{
private:
    // ★ m_settings メンバー変数を削除 (親が持つため)

public:
    SettingsWindow(); // (コンストラクタは空になる)

    // ★ 戻り値と引数を変更
    SettingsAction DrawContents(DiagramSettings &settings);

    // ★ GetSettings() は不要になるので削除
};