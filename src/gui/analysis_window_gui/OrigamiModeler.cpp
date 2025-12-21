// ★重要: この定義は必ずファイルの先頭に書く
#define GLM_ENABLE_EXPERIMENTAL

#include "OrigamiModeler.h"
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include <cmath>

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

    // 3. 初期リング生成
    GenerateInitialModel(d0, rho0, m_l_L.back(), m_l_R.back(), m_N);
    RecalculateNormals();
}

bool OrigamiModeler::Step(const DiagramSettings &settings)
{
    if (m_currentStep >= settings.max_iterations)
    {
        return false;
    }

    for (int i = 0; i < m_n; i++)
    {
        // 毎回のジグザグの3点を取得
        glm::dvec3 r_U1 = glm::dvec3(m_vertices[m_currentZigzagIndices[0]].Position);
        glm::dvec3 r_U2 = glm::dvec3(m_vertices[m_currentZigzagIndices[1]].Position);
        glm::dvec3 r_U3 = glm::dvec3(m_vertices[m_currentZigzagIndices[2]].Position);
        int MV_sign = (m_sigma[i] == "M" ? 1 : -1);

        std::cout << m_d << std::endl;
        if (i == 0)
        {
            // 初期だけ更新なし
            if (m_currentStep != 0)
            {
                m_d = f1(r_U1, r_U3);
                m_rho = f2(r_U1, r_U2, r_U3, m_d, m_l_L.back(), m_l_R.back());
            }
            GenerateNextZigzag(m_d, m_rho, pow(m_s, m_currentStep - 1) * m_l_L.back(), pow(m_s, m_currentStep - 1) * m_l_R.back(), pow(m_s, m_currentStep - 1) * m_l_L[i], pow(m_s, m_currentStep - 1) * m_l_M[i], pow(m_s, m_currentStep - 1) * m_l_R[i], m_N, MV_sign, m_k[i]);
        }
        else if (i == m_n - 1)
        {
            // ドリフト処理 + スケーリングの調整
            m_d = f1(r_U1, r_U3);
            m_rho = f2(r_U1, r_U2, r_U3, m_d, m_l_L[i], m_l_R[i]);
            GenerateNextZigzag(m_d + m_mu, m_rho, m_l_L.back(), m_l_R.back(), pow(m_s, m_currentStep) * m_l_L[i], pow(m_s, m_currentStep - 1) * m_l_M[i], pow(m_s, m_currentStep) * m_l_R[i], m_N, MV_sign, m_k[i]);
        }
        else
        {
            m_d = f1(r_U1, r_U3);
            m_rho = f2(r_U1, r_U2, r_U3, m_d, m_l_L[i], m_l_R[i]);
            GenerateNextZigzag(m_d, m_rho, pow(m_s, m_currentStep - 1) * m_l_L[i - 1], pow(m_s, m_currentStep - 1) * m_l_R[i - 1], pow(m_s, m_currentStep - 1) * m_l_L[i], pow(m_s, m_currentStep - 1) * m_l_M[i], pow(m_s, m_currentStep - 1) * m_l_R[i], m_N, MV_sign, m_k[i]);
        }
    }
    m_currentStep++;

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
    double x = glm::dot(v / glm::normalize(v), e_X);
    double y = glm::dot(glm::cross(-v / glm::normalize(v), e_X), u);

    return std::atan2(y, x);
}

glm::dvec3 OrigamiModeler::rotate_around_x_axis(glm::dvec3 point, double theta) const
{
    return glm::rotateX(point, theta);
}

glm::dvec3 OrigamiModeler::get_three_sphere_intersection(glm::dvec3 r_U1, glm::dvec3 r_U2, glm::dvec3 r_U3, double d, double rho, double l_L, double l_R, double r1, double r2, double r3, double MV_sign) const
{
    // ローカル座標のベクトルを計算するので、簡約化した式は使えない
    glm::dvec3 u21 = r_U2 - r_U1;
    glm::dvec3 u31 = r_U3 - r_U1;
    double dist_12 = glm::length(u21); // |U2 - U1|
    glm::dvec3 e1 = glm::normalize(u21);
    glm::dvec3 plane_normal = glm::cross(u21, u31);
    glm::dvec3 e3 = glm::normalize(plane_normal);
    glm::dvec3 e2 = glm::cross(e3, e1);
    double e1_comp = (r1 * r1 + dist_12 * dist_12 - r2 * r2) / (2.0 * dist_12);

    double u31_dot_e1 = glm::dot(u31, e1);
    double u31_dot_e2 = glm::dot(u31, e2);

    double e2_comp = (r1 * r1 - r3 * r3 + glm::dot(u31, u31) - 2.0 * e1_comp * u31_dot_e1) / (2.0 * u31_dot_e2);

    double inside_root = r1 * r1 - e1_comp * e1_comp - e2_comp * e2_comp;
    double e3_comp = MV_sign * std::sqrt(max_zero(inside_root));

    return r_U1 + e1_comp * e1 + e2_comp * e2 + e3_comp * e3;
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

void OrigamiModeler::GenerateNextZigzag(double d, double rho, double l_L, double l_R, double r1, double r2, double r3, int N, double MV_sign, int k)
{
    std::vector<int> nextZigzagIndices; // 今回作成するジグザグ情報用配列
    int start_vertex_count = (int)m_vertices.size();

    // 前回のジグザグを使用
    glm::dvec3 r_U1 = glm::dvec3(m_vertices[m_currentZigzagIndices[0]].Position);
    glm::dvec3 r_U2 = glm::dvec3(m_vertices[m_currentZigzagIndices[1]].Position);
    glm::dvec3 r_U3 = glm::dvec3(m_vertices[m_currentZigzagIndices[2]].Position);

    // 三球交差点を求め頂点へ追加
    glm::dvec3 nextP = get_three_sphere_intersection(r_U1, r_U2, r_U3, d, rho, l_L, l_R, r1, r2, r3, MV_sign);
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
        glm::vec3 normal = glm::normalize(glm::cross(v1 - v0, v2 - v0));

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