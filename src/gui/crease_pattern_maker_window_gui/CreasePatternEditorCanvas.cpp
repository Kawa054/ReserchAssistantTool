#include "CreasePatternEditorCanvas.h"
#include "imgui_internal.h"
#include <cstdio>
#include <cmath>
#include <algorithm> // std::max

// --- ヘルパー関数 ---
float CreasePatternEditorCanvas::dist_sq(Point p1, Point p2)
{
    return (p1.x - p2.x) * (p1.x - p2.x) + (p1.y - p2.y) * (p1.y - p2.y);
}
float CreasePatternEditorCanvas::dist(Point p1, Point p2)
{
    return sqrt(dist_sq(p1, p2));
}

// コンストラクタ
CreasePatternEditorCanvas::CreasePatternEditorCanvas()
    : m_settings_panel(nullptr),
      m_offset(-300, 0), m_zoom(300.0f),
      m_canvas_pos(0, 0), m_canvas_size(0, 0),
      m_selected_point_idx(-1)
{
}

void CreasePatternEditorCanvas::set_settings_panel(CreasePatternSettingsPanel *panel)
{
    m_settings_panel = panel;
    // 接続時に一度計算を実行
    recalculate_pattern();
}

int CreasePatternEditorCanvas::add_point(Point p, bool failed)
{
    m_generated_points.push_back(Vertex{p, failed});
    return (int)m_generated_points.size() - 1;
}

void CreasePatternEditorCanvas::add_line(int p1_idx, int p2_idx)
{
    if (p1_idx >= 0 && p1_idx < m_generated_points.size() &&
        p2_idx >= 0 && p2_idx < m_generated_points.size())
    {
        m_lines.push_back(Line{p1_idx, p2_idx});
    }
}

// ワールド座標 -> スクリーン座標
ImVec2 CreasePatternEditorCanvas::world_to_screen(Point world_pos)
{
    float screen_x = m_canvas_pos.x + m_canvas_size.x / 2.0f + (world_pos.x * m_zoom) + m_offset.x;
    float screen_y = m_canvas_pos.y + m_canvas_size.y / 2.0f - (world_pos.y * m_zoom) + m_offset.y;
    return ImVec2(screen_x, screen_y);
}

// スクリーン座標 -> ワールド座標
Point CreasePatternEditorCanvas::screen_to_world(ImVec2 screen_pos)
{
    float world_x = (screen_pos.x - m_canvas_pos.x - m_canvas_size.x / 2.0f - m_offset.x) / m_zoom;
    float world_y = (m_canvas_pos.y + m_canvas_size.y / 2.0f - screen_pos.y + m_offset.y) / m_zoom;
    return Point(world_x, world_y);
}

