#pragma once

#include <string>
#include "imgui.h"

// 3Dビューアの表示設定
// (仮の定義です。必要に応じて別のファイルに移動してください)
struct ModelViewerSettings
{
    bool is_visible = true;
    bool auto_reset_camera = true;
    float bg_color[3] = {0.1f, 0.1f, 0.12f};
    float model_color[3] = {0.8f, 0.8f, 0.8f};
    bool show_edges = true;
    float edge_color[4] = {0.1f, 0.1f, 0.1f, 0.5f};
    float light_pos[3] = {1.0f, 1.0f, 1.0f};
    float ambient_strength = 0.3f;
    float diffuse_strength = 1.0f;
    float spec_strength = 0.5f;
    float spec_power = 32.0f;
};

enum class DrawMode
{
    Grid,
    Click
};

struct DiagramSettings
{
    // Domain
    float domain_x_min, domain_x_max;
    float domain_y_min, domain_y_max;
    float marker_size;
    bool enable_zoom_by_drag;

    // Parameters
    float param_N;
    float param_mu;
    float param_s;

    // Simulation
    int max_iterations;
    bool stop_on_error;
    bool discard_on_error;

    // Mode
    DrawMode current_mode;

    // Grid Mode
    int grid_divisions_x, grid_divisions_y;

    // Click Mode
    float animation_interval_ms;

    // 3D Viewer & Export
    ModelViewerSettings view_settings;
    std::string export_filename;
};