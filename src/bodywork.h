// How a car body is made. It is drawn the way a body shop would draw it: its side view, its plan, its cross-section,
// how front and rear are curved. These lines bound a solid. The skin of that solid is worked out point by point,
// together with the exact direction it faces, and is then cut along the outlines of windows, doors, lamps, grilles and
// wheel arches.
#pragma once
#include <array>
#include <functional>
#include <memory>
#include <unordered_map>

#include "cars.h"
#include "poly.h"

namespace vv {
namespace body {
using Clipper2Lib::Path64;
using Clipper2Lib::Paths64;
using Clipper2Lib::Point64;

constexpr double UNIT = 1e5;  // the cutter works in hundredths of a millimetre
constexpr auto RULE = Clipper2Lib::FillRule::NonZero;

inline float sq(float x) { return x * x; }
// The larger of two values, with a soft transition. Where two walls meet at a right angle, r is the radius of the edge.
inline float smax(float a, float b, float r) {
    const float k = 1.76f * r, h = k - std::fabs(a - b), m = std::max(a, b);
    return h <= 0 ? m : m + h * h * h / (6 * k * k);
}
inline float smin(float a, float b, float r) { return -smax(-a, -b, r); }

// A line on the drawing board: straight pieces through the points, with their corners rounded over `soft` metres.
class Curve {
public:
    Curve() = default;
    Curve(const std::vector<vec2>& p, float soft) {
        const bool up = p.back().x > p.front().x;
        std::vector<vec2> q = p;
        if (!up) std::reverse(q.begin(), q.end());
        step = clampv(soft * .22f, .002f, .02f);
        lo = q.front().x - .06f;
        const int n = int((q.back().x + .06f - lo) / step) + 3;
        std::vector<float> raw(static_cast<size_t>(n));
        for (int i = 0; i < n; i++) {
            const float x = lo + step * float(i);
            size_t k = 0;
            while (k + 2 < q.size() && x > q[k + 1].x) k++;
            const float t = (x - q[k].x) / std::max(q[k + 1].x - q[k].x, 1e-6f);
            raw[size_t(i)] = lerp(q[k].y, q[k + 1].y, t);
        }
        const int r = std::max(1, int(soft / step));
        std::vector<float> w(static_cast<size_t>(r) + 1);
        for (int k = 0; k <= r; k++) w[size_t(k)] = std::exp(-3.f * sq(float(k) / float(r)));
        y.resize(raw.size());
        for (int i = 0; i < n; i++) {
            float s = 0, t = 0;
            for (int k = -r; k <= r; k++) {
                const int j = i + k;
                // beyond the ends the line goes on straight
                const float v = j < 0 ? raw[0] + (raw[1] - raw[0]) * float(j)
                                : j >= n
                                    ? raw[size_t(n) - 1] + (raw[size_t(n) - 1] - raw[size_t(n) - 2]) * float(j - n + 1)
                                    : raw[size_t(j)];
                s += v * w[size_t(std::abs(k))];
                t += w[size_t(std::abs(k))];
            }
            y[size_t(i)] = s / t;
        }
        y.push_back(2 * y[size_t(n) - 1] - y[size_t(n) - 2]);
        inv = 1 / step;
        last = float(y.size()) - 3.001f;
    }
    float operator()(float x) const {
        if (y.empty()) return 0;
        const float u = clampv((x - lo) * inv, 1.f, last);
        const int i = int(u);
        const float t = u - float(i), t2 = t * t, t3 = t2 * t;
        const float* q = y.data() + i;
        return ((1 - 3 * t + 3 * t2 - t3) * q[-1] + (4 - 6 * t2 + 3 * t3) * q[0] +
                (1 + 3 * t + 3 * t2 - 3 * t3) * q[1] + t3 * q[2]) *
               (1 / 6.f);
    }

private:
    float lo = 0, step = .01f, inv = 100, last = 1;
    std::vector<float> y;
};

struct Pane {  // windscreen or rear window: a slightly bent sheet from its foot to its top, in the middle of the car
    vec2 foot, top;
    float bulge = .012f, arc = .2f;  // bent along its height; how much it falls back towards the sides
};

struct Shape {
    // the drawing
    float L = 4, W = 1.75f, H = 1.45f, fa = 1.2f, ra = -1.35f, R = .3f, tyre = .19f, arch = .05f, sill = .19f;
    std::vector<vec2> plan0, deck0, crown0, crease0, roof0, cab0, nose0, tail0, tum0, sec0, foot0;
    Pane screen, back;
    float noseA = .11f, noseB = .28f, tailA = .023f, tailB = .23f;  // front and rear seen from above
    float edge = .055f, front = .06f, rear = .035f, cornerF = .15f, cornerR = .1f;
    float roofArc = .125f, roofEdge = .07f, pillar = .045f, lip = .03f, flare = .012f, brow = .22f;
    float seam = .012f;    // softness of the crease between body and cabin
    float upright = 1.1f;  // above this slope a surface is drawn from above, below it from the front or the rear
    float crisp = .012f;   // softness of the line along the doors

