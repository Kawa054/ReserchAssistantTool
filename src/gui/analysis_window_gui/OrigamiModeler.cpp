// ★重要: この定義は必ずファイルの先頭に書く
#define GLM_ENABLE_EXPERIMENTAL

#include "OrigamiModeler.h"
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include "OrigamiMap.h"
#include <cmath>
#include <limits>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

OrigamiModeler::OrigamiModeler(OrigamiDataManager *manager)
    : m_manager(manager)
{
}

void OrigamiModeler::Initialize(const DiagramSettings &settings, double d0, double rho0)
{
    // 1. リセット
    m_vertices.clear();
    m_indices.clear();
    m_currentZigzagIndices.clear();

    // 2. パラメータ初期化
    m_N = (int)settings.param_N;
    if (m_N < 3)
        m_N = 3;

    // 3. モデリング用定数をデータマネージャから取得
    OrigamiData data = m_manager->GetData();
    m_n = data.n;
    m_s = data.s;
    m_mu = data.mu;
    m_k = data.k;
    m_sigma = data.sigma;
    m_l_L = data.l_L;
    m_l_R = data.l_R;
    m_l_M = data.l_M;
    m_d = d0;
    m_rho = rho0;
    m_currentStep = 0;

    m_is_symmetric = true;
    for (int i = 0; i < data.n; ++i)
    {
        if (std::abs(m_l_L[i] - m_l_R[i]) > 1e-6)
        {
            m_is_symmetric = false;
            break;
        }
    }

    // 3. 初期リング生成
    double left = m_l_L.back(), right = m_l_R.back();
    if (m_k.back() == 1) std::swap(left,right);
    GenerateInitialModel(d0, rho0, left, right, m_N);
    RecalculateNormals();
}

bool OrigamiModeler::Step(const DiagramSettings &settings)
{
    if (m_currentStep >= settings.max_iterations)
    {
        return false;
    }

    // A failed intermediate stage must never appear in the viewer or OBJ.
    const auto vertices = m_vertices.size(), indices = m_indices.size();
    const auto row = m_currentZigzagIndices;
    const double d = m_d, rho = m_rho;
    if (advanceRing(settings)) return true;
    m_vertices.resize(vertices);
    m_indices.resize(indices);
    m_currentZigzagIndices = row;
    m_d = d;
    m_rho = rho;
    return false;
}

