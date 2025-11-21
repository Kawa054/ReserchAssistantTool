#include "CreasePatternSettingsPanel.h"
#include "imgui.h"
#include <cstdio>  // sprintf のために追加
#include <cmath>   // sqrt のために追加
#include <fstream> // ファイル書き出しのため
#include <iomanip> // JSONの整形出力 (std::setw) のため
// nlohmann/jsonライブラリをインクルードします。パスは適宜調整してください。
#include "nlohmann/json.hpp"

// Windowsファイルダイアログ用
#include <windows.h>
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include "imgui_internal.h" // ImGuiViewport のために追加

// コンストラクタ
CreasePatternSettingsPanel::CreasePatternSettingsPanel()
    : m_n(3),
      m_s(1.0),
      m_auto_apply(true) // デフォルトは自動反映です
{
    // --- デフォルト値を設定 ---
    m_default_s = 1.0;
    m_default_n = 3;
    m_default_l_params.resize(m_default_n);
    m_default_g_checks.resize(m_default_n, false);
    m_default_l_is_valley.resize(m_default_n, false);

    // (l0,L, l0,M, l0,R) = (1, 0.620284, 1)
    m_default_l_params[0].l = 1.0;
    m_default_l_params[0].m = 0.620284;
    m_default_l_params[0].r = 1.0;

    // (l1,L, l1,M, l1,R) = (1, sqrt(2), 1)
    m_default_l_params[1].l = 1.0;
    m_default_l_params[1].m = sqrt(2.0);
    m_default_l_params[1].r = 1.0;

    // (l2,L, l2,M, l2,R) = (0.712417, 0.620284, 0.712417)
    m_default_l_params[2].l = 0.712417;
    m_default_l_params[2].m = 0.620284;
    m_default_l_params[2].r = 0.712417;

    reset_to_default();
}

/**
 * @brief 状態を初期値（n=3, 指定パラメータ）に戻す
 */
void CreasePatternSettingsPanel::reset_to_default()
{
    m_s = m_default_s;
    m_n = m_default_n;
    m_l_params = m_default_l_params;
    m_g_checks = m_default_g_checks;
    m_l_is_valley = m_default_l_is_valley;
}

/**
 * @brief 現在の設定をJSON形式でファイルにエクスポートする
 */
void CreasePatternSettingsPanel::export_to_json(const std::string &filename)
{
    nlohmann::ordered_json j;

    // metadata
    j["metadata"]["description"] = "Origami Tessellation Simulation Data";

    // parameters
    // Nは現在UIにないため、固定値として12を設定します。
    j["parameters"]["n"] = m_n;
    j["parameters"]["s"] = m_s;
    j["parameters"]["N"] = 12;

    // data
    std::vector<int> k_data; // g_frag に対応
    std::vector<std::string> sigma_data;
    std::vector<double> l_L_data, l_M_data, l_R_data;

    for (int i = 0; i < m_n; ++i)
    {
        // k: g_checks (bool) を 0/1 (int) に変換
        k_data.push_back(m_g_checks[i] ? 1 : 0);

        // sigma: m_l_is_valley (bool) を "M"/"V" (string) に変換
        sigma_data.push_back(m_l_is_valley[i] ? "V" : "M");

        // lパラメータ
        l_L_data.push_back(m_l_params[i].l);
        l_M_data.push_back(m_l_params[i].m);
        l_R_data.push_back(m_l_params[i].r);
    }

    // data1_default_origami.json の順番に合わせる
    j["data"]["k"] = k_data;
    j["data"]["sigma"] = sigma_data;
    j["data"]["l_L"] = l_L_data;
    j["data"]["l_M"] = l_M_data;
    j["data"]["l_R"] = l_R_data;

    // ファイルに書き出し
    std::ofstream ofs(filename);
    ofs << std::setw(4) << j << std::endl;
}