    // the same as smooth curves
    Curve plan, deck, crown, crease, roof, cab, nose, tail, tum, sec, foot;
    vec2 sn, st, bn, bt;
    float sl = 1, bl = 1;
    void trace() {
        plan = Curve(plan0, .3f);
        deck = Curve(deck0, .22f);
        crown = Curve(crown0, .25f);
        crease = Curve(crease0, .3f);
        roof = Curve(roof0, .4f);
        cab = Curve(cab0, .3f);
        nose = Curve(nose0, .045f);
        tail = Curve(tail0, .035f);
        tum = Curve(tum0, .07f);
        sec = Curve(sec0, crisp);
        foot = Curve(foot0, .05f);
        auto sheet = [](const Pane& p, float ahead, vec2& n, vec2& t, float& l) {
            t = p.top - p.foot;
            l = length(t);
            t = t / l;
            n = vec2(t.y, -t.x);
            if (n.x * ahead < 0) n = -n;
        };
        sheet(screen, 1, sn, st, sl);
        sheet(back, -1, bn, bt, bl);
    }
    // Most questions follow one another along an axis, so what depends on the other two is kept.
    struct Kept {
        float x = 1e9f, y = 1e9f, sx = 1e9f, sy = 1e9f, hx = 1e9f, hy = 1e9f;
        float plan, crease, deck, crown, roof, cab, foot, nose, tail, side, tum;
    };
    mutable Kept k;
    void at(float x, float y) const {
        if (x != k.x) {
            k.x = x;
            k.plan = plan(x);
            k.crease = crease(x);
            k.deck = deck(x);
            k.crown = crown(x);
            k.roof = roof(x);
            k.cab = cab(x);
        }
        if (y != k.y) {
            k.y = y;
            k.foot = foot(y);
            k.nose = nose(y);
            k.tail = tail(y);
        }
    }
    float side(float x, float y) const {  // half width
        at(x, y);
        if (x == k.sx && y == k.sy) return k.side;
        float s = k.plan - sec(y - k.crease) - k.foot;
        for (float a : {fa, ra}) {
            const float q = sq(x - a) + sq(y - R), r = R + arch;
            if (q < sq(r + .25f)) s += flare * std::exp(-sq(std::max(std::sqrt(q) - r, 0.f) / .055f));
        }
        k.sx = x;
        k.sy = y;
        return k.side = s;
    }
    static float sheet(const Pane& p, vec2 n, vec2 t, float l, float x, float y, float z2) {
        const vec2 d(x - p.foot.x, y - p.foot.y);
        const float s = clampv(dot(d, t) / l, -.4f, 1.4f);
        return dot(d, n) - p.bulge * 4 * s * (1 - s) + p.arc * z2;
    }
    float bodyOnly(float x, float y, float z) const {
        at(x, y);
        const float z2 = z * z;
        const float fr = x - (L / 2 - k.nose - z2 * (noseA + noseB * z2)),
                    re = -L / 2 + k.tail + z2 * (tailA + tailB * z2) - x,
                    up = y - k.deck - k.crown * (1 - z2 / sq(W / 2)), si = z - side(x, y);
        float t = smax(up, fr, front), wall = std::max(fr, re);
        t = smax(t, re, rear);
        t = smax(t, si, lerp(fr > re ? cornerF : cornerR, edge, smoothst(-.05f, .05f, up - wall)));
        return smax(t, sill - y, .012f);
    }
    float cabinOnly(float x, float y, float z) const {
        at(x, y);
        const float z2 = z * z, b = k.deck;
        if (x != k.hx || y != k.hy) {
            k.hx = x;
            k.hy = y;
            k.tum = tum(y - b);
        }
        const float si = z - k.cab + k.tum, ro = y - k.roof + roofArc * z2, sc = sheet(screen, sn, st, sl, x, y, z2),
                    ba = sheet(back, bn, bt, bl, x, y, z2);
        float t = smax(ro, sc, brow);
        t = smax(t, ba, lip);
        t = smax(t, si, lerp(pillar, roofEdge, smoothst(-.04f, .04f, ro - std::max(sc, ba))));
        return smax(t, b - .12f - y, .02f);
    }
    float operator()(vec3 p) const {
        const float z = std::fabs(p.z);
        return smin(bodyOnly(p.x, p.y, z), cabinOnly(p.x, p.y, z), seam);
    }
    vec3 normal(vec3 p) const {
        const float e = .0012f;
        const Shape& f = *this;
        return normalize(vec3(f({p.x + e, p.y, p.z}) - f({p.x - e, p.y, p.z}),
                              f({p.x, p.y + e, p.z}) - f({p.x, p.y - e, p.z}),
                              f({p.x, p.y, p.z + e}) - f({p.x, p.y, p.z - e})));
    }
};

// ---- the skin, seen from four sides
enum View { SIDE, TOP, FRONT, REAR, VIEWS };
struct Spot {
    vec3 p, n;
    bool ok = false;
};

struct Look {
    Mat mat = M_CAR;
    Color c{255, 255, 255, 255};
    bool clear = false;  // goes with the glass
};

struct Part {
    Paths64 area;
    Look look;
    float in = 0;  // how deep it lies under the skin
    float from = 0;
    Look wall;                         // of the step at its border
    bool walls = false, open = false;  // open: nothing but the step
    bool hubbed = false;               // sinks towards this point instead of straight in
    vec3 hub;
    vec3 sunk(const Spot& s, float by) const { return hubbed ? s.p + normalize(hub - s.p) * by : s.p - s.n * by; }
};

// One view of the skin. It owns what it shows best (the core) and runs on a little under its neighbours (the rim), so
// that no gap opens between them.
struct Chart {
    View view = SIDE;
    std::vector<float> cols;
    std::vector<std::vector<float>> rows;  // rows[k][i]: where row k crosses column i
    Paths64 domain, core;
    std::vector<Part> parts;
};

inline Path64 path(const Ring& r) {
    Path64 o;
    o.reserve(r.size());
    for (vec2 p : r) o.push_back(Point64(std::llround(p.x * UNIT), std::llround(p.y * UNIT)));
    return o;
}
inline Paths64 cut(const Paths64& a, const Paths64& b) { return Clipper2Lib::Intersect(a, b, RULE); }
inline Paths64 minus(const Paths64& a, const Paths64& b) { return Clipper2Lib::Difference(a, b, RULE); }
inline Paths64 join(const Paths64& a, const Paths64& b) { return Clipper2Lib::Union(a, b, RULE); }
inline Paths64 grow(const Paths64& a, float by, bool round = true) {
    return Clipper2Lib::InflatePaths(a, by * UNIT, round ? Clipper2Lib::JoinType::Round : Clipper2Lib::JoinType::Miter,
                                     Clipper2Lib::EndType::Polygon, 2, .0002 * UNIT);
}
inline Paths64 soften(const Paths64& a, float r) { return grow(grow(a, -r), r); }  // rounds the outer corners
inline Paths64 stroke(const Ring& line, float width) {
    return Clipper2Lib::InflatePaths({path(line)}, width / 2 * UNIT, Clipper2Lib::JoinType::Round,
                                     Clipper2Lib::EndType::Butt, 2, .0002 * UNIT);
}

// A polygon from corners (x, y, radius), going round either way.
inline Ring shape(const std::vector<vec3>& c) {
    Ring o;
    const size_t n = c.size();
    for (size_t i = 0; i < n; i++) {
        const vec2 p(c[i].x, c[i].y), a(c[(i + n - 1) % n].x, c[(i + n - 1) % n].y),
            b(c[(i + 1) % n].x, c[(i + 1) % n].y);
        const vec2 u = normalize(a - p), v = normalize(b - p);
        const float co = clampv(dot(u, v), -1.f, 1.f), half = std::acos(co) / 2;
        float r = c[i].z;
        if (r <= 0 || half > 1.55f || half < .02f) {
            o.push_back(p);
            continue;
        }
        float t = r / std::tan(half);
        const float most = std::min(length(a - p), length(b - p)) * .49f;
        if (t > most) {
            t = most;
            r = t * std::tan(half);
        }
        const vec2 m = p + normalize(u + v) * (r / std::sin(half));
        const vec2 s = p + u * t - m, e = p + v * t - m;
        const float turn = std::atan2(cross(s, e), dot(s, e));
        const int k = std::max(2, int(std::ceil(std::fabs(turn) / .22f)));
        for (int j = 0; j <= k; j++) {
            const float w = turn * float(j) / float(k), cw = std::cos(w), sw = std::sin(w);
            o.push_back(m + vec2(s.x * cw - s.y * sw, s.x * sw + s.y * cw));
        }
    }
    return o;
}
inline Ring bar(float x, float y, float hx, float hy, float r) {
    return shape({{x - hx, y - hy, r}, {x + hx, y - hy, r}, {x + hx, y + hy, r}, {x - hx, y + hy, r}});
}
inline Ring disc(float x, float y, float r, int n = 28) {
    Ring o;
    for (int i = 0; i < n; i++) o.push_back({x + r * std::cos(2 * PI * i / n), y + r * std::sin(2 * PI * i / n)});
    return o;
}
inline Ring dense(const Ring& r, float step, bool closed) {
    Ring o;
    const size_t n = r.size();
    for (size_t i = 0; i + (closed ? 0 : 1) < n; i++) {
        const vec2 a = r[i], b = r[(i + 1) % n];
        const int k = std::max(1, int(std::ceil(length(b - a) / step)));
        for (int j = 0; j < k; j++) o.push_back(mix(a, b, float(j) / float(k)));
    }
    if (!closed && n) o.push_back(r.back());
    return o;
}

// Directions need more precision than the usual three bytes: mirrored houses show the smallest step. They travel in the
// texture coordinates.
inline vec2 octa(vec3 n) {
    const float s = std::fabs(n.x) + std::fabs(n.y) + std::fabs(n.z);
    n = n / s;
    if (n.y >= 0) return {n.x, n.z};
    return {(1 - std::fabs(n.z)) * (n.x >= 0 ? 1.f : -1.f), (1 - std::fabs(n.x)) * (n.z >= 0 ? 1.f : -1.f)};
}
inline uint32_t put(Mesh& m, vec3 p, vec3 n, const Look& k) {
    const vec2 o = octa(n);
    return m.vert(p, n, k.mat, o.x, o.y, k.c);
}

inline const Look PAINT{M_CAR, {255, 255, 255, 255}}, FARPAINT{M_CAR, {255, 255, 255, 0}},
    BLACK{M_TRIM, {12, 12, 13, 205}}, SATIN{M_TRIM, {17, 17, 18, 120}}, PLASTIC{M_TRIM, {30, 30, 32, 70}},
    DEEP{M_TRIM, {5, 5, 6, 40}}, GAP{M_TRIM, {4, 4, 4, 0}}, CHROME{M_ALLOY, {225, 226, 228, 225}},
    GLASS{M_CARGLASS, {255, 255, 255, 40}, true}, DARKGLASS{M_CARGLASS, {255, 255, 255, 190}, true},
    COVER{M_CARGLASS, {255, 255, 255, 0}, true}, SOLID{M_TRIM, {9, 11, 12, 245}}, RED{M_TRIM, {150, 5, 8, 235}},
    CLOTH{M_TRIM, {44, 45, 48, 20}};

class Builder {
public:
    // Metres from the middle round the corner of the car, and height: where that is.
    struct Roll {
        std::vector<std::vector<vec3>> p;  // [height][distance]
        std::array<Paths64, VIEWS> shows;  // the part that can be drawn in each view
        float y0 = 0, dy = .025f, ds = .02f;
        vec3 at(float s, float y) const {
            const float u = clampv((y - y0) / dy, 0.f, float(p.size()) - 1.001f),
                        w = clampv(s / ds, 0.f, float(p[0].size()) - 1.001f);
            const size_t i = size_t(u), j = size_t(w);
            const float a = u - float(i), b = w - float(j);
            return mix(mix(p[i][j], p[i][j + 1], b), mix(p[i + 1][j], p[i + 1][j + 1], b), a);
        }
    };
    // What the models of one car have in common.
    struct Known {
        std::array<std::array<Paths64, 2>, VIEWS> domains;
        Roll roll[2];
    };
    Builder(const Shape& s, int lod, const Known* known = nullptr) : f(s), lod(lod) {
        if (known) {
            roll[0] = known->roll[0];
            roll[1] = known->roll[1];
        }
        charts(known);
    }
    Known known() {
        Known o;
        unroll(false);
        unroll(true);
        for (size_t v = 0; v < VIEWS; v++) o.domains[v] = {ch[v].domain, ch[v].core};
        o.roll[0] = roll[0];
        o.roll[1] = roll[1];
        return o;
    }
    CarMesh out;
    const Shape& f;
    const int lod;
    Chart ch[VIEWS + 1];        // the last one is the left-hand side, where it differs
    const vec3* hub = nullptr;  // for the parts that are being placed

