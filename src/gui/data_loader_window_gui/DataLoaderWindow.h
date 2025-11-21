#pragma once

#include "imgui.h"
#include <string>
#include <vector>
#include "OrigamiData.h" // ★ OrigamiData構造体をインクルード

class DataLoaderWindow
{
public:
    DataLoaderWindow();

    // ウィンドウの中身を描画する
    void DrawContents();

private:
    // 「使い方」タブを描画する
    void DrawIntroductionTab();

    // 「データロード」タブを描画する
    void DrawDataLoaderTab();

    // ファイルパスを保持するバッファ
    char m_filePathBuffer[256];

    // ロードしたデータを保持する
    OrigamiData m_origamiData;
};
