#include "SettingsWindow.h"
#include "LogSystem.h"

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

SettingsWindow::SettingsWindow()
{
}

SettingsAction SettingsWindow::DrawContents(DiagramSettings &settings)
{
    SettingsAction action = SettingsAction::None;

    // --- 描画モード ---
    ImGui::RadioButton("グリッド描画", (int *)(&settings.current_mode), (int)DrawMode::Grid);
    ImGui::SameLine();
    ImGui::RadioButton("クリック描画", (int *)(&settings.current_mode), (int)DrawMode::Click);
    ImGui::Separator();

    // ... (中略: グリッド設定やパラメータ設定などは変更なし) ...
    if (settings.current_mode == DrawMode::Grid)
    {
        // ... (グリッド設定のコード)
        ImGui::Text("グリッド設定");
        int divs[2] = {settings.grid_divisions_x, settings.grid_divisions_y};
        ImGui::InputInt2("XY分割数", divs);
        settings.grid_divisions_x = (divs[0] > 0) ? divs[0] : 1;
        settings.grid_divisions_y = (divs[1] > 0) ? divs[1] : 1;
        if (ImGui::Button("解析実行"))
        {
            action = SettingsAction::RunGrid;
        }
        ImGui::SameLine();
        if (ImGui::Button("クリア"))
        {
            action = SettingsAction::ClearGrid;
        }
    }
    else // DrawMode::Click
    {
        ImGui::Text("クリックモード設定");
        ImGui::TextWrapped("相図内をクリックして初期値(theta, I)を与えます。");
        ImGui::InputFloat("アニメーション間隔 (ms)", &settings.animation_interval_ms, 1.0f, 10.0f, "%.1f");
        if (settings.animation_interval_ms < 0.0f)
            settings.animation_interval_ms = 0.0f;
    }
    ImGui::Separator();
    if (ImGui::Button("モデリング停止"))
    {
        action = SettingsAction::StopModeling;
    }
    ImGui::Separator();
    ImGui::Text("パラメータ初期設定");
    int n_val = (int)settings.param_N;
    if (ImGui::InputInt("モジュール数 N", &n_val, 1))
    {
        settings.param_N = (float)n_val;
    }
    double scale = settings.param_s;
    if (ImGui::InputDouble("スケーリング係数 s", &scale, 0.001, 0.1, "%.7g") && scale>0 && scale<=100)
        settings.param_s = scale;
    ImGui::InputDouble("ドリフト項 mu", &settings.param_mu, 0.001, 0.1, "%.7g");
    ImGui::InputInt("イテレーション数", &settings.max_iterations, 20);
    if (settings.max_iterations < 1) settings.max_iterations = 1;
    if (settings.param_N < 3) settings.param_N = 3;
#ifdef __EMSCRIPTEN__
    if (settings.param_N > 512) settings.param_N = 512;
    if (settings.max_iterations > 10000) settings.max_iterations = 10000;
#endif

    ImGui::Separator();

    ImGui::Text("相図描画設定");
    ImGui::InputFloat2("X 範囲", &settings.domain_x_min);
    ImGui::InputFloat2("Y 範囲", &settings.domain_y_min);
    ImGui::SliderFloat("マーカーサイズ", &settings.marker_size, 0.1f, 5.0f, "%.1f px");
    ImGui::Checkbox("右ドラッグでズーム", &settings.enable_zoom_by_drag);
    ImGui::Separator();

    ImGui::Text("計算ルール");
    ImGui::Checkbox("計算エラー時に打ち切り", &settings.stop_on_error);
    if (settings.stop_on_error)
    {
        ImGui::Indent();
        ImGui::Checkbox("連動してモデリングも停止", &settings.stop_modeling_on_error);
        ImGui::Unindent();
    }
    ImGui::Checkbox("負の値(d < 0)を許容する", &settings.allow_negative_values);
    ImGui::Checkbox("エラー軌道は描画しない", &settings.discard_on_error);

    // --- 3D設定 ---
    if (settings.current_mode == DrawMode::Click && DrawViewerSettings(settings) == SettingsAction::ExportObj)
        action = SettingsAction::ExportObj;
    return action;
}

SettingsAction SettingsWindow::DrawViewerSettings(DiagramSettings &settings)
{
    SettingsAction action = SettingsAction::None;
    {
        ImGui::Separator();
        // ヘッダーは常に表示
        if (ImGui::CollapsingHeader("3D Model Settings", ImGuiTreeNodeFlags_DefaultOpen))
        {
            // ★追加: 表示切替チェックボックス
            ImGui::Checkbox("Enable 3D Viewer", &settings.view_settings.is_visible);

            // ビューワーが無効なら、以下の設定は編集できないようにする
            if (!settings.view_settings.is_visible)
            {
                ImGui::TextDisabled("Viewer is disabled to save performance.");
            }
            else
            {
                // カメラ
                ImGui::TextDisabled("Camera");
                ImGui::Checkbox("Auto-Reset Camera on Load", &settings.view_settings.auto_reset_camera);
                ImGui::Spacing();

                // 表示設定
                ImGui::TextDisabled("Appearance");
                ImGui::ColorEdit3("Background Color", settings.view_settings.bg_color);
                ImGui::ColorEdit3("Model Color", settings.view_settings.model_color);
                ImGui::Checkbox("Flat faces", &settings.view_settings.flat_faces);

                ImGui::Checkbox("Show Edges", &settings.view_settings.show_edges);
                if (settings.view_settings.show_edges)
                {
                    ImGui::Indent();
                    ImGui::ColorEdit4("Edge Color", settings.view_settings.edge_color);
                    ImGui::Unindent();
                }

                ImGui::Spacing();

                // ライティング
                if (ImGui::TreeNode("Lighting & Material"))
                {
                    ImGui::Checkbox("カメラに光源を追従", &settings.view_settings.camera_light);
                    if (!settings.view_settings.camera_light)
                        ImGui::DragFloat3("光源位置", settings.view_settings.light_pos, 0.1f);
                    ImGui::SliderFloat("環境光", &settings.view_settings.ambient_strength, 0.0f, 1.0f);
                    ImGui::SliderFloat("拡散光", &settings.view_settings.diffuse_strength, 0.0f, 1.0f);
                    ImGui::SliderFloat("Specular", &settings.view_settings.spec_strength, 0.0f, 1.0f);
                    ImGui::SliderFloat("Shininess", &settings.view_settings.spec_power, 1.0f, 128.0f);
                    ImGui::TreePop();
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Text("Export Model");
                if (ImGui::Button("Export .obj..."))
                {
#ifdef _WIN32
                    OPENFILENAMEA ofn;
                    char szFile[260] = "model.obj";
                    ZeroMemory(&ofn, sizeof(ofn));
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner = NULL;
                    ofn.lpstrFile = szFile;
                    ofn.nMaxFile = sizeof(szFile);
                    ofn.lpstrFilter = "Wavefront OBJ (*.obj)\0*.obj\0All Files (*.*)\0*.*\0";
                    ofn.nFilterIndex = 1;
                    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
                    if (GetSaveFileNameA(&ofn) == TRUE)
                    {
                        settings.export_filename = ofn.lpstrFile;
                        action = SettingsAction::ExportObj;
                    }
#elif defined(__EMSCRIPTEN__)
                    settings.export_filename = "model.obj";
                    action = SettingsAction::ExportObj;
#else
                    g_LogSystem.AddLog("File dialog is not supported on this platform.");
#endif
                }

                ImGui::Separator();
            }
        }
    }

    return action;
}