    Spot lift(View v, float a, float b, float guess = 1e9f) const {
        Spot s;
        vec3 p, d;
        float t;
        switch (v) {
            case SIDE:
                p = {a, b, 0};
                d = {0, 0, 1};
                t = f.W / 2 + .08f;
                break;
            case TOP:
                p = {a, 0, b};
                d = {0, 1, 0};
                t = f.H + .1f;
                break;
            case FRONT:
                p = {0, b, a};
                d = {1, 0, 0};
                t = f.L / 2 + .06f;
                break;
            default:
                p = {0, b, a};
                d = {-1, 0, 0};
                t = f.L / 2 + .06f;
        }
        const float start = t, least = v == TOP || v == SIDE ? 0.f : -f.L / 2;
        // a ray that misses the middle of the car misses the car
        if (f(p + d * (v == TOP ? f.sill + (f.deck(a) - f.sill) * .55f : 0.f)) > 0) return s;
        if (guess < t) t = guess;
        float e = f(p + d * t);
        if (e < 0 && t < start) {
            t = start;
            e = f(p + d * t);
        }
        // walk up to the skin; once a step has gone through it, close in from both sides
        float out = t, eo = e;
        while (e > 0) {
            out = t;
            eo = e;
            t -= std::max(e * .95f, 1e-3f);
            if (t < least) return s;
            e = f(p + d * t);
        }
        float in = t, ei = e;
        for (int i = 0; i < 12 && out - in > 2e-6f; i++) {
            t = clampv(in + (out - in) * (ei / (ei - eo)), in + (out - in) * .02f, in + (out - in) * .98f);
            e = f(p + d * t);
            if (std::fabs(e) < 2e-6f) break;
            if (e > 0) {
                out = t;
                eo = e;
                ei *= .5f;
            } else {
                in = t;
                ei = e;
                eo *= .5f;
            }
        }
        s.p = p + d * t;
        s.n = f.normal(s.p);
        s.ok = true;
        return s;
    }
    static float along(View v, vec3 p) { return v == SIDE ? p.z : v == TOP ? p.y : v == FRONT ? p.x : -p.x; }
    static vec2 seen(View v, vec3 p) { return v == SIDE ? vec2(p.x, p.y) : v == TOP ? vec2(p.x, p.z) : vec2(p.z, p.y); }
    float share(View v, vec3 n) const {  // how well a view shows a surface, against the other views
        const float w[4] = {n.z, n.y * f.upright, n.x, -n.x};
        float o = -n.y;
        for (int k = 0; k < 4; k++)
            if (k != v) o = std::max(o, w[k]);
        return w[v] - o;
    }

