// ★重要: この定義は必ずファイルの先頭に書く
#define GLM_ENABLE_EXPERIMENTAL

#include "OrigamiModeler.h"
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/rotate_vector.hpp>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace
{
    const double S_PARAM = 1.0;
    const double r01 = 1.0, r02 = 0.620284, sigma1 = 1.0, k1 = 0.0;
    const double r11 = 1.0, r12 = std::sqrt(2.0), sigma2 = 1.0, k2 = 0.0;
    const double r21 = 0.712417, r22 = 0.620284, sigma3 = 1.0, k3 = 0.0;
}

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

    m_scaleFactor = 30.0 / (double)m_N;

    m_current_d = d0;
    m_current_rho = rho0;
    m_currentStep = 0;

    // 3. 初期リング生成
    GenerateInitialModel(m_current_d, m_current_rho, r11, m_N, m_scaleFactor);

    RecalculateNormals();
}

bool OrigamiModeler::Step(const DiagramSettings &settings)
{
    if (m_currentStep >= settings.max_iterations)
    {
        return false;
    }

    double s_pow = std::pow(S_PARAM, (double)m_currentStep + 1.0);

    m_current_d = f1(m_current_d, m_current_rho, r21, m_N, r01, r02, sigma1);
    m_current_rho = f2(m_current_d, m_current_rho, r21, m_N, r01, r02, sigma1);
    GenerateNextZigzag(m_current_d, s_pow * r01, s_pow * r02, m_N, sigma1, k1, m_scaleFactor);

    m_current_d = f1(m_current_d, m_current_rho, r01, m_N, r11, r12, sigma2);
    m_current_rho = f2(m_current_d, m_current_rho, r01, m_N, r11, r12, sigma2);
    GenerateNextZigzag(m_current_d, s_pow * r11, s_pow * r12, m_N, sigma2, k2, m_scaleFactor);

    m_current_d = f1(m_current_d, m_current_rho, r11, m_N, r21, r22, sigma3);
    m_current_rho = f2(m_current_d, m_current_rho, r11, m_N, r21, r22, sigma3);
    GenerateNextZigzag(m_current_d, s_pow * r21, s_pow * r22, m_N, sigma3, k3, m_scaleFactor);

    m_currentStep++;

    RecalculateNormals();

    return true;
}

double OrigamiModeler::max_zero(double x) const { return std::max(0.0, x); }
double OrigamiModeler::A(double d, double l, double r1, double r2) const
{
    double inside = -(4 * d * d * r2 * r2 + std::pow(l, 4) - 2 * l * l * (r1 * r1 + r2 * r2) + std::pow(r1 * r1 - r2 * r2, 2)) / (r1 - d);
    return std::sqrt(max_zero(inside));
}
double OrigamiModeler::B(double d, double l, double r1, double r2) const { return -2 * d * d + l * l + r1 * r1 - r2 * r2; }
double OrigamiModeler::C(double d, double l) const { return std::sqrt(max_zero((l - d) * (d + l))); }
double OrigamiModeler::L(double d, double r1) const { return std::sqrt(max_zero(r1 - d)); }

double OrigamiModeler::f1(double d, double rho, double l, int N, double r1, double r2, double sigma) const
{
    double c_val = C(d, l);
    if (c_val == 0)
        return d;
    double sin_pi_n = std::sin(M_PI / N);
    return (sin_pi_n * (std::sin(rho) * B(d, l, r1, r2) - sigma * std::cos(rho) * L(d, r1) * A(d, l, r1, r2) + 2 * d * c_val / std::tan(M_PI / N)) / (2 * c_val));
}

double OrigamiModeler::f2(double d, double rho, double l, int N, double r1, double r2, double sigma) const
{
    double c_val = C(d, l);
    if (c_val == 0)
        return rho;
    double x = (-std::cos(rho) * B(d, l, r1, r2) - sigma * std::sin(rho) * L(d, r1) * A(d, l, r1, r2)) / (2 * c_val);
    double y = (std::cos(M_PI / N) * (sigma * std::cos(rho) * c_val * L(d, r1) * A(d, l, r1, r2) - c_val * std::sin(rho) * B(d, l, r1, r2))) / (2 * c_val * c_val) + d * std::sin(M_PI / N);
    return std::atan2(y, x);
}

glm::dvec3 OrigamiModeler::rotate_around_x_axis(glm::dvec3 point, double theta) const
{
    return glm::rotateX(point, theta);
}

