#include "CreasePatternSettingsPanel.h"
#include "imgui.h"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <iomanip>
#include "nlohmann/json.hpp"
#include <windows.h>
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include "imgui_internal.h"

// ★ コンストラクタでマネージャを受け取る
CreasePatternSettingsPanel::CreasePatternSettingsPanel(OrigamiDataManager *manager)
    : m_manager(manager), // 保存
      m_n(3),
      m_s(1.0),
      m_auto_apply(true)
{
    // --- デフォルト値を設定 ---
    m_default_s = 1.0;
    m_default_n = 3;
    m_default_l_params.resize(m_default_n);
    m_default_g_checks.resize(m_default_n, false);
    m_default_l_is_valley.resize(m_default_n, false);

    m_default_l_params[0].l = 1.0;
    m_default_l_params[0].m = 0.620284;
    m_default_l_params[0].r = 1.0;
    m_default_l_params[1].l = 1.0;
    m_default_l_params[1].m = sqrt(2.0);
    m_default_l_params[1].r = 1.0;
    m_default_l_params[2].l = 0.712417;
    m_default_l_params[2].m = 0.620284;
    m_default_l_params[2].r = 0.712417;

    reset_to_default();
}

void CreasePatternSettingsPanel::reset_to_default()
{
    m_s = m_default_s;
    m_n = m_default_n;
    m_l_params = m_default_l_params;
    m_g_checks = m_default_g_checks;
    m_l_is_valley = m_default_l_is_valley;

    // リセット時もマネージャに反映する
    if (m_auto_apply)
    {
        ApplyToManager();
    }
}

// ★ マネージャからデータを取り込む
void CreasePatternSettingsPanel::SyncFromManager()
{
    if (!m_manager)
        return;
    const auto &data = m_manager->GetData();
    if (!data.isLoaded)
        return;

    m_n = data.n;
    m_s = data.s;

    // ベクトルサイズ合わせ
    m_l_params.resize(m_n);
    m_g_checks.resize(m_n);
    m_l_is_valley.resize(m_n);

    for (int i = 0; i < m_n; ++i)
    {
        if (i < data.l_L.size())
            m_l_params[i].l = data.l_L[i];
        if (i < data.l_M.size())
            m_l_params[i].m = data.l_M[i];
        if (i < data.l_R.size())
            m_l_params[i].r = data.l_R[i];

        if (i < data.k.size())
            m_g_checks[i] = (data.k[i] != 0);
        if (i < data.sigma.size())
            m_l_is_valley[i] = (data.sigma[i] == "V");
    }
    // ★ ロードした値を新しいデフォルト値として設定する
    UpdateDefaultValues();
}

// ★ UIの変更をマネージャへ送る
void CreasePatternSettingsPanel::ApplyToManager()
{
    if (!m_manager)
        return;

    // 現在のデータを取得してコピー（Nなどの触らないパラメータを維持するため）
    OrigamiData data = m_manager->GetData();

    data.n = m_n;
    data.s = m_s;

    data.l_L.clear();
    data.l_M.clear();
    data.l_R.clear();
    data.k.clear();
    data.sigma.clear();

    for (int i = 0; i < m_n; ++i)
    {
        data.l_L.push_back(m_l_params[i].l);
        data.l_M.push_back(m_l_params[i].m);
        data.l_R.push_back(m_l_params[i].r);
        data.k.push_back(m_g_checks[i] ? 1 : 0);
        data.sigma.push_back(m_l_is_valley[i] ? "V" : "M");
    }

    m_manager->UpdateData(data);
}

/**
 * @brief 現在の値をデフォルト値として保存する
 */
void CreasePatternSettingsPanel::UpdateDefaultValues()
{
    m_default_s = m_s;
    m_default_n = m_n;
    m_default_l_params = m_l_params;
    m_default_g_checks = m_g_checks;
    m_default_l_is_valley = m_l_is_valley;
}

void CreasePatternSettingsPanel::export_to_json(const std::string &filename)
{
    nlohmann::ordered_json j;
    j["metadata"]["description"] = "Origami Tessellation Simulation Data";
    j["parameters"]["n"] = m_n;
    j["parameters"]["s"] = m_s;
    j["parameters"]["N"] = 12;

    std::vector<int> k_data;
    std::vector<std::string> sigma_data;
    std::vector<double> l_L_data, l_M_data, l_R_data;

    for (int i = 0; i < m_n; ++i)
    {
        k_data.push_back(m_g_checks[i] ? 1 : 0);
        sigma_data.push_back(m_l_is_valley[i] ? "V" : "M");
        l_L_data.push_back(m_l_params[i].l);
        l_M_data.push_back(m_l_params[i].m);
        l_R_data.push_back(m_l_params[i].r);
    }

    j["data"]["k"] = k_data;
    j["data"]["sigma"] = sigma_data;
    j["data"]["l_L"] = l_L_data;
    j["data"]["l_M"] = l_M_data;
    j["data"]["l_R"] = l_R_data;

    std::ofstream ofs(filename);
    ofs << std::setw(4) << j << std::endl;
}