// --- メイン描画関数 (兼 状態監視) ---
void CreasePatternEditorCanvas::draw(SettingsChangeType change_type)
{
    // SettingsPanel がセットされていない場合は描画しない
    if (!m_settings_panel)
    {
        ImGui::Text("Error: SettingsPanel is not connected.");
        return;
    }

    // --- 1. SettingsPanel の変更を監視 ---
    // (SettingsPanel.draw() からの通知でロジックを分岐)

    if (change_type == SettingsChangeType::ResetRequested)
    {
        // [リセット]
        m_settings_panel->reset_to_default();
        recalculate_pattern();
        // (リセット時は即時反映なので、逆算は不要)
    }
    else if (change_type == SettingsChangeType::ApplyRequested ||
             change_type == SettingsChangeType::ValueChanged)
    {
        // [手動Apply] または [自動反映ON時の値変更]
        // [順方向]
        recalculate_pattern();
        // [逆方向] 計算結果を即座にパラメータにフィードバック
        update_params_from_geometry();
    }
    // (change_type == None の場合は、計算を実行しない)

    // --- 2. UI とマウス操作 ---
    ImGuiIO &io = ImGui::GetIO();
    ImDrawList *draw_list = ImGui::GetWindowDrawList();

    m_canvas_pos = ImGui::GetCursorScreenPos();
    m_canvas_size = ImGui::GetContentRegionAvail();

    ImRect canvas_bb(m_canvas_pos, ImVec2(m_canvas_pos.x + m_canvas_size.x, m_canvas_pos.y + m_canvas_size.y));
    draw_list->AddRectFilled(canvas_bb.Min, canvas_bb.Max, IM_COL32(40, 40, 60, 255));

    ImGui::InvisibleButton("canvas_interaction_area", m_canvas_size);
    bool is_hovered = ImGui::IsItemHovered();
    bool is_active = ImGui::IsItemActive();

    // 2a. ズーム
    if (is_hovered && io.MouseWheel != 0)
    {
        Point mouse_world_before_zoom = screen_to_world(io.MousePos);
        float zoom_delta = io.MouseWheel * m_zoom * 0.1f;
        m_zoom += zoom_delta;
        if (m_zoom < 1.0f)
            m_zoom = 1.0f;

        Point mouse_world_after_zoom = screen_to_world(io.MousePos);
        m_offset.x += (mouse_world_after_zoom.x - mouse_world_before_zoom.x) * m_zoom;
        m_offset.y -= (mouse_world_after_zoom.y - mouse_world_before_zoom.y) * m_zoom;
    }

    // 2b. パン (中 or 右クリック)
    if (is_hovered && (ImGui::IsMouseDragging(ImGuiMouseButton_Right) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle)))
    {
        m_offset.x += io.MouseDelta.x;
        m_offset.y += io.MouseDelta.y;
    }

    // 2c. 点のドラッグ操作 (左クリック)
    float grab_radius_screen = 10.0f;

    // マウスリリースで「ドラッグ完了」 -> 逆算ロジック実行
    if (m_selected_point_idx != -1 && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        m_selected_point_idx = -1;

        // [逆方向] ドラッグ完了時は Auto-Apply の状態に関わらず即時反映
        // 1. ジオメトリからパラメータを逆算し、SettingsPanel の値を更新
        update_params_from_geometry();
        // 2. 逆算したパラメータでジオメトリを正規化 (再計算)
        recalculate_pattern();
    }

    // ドラッグ処理 (m_generated_points[idx].pos を直接変更)
    if (m_selected_point_idx != -1)
    {
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
        {
            m_generated_points[m_selected_point_idx].pos = screen_to_world(io.MousePos);
            // ドラッグ中は失敗フラグを一時的に解除
            m_generated_points[m_selected_point_idx].failed = false;
        }
    }
    // 新規選択処理
    else if (is_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        Point mouse_world = screen_to_world(io.MousePos);
        float min_dist_sq = (grab_radius_screen / m_zoom) * (grab_radius_screen / m_zoom);
        int closest_idx = -1;

        for (size_t i = 0; i < m_generated_points.size(); ++i)
        {
            float dx = m_generated_points[i].pos.x - mouse_world.x;
            float dy = m_generated_points[i].pos.y - mouse_world.y;
            float dist_sq = dx * dx + dy * dy;
            if (dist_sq < min_dist_sq)
            {
                min_dist_sq = dist_sq;
                closest_idx = (int)i;
            }
        }
        m_selected_point_idx = closest_idx;
    }

    // --- 3. 描画 ---
    draw_list->PushClipRect(canvas_bb.Min, canvas_bb.Max, true);

    ImU32 text_color = IM_COL32(230, 230, 230, 255);
    ImU32 grid_color = IM_COL32(100, 100, 120, 100);
    ImU32 grid_color_minor = IM_COL32(60, 60, 80, 100);
    ImU32 line_color = IM_COL32(0, 200, 255, 200);
    ImU32 point_color = IM_COL32(0, 150, 255, 255);
    ImU32 selected_color = IM_COL32(100, 255, 100, 255);
    ImU32 failed_color = IM_COL32(255, 50, 50, 255);

    // グリッド描画
    Point world_tl = screen_to_world(canvas_bb.Min);
    Point world_br = screen_to_world(canvas_bb.Max);

    float major_spacing = 1.0f;
    if (m_zoom > 100.0f)
        major_spacing = 0.5f;
    if (m_zoom > 300.0f)
        major_spacing = 0.1f;

    for (float x = floor(world_tl.x / major_spacing) * major_spacing; x <= world_br.x; x += major_spacing)
    {
        ImVec2 p1 = world_to_screen(Point(x, world_tl.y));
        ImVec2 p2 = world_to_screen(Point(x, world_br.y));
        draw_list->AddLine(p1, p2, grid_color_minor, 1.0f);
    }
    for (float y = floor(world_br.y / major_spacing) * major_spacing; y <= world_tl.y; y += major_spacing)
    {
        ImVec2 p1 = world_to_screen(Point(world_tl.x, y));
        ImVec2 p2 = world_to_screen(Point(world_br.x, y));
        draw_list->AddLine(p1, p2, grid_color_minor, 1.0f);
    }

    // 軸
    ImVec2 origin_screen = world_to_screen(Point(0, 0));
    draw_list->AddLine(ImVec2(canvas_bb.Min.x, origin_screen.y), ImVec2(canvas_bb.Max.x, origin_screen.y), grid_color, 2.0f);
    draw_list->AddLine(ImVec2(origin_screen.x, canvas_bb.Min.y), ImVec2(origin_screen.x, canvas_bb.Max.y), grid_color, 2.0f);

    // 線
    for (const auto &line : m_lines)
    {
        if (line.p1_idx < m_generated_points.size() && line.p2_idx < m_generated_points.size())
        {
            Point p1 = m_generated_points[line.p1_idx].pos;
            Point p2 = m_generated_points[line.p2_idx].pos;

            ImVec2 screen_p1 = world_to_screen(p1);
            ImVec2 screen_p2 = world_to_screen(p2);
            draw_list->AddLine(screen_p1, screen_p2, line_color, 2.0f);

            float length = dist(p1, p2);
            Point mid_world = Point((p1.x + p2.x) / 2.0f, (p1.y + p2.y) / 2.0f);
            ImVec2 mid_screen = world_to_screen(mid_world);

            char length_label[64];
            sprintf(length_label, "%.12f", length);

            ImVec2 text_size = ImGui::CalcTextSize(length_label);
            draw_list->AddRectFilled(mid_screen, ImVec2(mid_screen.x + text_size.x, mid_screen.y + text_size.y), IM_COL32(40, 40, 60, 180));
            draw_list->AddText(mid_screen, text_color, length_label);
        }
    }

    // 点
    float point_radius = 5.0f;
    for (size_t i = 0; i < m_generated_points.size(); ++i)
    {
        ImVec2 screen_pos = world_to_screen(m_generated_points[i].pos);
        if (canvas_bb.Contains(screen_pos))
        {

            ImU32 color;
            if (i == m_selected_point_idx)
            {
                color = selected_color;
            }
            else if (m_generated_points[i].failed)
            {
                color = failed_color;
            }
            else
            {
                color = point_color;
            }

            draw_list->AddCircleFilled(screen_pos, point_radius, color);

            char label[16];
            sprintf(label, "%zu", i);
            draw_list->AddText(ImVec2(screen_pos.x + point_radius, screen_pos.y), text_color, label);
        }
    }

    draw_list->PopClipRect();
    draw_list->AddRect(canvas_bb.Min, canvas_bb.Max, IM_COL32(200, 200, 255, 255));
}