glm::dvec3 OrigamiModeler::get_three_sphere_intersection(glm::dvec3 r_V, glm::dvec3 r_U, glm::dvec3 r_V_prime, double r1, double r2, double d, double MV_sign) const
{
    double r3 = r1;
    glm::dvec3 e1 = r_U - r_V;
    double norm_e1 = glm::length(e1);
    if (norm_e1 == 0)
        return r_V;
    e1 = e1 / norm_e1;
    glm::dvec3 vec_v_vp = r_V_prime - r_V;
    glm::dvec3 e2_numerator = vec_v_vp - glm::dot(vec_v_vp, e1) * e1;
    double norm_e2 = glm::length(e2_numerator);
    if (norm_e2 == 0)
        return r_V;
    glm::dvec3 e2 = -e2_numerator / norm_e2;
    glm::dvec3 e3 = glm::cross(e1, e2);
    double comp_e1 = (r1 * r1 + norm_e1 * norm_e1 - r2 * r2) / (2.0 * norm_e1);
    double dot_v_vp_e1 = glm::dot(vec_v_vp, e1);
    double dot_v_vp_e2 = glm::dot(vec_v_vp, e2);
    if (dot_v_vp_e2 == 0)
        return r_V;
    double comp_e2 = (r1 * r1 - r3 * r3 + dot_v_vp_e1 * dot_v_vp_e1 + dot_v_vp_e2 * dot_v_vp_e2 - 2.0 * comp_e1 * dot_v_vp_e1) / (2.0 * dot_v_vp_e2);
    double inside_sqrt = r1 * r1 - comp_e1 * comp_e1 - comp_e2 * comp_e2;
    double comp_e3 = MV_sign * std::sqrt(max_zero(inside_sqrt));
    return r_V + comp_e1 * e1 + comp_e2 * e2 + comp_e3 * e3;
}

void OrigamiModeler::GenerateInitialModel(double d0, double rho0, double r2, int N, double scale)
{
    double tan_pi_n = std::tan(M_PI / N);
    double common_z = d0 / tan_pi_n;
    glm::dvec3 V(0.0, -d0, common_z);
    double sqrt_part = std::sqrt(max_zero(r2 * r2 - d0 * d0));
    glm::dvec3 U_offset(sqrt_part * std::cos(rho0), 0.0, sqrt_part * std::sin(rho0));
    glm::dvec3 U = glm::dvec3(0.0, 0.0, common_z) + U_offset;
    glm::dvec3 V_prime(0.0, d0, common_z);

    m_vertices.push_back({glm::vec3(V * scale), glm::vec3(0)});
    m_vertices.push_back({glm::vec3(U * scale), glm::vec3(0)});
    m_vertices.push_back({glm::vec3(V_prime * scale), glm::vec3(0)});

    m_currentZigzagIndices = {0, 1, 2};
    int vertex_num = 2;

    for (int i = 0; i < N - 1; ++i)
    {
        double rot_angle = (2.0 * M_PI / N) * (i + 1);
        glm::dvec3 rotated_U = rotate_around_x_axis(U, -rot_angle);
        glm::dvec3 rotated_V_prime = rotate_around_x_axis(V_prime, -rot_angle);

        if (i != N - 2)
        {
            m_vertices.push_back({glm::vec3(rotated_U * scale), glm::vec3(0)});
            m_vertices.push_back({glm::vec3(rotated_V_prime * scale), glm::vec3(0)});

            int idx1 = vertex_num + (2 * i) + 1;
            int idx2 = idx1 + 1;
            int idx3 = idx1 + 2;
            m_currentZigzagIndices.push_back(idx2);
            m_currentZigzagIndices.push_back(idx3);
        }
        else
        {
            m_vertices.push_back({glm::vec3(rotated_U * scale), glm::vec3(0)});
            int idx2 = vertex_num + (2 * i) + 1;
            m_currentZigzagIndices.push_back(idx2);
        }
    }
}

void OrigamiModeler::GenerateNextZigzag(double d, double r1, double r2, int N, double MV_sign, double k, double scale)
{
    std::vector<int> nextZigzagIndices;
    int start_vertex_count = (int)m_vertices.size();

    glm::dvec3 V = glm::dvec3(m_vertices[m_currentZigzagIndices[0]].Position);
    glm::dvec3 U = glm::dvec3(m_vertices[m_currentZigzagIndices[1]].Position);
    glm::dvec3 V_prime = glm::dvec3(m_vertices[m_currentZigzagIndices[2]].Position);

    glm::dvec3 nextP = get_three_sphere_intersection(V, U, V_prime, r1 * scale, r2 * scale, d, MV_sign);

    m_vertices.push_back({glm::vec3(nextP), glm::vec3(0)});
    int idx_P = start_vertex_count;

    int idx_V = m_currentZigzagIndices[0];
    int idx_U = m_currentZigzagIndices[1];
    int idx_V_prime = m_currentZigzagIndices[2];

    m_indices.push_back(idx_V);
    m_indices.push_back(idx_U);
    m_indices.push_back(idx_P);
    m_indices.push_back(idx_U);
    m_indices.push_back(idx_V_prime);
    m_indices.push_back(idx_P);

    if (k == 0)
    {
        nextZigzagIndices.push_back(idx_P);
        nextZigzagIndices.push_back(idx_V_prime);
    }
    else
    {
        nextZigzagIndices.push_back(idx_V);
        nextZigzagIndices.push_back(idx_P);
        nextZigzagIndices.push_back(idx_V_prime);
    }

    for (int i = 0; i < N - 1; ++i)
    {
        double rot_angle = (2.0 * M_PI / N) * (i + 1);
        glm::dvec3 rotated_P = rotate_around_x_axis(nextP, -rot_angle);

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