    // Cuts an area out of whatever is there and puts something else in its place.
    void place(Chart& c, const Paths64& area, const Look& k, float in = 0, const Look* wall = nullptr, float from = 0,
               bool open = false) {
        const Paths64 a = cut(coarse(area), c.domain);
        if (a.empty()) return;
        for (Part& p : c.parts) p.area = minus(p.area, a);
        Part p;
        p.area = cut(a, c.core);
        p.look = k;
        p.in = in;
        p.from = from;
        p.open = open;
        if (wall) {
            p.wall = *wall;
            p.walls = true;
        }
        p.hubbed = hub != nullptr;
        if (hub) p.hub = *hub;
        c.parts.push_back(p);
        if (k.clear || open) return;
        p.area = minus(a, c.core);
        p.in += under();
        p.walls = false;
        c.parts.push_back(p);
    }
    float under() const { return lod == 0 ? .0018f : lod == 1 ? .006f : .012f; }
    Paths64 coarse(const Paths64& a) const {
        return lod ? Clipper2Lib::SimplifyPaths(a, (lod == 1 ? .003 : .012) * UNIT) : a;
    }
    void place(View v, const Paths64& area, const Look& k, float in = 0, const Look* wall = nullptr, float from = 0,
               bool open = false) {
        place(ch[v], area, k, in, wall, from, open);
        if (v == SIDE) place(ch[VIEWS], area, k, in, wall, from, open);
    }
    // ---- unrolled coordinates: metres from the middle round the corner of the car, and height
    Roll roll[2];
    void unroll(bool rear) {
        Roll& r = roll[rear];
        if (!r.p.empty()) return;
        const float top = f.H * .8f;
        r.y0 = f.sill + .008f;
        const int n = int((top - r.y0) / r.dy) + 1, m = 75;
        for (int i = 0; i < n; i++) {
            const float y = r.y0 + r.dy * float(i);
            std::vector<vec3> q;
            Spot s = lift(rear ? REAR : FRONT, 0, y);
            vec3 p = s.ok ? s.p : (r.p.empty() ? vec3(rear ? -f.L / 2 : f.L / 2, y, 0) : r.p.back()[0]);
            for (int j = 0; j < m; j++) {
                q.push_back(p);
                const vec3 k = f.normal(p);
                vec3 t = rear ? vec3(k.z, 0, -k.x) : vec3(-k.z, 0, k.x);
                const float l = std::hypot(t.x, t.z);
                if (l < 1e-4f) t = {0, 0, 1};
                else t = t / l;
                if (j == 0) t = {0, 0, 1};
                p += t * r.ds;
                for (int it = 0; it < 2; it++) {
                    vec3 g = f.normal(p);
                    const float h = std::max(std::hypot(g.x, g.z), .25f);
                    const float e = f(p) / (h * h);
                    p.x -= g.x * e;
                    p.z -= g.z * e;
                }
                p.y = y;
            }
            r.p.push_back(q);
        }
        for (View v : {SIDE, TOP, rear ? REAR : FRONT}) {
            std::vector<float> w;
            for (const auto& q : r.p)
                for (vec3 p : q) w.push_back(share(v, f.normal(p)));
            auto A = [&](float i) { return i * r.ds; };
            auto B = [&](float j) { return r.y0 + j * r.dy; };
            auto value = [&](float a, float h, float&) { return share(v, f.normal(r.at(a, h))); };
            r.shows[size_t(v)] = outline(m, n, w, .5f, A, B, value);
        }
    }
    Spot around(bool rear, float s, float y) {
        unroll(rear);
        Spot o;
        o.p = roll[rear].at(s, y);
        o.n = f.normal(o.p);
        o.ok = true;
        return o;
    }
    // A shape in unrolled coordinates lands on the front (or rear) and on the side.
    void wrap(bool rear, const Paths64& area, const Look& k, float in = 0, const Look* wall = nullptr, float from = 0) {
        unroll(rear);
        for (View v : {rear ? REAR : FRONT, SIDE, TOP}) {
            Paths64 a;
            for (const Path64& q : cut(area, roll[rear].shows[size_t(v)])) {
                Ring r, u;
                for (const Point64& p : q) r.push_back({float(double(p.x) / UNIT), float(double(p.y) / UNIT)});
                for (vec2 p : dense(r, .008f, true)) u.push_back(seen(v, roll[rear].at(p.x, p.y)));
                a.push_back(path(u));
            }
            if (!a.empty()) place(v, Clipper2Lib::Union(a, Clipper2Lib::FillRule::EvenOdd), k, in, wall, from);
        }
    }

