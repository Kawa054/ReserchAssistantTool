#include "StandardMap.h"
#include <cmath> // sin, fmod のために必要

// M_PI (円周率) を定義
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 2*PI の定数
const double TWO_PI = 2.0 * M_PI;

StandardMap::StandardMap() {}
StandardMap::~StandardMap() {}

ImVec2 StandardMap::mapFunction(const ImVec2 &point, const DiagramSettings &settings) const
{
    const float K = settings.param_N;

    const float theta_current = point.x;
    const float p_current = point.y;

    // ★ 変数名を p_next, theta_next に統一
    float p_next = p_current + K * sinf(theta_current);
    float theta_next = theta_current + p_next;

    // ★ theta_next を 2*PI でモジュロ
    theta_next = fmodf(theta_next, (float)TWO_PI);
    if (theta_next < 0.0f)
    {
        theta_next += (float)TWO_PI;
    }

    // ★ p_next も 2*PI でモジュロ
    p_next = fmodf(p_next, (float)TWO_PI);
    if (p_next < 0.0f)
    {
        p_next += (float)TWO_PI;
    }

    return ImVec2(theta_next, p_next);
}