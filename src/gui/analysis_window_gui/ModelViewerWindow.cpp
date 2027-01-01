#include "ModelViewerWindow.h"
#include "LogSystem.h"
#include <iostream>
#include <fstream>
#include <cstring>
#ifdef __EMSCRIPTEN__
#include "BrowserFiles.h"
#endif
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <algorithm> // min, max用

ModelViewerWindow::ModelViewerWindow(OrigamiDataManager *manager)
{
    m_modeler = std::make_unique<OrigamiModeler>(manager);

}

ModelViewerWindow::~ModelViewerWindow()
{
    if (m_VAO)
        glDeleteVertexArrays(1, &m_VAO);
    if (m_VBO)
        glDeleteBuffers(1, &m_VBO);
    if (m_EBO)
        glDeleteBuffers(1, &m_EBO);
#ifdef __EMSCRIPTEN__
    if (m_edgeBuffer)
        glDeleteBuffers(1, &m_edgeBuffer);
#endif
    if (m_fbo)
        glDeleteFramebuffers(1, &m_fbo);
    if (m_texColor)
        glDeleteTextures(1, &m_texColor);
    if (m_rboDepth)
        glDeleteRenderbuffers(1, &m_rboDepth);
    if (m_shaderLighting)
        glDeleteProgram(m_shaderLighting);
    if (m_shaderBlack)
        glDeleteProgram(m_shaderBlack);
}

void ModelViewerWindow::StartAnimation(double d0, double rho0, const DiagramSettings &settings)
{
    if (!m_modeler)
        return;

    m_modeler->Initialize(settings, d0, rho0);

    auto data = m_modeler->GetCurrentMesh();
    SetModelData(data.vertices, data.indices);

    m_isAnimating = true;
    m_animationTimer = 0.0f;

    // アニメーション開始時はリセット
    if (settings.view_settings.auto_reset_camera && !data.vertices.empty())
    {
        m_cameraTarget = glm::vec3(0.0f);
        m_cameraDistance = 8.0f;
    }
}

void ModelViewerWindow::StopAnimation()
{
    m_isAnimating = false;
}

void ModelViewerWindow::FrameModel(bool tube,bool front)
{
    if (m_vertices.empty()) return;
    glm::vec3 lo(FLT_MAX), hi(-FLT_MAX);
    for (const auto &vertex : m_vertices) {
        lo = glm::min(lo,vertex.Position);
        hi = glm::max(hi,vertex.Position);
    }
    m_cameraTarget = (hi+lo)*0.5f;
    m_cameraDistance = std::max(0.5f,glm::length(hi-lo)*1.36f);
    m_cameraYaw = tube ? 1.05f : 0.28f;
    m_cameraPitch = -0.43f;
    if (front) {
        m_cameraYaw=3.14159265f;
        m_cameraPitch=0;
        const auto size=hi-lo;
        const float aspect=m_lastViewportSize.y>0 ? m_lastViewportSize.x/m_lastViewportSize.y : 1.f;
        m_cameraDistance=1.36f*std::max(size.y,size.x/std::max(.1f,aspect))+.5f*size.z;
    }
}

void ModelViewerWindow::InitOpenGL()
{
    m_shaderLighting = CreateLightingShader();
    m_shaderBlack = CreateBlackShader();
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);
    glGenBuffers(1, &m_EBO);
#ifdef __EMSCRIPTEN__
    glGenBuffers(1, &m_edgeBuffer);
#endif
    UpdateBuffers();
}

void ModelViewerWindow::SetModelData(const std::vector<ModelVertex> &vertices, const std::vector<unsigned int> &indices)
{
    m_vertices = vertices;
    m_indices = indices;
    if (m_isInitialized)
    {
        UpdateBuffers();
    }
}

