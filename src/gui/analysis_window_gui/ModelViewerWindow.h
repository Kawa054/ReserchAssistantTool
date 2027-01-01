#pragma once

#include "imgui.h"
#include "SettingsWindow.h"
#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include <glad/glad.h>
#endif
#include <glm/glm.hpp>
#include <vector>
#include <memory>

// ★OrigamiModeler.h をインクルードすることで ModelVertex も使えるようになる
#include "OrigamiModeler.h"
#include "OrigamiDataManager.h"

// ★削除: struct ModelVertex { ... }; (OrigamiModeler.hにあるため)

class ModelViewerWindow
{
public:
    ModelViewerWindow(OrigamiDataManager *manager);
    ~ModelViewerWindow();

    void DrawContents(DiagramSettings &settings, bool annular=true);
    void SetModelData(const std::vector<ModelVertex> &vertices, const std::vector<unsigned int> &indices);
    void StartAnimation(double d0, double rho0, const DiagramSettings &settings);
    void StopAnimation();
    void FrameModel(bool tube, bool front=false);
    void SaveToObj(const std::string &filename);

private:
    // --- Logic ---
    std::unique_ptr<OrigamiModeler> m_modeler;
    bool m_isAnimating = false;
    float m_animationTimer = 0.0f;

    // --- OpenGL Resources ---
    bool m_isInitialized = false;
    GLuint m_VAO = 0, m_VBO = 0, m_EBO = 0;
#ifdef __EMSCRIPTEN__
    GLuint m_edgeBuffer = 0;
#endif
    GLuint m_shaderLighting = 0;
    GLuint m_shaderBlack = 0;

    // --- Framebuffers ---
    GLuint m_fbo = 0;
    GLuint m_texColor = 0;
    GLuint m_rboDepth = 0;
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
};
