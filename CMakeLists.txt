# 最小バージョン要件
cmake_minimum_required(VERSION 3.10)

# プロジェクト名と言語設定
project(ReserchAssistTool LANGUAGES C CXX)

# C++標準の設定
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ------------------------------------------------
# --- ソースファイルとライブラリのパスを定義 ---
# ------------------------------------------------

# src フォルダ内のすべての .cpp と .h を自動で取得
file(GLOB_RECURSE APP_SOURCES
    "src/*.cpp"
    "src/*.h"
)

# GLAD
set(GLAD_DIR "${CMAKE_SOURCE_DIR}/dependencies/glad")
set(GLAD_SOURCES "${GLAD_DIR}/src/glad.c")

# GLM
set(GLM_DIR "${CMAKE_SOURCE_DIR}/dependencies/glm")

# IMGUI
set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/dependencies/imgui")
set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"

    # (Filament 導入前のパス)
    "${IMGUI_DIR}/imgui_impl_glfw.cpp"
    "${IMGUI_DIR}/imgui_impl_opengl3.cpp"
)

# 5. IMPLOT
set(IMPLOT_DIR "${CMAKE_SOURCE_DIR}/dependencies/implot")
set(IMPLOT_SOURCES
    "${IMPLOT_DIR}/implot.cpp"
    "${IMPLOT_DIR}/implot_items.cpp"
)

# GLFW
set(GLFW_DIR "${CMAKE_SOURCE_DIR}/dependencies/GLFW")

# (Filament 導入前の MinGW 用パス)
# set(GLFW_LIBRARY "${GLFW_DIR}/lib-mingw-w64/libglfw3.a")

# ------------------------------------------------
# --- ビルドターゲットの定義 ---
# ------------------------------------------------

# 実行ファイルの追加
add_executable(${PROJECT_NAME}
    ${APP_SOURCES} # main.cpp だけでなく src/ 配下すべて
    ${GLAD_SOURCES}
    ${IMGUI_SOURCES}
    ${IMPLOT_SOURCES}
)

# インクルードディレクトリ
target_include_directories(${PROJECT_NAME} PRIVATE
    "src" # src フォルダもインクルードパスに追加
    "src/common"
    "src/dynamical_system"
    "src/gui/data_loader_window_gui"
    "src/gui/analysis_window_gui"
    "src/gui/crease_pattern_maker_window_gui"
    "${GLFW_DIR}/include"
    "${GLAD_DIR}/include"
    "${GLM_DIR}"
    "${IMGUI_DIR}"
    "${IMPLOT_DIR}"
    "${CMAKE_SOURCE_DIR}/dependencies/nlohmann" # ★ nlohmann/json のパスを追加
)

# コンパイル定義の追加 (ImGuiローダー)
target_compile_definitions(${PROJECT_NAME} PRIVATE
    IMGUI_IMPL_OPENGL_LOADER_GLAD
)

# ライブラリのリンク
# find_package(glfw3 REQUIRED)
set(GLFW_LIBRARY
    "${CMAKE_SOURCE_DIR}/dependencies/GLFW/build-mingw-static/src/libglfw3.a"
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
    ${GLFW_LIBRARY}
    opengl32
    gdi32
    user32
    shell32
    comdlg32
)

add_compile_options(-finput-charset=UTF-8)

# デバッグする場合コメントアウト
# set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
