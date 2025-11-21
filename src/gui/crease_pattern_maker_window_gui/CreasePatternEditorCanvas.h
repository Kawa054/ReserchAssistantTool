#pragma once

#include "imgui.h"
#include <vector>

// 型定義は SettingsPanel.h が管理
#include "CreasePatternSettingsPanel.h"

class CreasePatternEditorCanvas
{
public:
    CreasePatternEditorCanvas();

    /**
     * @brief 依存関係（SettingsPanel）を注入する
     */
    void set_settings_panel(CreasePatternSettingsPanel *panel);

    /**
     * @brief キャンバスの描画とマウス操作の処理
     * @param change_type SettingsPanel で発生したUI操作の種類
     */
    void draw(SettingsChangeType change_type);

private:
    // --- 依存関係 ---
    CreasePatternSettingsPanel *m_settings_panel;

    // --- 計算結果 (状態) ---
    std::vector<Vertex> m_generated_points;
    std::vector<Line> m_lines; // 生成された全線分 (折り目)

    // --- カメラ（視点）の状態 ---
    ImVec2 m_offset; // 視点の中心 (ワールド座標)
    float m_zoom;    // ズームレベル (1.0 がデフォルト)
    ImVec2 m_canvas_pos;
    ImVec2 m_canvas_size;

    // --- マウス操作 ---
    int m_selected_point_idx; // ドラッグ中の点のインデックス (-1 は選択なし)

    // 座標変換ユーティリティ
    ImVec2 world_to_screen(Point world_pos);
    Point screen_to_world(ImVec2 screen_pos);

    // --- アルゴリズム関連 (private メソッド) ---

    /**
     * @brief [順方向] m_settings_panel の l_params から m_generated_points を計算
     */
    void recalculate_pattern();

    /**
     * @brief [逆方向] m_generated_points から m_settings_panel の l_params を逆算
     */
    void update_params_from_geometry();

    // 2円の交点計算
    bool calculate_intersection(Point c1, double r1, Point c2, double r2, int mode, Point &out_intersection);

    // 距離計算ヘルパー
    float dist_sq(Point p1, Point p2);
    float dist(Point p1, Point p2);

    // 点と線を追加
    int add_point(Point p, bool failed = false);
    void add_line(int p1_idx, int p2_idx);
};