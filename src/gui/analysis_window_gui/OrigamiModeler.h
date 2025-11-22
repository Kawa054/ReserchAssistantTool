#pragma once

#include <vector>
#include <cmath>
#include <algorithm>
#include <glm/glm.hpp>

#include "SettingsWindow.h"
// ★削除: #include "analysis_window_gui/ModelViewerWindow.h" (循環参照の原因)

// ★追加: OrigamiDataManagerの前方宣言 (ヘッダーだけならこれで十分)
class OrigamiDataManager;

// ★移動: ModelVertexをここで定義する (データ生成元のため)
struct ModelVertex
{
    glm::vec3 Position;
    glm::vec3 Normal;
};

struct OrigamiMeshData
{
    const std::vector<ModelVertex> &vertices;
    const std::vector<unsigned int> &indices;
};

class OrigamiModeler
{
public:
    OrigamiModeler(OrigamiDataManager *manager);

    void Initialize(const DiagramSettings &settings, double d0, double rho0);
    bool Step(const DiagramSettings &settings);

    OrigamiMeshData GetCurrentMesh() const
    {
        return {m_vertices, m_indices};
    }

    int GetCurrentStep() const { return m_currentStep; }

private:
    OrigamiDataManager *m_manager;

    // --- 状態管理 ---
    std::vector<ModelVertex> m_vertices;
    std::vector<unsigned int> m_indices;
    std::vector<int> m_currentZigzagIndices;

    // 計算用ステート
    double m_current_d = 0.0;
    double m_current_rho = 0.0;
    int m_currentStep = 0;
    double m_scaleFactor = 1.0;
    int m_N = 30;

    // --- 数学ヘルパー ---
    double max_zero(double x) const;
    double A(double d, double l, double r1, double r2) const;
    double B(double d, double l, double r1, double r2) const;
    double C(double d, double l) const;
    double L(double d, double r1) const;

    double f1(double d, double rho, double l, int N, double r1, double r2, double sigma) const;
    double f2(double d, double rho, double l, int N, double r1, double r2, double sigma) const;

    // 幾何計算
    glm::dvec3 rotate_around_x_axis(glm::dvec3 point, double theta) const;
    glm::dvec3 get_three_sphere_intersection(glm::dvec3 r_V, glm::dvec3 r_U, glm::dvec3 r_V_prime, double r1, double r2, double d, double MV_sign) const;

    // 生成ヘルパー
    void GenerateInitialModel(double d0, double rho0, double r2, int N, double scale);
    void GenerateNextZigzag(double d, double r1, double r2, int N, double MV_sign, double k, double scale);
    void RecalculateNormals();
};