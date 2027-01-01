#pragma once
#include "ModulePattern.h"

namespace crease {
struct BoundaryPatterns {
    Pattern unit, sheet;
    int completed = 0;
    std::string error;
    explicit BoundaryPatterns(const boundary::Design& design);
    BoundaryPatterns() = default;
};
bool moveJoint(boundary::Design& d, int point, Point target);
}
