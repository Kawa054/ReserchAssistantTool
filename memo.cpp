#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

// GLMの実験的機能 (gtx) を有効にするために必要
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/rotate_vector.hpp>

#include <iostream>
#include <vector>
#include <cmath> // double型の数学関数
#include <string>
#include <fstream>
#include <stddef.h> // offsetof用

// --- シェーダー (ライティング用 / 輪郭線用) ---
GLuint CompileShader(GLenum type, const char *source);
GLuint CreateShaderProgramLighting(); // ライティング用
GLuint CreateShaderProgramBlack();    // 輪郭線用

// --- (Pythonコード移植部分: double型) ---
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
struct Vertex
{
    glm::vec3 Position;
    glm::vec3 Normal;
};
std::vector<Vertex> g_modelVertices;
std::vector<unsigned int> g_modelIndices;
std::vector<std::pair<int, int>> g_modelLines;
std::vector<int> g_zigzagVerticesIndex;
double g_current_d = 0.0;
double g_current_rho = 0.0;
int g_currentStep = 0;
int g_currentSubStep = 0;
bool g_isGenerating = false;

// === ★追加★ Nスケーリング用 ===
double g_scaleFactor = 1.0; // Nに応じた全体のスケーリング係数
// === ★追加ここまで★ ===

// --- ▼ パラメータ変更 (UIで変更可能に) ▼ ---
// (const を削除し、UIから変更可能なデフォルト値として設定)
int g_maxSteps = 80;  // T = 80
double g_d0 = 0.36;   // d0 = 0.46
double g_rho0 = -0.2; // rho0 = -1.2
int g_N = 30;         // N = 30
// === ★追加★ Nスケーリング用 ===
const double g_N_reference = 30.0; // スケーリングの基準となるN
// === ★追加ここまで★ ===
// --- ▲ (ここまで) ▲ ---

const double g_s = 1.00; // s = 1.00
const double g_r01 = 1.0, g_r02 = 0.620284, g_sigma1 = 1.0, g_k1 = 0.0;
const double g_r11 = 1.0, g_r12 = std::sqrt(2.0), g_sigma2 = 1.0, g_k2 = 0.0;
const double g_r21 = 0.712417, g_r22 = 0.620284, g_sigma3 = 1.0, g_k3 = 0.0;

// (計算関数 ... A, B, C, L, f1, f2 ... 変更なし)
double max_zero(double x) { return std::max(0.0, x); }
double A(double d, double l, double r1, double r2)
{
    double inside_sqrt = -(4 * d * d * r2 * r2 + std::pow(l, 4) - 2 * l * l * (r1 * r1 + r2 * r2) + std::pow(r1 * r1 - r2 * r2, 2)) / (r1 - d);
    return std::sqrt(max_zero(inside_sqrt));
}
double B(double d, double l, double r1, double r2) { return -2 * d * d + l * l + r1 * r1 - r2 * r2; }
double C(double d, double l) { return std::sqrt(max_zero((l - d) * (d + l))); }
double L(double d, double r1) { return std::sqrt(max_zero(r1 - d)); }
double f1(double d, double rho, double l, int N, double r1, double r2, double sigma)
{
    double c_val = C(d, l);
    if (c_val == 0)
        return d;
    double sin_pi_n = std::sin(M_PI / N);
    return (sin_pi_n * (std::sin(rho) * B(d, l, r1, r2) - sigma * std::cos(rho) * L(d, r1) * A(d, l, r1, r2) + 2 * d * c_val / std::tan(M_PI / N)) / (2 * c_val));
}
double f2(double d, double rho, double l, int N, double r1, double r2, double sigma)
{
    double c_val = C(d, l);
    if (c_val == 0)
        return rho;
    double x = (-std::cos(rho) * B(d, l, r1, r2) - sigma * std::sin(rho) * L(d, r1) * A(d, l, r1, r2)) / (2 * c_val);
    double y = (std::cos(M_PI / N) * (sigma * std::cos(rho) * c_val * L(d, r1) * A(d, l, r1, r2) - c_val * std::sin(rho) * B(d, l, r1, r2))) / (2 * c_val * c_val) + d * std::sin(M_PI / N);
    return std::atan2(y, x);
}
void write_obj(const std::string &filename);
glm::dvec3 rotate_around_x_axis(glm::dvec3 point, double theta) { return glm::rotateX(point, theta); }

