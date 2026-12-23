#include "poly.h"
#include "earcut.hpp"

namespace mapbox {
namespace util {
template <>
struct nth<0, vv::vec2> {
    static float get(const vv::vec2& p) { return p.x; }
};
template <>
struct nth<1, vv::vec2> {
    static float get(const vv::vec2& p) { return p.y; }
};
}  // namespace util
}  // namespace mapbox

namespace vv {
using namespace Clipper2Lib;
static constexpr double MM = 1000.0;

float signedArea(const Ring& r) {
    double a = 0;
    for (size_t i = 0, n = r.size(); i < n; i++) {
        vec2 p = r[i] - r[0], q = r[(i + 1) % n] - r[0];
        a += double(p.x) * q.y - double(q.x) * p.y;
    }
    return float(a / 2);
}
void makeCCW(Ring& r) {
    if (signedArea(r) < 0) std::reverse(r.begin(), r.end());
}
bool inside(const Ring& r, vec2 p) {
    bool in = false;
    for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
        if ((r[i].y > p.y) != (r[j].y > p.y) && p.x < (r[j].x - r[i].x) * (p.y - r[i].y) / (r[j].y - r[i].y) + r[i].x)
            in = !in;
    return in;
}
bool inside(const Poly& r, vec2 p) {
    if (!inside(r.outer, p)) return false;
    for (auto& h : r.holes)
        if (inside(h, p)) return false;
    return true;
}
vec2 centroid(const Ring& r) {
    double A = 0, X = 0, Y = 0;
    vec2 o = r[0];
    for (size_t i = 0, n = r.size(); i < n; i++) {
        vec2 p = r[i] - o, q = r[(i + 1) % n] - o;
        double c = double(p.x) * q.y - double(q.x) * p.y;
        A += c;
        X += (p.x + q.x) * c;
        Y += (p.y + q.y) * c;
    }
    if (std::fabs(A) < 1e-6) {
        vec2 s;
        for (auto& p : r) s += p;
        return s / float(r.size());
    }
    return o + vec2(float(X / (3 * A)), float(Y / (3 * A)));
}
float distToSegment(vec2 p, vec2 a, vec2 b, float* t) {
    vec2 d = b - a;
    float l = dot(d, d), k = l > 0 ? clampv(dot(p - a, d) / l, 0.f, 1.f) : 0;
    if (t) *t = k;
    return length(p - (a + d * k));
}
float distToRing(const Ring& r, vec2 p) {
    float m = 1e9f;
    for (size_t i = 0; i < r.size(); i++) m = std::min(m, distToSegment(p, r[i], r[(i + 1) % r.size()]));
    return m;
}
Ring simplify(const Ring& in, float tol) {
    Ring r;
    for (auto& p : in)
        if (r.empty() || length(p - r.back()) > .02f) r.push_back(p);
    while (r.size() > 3 && length(r.front() - r.back()) < .02f) r.pop_back();
    for (bool again = true; again && r.size() > 3;) {
        again = false;
        size_t best = 0;
        float bd = tol;
        for (size_t i = 0; i < r.size(); i++) {
            float d = distToSegment(r[i], r[(i + r.size() - 1) % r.size()], r[(i + 1) % r.size()]);
            if (d < bd) {
                bd = d;
                best = i;
                again = true;
            }
        }
        if (again) r.erase(r.begin() + long(best));
    }
    return r;
}
void bounds(const Ring& r, vec2& lo, vec2& hi) {
    lo = {1e9f, 1e9f};
    hi = {-1e9f, -1e9f};
    for (auto& p : r) {
        lo.x = std::min(lo.x, p.x);
        lo.y = std::min(lo.y, p.y);
        hi.x = std::max(hi.x, p.x);
        hi.y = std::max(hi.y, p.y);
    }
}

OBB orientedBox(const Ring& r) {
    OBB best;
    float ba = 1e30f;
    for (size_t i = 0; i < r.size(); i++) {
        vec2 e = r[(i + 1) % r.size()] - r[i];
        if (length(e) < .3f) continue;
        vec2 u = normalize(e), v = perpL(u);
        float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
        for (auto& p : r) {
            float a = dot(p, u), b = dot(p, v);
            a0 = std::min(a0, a);
            a1 = std::max(a1, a);
            b0 = std::min(b0, b);
            b1 = std::max(b1, b);
        }
        float ar = (a1 - a0) * (b1 - b0);
        if (ar < ba - 1e-3f) {
            ba = ar;
            best = {u * ((a0 + a1) / 2) + v * ((b0 + b1) / 2), u, v, (a1 - a0) / 2, (b1 - b0) / 2};
        }
    }
    if (best.hv > best.hu) {
        std::swap(best.hu, best.hv);
        vec2 t = best.u;
        best.u = best.v;
        best.v = -t;
    }
    return best;
}
Ring rectRing(vec2 c, vec2 u, float hu, float hv) {
    vec2 v = perpL(u);
    return {c - u * hu - v * hv, c + u * hu - v * hv, c + u * hu + v * hv, c - u * hu + v * hv};
}

Path64 toPath(const Ring& r) {
    Path64 p;
    p.reserve(r.size());
    for (auto& v : r) p.emplace_back(int64_t(std::llround(v.x * MM)), int64_t(std::llround(v.y * MM)));
    return p;
}
static Ring fromPath(const Path64& p) {
    Ring r;
    r.reserve(p.size());
    for (auto& v : p) r.emplace_back(float(v.x / MM), float(v.y / MM));
    return r;
}
Paths toPaths(const Poly& p) {
    Paths o;
    o.push_back(toPath(p.outer));
    for (auto& h : p.holes) o.push_back(toPath(h));
    return o;
}
Paths toPaths(const Polys& v) {
    Paths o;
    for (auto& p : v)
        for (auto& q : toPaths(p)) o.push_back(q);
    return o;
}
static void walk(const PolyPath64& n, Polys& out) {
    for (auto& c : n) {  // children of a hole or of the root are outers
        Poly p;
        p.outer = fromPath(c->Polygon());
        makeCCW(p.outer);
        for (auto& h : *c) {
            Ring r = fromPath(h->Polygon());
            if (signedArea(r) > 0) std::reverse(r.begin(), r.end());
            p.holes.push_back(std::move(r));
            walk(*h, out);
        }
        if (areaOf(p.outer) > 1e-3f) out.push_back(std::move(p));
    }
}
Polys toPolys(const Paths& p) {
    Clipper64 c;
    c.AddSubject(p);
    PolyTree64 t;
    c.Execute(ClipType::Union, FillRule::NonZero, t);
    Polys o;
    walk(t, o);
    return o;
}
Paths unite(const Paths& a, const Paths& b) { return Union(a, b, FillRule::NonZero); }
Paths subtract(const Paths& a, const Paths& b) { return Difference(a, b, FillRule::NonZero); }
Paths intersect(const Paths& a, const Paths& b) { return Intersect(a, b, FillRule::NonZero); }
Paths inflate(const Paths& a, float m, bool miter) {
    return InflatePaths(a, m * MM, miter ? JoinType::Miter : JoinType::Round, EndType::Polygon, 3.0, 45.0);
}
Paths thin(const Paths& a, float tol) { return SimplifyPaths(a, tol * MM); }
Paths ribbon(const std::vector<Ring>& lines, float hw, bool roundEnds) {
    Paths p;
    for (auto& l : lines)
        if (l.size() > 1) p.push_back(toPath(l));
    return InflatePaths(p, hw * MM, JoinType::Round, roundEnds ? EndType::Round : EndType::Butt, 2.0, 45.0);
}
Paths clipRect(const Paths& a, vec2 lo, vec2 hi) {
    return RectClip(Rect64(int64_t(lo.x * MM), int64_t(lo.y * MM), int64_t(hi.x * MM), int64_t(hi.y * MM)), a);
}
Paths circlePath(double radius, int n) {
    Path64 p;
    for (int i = 0; i < n; i++) {
        double a = 2 * 3.14159265358979323846 * i / n;
        p.emplace_back(int64_t(std::llround(std::cos(a) * radius * MM)),
                       int64_t(std::llround(std::sin(a) * radius * MM)));
    }
    return {p};
}

void triangulate(const Poly& p, Ring& verts, std::vector<uint32_t>& idx) {
    std::vector<Ring> in;
    in.push_back(p.outer);
    for (auto& h : p.holes) in.push_back(h);
    verts.clear();
    for (auto& r : in) verts.insert(verts.end(), r.begin(), r.end());
    idx = mapbox::earcut<uint32_t>(in);
    for (size_t i = 0; i + 2 < idx.size(); i += 3)
        if (cross(verts[idx[i + 1]] - verts[idx[i]], verts[idx[i + 2]] - verts[idx[i]]) < 0)
            std::swap(idx[i + 1], idx[i + 2]);
}

}  // namespace vv
