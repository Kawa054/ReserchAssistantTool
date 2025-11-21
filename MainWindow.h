#pragma once
#include "imgui.h"
#include "DynamicalSystemGraphWindow.h"
#include "SettingsWindow.h"
#include "SimulationWindow.h"

class MainWindow
{
public:
    MainWindow();
    void Draw();

private:
    DynamicalSystemGraphWindow dsGraphWindow;
    SettingsWindow settingsWindow;
    SimulationWindow simulationWindow;
};