#pragma once

#include <vector>
#include <string>
#include "../dynamical_system/BoundaryEvolution.h"

/**
 * @brief システム全体で共有する折り紙のデータ構造体
 * JSONデータや解析パラメータの実体を保持します。
 */
struct OrigamiData
{
    int n = 3;        // ステップ数 (モジュール数)
    double s = 1.0;   // スケーリングパラメータ s
    int N = 12;       // 空間全体の分割数 (摂動パラメータ関連)
    double mu = 0.00; // ドリフトパラメータ

    // 各ステップごとのパラメータ配列
    // UI側では構造体で扱っていても、データ管理上はシリアライズ(JSON)しやすい
    // ベクトル形式で保持することを推奨します。
    std::vector<int> k;             // 折り目の種類 (0 or 1)
    std::vector<std::string> sigma; // 山折り・谷折り ("V" or "M")

    std::vector<double> l_L; // 左側のリンク長
    std::vector<double> l_M; // 中央のリンク長
    std::vector<double> l_R; // 右側のリンク長
    // Optional drawing annotations. Only sigma (the middle hinge) selects a branch.
    std::vector<std::string> foldL, foldR;

    bool isLoaded = false; // データが有効かどうか
};

/**
 * @brief 折り紙データを管理・共有するためのクラス
 * DataLoader(読み込み)、Settings(編集)、Analysis(解析)の間でデータの橋渡しを行います。
 */
class OrigamiDataManager
{
public:
    OrigamiDataManager();
    ~OrigamiDataManager();

    /**
     * @brief 外部ファイル(DataLoader)からデータをセットする
     * これを呼ぶと 読み込み番号が更新され、UI側に更新を促します。
     * @param data 読み込んだデータ
     */
    void SetData(const OrigamiData &data);

    /**
     * @brief UI(SettingsPanel)での変更を反映する
     * 内部データは更新されますが、UI自身による変更なので 読み込み番号は変わりません。
     * @param data 更新されたデータ
     */
    void UpdateData(const OrigamiData &data);

    /**
     * @brief 現在のデータを取得する
     * @return データの定数参照
     */
    const OrigamiData &GetData() const;

    /**
     * @brief データへのポインタを取得する（直接書き換えが必要な特殊な場合用）
     * 基本的には UpdateData を使用してください。
     * @return データへのポインタ
     */
    OrigamiData *GetDataPtr();

    // Each window observes file loads independently.
    unsigned LoadVersion() const { return m_loadVersion; }
    unsigned EditVersion() const { return m_editVersion; }
    void ApplyDesign(const OrigamiData& data) { UpdateData(data); design.system = 0; ++m_editVersion; }
    boundary::Design design;

private:
    OrigamiData m_data;
    unsigned m_loadVersion = 0;
    unsigned m_editVersion = 0;
};
