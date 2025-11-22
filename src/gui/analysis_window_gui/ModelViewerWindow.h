#pragma once

#include "imgui.h"
#include "SettingsWindow.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

// Vertex名の衝突回避
struct ModelVertex
{
    glm::vec3 Position;
    glm::vec3 Normal;
};

class ModelViewerWindow
{
private:
    bool m_isInitialized = false;

    // --- OpenGL Resources ---
    GLuint m_VAO = 0, m_VBO = 0, m_EBO = 0;
    GLuint m_shaderLighting = 0;
    GLuint m_shaderBlack = 0;

    // --- Framebuffers (Simple: No MSAA) ---
    GLuint m_fbo = 0;      // 描画用FBO
    GLuint m_texColor = 0; // 表示用テクスチャ
    GLuint m_rboDepth = 0; // 深度バッファ
    ImVec2 m_lastViewportSize = {0, 0};

    // --- Camera State ---
    glm::vec3 m_cameraTarget = {0.0f, 0.0f, 0.0f};
    float m_cameraDistance = 5.0f;
    float m_cameraYaw = 0.0f;
    float m_cameraPitch = 0.0f;
    glm::vec3 m_cameraPos = {0.0f, 0.0f, 5.0f};

    // --- Model Data ---
    std::vector<ModelVertex> m_vertices;
    std::vector<unsigned int> m_indices;

private:
    void InitOpenGL();
    void UpdateBuffers();
    void RecreateFBO(int width, int height);
    GLuint CompileShader(GLenum type, const char *src);
    GLuint CreateLightingShader();
    GLuint CreateBlackShader();

public:
    ModelViewerWindow();
    ~ModelViewerWindow();

    void DrawContents(const DiagramSettings &settings);
    void SetModelData(const std::vector<ModelVertex> &vertices, const std::vector<unsigned int> &indices);
};