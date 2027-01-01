#pragma once
#include "imgui.h"
#include <string>
#include "DiagramSettings.h"

enum class SettingsAction
{
    None,
    RunGrid,
    ClearGrid,
    ExportObj,
    StopModeling
};

class SettingsWindow
{
public:
    SettingsWindow();
    SettingsAction DrawContents(DiagramSettings &settings);
    static SettingsAction DrawViewerSettings(DiagramSettings &settings);
};