    // A shut line: drawn in one view, it runs on through the others.
    void line(View v, const Ring& r, float width, const Look& k = GAP) {
        std::vector<Spot> s;
        for (vec2 p : dense(r, .012f, false)) s.push_back(lift(v, p.x, p.y));
        line(s, width, k);
    }
    void line(bool rear, const Ring& r, float width, const Look& k = GAP) {  // in unrolled coordinates
        std::vector<Spot> s;
        for (vec2 p : dense(r, .012f, false)) s.push_back(around(rear, p.x, p.y));
        line(s, width, k);
    }
    void line(const std::vector<Spot>& s, float width, const Look& k) {
        if (lod) return;
        for (View v : {SIDE, TOP, FRONT, REAR}) {
            Ring q;
            for (size_t i = 0; i <= s.size(); i++) {
                if (i < s.size() && s[i].ok && share(v, s[i].n) > -.3f) q.push_back(seen(v, s[i].p));
                else {
                    if (q.size() > 1) place(v, stroke(q, width), k);
                    q.clear();
                }
            }
        }
    }

    // ---- turning areas into triangles
    void finish() {
        for (int v = 0; v < VIEWS; v++) {
            skin(ch[v], false);
            skin(v == SIDE ? ch[VIEWS] : ch[v], true);
        }
    }

private:
    void charts(const Known* known) {
        const float step = lod == 0   ? (f.L > 8      ? .1f
                                         : f.L > 5.3f ? .058f
                                                      : .046f)
                           : lod == 1 ? (f.L > 8 ? .4f : .13f)
                                      : (f.L > 8 ? 1.f : .34f),
                    x1 = f.L / 2 + .01f, x0 = -x1, y0 = f.sill - .03f;
        auto line = [](float a, float b, float s) {
            std::vector<float> o;
            const int n = std::max(1, int(std::ceil((b - a) / s)));
            for (int i = 0; i <= n; i++) o.push_back(lerp(a, b, float(i) / float(n)));
            return o;
        };
        // rows of the side view follow the lines of the car
        {
            Chart& c = ch[SIDE];
            c.view = SIDE;
            c.cols = line(x0, x1, step);
            std::vector<std::function<float(float)>> key = {
                [&](float) { return y0; }, [&](float x) { return f.crease(x); }, [&](float x) { return f.deck(x); },
                [&](float) { return f.H + .02f; }};
            const float gap[3] = {f.crease(0) - y0, f.deck(0) - f.crease(0), f.H - f.deck(0)};
            for (size_t k = 0; k < 3; k++) {
                std::vector<float> t = line(0, 1, step / std::max(gap[k], .02f));
                if (lod < 2) {  // finer at the crease and where the shoulder bends over
                    auto more = [&](float metres, bool end) {
                        const float u = metres / std::max(gap[k], .02f);
                        if (u < .5f) t.push_back(end ? 1 - u : u);
                    };
                    if (lod == 0)
                        for (float d : {.005f, .012f, .022f}) {
                            if (k == 0) more(d, true);
                            if (k == 1) more(d, false);
                        }
                    for (float d :
                         lod ? std::vector<float>{.015f, .036f} : std::vector<float>{.006f, .014f, .024f, .036f})
                        if (k == 1) more(d, true);
                    for (float d : lod ? std::vector<float>{.03f} : std::vector<float>{.012f, .024f, .05f})
                        if (k == 0) more(d, false);
                    std::sort(t.begin(), t.end());
                    std::vector<float> u;
                    for (float x : t)
                        if (u.empty() || x - u.back() > .0025f / std::max(gap[k], .02f)) u.push_back(x);
                    u.back() = 1;
                    t = u;
                }
                for (size_t i = k ? 1 : 0; i < t.size(); i++) {
                    std::vector<float> r;
                    for (float x : c.cols)
                        r.push_back(lerp(key[k](x), std::max(key[k + 1](x), key[k](x) + .004f), t[i]));
                    c.rows.push_back(r);
                }
            }
        }
        {
            Chart& c = ch[TOP];
            c.view = TOP;
            c.cols = line(x0, x1, step);
            std::vector<float> t = line(0, .9f, step / (f.W / 2));
            const std::vector<float> e = line(.9f, 1.03f, lod == 0 ? .013f : lod == 1 ? .065f : .13f);
            t.insert(t.end(), e.begin() + 1, e.end());
            for (float u : t) {
                std::vector<float> r;
                for (float x : c.cols) r.push_back(u * f.plan(x));
                c.rows.push_back(r);
            }
        }
        for (View v : {FRONT, REAR}) {
            Chart& c = ch[v];
            c.view = v;
            c.cols = line(0, f.W / 2 + .02f, lod == 2 ? .45f : std::min(step, .1f));
            for (float y : line(y0, f.H, lod == 2 ? .35f : std::min(step, .1f) * .8f))
                c.rows.push_back(std::vector<float>(c.cols.size(), y));
        }
        for (int v = 0; v < VIEWS; v++) {
            if (known) {
                ch[v].domain = coarse(known->domains[size_t(v)][0]);
                ch[v].core = coarse(known->domains[size_t(v)][1]);
            } else domain(ch[v]);
            Part p, rim;
            p.look = rim.look = lod ? FARPAINT : PAINT;
            p.area = ch[v].core;
            rim.area = minus(ch[v].domain, ch[v].core);
            rim.in = under();
            ch[v].parts = {p, rim};
        }
        ch[VIEWS] = ch[SIDE];
    }