// --- [逆方向] ジオメトリからパラメータを逆算 ---
void CreasePatternEditorCanvas::update_params_from_geometry()
{
    if (!m_settings_panel)
        return;

    int n = m_settings_panel->m_n;

    if (n < 3 || m_generated_points.size() < 4)
        return;

    // --- i=0 (初期点) のパラメータを逆算 ---
    Point v1 = m_generated_points[0].pos;
    Point v2 = m_generated_points[1].pos;
    Point v3 = m_generated_points[2].pos;
    Point v4 = m_generated_points[3].pos;

    // dist (float) の結果が m_l_params (double) に暗黙キャストされる
    m_settings_panel->m_l_params[0].m = dist(v2, v4);
    m_settings_panel->m_l_params[0].l = dist(v1, v4);
    m_settings_panel->m_l_params[0].r = dist(v3, v4);

    // ★★★ 修正 ★★★
    // l_params[n-1] の値を i=0 の形状から逆算して上書きする
    // (これがリングを閉じるための制約の逆算に相当する)
    m_settings_panel->m_l_params[n - 1].l = dist(v1, v2);
    m_settings_panel->m_l_params[n - 1].r = dist(v3, v2);

    // --- i=1 以降 (反復ステップ) のパラメータを逆算 ---
    int current_triplet_indices[3] = {0, 3, 2};
    int num_to_generate = (m_settings_panel->m_g_checks[0]) ? 1 : 2;
    int point_idx = 4;

    for (int i = 1; i < n; ++i)
    {
        if (point_idx >= m_generated_points.size())
            break;

        Point u1 = m_generated_points[current_triplet_indices[0]].pos;
        Point u2 = m_generated_points[current_triplet_indices[1]].pos;
        Point u3 = m_generated_points[current_triplet_indices[2]].pos;

        // ★★★重要★★★
        // i = n-1 のステップでは、l_{n-1, L} と l_{n-1, R} は既に i=0 で逆算済みなので、
        // m だけを逆算する。
        bool is_last_step = (i == n - 1);

        if (num_to_generate == 1)
        {
            Point v = m_generated_points[point_idx].pos;

            if (!is_last_step)
            {
                m_settings_panel->m_l_params[i].l = dist(v, u1);
                m_settings_panel->m_l_params[i].r = dist(v, u3);
            }
            m_settings_panel->m_l_params[i].m = dist(v, u2);

            current_triplet_indices[1] = point_idx;
            num_to_generate = (m_settings_panel->m_g_checks[i]) ? 1 : 2;
            point_idx++;
        }
        else
        { // num_to_generate == 2
            if (point_idx + 1 >= m_generated_points.size())
                break;

            Point v_upper = m_generated_points[point_idx].pos;
            Point v_lower = m_generated_points[point_idx + 1].pos;

            double m1 = dist(v_upper, u1);
            m_settings_panel->m_l_params[i].r = dist(v_upper, u2);
            m_settings_panel->m_l_params[i].l = dist(v_lower, u2);
            double m2 = dist(v_lower, u3);

            // l_{n-1, M} は m1 と m2 の平均として計算する
            m_settings_panel->m_l_params[i].m = (m1 + m2) / 2.0;

            current_triplet_indices[0] = point_idx;
            current_triplet_indices[2] = point_idx + 1;

            num_to_generate = (m_settings_panel->m_g_checks[i]) ? 2 : 1;
            point_idx += 2;
        }
    }
}