// (法線計算 ... update_normals() ... 変更なし)
void update_normals()
{
    if (g_modelIndices.empty())
        return;
    for (auto &vertex : g_modelVertices)
    {
        vertex.Normal = glm::vec3(0.0f);
    }
    for (size_t i = 0; i < g_modelIndices.size(); i += 3)
    {
        unsigned int i1 = g_modelIndices[i], i2 = g_modelIndices[i + 1], i3 = g_modelIndices[i + 2];
        if (i1 >= g_modelVertices.size() || i2 >= g_modelVertices.size() || i3 >= g_modelVertices.size())
            continue;
        glm::vec3 p1 = g_modelVertices[i1].Position, p2 = g_modelVertices[i2].Position, p3 = g_modelVertices[i3].Position;
        glm::vec3 faceNormal = glm::cross(p2 - p1, p3 - p1);
        g_modelVertices[i1].Normal += faceNormal;
        g_modelVertices[i2].Normal += faceNormal;
        g_modelVertices[i3].Normal += faceNormal;
    }
    for (auto &vertex : g_modelVertices)
    {
        if (glm::length(vertex.Normal) > 0.0f)
        {
            vertex.Normal = glm::normalize(vertex.Normal);
        }
    }
}

// (モデル生成関数)
// === ★変更★ Nスケーリング対応 ===
void generate_initial_model(double d0, double rho0, double r2, int N)
{
    double tan_pi_n = std::tan(M_PI / N);
    double common_z = d0 / tan_pi_n;
    glm::dvec3 V(0.0, -d0, common_z);
    double sqrt_part = std::sqrt(max_zero(r2 * r2 - d0 * d0));
    glm::dvec3 U_offset(sqrt_part * std::cos(rho0), 0.0, sqrt_part * std::sin(rho0));
    glm::dvec3 U = glm::dvec3(0.0, 0.0, common_z) + U_offset;
    glm::dvec3 V_prime(0.0, d0, common_z);

    // g_scaleFactorを適用
    g_modelVertices.push_back({glm::vec3(V * g_scaleFactor), glm::vec3(0.0f)});
    g_modelVertices.push_back({glm::vec3(U * g_scaleFactor), glm::vec3(0.0f)});
    g_modelVertices.push_back({glm::vec3(V_prime * g_scaleFactor), glm::vec3(0.0f)});

    g_modelLines.push_back({0, 1});
    g_modelLines.push_back({1, 2});
    g_zigzagVerticesIndex.push_back(0);
    g_zigzagVerticesIndex.push_back(1);
    g_zigzagVerticesIndex.push_back(2);
    int vertex_num = 2;
    for (int i = 0; i < N - 1; ++i)
    {
        double rot_angle = (2.0 * M_PI / N) * (i + 1);
        glm::dvec3 rotated_U = rotate_around_x_axis(U, -rot_angle);
        glm::dvec3 rotated_V_prime = rotate_around_x_axis(V_prime, -rot_angle);
        if (i != N - 2)
        {
            // g_scaleFactorを適用
            g_modelVertices.push_back({glm::vec3(rotated_U * g_scaleFactor), glm::vec3(0.0f)});
            g_modelVertices.push_back({glm::vec3(rotated_V_prime * g_scaleFactor), glm::vec3(0.0f)});

            int idx1 = vertex_num + (2 * i) + 1;
            int idx2 = idx1 + 1;
            int idx3 = idx1 + 2;
            g_modelLines.push_back({idx1, idx2});
            g_modelLines.push_back({idx2, idx3});
            g_zigzagVerticesIndex.push_back(idx2);
            g_zigzagVerticesIndex.push_back(idx3);
        }
        else
        {
            // g_scaleFactorを適用
            g_modelVertices.push_back({glm::vec3(rotated_U * g_scaleFactor), glm::vec3(0.0f)});

            int idx1 = vertex_num + (2 * i) + 1;
            int idx2 = idx1 + 1;
            g_modelLines.push_back({idx1, idx2});
            g_modelLines.push_back({idx2, 0});
            g_zigzagVerticesIndex.push_back(idx2);
        }
    }
}

// (get_three_sphere_intersection ... 変更なし)
glm::dvec3 get_three_sphere_intersection(glm::dvec3 r_V, glm::dvec3 r_U, glm::dvec3 r_V_prime, double r1, double r2, double d, double MV_sign)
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

