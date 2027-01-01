#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"
#include <stdio.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <GLES3/gl3.h>
#define GLFW_INCLUDE_NONE
#else
#include <glad/glad.h>
#endif
#include <GLFW/glfw3.h>

// 各クラスのヘッダー
#include "LogSystem.h"
#include "DynamicalSystemToolWindow.h"
#include "CreasePatternMakerWindow.h"
#include "DataLoaderWindow.h"
#include "OrigamiDataManager.h" // ★ 追加: データマネージャのヘッダー

LogSystem g_LogSystem;
// DynamicalSystemToolWindow g_DynamicalSystemToolWindow; // ★ 削除: グローバル変数を廃止し、main内に移動します

static void glfw_error_callback(int error, const char *description)
{
    fprintf(stderr, "Glfw Error %d: %s\n", error, description);
}

int main(int, char **)
{
    // --- ★ データ共有マネージャの作成 ---
    // これがシステム全体で唯一のデータの実体となります
    OrigamiDataManager sharedDataManager;

    // --- ★ 各ウィンドウのインスタンス化 ---
    // コンストラクタ経由でマネージャのポインタを渡します
    CreasePatternMakerWindow crease_pattern_window(&sharedDataManager);
    DataLoaderWindow data_loader_window(&sharedDataManager);

    // グローバルからローカル変数に変更しました。名前も変数規則に合わせて変更しています。
    DynamicalSystemToolWindow dynamical_system_window(&sharedDataManager);

    // --- 1. GLFW とウィンドウの初期化 ---
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

#ifdef __EMSCRIPTEN__
    const char *glsl_version = "#version 300 es";
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    const char *glsl_version = "#version 330";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow *window = glfwCreateWindow(1600, 900, "解析ツール", NULL, NULL);
    if (window == NULL)
        return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Vsync

#ifndef __EMSCRIPTEN__
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        fprintf(stderr, "Failed to initialize GLAD\n");
        return 1;
    }

#endif
    // --- 3. ImGui と ImPlot の初期化 ---
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGuiIO &io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    // io.IniFilename = NULL;

    ImGui::StyleColorsDark();

    // フォント設定
#ifdef __EMSCRIPTEN__
    io.IniFilename = nullptr;
    const char *font_path = "/font.ttf";
#else
    const char *font_path = "C:\\Windows\\Fonts\\meiryo.ttc";
#endif
    float font_size = 18.0f;
    static const ImWchar ranges[] = {
        0x0020,
        0x007E,
        0x0370,
        0x03FF,
        0x2070,
        0x209F,
        0x2113, 0x2113, // ℓ
        0x221A, 0x221A, // √
        0x3000,
        0x30FF,
        0x3040,
        0x309F,
        0x30A0,
        0x30FF,
        0x4E00,
        0x9FFF,
        0,
    };
    io.Fonts->AddFontFromFileTTF(font_path, font_size, NULL, ranges);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
#ifdef __EMSCRIPTEN__
    ImGui_ImplGlfw_InstallEmscriptenCallbacks(window, "#canvas");
#endif
    ImGui_ImplOpenGL3_Init(glsl_version);

    g_LogSystem.AddLog("アプリケーション起動完了。");

    // --- 4. メインループ ---
    auto frame = [&]()
    {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // ドッキングスペースの構築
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

            ImGui::DockBuilderDockWindow("データ読み込みウィンドウ", dock_id_top);
            ImGui::DockBuilderDockWindow("解析ウィンドウ", dock_id_top);
            ImGui::DockBuilderDockWindow("折り目作成ツール", dock_id_top);
            ImGui::DockBuilderDockWindow("関数グラフ", dock_id_bottom);
            ImGui::DockBuilderDockWindow("出力コンソール", dock_id_bottom);
            ImGui::DockBuilderFinish(dockspace_id);
        }
        ImGui::End();

        // --- ウィンドウ描画 ---

        ImGui::Begin("データ読み込みウィンドウ");
        {
            data_loader_window.DrawContents();
        }
        ImGui::End();

        if (ImGui::Begin("解析ウィンドウ"))
        {
            // ★ グローバル変数ではなくローカル変数を使用
            dynamical_system_window.DrawContents();
        }
        ImGui::End();

        if (ImGui::Begin("折り目作成ツール"))
        {
            crease_pattern_window.draw();
        }
        ImGui::End();

        ImGui::Begin("関数グラフ");
        {
            ImGui::Text("ここは「関数グラフ」タブの中身です。");
            static float values[90] = {};
            static int values_offset = 0;
            static double refresh_time = 0.0;
            if (refresh_time == 0.0)
                refresh_time = ImGui::GetTime();
            while (refresh_time < ImGui::GetTime())
            {
                static float phase = 0.0f;
                values[values_offset] = cosf(phase);
                values_offset = (values_offset + 1) % IM_ARRAYSIZE(values);
                phase += 0.10f;
                refresh_time += 1.0f / 60.0f;
            }
            ImGui::PlotLines("sin(t)", values, IM_ARRAYSIZE(values), values_offset, NULL, -1.0f, 1.0f, ImVec2(0, 200));
        }
        ImGui::End();

        g_LogSystem.Draw("出力コンソール");

        // --- 5. レンダリング ---
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.45f, 0.55f, 0.60f, 1.00f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    };

#ifdef __EMSCRIPTEN__
    // simulate_infinite_loop keeps main's stack (including all windows) alive.
    emscripten_set_main_loop_arg([](void *p) {
        (*static_cast<decltype(frame) *>(p))();
    }, &frame, 0, true);
#else
    while (!glfwWindowShouldClose(window))
        frame();
#endif

    // --- 6. クリーンアップ ---
    ImPlot::DestroyContext();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