// --- [順方向] パラメータからジオメトリを計算 ---
void CreasePatternEditorCanvas::recalculate_pattern()
{
    if (!m_settings_panel)
        return;

    m_generated_points.clear();
    m_lines.clear();

    // SettingsPanel から設定値を読み取る
    int n = m_settings_panel->m_n;
    const auto &l_params = m_settings_panel->m_l_params;
    const auto &g_checks = m_settings_panel->m_g_checks;

    if (n < 3 || l_params.size() != n || g_checks.size() != n)
    {
        return;
    }

    // --- 1. i=0 ---
    Point v1, v2, v3, v4;
    bool v1_ok, v3_ok;

    v2 = Point(0, 0);
    v4 = Point(l_params[1].m, 0);

    v1_ok = calculate_intersection(v2, l_params[0].l, v4, l_params[1].l, 0, v1);
    v3_ok = calculate_intersection(v2, l_params[0].r, v4, l_params[1].r, 1, v3);

    if (!v1_ok)
    {
        v1 = Point(v2.x, v2.y + l_params[0].l);
    }
    if (!v3_ok)
    {
        v3 = Point(v2.x, v2.y - l_params[0].r);
    }
    int v1_idx = add_point(v1, !v1_ok); // 0
    int v2_idx = add_point(v2, false);  // 1
    int v3_idx = add_point(v3, !v3_ok); // 2
    int v4_idx = add_point(v4, false);  // 3

    add_line(v1_idx, v2_idx);
    add_line(v1_idx, v4_idx);
    add_line(v3_idx, v2_idx);
    add_line(v3_idx, v4_idx);
    add_line(v2_idx, v4_idx);

    int current_triplet_indices[3] = {v1_idx, v4_idx, v3_idx}; // {0, 3, 2}
    int num_to_generate = (g_checks[0]) ? 1 : 2;

    // --- 2. i=1 から n-1 ---
    for (int i = 1; i < n; ++i)
    {
        Point u1 = m_generated_points[current_triplet_indices[0]].pos;
        Point u2 = m_generated_points[current_triplet_indices[1]].pos;
        Point u3 = m_generated_points[current_triplet_indices[2]].pos;

        if (num_to_generate == 1)
        {
            Point v;
            bool ok;
            if (i != n - 1)
                ok = calculate_intersection(u1, l_params[i + 1].l, u3, l_params[i + 1].r, 2, v);
            else
                ok = calculate_intersection(u1, l_params[0].l, u3, l_params[0].r, 2, v);

            if (!ok)
            {
                v = Point((u1.x + u3.x) / 2.0f, (u1.y + u3.y) / 2.0f);
                add_point(v, true);
                break;
            }

            int v_idx = add_point(v, false);
            add_line(v_idx, current_triplet_indices[0]);
            add_line(v_idx, current_triplet_indices[2]);
            add_line(v_idx, current_triplet_indices[1]);

            current_triplet_indices[1] = v_idx;
            num_to_generate = (g_checks[i]) ? 1 : 2;
        }
        else
        { // num_to_generate == 2
            Point v_upper, v_lower;
            bool ok_upper, ok_lower;
            if (i != n - 1)
            {
                ok_upper = calculate_intersection(u1, l_params[i + 1].m, u2, l_params[i + 1].r, 0, v_upper);
                ok_lower = calculate_intersection(u2, l_params[i + 1].l, u3, l_params[i + 1].m, 1, v_lower);
            }
            else
            {
                ok_upper = calculate_intersection(u1, l_params[0].m, u2, l_params[0].r, 0, v_upper);
                ok_lower = calculate_intersection(u2, l_params[0].l, u3, l_params[0].m, 1, v_lower);
            }

            if (!ok_upper)
                v_upper = Point(u1.x, u1.y + l_params[i].m);
            if (!ok_lower)
                v_lower = Point(u3.x, u3.y - l_params[i].m);

            int v_upper_idx = add_point(v_upper, !ok_upper);
            int v_lower_idx = add_point(v_lower, !ok_lower);

            add_line(v_upper_idx, current_triplet_indices[0]);
            add_line(v_upper_idx, current_triplet_indices[1]);
            add_line(v_lower_idx, current_triplet_indices[1]);
            add_line(v_lower_idx, current_triplet_indices[2]);

            current_triplet_indices[0] = v_upper_idx;
            current_triplet_indices[2] = v_lower_idx;

            if (!ok_upper || !ok_lower)
                break;

            num_to_generate = (g_checks[i]) ? 2 : 1;
        }
    }
}