// === ★変更★ Nスケーリング対応 ===
std::vector<int> generate_next_zigzag_model(double d, double r1, double r2, int N, double MV_sign, double k)
{
    std::vector<int> zigzag_vertices_index_tmp;
    int num_vertices = g_modelVertices.size();
    // V, U, V_prime は g_modelVertices から読み込むため、既にスケーリング済み
    glm::dvec3 V = glm::dvec3(g_modelVertices[g_zigzagVerticesIndex[0]].Position);
    glm::dvec3 U = glm::dvec3(g_modelVertices[g_zigzagVerticesIndex[1]].Position);
    glm::dvec3 V_prime = glm::dvec3(g_modelVertices[g_zigzagVerticesIndex[2]].Position);

    // r1 と r2 に g_scaleFactor を適用して、スケーリングされた座標系で交点を計算する
    glm::dvec3 next_zigzag_vertex = get_three_sphere_intersection(V, U, V_prime, r1 * g_scaleFactor, r2 * g_scaleFactor, d, MV_sign);

    // next_zigzag_vertex は既にスケーリングされた座標として計算されている
    g_modelVertices.push_back({glm::vec3(next_zigzag_vertex), glm::vec3(0.0f)});
    int idx_V = g_zigzagVerticesIndex[0];
    int idx_U = g_zigzagVerticesIndex[1];
    int idx_V_prime = g_zigzagVerticesIndex[2];
    g_modelLines.push_back({idx_V, num_vertices});
    g_modelLines.push_back({idx_U, num_vertices});
    g_modelLines.push_back({idx_V_prime, num_vertices});
    g_modelIndices.push_back(idx_V);
    g_modelIndices.push_back(idx_U);
    g_modelIndices.push_back(num_vertices);
    g_modelIndices.push_back(idx_U);
    g_modelIndices.push_back(idx_V_prime);
    g_modelIndices.push_back(num_vertices);
    if (k == 0)
    {
        zigzag_vertices_index_tmp.push_back(num_vertices);
        zigzag_vertices_index_tmp.push_back(idx_V_prime);
    }
    else
    {
        zigzag_vertices_index_tmp.push_back(idx_V);
        zigzag_vertices_index_tmp.push_back(num_vertices);
        zigzag_vertices_index_tmp.push_back(idx_V_prime);
    }
    for (int i = 0; i < N - 1; ++i)
    {
        double rot_angle = (2.0 * M_PI / N) * (i + 1);
        // rotated_vertex も、スケーリング済みの next_zigzag_vertex から計算されるため、自動的にスケーリング済み
        glm::dvec3 rotated_vertex = rotate_around_x_axis(next_zigzag_vertex, -rot_angle);
        g_modelVertices.push_back({glm::vec3(rotated_vertex), glm::vec3(0.0f)});
        int current_new_vertex_idx = num_vertices + i + 1;
        int v_idx1, v_idx2, v_idx3;
        if (i != N - 2)
        {
            v_idx1 = g_zigzagVerticesIndex[2 * (i + 1)];
            v_idx2 = g_zigzagVerticesIndex[2 * (i + 1) + 1];
            v_idx3 = g_zigzagVerticesIndex[2 * (i + 1) + 2];
            zigzag_vertices_index_tmp.push_back(current_new_vertex_idx);
            zigzag_vertices_index_tmp.push_back(v_idx3);
        }
        else
        {
            v_idx1 = g_zigzagVerticesIndex[2 * (i + 1)];
            v_idx2 = g_zigzagVerticesIndex[2 * (i + 1) + 1];
            v_idx3 = g_zigzagVerticesIndex[0];
            if (k == 0)
            {
                zigzag_vertices_index_tmp.push_back(current_new_vertex_idx);
                zigzag_vertices_index_tmp.push_back(v_idx3);
            }
            else
            {
                zigzag_vertices_index_tmp.push_back(current_new_vertex_idx);
            }
        }
        g_modelLines.push_back({v_idx1, current_new_vertex_idx});
        g_modelLines.push_back({v_idx2, current_new_vertex_idx});
        g_modelLines.push_back({v_idx3, current_new_vertex_idx});
        g_modelIndices.push_back(v_idx1);
        g_modelIndices.push_back(v_idx2);
        g_modelIndices.push_back(current_new_vertex_idx);
        g_modelIndices.push_back(v_idx2);
        g_modelIndices.push_back(v_idx3);
        g_modelIndices.push_back(current_new_vertex_idx);
    }
    return zigzag_vertices_index_tmp;
}

