#include "BoundaryPattern.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace crease {
namespace {
constexpr double pi = 3.14159265358979323846;
const double w = std::sqrt(.5);

// Use the oriented faces of the actual solution, including both sides
// of a periodic seam. Open cuts, flat hinges and unsolved cells are distinct.
class Folds {
    struct Hinge { unsigned opposite = 0; char fold = 'U'; };
    std::unordered_map<uint64_t,Hinge> hinges;
    static uint64_t key(unsigned a, unsigned b) {
        return (uint64_t(std::min(a,b))<<32) | std::max(a,b);
    }
public:
    explicit Folds(const boundary::Evolution& e) {
        const auto& v = e.vertices;
        const auto& tri = e.indices;
        for (size_t t=0; t<tri.size(); t+=3) for (int j=0; j<3; ++j) {
            unsigned a=tri[t+j], b=tri[t+(j+1)%3], c=tri[t+(j+2)%3];
            auto item = hinges.emplace(key(a,b),Hinge{c});
            if (item.second) continue;
            auto& hinge = item.first->second;
            const auto axis = v[b]-v[a];
            const auto n = glm::cross(axis,v[c]-v[a]);
            const auto u = v[hinge.opposite]-v[a];
            const double sign = glm::dot(n,u);
            const double eps = 1e-8*glm::length(n)*glm::length(u);
            if (std::abs(sign)>eps) hinge.fold = sign < 0 ? 'M' : 'V';
        }
    }
    char operator()(unsigned a, unsigned b) const {
        auto it = hinges.find(key(a,b));
        return it==hinges.end() ? 'U' : it->second.fold;
    }
};

Pattern tube(const boundary::Maxwell& p, const Folds& folds, int copies, int rings, bool closed) {
    // Use the common six-stage connectivity. The real material coordinates
    // and spatial indices below can differ at every circumferential cell.
    boundary::FlatRing flat(p);
    const double period=flat.periods.x;
    Module cell;
    cell.pitch=2;
    cell.p={{0,0},{0,1},{1,1},{2,0},{2,1},{3,0},{4,1},{4,0}};
    cell.replaceB={true,false,true,false,true,false};
    OrigamiData data;
    data.n=6;
    data.k.assign(6,0);
    auto mesh=cell.build(data,copies,rings);
    mesh.system="maxwell";
    if (!mesh.error.empty()) return mesh;
    std::vector<unsigned> ids;
    const int start=copies==1 ? p.cell : 0;
    auto add=[&](int group,int j,int t,int stage) {
        j+=start;
        const auto pos=flat.at(group,j)+Point(period*t,0);
        mesh.points[ids.size()]=pos;
        mesh.lo=ids.empty() ? pos : glm::min(mesh.lo,pos);
        mesh.hi=ids.empty() ? pos : glm::max(mesh.hi,pos);
        const bool seam=closed && t==rings-1 && stage>=4;
        if (stage<0 || seam) ids.push_back(2*(j%p.N)+(group%2));
        else ids.push_back((2+6*t+stage)*p.N+j%p.N);
    };
    for (int j=0;j<=copies;++j) add(0,j,0,-1);
    for (int j=0;j<copies;++j) add(1,j,0,-1);
    constexpr int groups[]={2,3,4,5,7,6};
    for (int t=0;t<rings;++t) for (int s=0;s<6;++s)
        for (int j=0;j<copies+s%2;++j) add(groups[s],j,t,s);
    for (auto& e:mesh.edges) {
        if (e.fold!='B' || closed) e.fold=folds(ids[e.a],ids[e.b]);
        if (p.material || !p.offsets.empty()) {
            if (e.step==5 && e.side!=Side::M) e.label=e.side==Side::L ? "ℓL" : "ℓR";
        } else if (e.side==Side::M) e.label=e.step%3==1 ? "√2" : "b";
        else e.label=e.step%3==2 ? "a" : "1";
    }
    return mesh;
}

Pattern squares(const boundary::Spidron& p, const Folds& folds, int layers) {
    Pattern mesh;
    mesh.nested = true;
    mesh.system = "spidron";
    mesh.lo = Point(-.5);
    mesh.hi = Point(.5);
    mesh.copies = 1;
    mesh.rings = layers;
    for (int k=0; k<=layers; ++k) {
        const double side=std::pow(p.s,k);
        if (side<1e-10) {
            mesh.error = "Inner side below numerical precision limit";
            return mesh;
        }
        for (int i=0; i<4; ++i) {
            const double angle = pi/4 + i*pi/2 + k*p.rotation;
            mesh.points.emplace_back(w*side*std::cos(angle),-w*side*std::sin(angle));
        }
    }
    for (int k=0; k<layers; ++k) for (unsigned i=0; i<4; ++i) {
        const unsigned a = 4*k+i, b=4*k+(i+1)%4;
        mesh.faces.push_back({a,b,a+4});
        mesh.faces.push_back({b,b+4,a+4});
        if (k==0) mesh.edges.push_back({a,b,k,Side::M,'B',false,"1"});
        mesh.edges.push_back({a,a+4,k,Side::L,folds(a,a+4),false,"r1"});
        mesh.edges.push_back({b,a+4,k,Side::R,folds(b,a+4),false,"r2"});
        mesh.edges.push_back({a+4,b+4,k,Side::M,k==layers-1 ? 'B' : folds(a+4,b+4),false,"s"});
    }
    return mesh;
}
}

