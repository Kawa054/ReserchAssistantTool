#pragma once
#include "CreasePatternSettingsPanel.h"
#include "imgui.h"

class CreasePatternEditorCanvas {
public:
    void draw(CreasePatternSettingsPanel& editor);
private:
    struct Camera { ImVec2 pan{}; double zoom = 1; };
    Camera cameras[2];
    unsigned version = 0;
    int layout = 0;
    int dragging = -1;
    bool showLabels = true;
    bool blocked = false;
    double dragScale = 1;
    crease::Point dragOrigin{};
    crease::Point jointStart{};
    ImVec2 mouseStart{};
    crease::Module original;
    void drawPattern(CreasePatternSettingsPanel& editor, bool full, ImVec2 size);
};
