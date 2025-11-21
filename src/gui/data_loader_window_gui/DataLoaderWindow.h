#pragma once

#include "imgui.h"
#include <string>
#include <vector>

class DataLoaderWindow
{
public:
    DataLoaderWindow();

    // ウィンドウを描画する
    void DrawContents();

private:
    // ファイルパスを保持するバッファ
    char m_filePathBuffer[256];
};