    // The part of the skin that a view shows better than the others, and the same with something to spare.
    void domain(Chart& c) const {
        const float s = f.L > 8 ? .03f : .017f;
        const float a0 = c.view < FRONT ? -f.L / 2 - .03f : 0, a1 = c.view < FRONT ? f.L / 2 + .03f : f.W / 2 + .03f,
                    b0 = c.view == TOP ? 0 : f.sill - .04f, b1 = c.view == TOP ? f.W / 2 + .03f : f.H + .03f;
        const int n = int((a1 - a0) / (s * 1.4f)) + 1, m = int((b1 - b0) / s) + 1;
        std::vector<float> w(static_cast<size_t>(n * m));
        auto A = [&](float i) { return a0 + (a1 - a0) * i / float(n - 1); };
        auto B = [&](float j) { return b0 + (b1 - b0) * j / float(m - 1); };
        auto value = [&](float a, float b, float& guess) {
            const Spot q = lift(c.view, a, b, guess);
            guess = q.ok ? along(c.view, q.p) + .03f : 1e9f;
            return q.ok ? share(c.view, q.n) : -2.f;
        };
        for (int j = 0; j < m; j++) {
            float guess = 1e9f;
            for (int i = 0; i < n; i++) w[size_t(j * n + i)] = value(A(float(i)), B(float(j)), guess);
        }
        c.domain = grow(outline(n, m, w, .2f, A, B, value), .007f);
        if (c.view != SIDE)
            c.domain = cut(c.domain,
                           {path({{c.view == TOP ? -9.f : 0.f, 0}, {9, 0}, {9, 9}, {c.view == TOP ? -9.f : 0.f, 9}})});
        c.core = cut(outline(n, m, w, .02f, A, B, value), c.domain);
    }
    // Follows the line where the values reach -spare through the squares of a grid.
    template <class FA, class FB, class FV>
    static Paths64 outline(int n, int m, const std::vector<float>& w, float spare, FA& A, FB& B, FV& value) {
        auto W = [&](int i, int j) {
            if (i < 0 || j < 0 || i >= n || j >= m) return -1.f;
            return w[size_t(j * n + i)] + spare;
        };
        auto crossing = [&](int i, int j, int i2, int j2) {  // between two neighbours, one inside and one outside
            float u = 0, v = 1, wu = W(i, j), wv = W(i2, j2);
            if (i < 0 || j < 0 || i2 < 0 || j2 < 0 || i >= n || j >= m || i2 >= n || j2 >= m) {
                const bool in = wu > 0;  // at the rim of the grid
                return vec2(A(float(in ? i : i2)), B(float(in ? j : j2)));
            }
            for (int k = 0; k < 9; k++) {
                const float t = clampv(u + (v - u) * (wu / (wu - wv)), u + (v - u) * .12f, u + (v - u) * .88f);
                float g = 1e9f;
                const float wt = value(A(lerp(float(i), float(i2), t)), B(lerp(float(j), float(j2), t)), g) + spare;
                if ((wt > 0) == (wu > 0)) {
                    u = t;
                    wu = wt;
                } else {
                    v = t;
                    wv = wt;
                }
                if (v - u < .004f) break;
            }
            const float t = (u + v) / 2;
            return vec2(A(lerp(float(i), float(i2), t)), B(lerp(float(j), float(j2), t)));
        };
        std::unordered_map<int64_t, vec2> at;  // by edge of the grid
        std::unordered_map<int64_t, int64_t> next;
        auto id = [&](int i, int j, bool up) { return (int64_t(j + 2) * (n + 4) + (i + 2)) * 2 + (up ? 1 : 0); };
        auto edge = [&](int i, int j, bool up) {
            const int64_t k = id(i, j, up);
            if (!at.count(k)) at[k] = up ? crossing(i, j, i, j + 1) : crossing(i, j, i + 1, j);
            return k;
        };
        for (int j = -1; j < m; j++)
            for (int i = -1; i < n; i++) {
                const bool q[4] = {W(i, j) > 0, W(i + 1, j) > 0, W(i + 1, j + 1) > 0, W(i, j + 1) > 0};
                const int k = q[0] | q[1] << 1 | q[2] << 2 | q[3] << 3;
                if (k == 0 || k == 15) continue;
                auto E = [&](int e) {  // bottom, right, top, left
                    return e == 0   ? edge(i, j, false)
                           : e == 1 ? edge(i + 1, j, true)
                           : e == 2 ? edge(i, j + 1, false)
                                    : edge(i, j, true);
                };
                for (int e = 0; e < 4; e++) {  // the inside lies to the left
                    const bool here = q[e], there = q[(e + 1) & 3];
                    if (!here || there) continue;  // the outline enters where the inside ends along the rim
                    int o = e;
                    do o = (o + 3) & 3;
                    while (!(q[(o + 1) & 3] && !q[o]) && o != e);
                    next[E(e)] = E(o);
                }
            }
        Paths64 loops;
        while (!next.empty()) {
            Ring r;
            int64_t k = next.begin()->first;
            const int64_t first = k;
            while (true) {
                auto it = next.find(k);
                if (it == next.end()) break;
                r.push_back(at[k]);
                k = it->second;
                next.erase(it);
                if (k == first) break;
            }
            if (r.size() > 2) loops.push_back(path(r));
        }
        Paths64 o = Clipper2Lib::Union(loops, Clipper2Lib::FillRule::EvenOdd);
        return Clipper2Lib::SimplifyPaths(o, .00015 * UNIT);
    }

