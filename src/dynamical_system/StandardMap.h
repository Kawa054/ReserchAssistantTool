#pragma once

#include "DynamicalSystem.h" // 親クラスをインクルード

// 標準写像 (Chirikov-Taylor map) の実装
class StandardMap : public DynamicalSystem
{
public:
    StandardMap();
    virtual ~StandardMap();

protected:
    // 親クラスの純粋仮想関数をオーバーライドして実装する
    virtual ImVec2 mapFunction(const ImVec2 &point, const DiagramSettings &settings) const override;
};