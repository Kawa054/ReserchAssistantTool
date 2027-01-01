#include "BoundaryPattern.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>

using namespace crease;
static void check(const Pattern& m, const boundary::Evolution& result, int n) {
    assert(m.error.empty());
    std::vector<unsigned> map;
    if (!m.nested) {
        for (int j=0; j<=m.copies; ++j) map.push_back(2*(j%n));
        for (int j=0; j<m.copies; ++j) map.push_back(2*j+1);
        for (int t=0; t<6*m.rings; ++t)
            for (int j=0; j<m.copies+t%2; ++j) map.push_back((t+2)*n+j%n);
    } else for (unsigned i=0; i<m.points.size(); ++i) map.push_back(i);
    assert(map.size()==m.points.size());
    std::set<std::pair<unsigned,unsigned>> edges;
    int mountains=0,valleys=0;
    for (const auto& e : m.edges) {
        assert(edges.insert(std::minmax(e.a,e.b)).second);
        const double len=glm::length(m.points[e.a]-m.points[e.b]);
        const double spatial=glm::length(result.vertices.at(map.at(e.a))-result.vertices.at(map.at(e.b)));
        assert(std::abs(len-spatial)<1e-9);
        assert(e.fold!='U');
        if (e.fold=='M') ++mountains;
        if (e.fold=='V') ++valleys;
        if (!m.nested && e.side==Side::M) assert(e.fold=='M');
    }
    assert(mountains && valleys);
    for (auto f : m.faces) for (int i=0;i<3;++i) assert(edges.count(std::minmax(f[i],f[(i+1)%3])));
    std::cout<<m.system<<" "<<m.faces.size()<<" faces, "<<mountains<<" M, "<<valleys<<" V\n";
}
int main() {
    boundary::Design d;
    d.system=1;
    BoundaryPatterns m(d);
    assert(m.completed==3 && m.unit.faces.size()==12 && m.sheet.faces.size()==360);
    auto result=boundary::propagate(d.maxwell,d.rings);
    check(m.unit,result,10); check(m.sheet,result,10);
    auto asym=d;
    assert(moveJoint(asym,2,m.unit.points[2]+Point(0,.01)));
    BoundaryPatterns shifted(asym);
    assert(shifted.completed==3);
    const auto lr=boundary::FlatRing(asym.maxwell).sides(0);
    assert(lr.x>lr.y && std::abs(lr.x-lr.y)>.019);
    check(shifted.sheet,boundary::propagate(asym.maxwell,3),10);
    asym.maxwell.cell=9;
    assert(BoundaryPatterns(asym).unit.points[2].y>12);
    assert(moveJoint(d,6,m.unit.points[6]) && std::abs(d.maxwell.alphaDeg-38)<1e-10);
    d.rings=6;
    BoundaryPatterns stopped(d);
    assert(stopped.completed<6 && stopped.sheet.edges.back().fold=='B');
    assert(std::any_of(stopped.sheet.edges.begin(),stopped.sheet.edges.end(),
                       [](auto e){return e.fold=='U';}));
    d.maxwell.alphaDeg=90;
    assert(BoundaryPatterns(d).unit.svg().empty());
    d.system=2;
    BoundaryPatterns s(d);
    assert(s.completed==6 && s.unit.faces.size()==8 && s.sheet.faces.size()==48);
    result=boundary::propagate(d.spidron,d.layers);
    check(s.unit,result,0); check(s.sheet,result,0);
    // Reflection through the sheet reverses every signed dihedral.
    auto reflected=d;
    reflected.spidron.theta *= -1;
    BoundaryPatterns mirror(reflected);
    assert(mirror.completed==6 && mirror.sheet.points==s.sheet.points);
    for (size_t i=0;i<s.sheet.edges.size();++i) {
        const auto fold=s.sheet.edges[i].fold;
        assert(mirror.sheet.edges[i].fold==(fold=='M' ? 'V' : fold=='V' ? 'M' : fold));
    }
    for (int i=4;i<8;++i) {
        assert(moveJoint(d,i,s.unit.points[i]));
        assert(std::abs(d.spidron.s-.72)<1e-12 && std::abs(d.spidron.rotation-.35)<1e-12);
    }
    assert(!moveJoint(d,4,{.6,.7}));
    d.spidron.s=.95;
    assert(BoundaryPatterns(d).sheet.svg().empty());
    d.spidron.s=.72;
    d.spidron.I=1.1;
    BoundaryPatterns invalidSeed(d);
    assert(invalidSeed.completed==0 && !invalidSeed.sheet.svg().empty());
    for (auto e : invalidSeed.sheet.edges) assert(e.fold=='U' || e.fold=='B');
}
