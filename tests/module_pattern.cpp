#include "ModulePattern.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <map>

OrigamiData sample() {
    OrigamiData d;
    d.n=3; d.N=12; d.s=1;
    d.l_L=d.l_R={1,1,.712417};
    d.l_M={.620284,std::sqrt(2.),.620284};
    d.k={0,0,0};
    d.sigma={"M","V","M"};
    return d;
}
void verify(const crease::Pattern& m, const OrigamiData& data) {
    assert(m.error.empty() && !m.reference);
    std::set<std::pair<unsigned,unsigned>> seen;
    std::map<std::pair<unsigned,unsigned>,unsigned> incident;
    assert(m.faces.size() == 2*m.copies*m.rings*data.n);
    for (const auto& f:m.faces)
        for (int i=0;i<3;++i) ++incident[std::minmax(f[i],f[(i+1)%3])];
    for (const auto& e : m.edges) {
        assert(e.a<m.points.size() && e.b<m.points.size());
        assert(seen.insert(std::minmax(e.a,e.b)).second);
        assert(incident[std::minmax(e.a,e.b)] == (e.seam || e.fold=='B' ? 1 : 2));
        const double expected = (e.side==crease::Side::M ? data.l_M : e.side==crease::Side::L ? data.l_L : data.l_R)[e.step];
        assert(std::abs(glm::length(m.points[e.a]-m.points[e.b])-expected) < 1e-5);
    }
    assert(incident.size()==seen.size());
}
int main() {
    auto d=sample();
    auto init=crease::Module::fromLengths(d);
    assert(!init.reference());
    verify(init.build(d,12,3),d);
    const auto svg=init.build(d,1,1).svg();
    assert(svg.find("stroke-dasharray") != std::string::npos);
    assert(svg.find("data-layout=\"periodic\"") != std::string::npos);
    assert(svg.find("<text")==std::string::npos);
    auto rescaled=d;
    rescaled.s=1.05;
    assert(init.build(rescaled,2,2).reference);
    for (int mask=0;mask<8;++mask) {
        auto x=sample();
        for (int i=0;i<3;++i) x.k[i]=(mask>>i)&1;
        auto mod=crease::Module::fromLengths(x);
        const auto unit=mod.build(x,1,1);
        assert(unit.error.empty());
        // The first g changes which edge of the next zigzag is L or R.
        for (const auto& edge:unit.edges) {
            if (edge.step!=1 || edge.side==crease::Side::M) continue;
            const bool upper=unit.points[edge.a].y+unit.points[edge.b].y<mod.pitch;
            assert((edge.side==crease::Side::R)==(upper==bool(x.k[0])));
        }
        assert(unit.points.size()==size_t(6+std::count(mod.replaceB.begin(),mod.replaceB.end(),false)));
        if (mask==7) { assert(unit.reference && !mod.periodic); continue; }
        for (int j=0;j<5;++j) {
            auto trial=mod;
            assert(trial.move(j,{.015,.018}));
            trial.measure(x);
            verify(trial.build(x,4,3),x);
            auto restored=crease::Module::fromLengths(x);
            verify(restored.build(x,4,3),x);
        }
    }
    assert(!init.move(1,{100,200}));
    assert(!init.build(d,512,128).error.empty());
    d.l_M[0] = 3; // arbitrary spatial data can be incompatible with the flat module
    auto schematic=crease::Module::fromLengths(d).build(d,12,2);
    assert(schematic.reference && schematic.svg().find("schematic")!=std::string::npos);
    std::cout<<"Module connectivity, seam lengths and drag round trips passed.\n";
}