// (FBO, カメラ ... 変更なし)
GLuint FBO_MSAA = 0;
GLuint textureColorBufferMSAA = 0;
GLuint RBO_MSAA = 0;
GLuint intermediateFBO = 0;
GLuint screenTexture = 0;
ImVec2 viewportSize(0, 0);
int msaa_samples = 8;
glm::vec3 g_cameraTarget(0.0f, 0.0f, 0.0f);
float g_cameraDistance = 5.0f;
float g_cameraYaw = 0.0f;
float g_cameraPitch = 0.0f;
glm::vec3 g_camPos(0.0f, 0.0f, 5.0f);

// === ★変更★ Nスケーリング対応 ===
void reset_model()
{
    g_modelVertices.clear();
    g_modelIndices.clear();
    g_modelLines.clear();
    g_zigzagVerticesIndex.clear();
    g_currentStep = 0;
    g_currentSubStep = 0;
    g_isGenerating = false;
    g_scaleFactor = 1.0; // スケール係数をリセット
    g_cameraTarget = glm::vec3(0.0f, 0.0f, 0.0f);
    g_cameraDistance = 5.0f;
    g_cameraYaw = 0.0f;
    g_cameraPitch = 0.0f;
}

// (delete_fbos ... 変更なし)
void delete_fbos()
{
    if (FBO_MSAA)
    {
        glDeleteFramebuffers(1, &FBO_MSAA);
        glDeleteTextures(1, &textureColorBufferMSAA);
        glDeleteRenderbuffers(1, &RBO_MSAA);
        FBO_MSAA = 0;
    }
    if (intermediateFBO)
    {
        glDeleteFramebuffers(1, &intermediateFBO);
        glDeleteTextures(1, &screenTexture);
        intermediateFBO = 0;
    }
}