bool OrigamiModeler::advanceRing(const DiagramSettings &settings)
{
    OrigamiMap mapSystem(m_manager);

    for (int i = 0; i < m_n; i++)
    {
        // 1. インデックスの解決
        // i=0 のときは前のリングの最後(n-1)から接続、それ以外は i-1 から接続
        int prev_idx = (i == 0) ? m_n - 1 : i - 1;

        // 毎回のジグザグの3点を取得（これは prev_idx に対応するジグザグの頂点）
        glm::dvec3 r_U1 = glm::dvec3(m_vertices[m_currentZigzagIndices[0]].Position);
        glm::dvec3 r_U2 = glm::dvec3(m_vertices[m_currentZigzagIndices[1]].Position);
        glm::dvec3 r_U3 = glm::dvec3(m_vertices[m_currentZigzagIndices[2]].Position);

        int MV_sign = (m_sigma[i] == "M" ? 1 : -1);

        // 2. 前回のジグザグの長さを取得
        double prev_lL = m_l_L[prev_idx];
        double prev_lR = m_l_R[prev_idx];

        // 3. スワップ処理 (Case 1 対策)
        // 前回のステップがCase 1 (k=1) だった場合、前回のジグザグの「出力」としての左右は入れ替わっている
        if (m_k[prev_idx] == 1)
        {
            std::swap(prev_lL, prev_lR);
        }

        // 4. d, rho の計算と次世代の生成
        if (m_is_symmetric)
        {
            // 対称系: d < 0 になると三球交差の法線が反転するため、MV_signを反転して生成を補正する
            int effective_MV_sign = (m_d < 0.0) ? -MV_sign : MV_sign;

            if (!GenerateNextZigzag(m_d, m_rho, prev_lL, prev_lR, m_l_L[i], m_l_M[i], m_l_R[i], m_N, effective_MV_sign, m_k[i]))
            {
                return false;
            }

            // 次の段のための m_d, m_rho 更新 (OrigamiMap と同じ数式で順方向計算)
            ImVec2 resF = mapSystem.funcFSymmetric(m_d, m_rho, prev_lL, prev_lR, m_N, m_l_R[i], m_l_M[i], m_l_L[i], MV_sign, settings.allow_negative_values);
            if (std::isnan(resF.x))
                return false;

            m_d = resF.x;
            m_rho = resF.y;

            if (m_k[i] == 1)
            {
                ImVec2 resG = mapSystem.funcGSymmetric(m_d, m_rho, m_l_L[i], m_N);
                if (std::isnan(resG.x))
                    return false;
                m_d = resG.x;
                m_rho = resG.y;
            }

            if (i == m_n - 1)
            {
                m_d += m_mu; // リングの最後にドリフトを加算
            }
        }
        else
        {
            // 非対称系: これまで通りモデル上の頂点距離から逆算する
            if (i == 0)
            {
                // 初回ステップ(currentStep==0)以外は、前の形状から d, rho を計測
                if (m_currentStep != 0)
                {
                    m_d = f1(r_U1, r_U3);
                    m_rho = f2(r_U1, r_U2, r_U3, m_d, prev_lL, prev_lR);
                }
                if (!GenerateNextZigzag(m_d, m_rho, prev_lL, prev_lR, m_l_L[i], m_l_M[i], m_l_R[i], m_N, MV_sign, m_k[i]))
                {
                    return false;
                }
            }
            else
            {
                // ドリフト項の適用判定 (i == m_n - 1 の場合のみ)
                double current_d = f1(r_U1, r_U3);
                if (i == m_n - 1)
                {
                    current_d += m_mu; // ドリフト加算
                }
                m_d = current_d;

                m_rho = f2(r_U1, r_U2, r_U3, m_d - (i == m_n - 1 ? m_mu : 0.0), prev_lL, prev_lR);

                if (!GenerateNextZigzag(m_d, m_rho, prev_lL, prev_lR, m_l_L[i], m_l_M[i], m_l_R[i], m_N, MV_sign, m_k[i]))
                {
                    return false;
                }
            }
        }
    }

    m_currentStep++;

    // スケーリングの適用
    for (int i = 0; i < m_n; i++)
    {
        m_l_L[i] = m_s * m_l_L[i];
        m_l_R[i] = m_s * m_l_R[i];
        m_l_M[i] = m_s * m_l_M[i];
    }
    RecalculateNormals();

    return true;
}

double OrigamiModeler::max_zero(double x) const { return std::max(0.0, x); }
double OrigamiModeler::calc_alpha(double d, double l_L, double l_R) const
{
    if (std::abs(d) < 1e-9)
        return 0.0;
    return (l_L * l_L + 4 * d * d - l_R * l_R) / (4 * l_L * d);
}
double OrigamiModeler::calc_beta(double d, double l_L, double l_R) const
{
    double alpha = calc_alpha(d, l_L, l_R);
    return std::sqrt(max_zero(1 - alpha * alpha));
}

double OrigamiModeler::f1(glm::dvec3 r_U1, glm::dvec3 r_U3) const
{
    return glm::length(r_U1 - r_U3) / 2.0;
}

double OrigamiModeler::f2(glm::dvec3 r_U1, glm::dvec3 r_U2, glm::dvec3 r_U3, double d, double l_L, double l_R) const
{
    glm::dvec3 e_X(1, 0, 0);
    glm::dvec3 u = (r_U3 - r_U1) / (2.0 * d);
    glm::dvec3 v = r_U2 - r_U1 - (l_L * calc_alpha(d, l_L, l_R)) * u;
    // Both atan2 arguments have the same scale. Component-wise division
    // loses the direction and produces 0/0 for axis-aligned vectors.
    double x = glm::dot(v, e_X);
    double y = glm::dot(glm::cross(-v, e_X), u);

    return std::atan2(y, x);
}

