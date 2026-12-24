// The old gateway on the green beside the N101, across the street from the parish church: a baroque portal of granite,
// all that is left standing of a manor's wall. Widths and heights were taken from street pictures.
#include <functional>
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
const Color STONE(158, 150, 134), OLD(132, 125, 110), MOULD(168, 160, 144);

// Pieces cut along a line drawn on the front: y to the right, z up; they reach from x0 at the back to x1.
void slab(const Site& s, Ring q, float x0, float x1, Color c, float soft = 0) {
    makeCCW(q);
    const size_t n = q.size();
    Ring face = q;
    if (soft > 0) {  // the edges of a block that has stood in the rain for centuries
        const Paths in = inflate({toPath(q)}, -soft, true);
        const Polys p = toPolys(in);
        if (p.size() == 1 && p[0].holes.empty() && p[0].outer.size() == n) {
            // start with the corner that belongs to the first one of the outline
            size_t k = 0;
            for (size_t i = 1; i < n; i++)
                if (length(p[0].outer[i] - q[0]) < length(p[0].outer[k] - q[0])) k = i;
            for (size_t i = 0; i < n; i++) face[i] = p[0].outer[(i + k) % n];
        } else soft = 0;
    }
    Ring v;
    std::vector<uint32_t> idx;
    triangulate(Poly{face, {}}, v, idx);
    for (int e = 0; e < 2; e++) {
        const float x = e ? x0 : x1, d = e ? -1.f : 1.f;
        const uint32_t k = uint32_t(s.m.v.size());
        for (vec2 p : v) s.m.vert(s.P(x, p.x, p.y), s.D(d, 0), M_GRANITE, p.x * d, p.y, c);
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            const vec2 a = v[idx[i]], b = v[idx[i + 1]], g = v[idx[i + 2]];
            const bool turn = (cross(b - a, g - a) < 0) != (e == 1);
            s.m.tri(k + idx[i], k + idx[i + (turn ? 2 : 1)], k + idx[i + (turn ? 1 : 2)]);
        }
    }
    float u = 0;
    for (size_t i = 0; i < n; i++) {
        const size_t j = (i + 1) % n;
        const vec2 a = q[i], b = q[j], g = face[i], h = face[j];
        const float l = length(b - a);
        if (l < 1e-4f) continue;
        const vec2 o((b.y - a.y) / l, -(b.x - a.x) / l);  // outwards
        const vec3 N = s.D(0, o.x, o.y);
        const float f0 = x0 + soft, f1 = x1 - soft;
        s.m.quad(s.P(f1, a.x, a.y), s.P(f0, a.x, a.y), s.P(f0, b.x, b.y), s.P(f1, b.x, b.y), N, M_GRANITE, c, {0, u},
                 {x1 - x0, u + l});
        if (soft > 0)
            for (int e = 0; e < 2; e++) {
                const float xe = e ? x0 : x1, xf = e ? f0 : f1;
                const vec3 M = normalize(N + s.D(e ? -1.f : 1.f, 0));
                const vec3 A = s.P(xf, a.x, a.y), B = s.P(xf, b.x, b.y), G = s.P(xe, g.x, g.y), H = s.P(xe, h.x, h.y);
                if (e) s.m.quad(B, A, G, H, M, M_GRANITE, c.scale(.94f), {u, 0}, {u + l, .02f});
                else s.m.quad(A, B, H, G, M, M_GRANITE, c.scale(.94f), {u, 0}, {u + l, .02f});
            }
        u += l;
    }
}
// Blocks in courses that fill an outline; a dark core shows in the joints.
void masonry(const Site& s, const Ring& outline, float x0, float x1, const std::vector<float>& courses, float block,
             Color c, Rng& g) {
    const float t = .022f;
    const Paths whole = {toPath(outline)};
    for (const Poly& p : toPolys(inflate(whole, -t, true))) slab(s, p.outer, x0 + t, x1 - t, Color(74, 68, 58));
    vec2 lo, hi;
    bounds(outline, lo, hi);
    float z = lo.y - .3f;
    for (size_t i = 0; z < hi.y; i++) {
        const float next = i < courses.size() ? courses[i] : z + .5f;
        float y = lo.x - block * g.range(.1f, .6f);
        while (y < hi.x) {
            float e = y + block * g.range(.8f, 1.25f);
            if (hi.x - e < block * .3f) e = hi.x + 1;
            const Ring cell = {{y, z}, {e, z}, {e, next}, {y, next}};
            const Color tone = c.scale(g.range(.86f, 1.06f) * (z < .4f ? .9f : 1.f));
            const float a = x0 + g.range(0, .012f), b = x1 - g.range(0, .012f);
            for (const Poly& p : toPolys(inflate(intersect(whole, {toPath(cell)}), -.005f, true)))
                if (areaOf(p.outer) > .004f) slab(s, simplify(p.outer, .002f), a, b, tone, s.fine ? .014f : 0);
            y = e;
        }
        z = next;
    }
}
// A round scroll seen from the front: a drum with a ridge that winds inwards on both faces.
void coil(const Site& s, float y, float z, float r, float x0, float x1, float turn, float from, Color c) {
    const int n = s.fine ? 28 : 12;
    Ring q;
    for (int k = 0; k < n; k++) {
        const float a = 2 * PI * float(k) / float(n);
        q.push_back({y + r * std::cos(a), z + r * std::sin(a)});
    }
    slab(s, q, x0, x1, c.scale(.8f), s.fine ? .012f : 0);
    if (!s.fine) return;
    const int S = 44;
    for (int e = 0; e < 2; e++) {
        const float x = e ? x0 : x1;
        vec3 was;
        for (int k = 0; k <= S; k++) {
            const float t = float(k) / float(S), a = from + turn * t * 2 * PI * 1.75f, l = (r - .035f) * (1 - .86f * t);
            const vec3 p = s.P(x, y + l * std::cos(a), z + l * std::sin(a));
            if (k) s.bar(was, p, .034f * (1 - .45f * t), .034f * (1 - .45f * t), 6, M_GRANITE, c, k == S);
            was = p;
        }
    }
}
// A moulding along a line on the front, on both faces of the wall.
void rim(const Site& s, const Ring& line, float x0, float x1, float r, Color c) {
    if (s.fine)
        for (float x : {x0, x1})
            for (size_t i = 0; i + 1 < line.size(); i++)
                s.bar(s.P(x, line[i].x, line[i].y), s.P(x, line[i + 1].x, line[i + 1].y), r, r, 7, M_GRANITE, c, true);
}
void band(const Site& s, float y0, float y1, float z0, float z1, float x0, float x1, Color c) {
    slab(s, {{y0, z0}, {y1, z0}, {y1, z1}, {y0, z1}}, x0, x1, c, s.fine ? .008f : 0);
}
}  // namespace

