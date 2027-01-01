#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <memory>

// A step is a complete strip between two spatial polygons. Mesh and
// observables are emitted by the same propagation, in double precision.
namespace boundary {
// Rows A,B,C,D,E,F of one flat ring, followed by a translated A,B.
// The optional checkpoints come from uninterrupted high precision integration.
struct Material {
    glm::dvec2 periods{};
    std::vector<glm::dvec2> uv;
    std::vector<glm::dvec3> initial;
    std::vector<std::vector<glm::dvec3>> checkpoints;
};

struct Maxwell {
    int N = 10;
    double alphaDeg = 38;
    double radius = 1.57782444;
    double tilt = 1.42157246;
    double tiltWave = 0.01;
    double radialWave = 0;
    double heightWave = 0;
    std::vector<glm::dvec2> offsets; // displacements of B in the flat sheet
    std::shared_ptr<const Material> material;
    bool replay = true;
    int cell = 0;
    bool shiftB(glm::dvec2 delta);
    bool anchored() const {
        return material && replay && offsets.empty() && !material->checkpoints.empty();
    }
};

struct FlatRing {
    int n;
    glm::dvec2 periods{};
    std::vector<glm::dvec2> uv;
    explicit FlatRing(const Maxwell&);
    glm::dvec2 at(int group,int cell) const;
    glm::dvec2 sides(int cell) const;
    bool regular() const;
};

struct Spidron {
    double s = 0.72;
    double rotation = 0.35;
    double theta = -0.9452817215384542;
    double I = 0.6649812027418519;
};

// Both views edit the same initial conditions, retaining each system on switches.
struct Design {
    Maxwell maxwell;
    Spidron spidron;
    int rings = 3, layers = 6;
    int system = 0; // annular, Maxwell, Spidron
    unsigned revision = 0;
    bool tube() const { return system == 1; }
    int& steps() { return tube() ? rings : layers; }
    void reset() {
        if (tube()) { maxwell = {}; rings = 3; }
        else { spidron = {}; layers = 6; }
    }
};

struct Evolution {
    std::vector<glm::dvec3> vertices;
    std::vector<unsigned> indices;
    // Entry 0 is the initial boundary. Each entry indexes a valid mesh prefix.
    struct Frame {
        size_t vertices, indices;
        double x, y; // Maxwell: step, mean half-chord. Spidron: theta, normalized I.
        double minD, maxD; // Maxwell only
    };
    std::vector<Frame> frames;
    std::string error;
    double maxReplayError = 0;
    bool closed = false;
    int completed() const { return frames.empty() ? 0 : int(frames.size()) - 1; }
};

bool validParameters(const Maxwell& p);
bool nestedSquares(const Spidron& p);
bool validParameters(const Spidron& p);
Evolution propagate(const Maxwell& p, int steps);
Evolution propagate(const Spidron& p, int steps);
}