glm::dvec3 OrigamiModeler::rotate_around_x_axis(glm::dvec3 point, double theta) const
{
    return glm::rotateX(point, theta);
}

glm::dvec3 OrigamiModeler::get_three_sphere_intersection(glm::dvec3 r_U1, glm::dvec3 r_U2, glm::dvec3 r_U3, double d, double rho, double l_L, double l_R, double r1, double r2, double r3, double MV_sign) const
{
    // --- 1. Define Local Coordinate System (Source: 802-803) ---
    // Origin is at r_U1.

    // e1 definition: unit vector along U1->U2
    glm::dvec3 u21 = r_U2 - r_U1;
    double dist_u21 = glm::length(u21); // |r_U2 - r_U1|
    glm::dvec3 e1 = glm::normalize(u21);

    // e2 definition: derived from U3
    // According to the paper, e2 is in the plane of U1,U2,U3 and perpendicular to e1.
    // It is calculated by projecting U3 onto the plane perpendicular to e1.
    glm::dvec3 u31 = r_U3 - r_U1;
    double u31_dot_e1 = glm::dot(u31, e1);

    // Gram-Schmidt orthogonalization to get the vector component perpendicular to e1
    glm::dvec3 u31_perp = u31 - u31_dot_e1 * e1;
    glm::dvec3 e2 = glm::normalize(u31_perp);

    // e3 definition: e3 = e1 x e2
    glm::dvec3 e3 = glm::cross(e1, e2);

    // --- 2. Calculate Coefficients (Source: 804-806) ---
    // We denote the coefficients as epsilon_1, epsilon_2, epsilon_3 corresponding to e1, e2, e3.

    // Calculate epsilon_1 (Equation B1) [cite: 804]
    // e1 = (r1^2 + |u21|^2 - r2^2) / (2 * |u21|)
    double epsilon_1 = (r1 * r1 + dist_u21 * dist_u21 - r2 * r2) / (2.0 * dist_u21);

    // Calculate epsilon_2 (Equation B2)
    // Need dot product of (r_U3 - r_U1) and e2.
    double u31_dot_e2 = glm::dot(u31, e2);

    // The formula in the paper:
    // e2 = (1 / (2 * (u31 . e2))) * (r1^2 - r3^2 + (u31 . e1)^2 + (u31 . e2)^2 - 2 * epsilon_1 * (u31 . e1))
    // Note: ((r_U3 - r_U1) . e1) is u31_dot_e1
    //       ((r_U3 - r_U1) . e2) is u31_dot_e2
    double term1 = r1 * r1 - r3 * r3;
    double term2 = u31_dot_e1 * u31_dot_e1;
    double term3 = u31_dot_e2 * u31_dot_e2;
    double term4 = 2.0 * epsilon_1 * u31_dot_e1;

    double epsilon_2 = (term1 + term2 + term3 - term4) / (2.0 * u31_dot_e2);

    // Calculate epsilon_3 (Equation B3) [cite: 806]
    // e3 = +/- sqrt(r1^2 - epsilon_1^2 - epsilon_2^2)
    // The sign corresponds to MV_sign (Source: 810)
    double inside_root = r1 * r1 - epsilon_1 * epsilon_1 - epsilon_2 * epsilon_2;

    // 負の値になった場合は計算不能としてNaNを返す (許容誤差 -1e-5)
    if (inside_root < -1e-5)
        return glm::dvec3(std::numeric_limits<double>::quiet_NaN());

    // 微小な負の値は0とみなす
    if (inside_root < 0.0)
        inside_root = 0.0;
    double epsilon_3 = MV_sign * std::sqrt(inside_root);

    // --- 3. Construct the Intersection Vertex V (Source: 811) ---
    // r_V = r_U1 + epsilon_1 * e1 + epsilon_2 * e2 + epsilon_3 * e3
    return r_U1 + epsilon_1 * e1 + epsilon_2 * e2 + epsilon_3 * e3;
}

