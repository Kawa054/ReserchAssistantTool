#include "ModelViewerWindow.h"
#include "LogSystem.h"
#include <iostream>
#include <fstream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <algorithm> // min, max用

ModelViewerWindow::ModelViewerWindow(OrigamiDataManager *manager)
{
    m_modeler = std::make_unique<OrigamiModeler>(manager);

    // --- ダミー初期化 ---
    std::vector<ModelVertex> vertices;
    std::vector<unsigned int> indices;

    auto addTriangle = [&](glm::vec3 v0, glm::vec3 v1, glm::vec3 v2)
    {
        glm::vec3 edge1 = v1 - v0;
        glm::vec3 edge2 = v2 - v0;
        glm::vec3 normal = glm::normalize(glm::cross(edge1, edge2));
        unsigned int startIdx = (unsigned int)vertices.size();
        vertices.push_back({v0, normal});
        vertices.push_back({v1, normal});
        vertices.push_back({v2, normal});
        indices.push_back(startIdx + 0);
        indices.push_back(startIdx + 1);
        indices.push_back(startIdx + 2);
    };

    float s = 0.5f;
    float indentScale = 0.8f;

    auto addIndentedFace = [&](glm::vec3 v0, glm::vec3 v1, glm::vec3 v2, glm::vec3 v3)
    {
        glm::vec3 surfaceCenter = (v0 + v1 + v2 + v3) * 0.25f;
        glm::vec3 dentCenter = surfaceCenter * indentScale;
        addTriangle(v0, v1, dentCenter);
        addTriangle(v1, v2, dentCenter);
        addTriangle(v2, v3, dentCenter);
        addTriangle(v3, v0, dentCenter);
    };

    glm::vec3 p0(-s, -s, s);
    glm::vec3 p1(s, -s, s);
    glm::vec3 p2(s, s, s);
    glm::vec3 p3(-s, s, s);
    glm::vec3 p4(-s, -s, -s);
    glm::vec3 p5(s, -s, -s);
    glm::vec3 p6(s, s, -s);
    glm::vec3 p7(-s, s, -s);

    addIndentedFace(p0, p1, p2, p3);
    addIndentedFace(p5, p4, p7, p6);
    addIndentedFace(p4, p0, p3, p7);
    addIndentedFace(p1, p5, p6, p2);
    addIndentedFace(p3, p2, p6, p7);
    addIndentedFace(p4, p5, p1, p0);

    m_vertices = vertices;
    m_indices = indices;
}

