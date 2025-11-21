#pragma once
#include "imgui.h"

/**
 * @file LogSystem.h
 * @brief ツール全体のログの管理および描画に関するクラス
 * @author ichikawa.ryutaro
 */
class LogSystem
{
private:
    ImGuiTextBuffer Buf;
    bool ScrollToBottom;
    bool AutoScrollEnabled;

    void DrawSettings();
    void DrawLog();

public:
    LogSystem();

    void Clear();
    void AddLog(const char *fmt, ...) IM_FMTARGS(2);
    void Draw(const char *title);
};

extern LogSystem g_LogSystem;