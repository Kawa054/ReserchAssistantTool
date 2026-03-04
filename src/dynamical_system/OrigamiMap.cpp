#include "OrigamiMap.h"
#include <cmath>
#include <limits>
#include <algorithm>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ---------------------------------------------------------
// 内部用: 軽量3次元ベクトル構造体 (Numpyの代替)
// ---------------------------------------------------------
struct Vec3
{
    double x, y, z;

    Vec3() : x(0), y(0), z(0) {}
    Vec3(double _x, double _y, double _z) : x(_x), y(_y), z(_z) {}

    Vec3 operator+(const Vec3 &v) const { return Vec3(x + v.x, y + v.y, z + v.z); }
    Vec3 operator-(const Vec3 &v) const { return Vec3(x - v.x, y - v.y, z - v.z); }
    Vec3 operator*(double s) const { return Vec3(x * s, y * s, z * s); }
    Vec3 operator/(double s) const { return Vec3(x / s, y / s, z / s); }

    double dot(const Vec3 &v) const { return x * v.x + y * v.y + z * v.z; }

    Vec3 cross(const Vec3 &v) const
    {
        return Vec3(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x);
    }

    double norm() const { return std::sqrt(x * x + y * y + z * z); }

    Vec3 normalized() const
    {
        double n = norm();
        if (n < 1e-9)
            return Vec3(0, 0, 0);
        return *this / n;
    }
};

// グローバル演算子 (double * Vec3)
Vec3 operator*(double s, const Vec3 &v) { return Vec3(v.x * s, v.y * s, v.z * s); }

// ---------------------------------------------------------
// OrigamiMap 実装
// ---------------------------------------------------------

OrigamiMap::OrigamiMap(OrigamiDataManager *manager)
    : m_manager(manager)
{
}

OrigamiMap::~OrigamiMap()
{
}

ImVec2 OrigamiMap::mapFunction(const ImVec2 &point, const DiagramSettings &settings) const
{
    // データチェック
    if (!m_manager)
        return point;
    const OrigamiData &data = m_manager->GetData();
    if (!data.isLoaded || data.n == 0)
        return point;

    // 初期状態 (d, rho)
    double d_curr = point.x;
    double rho_curr = point.y;

    // NaN定数定義
    const float nan_val = std::numeric_limits<float>::quiet_NaN();

    // -----------------------------------------------------------
    // ループ処理の準備
    // Pythonコードでは Ring 3 (末尾) の出力が Ring 0 (先頭) の入力となっているため、
    // 「現在の脚の長さ」の初期値は、リストの最後の要素から取得します。
    // -----------------------------------------------------------
    double cur_L = data.l_L.back();
    double cur_R = data.l_R.back();

    // モジュール数 N (摂動パラメータ関連)
    int N = data.N;
    if (N <= 0)
        N = 12; // 安全策

    double s = data.s;   // スケ―リングパラメータ
    double mu = data.mu; // ドリフトパラメータ

    // 各ステップ (Ring 0 -> Ring 1 -> ... -> Ring n-1) を計算
    for (int i = 0; i < data.n; ++i)
    {
        // パラメータ取得 (配列外参照防止)
        if (i >= data.l_L.size())
            break;

        double tgt_L = data.l_L[i]; // r3
        double tgt_M = data.l_M[i]; // r2
        double tgt_R = data.l_R[i]; // r1

        // スケーリングを最後のみ行う
        if (i == data.n)
        {
            tgt_L = s * data.l_L[i]; // r3
            tgt_R = s * data.l_R[i]; // r1
        }

        // Sigma (M=1.0, V=-1.0)
        double sigma_val = 1.0;
        if (i < data.sigma.size())
        {
            sigma_val = (data.sigma[i] == "M") ? 1.0 : -1.0;
        }

        // 1. 写像 F を適用
        // Python: f(d, rho, l_L, l_R, N, r1, r2, r3, sigma)
        // Note: Pythonコードでは引数順序が (..., r3, r2, r1) ではなく (..., r1, r2, r3) となっていたり
        // 変数名と意味の対応に注意が必要です。ここではPythonの実装ロジックに忠実に合わせます。
        // Python呼び出し: f(..., l_vals[i][2], l_vals[i][1], l_vals[i][0], ...) -> r1=R, r2=M, r3=L

        ImVec2 resF = funcF(d_curr, rho_curr, cur_L, cur_R, N, tgt_R, tgt_M, tgt_L, sigma_val, settings.allow_negative_values);

        if (std::isnan(resF.x) || std::isnan(resF.y) || (!settings.allow_negative_values && resF.x < 0.0))
        {
            // d < 0 もエラーとして扱う
            return ImVec2(nan_val, nan_val);
        }
        d_curr = resF.x;
        rho_curr = resF.y;

        // Fを通ったので、現在の脚の長さはターゲットのものになる
        cur_L = tgt_L;
        cur_R = tgt_R;

        // 2. 写像 G を適用するかチェック (k[i] == 1 の場合)
        // Pythonコードでは交互にかけているが、ここではデータ駆動にする
        bool apply_g = false;
        if (i < data.k.size() && data.k[i] != 0)
        {
            apply_g = true;
        }

        if (apply_g)
        {
            // Gへの入力は、現在のRingのパラメータ (L, R)
            // Python: g(d, rho, l_L, l_R, N)
            ImVec2 resG = funcG(d_curr, rho_curr, cur_L, cur_R, N);

            if (std::isnan(resG.x) || std::isnan(resG.y) || (!settings.allow_negative_values && resG.x < 0.0))
            {
                // d < 0 もエラーとして扱う
                return ImVec2(nan_val, nan_val);
            }
            d_curr = resG.x;
            rho_curr = resG.y;

            // 重要: G写像は H(L, R) -> H(R, L) への変換を含むため、
            // 次のステップに対して「現在の脚の長さ」の左右を入れ替える必要がある
            std::swap(cur_L, cur_R);
        }
    }

    // scaling and add drifts
    d_curr = (float)(d_curr / s + mu);
    return ImVec2(d_curr, (float)rho_curr);
}