void OrigamiModeler::GenerateInitialModel(double d0, double rho0, double l_L, double l_R, int N)
{
    // 初期頂点の生成
    double common_part = d0 / std::tan(M_PI / N);
    glm::dvec3 U1(0.0, d0, common_part);
    glm::dvec3 U3(0.0, -d0, common_part);
    glm::dvec3 U2 = U1 + glm::dvec3(0.0, -l_L * calc_alpha(d0, l_L, l_R), 0.0) + l_L * calc_beta(d0, l_L, l_R) * glm::dvec3(std::cos(rho0), 0.0, std::sin(rho0));

    // 法線ベクトル情報も入れておく
    m_vertices.push_back({U1, glm::vec3(0)});
    m_vertices.push_back({U2, glm::vec3(0)});
    m_vertices.push_back({U3, glm::vec3(0)});

    // 初期のジグザグを0, 1, 2として登録
    m_currentZigzagIndices = {0, 1, 2};
    int vertex_num = 2;

    for (int i = 0; i < N - 1; ++i)
    {
        double rot_angle = (2.0 * M_PI / N) * (i + 1);
        glm::dvec3 rotated_U = rotate_around_x_axis(U2, rot_angle);
        glm::dvec3 rotated_V_prime = rotate_around_x_axis(U3, rot_angle);

        // 最後のジグザグ以外
        if (i != N - 2)
        {
            m_vertices.push_back({rotated_U, glm::vec3(0)});
            m_vertices.push_back({rotated_V_prime, glm::vec3(0)});

            int idx1 = vertex_num + (2 * i) + 1;
            int idx2 = idx1 + 1;
            // int idx3 = idx1 + 2;
            m_currentZigzagIndices.push_back(idx1);
            m_currentZigzagIndices.push_back(idx2);
        }
        // 最後のジグザグの処理(作る頂点数が異なる)
        else
        {
            m_vertices.push_back({rotated_U, glm::vec3(0)});
            int idx2 = vertex_num + (2 * i) + 1;
            m_currentZigzagIndices.push_back(idx2);
        }
    }
}

