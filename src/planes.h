// Things cut out of a plane and mouldings drawn along a line, for stone that is more than boxes: pointed windows,
// balustrades, cornices that run round every pilaster.
#pragma once
#include "mesh.h"
#include "poly.h"

namespace vv {

// A plane and the direction that leaves it: the plan of a building with heights above it, or the face of a wall with
// distances before it. Unit vectors, x cross y = t.
struct Plane {
    vec3 o, x, y, t;
    vec3 P(vec2 p, float h) const { return o + x * p.x + y * p.y + t * h; }
    vec3 D(vec2 p, float h = 0) const { return x * p.x + y * p.y + t * h; }
};

// A sheet cut along an outline, with openings, from t0 to t1. It faces the way t points; with `both` it has a back as
// well, with `rim` its outer edge is closed. The edges of the openings always are.
void plate(Mesh& m, const Plane& q, Ring outline, std::vector<Ring> holes, float t0, float t1, Mat mt, Color c,
           float scale = 1, bool both = false, bool rim = true);

// A profile drawn along a line. The body it belongs to lies on the left of the line; x of the profile counts to the
// right of it, y away from the plane.
void sweep(Mesh& m, const Plane& q, const Ring& line, bool closed, const std::vector<vec2>& profile, Mat mt, Color c,
           float scale = 1);

// Dressed stone laid in courses on a plane: every block has a tone of its own, thin joints lie between them. Heights
// count from y = 0, so that courses meet round the corners.
void stones(Mesh& m, const Plane& q, const Ring& outline, const std::vector<Ring>& holes, float t, Color c,
            float course = .47f, float block = .86f, bool joints = true);

// An opening with a pointed head: two curves about centres on the line where they begin.
struct Arch {
    float c, half, foot, spring, radius;
    Arch(float middle, float halfWide, float z0, float z1, float top)
        : c(middle),
          half(halfWide),
          foot(z0),
          spring(z1),
          radius((halfWide * halfWide + (top - z1) * (top - z1)) / (2 * halfWide)) {}
    float apex() const { return spring + std::sqrt(std::max(0.f, half * (2 * radius - half))); }
    Arch grown(float w, float down) const {  // wider by w about the same centres
        Arch a = *this;
        a.half += w, a.radius += w, a.foot -= down;
        return a;
    }
    Arch grown(float w) const { return grown(w, w); }
    Ring ring(int n = 7) const;  // counter-clockwise from its lower left corner
    Ring over(int n = 7) const;  // from there up, over the top and down again: the opening is on the right
};
inline Ring backwards(Ring r) {
    std::reverse(r.begin(), r.end());
    return r;
}
Ring circle(vec2 c, float r, int n = 28);
Ring rounded(vec2 c, float r);             // a lozenge with round sides
Ring foiled(vec2 c, float r, int leaves);  // a flower of round leaves
Ring rect(float x0, float x1, float y0, float y1);

}  // namespace vv