void oldGateway(const Site& s) {
    Rng g(1740);
    const float T = .27f, W = 1.05f;  // half the thickness of the wall, half the width of the opening
    const std::vector<float> rows = {.36f, .98f, 1.52f, 2.12f, 2.78f, 3.3f, 3.82f, 4.4f};
    for (int e = -1; e <= 1; e += 2) {  // a pillar on either side: the wall sweeps up to the frame of the gate
        const float o = float(e), end = e < 0 ? 2.52f : 2.62f;
        Ring q = {{W, -.35f}, {end, -.35f}, {end, 2.77f}, {end - .5f, 2.77f}};
        for (int k = 1; k <= (s.fine ? 9 : 4); k++) {  // the sweep, hollow like a quarter of a circle
            const float a = PI / 2 * float(k) / (s.fine ? 9.f : 4.f);
            q.push_back({end - .5f - (end - .5f - 1.35f) * std::sin(a), 2.77f + 1.0f * (1 - std::cos(a))});
        }
        q.push_back({1.35f, 3.83f});
        q.push_back({W, 3.83f});
        for (vec2& p : q) p.x *= o;
        makeCCW(q);
        masonry(s, q, -T, T, rows, 1.1f, STONE, g);
        Ring sweep;
        for (const vec2& p : q)
            if (p.y > 2.7f && std::fabs(p.x) > 1.3f) sweep.push_back(p);
        std::sort(sweep.begin(), sweep.end(), [&](vec2 a, vec2 b) { return a.x * o > b.x * o; });
        rim(s, sweep, -T - .005f, T + .005f, .045f, MOULD);
        // the raised frame of the gate, a border round the panel beside it, the foot
        for (float x : {1.f, -1.f}) {
            const float a = x > 0 ? T - .03f : -T - .045f, b = x > 0 ? T + .045f : -T + .03f;
            band(s, o > 0 ? W : -W - .27f, o > 0 ? W + .27f : -W, .3f, 3.83f, a, b, MOULD);
            if (s.fine)
                band(s, o > 0 ? W + .05f : -W - .2f, o > 0 ? W + .2f : -W - .05f, .34f, 3.83f, x > 0 ? T : -T - .07f,
                     x > 0 ? T + .07f : -T, MOULD.scale(.95f));
            band(s, o > 0 ? end - .16f : -end, o > 0 ? end : -end + .16f, .3f, 2.62f, a, b, STONE.scale(.98f));
            band(s, std::min(o * W, o * end), std::max(o * W, o * end), 2.62f, 2.8f, a, b, STONE);
            band(s, std::min(o * (W - .03f), o * (end + .03f)), std::max(o * (W - .03f), o * (end + .03f)), -.3f, .32f,
                 x > 0 ? T - .03f : -T - .08f, x > 0 ? T + .08f : -T + .03f, OLD);
        }
    }
    // the lintel in three stones, its frame, the frieze and the cornice
    for (int k = -1; k <= 1; k++)
        band(s,
             k < 0 ? -1.35f
             : k   ? .42f
                   : -.41f,
             k < 0 ? -.42f
             : k   ? 1.35f
                   : .41f,
             3.83f, 4.28f, -T, T, STONE.scale(k ? .97f : 1.03f));
    band(s, -1.35f, 1.35f, 3.84f, 4.02f, -T - .045f, T + .045f, MOULD);
    band(s, -1.4f, 1.4f, 4.24f, 4.31f, -T - .06f, T + .06f, MOULD);
    band(s, -1.45f, 1.45f, 4.31f, 4.4f, -T - .12f, T + .12f, MOULD.scale(1.04f));
    // the crest: a scroll at each end, a hollow line that climbs to a block crowned by two more
    Ring top;
    const int n = s.fine ? 10 : 4;
    auto line = [&](float o) {
        Ring q;
        for (int k = 0; k <= n; k++) {
            const float t = float(k) / float(n);  // hollow at first, then a round shoulder
            const float y = lerp(1.2f, .56f, t), z = 4.62f + .24f * t * t * (3 - 2 * t) - .1f * std::sin(PI * t);
            q.push_back({o * y, z});
        }
        return q;
    };
    const Ring l = line(-1), r = line(1);
    top = {{-1.38f, 4.4f}, {1.38f, 4.4f}, {1.38f, 4.5f}, {1.2f, 4.62f}};
    top.insert(top.end(), r.begin() + 1, r.end());
    top.push_back({.47f, 4.9f});
    top.push_back({.36f, 5.02f});
    top.push_back({-.36f, 5.02f});
    top.push_back({-.47f, 4.9f});
    for (size_t k = l.size(); k-- > 0;) top.push_back(l[k]);
    top.push_back({-1.38f, 4.5f});
    slab(s, top, -T + .06f, T - .06f, STONE.scale(.94f), s.fine ? .012f : 0);
    for (const Ring* q : {&l, &r}) rim(s, *q, -T + .03f, T - .03f, .05f, MOULD);
    for (int e = -1; e <= 1; e += 2) {
        const float o = float(e);
        coil(s, o * 1.27f, 4.52f, .17f, -T - .02f, T + .02f, o, e > 0 ? PI * .75f : PI * .25f, MOULD);
        coil(s, o * .235f, 5.06f, .245f, -T - .01f, T + .01f, o, e > 0 ? PI : 0, MOULD);
        coil(s, o * .53f, 4.86f, .1f, -T, T, -o, e > 0 ? 0 : PI, STONE);
    }
    if (s.fine) {  // a worn shield in the middle of the crest
        for (int k = 0; k < 2; k++)
            slab(s, {{-.17f, 4.52f}, {0, 4.44f}, {.17f, 4.52f}, {.19f, 4.74f}, {-.19f, 4.74f}},
                 k ? -T + .01f : T - .08f, k ? -T + .08f : T - .01f, OLD.scale(1.05f), .02f);
    }
    // what remains of the wall on the right, lower and broken
    masonry(s, {{2.62f, -.35f}, {4.06f, -.35f}, {4.06f, 1.93f}, {3.2f, 1.95f}, {3.1f, 2.13f}, {2.62f, 2.15f}}, -.21f,
            .21f, {.42f, .95f, 1.42f}, .75f, OLD, g);
    // on the right pillar water ran once: a small bowl under a spout, a dark streak below
    const float y = 1.86f;
    s.turned(
        T + .03f, y,
        {{.03f, .56f}, {.09f, .62f}, {.17f, .72f}, {.215f, .8f}, {.22f, .86f}, {.18f, .86f}, {.12f, .8f}, {0, .78f}},
        s.fine ? 18 : 8, M_GRANITE, OLD.scale(.82f));
    if (!s.fine) return;
    s.bar(s.P(T, y, 1.52f), s.P(T + .11f, y, 1.5f), .022f, .018f, 8, M_STEEL, Color(70, 62, 52), true);
    slab(s,
         {{y - .17f, 1.66f},
          {y, 1.58f},
          {y + .17f, 1.66f},
          {y + .2f, 1.95f},
          {y + .1f, 2.12f},
          {y - .1f, 2.12f},
          {y - .2f, 1.95f}},
         T - .01f, T + .045f, STONE.scale(.9f), .02f);
    for (float e : {-1.f, 1.f})
        s.turned(T + .035f, y + e * .075f, {{.05f, 1.86f}, {.045f, 1.9f}, {0, 1.92f}}, 9, M_GRANITE, OLD.scale(.8f));
    for (int k = 0; k < 5; k++) {
        const float a = y - .14f + .07f * float(k), low = g.range(.33f, .4f);
        s.m.quad(s.P(T + .013f, a - .04f, low), s.P(T + .013f, a + .04f, low), s.P(T + .013f, a + .03f, .62f),
                 s.P(T + .013f, a - .03f, .62f), s.D(1, 0), M_PLAIN, mix(Color(84, 64, 46), Color(66, 58, 48), g.f()),
                 {0, 0}, {1, 1});
    }
}
void stoneTrough(const Site& s) {  // two of them stand on the grass, covered with dark plates
    Rng g(uint64_t(std::fabs(s.c.x) * 31));
    const float h = .56f, a = 1.02f;
    for (int k = 0; k < 4; k++) {  // four walls of one stone each
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, s.fine);
        slab(t, {{-a, -.2f}, {a, -.2f}, {a, h}, {-a, h}}, a - .19f, a - (k & 1 ? .004f : 0),
             OLD.scale(g.range(.88f, 1.04f)), s.fine ? .016f : 0);
    }
    s.box(0, 0, a - .05f, a - .05f, h, h + .045f, M_STEEL, Color(72, 78, 82), true, false);
    if (s.fine) s.box(0, 0, .012f, a - .06f, h + .045f, h + .052f, M_STEEL, Color(46, 50, 52), true);
}
void boulder(const Site& s, float size) {
    Rng g(uint64_t(std::fabs(s.c.x * 7 + s.c.y * 13) * 10));
    const int n = s.fine ? 22 : 9, h = s.fine ? 11 : 5;
    const float p0 = g.f() * 6, p1 = g.f() * 6, p2 = g.f() * 6;
    auto at = [&](int i, int j) {
        const float b = PI / 2 * (float(i) / float(h) * 1.35f - .35f), a = 2 * PI * float(j % n) / float(n);
        const float r = size * (1 + .13f * std::sin(a * 2 + p0) + .08f * std::sin(a * 3 + p1 + b * 2) +
                                .05f * std::sin(a * 5 + p2 - b * 3));
        return s.P(r * .8f * std::cos(b) * std::cos(a), r * std::cos(b) * std::sin(a),
                   size * .62f * std::sin(b) * (1 + .15f * std::sin(a + p1)));
    };
    for (int i = 0; i < h; i++)
        for (int j = 0; j < n; j++) {
            const vec3 a = at(i, j), b = at(i, j + 1), c = at(i + 1, j + 1), d = at(i + 1, j);
            vec3 N = cross(b - a, d - a);
            if (length(N) < 1e-8f) N = cross(c - b, a - b);
            if (length(N) < 1e-8f) continue;
            s.m.quad(a, b, c, d, normalize(N), M_GRANITE, STONE.scale(.95f + .1f * hash2(i, j, 5)),
                     {float(j) * .1f, float(i) * .1f}, {float(j + 1) * .1f, float(i + 1) * .1f});
        }
}
void plankBench(const Site& s, float half) {  // one thick plank on two dark feet, no back
    const Color wood(104, 66, 50), iron(48, 50, 52);
    for (int k = -1; k <= 1; k++)
        s.box(float(k) * .155f, 0, .072f, half, .40f, .47f, M_WOOD, wood.scale(1 - .05f * float(k)), true, true);
    for (float y : {-half * .56f, half * .56f}) {
        s.box(0, y, .17f, .05f, .05f, .40f, M_STEEL, iron, false);
        s.box(0, y, .23f, .09f, 0, .05f, M_STEEL, iron, true);
    }
}
void greenShelter(const Site& s) {  // the bus stop: panes between dark posts, a green edge round the roof, two benches
    const Color iron(52, 56, 58), green(30, 132, 84);
    const float L = 2.75f, D = .75f, H = 2.45f;
    for (float y : {-L, -.9f, .9f, L}) s.box(-D, y, .035f, .035f, 0, H, M_STEEL, iron);
    for (float y : {-L, L}) s.box(D, y, .035f, .035f, 0, H, M_STEEL, iron);
    s.box(0, 0, D + .22f, L + .16f, H, H + .05f, M_STEEL, iron.scale(1.2f), true, true);
    for (float x : {-D - .22f, D + .22f}) s.box(x, 0, .02f, L + .18f, H - .06f, H + .14f, M_STEEL, green, true, true);
    for (float y : {-L - .16f, L + .16f}) s.box(0, y, D + .2f, .02f, H - .06f, H + .14f, M_STEEL, green, true, true);
    const Color glass(176, 200, 200, 58);
    auto pane = [&](vec2 a, vec2 b) {
        const vec2 d = normalize(b - a);
        s.m.quad(s.P(a.x, a.y, .18f), s.P(b.x, b.y, .18f), s.P(b.x, b.y, 2.2f), s.P(a.x, a.y, 2.2f), s.D(d.y, -d.x),
                 M_RAIL, glass, {0, 0}, {length(b - a), 2});
        for (float z : {.18f, 2.2f}) s.bar(s.P(a.x, a.y, z), s.P(b.x, b.y, z), .018f, .018f, 5, M_STEEL, iron);
    };
    pane({-D, -L}, {-D, -.9f});
    pane({-D, -.9f}, {-D, .9f});
    pane({-D, .9f}, {-D, L});
    pane({-D, L}, {D, L});
    pane({D, -L}, {-D, -L});
    for (float y : {-1.75f, 1.75f}) {
        s.box(-.38f, y, .2f, .82f, .43f, .46f, M_STEEL, iron, true, true);
        s.box(-.6f, y, .015f, .82f, .5f, .86f, M_STEEL, iron, true);
        for (float e : {-.6f, .6f}) s.box(-.4f, y + e, .03f, .03f, 0, .43f, M_STEEL, iron, false);
    }
}
}  // namespace vv
