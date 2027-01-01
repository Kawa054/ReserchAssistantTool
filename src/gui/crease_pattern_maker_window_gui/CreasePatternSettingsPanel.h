#pragma once
#include "BoundaryPattern.h"
#include <optional>

class CreasePatternSettingsPanel {
public:
    explicit CreasePatternSettingsPanel(OrigamiDataManager* manager);
    void draw();
    void sync();
    void remember();
    void applyGeometry();
    void changeFold(int i, crease::Side side);
    void exportSVG(bool full);
    void refresh();
    boundary::Design& design;
    bool special() const { return design.system!=0; }
    bool moveJoint(int i, crease::Point point);
    OrigamiData data;
    crease::Module module;
    crease::Pattern unit, sheet;
    int selected = 0;
    std::optional<crease::Side> focusedLength;
    int rings = 10;
    unsigned viewVersion = 0;

private:
    int activeSystem = 0;
    unsigned seen = 0;
    int completed = 0;
    std::string issue;
    std::optional<boundary::Design> undoDesign;
    void drawBoundary();
    void refreshBoundary();
    OrigamiDataManager* manager;
    unsigned loaded = 0;
    OrigamiData initial;
    std::optional<OrigamiData> previous;
    bool automatic = true;
    bool pending = false;
    void modified(bool lengthsChanged);
    void apply();
    void saveJSON();
};