// --- UI 描画関数 ---
SettingsChangeType CreasePatternSettingsPanel::draw()
{
    SettingsChangeType change_type = SettingsChangeType::None;

    ImGui::Text("Crease Pattern Settings");
    ImGui::Separator();

    // --- 1. モードとボタン ---
    ImGui::Checkbox("Auto-Apply Changes", &m_auto_apply);

    ImVec2 button_size(ImGui::GetContentRegionAvail().x * 0.5f - ImGui::GetStyle().ItemSpacing.x * 0.5f, 0);

    // 「Reset to Default」ボタンを左側に配置
    if (ImGui::Button("Reset to Default", button_size))
    {
        change_type = SettingsChangeType::ResetRequested;
    }
    ImGui::SameLine();

    // 「Apply Changes」ボタンを右側に配置 (手動モード時のみ表示)
    if (!m_auto_apply)
    {
        if (ImGui::Button("Apply Changes", ImVec2(-1, 0)))
        {
            change_type = SettingsChangeType::ApplyRequested;
        }
    }
    ImGui::Spacing();

    // --- エクスポートボタン ---
    if (ImGui::Button("Export to JSON", ImVec2(-1, 0)))
    {
        // Windowsの「名前を付けて保存」ダイアログを開く
        OPENFILENAMEA ofn;
        CHAR szFile[MAX_PATH] = "data1_default_origami.json"; // デフォルトのファイル名
        ZeroMemory(&ofn, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);

        // ウィンドウハンドルを取得
        ImGuiViewport *viewport = ImGui::GetMainViewport();
        GLFWwindow *glfw_window = (GLFWwindow *)viewport->PlatformHandle;
        ofn.hwndOwner = glfwGetWin32Window(glfw_window);

        ofn.lpstrFile = szFile;
        ofn.nMaxFile = sizeof(szFile);
        ofn.lpstrFilter = "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0";
        ofn.nFilterIndex = 1;
        ofn.lpstrDefExt = "json";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR; // imgui.iniが生成されないようOFN_NOCHANGEDIRを追加

        if (GetSaveFileNameA(&ofn) == TRUE)
        {
            // ユーザーが選択したファイルパスでJSONをエクスポート
            export_to_json(ofn.lpstrFile);
        }
    }
    ImGui::Separator();

    // --- 2. 'n' の設定 ---
    ImGui::PushItemWidth(220.0f); // 幅を少し小さくする
    // nをスライダーからInputIntに変更
    if (ImGui::InputInt("n", &m_n))
    {
        // nは3未満にならないようにする
        if (m_n < 3)
        {
            m_n = 3;
        }

        // n が変更されたら、リサイズは即時実行
        m_l_params.resize(m_n, CreaseParams{1.0, 1.0, 1.0});
        m_g_checks.resize(m_n, false);
        m_l_is_valley.resize(m_n, false); // m_l_is_valleyもリサイズする

        if (m_auto_apply)
        {
            change_type = SettingsChangeType::ValueChanged;
        }
    }
    ImGui::PopItemWidth();
    ImGui::Spacing();

    // --- s パラメータ ---
    ImGui::PushItemWidth(220.0f); // 幅を少し小さくする
    // sをInputDoubleからSliderDoubleに変更 (範囲 1.00 - 1.20)
    // SliderDoubleが利用できないため、SliderFloatで代用
    float s_float = static_cast<float>(m_s);
    if (ImGui::SliderFloat("s", &s_float, 1.00f, 1.20f, "%.3f"))
    {
        m_s = static_cast<double>(s_float);
        if (m_auto_apply)
        {
            change_type = SettingsChangeType::ValueChanged;
        }
    }
    ImGui::PopItemWidth();

    // --- 3. パラメータ (l_i と G_i) の設定 ---
    if (ImGui::BeginChild("ParamsList", ImVec2(0, 0), true))
    {
        for (int i = 0; i < m_n; ++i)
        {
            char tree_label[32];
            sprintf(tree_label, "Step i = %d", i);

            if (ImGui::TreeNode(tree_label))
            {
                // G_i のチェックボックス
                char check_label[32];
                sprintf(check_label, "G_%d", i);

                bool g_value = m_g_checks[i];
                if (ImGui::Checkbox(check_label, &g_value))
                {
                    m_g_checks[i] = g_value;
                    if (m_auto_apply)
                    {
                        change_type = SettingsChangeType::ValueChanged;
                    }
                }
                ImGui::Spacing();

                // l_i パラメータ
                ImGui::PushID(i);

                char l_label[32], m_label[32], r_label[32];
                sprintf(l_label, "l_{%d,L}", i);
                // ラベルは l_{i,M} に固定
                sprintf(m_label, "l_{%d,M}", i);
                sprintf(r_label, "l_{%d,R}", i);

                // テーブルを使ってレイアウトを整理
                if (ImGui::BeginTable("params_table", 2, ImGuiTableFlags_None))
                {
                    // カラムの幅を設定 (ラベル用と入力欄用)
                    ImGui::TableSetupColumn("Labels", ImGuiTableColumnFlags_WidthFixed);
                    ImGui::TableSetupColumn("Inputs", ImGuiTableColumnFlags_WidthStretch);

                    // --- l_{i,L} ---
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%s", l_label);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::PushItemWidth(-1); // カラム幅全体を使用
                    if (ImGui::InputDouble("##l_val", &m_l_params[i].l, 0.0, 0.0, "%.12f"))
                    {
                        if (m_auto_apply)
                        {
                            change_type = SettingsChangeType::ValueChanged;
                        }
                    }
                    ImGui::PopItemWidth();

                    // --- l_{i,M} と M/Vボタン ---
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%s", m_label);
                    ImGui::TableSetColumnIndex(1);
                    // M/Vボタンの幅を定義
                    float button_width = 35.0f;
                    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - button_width); // 入力欄の幅を計算
                    if (ImGui::InputDouble("##m_val", &m_l_params[i].m, 0.0, 0.0, "%.12f"))
                    {
                        if (m_auto_apply)
                        {
                            change_type = SettingsChangeType::ValueChanged;
                        }
                    }
                    ImGui::PopItemWidth();
                    ImGui::SameLine(0, 0);
                    const char *mv_button_label = m_l_is_valley[i] ? "V" : "M";
                    if (ImGui::Button(mv_button_label, ImVec2(button_width, 0)))
                    {
                        m_l_is_valley[i] = !m_l_is_valley[i];
                        if (m_auto_apply)
                        {
                            change_type = SettingsChangeType::ValueChanged;
                        }
                    }

                    // --- l_{i,R} ---
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%s", r_label);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::PushItemWidth(-1);
                    if (ImGui::InputDouble("##r_val", &m_l_params[i].r, 0.0, 0.0, "%.12f"))
                    {
                        if (m_auto_apply)
                        {
                            change_type = SettingsChangeType::ValueChanged;
                        }
                    }
                    ImGui::PopItemWidth();

                    ImGui::EndTable();
                }

                ImGui::PopID();
                ImGui::TreePop();
            }
        }
    }
    ImGui::EndChild();

    return change_type;
}