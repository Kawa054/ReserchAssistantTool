#pragma once
#include "OrigamiDataManager.h"
#include <glm/glm.hpp>
#include <array>
#include <vector>
#include <string>

namespace crease {
using Point = glm::dvec2;
enum class Side { L, M, R };
struct Edge {
    unsigned a, b;
    int step;
    Side side;
    char fold; // M, V, U (unassigned), B (open end)
    bool seam; // outermost longitudinal edge, repeated only once between modules
    const char* label = nullptr;
};
struct Pattern {
    std::vector<Point> points;
    std::vector<Edge> edges;
    std::vector<std::array<unsigned,3>> faces;
    Point lo{}, hi{};
    bool reference = false;
    std::string error;
    int copies = 0, rings = 0;
    const char* system = "annular";
    bool nested = false;
    std::string svg() const;
};

// A and B are interleaved rows around the tube, one pitch apart.
// p[0], p[1] are the initial A,B; p[i+2] replaces one of the two rows.
// The rows start with A above B. A second A one pitch below closes the unit.
struct Module {
    double pitch = 1;
    std::vector<Point> p;
    std::vector<bool> replaceB;
    double error = 0;
    bool periodic = true;
    bool lastG = false;
    bool reference() const { return !periodic || error > 1e-5; }
    static Module fromLengths(const OrigamiData& data);
    bool move(int index, Point delta);
    void resizePitch(double height);
    void measure(OrigamiData& data) const;
    Pattern build(const OrigamiData& data, int copies, int rings) const;
private:
    bool valid() const;
};
}
