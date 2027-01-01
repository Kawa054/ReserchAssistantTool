#include "BoundaryEvolution.h"
#include <algorithm>
#include <cmath>

namespace boundary {
namespace {
using Vec = glm::dvec3;
using Point = glm::dvec2;
constexpr double pi = 3.14159265358979323846;
constexpr int destination[] = {2,3,4,5,7,6};

// P has prescribed, independent distances to the ordered triple X,Y,Z.
// XZ is the chord of the cap triangle. Keep the negative intersection branch.
bool intersect(Vec x, Vec y, Vec z, Vec radii, Vec& p) {
    const double d = glm::length(z-x);
    if (!(d>1e-10)) return false;
    const Vec axis = (z-x)/d, v = y-x;
    const double along = glm::dot(v,axis);
    const Vec transverse = v-along*axis;
    const double b = glm::length(transverse);
    if (!(b>1e-10)) return false;
    const Vec ey = transverse/b;
    const auto rr = radii*radii;
    const double u = (rr.x-rr.z+d*d)/(2*d);
    const double w = (rr.x+glm::dot(v,v)-rr.y-2*u*along)/(2*b);
    const double h2 = rr.x-u*u-w*w;
    if (!(h2>1e-14)) return false;
    p = x+u*axis+w*ey-std::sqrt(h2)*glm::cross(axis,ey);
    return true;
}

// For a B update its neighbours are A_j,A_{j+1}. For an A update
// they are B_{j-1},B_j. The flat and spatial front use the same ordering.
struct Site { Point x,y,z,p; };
Site site(const FlatRing& f,int stage,int j) {
    constexpr int active[] = {1,0,2,3,4,5}, fixed[] = {0,2,3,4,5,7};
    const int k = j-stage%2;
    return {f.at(fixed[stage],k), f.at(active[stage],j), f.at(fixed[stage],k+1),
            f.at(destination[stage],j)};
}
double cross(Point a,Point b) { return a.x*b.y-a.y*b.x; }
}

FlatRing::FlatRing(const Maxwell& p) : n(p.N) {
    if (n<3 || n>128) return;
    if (p.material) {
        periods=p.material->periods;
        uv=p.material->uv;
    } else {
        const double w=std::sqrt(.5), angle=p.alphaDeg*pi/180;
        const double b=std::sqrt(2.)*std::sin(angle)/(std::cos(angle)+std::sin(angle));
        periods={2*(w+b),2*w*n};
        for (Point base : {Point(0,0),Point(w-b,w),Point(w,w),Point(2*w,0),Point(w+b,w),Point(2*w+b,0)})
            for (int j=0;j<n;++j) uv.push_back(base+Point(0,2*w*j));
    }
    if (int(uv.size())==6*n && int(p.offsets.size())==n)
        for (int j=0;j<n;++j) uv[n+j]+=p.offsets[j];
}

Point FlatRing::at(int group,int cell) const {
    const int j=(cell%n+n)%n;
    return uv[(group%6)*n+j]+Point((group/6)*periods.x,((cell-j)/n)*periods.y);
}
Point FlatRing::sides(int j) const {
    const auto b=at(1,j);
    return {glm::length(b-at(0,j)),glm::length(b-at(0,j+1))};
}
bool FlatRing::regular() const {
    if (n<3 || n>128 || int(uv.size())!=6*n || !(periods.x>0 && periods.y>0)) return false;
    for (int s=0;s<6;++s) for (int j=0;j<n;++j) {
        auto [x,y,z,p]=site(*this,s,j);
        if (!(cross(y-x,p-x)<-1e-10 && cross(z-y,p-y)<-1e-10)) return false;
    }
    return true;
}

bool Maxwell::shiftB(Point delta) {
    auto trial=*this;
    trial.offsets.resize(N,Point(0));
    trial.offsets[cell]+=delta;
    if (!FlatRing(trial).regular()) return false;
    offsets=std::move(trial.offsets);
    if (std::all_of(offsets.begin(),offsets.end(),[](Point v){return glm::length(v)<1e-13;}))
        offsets.clear();
    return true;
}

bool validParameters(const Maxwell& p) {
    if (p.N<3 || p.N>128 || p.cell<0 || p.cell>=p.N ||
        (!p.offsets.empty() && int(p.offsets.size())!=p.N)) return false;
    if (p.material) {
        if (int(p.material->initial.size())!=2*p.N || int(p.material->uv.size())!=6*p.N ||
            p.material->checkpoints.size()>128) return false;
        for (const auto& row:p.material->checkpoints) if (int(row.size())!=2*p.N) return false;
        return true;
    }
    return p.alphaDeg>0 && p.alphaDeg<90 && p.radius>0 && p.radius<=100 &&
           std::abs(p.radialWave)<1 && std::abs(p.heightWave)<=10 &&
           std::abs(p.tilt)<=pi && std::abs(p.tiltWave)<=pi;
}

Evolution propagate(const Maxwell& p,int steps) {
    Evolution out;
    const int n=p.N;
    if (steps<1 || steps>128 || !validParameters(p)) {
        out.error="Invalid Maxwell parameters";
        return out;
    }
    FlatRing flat(p);
    if (!flat.regular()) { out.error="Degenerate or reversed flat triangle"; return out; }
    std::vector<Vec> metric;
    for (int s=0;s<6;++s) for (int j=0;j<n;++j) {
        auto [x,y,z,w]=site(flat,s,j);
        metric.emplace_back(glm::length(w-x),glm::length(w-y),glm::length(w-z));
    }
    auto A=[&](int j) {
        if (p.material) return p.material->initial[2*(j%n)];
        const double t=2*pi*(j%n)/n;
        const double r=p.radius*(1+p.radialWave*std::cos(2*t+.34));
        return Vec(r*std::cos(t),r*std::sin(t),p.heightWave*std::sin(2*t+.55));
    };
    auto& v=out.vertices;
    std::vector<unsigned> row(2*n);
    for (int j=0;j<n;++j) {
        const Vec x=A(j), z=A(j+1);
        const auto lr=flat.sides(j);
        const double d=glm::length(z-x);
        if (!(std::abs(lr.x-lr.y)+1e-10<d && d<lr.x+lr.y-1e-10)) {
            v.clear();
            out.error=p.offsets.empty() && !p.material ? "Initial chord requires 0 < d < a" :
                "Require |L-R| < chord < L+R (cell "+std::to_string(j)+")";
            return out;
        }
        const Vec axis=(z-x)/d;
        const double u=(lr.x*lr.x-lr.y*lr.y+d*d)/(2*d);
        const Vec center=x+u*axis;
        Vec normal;
        if (p.material) {
            const Vec b=p.material->initial[2*j+1]-x;
            normal=b-glm::dot(b,axis)*axis;
            if (!(glm::length(normal)>1e-10)) {
                v.clear(); out.error="Degenerate initial boundary"; return out;
            }
            normal=glm::normalize(normal);
        } else {
            const Vec radial=glm::normalize(glm::cross(axis,Vec(0,0,1)));
            const double angle=p.tilt+p.tiltWave*std::cos(4*pi*j/n+.4);
            normal=std::cos(angle)*radial+std::sin(angle)*glm::cross(radial,axis);
        }
        const Vec b=center+std::sqrt(lr.x*lr.x-u*u)*normal;
        if (p.material && p.offsets.empty() && glm::length(b-p.material->initial[2*j+1])>1e-8) {
            v.clear(); out.error="Initial boundary does not match module"; return out;
        }
        row[2*j]=2*j; row[2*j+1]=2*j+1;
        v.push_back(x);
        v.push_back(p.material && p.offsets.empty() ? p.material->initial[2*j+1] : b);
    }
    auto record=[&]() {
        double sum=0,lo=1e300,hi=0;
        for (int j=0;j<n;++j) {
            const double d=glm::length(v[row[2*j]]-v[row[2*((j+1)%n)]])*.5;
            sum+=d; lo=std::min(lo,d); hi=std::max(hi,d);
        }
        out.frames.push_back({v.size(),out.indices.size(),double(out.frames.size()),sum/n,lo,hi});
    };
    auto fail=[&](std::string reason) {
        v.resize(out.frames.back().vertices);
        out.indices.resize(out.frames.back().indices);
        out.error=std::move(reason);
    };
    record();
    for (int t=0;t<steps;++t) {
        for (int s=0;s<6;++s) for (int i=(s+1)%2;i<2*n;i+=2) {
            const unsigned x=row[(i+2*n-1)%(2*n)],y=row[i],z=row[(i+1)%(2*n)];
            Vec w;
            if (!intersect(v[x],v[y],v[z],metric[s*n+i/2],w)) {
                fail("No regular sphere intersection (stage "+std::to_string(s+1)+", cell "+std::to_string(i/2)+")");
                return out;
            }
            row[i]=unsigned(v.size());
            v.push_back(w);
            out.indices.insert(out.indices.end(),{x,y,row[i],y,z,row[i]});
        }
        if (p.anchored() && t<int(p.material->checkpoints.size())) {
            const auto& target=p.material->checkpoints[t];
            double gap=0;
            for (int i=0;i<2*n;++i) {
                const double residual=glm::length(v[row[i]]-target[i]);
                if (!(residual<=1e-7)) { fail("Checkpoint mismatch, ring "+std::to_string(t+1)); return out; }
                out.maxReplayError=std::max(out.maxReplayError,residual);
                gap=std::max(gap,glm::length(target[i]-v[i]));
            }
            for (int i=0;i<2*n;++i) v[row[i]]=target[i];
            if (t+1==steps && gap<1e-10) {
                // Only identify the two rims after testing their unwelded gap.
                const auto cut=v.size()-2*n;
                for (auto& index:out.indices) if (index>=cut) {
                    const unsigned j=index-unsigned(cut);
                    index=2*(j%n)+(j<unsigned(n) ? 1 : 0);
                }
                v.resize(cut);
                for (int i=0;i<2*n;++i) row[i]=i;
                out.closed=true;
            }
        }
        record();
    }
    return out;
}
}
