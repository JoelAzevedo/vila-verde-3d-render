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
// Areas far from each other are common, and need no work. Where one of the two is small, only the part of the other
// that lies round it is looked at.
static bool apart(const Rect64& a, const Rect64& b) {
    return a.left > b.right || b.left > a.right || a.top > b.bottom || b.top > a.bottom;
}
static Paths round(const Paths& p, Rect64 r) {
    r.left -= 10, r.top -= 10, r.right += 10, r.bottom += 10;
    return RectClip(r, p);
}
static bool small(const Rect64& a, const Rect64& b) {  // a beside b
    return double(a.Width()) * double(a.Height()) < .2 * double(b.Width()) * double(b.Height());
}
Paths subtract(const Paths& a, const Paths& b) {
    if (a.empty() || b.empty()) return a;
    const Rect64 A = GetBounds(a), B = GetBounds(b);
    if (apart(A, B)) return a;
    return Difference(a, small(A, B) ? round(b, A) : b, FillRule::NonZero);
}
Paths intersect(const Paths& a, const Paths& b) {
    if (a.empty() || b.empty()) return {};
    const Rect64 A = GetBounds(a), B = GetBounds(b);
    if (apart(A, B)) return {};
    if (small(A, B)) return Intersect(a, round(b, A), FillRule::NonZero);
    if (small(B, A)) return Intersect(round(a, B), b, FillRule::NonZero);
    return Intersect(a, b, FillRule::NonZero);
}
Paths merge(const Paths& a, const Paths& b) { return a.empty() ? b : b.empty() ? a : unite(a, b); }
Paths inflate(const Paths& a, float m, bool miter) {
    if (a.empty()) return {};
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
const Paths& Nearby::at(vec2 p) {
    const int N = 8;  // small squares along the side of a large one
    const float S = 24, MARGIN = 8;
    auto cut = [&](const Paths& from, float size, int i, int j) {
        return clipRect(from, {i * size - MARGIN, j * size - MARGIN},
                        {(i + 1) * size + MARGIN, (j + 1) * size + MARGIN});
    };
    const int i = int(std::floor(p.x / S)), j = int(std::floor(p.y / S));
    const auto found = small.find({i, j});
    if (found != small.end()) return found->second;
    const int a = int(std::floor(float(i) / N)), b = int(std::floor(float(j) / N));
    auto big = large.find({a, b});
    if (big == large.end()) big = large.emplace(std::make_pair(a, b), cut(whole, S * N, a, b)).first;
    return small.emplace(std::make_pair(i, j), cut(big->second, S, i, j)).first->second;
}
void Mask::add(const Polys& all) {
    if (bits.empty()) bits.resize(size_t(SIDE) * SIDE);
    const int most = N * SIDE;
    std::vector<float> x;
    for (auto& p : all) {
        vec2 lo, hi;
        bounds(p.outer, lo, hi);
        auto cell = [&](float v) { return int(std::floor(v / CELL)) + most / 2; };
        for (int j = std::max(0, cell(lo.y)); j <= std::min(most - 1, cell(hi.y)); j++) {
            const float y = (float(j - most / 2) + .5f) * CELL;
            x.clear();
            auto cut = [&](const Ring& r) {
                for (size_t k = 0; k < r.size(); k++) {
                    const vec2 a = r[k], b = r[(k + 1) % r.size()];
                    if ((a.y > y) != (b.y > y)) x.push_back(a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y));
                }
            };
            cut(p.outer);
            for (auto& h : p.holes) cut(h);
            std::sort(x.begin(), x.end());
            for (size_t k = 0; k + 1 < x.size(); k += 2)
                for (int i = std::max(0, cell(x[k] + CELL / 2)); i <= std::min(most - 1, cell(x[k + 1] - CELL / 2));
                     i++) {
                    auto& b = bits[size_t(j / N) * SIDE + size_t(i / N)];
                    if (b.empty()) b.assign(size_t(N) * N / 64, 0);
                    const size_t q = size_t(j % N) * N + size_t(i % N);
                    b[q / 64] |= uint64_t(1) << (q % 64);
                }
        }
    }
}
bool Mask::at(vec2 p) const {
    const int most = N * SIDE, i = int(std::floor(p.x / CELL)) + most / 2, j = int(std::floor(p.y / CELL)) + most / 2;
    if (bits.empty() || i < 0 || j < 0 || i >= most || j >= most) return false;
    const auto& b = bits[size_t(j / N) * SIDE + size_t(i / N)];
    const size_t q = size_t(j % N) * N + size_t(i % N);
    return !b.empty() && (b[q / 64] >> (q % 64) & 1);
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

Ring squareUp(const Ring& in) {
    Ring r = simplify(in, .3f);
    if (r.size() < 4) return r;
    makeCCW(r);
    const size_t n = r.size();
    float sx = 0, sy = 0;
    for (size_t i = 0; i < n; i++) {
        vec2 d = r[(i + 1) % n] - r[i];
        float a = 4 * std::atan2(d.y, d.x), L = length(d);
        sx += L * std::cos(a);
        sy += L * std::sin(a);
    }
    const float base = std::atan2(sy, sx) / 4;
    struct Edge {
        vec2 mid, dir;
        float len;
        int axis;  // 0 to 3 for a quarter turn from the main direction, -1 for an oblique edge
    };
    std::vector<Edge> e;
    for (size_t i = 0; i < n; i++) {
        vec2 a = r[i], b = r[(i + 1) % n], d = b - a;
        float L = length(d), t = std::atan2(d.y, d.x) - base, q = std::round(t / (PI / 2)), off = t - q * PI / 2;
        int axis = std::fabs(off) < .32f || L < 1.6f ? (int(q) % 4 + 4) % 4 : -1;
        float g = base + axis * PI / 2;
        vec2 dir = axis < 0 ? d / std::max(L, 1e-3f) : vec2(std::cos(g), std::sin(g));
        if (!e.empty() && axis >= 0 && e.back().axis == axis &&
            std::fabs(cross(dir, (a + b) * .5f - e.back().mid)) < 1.1f) {
            Edge& p = e.back();  // same wall, traced in two pieces
            p.mid = (p.mid * p.len + (a + b) * (.5f * L)) / (p.len + L);
            p.len += L;
            continue;
        }
        if (!e.empty() && axis >= 0 && e.back().axis == axis) {  // a step between two parallel walls
            float h = g + (cross(dir, (a + b) * .5f - e.back().mid) > 0 ? PI / 2 : -PI / 2);
            e.push_back({a, {std::cos(h), std::sin(h)}, .5f, (axis + (h > g ? 1 : 3)) % 4});
        }
        e.push_back({(a + b) * .5f, dir, L, axis});
    }
    if (e.size() > 4 && e.front().axis >= 0 && e.front().axis == e.back().axis) {
        Edge &p = e.front(), &q = e.back();
        if (std::fabs(cross(p.dir, q.mid - p.mid)) > 1.1f) return r;
        p.mid = (p.mid * p.len + q.mid * q.len) / (p.len + q.len);
        e.pop_back();
    }
    Ring out;
    for (size_t i = 0; i < e.size(); i++) {
        const Edge &p = e[(i + e.size() - 1) % e.size()], &q = e[i];
        float k = cross(p.dir, q.dir);
        if (std::fabs(k) < .2f) return r;
        out.push_back(p.mid + p.dir * (cross(q.mid - p.mid, q.dir) / k));
    }
    if (out.size() < 4) return r;
    float A = signedArea(r), B = signedArea(out);
    if (B < .85f * A || B > 1.18f * A) return r;
    Paths u = unite({toPath(out)});  // a crossing outline falls into pieces
    if (u.size() != 1 || std::fabs(areaOf(toPolys(u)[0].outer) - B) > .02f * B) return r;
    for (vec2 p : out)
        if (distToRing(r, p) > 1.7f) return r;
    return out;
}

}  // namespace vv