SettingsChangeType CreasePatternSettingsPanel::draw()
{
    // ★ 1. 外部（Loader）からの更新チェック
    if (m_manager && m_manager->ConsumeDirtyFlag())
    {
        SyncFromManager();
    }

    SettingsChangeType change_type = SettingsChangeType::None;

    ImGui::Text("Crease Pattern Settings");
    ImGui::Separator();

    ImGui::Checkbox("Auto-Apply Changes", &m_auto_apply);

    ImVec2 button_size(ImGui::GetContentRegionAvail().x * 0.5f - ImGui::GetStyle().ItemSpacing.x * 0.5f, 0);

    if (ImGui::Button("Reset to Default", button_size))
    {
        change_type = SettingsChangeType::ResetRequested;
        reset_to_default(); // Reset内でもApplyToManagerを呼ぶように修正済
    }
    ImGui::SameLine();

    if (!m_auto_apply)
    {
        if (ImGui::Button("Apply Changes", ImVec2(-1, 0)))
        {
            change_type = SettingsChangeType::ApplyRequested;
            // 手動適用
            ApplyToManager();
        }
    }
    ImGui::Spacing();

    // ... (Exportボタン等は変更なし) ...
    if (ImGui::Button("Export to JSON", ImVec2(-1, 0)))
    { /* ... */
    }
    ImGui::Separator();

    // --- 値の変更処理 ---
    bool value_changed = false;

    ImGui::PushItemWidth(220.0f);
    if (ImGui::InputInt("n", &m_n))
    {
        if (m_n < 3)
            m_n = 3;
        // Resize
        m_l_params.resize(m_n, CreaseParams{1.0, 1.0, 1.0});
        m_g_checks.resize(m_n, false);
        m_l_is_valley.resize(m_n, false);
        value_changed = true;
    }
    ImGui::PopItemWidth();
    ImGui::Spacing();

    ImGui::PushItemWidth(220.0f);
    float s_float = static_cast<float>(m_s);
    if (ImGui::SliderFloat("s", &s_float, 1.00f, 1.20f, "%.3f"))
    {
        m_s = static_cast<double>(s_float);
        value_changed = true;
    }
    ImGui::PopItemWidth();

    if (ImGui::BeginChild("ParamsList", ImVec2(0, 0), true))
    {
        for (int i = 0; i < m_n; ++i)
        {
            char tree_label[32];
            sprintf(tree_label, "Step i = %d", i);
            if (ImGui::TreeNode(tree_label))
            {
                char check_label[32];
                sprintf(check_label, "G_%d", i);
                bool g_value = m_g_checks[i];
                if (ImGui::Checkbox(check_label, &g_value))
                {
                    m_g_checks[i] = g_value;
                    value_changed = true;
                }
                ImGui::Spacing();

                ImGui::PushID(i);
                if (ImGui::BeginTable("params_table", 2, ImGuiTableFlags_None))
                {
                    ImGui::TableSetupColumn("Labels", ImGuiTableColumnFlags_WidthFixed);
                    ImGui::TableSetupColumn("Inputs", ImGuiTableColumnFlags_WidthStretch);

                    // l_L
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("l_{%d,L}", i);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::PushItemWidth(-1);
                    if (ImGui::InputDouble("##l_val", &m_l_params[i].l, 0.0, 0.0, "%.12f"))
                        value_changed = true;
                    ImGui::PopItemWidth();

                    // l_M
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("l_{%d,M}", i);
                    ImGui::TableSetColumnIndex(1);
                    float button_width = 35.0f;
                    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - button_width);
                    if (ImGui::InputDouble("##m_val", &m_l_params[i].m, 0.0, 0.0, "%.12f"))
                        value_changed = true;
                    ImGui::PopItemWidth();
                    ImGui::SameLine(0, 0);
                    if (ImGui::Button(m_l_is_valley[i] ? "V" : "M", ImVec2(button_width, 0)))
                    {
                        m_l_is_valley[i] = !m_l_is_valley[i];
                        value_changed = true;
                    }

                    // l_R
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("l_{%d,R}", i);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::PushItemWidth(-1);
                    if (ImGui::InputDouble("##r_val", &m_l_params[i].r, 0.0, 0.0, "%.12f"))
                        value_changed = true;
                    ImGui::PopItemWidth();

                    ImGui::EndTable();
                }
                ImGui::PopID();
                ImGui::TreePop();
            }
        }
    }
    ImGui::EndChild();

    if (value_changed)
        change_type = SettingsChangeType::ValueChanged;

    // ★ 2. 自動反映モードなら、変更があった瞬間にマネージャへ送る
    if (change_type == SettingsChangeType::ValueChanged && m_auto_apply)
    {
        ApplyToManager();
    }

    return change_type;
}