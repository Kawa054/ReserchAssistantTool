#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h" // ★ ImPlot をインクルード
#include <stdio.h>

// OpenGLローダー (Gladなど)
#include <glad/glad.h>
#include <GLFW/glfw3.h>

// 各クラスのヘッダーをインクルード
#include "LogSystem.h"
#include "DynamicalSystemToolWindow.h"
#include "CreasePatternMakerWindow.h"
#include "DataLoaderWindow.h"

LogSystem g_LogSystem;
DynamicalSystemToolWindow g_DynamicalSystemToolWindow;

static void glfw_error_callback(int error, const char *description)
{
    fprintf(stderr, "Glfw Error %d: %s\n", error, description);
}

int main(int, char **)
{
    CreasePatternMakerWindow crease_pattern_window;
    DataLoaderWindow data_loader_window; // ★ DataLoaderWindow のインスタンスを作成

    // --- 1. GLFW とウィンドウの初期化 ---
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    const char *glsl_version = "#version 330";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    // ★ ユーザー指定の 1600x900, "解析ツール" に設定 ★
    GLFWwindow *window = glfwCreateWindow(1600, 900, "解析ツール", NULL, NULL);
    if (window == NULL)
        return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Vsync

    // --- 2. Glad の初期化 ---
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        fprintf(stderr, "Failed to initialize GLAD\n");
        return 1;
    }

    // --- 3. ImGui と ImPlot の初期化 ---
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext(); // ★ ImPlot のコンテキストを作成 ★

    ImGuiIO &io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    // io.IniFilename = NULL; // ★ レイアウトの保存/復元を有効に戻すため、この行を削除またはコメントアウトします

    ImGui::StyleColorsDark();

    // ★ 日本語フォントのロード ★
    const char *font_path = "C:\\Windows\\Fonts\\meiryo.ttc";
    float font_size = 18.0f;
    static const ImWchar ranges[] = {
        0x0020,
        0x007E, // Basic Latin (ASCII)
        0x0370,
        0x03FF, // ★ ギリシャ文字 (ρ は 0x03C1)
        0x2070,
        0x209F, // ★ 添え字 (m は 0x2098)
        0x3000,
        0x30FF, // CJK Symbols (句読点など)
        0x3040,
        0x309F, // Hiragana (ひらがな)
        0x30A0,
        0x30FF, // Katakana (カタカナ)
        0x4E00,
        0x9FFF, // CJK Unified Ideographs (漢字)
        0,      // 範囲の終端
    };
    io.Fonts->AddFontFromFileTTF(font_path, font_size, NULL, ranges);

    // バックエンドの初期化
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    g_LogSystem.AddLog("アプリケーション起動完了。");

    // --- 4. メインループ ---
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // ★ ドッキングレイアウトの構築 ★
        ImGuiViewport *viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGuiWindowFlags host_window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                             ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoDocking;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("DockSpace Host Window", nullptr, host_window_flags);
        ImGui::PopStyleVar(3);
        ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

        // ★ 初回レイアウト定義 (ユーザー指定の 0.64f 分割) ★
        static bool first_time = true;
        if (first_time)
        {
            first_time = false;
            ImGui::DockBuilderRemoveNode(dockspace_id);
            ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_None | ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockspace_id, viewport->WorkSize);

            ImGuiID dock_id_top;
            ImGuiID dock_id_bottom;
            ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Up, 0.64f, &dock_id_top, &dock_id_bottom);

            ImGuiDockNode *top_node = ImGui::DockBuilderGetNode(dock_id_top);
            ImGuiDockNode *bottom_node = ImGui::DockBuilderGetNode(dock_id_bottom);
            if (top_node && bottom_node)
            {
                top_node->LocalFlags |= ImGuiDockNodeFlags_NoResizeY;
                bottom_node->LocalFlags |= ImGuiDockNodeFlags_NoResizeY;
            }

            // ★ ユーザー指定のウィンドウ名でドッキング ★
            ImGui::DockBuilderDockWindow("データ読み込みウィンドウ", dock_id_top);
            ImGui::DockBuilderDockWindow("解析ウィンドウ", dock_id_top);
            ImGui::DockBuilderDockWindow("折り目作成ツール", dock_id_top);
            ImGui::DockBuilderDockWindow("関数グラフ", dock_id_bottom);
            ImGui::DockBuilderDockWindow("出力コンソール", dock_id_bottom);
            ImGui::DockBuilderFinish(dockspace_id);
        }
        ImGui::End(); // DockSpace Host Window

        // ★ 各ウィンドウの描画 ★

        // --- 上部 ---
        ImGui::Begin("データ読み込みウィンドウ");
        {
            data_loader_window.DrawContents();
        }
        ImGui::End();

        // ★ Begin の名前を DockBuilder と一致させる ★
        ImGui::Begin("解析ウィンドウ");
        {
            g_DynamicalSystemToolWindow.DrawContents();
        }
        ImGui::End();

        ImGui::Begin("折り目作成ツール");
        {
            crease_pattern_window.draw();
        }
        ImGui::End();

        // --- 下部 ---
        ImGui::Begin("関数グラフ");
        {
            ImGui::Text("ここは「関数グラフ」タブの中身です。");
            static float values[90] = {};
            static int values_offset = 0;
            static double refresh_time = 0.0;
            if (refresh_time == 0.0) // NOLINT
                refresh_time = ImGui::GetTime();
            while (refresh_time < ImGui::GetTime())
            {
                static float phase = 0.0f;
                values[values_offset] = cosf(phase);
                values_offset = (values_offset + 1) % IM_ARRAYSIZE(values);
                phase += 0.10f; // NOLINT
                refresh_time += 1.0f / 60.0f;
            }
            ImGui::PlotLines("sin(t)", values, IM_ARRAYSIZE(values), values_offset, NULL, -1.0f, 1.0f, ImVec2(0, 200));
        }
        ImGui::End();

        g_LogSystem.Draw("出力コンソール");

        // --- 5. ImGuiのレンダリング ---
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.45f, 0.55f, 0.60f, 1.00f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    // --- 6. クリーンアップ ---
    ImPlot::DestroyContext(); // ★ ImPlot のコンテキストを破棄 ★
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}