void ModelViewerWindow::UpdateBuffers()
{
    if (m_VAO == 0)
        return;
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER, m_vertices.size() * sizeof(ModelVertex), m_vertices.data(), GL_DYNAMIC_DRAW);
#ifdef __EMSCRIPTEN__
    // WebGL 2 lacks glPolygonMode. Build the triangle outlines on mesh changes.
    std::vector<unsigned int> edges;
    edges.reserve(m_indices.size() * 2);
    for (size_t i = 0; i + 2 < m_indices.size(); i += 3) {
        const auto a = m_indices[i], b = m_indices[i+1], c = m_indices[i+2];
        edges.insert(edges.end(), {a,b, b,c, c,a});
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_edgeBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, edges.size() * sizeof(unsigned int), edges.data(), GL_DYNAMIC_DRAW);
#endif
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, m_indices.size() * sizeof(unsigned int), m_indices.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ModelVertex), (void *)offsetof(ModelVertex, Position));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ModelVertex), (void *)offsetof(ModelVertex, Normal));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void ModelViewerWindow::RecreateFBO(int width, int height)
{
    if (m_fbo)
    {
        glDeleteFramebuffers(1, &m_fbo);
        glDeleteTextures(1, &m_texColor);
        glDeleteRenderbuffers(1, &m_rboDepth);
    }
    glGenFramebuffers(1, &m_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glGenTextures(1, &m_texColor);
    glBindTexture(GL_TEXTURE_2D, m_texColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_texColor, 0);
    glGenRenderbuffers(1, &m_rboDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, m_rboDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_rboDepth);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    m_lastViewportSize = ImVec2((float)width, (float)height);
}

void ModelViewerWindow::DrawContents(DiagramSettings &settings, bool annular)
{
    if (!settings.view_settings.is_visible)
    {
        ImVec2 size = ImGui::GetContentRegionAvail();
        if (size.y < 50)
            size.y = 50;
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.1f, 0.1f, 0.1f, 1.0f));
        ImGui::BeginChild("DisabledView", size, true);
        ImVec2 textSize = ImGui::CalcTextSize("3D Viewer Disabled");
        ImGui::SetCursorPos(ImVec2((size.x - textSize.x) * 0.5f, (size.y - textSize.y) * 0.5f));
        ImGui::TextDisabled("3D Viewer Disabled");
        ImGui::EndChild();
        ImGui::PopStyleColor();
        return;
    }

    if (!m_isInitialized)
    {
        InitOpenGL();
        m_isInitialized = true;
    }

    // アニメーション更新
    if (m_isAnimating && m_modeler)
    {
        m_animationTimer += ImGui::GetIO().DeltaTime * 1000.0f;
        if (m_animationTimer >= settings.animation_interval_ms)
        {
            m_animationTimer = 0.0f;
            bool hasNext = m_modeler->Step(settings);
            if (!hasNext && m_modeler->GetCurrentStep()<settings.max_iterations)
                g_LogSystem.AddLog("立体の計算が停止しました。完成したリング数  %d",m_modeler->GetCurrentStep());
            auto data = m_modeler->GetCurrentMesh();
            SetModelData(data.vertices, data.indices);
            if (!hasNext) m_isAnimating = false;
        }
    }

    // ★修正: アニメーション中のみカメラを自動追従させる
    if (m_isAnimating && settings.view_settings.auto_reset_camera && !m_vertices.empty())
    {
        glm::vec3 minPos(FLT_MAX), maxPos(-FLT_MAX);
        for (const auto &v : m_vertices)
        {
            minPos = glm::min(minPos, v.Position);
            maxPos = glm::max(maxPos, v.Position);
        }

        // 中心座標
        glm::vec3 center = (minPos + maxPos) * 0.5f;

        // モデルのサイズ (対角線の長さ)
        float dist = glm::length(maxPos - minPos);

        // 中心をターゲットに設定
        m_cameraTarget = center;

        // カメラ距離をモデルサイズに合わせて自動調整 (memo.cpp: maxDist * 1.5)
        // 最低でも 5.0f は離れる
        float targetDist = std::max(5.0f, dist * 1.5f);

        // 急にパッと変わると見づらい場合は補間しても良いですが、
        // memo.cppの挙動に合わせて即時反映させます
        m_cameraDistance = targetDist;

    }

    ImVec2 vSize = ImGui::GetContentRegionAvail();
    if (vSize.x <= 0)
        vSize.x = 1;
    if (vSize.y <= 0)
        vSize.y = 1;
    if (m_fbo == 0 || vSize.x != m_lastViewportSize.x || vSize.y != m_lastViewportSize.y)
    {
        RecreateFBO((int)vSize.x, (int)vSize.y);
    }

    // カメラ位置計算
    glm::vec3 forward;
    forward.x = cos(m_cameraPitch) * sin(m_cameraYaw);
    forward.y = sin(m_cameraPitch);
    forward.z = cos(m_cameraPitch) * cos(m_cameraYaw);
    glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
    glm::vec3 up = glm::normalize(glm::cross(right, forward));

    // マウス操作 (自動追従がOFFの時、または手動操作で介入したい場合)
    if (ImGui::IsWindowHovered())
    {
        ImGuiIO &io = ImGui::GetIO();

        // 自動追従中でもズーム操作だけは許可するか、あるいは完全に無効化するかですが、
        // ここでは「操作したら距離が変わる」ようにしておきます（次のフレームで自動補正されますが）
        if (io.MouseWheel != 0)
            m_cameraDistance *= (io.MouseWheel > 0) ? 0.9f : 1.1f;

        if (ImGui::IsMouseDown(0))
        {
            m_cameraYaw -= io.MouseDelta.x * 0.005f;
            m_cameraPitch -= io.MouseDelta.y * 0.005f;
            if (m_cameraPitch > 1.5f)
                m_cameraPitch = 1.5f;
            if (m_cameraPitch < -1.5f)
                m_cameraPitch = -1.5f;
        }
        if (ImGui::IsMouseDown(1))
        {
            float panSpeed = m_cameraDistance * 0.002f;
            m_cameraTarget -= right * io.MouseDelta.x * panSpeed;
            m_cameraTarget += up * io.MouseDelta.y * panSpeed;
        }
    }
    m_cameraPos = m_cameraTarget - forward * m_cameraDistance;

    // --- 描画 ---
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glViewport(0, 0, (int)vSize.x, (int)vSize.y);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    glClearColor(settings.view_settings.bg_color[0], settings.view_settings.bg_color[1], settings.view_settings.bg_color[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (!m_indices.empty())
    {
        glm::mat4 view = glm::lookAt(m_cameraPos, m_cameraTarget, glm::vec3(0, 1, 0));

        // ★修正: カメラ距離に応じて描画範囲(Near/Far Plane)を動的に調整
        float nearPlane = std::max(0.1f, m_cameraDistance * 0.01f);
        float farPlane = std::max(200.0f, m_cameraDistance * 10.0f);
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), vSize.x / vSize.y, nearPlane, farPlane);

        glm::mat4 model = glm::mat4(1.0f);
        glm::mat4 mvp = projection * view * model;

        // 1. 本体描画
        glUseProgram(m_shaderLighting);
        glUniformMatrix4fv(glGetUniformLocation(m_shaderLighting, "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(m_shaderLighting, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(m_shaderLighting, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        const auto &vs = settings.view_settings;
        glUniform3fv(glGetUniformLocation(m_shaderLighting, "viewPos"), 1, glm::value_ptr(m_cameraPos));

        glUniform1i(glGetUniformLocation(m_shaderLighting, "cameraLight"), vs.camera_light);
        glUniform3fv(glGetUniformLocation(m_shaderLighting, "lightPos"), 1, vs.light_pos);
        glUniform3f(glGetUniformLocation(m_shaderLighting, "lightColor"), 1.0f, 1.0f, 1.0f);
        glUniform3fv(glGetUniformLocation(m_shaderLighting, "objectColor"), 1, vs.model_color);
        glUniform1i(glGetUniformLocation(m_shaderLighting, "flatFaces"), vs.flat_faces);

        glUniform1f(glGetUniformLocation(m_shaderLighting, "ambientStrength"), vs.ambient_strength);

        glUniform1f(glGetUniformLocation(m_shaderLighting, "diffuseStrength"), vs.diffuse_strength);
        glUniform1f(glGetUniformLocation(m_shaderLighting, "specStrength"), vs.spec_strength);
        glUniform1f(glGetUniformLocation(m_shaderLighting, "specPower"), vs.spec_power);

        glBindVertexArray(m_VAO);
#ifndef __EMSCRIPTEN__
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
#endif
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);
        glDrawElements(GL_TRIANGLES, (GLsizei)m_indices.size(), GL_UNSIGNED_INT, 0);
        glDisable(GL_POLYGON_OFFSET_FILL);

        // 2. 輪郭線描画
        if (vs.show_edges)
        {
            glUseProgram(m_shaderBlack);
            glUniformMatrix4fv(glGetUniformLocation(m_shaderBlack, "MVP"), 1, GL_FALSE, glm::value_ptr(mvp));
            glUniform4fv(glGetUniformLocation(m_shaderBlack, "edgeColor"), 1, vs.edge_color);
            // スムージング
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
#ifdef __EMSCRIPTEN__
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_edgeBuffer);
            glDrawElements(GL_LINES, (GLsizei)m_indices.size() * 2, GL_UNSIGNED_INT, 0);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_EBO);
#else
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glEnable(GL_LINE_SMOOTH);
            glLineWidth(1.5f);

            glDrawElements(GL_TRIANGLES, (GLsizei)m_indices.size(), GL_UNSIGNED_INT, 0);

            glDisable(GL_LINE_SMOOTH);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
#endif
            glDisable(GL_BLEND);
        }
    }

    glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 画像表示
    ImVec2 imageStartPos = ImGui::GetCursorPos();
    ImGui::Image((ImTextureID)m_texColor, vSize, ImVec2(0, 1), ImVec2(1, 0));
    if (m_indices.empty()) {
        const char* message = !annular ? "この初期条件では立体を計算できませんでした" :
            m_isAnimating ? "計算中" : !m_vertices.empty() ? "この初期条件では立体を計算できませんでした" :
            "「クリック描画」で相図の初期値を選択してください";
        const auto start=ImGui::GetItemRectMin();
        const auto size=ImGui::CalcTextSize(message);
        ImGui::GetWindowDrawList()->AddText({start.x+std::max(8.f,(vSize.x-size.x)*.5f),start.y+vSize.y*.5f},
            IM_COL32(63,77,98,255),message);
        return;
    }

    // 情報オーバーレイ
    ImGui::SetCursorPos(ImVec2(imageStartPos.x + 10.0f, imageStartPos.y + 10.0f));
    ImGui::BeginGroup();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.4f));
    ImGui::BeginChild("Overlay", ImVec2(200, 100), true, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar);
    ImGui::TextColored(ImVec4(1, 1, 1, 1), "3D Model Viewer");
    ImGui::Separator();
    ImGui::TextColored(ImVec4(1, 1, 1, 1), "FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::TextColored(ImVec4(1, 1, 1, 1), "Vertices: %zu", m_vertices.size());
    ImGui::TextColored(ImVec4(1, 1, 1, 1), "Faces: %zu", m_indices.size() / 3);

    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::EndGroup();
}