// 2円の交点計算
bool CreasePatternEditorCanvas::calculate_intersection(Point c1_f, double r1, Point c2_f, double r2, int mode, Point &out_intersection)
{

    // ★内部計算を double で行う
    double c1x = (double)c1_f.x;
    double c1y = (double)c1_f.y;
    double c2x = (double)c2_f.x;
    double c2y = (double)c2_f.y;

    double dx = c2x - c1x;
    double dy = c2y - c1y;
    double d = sqrt(dx * dx + dy * dy);

    if (d > r1 + r2 || d < std::abs(r1 - r2) || d == 0)
    {
        out_intersection = Point((float)(c1x + dx / 2.0), (float)(c1y + dy / 2.0));
        return false;
    }

    double a = (r1 * r1 - r2 * r2 + d * d) / (2.0 * d);
    double h = sqrt(std::max(0.0, r1 * r1 - a * a));
    double p2_x = c1x + a * dx / d;
    double p2_y = c1y + a * dy / d;

    double i1x = p2_x - h * dy / d;
    double i1y = p2_y + h * dx / d;
    double i2x = p2_x + h * dy / d;
    double i2y = p2_y - h * dx / d;

    double ref_x = (c1x + c2x) / 2.0;

    double i_right_x = (i1x > i2x) ? i1x : i2x;
    double i_right_y = (i1x > i2x) ? i1y : i2y;

    bool both_right = (i1x > ref_x && i2x > ref_x);
    bool vertical = (std::abs(i1x - i2x) < 1e-9);

    double out_x, out_y;

    switch (mode)
    {
    case 0: // 上
        if (both_right || vertical)
        {
            out_x = (i1y > i2y) ? i1x : i2x;
            out_y = (i1y > i2y) ? i1y : i2y;
        }
        else
        {
            out_x = i_right_x;
            out_y = i_right_y;
        }
        break;
    case 1: // 下
        if (both_right || vertical)
        {
            out_x = (i1y < i2y) ? i1x : i2x;
            out_y = (i1y < i2y) ? i1y : i2y;
        }
        else
        {
            out_x = i_right_x;
            out_y = i_right_y;
        }
        break;
    case 2: // 右
    default:
        out_x = i_right_x;
        out_y = i_right_y;
        break;
    }

    // 最終的に Point (float) にキャストして格納
    out_intersection = Point((float)out_x, (float)out_y);
    return true;
}