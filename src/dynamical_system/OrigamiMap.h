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

public:
    // --- 数学関数 ---

    /**
     * @brief 写像 F (三球交差による幾何形状決定)
     */
    ImVec2 funcF(double d, double rho,
                 double cur_L, double cur_R,
                 int N,
                 double tgt_R, double tgt_M, double tgt_L,
                 double sigma, bool allow_negative_values) const;

    // 対称系特化版の写像 F
    ImVec2 funcFSymmetric(double d, double rho,
                          double cur_L, double cur_R,
                          int N,
                          double r1, double r2, double r3,
                          double sigma, bool allow_negative_values) const;

    /**
     * @brief 写像 G (連結変換 / Connectivity Transformation)
     */
    ImVec2 funcG(double d, double rho, double L, double R, int N) const;

    // 対称系特化版の写像 G
    ImVec2 funcGSymmetric(double d, double rho, double r, int N) const;

private:
    OrigamiDataManager *m_manager;
};