    void skin(const Chart& c, bool left) {
        const float inv = float(1 / UNIT), sz = left ? -1.f : 1.f;
        const bool turn = (c.view == TOP || c.view == FRONT) != left;
        std::unordered_map<uint64_t, Spot> spots;
        float guess = 1e9f;
        auto spot = [&](int64_t a, int64_t b) -> const Spot& {
            const uint64_t k = uint64_t(uint32_t(int32_t(a / 2))) << 32 | uint32_t(int32_t(b / 2));
            auto it = spots.find(k);
            if (it != spots.end()) return it->second;
            Spot s = lift(c.view, float(a) * inv, float(b) * inv, guess);
            if (!s.ok) s = lift(c.view, float(a) * inv, float(b) * inv);
            guess = s.ok ? along(c.view, s.p) + .04f : 1e9f;
            return spots.emplace(k, s).first->second;
        };
        const size_t nc = c.cols.size(), nr = c.rows.size();
        for (const Part& p : c.parts) {
            if (p.area.empty()) continue;
            Mesh& m = p.look.clear ? out.glass : out.body;
            std::unordered_map<uint64_t, uint32_t> made;
            auto vert = [&](int64_t a, int64_t b) -> int64_t {
                const uint64_t k = uint64_t(uint32_t(int32_t(a / 2))) << 32 | uint32_t(int32_t(b / 2));
                auto it = made.find(k);
                if (it != made.end()) return it->second;
                const Spot& s = spot(a, b);
                if (!s.ok) return -1;
                const vec3 q = p.sunk(s, p.in);
                const uint32_t v = put(m, {q.x, q.y, q.z * sz}, {s.n.x, s.n.y, s.n.z * sz}, p.look);
                made[k] = v;
                return v;
            };
            auto tri = [&](int64_t a, int64_t b, int64_t d) {
                if (a < 0 || b < 0 || d < 0) return;
                if (turn) std::swap(b, d);
                m.tri(uint32_t(a), uint32_t(b), uint32_t(d));
            };
            for (size_t i = 0; i + 1 < nc && !p.open; i++) {
                const int64_t x0 = std::llround(c.cols[i] * UNIT), x1 = std::llround(c.cols[i + 1] * UNIT);
                const Paths64 strip =
                    Clipper2Lib::RectClip(Clipper2Lib::Rect64(x0, int64_t(-4 * UNIT), x1, int64_t(6 * UNIT)), p.area);
                if (strip.empty()) continue;
                for (size_t k = 0; k + 1 < nr; k++) {
                    const int64_t a0 = std::llround(c.rows[k][i] * UNIT), a1 = std::llround(c.rows[k][i + 1] * UNIT),
                                  b0 = std::llround(c.rows[k + 1][i] * UNIT),
                                  b1 = std::llround(c.rows[k + 1][i + 1] * UNIT), lo = std::min(a0, a1),
                                  hi = std::max(b0, b1);
                    if (b0 <= a0 || b1 <= a1) continue;
                    bool touched = false;
                    for (const Path64& q : strip) {
                        for (size_t j = 0; j < q.size() && !touched; j++) {
                            const Point64 &s = q[j], &t = q[(j + 1) % q.size()];
                            if (s.x == t.x && (s.x == x0 || s.x == x1)) continue;
                            touched = std::max(s.y, t.y) >= lo && std::min(s.y, t.y) <= hi;
                        }
                        if (touched) break;
                    }
                    if (!touched) {
                        const Point64 mid((x0 + x1) / 2, (a0 + a1 + b0 + b1) / 4);
                        int in = 0;
                        for (const Path64& q : strip)
                            if (Clipper2Lib::PointInPolygon(mid, q) != Clipper2Lib::PointInPolygonResult::IsOutside)
                                in += Clipper2Lib::IsPositive(q) ? 1 : -1;
                        if (in <= 0) continue;
                        const int64_t v0 = vert(x0, a0), v1 = vert(x1, a1), v2 = vert(x1, b1), v3 = vert(x0, b0);
                        if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) {
                            tri(v0, v1, v2);
                            tri(v0, v2, v3);
                            continue;
                        }
                        // split along the diagonal that lies closer to the skin
                        auto bend = [&](int64_t a, int64_t b) {
                            const Vertex &q = m.v[size_t(a)], &r = m.v[size_t(b)];
                            return q.nx * r.nx + q.ny * r.ny + q.nz * r.nz;
                        };
                        if (bend(v0, v2) >= bend(v1, v3)) {
                            tri(v0, v1, v2);
                            tri(v0, v2, v3);
                        } else {
                            tri(v0, v1, v3);
                            tri(v1, v2, v3);
                        }
                        continue;
                    }
                    const Paths64 cell = {{Point64(x0, a0), Point64(x1, a1), Point64(x1, b1), Point64(x0, b0)}};
                    for (const Poly& g : polys(cut(strip, cell))) {
                        Ring vs;
                        std::vector<uint32_t> idx;
                        triangulate(g, vs, idx);
                        std::vector<int64_t> id;
                        for (vec2 q : vs)
                            id.push_back(vert(std::llround(double(q.x) * UNIT), std::llround(double(q.y) * UNIT)));
                        for (size_t j = 0; j + 2 < idx.size(); j += 3) tri(id[idx[j]], id[idx[j + 1]], id[idx[j + 2]]);
                    }
                }
            }
            if (p.walls) walls(c, p, sz, spot);
        }
    }
    static Polys polys(const Paths64& a) {
        Polys o;
        Clipper2Lib::Clipper64 k;
        k.AddSubject(a);
        Clipper2Lib::PolyTree64 tree;
        k.Execute(Clipper2Lib::ClipType::Union, RULE, tree);
        auto ring = [](const Path64& q) {
            Ring r;
            for (const Point64& p : q) r.push_back({float(double(p.x) / UNIT), float(double(p.y) / UNIT)});
            return r;
        };
        std::function<void(const Clipper2Lib::PolyPath64&)> walk = [&](const Clipper2Lib::PolyPath64& n) {
            for (const auto& ch : n) {
                Poly p;
                p.outer = ring(ch->Polygon());
                for (const auto& h : *ch) {
                    p.holes.push_back(ring(h->Polygon()));
                    walk(*h);
                }
                if (std::fabs(signedArea(p.outer)) > 1e-8f) o.push_back(p);
            }
        };
        walk(tree);
        return o;
    }
    // The step from the skin down to a sunken part (or up to a raised one).
    template <class F>
    void walls(const Chart& c, const Part& p, float sz, F& spot) {
        const bool odd = c.view == TOP || c.view == FRONT;
        Mesh& m = p.wall.clear ? out.glass : out.body;
        auto within = [&](double x, double y) {
            int in = 0;
            const Point64 q(std::llround(x), std::llround(y));
            for (const Path64& d : c.domain)
                if (Clipper2Lib::PointInPolygon(q, d) == Clipper2Lib::PointInPolygonResult::IsInside)
                    in += Clipper2Lib::IsPositive(d) ? 1 : -1;
            return in > 0;
        };
        const double most = (lod == 0 ? .03 : .15) * UNIT;
        for (const Path64& q : p.area)
            for (size_t i = 0; i < q.size(); i++) {
                const Point64 a = q[i], b = q[(i + 1) % q.size()];
                const double dx = double(b.x - a.x), dy = double(b.y - a.y), l = std::hypot(dx, dy);
                if (l < 1) continue;
                // the outside of an outline lies to its right; where that is no longer part of this view, no step is
                // due
                const double ox = dy / l, oy = -dx / l, r = .0012 * UNIT;
                if (!within(double(a.x + b.x) / 2 + ox * r, double(a.y + b.y) / 2 + oy * r)) continue;
                const int n = std::max(1, int(std::ceil(l / most)));
                uint32_t before[2] = {0, 0};
                for (int k = 0; k <= n; k++) {
                    const Spot& s = spot(a.x + std::llround(dx * k / n), a.y + std::llround(dy * k / n));
                    const Spot& e = spot(a.x + std::llround(dx * (k ? k - 1 : 1) / n),
                                         a.y + std::llround(dy * (k ? k - 1 : 1) / n));
                    if (!s.ok || !e.ok) break;
                    vec3 t = normalize(k ? s.p - e.p : e.p - s.p), w = cross(s.n, t);
                    if (odd) w = -w;
                    if (p.in < p.from) w = -w;
                    const vec3 u = p.sunk(s, p.from), d = p.sunk(s, p.in);
                    uint32_t now[2];
                    now[0] = put(m, {u.x, u.y, u.z * sz}, {w.x, w.y, w.z * sz}, p.wall);
                    now[1] = put(m, {d.x, d.y, d.z * sz}, {w.x, w.y, w.z * sz}, p.wall);
                    if (k) {
                        const bool flip = (odd != (sz < 0)) != (p.in < p.from);
                        if (flip) {
                            m.tri(before[0], now[0], now[1]);
                            m.tri(before[0], now[1], before[1]);
                        } else {
                            m.tri(before[0], now[1], now[0]);
                            m.tri(before[0], before[1], now[1]);
                        }
                    }
                    before[0] = now[0];
                    before[1] = now[1];
                }
            }
    }
};

}  // namespace body
}  // namespace vv