// ---------------------------------------------------------
// 写像 F の実装 (三球交差)
// ---------------------------------------------------------
ImVec2 OrigamiMap::funcF(double d, double rho,
                         double cur_L, double cur_R,
                         int N,
                         double r1, double r2, double r3,
                         double sigma,
                         bool allow_negative_values) const
{
    const float nan_val = std::numeric_limits<float>::quiet_NaN();
    const double eps = 1e-9;

    // --- 特異点フィルタ (入力時点) ---
    // dが極小の場合、角度計算が不定になり暴れるため、ここで弾く
    if (std::abs(d) < 1e-4)
        return ImVec2(nan_val, nan_val);

    double tan_val = std::tan(M_PI / (double)N);

    // r_U1, r_U3
    Vec3 r_U1(0, d, d / tan_val);
    Vec3 r_U3(0, -d, d / tan_val);

    // r_U2 の計算
    double denom = (2 * cur_L * (2 * d));
    if (std::abs(denom) < eps)
        return ImVec2(nan_val, nan_val);

    double u2_term = (cur_L * cur_L + (2 * d) * (2 * d) - cur_R * cur_R) / denom;
    // 許容誤差を含めてチェック
    if (1.0 - u2_term * u2_term < -eps)
        return ImVec2(nan_val, nan_val);

    double sqrt_u2 = std::sqrt(std::max(0.0, 1.0 - u2_term * u2_term));
    Vec3 r_U2 = Vec3(0, d - cur_L * u2_term, d / tan_val) +
                cur_L * sqrt_u2 * Vec3(std::cos(rho), 0, std::sin(rho));

    // 三球交差
    Vec3 vec_U12 = r_U2 - r_U1;
    Vec3 vec_U13 = r_U3 - r_U1;
    double norm_U12 = vec_U12.norm();
    if (norm_U12 < eps)
        return ImVec2(nan_val, nan_val);

    Vec3 vec_e1 = vec_U12 / norm_U12;
    double U13_e1 = vec_U13.dot(vec_e1);

    double denom_e2 = std::sqrt((2 * d) * (2 * d) - U13_e1 * U13_e1);
    if (std::isnan(denom_e2) || denom_e2 < eps)
        return ImVec2(nan_val, nan_val);

    Vec3 vec_e2 = (vec_U13 - U13_e1 * vec_e1) / denom_e2;
    double U13_e2 = vec_U13.dot(vec_e2);
    if (std::abs(U13_e2) < eps)
        return ImVec2(nan_val, nan_val);

    double e1 = (r1 * r1 + norm_U12 * norm_U12 - r2 * r2) / (2 * norm_U12);
    double e2 = ((r1 * r1 - r3 * r3 + U13_e1 * U13_e1) + U13_e2 * U13_e2 - 2 * e1 * U13_e1) / (2 * U13_e2);
    double term_e3 = r1 * r1 - e1 * e1 - e2 * e2;

    // 許容誤差を含めてチェック
    if (term_e3 < -eps)
        return ImVec2(nan_val, nan_val);

    // 複号の選択 (sigma)
    double e3 = sigma * std::sqrt(std::max(0.0, term_e3));
    Vec3 vec_e3 = vec_e1.cross(vec_e2);
    Vec3 r_V_sigma = r_U1 + e1 * vec_e1 + e2 * vec_e2 + e3 * vec_e3;

    // 次のステップへの変換
    Vec3 r_U1_next = r_V_sigma;

    double c = std::cos(2 * M_PI / (double)N);
    double s = std::sin(2 * M_PI / (double)N);

    // 回転 (U3_next)
    Vec3 r_U3_next(
        r_U1_next.x,
        c * r_U1_next.y - s * r_U1_next.z,
        s * r_U1_next.y + c * r_U1_next.z);

    // -----------------------------------------------------------------
    // 【修正】d_next の計算（絶対値に戻し、特異点を弾く）
    // -----------------------------------------------------------------
    double dist_next = (r_U3_next - r_U1_next).norm();
    double d_next = dist_next / 2.0;

    Vec3 n_vector = Vec3(0, std::cos(M_PI / (double)N), std::sin(M_PI / (double)N));

    // 対称の場合に打ち切るため。折り返し部分を
    if (!allow_negative_values && (r_U3_next - r_U1_next).dot(n_vector) > 0)
    {
        return ImVec2(nan_val, nan_val);
    }

    // rho_next の計算
    double l_next_L = r3;
    double l_next_R = r1;
    double denom_v = (2 * l_next_L * dist_next); // 2*d_next = dist_next
    if (std::abs(denom_v) < eps)
        return ImVec2(nan_val, nan_val);

    double geom_term = l_next_L * l_next_L + dist_next * dist_next - l_next_R * l_next_R;

    Vec3 base_diff = r_U3_next - r_U1_next;
    Vec3 term2 = (l_next_L * geom_term / denom_v) * (base_diff / dist_next);
    Vec3 r_U2_next = r_U3; // 定義による
    Vec3 v = r_U2_next - (r_U1_next + term2);

    double norm_v = v.norm();
    if (norm_v < eps)
        return ImVec2(nan_val, nan_val);

    Vec3 e_x(1, 0, 0);
    Vec3 v_norm = v / norm_v;

    double cos_comp = v_norm.dot(e_x);

    Vec3 base_vector = base_diff / dist_next;
    double sin_comp_raw = v_norm.cross(e_x).dot(base_vector);

    double rho_next = std::atan2(-sin_comp_raw, cos_comp);

    return ImVec2((float)d_next, (float)rho_next);
}