BoundaryPatterns::BoundaryPatterns(const boundary::Design& d) {
    auto result = d.tube() ? boundary::propagate(d.maxwell,d.rings) : boundary::propagate(d.spidron,d.layers);
    completed = result.completed();
    error = result.error;
    const Folds folds(result);
    if (d.tube()) {
        if (!(d.maxwell.alphaDeg>0 && d.maxwell.alphaDeg<90 && d.maxwell.N>=3 && d.maxwell.N<=128)) {
            unit.error = sheet.error = "0 < alpha < 90, 3 <= N <= 128";
            return;
        }
        if (!boundary::FlatRing(d.maxwell).regular()) {
            unit.error=sheet.error="Degenerate or reversed flat triangle";
            return;
        }
        unit = tube(d.maxwell,folds,1,1,false);
        sheet = tube(d.maxwell,folds,d.maxwell.N,d.rings,result.closed);
    } else {
        const auto& p = d.spidron;
        if (!boundary::nestedSquares(p) || d.layers<1 || d.layers>128) {
            unit.error = sheet.error = "0 < s, 0 < rot < pi/2, s (cos rot + sin rot) < 1";
            return;
        }
        unit = squares(p,folds,1);
        sheet = squares(p,folds,d.layers);
    }
}

bool moveJoint(boundary::Design& d, int point, Point target) {
    if (d.tube()) {
        auto& p=d.maxwell;
        if (point==2) {
            const auto base=boundary::FlatRing(p).at(1,p.cell);
            return p.shiftB(target-base);
        }
        if (p.material) return false;
        // E has abscissa w+b. Recover alpha without altering the 3D seed.
        const double b = target.x-w;
        if (!(b>1e-6 && b<2*w-1e-6)) return false;
        auto trial=p;
        trial.alphaDeg=std::atan2(b,2*w-b)*180/pi;
        if (!boundary::FlatRing(trial).regular()) return false;
        p.alphaDeg=trial.alphaDeg;
    } else {
        const double s = glm::length(target)/w;
        double rot = std::remainder(std::atan2(-target.y,target.x)-pi/4-(point-4)*pi/2,2*pi);
        if (s<=1e-6 || !boundary::nestedSquares({s,rot})) return false;
        d.spidron.s = s;
        d.spidron.rotation = rot;
    }
    return true;
}
}
