# 最小バージョン要件
cmake_minimum_required(VERSION 3.16)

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

# Build the bundled GLFW sources with the same compiler as the app.
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(dependencies/GLFW EXCLUDE_FROM_ALL)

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
target_link_libraries(${PROJECT_NAME}
    PRIVATE
    glfw
    opengl32
    gdi32
    user32
    shell32
    comdlg32
)

if(MINGW)
    target_compile_options(${PROJECT_NAME} PRIVATE -finput-charset=UTF-8)
    target_link_options(${PROJECT_NAME} PRIVATE -static)
endif()

# デバッグする場合コメントアウト
# set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
