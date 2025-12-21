#pragma once

#include <vector>
#include <string>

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
     * これを呼ぶと dirty フラグが立ち、UI側に更新を促します。
     * @param data 読み込んだデータ
     */
    void SetData(const OrigamiData &data);

    /**
     * @brief UI(SettingsPanel)での変更を反映する
     * 内部データは更新されますが、UI自身による変更なので dirty フラグは立てません。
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

    /**
     * @brief 外部からのデータ更新があったかを確認し、フラグを消費する
     * UIの描画ループ内で呼び出し、trueが返ったらUIの表示値をデータに合わせて更新してください。
     * @return 更新があった場合 true, なければ false
     */
    bool ConsumeDirtyFlag();

private:
    OrigamiData m_data; // データの実体
    bool m_dirty;       // 外部ロードによる更新通知用フラグ
};