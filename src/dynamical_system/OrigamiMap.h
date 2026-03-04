#pragma once

#include "DynamicalSystem.h"
#include "OrigamiDataManager.h"
#include <cmath>

// 3次元ベクトル演算用のヘルパー構造体 (前方宣言)
struct Vec3;

class OrigamiMap : public DynamicalSystem
{
public:
    // コンストラクタ
    OrigamiMap(OrigamiDataManager *manager);
    virtual ~OrigamiMap();

protected:
    // 親クラスの仮想関数を実装
    // ここで d (point.x) と rho (point.y) の時間発展を計算します
    virtual ImVec2 mapFunction(const ImVec2 &point, const DiagramSettings &settings) const override;

private:
    OrigamiDataManager *m_manager;

    // --- 数学関数 ---

    /**
     * @brief 写像 F (三球交差による幾何形状決定)
     * Pythonコードの def f(...) に対応
     * @param d, rho 現在の状態
     * @param cur_L, cur_R 現在の入力側の脚の長さ
     * @param tgt_L, tgt_M, tgt_R ターゲット(次のリング)の幾何パラメータ
     * @param N モジュール総数
     * @param sigma 山折り/谷折り符号 (+1.0 or -1.0)
     * @return 次のステップの (d, rho)。計算不能な場合は NaN を含む。
     */
    ImVec2 funcF(double d, double rho,
                 double cur_L, double cur_R,
                 int N,
                 double tgt_R, double tgt_M, double tgt_L,
                 double sigma, bool allow_negative_values) const;

    /**
     * @brief 写像 G (連結変換 / Connectivity Transformation)
     * Pythonコードの def g(...) に対応
     * Appendix B.2 の明示式
     * @param d, rho 現在の状態
     * @param L, R 現在のリングのパラメータ
     * @param N モジュール総数
     * @return 変換後の (d*, rho*)
     */
    ImVec2 funcG(double d, double rho, double L, double R, int N) const;
};