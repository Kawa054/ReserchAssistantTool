#pragma once

#include "imgui.h"
#include <string>
#include <vector>

// -----------------------------------------------------------------
// 型定義 (アプリケーション全体で使われるため、ここで管理)
// -----------------------------------------------------------------

// 2D Point (ImVec2をそのまま利用)
using Point = ImVec2;

// l_{i, R}, l_{i, M}, l_{i, L} を保持する構造体
struct CreaseParams
{
    double r = 1.0;
    double m = 1.0;
    double l = 1.0;
};

// 描画用の線 (点のインデックスをペアで保持)
struct Line
{
    int p1_idx;
    int p2_idx;
};

// 計算結果の頂点 (失敗フラグを含む)
struct Vertex
{
    Point pos;
    bool failed = false;
};

// -----------------------------------------------------------------
// UI操作の種類
// -----------------------------------------------------------------
enum class SettingsChangeType
{
    None,           // 変更なし
    ValueChanged,   // スライダーやInputが変更された
    ApplyRequested, // 「Apply Changes」ボタンが押された
    ResetRequested  // 「Reset」ボタンが押された
};
// -----------------------------------------------------------------

class CreasePatternSettingsPanel
{
public:
    CreasePatternSettingsPanel();

    /**
     * @brief 設定パネルのUIを描画する
     * @return UI操作の種類
     */
    SettingsChangeType draw();

    /**
     * @brief 状態を初期値（n=3, 指定パラメータ）に戻す
     */
    void reset_to_default();

    // --- EditorCanvas がアクセスするデータ ---
    int m_n;                              // パラメータ 'n'
    double m_s;                           // パラメータ 's'
    std::vector<CreaseParams> m_l_params; // l_{i, R/M/L} の配列 (サイズ n)
    std::vector<bool> m_g_checks;         // G_i のチェック状態 (サイズ n)
    std::vector<bool> m_l_is_valley;      // l_{i,M} が谷折り(V)か (サイズ n)

    // --- デフォルト用データ ---
    int m_default_n;                              // パラメータ 'n'
    double m_default_s;                           // パラメータ 's'
    std::vector<CreaseParams> m_default_l_params; // l_{i, R/M/L} の配列 (サイズ n)
    std::vector<bool> m_default_g_checks;         // G_i のチェック状態 (サイズ n)
    std::vector<bool> m_default_l_is_valley;      // l_{i,M} が谷折り(V)か (サイズ n)

    // --- モード管理 ---
    bool m_auto_apply; // 自動反映モードか否か

private:
    /**
     * @brief 現在の設定をJSON形式でファイルにエクスポートする
     */
    void export_to_json(const std::string &filename);

    // (リセットは内部で管理せず、enumで通知する)
};