// --- メイン関数 ---
int main()
{
    // --- GLFW, ImGui 初期化 ---
    if (!glfwInit())
        return -1;
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow *window = glfwCreateWindow(1280, 720, "Origami Modeler (All Changes)", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync ON
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize OpenGL context\n";
        return -1;
    }
    glEnable(GL_MULTISAMPLE); // メインウィンドウのMSAA
    glEnable(GL_DEPTH_TEST);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // --- VAO/VBO/EBO セットアップ ---
    GLuint VAO, VBO, EBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, 1000000 * sizeof(Vertex), nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, 6000000 * sizeof(unsigned int), nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, Position));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, Normal));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    // --- シェーダー読み込み ---
    GLuint shaderProgLighting = CreateShaderProgramLighting();
    GLuint shaderProgBlack = CreateShaderProgramBlack();

    // --- GUIで調整する描画パラメータ ---
    float timeSinceLastStep = 0.0f;
    float stepInterval = 0.01f;
    bool autoCameraReset = true;
    bool wireframeMode = true;
    glm::vec3 objectColor(0.529f, 0.808f, 0.922f);
    glm::vec3 lightPos(5.0f, 10.0f, 10.0f);
    float ambientStrength = 0.3f;
    float diffuseStrength = 0.7f;
    float specStrength = 0.5f;
    float specPower = 40.0f;
    float lineWidth = 1.0f;
    glm::vec4 edgeColor(0.0f, 0.0f, 0.0f, 1.0f);

    glm::mat4 viewMatrix = glm::mat4(1.0f); // カメラ行列

    // --- メインループ ---
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        float deltaTime = ImGui::GetIO().DeltaTime;
        if (g_isGenerating)
        {
            timeSinceLastStep += deltaTime;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

        // --- ▼ モデル更新ロジック (Nスケーリング対応) ▼ ---
        if (g_isGenerating && g_currentStep < g_maxSteps && timeSinceLastStep >= stepInterval)
        {
            timeSinceLastStep = 0.0f;

            if (g_currentStep == 0)
            {
                // === ★追加★ N の値に基づいてスケーリング係数を計算 ===
                g_scaleFactor = g_N_reference / (double)g_N;
                // === ★追加ここまで★ ===

                g_current_d = g_d0;
                g_current_rho = g_rho0;
                generate_initial_model(g_current_d, g_current_rho, g_r11, g_N);
            }

            // F0, F1, F2 の適用 (i = g_currentStep)
            double s_pow = std::pow(g_s, (double)g_currentStep + 1.0);

            // F0
            g_current_d = f1(g_current_d, g_current_rho, g_r21, g_N, g_r01, g_r02, g_sigma1);
            g_current_rho = f2(g_current_d, g_current_rho, g_r21, g_N, g_r01, g_r02, g_sigma1);
            // generate_next_zigzag_model 内部で g_scaleFactor が使用される
            g_zigzagVerticesIndex = generate_next_zigzag_model(g_current_d, s_pow * g_r01, s_pow * g_r02, g_N, g_sigma1, g_k1);

            // F1
            g_current_d = f1(g_current_d, g_current_rho, g_r01, g_N, g_r11, g_r12, g_sigma2);
            g_current_rho = f2(g_current_d, g_current_rho, g_r01, g_N, g_r11, g_r12, g_sigma2);
            g_zigzagVerticesIndex = generate_next_zigzag_model(g_current_d, s_pow * g_r11, s_pow * g_r12, g_N, g_sigma2, g_k2);

            // F2
            g_current_d = f1(g_current_d, g_current_rho, g_r11, g_N, g_r21, g_r22, g_sigma3);
            g_current_rho = f2(g_current_d, g_current_rho, g_r11, g_N, g_r21, g_r22, g_sigma3);
            g_zigzagVerticesIndex = generate_next_zigzag_model(g_current_d, s_pow * g_r21, s_pow * g_r22, g_N, g_sigma3, g_k3);

            g_currentStep++;

            update_normals();

            if (!g_modelVertices.empty() && !g_modelIndices.empty())
            {
                glBindBuffer(GL_ARRAY_BUFFER, VBO);
                glBufferData(GL_ARRAY_BUFFER, g_modelVertices.size() * sizeof(Vertex), g_modelVertices.data(), GL_DYNAMIC_DRAW);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
                glBufferData(GL_ELEMENT_ARRAY_BUFFER, g_modelIndices.size() * sizeof(unsigned int), g_modelIndices.data(), GL_DYNAMIC_DRAW);
            }
        }
        else if (g_currentStep >= g_maxSteps)
        {
            g_isGenerating = false;
        }
        // --- ▲ モデル更新ロジック ここまで ▲ ---

        // --- ▼ Control Panel (UIパラメータ編集) ▼ ---
        ImGui::Begin("Control Panel");

        // === ★変更★ UIからパラメータ編集 ===
        ImGui::Text("Generation Parameters");
        ImGui::InputInt("N (Module Count)", &g_N);
        ImGui::InputDouble("d0 (Initial d)", &g_d0, 0.01, 0.1, "%.3f");
        ImGui::InputDouble("rho0 (Initial rho)", &g_rho0, 0.01, 0.1, "%.3f");
        ImGui::InputInt("T (Max Steps)", &g_maxSteps);
        ImGui::Separator();
        // === ★変更ここまで★ ===

        ImGui::Text("Generation Controls");
        if (ImGui::Button("Start Generation"))
        {
            if (!g_isGenerating)
            {
                reset_model();
                g_isGenerating = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset"))
        {
            reset_model();
        }
        ImGui::SameLine();
        if (ImGui::Button("Save to OBJ"))
        {
            if (!g_modelVertices.empty())
                write_obj("origami_model_cpp.obj");
        }
        ImGui::SliderFloat("Step Interval", &stepInterval, 0.001f, 0.1f, "%.4f");

        ImGui::Separator();
        ImGui::Text("Camera");
        ImGui::Checkbox("Auto-Reset Camera", &autoCameraReset);

        ImGui::Separator();
        ImGui::Text("Appearance (PyVista matched)");
        ImGui::Checkbox("Show Edges", &wireframeMode);
        ImGui::ColorEdit3("Model Color", (float *)&objectColor);
        ImGui::ColorEdit4("Edge Color", (float *)&edgeColor);
        ImGui::SliderFloat("Edge Line Width", &lineWidth, 0.1f, 5.0f, "%.1f");

        ImGui::Separator();
        ImGui::Text("Material");
        ImGui::SliderFloat("Ambient Light", &ambientStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Diffuse Strength", &diffuseStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Specular Strength", &specStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Specular Power", &specPower, 1.0f, 128.0f);
        ImGui::DragFloat3("Light Position", (float *)&lightPos, 0.1f);
        ImGui::End();

        // --- (Logs, Camera ... 変更なし) ---
        ImGui::Begin("Logs");
        ImGui::Text("Step: %d / %d", g_currentStep, g_maxSteps);
        ImGui::Text("Vertices: %zu", g_modelVertices.size());
        ImGui::Text("Indices: %zu", g_modelIndices.size());
        ImGui::Text("FPS: %.1f", io.Framerate);
        ImGui::End();
        if (autoCameraReset)
        {
            glm::vec3 center(0.0f);
            float maxDist = 5.0f;
            if (!g_modelVertices.empty())
            {
                glm::vec3 minBb(g_modelVertices[0].Position), maxBb(g_modelVertices[0].Position);
                for (size_t i = 1; i < g_modelVertices.size(); ++i)
                {
                    minBb = glm::min(minBb, g_modelVertices[i].Position);
                    maxBb = glm::max(maxBb, g_modelVertices[i].Position);
                }
                center = (minBb + maxBb) * 0.5f;
                maxDist = glm::length(maxBb - minBb) * 1.5f;
                if (maxDist < 5.0f)
                    maxDist = 5.0f;
            }
            g_cameraTarget = center;
            g_cameraDistance = maxDist;
            g_cameraYaw = 0.0f;
            g_cameraPitch = 0.0f;
            g_camPos = g_cameraTarget + glm::vec3(0.0f, 0.0f, g_cameraDistance);
            viewMatrix = glm::lookAt(g_camPos, g_cameraTarget, glm::vec3(0.0f, 1.0f, 0.0f));
        }

        ImGui::Begin("Visualization");
        if (ImGui::IsWindowHovered() && !autoCameraReset)
        {
            float wheel = io.MouseWheel;
            if (wheel != 0)
            {
                g_cameraDistance *= (wheel > 0) ? 0.9f : 1.1f;
            }
            if (ImGui::IsMouseDown(0))
            {
                g_cameraYaw -= io.MouseDelta.x * 0.005f;
                g_cameraPitch -= io.MouseDelta.y * 0.005f;
                g_cameraPitch = glm::clamp(g_cameraPitch, -glm::radians(89.0f), glm::radians(89.0f));
            }
            if (ImGui::IsMouseDown(1))
            {
                glm::mat4 viewInverse = glm::inverse(viewMatrix);
                glm::vec3 right = glm::vec3(viewInverse[0]);
                glm::vec3 up = glm::vec3(viewInverse[1]);
                float panSpeed = 0.001f * g_cameraDistance;
                g_cameraTarget -= right * (io.MouseDelta.x * panSpeed);
                g_cameraTarget += up * (io.MouseDelta.y * panSpeed);
            }
            g_camPos.x = g_cameraTarget.x + g_cameraDistance * cos(g_cameraPitch) * sin(g_cameraYaw);
            g_camPos.y = g_cameraTarget.y + g_cameraDistance * sin(g_cameraPitch);
            g_camPos.z = g_cameraTarget.z + g_cameraDistance * cos(g_cameraPitch) * cos(g_cameraYaw);
            viewMatrix = glm::lookAt(g_camPos, g_cameraTarget, glm::vec3(0.0f, 1.0f, 0.0f));
        }

        // (FBOリサイズ ... 変更なし)
        ImVec2 wsize = ImGui::GetContentRegionAvail();
        if (wsize.x <= 0)
            wsize.x = 1;
        if (wsize.y <= 0)
            wsize.y = 1;
        if (wsize.x != viewportSize.x || wsize.y != viewportSize.y)
        {
            delete_fbos();
            viewportSize = wsize;
            glGenFramebuffers(1, &FBO_MSAA);
            glBindFramebuffer(GL_FRAMEBUFFER, FBO_MSAA);
            glGenTextures(1, &textureColorBufferMSAA);
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, textureColorBufferMSAA);
            glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, msaa_samples, GL_RGB, (GLsizei)wsize.x, (GLsizei)wsize.y, GL_TRUE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, textureColorBufferMSAA, 0);
            glGenRenderbuffers(1, &RBO_MSAA);
            glBindRenderbuffer(GL_RENDERBUFFER, RBO_MSAA);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaa_samples, GL_DEPTH24_STENCIL8, (GLsizei)wsize.x, (GLsizei)wsize.y);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, RBO_MSAA);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                std::cerr << "ERROR::FRAMEBUFFER:: MSAA FBO is not complete!" << std::endl;
            glGenFramebuffers(1, &intermediateFBO);
            glBindFramebuffer(GL_FRAMEBUFFER, intermediateFBO);
            glGenTextures(1, &screenTexture);
            glBindTexture(GL_TEXTURE_2D, screenTexture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, (GLsizei)wsize.x, (GLsizei)wsize.y, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, screenTexture, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                std::cerr << "ERROR::FRAMEBUFFER:: Intermediate FBO is not complete!" << std::endl;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // --- ▼ 描画パス (MSAA FBOに描画) ▼ ---
        glBindFramebuffer(GL_FRAMEBUFFER, FBO_MSAA);
        glViewport(0, 0, (GLsizei)wsize.x, (GLsizei)wsize.y);
        glEnable(GL_DEPTH_TEST);
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (g_modelIndices.size() > 0)
        {
            glm::mat4 model = glm::mat4(1.0f);
            glm::mat4 view = viewMatrix;

            // === ★変更★ 動的な描画範囲(Far Plane) ===
            // g_cameraDistance (現在のカメラ距離) に基づいて、描画範囲を動的に設定する
            float farPlane = glm::max(200.0f, g_cameraDistance * 3.0f);
            float nearPlane = 0.1f;
            glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)wsize.x / (float)wsize.y, nearPlane, farPlane);
            // === ★変更ここまで★ ===

            glm::mat4 MVP = projection * view * model;

            // --- 1. 塗りつぶし (ライティング) パス ---
            glUseProgram(shaderProgLighting);
            glUniformMatrix4fv(glGetUniformLocation(shaderProgLighting, "model"), 1, GL_FALSE, glm::value_ptr(model));
            glUniformMatrix4fv(glGetUniformLocation(shaderProgLighting, "view"), 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(glGetUniformLocation(shaderProgLighting, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
            glUniform3fv(glGetUniformLocation(shaderProgLighting, "viewPos"), 1, glm::value_ptr(g_camPos));
            glUniform3fv(glGetUniformLocation(shaderProgLighting, "lightPos"), 1, glm::value_ptr(lightPos));
            glUniform3f(glGetUniformLocation(shaderProgLighting, "lightColor"), 1.0f, 1.0f, 1.0f);
            glUniform3fv(glGetUniformLocation(shaderProgLighting, "objectColor"), 1, glm::value_ptr(objectColor));
            glUniform1f(glGetUniformLocation(shaderProgLighting, "ambientStrength"), ambientStrength);
            glUniform1f(glGetUniformLocation(shaderProgLighting, "diffuseStrength"), diffuseStrength);
            glUniform1f(glGetUniformLocation(shaderProgLighting, "specStrength"), specStrength);
            glUniform1f(glGetUniformLocation(shaderProgLighting, "specPower"), specPower);

            glBindVertexArray(VAO);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glDrawElements(GL_TRIANGLES, (GLsizei)g_modelIndices.size(), GL_UNSIGNED_INT, 0);

            // --- 2. 輪郭線 (黒) パス ---
            if (wireframeMode)
            {
                glUseProgram(shaderProgBlack);
                glUniformMatrix4fv(glGetUniformLocation(shaderProgBlack, "MVP"), 1, GL_FALSE, glm::value_ptr(MVP));
                glUniform4fv(glGetUniformLocation(shaderProgBlack, "edgeColor"), 1, glm::value_ptr(edgeColor));
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
                glLineWidth(lineWidth);
                glEnable(GL_POLYGON_OFFSET_LINE);
                glPolygonOffset(-1.0f, -1.0f);
                glDrawElements(GL_TRIANGLES, (GLsizei)g_modelIndices.size(), GL_UNSIGNED_INT, 0);
                glDisable(GL_POLYGON_OFFSET_LINE);
            }
            glBindVertexArray(0);
        }

        // --- (MSAA FBO -> 中間FBO への転送 ... 変更なし) ---
        glBindFramebuffer(GL_READ_FRAMEBUFFER, FBO_MSAA);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, intermediateFBO);
        glBlitFramebuffer(0, 0, (GLsizei)wsize.x, (GLsizei)wsize.y, 0, 0, (GLsizei)wsize.x, (GLsizei)wsize.y, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        // (メインウィンドウへの描画 ... 変更なし)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDisable(GL_DEPTH_TEST);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        ImGui::Image((void *)(intptr_t)screenTexture, wsize, ImVec2(0, 1), ImVec2(1, 0));
        ImGui::End(); // "Visualization"
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
        {
            GLFWwindow *backup_context = glfwGetCurrentContext();
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
            glfwMakeContextCurrent(backup_context);
        }
        glfwSwapBuffers(window);
    }

    // --- クリーンアップ (MSAA対応) ---
    delete_fbos();
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    glDeleteProgram(shaderProgLighting);
    glDeleteProgram(shaderProgBlack);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

// --- ▼ シェーダー関数と法線計算の実装 ▼ ---
GLuint CompileShader(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        char info[512];
        glGetShaderInfoLog(shader, 512, nullptr, info);
        std::cerr << "Shader compile error: " << info << std::endl;
    }
    return shader;
}

GLuint CreateShaderProgramLighting()
{
    const char *vertexShaderSrc =
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec3 aNormal;\n"
        "out vec3 FragPos;\n"
        "out vec3 Normal;\n"
        "uniform mat4 model;\n"
        "uniform mat4 view;\n"
        "uniform mat4 projection;\n"
        "void main() {\n"
        "    FragPos = vec3(model * vec4(aPos, 1.0));\n"
        "    Normal = mat3(transpose(inverse(model))) * aNormal;\n"
        "    gl_Position = projection * view * vec4(FragPos, 1.0);\n"
        "}\n";
    const char *fragmentShaderSrc =
        "#version 330 core\n"
        "out vec4 FragColor;\n"
        "in vec3 FragPos;\n"
        "in vec3 Normal;\n"
        "uniform vec3 viewPos;\n"
        "uniform vec3 lightPos;\n"
        "uniform vec3 lightColor;\n"
        "uniform vec3 objectColor;\n"
        "uniform float ambientStrength;\n"
        "uniform float diffuseStrength;\n"
        "uniform float specStrength;\n"
        "uniform float specPower;\n"
        "void main() {\n"
        "    vec3 ambient = ambientStrength * lightColor;\n"
        "    vec3 norm = normalize(Normal);\n"
        "    vec3 lightDir = normalize(lightPos - FragPos);\n"
        "    float diff = max(dot(norm, lightDir), 0.0);\n"
        "    vec3 diffuse = diffuseStrength * diff * lightColor;\n"
        "    vec3 viewDir = normalize(viewPos - FragPos);\n"
        "    vec3 halfwayDir = normalize(lightDir + viewDir);\n"
        "    float spec = pow(max(dot(norm, halfwayDir), 0.0), specPower);\n"
        "    vec3 specular = specStrength * spec * lightColor;\n"
        "    vec3 result = (ambient + diffuse + specular) * objectColor;\n"
        "    FragColor = vec4(result, 1.0);\n"
        "}\n";

    GLuint prog = glCreateProgram();
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vertexShaderSrc);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fragmentShaderSrc);
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

