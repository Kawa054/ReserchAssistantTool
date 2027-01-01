// Headless WebAssembly entry point for the local MCP process.
// Keep the desktop map, float precision and mesh topology as the single source.
#include "OrigamiMap.h"
#include "OrigamiModeler.h"
#include "BoundaryEvolution.h"
#include <emscripten/bind.h>
#include <cmath>
#include <vector>

using emscripten::val;

namespace {
template<class T>
val copyArray(const std::vector<T>& values) {
    // A view into WASM memory would outlive the vector or become invalid on growth.
    return val(emscripten::typed_memory_view(values.size(), values.data())).call<val>("slice");
}

template<class T>
void parameter(val args, val settings, const char* key, T& value) {
    if (!args[key].isUndefined()) value = args[key].as<T>();
    settings.set(key, value);
}

val boundaryResult(const boundary::Evolution& e, val settings, bool tube, bool mesh) {
    auto result = val::object();
    result.set("parameters", settings);
    result.set("completed", e.completed());
    result.set("error", e.error);
    result.set("vertices", unsigned(e.vertices.size()));
    result.set("triangles", unsigned(e.indices.size()/3));
    auto points = val::array();
    for (const auto& f : e.frames) {
        auto row = val::array();
        row.set(0, f.x);
        row.set(1, f.y);
        if (tube) {
            row.set(2, f.minD);
            row.set(3, f.maxD);
        }
        points.call<void>("push", row);
    }
    result.set("points", points);
    if (mesh) {
        std::vector<double> xyz;
        for (const auto& v : e.vertices) xyz.insert(xyz.end(), {v.x,v.y,v.z});
        result.set("positions", copyArray(xyz));
        result.set("indices", copyArray(e.indices));
    }
    return result;
}

val maxwell(val args, int steps, bool mesh) {
    boundary::Maxwell p;
    auto settings = val::object();
    parameter(args,settings,"N",p.N);
    parameter(args,settings,"alphaDeg",p.alphaDeg);
    parameter(args,settings,"radius",p.radius);
    parameter(args,settings,"tilt",p.tilt);
    parameter(args,settings,"tiltWave",p.tiltWave);
    parameter(args,settings,"radialWave",p.radialWave);
    parameter(args,settings,"heightWave",p.heightWave);
    if (!args["offsets"].isUndefined()) {
        const auto offsets=args["offsets"];
        for (unsigned i=0;i<offsets["length"].as<unsigned>();++i)
            p.offsets.emplace_back(offsets[i][0].as<double>(),offsets[i][1].as<double>());
        settings.set("offsets",offsets);
    }
    return boundaryResult(boundary::propagate(p,steps),settings,true,mesh);
}

val spidron(val args, int steps, bool mesh) {
    boundary::Spidron p;
    auto settings = val::object();
    parameter(args,settings,"s",p.s);
    parameter(args,settings,"rotation",p.rotation);
    parameter(args,settings,"theta",p.theta);
    parameter(args,settings,"I",p.I);
    return boundaryResult(boundary::propagate(p,steps),settings,false,mesh);
}

class Simulation {
    OrigamiDataManager manager;
    DiagramSettings settings{};

public:
    Simulation(val design, bool signedD) {
        OrigamiData data;
        const auto p = design["parameters"];
        const auto rows = design["data"];
        data.N = p["N"].as<int>();
        data.n = p["n"].as<int>();
        data.s = p["s"].as<double>();
        data.mu = p["mu"].as<double>();
        data.k = emscripten::vecFromJSArray<int>(rows["k"]);
        data.sigma = emscripten::vecFromJSArray<std::string>(rows["sigma"]);
        data.l_L = emscripten::vecFromJSArray<double>(rows["l_L"]);
        data.l_M = emscripten::vecFromJSArray<double>(rows["l_M"]);
        data.l_R = emscripten::vecFromJSArray<double>(rows["l_R"]);
        manager.SetData(data);
        settings.param_N = data.N;
        settings.param_s = data.s;
        settings.param_mu = data.mu;
        settings.allow_negative_values = signedD;
        settings.stop_on_error = true;
        settings.discard_on_error = false;
    }

    // Input has already been checked by the shared JS adapter.
    val trace(float d, float rho, int steps) {
        settings.max_iterations = steps;
        OrigamiMap system(&manager);
        auto orbit = system.generateOrbit({d, rho}, settings);
        auto result = val::object();
        result.set("d", copyArray(orbit.x_data));
        result.set("rho", copyArray(orbit.y_data));
        return result;
    }

    val surface(float d, float rho, int steps) {
        OrigamiModeler model(&manager);
        settings.max_iterations = steps;
        model.Initialize(settings, d, rho);
        auto mesh = model.GetCurrentMesh();
        size_t vertexCount = 0, indexCount = 0;
        int complete = 0;
        // A failed Step can have appended part of a ring. Return only full steps.
        while (complete < steps && model.Step(settings)) {
            bool finite = true;
            for (size_t i = vertexCount; i < mesh.vertices.size(); ++i) {
                const auto& p = mesh.vertices[i].Position;
                if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {
                    finite = false;
                    break;
                }
            }
            if (!finite) break;
            vertexCount = mesh.vertices.size();
            indexCount = mesh.indices.size();
            ++complete;
        }

        std::vector<float> positions;
        positions.reserve(3 * vertexCount);
        for (size_t i = 0; i < vertexCount; ++i) {
            const auto& p = mesh.vertices[i].Position;
            positions.insert(positions.end(), {p.x, p.y, p.z});
        }
        std::vector<unsigned int> indices(mesh.indices.begin(), mesh.indices.begin() + indexCount);
        auto result = val::object();
        result.set("positions", copyArray(positions));
        result.set("indices", copyArray(indices));
        result.set("steps", complete);
        return result;
    }
};
}

EMSCRIPTEN_BINDINGS(odsat) {
    emscripten::function("maxwell", &maxwell);
    emscripten::function("spidron", &spidron);
    emscripten::class_<Simulation>("Simulation")
        .constructor<val, bool>()
        .function("trace", &Simulation::trace)
        .function("surface", &Simulation::surface);
}
