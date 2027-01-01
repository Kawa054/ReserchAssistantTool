#pragma once

#include <string>
#include "imgui.h"

// 3Dビューアの表示設定
// (仮の定義です。必要に応じて別のファイルに移動してください)
struct ModelViewerSettings
{
    bool is_visible = true;
    bool auto_reset_camera = true;
    bool camera_light = true;
    float bg_color[3] = {0.9f, 0.9f, 0.9f};
    float model_color[3] = {0.39f, 0.70f, 0.86f};
    bool show_edges = true;
    bool flat_faces = true;
    float edge_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    float light_pos[3] = {10.0f, 10.0f, -20.0f};
    float ambient_strength = 0.56f;
    float diffuse_strength = 0.66f;
    float spec_strength = 0.0f;
    float spec_power = 40.0f;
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
    bool enable_zoom_by_drag = true;

    // Parameters
    float param_N;
    double param_mu;
    double param_s;

    // Simulation
    int max_iterations;
    bool stop_on_error;
    bool discard_on_error;
    bool stop_modeling_on_error;
    bool allow_negative_values;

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