// ---------------------------------------------------------
// 写像 G の実装 (Explicit formula)
// ---------------------------------------------------------
ImVec2 OrigamiMap::funcG(double d, double rho, double l_L, double l_R, int N) const
{
    const float nan_val = std::numeric_limits<float>::quiet_NaN();

    // 変数マッピング (Python: r3=l_L, r1=l_R)
    double r3 = l_L;
    double r1 = l_R;

    // S_sqrt 計算
    double term_inside = 16 * d * d * r3 * r3 - std::pow(4 * d * d + r3 * r3 - r1 * r1, 2);
    if (term_inside < -1e-9)
        return ImVec2(nan_val, nan_val);

    double S_sqrt = std::sqrt(std::max(0.0, term_inside));
    double tan_pi_N = std::tan(M_PI / (double)N);
    double cot_val = 1.0 / tan_pi_N;
    double sin_val = std::sin(M_PI / (double)N);

    // K
    double K = 4 * d * d * cot_val + std::sin(rho) * S_sqrt;

    // d_star
    if (std::abs(d) < 1e-9)
        return ImVec2(nan_val, nan_val);
    double d_star = (sin_val / (4 * d)) * std::sqrt(std::pow(r3 * r3 - r1 * r1, 2) + K * K);

    // rho_star 計算用の Y, X
    double Y_term = -std::cos(rho) * S_sqrt * std::sqrt(std::pow(r1 * r1 - r3 * r3, 2) + K * K);

    double term_X_inner = K * (cot_val * std::sin(rho) * S_sqrt - 4 * d * d) +
                          cot_val * std::pow(r1 * r1 - r3 * r3, 2);
    double X_term = -sin_val * term_X_inner;

    double rho_star = std::atan2(X_term, Y_term);

    return ImVec2((float)d_star, (float)rho_star);
}