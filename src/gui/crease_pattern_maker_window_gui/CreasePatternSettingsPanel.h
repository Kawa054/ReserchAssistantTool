#pragma once

#include "imgui.h"
#include <string>
#include <vector>
#include "OrigamiDataManager.h" // ★ 追加

// -----------------------------------------------------------------
// 型定義
// -----------------------------------------------------------------
using Point = ImVec2;

struct CreaseParams
{
    double r = 1.0;
    double m = 1.0;
    double l = 1.0;
};

struct Line
{
    int p1_idx;
    int p2_idx;
};

struct Vertex
{
    Point pos;
    bool failed = false;
};

enum class SettingsChangeType
{
    None,
    ValueChanged,
    ApplyRequested,
    ResetRequested
};

// -----------------------------------------------------------------

class CreasePatternSettingsPanel
{
public:
    // ★ コンストラクタを変更
    CreasePatternSettingsPanel(OrigamiDataManager *manager);

    SettingsChangeType draw();
    void reset_to_default();

    // --- EditorCanvas がアクセスするデータ ---
    int m_n;
    double m_s;
    std::vector<CreaseParams> m_l_params;
    std::vector<bool> m_g_checks;
    std::vector<bool> m_l_is_valley;

    // --- デフォルト用データ ---
    int m_default_n;
    double m_default_s;
    std::vector<CreaseParams> m_default_l_params;
    std::vector<bool> m_default_g_checks;
    std::vector<bool> m_default_l_is_valley;

    bool m_auto_apply;

private:
    void export_to_json(const std::string &filename);

    // ★ 追加: データマネージャへのポインタ
    OrigamiDataManager *m_manager;

    // ★ 追加: マネージャとの同期・更新関数
    void SyncFromManager();
    void ApplyToManager();
    void UpdateDefaultValues();
};