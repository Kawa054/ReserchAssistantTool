#include "LogSystem.h"
#include <stdarg.h>

LogSystem::LogSystem()
{
    ScrollToBottom = true;
    AutoScrollEnabled = true;
}

void LogSystem::Clear()
{
    Buf.clear();
}

void LogSystem::AddLog(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    Buf.appendfv(fmt, args);
    va_end(args);

    Buf.append("\n");

    if (AutoScrollEnabled)
    {
        ScrollToBottom = true;
    }
}

void LogSystem::DrawSettings()
{
    ImGui::BeginChild("SettingsChild", ImVec2(0, 0), true);
    ImGui::Text("設定");
    ImGui::Separator();
    if (ImGui::Button("クリア", ImVec2(-1, 0)))
    {
        Clear();
    }
    ImGui::Separator();
    ImGui::Checkbox("自動スクロール", &AutoScrollEnabled);
    ImGui::EndChild();
}

void LogSystem::DrawLog()
{
    ImGui::BeginChild("LogRegion", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::TextUnformatted(Buf.begin(), Buf.end());
    if (ScrollToBottom)
    {
        ImGui::SetScrollHereY(1.0f);
        ScrollToBottom = false;
    }
    ImGui::EndChild();
}

void LogSystem::Draw(const char *title)
{
    ImGui::Begin(title);
    ImGuiTableFlags flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;
    if (ImGui::BeginTable("LogSplitTable", 2, flags))
    {
        ImGui::TableSetupColumn("Settings", ImGuiTableColumnFlags_WidthFixed, 150.0f);
        ImGui::TableSetupColumn("Log", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        DrawSettings();
        ImGui::TableSetColumnIndex(1);
        DrawLog();
        ImGui::EndTable();
    }
    ImGui::End();
}