ModelViewerWindow::~ModelViewerWindow()
{
    if (m_VAO)
        glDeleteVertexArrays(1, &m_VAO);
    if (m_VBO)
        glDeleteBuffers(1, &m_VBO);
    if (m_EBO)
        glDeleteBuffers(1, &m_EBO);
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

void ModelViewerWindow::InitOpenGL()
{
    m_shaderLighting = CreateLightingShader();
    m_shaderBlack = CreateBlackShader();
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);
    glGenBuffers(1, &m_EBO);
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
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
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

void ModelViewerWindow::DrawContents(DiagramSettings &settings)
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
            auto data = m_modeler->GetCurrentMesh();
            SetModelData(data.vertices, data.indices);
            if (!hasNext)
            {
                m_isAnimating = false;

                // ★追加: アニメーション完了時に動的ライト位置を設定に反映
                if (settings.view_settings.auto_adjust_light)
                {
                    settings.view_settings.light_pos[0] = m_dynamicLightPos.x;
                    settings.view_settings.light_pos[1] = m_dynamicLightPos.y;
                    settings.view_settings.light_pos[2] = m_dynamicLightPos.z;
                    m_isLightPosDynamic = false; // 動的モードをオフにする
                }
            }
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

        // ※memo.cppではYaw/Pitchも0にリセットしていましたが、
        // 回転操作ができなくなるため、ここでは距離とターゲットのみ追従させます。
        // もし回転も固定したい場合は以下を有効にしてください:
        // m_cameraYaw = 0.0f;
        // m_cameraPitch = 0.0f;

        // ★追加: ライトの位置も自動調整する
        if (settings.view_settings.auto_adjust_light)
        {
            // ★修正: ライトの位置をモデルの中心から、モデルサイズの半分だけオフセットし、Z方向はマイナス（奥側）に設定
            // これにより、モデルが大きくなってもライトが適切な距離を保つ
            m_dynamicLightPos = center + glm::vec3(dist * 0.5f, dist * 0.5f, -dist * 0.5f);
            m_isLightPosDynamic = true;
        }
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

        // ★修正: ライト位置を動的に設定
        if (m_isLightPosDynamic && settings.view_settings.auto_adjust_light)
        {
            glUniform3fv(glGetUniformLocation(m_shaderLighting, "lightPos"), 1, glm::value_ptr(m_dynamicLightPos));
        }
        else
        {
            glUniform3fv(glGetUniformLocation(m_shaderLighting, "lightPos"), 1, vs.light_pos);
        }

        glUniform3f(glGetUniformLocation(m_shaderLighting, "lightColor"), 1.0f, 1.0f, 1.0f);
        glUniform3fv(glGetUniformLocation(m_shaderLighting, "objectColor"), 1, vs.model_color);

        // Ambient計算
        float ambientVal = 1.0f - vs.ambient_strength; // 変数名は shadow_strength の名残かもしれませんが、今は ambient_strength として渡ってきます
        // 設定ウィンドウのUIに合わせて調整してください。
        // SettingsWindow.cpp で "Ambient" として 0.0~1.0 を渡しているならそのまま使います。
        glUniform1f(glGetUniformLocation(m_shaderLighting, "ambientStrength"), vs.ambient_strength);

        glUniform1f(glGetUniformLocation(m_shaderLighting, "diffuseStrength"), vs.diffuse_strength);
        glUniform1f(glGetUniformLocation(m_shaderLighting, "specStrength"), vs.spec_strength);
        glUniform1f(glGetUniformLocation(m_shaderLighting, "specPower"), vs.spec_power);

        glBindVertexArray(m_VAO);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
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
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

            // スムージング
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_LINE_SMOOTH);
            glLineWidth(1.5f);

            glDrawElements(GL_TRIANGLES, (GLsizei)m_indices.size(), GL_UNSIGNED_INT, 0);

            glDisable(GL_LINE_SMOOTH);
            glDisable(GL_BLEND);
        }
    }

    glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 画像表示
    ImVec2 imageStartPos = ImGui::GetCursorPos();
    ImGui::Image((void *)(intptr_t)m_texColor, vSize, ImVec2(0, 1), ImVec2(1, 0));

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

    if (m_modeler)
    {
        ImGui::TextColored(ImVec4(1, 1, 1, 1), "Step: %d", m_modeler->GetCurrentStep());
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::EndGroup();
}

// (シェーダー関数などは変更なし)
// ...
GLuint ModelViewerWindow::CompileShader(GLenum type, const char *src)
{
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
    const char *vsSrc = "#version 330 core\n layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal; flat out vec3 FragPos; flat out vec3 Normal; uniform mat4 model; uniform mat4 view; uniform mat4 projection; void main(){ FragPos=vec3(model*vec4(aPos,1.0)); Normal=mat3(transpose(inverse(model)))*aNormal; gl_Position=projection*view*vec4(FragPos,1.0); }";
    const char *fsSrc = "#version 330 core\n out vec4 FragColor; flat in vec3 FragPos; flat in vec3 Normal; uniform vec3 viewPos; uniform vec3 lightPos; uniform vec3 lightColor; uniform vec3 objectColor; uniform float ambientStrength; uniform float diffuseStrength; uniform float specStrength; uniform float specPower; void main(){ vec3 ambient=ambientStrength*lightColor; vec3 norm=normalize(Normal); vec3 lightDir=normalize(lightPos-FragPos); float diff=max(dot(norm,lightDir),0.0); vec3 diffuse=diffuseStrength*diff*lightColor; vec3 viewDir=normalize(viewPos-FragPos); vec3 halfwayDir=normalize(lightDir+viewDir); float spec=pow(max(dot(norm,halfwayDir),0.0),specPower); vec3 specular=specStrength*spec*lightColor; vec3 result=(ambient+diffuse)*objectColor+specular; FragColor=vec4(result,1.0); }";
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
    std::ofstream out(filename);
    if (!out)
    {
        g_LogSystem.AddLog("Failed to open file for export: %s", filename.c_str());
        return;
    }

    out << "# Exported from Origami Analysis Tool\n";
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