#pragma once

#include "imgui.h"
#include <string>
#include <vector>
#include "OrigamiDataManager.h" // ★ Managerヘッダー

class DataLoaderWindow
{
public:
    // ★ コンストラクタ変更
    DataLoaderWindow(OrigamiDataManager *manager);

    void DrawContents();

private:
    void DrawIntroductionTab();
    void DrawDataLoaderTab();

    char m_filePathBuffer[256];

    // 内部保持用データ（必要に応じてManagerと同期）
    OrigamiData m_origamiData;

    // ★ Managerへのポインタ
    OrigamiDataManager *m_manager;
};