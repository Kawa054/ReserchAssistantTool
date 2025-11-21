#include "CreasePatternSettingsPanel.h"
#include "imgui.h"
#include <cstdio> // sprintf のために追加
#include <cmath>  // sqrt のために追加

// コンストラクタ
CreasePatternSettingsPanel::CreasePatternSettingsPanel()
    : m_n(3),
      m_auto_apply(true) // デフォルトは自動反映
{
    reset_to_default();
}

/**
 * @brief 状態を初期値（n=3, 指定パラメータ）に戻す
 */
void CreasePatternSettingsPanel::reset_to_default()
{
    m_n = 3;
    m_l_params.clear();
    m_g_checks.clear();
    m_l_params.resize(m_n);
    m_g_checks.resize(m_n, false);

    // ご指定のパラメータを設定
    // (l0,L, l0,M, l0,R) = (1, 0.620284, 1)
    m_l_params[0].l = 1.0;
    m_l_params[0].m = 0.620284;
    m_l_params[0].r = 1.0;

    // (l1,L, l1,M, l1,R) = (1, sqrt(2), 1)
    m_l_params[1].l = 1.0;
    m_l_params[1].m = sqrt(2.0);
    m_l_params[1].r = 1.0;

    // (l2,L, l2,M, l2,R) = (0.712417, 0.620284, 0.712417)
    m_l_params[2].l = 0.712417;
    m_l_params[2].m = 0.620284;
    m_l_params[2].r = 0.712417;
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

    // 「Apply Changes」ボタン (手動モード時のみ表示)
    if (!m_auto_apply)
    {
        if (ImGui::Button("Apply Changes", button_size))
        {
            change_type = SettingsChangeType::ApplyRequested;
        }
        ImGui::SameLine();
    }
    else
    {
        // 同じ幅を確保するためのダミー
        ImGui::Dummy(button_size);
        ImGui::SameLine();
    }

    if (ImGui::Button("Reset to Default", ImVec2(-1, 0)))
    {
        change_type = SettingsChangeType::ResetRequested;
    }
    ImGui::Spacing();

    // --- 2. 'n' の設定 ---
    ImGui::PushItemWidth(-1);
    if (ImGui::SliderInt("n", &m_n, 3, 32))
    {
        // n が変更されたら、リサイズは即時実行
        m_l_params.resize(m_n, CreaseParams{1.0, 1.0, 1.0});
        m_g_checks.resize(m_n, false);

        if (m_auto_apply)
        {
            change_type = SettingsChangeType::ValueChanged;
        }
    }
    ImGui::PopItemWidth();
    ImGui::Spacing();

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
                sprintf(l_label, "l_{%d, L}", i);
                sprintf(m_label, "l_{%d, M}", i);
                sprintf(r_label, "l_{%d, R}", i);

                ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.7f);
                if (ImGui::InputDouble(l_label, &m_l_params[i].l, 0.0, 0.0, "%.12f"))
                {
                    if (m_auto_apply)
                    {
                        change_type = SettingsChangeType::ValueChanged;
                    }
                }
                if (ImGui::InputDouble(m_label, &m_l_params[i].m, 0.0, 0.0, "%.12f"))
                {
                    if (m_auto_apply)
                    {
                        change_type = SettingsChangeType::ValueChanged;
                    }
                }
                if (ImGui::InputDouble(r_label, &m_l_params[i].r, 0.0, 0.0, "%.12f"))
                {
                    if (m_auto_apply)
                    {
                        change_type = SettingsChangeType::ValueChanged;
                    }
                }
                ImGui::PopItemWidth();

                ImGui::PopID();
                ImGui::TreePop();
            }
        }
    }
    ImGui::EndChild();

    return change_type;
}