#include "BoundaryEvolution.h"
#include <array>
#include <cmath>

namespace boundary {
namespace {
using Vec = glm::dvec3;
using Pair = glm::dvec2;
using Quad = std::array<Vec,4>;
constexpr double pi = 3.14159265358979323846;

// The C2 branch of the square-based Spidron. In a unit-side frame each
// inner vertex lies on a circle about an outer edge. Opposite vertices
// share the same circle angle, leaving two side constraints to solve.
struct Circle {
    Vec center, v, w;
};
struct Evaluation {
    Quad q;
    Pair residual;
    glm::dmat2 jac;
};

bool innerRing(const Quad& p, double axial, double radial, double s, Pair& gamma, Quad& q) {
    std::array<Circle,4> circles;
    for (int i=0; i<4; ++i) {
        const Vec edge = p[(i+1)%4]-p[i];
        const Vec transverse = glm::cross(Vec(0,0,1),edge);
        if (!(glm::length(transverse) > 1e-10)) return false;
        const Vec v = glm::normalize(transverse);
        circles[i] = {p[i]+axial*edge,radial*v,radial*glm::cross(edge,v)};
    }
    auto evaluate = [&](Pair angles) {
        Evaluation e;
        Quad derivative;
        for (int i=0; i<4; ++i) {
            const double sn = std::sin(angles[i%2]), cs = std::cos(angles[i%2]);
            const Circle& c = circles[i];
            e.q[i] = c.center+cs*c.v+sn*c.w;
            derivative[i] = -sn*c.v+cs*c.w;
        }
        for (int i=0; i<2; ++i) {
            const Vec diff = e.q[i+1]-e.q[i];
            e.residual[i] = (glm::dot(diff,diff)-s*s)*0.5;
            e.jac[i][i] = -glm::dot(diff,derivative[i]);
            e.jac[1-i][i] = glm::dot(diff,derivative[i+1]);
        }
        return e;
    };
    for (int iteration=0; iteration<40; ++iteration) {
        const auto e = evaluate(gamma);
        const double err = glm::length(e.residual);
        if (!(std::abs(glm::determinant(e.jac)) > 1e-14)) return false;
        if (err < 1e-13*s*s) {
            // Also reject a singular antisymmetric block of the full four-angle Jacobian.
            if (std::abs(e.jac[0][0]*e.jac[1][1]+e.jac[0][1]*e.jac[1][0]) < 1e-14)
                return false;
            q = e.q;
            return true;
        }
        const Pair correction = glm::inverse(e.jac)*e.residual;
        double fraction = 1;
        while (fraction > 1e-6 &&
               glm::length(evaluate(gamma-fraction*correction).residual) >= err)
            fraction *= 0.5;
        if (fraction <= 1e-6) return false;
        gamma -= fraction*correction;
    }
    return false;
}
}

bool nestedSquares(const Spidron& p) {
    return p.s>0 && p.s<1 && p.rotation>0 && p.rotation<pi/2 &&
           p.s*(std::cos(p.rotation)+std::sin(p.rotation)) < 1-2e-8;
}

bool validParameters(const Spidron& p) {
    return nestedSquares(p) && p.I>0 && p.I<1 && std::abs(p.theta)<pi;
}

Evolution propagate(const Spidron& p, int steps) {
    Evolution out;
    const double s = p.s, rot = p.rotation;
    const double axial = (1-s*(std::cos(rot)-std::sin(rot)))*0.5;
    const double radial = (1-s*(std::cos(rot)+std::sin(rot)))*0.5;
    if (steps < 1 || steps > 128 || !validParameters(p)) {
        out.error = "Require nested squares, 0 < I < 1 and |theta| < pi";
        return out;
    }
    // theta = 2 atan2(z1-z0, |P1-P3|/2). The side length is one.
    const double alt = std::sqrt(1-p.I*p.I);
    const double y = alt*std::cos(p.theta*0.5), h = -0.5*alt*std::sin(p.theta*0.5);
    Quad row = {Vec(p.I,0,h),Vec(0,y,-h),Vec(-p.I,0,h),Vec(0,-y,-h)};
    out.vertices.assign(row.begin(),row.end());
    out.frames.push_back({4,0,p.theta,p.I,0,0});
    double side = 1, centerZ = 0;
    Pair gamma(-p.theta,p.theta);
    for (int t=0; t<steps; ++t) {
        Quad q;
        if (side*s < 1e-10) {
            out.error = "Inner side below numerical precision limit";
            break;
        }
        if (!innerRing(row,axial,radial,s,gamma,q)) {
            out.error = "No regular C2 solution from this seed";
            break;
        }
        const double a = glm::length(q[0]-q[2])*0.5, b = glm::length(q[1]-q[3])*0.5;
        if (!(a > 1e-9 && b > 1e-9 && a < s && glm::cross(q[0]-q[2],q[1]-q[3]).z > 0)) {
            out.error = "Degenerate or reversed inner quadrilateral";
            break;
        }
        const double theta = 2*std::atan2(q[1].z-q[0].z,b);
        const unsigned start = unsigned(out.vertices.size())-4;
        for (unsigned i=0; i<4; ++i) {
            const unsigned j = (i+1)%4;
            out.vertices.push_back(side*q[i]+Vec(0,0,centerZ));
            out.indices.insert(out.indices.end(), {start+i,start+j,start+4+i,
                                                   start+j,start+4+j,start+4+i});
        }
        out.frames.push_back({out.vertices.size(),out.indices.size(),theta,a/s,0,0});
        // Normalize the next boundary to avoid losing precision as s^t shrinks.
        const double offset = (q[0].z+q[1].z)*0.5;
        centerZ += side*offset;
        side *= s;
        for (int i=0; i<4; ++i) row[i] = (q[i]-Vec(0,0,offset))/s;
    }
    return out;
}
}