// (シェーダー関数などは変更なし)
// ...
GLuint ModelViewerWindow::CompileShader(GLenum type, const char *src)
{
#ifdef __EMSCRIPTEN__
    std::string esSource = "#version 300 es\nprecision highp float;\n";
    esSource += std::strchr(src, '\n') + 1;
    src = esSource.c_str();
#endif
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        char info[512];
        glGetShaderInfoLog(shader, 512, nullptr, info);
        std::cerr << "SHADER ERROR: " << info << std::endl;
    }
    return shader;
}

GLuint ModelViewerWindow::CreateLightingShader()
{
    const char *vsSrc = "#version 330 core\n layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal; out vec3 FragPos; out vec3 Normal; uniform mat4 model; uniform mat4 view; uniform mat4 projection; void main(){ FragPos=vec3(model*vec4(aPos,1.0)); Normal=mat3(transpose(inverse(model)))*aNormal; gl_Position=projection*view*vec4(FragPos,1.0); }";
    const char *fsSrc = R"(#version 330 core
        out vec4 FragColor;
        in vec3 FragPos;
        in vec3 Normal;
        uniform vec3 viewPos, lightPos, lightColor, objectColor;
        uniform float ambientStrength, diffuseStrength, specStrength, specPower;
        uniform bool flatFaces, cameraLight;
        uniform mat4 view;
        void main() {
            vec3 norm = flatFaces ? normalize(cross(dFdx(FragPos),dFdy(FragPos))) : normalize(Normal);
            // Paper is visible from both sides. Light the side facing the viewer.
            vec3 toEye = normalize(viewPos-FragPos);
            if (dot(norm,toEye) < 0.0) norm = -norm;
            mat3 cameraToWorld = transpose(mat3(view));
            vec3 lightDir = cameraLight ? cameraToWorld*normalize(vec3(-0.65,0.78,0.84))
                                        : normalize(lightPos-FragPos);
            float diff = max(dot(norm,lightDir),0.0);
            if (cameraLight) {
                vec3 fill = cameraToWorld*normalize(vec3(0.9,-0.25,0.55));
                diff = 0.89*diff + 0.31*max(dot(norm,fill),0.0);
            }
            vec3 halfwayDir = normalize(lightDir+toEye);
            float spec = pow(max(dot(norm,halfwayDir),0.0),specPower);
            vec3 result = (ambientStrength+diffuseStrength*diff)*objectColor + vec3(specStrength*spec);
            FragColor = vec4(lightColor*result,1.0);
        })";
    GLuint prog = glCreateProgram();
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fsSrc);
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

