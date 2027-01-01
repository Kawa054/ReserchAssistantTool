#include "ModulePattern.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <locale>

namespace crease {
namespace {
double cross(Point a, Point b) { return a.x*b.y-a.y*b.x; }
double length(Point a) { return std::hypot(a.x,a.y); }
Point outVector(Point moving, Point fixed, bool movingB, double pitch) {
    return moving-fixed+Point(0,movingB ? 0 : pitch);
}
char fold(const OrigamiData& data, int i, Side side) {
    const auto& values = side == Side::M ? data.sigma : side == Side::L ? data.foldL : data.foldR;
    return i < int(values.size()) && !values[i].empty() ? values[i][0] : 'U';
}
}

Module Module::fromLengths(const OrigamiData& data) {
    Module mod;
    int n = data.n;
    if (n < 1) return mod;
    mod.p.resize(n+2);
    mod.replaceB.resize(n);
    bool rowB = true;
    int first = -1;
    double sum = 0;
    std::vector<Point> q(n);
    bool regular = true;
    for (int i=0; i<n; ++i) {
        mod.replaceB[i] = rowB;
        if (!data.k[i]) {
            if (first < 0) first = (i+1)%n;
            rowB = !rowB;
        }
        int prev = (i+n-1)%n;
        double l = data.l_L[prev], r = data.l_R[prev], m = data.l_M[i];
        if (data.k[prev]) std::swap(l,r);
        // Unfold the two triangles on opposite sides of U2-P.
        double a = (l*l + m*m - data.l_R[i]*data.l_R[i])/(2*m);
        double b = (r*r + m*m - data.l_L[i]*data.l_L[i])/(2*m);
        if (!(l > std::abs(a) && r > std::abs(b))) { regular = false; continue; }
        Point u1(a,-std::sqrt(l*l-a*a)), u3(b,std::sqrt(r*r-b*b));
        double h = length(u3-u1);
        Point down = (u3-u1)/h, normal(down.y,-down.x), v = Point(m,0)-u1;
        q[i] = {glm::dot(v,normal),glm::dot(v,down)/h};
        sum += h;
    }
    mod.lastG = data.k.back() != 0;
    mod.periodic = first >= 0;
    mod.pitch = regular ? sum/n : 2*data.l_L.front();
    auto place = [&]() {
        const Point T(0,mod.pitch);
        Point a(0), b(q.back().x,q.back().y*mod.pitch);
        if (!data.k.back()) b = T-b;
        if (!mod.periodic) b = Point(0,mod.pitch/2);
        mod.p[0] = a;
        mod.p[1] = b;
        for (int i=0; i<n; ++i) {
            Point rel(q[i].x,q[i].y*mod.pitch);
            if (mod.replaceB[i]) b = a+rel;
            else a = b+rel-T;
            mod.p[i+2] = mod.replaceB[i] ? b : a;
        }
    };
    if (regular) place();
    if (!regular || !mod.periodic || !mod.valid()) {
        // A general 3D input need not have a translational development.
        // Keep connectivity and make a separate schematic, never rewrite data here.
        double advance = 0;
        for (int j=0; j<n; ++j) {
            const int i = ((first < 0 ? 0 : first)+j)%n;
            if (mod.periodic && !data.k[(i+n-1)%n]) advance = data.l_M[i]/2;
            else advance += data.l_M[i];
            q[i] = {advance,0.5};
        }
        place();
    }
    OrigamiData measured = data;
    mod.measure(measured);
    for (int i=0; i<n; ++i) {
        mod.error = std::max({mod.error,std::abs(measured.l_L[i]/data.l_L[i]-1),
                              std::abs(measured.l_M[i]/data.l_M[i]-1),
                              std::abs(measured.l_R[i]/data.l_R[i]-1)});
    }
    return mod;
}

bool Module::valid() const {
    Point a = p[0], b = p[1], T(0,pitch);
    if (!(pitch > 0 && b.y > a.y && b.y < a.y+pitch)) return false;
    for (size_t i=0; i<replaceB.size(); ++i) {
        Point& old = replaceB[i] ? b : a;
        Point top = replaceB[i] ? a : b-T;
        Point dir = p[i+2]-old;
        const double tol = 1e-9*pitch*pitch;
        if (!(cross(dir,top-old) < -tol && cross(dir,top+T-old) > tol)) return false;
        old = p[i+2];
        if (!(b.y > a.y && b.y < a.y+pitch)) return false;
    }
    return true;
}

bool Module::move(int index, Point delta) {
    if (index < 0 || index >= int(p.size())) return false;
    auto original = p;
    p[index] += delta;
    if (periodic) {
        // Closure: B_end - A_end = ±(B_start - A_start), plus one pitch
        // for an odd number of shifts. Move a corresponding endpoint as well.
        int a = 0, b = 1;
        for (int i=0; i<int(replaceB.size()); ++i)
            (replaceB[i] ? b : a) = i+2;
        std::vector<int> coeff(p.size());
        const int sign = replaceB.back() == lastG ? 1 : -1;
        ++coeff[b]; --coeff[a]; coeff[0] += sign; coeff[1] -= sign;
        if (coeff[index]) {
            for (int j : {b,a,1,0}) {
                if (j != index && coeff[j]) {
                    p[j] -= delta*(double(coeff[index])/coeff[j]);
                    break;
                }
            }
        }
    }
    if (!valid()) { p = std::move(original); return false; }
    error = 0;
    return true;
}

void Module::resizePitch(double height) {
    for (auto& v : p) v.y *= height/pitch;
    pitch = height;
    error = 0;
}

void Module::measure(OrigamiData& data) const {
    Point a = p[0], b = p[1];
    for (int i=0; i<data.n; ++i) {
        const bool rowB = replaceB[i];
        Point& old = rowB ? b : a;
        Point rel = outVector(p[i+2],rowB ? a : b,rowB,pitch);
        data.l_M[i] = length(p[i+2]-old);
        data.l_R[i] = length(rel);
        data.l_L[i] = length(rel-Point(0,pitch));
        old = p[i+2];
    }
}

Pattern Module::build(const OrigamiData& data, int copies, int rings) const {
    Pattern mesh;
    mesh.copies = copies;
    mesh.rings = rings;
    mesh.reference = reference() || (rings > 1 && std::abs(data.s-1) > 1e-12);
    if (copies < 1 || rings < 1 || data.n < 1 || 1.0*copies*rings*data.n > 30000) {
        mesh.error = "N x rings x n <= 30000";
        return mesh;
    }
    if (!valid()) { mesh.error = "Invalid geometry"; return mesh; }
    auto add = [&](Point v) {
        unsigned id = unsigned(mesh.points.size());
        mesh.points.push_back(v);
        mesh.lo = id ? glm::min(v,mesh.lo) : v;
        mesh.hi = id ? glm::max(v,mesh.hi) : v;
        return id;
    };
    auto edge = [&](unsigned u, unsigned v, int i, Side side, bool boundary, bool seam=false) {
        mesh.edges.push_back({u,v,i,side,boundary ? 'B' : fold(data,i,side),seam});
    };
    std::vector<unsigned> A(copies+1), B(copies);
    Point a = p[0], b = p[1];
    auto row = [&](std::vector<unsigned>& ids, Point top) {
        for (int j=0; j<int(ids.size()); ++j) ids[j] = add(top+Point(0,j*pitch));
    };
    row(A,a); row(B,b);
    auto zigzag = [&](int step, bool newB, bool end) {
        for (int j=0; j<copies; ++j) {
            edge(A[j],B[j],step,newB ? Side::R : Side::L,end);
            edge(B[j],A[j+1],step,newB ? Side::L : Side::R,end);
        }
    };
    zigzag(data.n-1,lastG,true);
    bool rowB = true;
    for (int r=0; r<rings; ++r) {
        Point localA = p[0], localB = p[1];
        for (int i=0; i<data.n; ++i) {
            Point& source = replaceB[i] ? localB : localA;
            Point& active = rowB ? b : a;
            active += p[i+2]-source;
            source = p[i+2];
            auto& ids = rowB ? B : A;
            for (int j=0; j<int(ids.size()); ++j) {
                const unsigned next = add(active+Point(0,j*pitch));
                edge(ids[j],next,i,Side::M,false,!rowB && (j==0 || j==copies));
                if (rowB) {
                    mesh.faces.push_back({ids[j],next,A[j]});
                    mesh.faces.push_back({ids[j],next,A[j+1]});
                } else {
                    if (j>0) mesh.faces.push_back({ids[j],next,B[j-1]});
                    if (j<copies) mesh.faces.push_back({ids[j],next,B[j]});
                }
                ids[j] = next;
            }
            zigzag(i,rowB,i==data.n-1 && r==rings-1);
            if (!data.k[i]) rowB = !rowB;
        }
    }
    return mesh;
}

std::string Pattern::svg() const {
    if (!error.empty() || points.empty()) return {};
    double span = std::max(hi.x-lo.x,hi.y-lo.y);
    const double pad = 0.024*span;
    const double width = std::min(span/360., (hi.y-lo.y)/(copies*110.));
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(14)
        << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"" << lo.x-pad << " " << lo.y-pad
        << " " << hi.x-lo.x+2*pad << " " << hi.y-lo.y+2*pad
        << "\" data-modules=\"" << copies << "\" data-rings=\"" << rings
        << "\" data-system=\"" << system << "\" data-layout=\""
        << (reference ? "schematic" : nested ? "nested" : "periodic") << "\">\n"
        << "<title>ODSAT " << (reference ? "connectivity schematic (not to scale)" : "crease pattern")
        << "</title>\n<desc>M mountain, V valley, U unassigned, B boundary. Step indices start at zero.</desc>\n";
    for (char type : std::string("BUMV")) {
        const char* color = type=='M' ? "#d72e40" : type=='V' ? "#176ad4" : type=='B' ? "#151b28" : "#85909e";
        out << "<g id=\"" << type << "\" stroke=\"" << color << "\" stroke-width=\"" << width
            << "\" fill=\"none\"";
        if (type=='V') out << " stroke-dasharray=\"" << width*5 << " " << width*3 << "\"";
        out << ">\n";
        for (const Edge& e : edges) if (e.fold==type) {
            const auto u = points[e.a], v = points[e.b];
            const char role = e.side==Side::L ? 'L' : e.side==Side::M ? 'M' : 'R';
            out << "<line data-step=\"" << e.step << "\" data-role=\"";
            if (e.label) out << e.label;
            else out << role;
            out << "\"";
            if (e.seam) out << " data-seam=\"true\"";
            out << " x1=\"" << u.x << "\" y1=\"" << u.y << "\" x2=\"" << v.x << "\" y2=\"" << v.y << "\"/>\n";
        }
        out << "</g>\n";
    }
    out << "</svg>\n";
    return out.str();
}
}
