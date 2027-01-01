#pragma once

#include <vector>
#include <cmath>
#include <algorithm>
#include <glm/glm.hpp>
#include "OrigamiDataManager.h"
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
    bool advanceRing(const DiagramSettings &settings);
    OrigamiDataManager *m_manager;

    // --- 状態管理 ---
    std::vector<ModelVertex> m_vertices;
    std::vector<unsigned int> m_indices;
    std::vector<int> m_currentZigzagIndices;

    // 計算用ステート
    double m_d = 0.0;
    double m_rho = 0.0;
    int m_currentStep = 0;
    double m_scaleFactor = 1.0;
    int m_N = 30;
    int m_n = 3;
    double m_s = 1.00;
    double m_mu = 0.00;
    bool m_is_symmetric = false;

    double m_cur_L;
    double m_cur_R;

    std::vector<int> m_k;             // 折り目の種類 (0 or 1)
    std::vector<std::string> m_sigma; // 山折り・谷折り ("V" or "M")
    std::vector<double> m_l_L;        // 左側のリンク長
    std::vector<double> m_l_M;        // 中央のリンク長
    std::vector<double> m_l_R;        // 右側のリンク長

    // --- 数学ヘルパー ---
    double max_zero(double x) const;
    double calc_alpha(double d, double l_L, double l_R) const;
    double calc_beta(double d, double l_L, double l_R) const;

    // 作用変数計算関数
    double f1(glm::dvec3 r_U1, glm::dvec3 r_U3) const;
    // 角変数計算関数
    double f2(glm::dvec3 r_U1, glm::dvec3 r_U2, glm::dvec3 r_U3, double d, double l_L, double l_R) const;

    // 幾何計算
    glm::dvec3 rotate_around_x_axis(glm::dvec3 point, double theta) const;
    glm::dvec3 get_three_sphere_intersection(glm::dvec3 r_U1, glm::dvec3 r_U2, glm::dvec3 r_U3, double d, double rho, double l_L, double l_R, double r1, double r2, double r3, double MV_sign) const;

    // 生成ヘルパー
    void GenerateInitialModel(double d0, double rho0, double l_L, double l_R, int N);
    bool GenerateNextZigzag(double d, double rho, double l_L, double l_R, double nextL, double nextM, double nextR, int N, double MV_sign, int k);
    void RecalculateNormals();
};