GLuint CreateShaderProgramBlack()
{
    const char *vertexShaderSrc =
        "#version 330 core\n"
        "layout(location = 0) in vec3 aPos;\n"
        "uniform mat4 MVP;\n"
        "void main() { gl_Position = MVP * vec4(aPos,1.0); }";
    const char *fragmentShaderSrc =
        "#version 330 core\n"
        "out vec4 FragColor;\n"
        "uniform vec4 edgeColor;\n"
        "void main() { FragColor = edgeColor; }";

    GLuint prog = glCreateProgram();
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vertexShaderSrc);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fragmentShaderSrc);
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

void write_obj(const std::string &filename)
{
    std::ofstream f(filename);
    if (!f.is_open())
    {
        std::cerr << "Failed to open " << filename << std::endl;
        return;
    }
    for (const auto &v : g_modelVertices)
    {
        f << "v " << v.Position.x << " " << v.Position.y << " " << v.Position.z << "\n";
    }
    for (const auto &v : g_modelVertices)
    {
        f << "vn " << v.Normal.x << " " << v.Normal.y << " " << v.Normal.z << "\n";
    }
    for (const auto &line : g_modelLines)
    {
        f << "l " << (line.first + 1) << " " << (line.second + 1) << "\n";
    }
    for (size_t i = 0; i < g_modelIndices.size(); i += 3)
    {
        if (g_modelIndices[i] >= g_modelVertices.size() || g_modelIndices[i + 1] >= g_modelVertices.size() || g_modelIndices[i + 2] >= g_modelVertices.size())
            continue;
        f << "f " << (g_modelIndices[i] + 1) << "//" << (g_modelIndices[i] + 1) << " "
          << (g_modelIndices[i + 1] + 1) << "//" << (g_modelIndices[i + 1] + 1) << " "
          << (g_modelIndices[i + 2] + 1) << "//" << (g_modelIndices[i + 2] + 1) << "\n";
    }
    f.close();
    std::cout << "'" << filename << "' を保存しました。" << std::endl;
}
