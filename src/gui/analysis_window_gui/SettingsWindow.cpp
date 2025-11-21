#include "SettingsWindow.h"
#include "LogSystem.h"
#include <cmath>

// ★ コンストラクタは空になる (初期化は親が行う)
SettingsWindow::SettingsWindow()
{
}

// ★ 引数で DiagramSettings& を受け取る
SettingsAction SettingsWindow::DrawContents(DiagramSettings &settings)
{
    SettingsAction action = SettingsAction::None;

    // ★ すべて m_settings. ではなく settings. を参照する

    ImGui::Text("描画モード");
    ImGui::RadioButton("グリッド描画", (int *)(&settings.current_mode), (int)DrawMode::Grid);
    ImGui::SameLine();
    ImGui::RadioButton("クリック描画", (int *)(&settings.current_mode), (int)DrawMode::Click);
    ImGui::Separator();

    if (settings.current_mode == DrawMode::Grid)
    {
        ImGui::Text("グリッド設定");
        int divs[2] = {settings.grid_divisions_x, settings.grid_divisions_y};
        ImGui::InputInt2("XY分割数", divs);
        settings.grid_divisions_x = (divs[0] > 0) ? divs[0] : 1;
        settings.grid_divisions_y = (divs[1] > 0) ? divs[1] : 1;

        if (ImGui::Button("解析実行"))
        {
            g_LogSystem.AddLog("グリッド解析を実行: %dx%d 分割", settings.grid_divisions_x, settings.grid_divisions_y);
            action = SettingsAction::RunGrid;
        }
        ImGui::SameLine();
        if (ImGui::Button("クリア"))
        {
            action = SettingsAction::ClearGrid;
        }
    }
    else
    {
        ImGui::Text("クリックモード設定 (アニメーション)");
        ImGui::TextWrapped("相図ウィンドウ内をクリックすると、その点を初期値とした軌道が描画されます。");
        ImGui::InputFloat("アニメーション間隔 (ms)", &settings.animation_interval_ms, 1.0f, 10.0f, "%.1f");
        if (settings.animation_interval_ms < 0.0f)
        {
            settings.animation_interval_ms = 0.0f;
        }
    }
    ImGui::Separator();

    ImGui::Text("パラメータ初期設定");
    // スライダーから浮動小数点数入力に変更し、ラベルをNに対応させる
    ImGui::InputFloat("モジュール数 N", &settings.param_N, 0.01f, 0.1f, "%.2f");
    ImGui::InputInt("イテレーション数", &settings.max_iterations, 100);
    ImGui::Separator();

    ImGui::Text("描画設定");
    // ★ この InputFloat2 がズームによって動的に更新される
    ImGui::InputFloat2("X 範囲", &settings.domain_x_min);
    ImGui::InputFloat2("Y 範囲", &settings.domain_y_min);
    ImGui::SliderFloat("マーカーサイズ", &settings.marker_size, 0.1f, 5.0f, "%.1f px");

    // ★ 右ドラッグによるズーム機能のオン/オフ用チェックボックスを追加
    ImGui::Checkbox("右ドラッグでズーム", &settings.enable_zoom_by_drag);
    ImGui::Separator();

    ImGui::Text("計算ルール");
    ImGui::Checkbox("計算エラー時に打ち切り", &settings.stop_on_error);
    ImGui::Checkbox("エラー軌道は描画しない", &settings.discard_on_error);

    return action;
}