void ModelViewerWindow::SaveToObj(const std::string &filename)
{
    if (m_indices.empty()) {
        g_LogSystem.AddLog("保存できる立体がありません。");
        return;
    }
    std::ofstream out(filename);
    if (!out)
    {
        g_LogSystem.AddLog("Failed to open file for export: %s", filename.c_str());
        return;
    }

    out.precision(9);
    out << "# Exported from ODSAT\n";
    for (const auto &v : m_vertices)
    {
        out << "v " << v.Position.x << " " << v.Position.y << " " << v.Position.z << "\n";
        out << "vn " << v.Normal.x << " " << v.Normal.y << " " << v.Normal.z << "\n";
    }

    for (size_t i = 0; i < m_indices.size(); i += 3)
    {
        // OBJ format uses 1-based indexing
        out << "f " << (m_indices[i] + 1) << "//" << (m_indices[i] + 1) << " "
            << (m_indices[i + 1] + 1) << "//" << (m_indices[i + 1] + 1) << " "
            << (m_indices[i + 2] + 1) << "//" << (m_indices[i + 2] + 1) << "\n";
    }
    out.close();
#ifdef __EMSCRIPTEN__
    DownloadBrowserFile(filename.c_str());
#endif
    g_LogSystem.AddLog("Model exported to %s", filename.c_str());
}

GLuint ModelViewerWindow::CreateBlackShader()
{
    const char *vsSrc = "#version 330 core\n layout(location=0) in vec3 aPos; uniform mat4 MVP; void main(){ gl_Position=MVP*vec4(aPos,1.0); }";
    const char *fsSrc = "#version 330 core\n out vec4 FragColor; uniform vec4 edgeColor; void main(){ FragColor=edgeColor; }";
    GLuint prog = glCreateProgram();
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fsSrc);
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}
