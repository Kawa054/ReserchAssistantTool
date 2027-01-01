#include "DynamicalSystem.h"
#include <cmath> // ★ std::isnan, std::isinf のために追加

// 軌道生成の共通ロジック
Orbit DynamicalSystem::generateOrbit(ImVec2 initial_point, const DiagramSettings &settings) const
{
    Orbit orbit;
    orbit.initial_point = initial_point;
    orbit.x_data.reserve(settings.max_iterations);
    orbit.y_data.reserve(settings.max_iterations);

    ImVec2 current_point = initial_point;
    bool calculation_error = false; // ★ 変数名変更

    for (int i = 0; i < settings.max_iterations; ++i)
    {
        // 1. 子クラスが実装した数式を呼び出す
        current_point = this->mapFunction(current_point, settings);

        // 2. ★「計算エラー」判定 (NaN または 無限大) ★
        if ((!settings.allow_negative_values && current_point.x < 0.0f) || // 設定に応じて d < 0 を許容する
            std::isnan(current_point.x) || std::isnan(current_point.y) ||
            std::isinf(current_point.x) || std::isinf(current_point.y))
        {
            calculation_error = true;
            if (settings.stop_on_error)
            {
                break; // 計算打ち切り
            }
        }

        // 3. データをImPlot形式で格納
        orbit.x_data.push_back(current_point.x);
        orbit.y_data.push_back(current_point.y);
    }

    // 4. 「軌道ごと捨てる」判定
    if (calculation_error && settings.discard_on_error)
    {
        orbit.x_data.clear();
        orbit.y_data.clear();
    }

    return orbit;
}