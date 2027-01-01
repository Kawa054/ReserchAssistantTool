#pragma once
#include "../dynamical_system/BoundaryEvolution.h"
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <cmath>

namespace boundary {
template<int dim>
inline glm::vec<dim,double> coordinates(const nlohmann::json& value) {
    if (!value.is_array() || value.size()!=dim) throw std::invalid_argument("Invalid vector");
    glm::vec<dim,double> v;
    for (int i=0;i<dim;++i) {
        if (!value[i].is_number() || !(std::abs(value[i].get<double>())<=1e6))
            throw std::invalid_argument("Invalid coordinate");
        v[i]=value[i].get<double>();
    }
    return v;
}
template<int dim>
inline std::vector<glm::vec<dim,double>> points(const nlohmann::json& list, int count) {
    if (!list.is_array() || int(list.size())!=count) throw std::invalid_argument("Invalid row size");
    std::vector<glm::vec<dim,double>> out;
    for (auto& v:list) out.push_back(coordinates<dim>(v));
    return out;
}
template<int dim>
inline nlohmann::ordered_json encode(const std::vector<glm::vec<dim,double>>& points) {
    auto list=nlohmann::ordered_json::array();
    for (auto& v:points) {
        auto row=nlohmann::ordered_json::array();
        for (int i=0;i<dim;++i) row.push_back(v[i]);
        list.push_back(std::move(row));
    }
    return list;
}

inline std::string serialize(const Design& d) {
    nlohmann::ordered_json j;
    j["system"] = d.tube() ? "maxwell" : "spidron";
    j["steps"] = d.tube() ? d.rings : d.layers;
    if (d.tube()) {
        const auto& p = d.maxwell;
        j["parameters"] = {{"N",p.N},{"alphaDeg",p.alphaDeg},{"radius",p.radius},
            {"tilt",p.tilt},{"tiltWave",p.tiltWave},{"radialWave",p.radialWave},{"heightWave",p.heightWave}};
        auto& params=j["parameters"];
        if (p.material) {
            const auto& m=*p.material;
            params={{"N",p.N},{"replay",p.replay}};
            auto& material=params["material"];
            material["periods"]={m.periods.x,m.periods.y};
            material["module_uv"]=encode(m.uv);
            material["boundary0"]=encode(m.initial);
            for (auto& row:m.checkpoints) material["checkpoints"].push_back(encode(row));
        }
        if (!p.offsets.empty()) params["offsets"]=encode(p.offsets);
        if (p.cell) params["cell"]=p.cell;
    } else {
        const auto& p = d.spidron;
        j["parameters"] = {{"s",p.s},{"rotation",p.rotation},{"theta",p.theta},{"I",p.I}};
    }
    return j.dump(4)+"\n";
}

inline void loadDesign(const nlohmann::json& j, Design& target) {
    Design d = target;
    auto integer = [](const nlohmann::json& value, int minimum) {
        if (!value.is_number_integer() || value<minimum || value>128)
            throw std::invalid_argument("Invalid count");
        return value.get<int>();
    };
    const auto& p = j.at("parameters");
    auto number = [&](const char* name) {
        const auto& value = p.at(name);
        if (!value.is_number() || !std::isfinite(value.get<double>()))
            throw std::invalid_argument(name);
        return value.get<double>();
    };
    if (j.at("system")=="maxwell") {
        d.system = 1;
        const int n=integer(p.at("N"),3);
        if (p.contains("material")) {
            const auto& src=p.at("material");
            auto m=std::make_shared<Material>();
            m->periods=coordinates<2>(src.at("periods"));
            m->uv=points<2>(src.at("module_uv"),6*n);
            m->initial=points<3>(src.at("boundary0"),2*n);
            if (src.contains("checkpoints")) {
                const auto& rows=src.at("checkpoints");
                if (!rows.is_array() || rows.size()>128) throw std::invalid_argument("Invalid checkpoints");
                for (auto& row:rows) m->checkpoints.push_back(points<3>(row,2*n));
            }
            d.maxwell={};
            d.maxwell.N=n;
            d.maxwell.material=m;
            d.maxwell.replay=p.value("replay",true);
        } else d.maxwell = {n,number("alphaDeg"),number("radius"),number("tilt"),
                             number("tiltWave"),number("radialWave"),number("heightWave")};
        if (p.contains("offsets")) d.maxwell.offsets=points<2>(p.at("offsets"),n);
        if (p.contains("cell")) d.maxwell.cell=integer(p.at("cell"),0);
        if (!FlatRing(d.maxwell).regular()) throw std::invalid_argument("Invalid module");
    } else if (j.at("system")=="spidron") {
        d.system = 2;
        d.spidron = {number("s"),number("rotation"),number("theta"),number("I")};
    } else throw std::invalid_argument("Unknown origami system");
    d.steps() = integer(j.at("steps"),1);
    // Keep incomplete solutions editable. Reject out-of-range inputs.
    if (!(d.tube() ? validParameters(d.maxwell) : validParameters(d.spidron)))
        throw std::invalid_argument("Invalid initial conditions");
    ++d.revision;
    target = d;
}
}
