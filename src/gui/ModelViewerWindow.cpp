#include "ModelViewerWindow.h"
#include "imgui_internal.h" // ImDrawList API のため
#include "LogSystem.h"      // ★ g_LogSystem を使うため
#include <string.h>         // strcpy_s のため
#include <cmath>            // sin, cos のために追加

// コンストラクタ
ModelViewerWindow::ModelViewerWindow()
    : m_rotationSpeed(1.0f) // 初期回転速度
{
    strcpy_s(m_modelFilePath, sizeof(m_modelFilePath), "path/to/default_model.obj");
}

// ダミーのモデルロード関数
void ModelViewerWindow::LoadModel(const char *path)
{
    strcpy_s(m_modelFilePath, sizeof(m_modelFilePath), path);
    // ★ ログシステムを呼び出す (g_LogSystem を使用) ★
    g_LogSystem.AddLog("ダミー: モデル '%s' のロードを試行。", path);
}

// メインの描画関数
void ModelViewerWindow::DrawContents(const DiagramSettings &settings)
{
    // --- 1. 設定UI部分 ---
    ImGui::Text("3Dモデルビューア");
    ImGui::Separator();

    ImGui::InputText("モデルファイル", m_modelFilePath, sizeof(m_modelFilePath));
    ImGui::SameLine();
    if (ImGui::Button("ロード"))
    {
        LoadModel(m_modelFilePath);
    }

    ImGui::SliderFloat("回転速度", &m_rotationSpeed, 0.0f, 10.0f, "%.1f");
    ImGui::Separator();

    // --- 2. 3Dビューポートの描画部分 ---
    ImVec2 view_size = ImGui::GetContentRegionAvail();
    ImGui::BeginChild("3DViewport", view_size, true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    ImVec2 canvas_size = ImGui::GetContentRegionAvail();
    ImDrawList *draw_list = ImGui::GetWindowDrawList();

    // ビューポートの背景
    draw_list->AddRectFilled(canvas_pos,
                             ImVec2(canvas_pos.x + canvas_size.x, canvas_pos.y + canvas_size.y),
                             IM_COL32(50, 50, 50, 255));

    // --- 3Dキューブの描画ロジック ---

    // 1. キューブの8つの頂点
    ImVec4 vertices[8] = {
        {-1.0f, -1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, -1.0f, 1.0f}, {-1.0f, 1.0f, -1.0f, 1.0f}, {-1.0f, -1.0f, 1.0f, 1.0f}, {1.0f, -1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {-1.0f, 1.0f, 1.0f, 1.0f}};
    // 2. キューブの12本の辺
    int edges[12][2] = {
        {0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    // 3. 回転角度
    static float angle_x = 0.0f;
    static float angle_y = 0.0f;
    angle_x += m_rotationSpeed * ImGui::GetIO().DeltaTime * 0.5f;
    angle_y += m_rotationSpeed * ImGui::GetIO().DeltaTime * 0.8f;
    float cos_x = cosf(angle_x);
    float sin_x = sinf(angle_x);
    float cos_y = cosf(angle_y);
    float sin_y = sinf(angle_y);

    // 4. ビューポートの中心とスケール
    ImVec2 center = ImVec2(canvas_pos.x + canvas_size.x * 0.5f, canvas_pos.y + canvas_size.y * 0.5f);
    float scale = ImMin(canvas_size.x, canvas_size.y) * 0.3f;

    // 5. 8つの頂点を2Dに投影
    ImVec2 projected_points[8];
    for (int i = 0; i < 8; ++i)
    {
        float x = vertices[i].x;
        float y = vertices[i].y;
        float z = vertices[i].z;
        float rot_x = x * cos_y - z * sin_y;
        float rot_z = x * sin_y + z * cos_y;
        float rot_y = y * cos_x - rot_z * sin_x;
        float screen_x = rot_x * scale + center.x;
        float screen_y = rot_y * scale + center.y;
        projected_points[i] = ImVec2(screen_x, screen_y);
    }

    // 6. 12本の辺を描画
    ImU32 line_color = IM_COL32(0, 255, 0, 255);
    for (int i = 0; i < 12; ++i)
    {
        ImVec2 p1 = projected_points[edges[i][0]];
        ImVec2 p2 = projected_points[edges[i][1]];
        draw_list->AddLine(p1, p2, line_color, 2.0f);
    }

    ImGui::EndChild(); // 3DViewport
}