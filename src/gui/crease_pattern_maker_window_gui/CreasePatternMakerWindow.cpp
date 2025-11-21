#include "CreasePatternMakerWindow.h"
#include "imgui_internal.h"

// ★ コンストラクタ変更
CreasePatternMakerWindow::CreasePatternMakerWindow(OrigamiDataManager *manager)
    : m_settings_panel(manager), // ★ ここでSettingsPanelにマネージャを渡して初期化
      m_panel_width(300.0f)      // 左パネルの初期幅
{
    // ★重要:
    // EditorCanvas に SettingsPanel のインスタンスへのポインタを渡す
    m_editor_canvas.set_settings_panel(&m_settings_panel);
}

CreasePatternMakerWindow::~CreasePatternMakerWindow() {}

// 縦スプリッターのヘルパー
static void VerticalSplitter(float *width, float min_width, float max_width, float splitter_width = 8.0f)
{
    ImGuiContext &g = *GImGui;
    ImGuiWindow *window = g.CurrentWindow;

    ImGui::InvisibleButton("vsplitter", ImVec2(splitter_width, ImGui::GetContentRegionAvail().y));

    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    if (held)
    {
        *width += ImGui::GetIO().MouseDelta.x;
    }
    if (*width < min_width)
        *width = min_width;
    if (*width > max_width)
        *width = max_width;
    if (hovered || held)
    {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }

    // 縦線を描画
    ImU32 col = ImGui::GetColorU32(held ? ImGuiCol_SeparatorActive : hovered ? ImGuiCol_SeparatorHovered
                                                                             : ImGuiCol_Separator);
    float x = window->DC.CursorPos.x + splitter_width * 0.5f;
    window->DrawList->AddLine(ImVec2(x, window->DC.CursorPos.y), ImVec2(x, window->DC.CursorPos.y + ImGui::GetContentRegionAvail().y), col, 1.0f);
}

// --- メイン描画関数 (配置のみ) ---
void CreasePatternMakerWindow::draw()
{
    // --- 0. レイアウト準備 ---
    const float splitter_width = 8.0f;
    float window_width = ImGui::GetContentRegionAvail().x;
    float min_panel_width = 200.0f;
    float max_panel_width = window_width - splitter_width - 200.0f;

    // スプリッター幅がウィンドウ幅を超えないように調整
    if (min_panel_width > max_panel_width)
        max_panel_width = min_panel_width;

    if (m_panel_width < min_panel_width)
        m_panel_width = min_panel_width;
    if (m_panel_width > max_panel_width)
        m_panel_width = max_panel_width;

    float canvas_width = window_width - m_panel_width - splitter_width;
    // キャンバス幅が負にならないように保証
    if (canvas_width < 0)
        canvas_width = 0;

    // --- 1. 左側: 設定パネル (状態保持・UI) ---
    SettingsChangeType change_type = SettingsChangeType::None;
    ImGui::BeginChild("SettingsPanelChild", ImVec2(m_panel_width, -1), true);
    // SettingsPanel はUI操作の種類を enum で返す
    change_type = m_settings_panel.draw();
    ImGui::EndChild();

    ImGui::SameLine();

    // --- 2. 縦スプリッター ---
    VerticalSplitter(&m_panel_width, min_panel_width, max_panel_width, splitter_width);

    ImGui::SameLine();

    // --- 3. 右側: エディターキャンバス (計算・描画) ---
    ImGui::BeginChild("EditorCanvasChild", ImVec2(canvas_width, -1), false, ImGuiWindowFlags_NoMove);
    // EditorCanvas に「設定が変更された」ことを通知する
    m_editor_canvas.draw(change_type);
    ImGui::EndChild();
}