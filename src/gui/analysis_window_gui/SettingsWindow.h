#pragma once
#include "imgui.h"
#include <string>

enum class DrawMode
{
    Grid,
    Click
};
enum class SettingsAction
{
    None,
    RunGrid,
    ClearGrid,
    ExportObj
};

struct ModelViewSettings
{
    // ★追加: 3Dビューワー自体の表示/非表示フラグ (デフォルトはON)
    bool is_visible = true;

    // カメラ制御
    bool auto_reset_camera = true;
    bool auto_adjust_light = true;

    // 表示オプション
    bool show_edges = true;

    // 色設定
    float model_color[3] = {0.39f, 0.70f, 0.86f};
    float edge_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    float bg_color[3] = {0.9f, 0.9f, 0.9f};

    // ライティング設定
    float light_pos[3] = {10.0f, 10.0f, -20.0f};
    float ambient_strength = 0.4f;
    float diffuse_strength = 0.6f;
    float spec_strength = 0.0f;
    float spec_power = 40.0f;
};

struct DiagramSettings
{
    float domain_x_min, domain_x_max, domain_y_min, domain_y_max;
    float marker_size;
    int param_N;
    int param_n;
    float param_s;
    float param_mu;
    int max_iterations;
    bool stop_on_error, discard_on_error;
    float animation_interval_ms;
    bool enable_zoom_by_drag = false;
    DrawMode current_mode;
    int grid_divisions_x, grid_divisions_y;

    ModelViewSettings view_settings;
    std::string export_filename;
};

class SettingsWindow
{
public:
    SettingsWindow();
    SettingsAction DrawContents(DiagramSettings &settings);
};