#pragma once
#include "BoundaryEvolution.h"
#include "DiagramSettings.h"

class ModelViewerWindow;
bool DrawBoundaryInputs(boundary::Design& design, bool editor);

class BoundaryWindow {
public:
    explicit BoundaryWindow(boundary::Design& d) : design(d) {}
    DiagramSettings settings{};
    void DrawParameters(bool isTube, bool changed, ModelViewerWindow& viewer);
    void DrawPlot(ModelViewerWindow& viewer);

private:
    boundary::Design& design;
    boundary::Maxwell& maxwell = design.maxwell;
    boundary::Spidron& spidron = design.spidron;
    boundary::Evolution result;
    bool tube = false;
    int& rings = design.rings;
    int& layers = design.layers;
    int frame = 0;
    unsigned seen = 0;
    bool playing = false;
    bool fitPlot = true;
    double nextTime = 0;
    void Recompute(ModelViewerWindow& viewer, bool resetCamera);
    void ShowFrame(ModelViewerWindow& viewer);
};