bool OrigamiModeler::GenerateNextZigzag(double d, double rho, double l_L, double l_R, double nextL, double nextM, double nextR, int N, double MV_sign, int k)
{
    std::vector<int> nextZigzagIndices; // 今回作成するジグザグ情報用配列
    int start_vertex_count = (int)m_vertices.size();

    // 前回のジグザグを使用
    glm::dvec3 r_U1 = glm::dvec3(m_vertices[m_currentZigzagIndices[0]].Position);
    glm::dvec3 r_U2 = glm::dvec3(m_vertices[m_currentZigzagIndices[1]].Position);
    glm::dvec3 r_U3 = glm::dvec3(m_vertices[m_currentZigzagIndices[2]].Position);

    // 三球交差点を求め頂点へ追加
    // F uses distances (R, M, L) to (U1, U2, U3), before the optional g.
    glm::dvec3 nextP = get_three_sphere_intersection(r_U1, r_U2, r_U3, d, rho, l_L, l_R, nextR, nextM, nextL, MV_sign);

    // 計算結果がNaNの場合は失敗として処理
    if (!std::isfinite(nextP.x) || !std::isfinite(nextP.y) || !std::isfinite(nextP.z) ||
        glm::length(nextP) > std::numeric_limits<float>::max())
        return false;

    m_vertices.push_back({glm::vec3(nextP), glm::vec3(0)});

    int idx_P = start_vertex_count;

    int idx_r_U1 = m_currentZigzagIndices[0];
    int idx_r_U2 = m_currentZigzagIndices[1];
    int idx_r_U3 = m_currentZigzagIndices[2];

    // 頂点の接続情報を追加
    m_indices.push_back(idx_r_U1);
    m_indices.push_back(idx_r_U2);
    m_indices.push_back(idx_P); // 3頂点U1, U2, Pの面を作る
    m_indices.push_back(idx_r_U2);
    m_indices.push_back(idx_r_U3);
    m_indices.push_back(idx_P); // 3頂点U2, U3, Pの面を作る

    if (k == 0)
    {
        // Gなし → 初期の頂点をずらしてP, U3にしておく(下でR_x(2π/N)Pを入れる)
        nextZigzagIndices.push_back(idx_P);
        nextZigzagIndices.push_back(idx_r_U3);
    }
    else
    {
        // Gあり → 初期の頂点をP, U3にしておく(下でR_x(2π/N)Pを入れる)// 行わない場合, 初期の頂点をP, U3にしておく(下でR_x(2π/N)Pを入れる)
        nextZigzagIndices.push_back(idx_r_U1);
        nextZigzagIndices.push_back(idx_P);
        nextZigzagIndices.push_back(idx_r_U3);
    }

    for (int i = 0; i < N - 1; ++i)
    {
        double rot_angle = (2.0 * M_PI / N) * (i + 1);
        glm::dvec3 rotated_P = rotate_around_x_axis(nextP, rot_angle);

        m_vertices.push_back({glm::vec3(rotated_P), glm::vec3(0)});
        int current_new_idx = start_vertex_count + i + 1;

        int v_idx1, v_idx2, v_idx3;

        if (i != N - 2)
        {
            v_idx1 = m_currentZigzagIndices[2 * (i + 1)];
            v_idx2 = m_currentZigzagIndices[2 * (i + 1) + 1];
            v_idx3 = m_currentZigzagIndices[2 * (i + 1) + 2];
            nextZigzagIndices.push_back(current_new_idx);
            nextZigzagIndices.push_back(v_idx3);
        }
        else
        {
            v_idx1 = m_currentZigzagIndices[2 * (i + 1)];
            v_idx2 = m_currentZigzagIndices[2 * (i + 1) + 1];
            v_idx3 = m_currentZigzagIndices[0];
            if (k == 0)
            {
                nextZigzagIndices.push_back(current_new_idx);
                nextZigzagIndices.push_back(v_idx3);
            }
            else
            {
                nextZigzagIndices.push_back(current_new_idx);
            }
        }
        m_indices.push_back(v_idx1);
        m_indices.push_back(v_idx2);
        m_indices.push_back(current_new_idx);
        m_indices.push_back(v_idx2);
        m_indices.push_back(v_idx3);
        m_indices.push_back(current_new_idx);
    }
    m_currentZigzagIndices = nextZigzagIndices;
    return true;
}

void OrigamiModeler::RecalculateNormals()
{
    for (auto &v : m_vertices)
        v.Normal = glm::vec3(0.0f);

    for (size_t i = 0; i < m_indices.size(); i += 3)
    {
        unsigned int i0 = m_indices[i];
        unsigned int i1 = m_indices[i + 1];
        unsigned int i2 = m_indices[i + 2];
        if (i0 >= m_vertices.size() || i1 >= m_vertices.size() || i2 >= m_vertices.size())
            continue;

        glm::vec3 v0 = m_vertices[i0].Position;
        glm::vec3 v1 = m_vertices[i1].Position;
        glm::vec3 v2 = m_vertices[i2].Position;
        const auto cross = glm::cross(v1 - v0, v2 - v0);
        const auto len = glm::length(cross);
        if (!(len>0 && std::isfinite(len))) continue;
        glm::vec3 normal = cross/len;

        m_vertices[i0].Normal += normal;
        m_vertices[i1].Normal += normal;
        m_vertices[i2].Normal += normal;
    }

    for (auto &v : m_vertices)
    {
        if (glm::length(v.Normal) > 0)
            v.Normal = glm::normalize(v.Normal);
    }
}
