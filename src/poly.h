// 2D polygon toolbox in map space, on top of Clipper2 (boolean ops, offsets) and earcut (triangulation).
#pragma once
#include "core.h"
#include "clipper2/clipper.h"

namespace vv {

using Ring = std::vector<vec2>;      // no repeated end point
using Paths = Clipper2Lib::Paths64;  // integer millimetres
struct Poly {
    Ring outer;
    std::vector<Ring> holes;
};  // outer CCW, holes CW
using Polys = std::vector<Poly>;

float signedArea(const Ring& r);
inline float areaOf(const Ring& r) { return std::fabs(signedArea(r)); }
void makeCCW(Ring& r);
bool inside(const Ring& r, vec2 p);
bool inside(const Poly& r, vec2 p);
vec2 centroid(const Ring& r);
float distToSegment(vec2 p, vec2 a, vec2 b, float* t = nullptr);
float distToRing(const Ring& r, vec2 p);
Ring simplify(const Ring& r, float tol);  // drops duplicate and nearly collinear points
void bounds(const Ring& r, vec2& lo, vec2& hi);

struct OBB {
    vec2 c, u, v;
    float hu = 0, hv = 0;
};  // u = long axis, half sizes hu >= hv
OBB orientedBox(const Ring& r);
Ring rectRing(vec2 c, vec2 u, float hu, float hv);  // CCW rectangle

Clipper2Lib::Path64 toPath(const Ring& r);
Paths toPaths(const Poly& p);
Paths toPaths(const Polys& p);
Polys toPolys(const Paths& p);  // union, then outer/hole hierarchy
Paths unite(const Paths& a, const Paths& b = {});
Paths merge(const Paths& a, const Paths& b);  // the same for two that are tidy already
Paths subtract(const Paths& a, const Paths& b);
Paths intersect(const Paths& a, const Paths& b);
Paths inflate(const Paths& a, float metres, bool miter = false);
Paths thin(const Paths& a, float tol);  // removes vertices that move an edge by less than tol
Paths ribbon(const std::vector<Ring>& lines, float halfWidth, bool roundEnds = true);
Paths clipRect(const Paths& a, vec2 lo, vec2 hi);
Paths circlePath(double radius, int segments = 1440);

// For many small questions about a large set of areas: gives the part of it round one place, and keeps the pieces.
class Nearby {
public:
    explicit Nearby(const Paths& all) : whole(all) {}
    const Paths& at(vec2 p);  // everything within 8 m of p, and some more

private:
    const Paths& whole;
    std::map<std::pair<int, int>, Paths> large, small;
};

// The same as a grid of squares of 20 cm: a quick answer to whether a point lies in one of the areas.
class Mask {
public:
    void add(const Polys& p);
    bool at(vec2 p) const;

private:
    static constexpr float CELL = .2f;
    static constexpr int N = 320, SIDE = 88;  // squares of 64 m, as far as 2.8 km from the middle
    std::vector<std::vector<uint64_t>> bits;
};

void triangulate(const Poly& p, Ring& verts, std::vector<uint32_t>& idx);

// Squares up an outline traced from aerial images: edges that run nearly along or across the main direction are made
// exactly so. Gives the outline back unchanged where that would alter its shape.
Ring squareUp(const Ring& r);

}  // namespace vv
