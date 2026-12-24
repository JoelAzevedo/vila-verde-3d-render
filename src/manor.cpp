// The granite manor on the main street: a tower of three storeys with four pinnacles, a porch open on two sides at the
// head of a stair, a long wing of two storeys and the arched gate to the garden. Corners, openings and heights were
// worked out from street pictures of May 2024 and June 2026 taken from five places, which agree to about ten
// centimetres. The rear shows in one of them; its outline comes from the aerial photo of 2025.
#include <functional>
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
// the corners of the tower, then those of the wing and of the glazed room behind the tower
const vec2 NW(30.85f, -16.45f), SW(28.04f, -23.13f), SE(34.76f, -25.99f), NE(37.91f, -19.84f);
const vec2 JOINT_N(29.70f, -23.83f), JOINT_S(23.11f, -37.99f), GATE(37.7f, -16.9f);
const Color STONE(206, 193, 168), PALE(212, 202, 180), EARTH(150, 138, 114), MOSS(126, 118, 98), TILE(190, 112, 80),
    GREEN(46, 90, 70), TEAL(42, 104, 110), OLDGREEN(98, 116, 100), WORN(178, 188, 178), LIME(228, 223, 210),
    GUTTER(52, 78, 66);

struct Face {  // a side of the building: y runs to the right of whoever looks at it, from its left corner
    Site s;
    float L;
};
Face face(Mesh& m, vec2 a, vec2 b, float z) {
    const vec2 n = perpR(normalize(b - a));
    return {Site(m, a, std::atan2(n.x, n.y) * 180 / PI, z, true), length(b - a)};
}
Ring block(float y0, float y1, float z0, float z1) { return {{y0, z0}, {y1, z0}, {y1, z1}, {y0, z1}}; }
Ring arch(float y0, float y1, float z0, float spring, float crown, int n = 20) {  // round, from the lower left
    Ring q = {{y0, z0}, {y1, z0}};
    for (int k = 0; k <= n; k++) {
        const float a = PI * float(k) / float(n);
        q.push_back({(y0 + y1) / 2 + (y1 - y0) / 2 * std::cos(a), spring + (crown - spring) * std::sin(a)});
    }
    return q;
}
float bow(float y, float y0, float y1, float spring, float crown) {  // a flat arch
    const float t = (2 * y - y0 - y1) / (y1 - y0);
    return spring + (crown - spring) * (1 - t * t);
}
Ring bowed(float y0, float y1, float z0, float spring, float crown, int n = 12) {
    Ring q = {{y0, z0}, {y1, z0}};
    for (int k = 0; k <= n; k++) {
        const float y = lerp(y1, y0, float(k) / float(n));
        q.push_back({y, bow(y, y0, y1, spring, crown)});
    }
    return q;
}
Paths::value_type path(Ring q) {
    makeCCW(q);
    return toPath(q);
}
// A flat piece seen from one side.
void sheet(const Site& s, const Paths& what, float x, float side, Mat mt, Color c) {
    for (const Poly& p : toPolys(what)) {
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        const uint32_t k = uint32_t(s.m.v.size());
        for (vec2 q : v) s.m.vert(s.P(x, q.x, q.y), s.D(side, 0), mt, q.x, q.y, c);
        for (size_t i = 0; i + 2 < ix.size(); i += 3) {
            const bool turn = (cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0) != (side < 0);
            s.m.tri(k + ix[i], k + ix[i + (turn ? 2 : 1)], k + ix[i + (turn ? 1 : 2)]);
        }
    }
}
void lining(const Site& s, Ring q, float x0, float x1, Mat mt, Color c) {  // the inner faces of a hole
    makeCCW(q);
    for (size_t i = 0; i < q.size(); i++) {
        const vec2 a = q[i], b = q[(i + 1) % q.size()];
        const float l = length(b - a);
        if (l < 1e-4f) continue;
        s.m.quad(s.P(x0, b.x, b.y), s.P(x0, a.x, a.y), s.P(x1, a.x, a.y), s.P(x1, b.x, b.y),
                 s.D(0, -(b.y - a.y) / l, (b.x - a.x) / l), mt, c, {0, 0}, {l, x1 - x0});
    }
}

// A wall of field stones or blocks with everything hewn that sits in it.
struct Front {
    const Site& s;
    Paths taken;
    void hewn(Ring q, float out, Color c, float soft = .011f, float back = -.2f) {
        makeCCW(q);
        taken.push_back(toPath(q));
        stoneSlab(s, q, back, out, c, soft, false);
    }
    void hole(const Ring& q) { taken.push_back(path(q)); }
    void fill(const Ring& whole, float high, float neat, Rng& g) const {
        rubble(s, taken.empty() ? Paths{path(whole)} : subtract({path(whole)}, taken), 0, high, neat, STONE,
               EARTH.scale(1 + .1f * neat), g);
    }
};
// Big blocks at a corner, long and short by turns. `left`: the corner is the left end of the wall.
void quoins(Front& f, float edge, bool left, bool first, float z0, float z1, Rng& g) {
    bool longer = first;
    for (float z = z0; z < z1 - .1f;) {
        float next = z + g.range(.4f, .58f);
        if (z1 - next < .25f) next = z1;
        const float w = longer ? g.range(.72f, 1.f) : g.range(.36f, .5f);
        const Ring q = left ? block(edge + .002f, edge + w, z + .004f, next - .004f)
                            : block(edge - w, edge - .002f, z + .004f, next - .004f);
        f.hewn(q, g.range(.0f, .014f), PALE.scale(g.range(.86f, 1.02f)), .02f, -.05f);
        z = next;
        longer = !longer;
    }
}
// The usual frame: two posts whose feet hang below the sill, a lintel, the sill between them.
void eared(Front& f, float y0, float y1, float z0, float z1, float w, float sill, float drop, float out = .035f) {
    const Color c = PALE;
    const float foot = z0 - sill - drop;
    f.hewn(block(y0 - w, y0 - .002f, foot, z1 - .002f), out, c.scale(.98f), .008f);
    f.hewn(block(y1 + .002f, y1 + w, foot, z1 - .002f), out, c, .008f);
    f.hewn(block(y0 - w, y1 + w, z1 + .002f, z1 + w * 1.05f), out, c.scale(1.02f), .008f);
    if (sill > 0) f.hewn(block(y0 + .002f, y1 - .002f, z0 - sill, z0 - .002f), out + .012f, c.scale(.96f), .008f);
    f.hole(block(y0, y1, z0, z1));
    lining(f.s, block(y0, y1, z0, z1), -.22f, -.19f, M_GRANITE, c.scale(.9f));
}
void pane(const Site& s, float y0, float y1, float z0, float z1, float x, int seed) {
    const float w = y1 - y0, h = z1 - z0;
    const Color c(clampv(int(w / 4 * 255), 1, 255), clampv(int(h / 4 * 255), 1, 255), 24 + seed % 8, 0);
    s.m.quad(s.P(x, y0, z0), s.P(x, y1, z0), s.P(x, y1, z1), s.P(x, y0, z1), s.D(1, 0), M_GLASS, c, {0, 0}, {w, h});
}
void rail(const Site& s, float y0, float y1, float z0, float z1, float x0, float x1, Color c, Mat mt = M_WOOD) {
    s.box((x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2, z0, z1, mt, c, true, true);
}
// A window whose lower half slides up behind the upper one, both divided into small panes.
void sash(const Site& s, float y0, float y1, float z0, float z1, int cols, int up, int down, Color frame, Color bars,
          int seed, float in = .13f) {
    const float F = .045f, mid = lerp(z0, z1, float(down) / float(up + down));
    pane(s, y0, y1, z0, z1, -in - .05f, seed);
    for (int e = 0; e < 2; e++) rail(s, e ? y1 - F : y0, e ? y1 : y0 + F, z0, z1, -in - .06f, -in + .02f, frame);
    rail(s, y0, y1, z1 - F, z1, -in - .06f, -in + .02f, frame);
    rail(s, y0, y1, z0, z0 + F * 1.3f, -in - .06f, -in + .02f, frame);
    rail(s, y0, y1, mid - .025f, mid + .025f, -in - .055f, -in + .01f, frame);
    const float a = y0 + F, b = y1 - F;
    for (int h = 0; h < 2; h++) {
        const float x = h ? -in - .012f : -in - .035f, lo = h ? mid : z0 + F, hi = h ? z1 - F : mid;
        const int rows = h ? up : down;
        for (int k = 1; k < cols; k++) {
            const float y = lerp(a, b, float(k) / float(cols));
            rail(s, y - .009f, y + .009f, lo, hi, x - .012f, x + .008f, bars);
        }
        for (int k = 1; k < rows; k++) {
            const float z = lerp(lo, hi, float(k) / float(rows));
            rail(s, a, b, z - .009f, z + .009f, x - .012f, x + .006f, bars);
        }
    }
}
void planks(const Site& s, float y0, float y1, float z0, float z1, int n, Color c, float in, Rng& g) {
    // a door of upright boards, two leaves
    const float mid = (y0 + y1) / 2;
    for (int k = 0; k < n; k++) {
        const float a = lerp(y0, y1, float(k) / float(n)), b = lerp(y0, y1, float(k + 1) / float(n));
        rail(s, a + .004f, b - .004f, z0, z1, -in - .05f, -in, c.scale(g.range(.9f, 1.06f)));
        rail(s, a - .006f, a + .006f, z0, z1, -in - .05f, -in - .012f, c.scale(.5f), M_PLAIN);
    }
    rail(s, mid - .02f, mid + .02f, z0, z1, -in - .02f, -in + .014f, c.scale(.94f));
    rail(s, y0, y1, z0, z0 + .16f, -in - .02f, -in + .012f, c.scale(.92f));
}

// The tower --------------------------------------------------------------------------------------------------------
constexpr float WALL = 9.5f, PLINTH = .59f, FLOOR = 1.55f;

void shelf(const Front& f, float a, float b) {  // two stones that carry the shelf under an upper window
    for (float y : {a + .28f, b - .3f}) {
        const std::vector<vec2> side = {{.34f, 6.74f}, {.33f, 6.64f}, {.24f, 6.56f}, {.13f, 6.48f}, {.06f, 6.42f}};
        for (size_t k = 0; k + 1 < side.size(); k++) {
            const Ring lo = {{-.05f, y - .1f}, {side[k + 1].x, y - .1f}, {side[k + 1].x, y + .1f}, {-.05f, y + .1f}},
                       hi = {{-.05f, y - .1f}, {side[k].x, y - .1f}, {side[k].x, y + .1f}, {-.05f, y + .1f}};
            f.s.loft(lo, side[k + 1].y, hi, side[k].y, M_GRANITE, PALE.scale(.86f), false, k + 2 == side.size());
        }
    }
}
void westSide(const Face& w, Rng& g) {
    const Site& s = w.s;
    Front f{s, {}};
    // door with its frame, two courses of long stones above it
    const float d0 = 2.27f, d1 = 3.44f, top = 2.43f;
    f.hewn(block(d0 - .24f, d0, -.2f, top), .05f, PALE.scale(.97f));
    f.hewn(block(d1, d1 + .23f, -.2f, top), .05f, PALE);
    f.hewn(block(d0 - .24f, d1 + .23f, top + .004f, top + .24f), .05f, PALE.scale(1.02f));
    f.hewn(block(d0, d1, -.2f, .07f), .09f, PALE.scale(.88f));
    f.hewn(block(1.94f, 3.72f, 2.68f, 2.95f), .012f, PALE.scale(.93f), .02f);
    f.hewn(block(1.96f, 2.9f, 2.97f, 3.42f), .01f, PALE.scale(.98f), .02f);
    f.hewn(block(2.92f, 3.88f, 2.97f, 3.42f), .014f, PALE.scale(.9f), .02f);
    f.hole(block(d0, d1, 0, top));
    planks(s, d0, d1, .07f, top, 6, TEAL, .13f, g);
    for (int k = 0; k < 16; k++) {  // paint has come off where hands and feet touch it
        const float y = d0 + .12f + g.f() * (d1 - d0 - .24f), z = .3f + g.f() * g.f() * 1.3f, r = g.range(.02f, .06f);
        Ring q;
        for (int i = 0; i < 7; i++) {
            const float a = 2 * PI * float(i) / 7, e = r * g.range(.5f, 1.2f);
            q.push_back({y + e * .6f * std::cos(a), z + e * 1.8f * std::sin(a)});
        }
        stoneSlab(s, q, -.13f, -.126f, Color(196, 204, 198), 0, false);
    }
    plainLetters(s.m, "120", s.P(.054f, 2.78f, top + .08f), s.D(0, 1), {0, 1, 0}, .09f, Color(70, 64, 54));
    // window with a flat arch under a curved brow that carries a row of tiles
    const float a0 = 2.32f, a1 = 3.43f, z0 = 3.955f, sp = 5.29f, cr = 5.53f;
    f.hewn(block(a0 - .27f, a0, 3.62f, sp), .04f, PALE.scale(.98f));
    f.hewn(block(a1, a1 + .27f, 3.62f, sp), .04f, PALE);
    f.hewn(block(a0 + .002f, a1 - .002f, z0 - .21f, z0), .055f, PALE.scale(.95f));
    {
        Ring lintel;
        for (int k = 0; k <= 12; k++) {
            const float y = lerp(a0, a1, float(k) / 12);
            lintel.push_back({y, bow(y, a0, a1, sp, cr)});
        }
        lintel.push_back({a1 + .27f, sp + .004f});
        for (int k = 0; k <= 12; k++) {
            const float y = lerp(a1 + .27f, a0 - .27f, float(k) / 12);
            lintel.push_back({y, bow(y, a0 - .27f, a1 + .27f, 5.7f, 5.88f)});
        }
        lintel.push_back({a0 - .27f, sp + .004f});
        f.hewn(lintel, .04f, PALE.scale(1.01f), 0);
        const float b0 = 1.8f, b1 = 3.95f;
        for (int k = 0; k < 14; k++) {
            const float u0 = lerp(b0, b1, float(k) / 14), u1 = lerp(b0, b1, float(k + 1) / 14);
            auto line = [&](float y) { return bow(y, b0, b1, 5.72f, 5.95f); };
            const float lo[] = {0, .05f, .1f}, out[] = {.09f, .19f};
            for (int e = 0; e < 2; e++) {
                Ring q = {{u0, line(u0) + lo[e]},
                          {u1, line(u1) + lo[e]},
                          {u1, line(u1) + lo[e + 1]},
                          {u0, line(u0) + lo[e + 1]}};
                stoneSlab(s, q, -.02f, out[e], PALE.scale(e ? .9f : .82f), 0, false);
            }
            if (k == 0) {
                Ring q;
                for (int i = 0; i <= 14; i++)
                    q.push_back({lerp(b0, b1, float(i) / 14), line(lerp(b0, b1, float(i) / 14)) - .01f});
                for (int i = 14; i >= 0; i--)
                    q.push_back({lerp(b0, b1, float(i) / 14), line(lerp(b0, b1, float(i) / 14)) + .17f});
                f.hole(q);
            }
        }
        for (int k = 0; k < 13; k++) {
            const float y = lerp(b0 + .07f, b1 - .07f, float(k) / 12), z = bow(y, b0, b1, 5.72f, 5.95f) + .12f;
            s.bar(s.P(-.04f, y, z + .03f), s.P(.24f, y, z), .085f, .078f, 8, M_BRICK,
                  Color(150, 112, 84).scale(g.range(.8f, 1.12f)), true);
        }
    }
    f.hole(bowed(a0, a1, z0, sp, cr));
    pane(s, a0, a1, z0, cr, -.17f, 3);
    {  // a light over two leaves, all in small panes
        const float mid = (a0 + a1) / 2, over = 5.0f, F = .05f;
        for (int e = 0; e < 2; e++) rail(s, e ? a1 - F : a0, e ? a1 : a0 + F, z0, sp + .02f, -.19f, -.09f, GREEN);
        for (int k = 0; k < 12; k++) {
            const float u0 = lerp(a0, a1, float(k) / 12), u1 = lerp(a0, a1, float(k + 1) / 12);
            Ring q = {{u0, bow(u0, a0, a1, sp, cr) - F},
                      {u1, bow(u1, a0, a1, sp, cr) - F},
                      {u1, bow(u1, a0, a1, sp, cr)},
                      {u0, bow(u0, a0, a1, sp, cr)}};
            stoneSlab(s, q, -.19f, -.09f, GREEN, 0, false);
        }
        rail(s, a0, a1, over - .04f, over + .04f, -.18f, -.08f, GREEN);
        rail(s, a0, a1, z0, z0 + .07f, -.18f, -.1f, GREEN);
        rail(s, mid - .045f, mid + .045f, z0, over, -.18f, -.085f, GREEN);
        for (int k = 1; k < 4; k++) {
            const float y = lerp(a0, a1, float(k) / 4);
            rail(s, y - .012f, y + .012f, over, bow(y, a0, a1, sp, cr), -.17f, -.125f, GREEN);
        }
        for (int e = 0; e < 2; e++) {
            const float u0 = e ? mid + .045f : a0 + F, u1 = e ? a1 - F : mid - .045f;
            for (float y : {u0 + .02f, (u0 * 2 + u1) / 3, (u0 + 2 * u1) / 3, u1 - .02f})
                rail(s, y - .011f, y + .011f, z0, over, -.17f, -.135f, GREEN.scale(1.1f));
            for (int k = 1; k < 4; k++) {
                const float z = lerp(z0 + .07f, over - .04f, float(k) / 4);
                rail(s, u0, u1, z - .01f, z + .01f, -.17f, -.137f, GREEN.scale(1.1f));
            }
        }
    }
    // the small window with its lead lattice
    eared(f, 5.62f, 6.1f, 5.82f, 6.4f, .27f, .1f, .12f);
    pane(s, 5.62f, 6.1f, 5.82f, 6.4f, -.15f, 5);
    for (int e = 0; e < 4; e++) {
        const bool up = e & 1;
        if (e < 2) rail(s, up ? 6.06f : 5.62f, up ? 6.1f : 5.66f, 5.82f, 6.4f, -.16f, -.1f, GREEN);
        else rail(s, 5.62f, 6.1f, up ? 6.36f : 5.82f, up ? 6.4f : 5.86f, -.16f, -.1f, GREEN);
    }
    for (int e = -1; e <= 1; e++)
        for (float o : {-1.f, 1.f}) {
            const float y0 = 5.86f + float(e) * .22f - .27f * o, y1 = y0 + .54f * o;
            vec2 a(y0, 5.84f), b(y1, 6.38f);
            for (vec2* p : {&a, &b})
                if (p->x < 5.66f || p->x > 6.06f) {
                    const vec2 q = p == &a ? b : a;
                    const float edge = p->x < 5.66f ? 5.66f : 6.06f, t = (edge - q.x) / (p->x - q.x);
                    *p = q + (*p - q) * clampv(t, 0.f, 1.f);
                }
            s.bar(s.P(-.13f, a.x, a.y), s.P(-.13f, b.x, b.y), .007f, .007f, 5, M_STEEL, Color(188, 194, 188));
        }
    // the porch seen from the street: an arch over a parapet with a sunk panel, a sill that stands out
    const Ring gap = arch(5.13f, 6.42f, 2.365f, 3.215f, 3.86f);
    f.hole(gap);
    f.hewn(block(4.89f, 5.128f, 2.37f, 3.215f), .045f, PALE.scale(.96f));
    f.hewn(block(6.422f, 6.66f, 2.37f, 3.215f), .045f, PALE.scale(.92f));
    for (int k = 0; k < 7; k++) {  // the stones of the arch, the middle one stands out
        const float t0 = PI * (float(k) / 7), t1 = PI * (float(k + 1) / 7);
        Ring q;
        const float mid = 5.775f, r = .645f, R = .885f;
        for (int i = 0; i <= 4; i++) {
            const float a = lerp(t0, t1, float(i) / 4);
            q.push_back({mid + r * std::cos(a), 3.219f + r * std::sin(a)});
        }
        for (int i = 4; i >= 0; i--) {
            const float a = lerp(t0, t1, float(i) / 4);
            q.push_back({mid + R * std::cos(a), 3.219f + R * std::sin(a)});
        }
        if (k == 3) continue;
        f.hewn(q, .045f, PALE.scale(g.range(.92f, 1.02f)), .006f);
    }
    f.hewn({{5.63f, 3.81f}, {5.92f, 3.81f}, {5.98f, 4.4f}, {5.57f, 4.4f}}, .075f, PALE.scale(1.02f), .012f);
    f.hewn(block(4.89f, 6.66f, 1.49f, 2.363f), .03f, PALE.scale(.94f), .01f);
    {
        const float a = 5.13f, b = 6.42f, lo = 1.71f, hi = 2.16f, c = .07f;
        const Ring q = {{a + c, lo}, {b - c, lo}, {b - c, lo + c}, {b, lo + c}, {b, hi - c}, {b - c, hi - c},
                        {b - c, hi}, {a + c, hi}, {a + c, hi - c}, {a, hi - c}, {a, lo + c}, {a + c, lo + c}};
        stoneSlab(s, q, .02f, .055f, PALE, .008f, false);
    }
    f.hewn(block(4.8f, 6.82f, 1.3f, 1.48f), .13f, PALE.scale(.9f), .02f);
    stoneSlab(s, block(4.84f, 6.78f, 1.22f, 1.3f), -.05f, .07f, PALE.scale(.8f), 0, false);
    // the window at the corner and what carries it
    sash(s, .32f, 1.33f, 7.63f, 9.0f, 5, 3, 3, OLDGREEN, WORN, 1);
    f.hole(block(-.05f, 1.56f, 7.2f, 9.27f));
    f.hewn(block(1.334f, 1.56f, 7.22f, 9.0f), .035f, PALE);
    f.hole(block(-.05f, 1.66f, 6.42f, 7.2f));
    shelf(f, 0, 1.63f);
    quoins(f, 0, true, true, PLINTH, 6.4f, g);
    quoins(f, w.L, false, false, 3.1f, WALL, g);
    f.fill(block(0, w.L, PLINTH - .02f, WALL + .05f), .3f, 0, g);
    // plate with the name of the square
    s.box(.02f, .27f, .02f, .225f, 3.48f, 3.73f, M_PLASTER, Color(236, 234, 226), true, true);
    plainLetters(s.m, "PRAÇA DO", s.P(.043f, .135f, 3.63f), s.D(0, 1), {0, 1, 0}, .052f, Color(96, 96, 92));
    plainLetters(s.m, "MUNICÍPIO", s.P(.043f, .12f, 3.53f), s.D(0, 1), {0, 1, 0}, .052f, Color(96, 96, 92));
}

void northSide(const Face& w, Rng& g) {
    const Site& s = w.s;
    const float L = w.L;
    Front f{s, {}};
    sash(s, L - 1.2f, L - .32f, 7.63f, 9.0f, 5, 3, 3, OLDGREEN, WORN, 2);
    f.hole(block(L - 1.45f, L + .05f, 7.2f, 9.27f));
    f.hewn(block(L - 1.45f, L - 1.204f, 7.22f, 9.0f), .035f, PALE.scale(.94f));
    f.hole(block(L - 1.66f, L + .05f, 6.42f, 7.2f));
    shelf(f, L - 1.63f, L);
    eared(f, 1.63f, 2.58f, 7.67f, 9.1f, .22f, .2f, .16f);
    sash(s, 1.63f, 2.58f, 7.67f, 9.1f, 4, 3, 3, GREEN, GREEN.scale(1.15f), 4);
    // flat arch in the middle storey
    const float a0 = 3.49f, a1 = 4.5f, z0 = 4.04f, sp = 5.36f, cr = 5.62f;
    f.hewn(block(a0 - .24f, a0, 3.7f, sp), .035f, PALE.scale(.96f));
    f.hewn(block(a1, a1 + .24f, 3.7f, sp), .035f, PALE.scale(.9f));
    f.hewn(block(a0 + .002f, a1 - .002f, z0 - .2f, z0), .045f, PALE.scale(.92f));
    {
        Ring q;
        for (int k = 0; k <= 12; k++) {
            const float y = lerp(a0, a1, float(k) / 12);
            q.push_back({y, bow(y, a0, a1, sp, cr)});
        }
        q.push_back({a1 + .24f, sp + .004f});
        for (int k = 0; k <= 12; k++) {
            const float y = lerp(a1 + .24f, a0 - .24f, float(k) / 12);
            q.push_back({y, bow(y, a0 - .24f, a1 + .24f, sp + .16f, cr + .26f)});
        }
        q.push_back({a0 - .24f, sp + .004f});
        f.hewn(q, .035f, PALE, 0);
    }
    f.hole(bowed(a0, a1, z0, sp, cr));
    pane(s, a0, a1, z0, cr, -.17f, 6);
    for (int k = 0; k <= 4; k++) {
        const float y = lerp(a0 + .02f, a1 - .02f, float(k) / 4), r = k % 4 == 0 ? .025f : k == 2 ? .035f : .01f;
        rail(s, y - r, y + r, z0, bow(y, a0, a1, sp, cr), -.18f, -.12f, GREEN);
    }
    for (int k = 0; k <= 5; k++) {
        const float z = lerp(z0 + .02f, 5.1f, float(k) / 5), r = k == 0 || k == 5 ? .03f : .01f;
        rail(s, a0, a1, z - r, z + r, -.18f, -.125f, GREEN);
    }
    eared(f, 5.42f, 6.29f, 1.1f, 2.45f, .22f, .2f, 0);
    sash(s, 5.42f, 6.29f, 1.1f, 2.45f, 4, 4, 4, GREEN, GREEN.scale(1.15f), 5);
    quoins(f, L, false, false, PLINTH, 6.4f, g);
    quoins(f, 0, true, true, 3.7f, WALL, g);
    f.fill(block(0, L, PLINTH - .02f, WALL + .05f), .34f, .15f, g);
}

void southSide(const Face& w, Rng& g) {
    const Site& s = w.s;
    Front f{s, {}};
    eared(f, .38f, 1.3f, 7.57f, 8.93f, .19f, .2f, .16f);
    sash(s, .38f, 1.3f, 7.57f, 8.93f, 5, 3, 3, OLDGREEN, WORN, 7);
    f.hole(block(0, 1.66f, 6.4f, 7.0f));
    for (int k = 0; k < 3; k++) {
        const float out[] = {.16f, .3f, .42f}, up[] = {6.72f, 6.79f, 6.86f, 6.96f};
        s.box(out[k] / 2 - .02f, .83f, out[k] / 2 + .02f, .7f + .04f * float(k), up[k], up[k + 1], M_GRANITE,
              PALE.scale(k == 1 ? .82f : .92f), true, true);
    }
    shelf(f, .05f, 1.62f);
    f.hewn(block(0, 1.78f, 6.98f, 7.2f), .02f, PALE.scale(.92f), .015f);
    // the arch over the stair
    const Ring gap = arch(.22f, 1.5f, FLOOR, 3.17f, 3.83f);
    f.hole(gap);
    f.hewn(block(.01f, .218f, .5f, 3.17f), .03f, PALE.scale(.95f));
    f.hewn(block(1.502f, 1.7f, .5f, 3.17f), .03f, PALE.scale(.98f));
    for (int k = 0; k < 7; k++) {
        if (k == 3) continue;
        const float t0 = PI * (float(k) / 7), t1 = PI * (float(k + 1) / 7);
        Ring q;
        for (int i = 0; i <= 4; i++) {
            const float a = lerp(t0, t1, float(i) / 4);
            q.push_back({.86f + .64f * std::cos(a), 3.174f + .656f * std::sin(a)});
        }
        for (int i = 4; i >= 0; i--) {
            const float a = lerp(t0, t1, float(i) / 4);
            q.push_back({.86f + .85f * std::cos(a), 3.174f + .92f * std::sin(a)});
        }
        for (vec2& p : q) p.x = std::max(p.x, .01f);
        f.hewn(q, .03f, PALE.scale(g.range(.92f, 1.02f)), .005f);
    }
    f.hewn({{.75f, 3.78f}, {.97f, 3.78f}, {1.04f, 4.42f}, {.68f, 4.42f}}, .07f, PALE, .012f);
    quoins(f, 0, true, true, 4.5f, WALL, g);
    quoins(f, w.L, false, false, 5.4f, WALL, g);
    f.fill({{0, PLINTH}, {2.1f, PLINTH}, {2.1f, 4.9f}, {w.L, 4.9f}, {w.L, WALL + .05f}, {0, WALL + .05f}}, .3f, 0, g);
}

void eastSide(const Face& w) {  // plastered, seen only from the lane behind the chapel
    const Site& s = w.s;
    const float win[3][4] = {{2.97f, 3.84f, 7.6f, 9.1f}, {1.16f, 1.67f, 8.0f, 9.0f}, {4.8f, 5.32f, 4.04f, 5.35f}};
    Paths holes;
    for (auto& k : win) {
        const Ring q = block(k[0], k[1], k[2], k[3]);
        holes.push_back(path(q));
        lining(s, q, -.2f, 0, M_PLASTER, LIME);
        sash(s, k[0], k[1], k[2], k[3], k[1] - k[0] > .6f ? 4 : 2, 3, 3, GREEN, GREEN.scale(1.15f), 9);
        for (int e = 0; e < 4; e++) {  // a thin frame of stone
            const float a = .12f;
            const Ring b = e == 0   ? block(k[0] - a, k[0], k[2] - a, k[3] + a)
                           : e == 1 ? block(k[1], k[1] + a, k[2] - a, k[3] + a)
                           : e == 2 ? block(k[0], k[1], k[3], k[3] + a)
                                    : block(k[0], k[1], k[2] - a, k[2]);
            stoneSlab(s, b, -.05f, .02f, PALE, 0, false);
        }
    }
    sheet(s, subtract({path(block(0, w.L, -.5f, WALL + .1f))}, holes), 0, 1, M_PLASTER, LIME);
}

// The room behind the two arches: white walls over a dark skirting, boards above.
void porchRoom(const Site& s) {
    const float near = -.48f, far = -2.45f, y0 = 4.72f, y1 = 6.82f, top = 4.12f;
    const Color wall(156, 154, 148), dark(92, 91, 88), wood(58, 46, 36);
    auto inner = [&](vec2 a, vec2 b, const Paths& holes, float z0, float z1, Color c, float off) {
        const Wall q(s.at(a.x, a.y), s.at(b.x, b.y));  // seen from within: the outside lies to its left
        Paths p = {path(block(0, q.L, z0, z1))};
        if (!holes.empty()) p = subtract(p, holes);
        for (const Poly& e : toPolys(p)) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(e, v, ix);
            const uint32_t k = uint32_t(s.m.v.size());
            for (vec2 u : v) s.m.vert(q.P(u.x, s.z + u.y, off), q.N(), M_PLASTER, u.x, u.y, c);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const bool turn = cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0;
                s.m.tri(k + ix[i], k + ix[i + (turn ? 2 : 1)], k + ix[i + (turn ? 1 : 2)]);
            }
        }
    };
    // north, east, south and west wall in turn
    const vec2 a(near, y0), b(far, y0), c(far, y1), d(near, y1);
    inner(a, b, {}, FLOOR, top, wall, 0), inner(a, b, {}, FLOOR, 2.02f, dark, .015f);
    inner(b, c, {}, FLOOR, top, wall.scale(.4f), 0), inner(b, c, {}, FLOOR, 2.02f, dark.scale(.7f), .015f);
    const float mid = length(c - d) - (.86f + near);
    inner(c, d, {path(arch(mid - .64f, mid + .64f, FLOOR, 3.17f, 3.83f))}, FLOOR, top, wall.scale(.45f), 0);
    inner(d, a, {path(arch(y1 - 6.42f, y1 - 5.13f, 2.365f, 3.215f, 3.86f))}, FLOOR, top, wall.scale(.7f), 0);
    s.solid({{near + .1f, y0 - .1f}, {near + .1f, y1 + .5f}, {far - .1f, y1 + .5f}, {far - .1f, y0 - .1f}}, FLOOR - .2f,
            FLOOR, M_GRANITE, PALE.scale(.62f), true);
    s.box((near + far) / 2, (y0 + y1) / 2, (near - far) / 2, (y1 - y0) / 2, top, top + .05f, M_WOOD, wood, false, true);
    for (int k = 1; k < 8; k++) {
        const float x = lerp(near, far, float(k) / 8);
        s.box(x, (y0 + y1) / 2, .008f, (y1 - y0) / 2, top - .006f, top + .01f, M_PLAIN, wood.scale(.4f), false, true);
    }
    s.box(far + .36f, 6.2f, .36f, .62f, FLOOR, FLOOR + .19f, M_GRANITE, PALE.scale(.84f), true);  // on into the house
    for (int k = 0; k < 3; k++)
        s.box(-1.5f, y0 + .012f, .13f, .014f, 2.98f + .07f * float(k), 3.01f + .07f * float(k), M_PLAIN,
              Color(48, 46, 44), true, true);
    lining(s, arch(5.13f, 6.42f, 2.365f, 3.215f, 3.86f), near, -.19f, M_GRANITE, PALE.scale(.86f));
}

// Eight steps, a scroll of stone beside them.
void stair(const Site& s, Rng& g) {
    const float front[] = {.28f, .57f, .86f, 1.12f, 1.38f, 1.64f, 1.93f},
                top[] = {1.35f, 1.15f, .95f, .75f, .55f, .36f, .17f},
                left[] = {.3f, .3f, .3f, .3f, -.02f, -.64f, -1.07f};
    for (int k = 6; k >= 0; k--) {
        const float x1 = front[k], y0 = left[k], y1 = 1.84f;
        const Color c = PALE.scale(g.range(.74f, .86f));
        s.solid({{-.02f, y0 + .03f}, {x1 - .035f, y0 + .03f}, {x1 - .035f, y1}, {-.02f, y1}}, -.4f, top[k] - .055f,
                M_GRANITE, MOSS.scale(.86f), false);
        const Ring lo = {{-.02f, y0}, {x1, y0}, {x1, y1}, {-.02f, y1}},
                   hi = {{-.02f, y0 + .012f}, {x1 - .014f, y0 + .012f}, {x1 - .014f, y1}, {-.02f, y1}};
        s.solid(lo, top[k] - .055f, top[k] - .012f, M_GRANITE, c, false, true);
        s.loft(lo, top[k] - .012f, hi, top[k], M_GRANITE, c, true);
    }
    // the rail: a wall that sweeps down to two curls, seen from the street
    const Site e(s.m, s.at(0, .13f), std::atan2(-s.r.x, -s.r.y) * 180 / PI, s.z, true);
    const vec2 line[] = {{0, 2.0f},    {.12f, 1.93f}, {.26f, 1.78f}, {.42f, 1.64f}, {.6f, 1.56f},
                         {.78f, 1.5f}, {.9f, 1.36f},  {.96f, 1.16f}, {1.06f, 1.0f}, {1.2f, .96f},
                         {1.36f, .9f}, {1.46f, .75f}, {1.44f, .6f},  {1.34f, .5f}};
    Ring q = {{0, .3f}};
    q.push_back({1.34f, .3f});
    for (int k = 13; k >= 0; k--) q.push_back(line[k]);
    stoneSlab(e, q, -.25f, 0, MOSS, .02f, true);
    for (int k = 0; k + 1 < 14; k++)  // its rounded top
        e.bar(e.P(-.125f, line[k].x, line[k].y), e.P(-.125f, line[k + 1].x, line[k + 1].y), .15f, .15f, 12, M_GRANITE,
              MOSS.scale(1.12f), true);
    auto curl = [&](float y, float z, float r) {
        for (int side = 0; side < 2; side++) {
            const float x0 = side ? -.27f : -.1f, x1 = side ? -.31f : .06f;
            s.m.tube(e.P(x0, y, z), e.P(x1, y, z), r, r * .97f, 22, M_GRANITE, MOSS.scale(1.05f), true);
            vec2 last;
            for (int k = 0; k <= 34; k++) {
                const float a = float(k) / 34 * 2.1f * 2 * PI, rr = r * (.86f - .72f * float(k) / 34);
                const vec2 p(y + rr * std::cos(a), z + rr * std::sin(a));
                if (k)
                    s.m.tube(e.P(x1, last.x, last.y), e.P(x1, p.x, p.y), r * .085f, r * .085f, 6, M_GRANITE,
                             MOSS.scale(1.16f));
                last = p;
            }
        }
        s.m.tube(e.P(-.31f, y, z), e.P(.06f, y, z), r, r, 24, M_GRANITE, MOSS.scale(1.02f));
    };
    curl(.8f, 1.4f, .14f);
    curl(1.24f, .8f, .245f);
}

// Set askew against the corner, with a sloping top.
void buttress(const Site& s, float L) {
    auto ring = [&](std::initializer_list<vec2> p) {
        Ring q;
        for (vec2 e : p) q.push_back({e.x, L + e.y});
        return q;
    };
    const Color c = MOSS.scale(1.08f);
    const Ring foot = ring({{-.1f, -.6f}, {.99f, .06f}, {.67f, .5f}, {-.1f, .1f}}),
               knee = ring({{-.1f, -.54f}, {.88f, .05f}, {.6f, .42f}, {-.1f, .04f}}),
               body = ring({{-.1f, -.5f}, {.78f, .01f}, {.51f, .31f}, {-.1f, -.02f}});
    s.loft(foot, -.35f, foot, .6f, M_GRANITE, c.scale(.86f), true);
    s.loft(knee, .6f, knee, 1.05f, M_GRANITE, c.scale(.94f), true);
    const float z[4] = {4.47f, 3.56f, 3.56f, 4.47f};
    for (int k = 0; k < 4; k++) {
        const vec2 a = body[size_t(k)], b = body[size_t((k + 1) & 3)];
        const vec2 d = normalize(b - a);
        const vec3 A = s.P(a.x, a.y, 1.05f), B = s.P(b.x, b.y, 1.05f), C = s.P(b.x, b.y, z[(k + 1) & 3]),
                   D = s.P(a.x, a.y, z[k]), N = s.D(d.y, -d.x);
        const float l = length(b - a);
        const uint32_t i = s.m.vert(A, N, M_GRANITE, 0, 1.05f, c);
        s.m.vert(B, N, M_GRANITE, l, 1.05f, c);
        s.m.vert(C, N, M_GRANITE, l, z[(k + 1) & 3], c);
        s.m.vert(D, N, M_GRANITE, 0, z[k], c);
        s.m.tri(i, i + 1, i + 2);
        s.m.tri(i, i + 2, i + 3);
    }
    for (float up = 1.05f; up < 3.5f; up += .5f) {
        Ring q = body;
        const vec2 mid = centroid(body);
        for (vec2& p : q) p = mid + (p - mid) * 1.008f;
        s.solid(q, up - .005f, up + .005f, M_PLAIN, JOINT, false);
    }
    // the slab on the slope
    const Ring cap = ring({{-.1f, -.62f}, {.9f, -.02f}, {.55f, .43f}, {-.1f, .08f}});
    const float lo[4] = {4.5f, 3.52f, 3.52f, 4.5f}, T = .17f;
    vec3 a[4], b[4];
    for (size_t k = 0; k < 4; k++) a[k] = s.P(cap[k].x, cap[k].y, lo[k]), b[k] = s.P(cap[k].x, cap[k].y, lo[k] + T);
    for (size_t k = 0; k < 4; k++) {
        const size_t j = (k + 1) & 3;
        s.m.quad(a[k], a[j], b[j], b[k], M_GRANITE, c.scale(1.04f));
    }
    s.m.quad(b[0], b[1], b[2], b[3], M_GRANITE, c.scale(1.1f));
    s.m.quad(a[3], a[2], a[1], a[0], M_GRANITE, c.scale(.7f));
}

// Stone cornice, soffit, tiles, hips, gutter and the four pinnacles.
void crown(Mesh& m, float z) {
    const vec2 mid = (NW + SW + SE + NE) / 4.f;
    const Face w = face(m, NW, SW, z);
    const Site s(m, mid, std::atan2(w.s.f.x, w.s.f.y) * 180 / PI, z, true);
    Ring t;
    for (vec2 p : {NW, SW, SE, NE}) t.push_back({dot(p - mid, s.f), dot(p - mid, s.r)});
    const float up[] = {WALL - .06f, WALL + .02f, WALL + .1f, WALL + .19f, WALL + .27f, WALL + .33f, WALL + .42f},
                out[] = {.03f, .05f, .1f, .19f, .31f, .38f, .38f};
    for (int k = 0; k < 6; k++)
        s.loft(Site::grown(t, out[k]), up[k], Site::grown(t, out[k + 1]), up[k + 1], M_GRANITE,
               PALE.scale(k > 3 ? .96f : .84f), false, k == 0);
    s.loft(Site::grown(t, .36f), WALL + .42f, Site::grown(t, .6f), WALL + .44f, M_WOOD, Color(96, 74, 58));
    const Ring e = Site::grown(t, .6f), b = Site::grown(t, -.28f);
    const float ze = WALL + .5f, zb = 10.43f, top = 13.78f;
    s.loft(e, WALL + .44f, e, ze, M_BRICK, TILE.scale(.7f));
    const vec3 C = s.P(0, 0, top);
    for (size_t k = 0; k < 4; k++) {
        const size_t j = (k + 1) & 3;
        const vec3 A0 = s.P(e[k].x, e[k].y, ze), B0 = s.P(e[j].x, e[j].y, ze), A1 = s.P(b[k].x, b[k].y, zb),
                   B1 = s.P(b[j].x, b[j].y, zb);
        roofTri(m, A0, B0, B1, TILE), roofTri(m, A0, B1, A1, TILE), roofTri(m, A1, B1, C, TILE);
        const vec2 o = perpR(normalize(e[j] - e[k]));
        eaveTiles(m, A0 + vec3(0, .03f, 0), B0 + vec3(0, .03f, 0), s.D(o.x, o.y), TILE);
        const int n = 13;  // tiles on the hips
        for (int i = 0; i < n; i++) {
            const vec3 P = mix(A1, C, float(i) / float(n)), Q = mix(A1, C, (float(i) + 1.1f) / float(n));
            m.tube(P + vec3(0, .03f, 0), Q + vec3(0, .01f, 0), .115f, .09f, 8, M_BRICK,
                   TILE.scale(.8f + .3f * hash2(i, int(k), 11)), true);
        }
        const vec3 down(0, -.05f, 0), g0 = A0 + s.D(o.x, o.y) * .05f + down, g1 = B0 + s.D(o.x, o.y) * .05f + down;
        m.tube(g0, g1, .062f, .062f, 9, M_STEEL, GUTTER);
        // a pinnacle at the corner
        const vec2 p = Site::grown(t, -.12f)[k];
        const Color old = MOSS.scale(1.06f);
        const std::vector<vec2> foot = {{.3f, 10.1f},  {.3f, 10.4f},   {.21f, 10.42f}, {.205f, 10.56f},
                                        {.25f, 10.6f}, {.25f, 10.64f}, {.16f, 10.7f},  {.095f, 10.78f},
                                        {.1f, 10.82f}, {.2f, 10.95f},  {.2f, 10.99f},  {.055f, 11.65f}};
        auto r = [&](float h) {
            const vec2 u = normalize(t[j] - t[k]) * h, v = perpL(u);
            return Ring{p - u - v, p + u - v, p + u + v, p - u + v};
        };
        for (size_t i = 0; i + 1 < foot.size(); i++)
            s.loft(r(foot[i].x), foot[i].y, r(foot[i + 1].x), foot[i + 1].y, M_GRANITE, old, i + 2 == foot.size());
        std::vector<vec2> ball;
        for (int i = 0; i <= 8; i++) {
            const float a = PI * float(i) / 8;
            ball.push_back({.082f * std::sin(a), 11.73f - .082f * std::cos(a)});
        }
        s.turned(p.x, p.y, ball, 14, M_GRANITE, old);
    }
    s.turned(0, 0, {{.13f, top - .05f}, {.1f, top + .05f}, {.05f, top + .1f}, {.06f, top + .17f}, {0, top + .24f}}, 10,
             M_BRICK, TILE.scale(.8f));
}
void downpipe(const Site& s, float y, float from, float to, Color c, float out = .1f) {
    s.bar(s.P(out, y, to), s.P(out, y, from), .042f, .042f, 9, M_STEEL, c);
    for (float z = to + .6f; z < from; z += 1.6f)
        s.bar(s.P(out, y, z), s.P(out, y, z + .05f), .052f, .052f, 9, M_STEEL, c.scale(.8f));
}

// The wing --------------------------------------------------------------------------------------------------------
void wing(Mesh& m, const World& world, float z, Rng& g) {
    const Face w = face(m, JOINT_N, JOINT_S, z);
    const Site& s = w.s;
    const float L = w.L;
    Front f{s, {}};
    const float up[6][2] = {{.88f, 1.8f},   {3.1f, 4.06f},   {5.62f, 6.58f},
                            {7.68f, 8.66f}, {11.2f, 12.18f}, {13.74f, 14.7f}};
    for (int k = 0; k < 6; k++) {
        const float a = up[k][0], b = up[k][1];
        eared(f, a, b, 3.96f, 5.23f, k == 5 ? .17f : .21f, .23f, .15f);
        const bool fresh = k < 2;
        sash(s, a, b, 3.96f, 5.23f, fresh ? 3 : 4, 2, 2, fresh ? GREEN : GREEN.scale(1.2f), fresh ? OLDGREEN : WORN,
             10 + k);
    }
    const float low[3][4] = {{.72f, 1.7f, 1.0f, 2.08f}, {7.67f, 8.66f, 1.0f, 2.1f}, {11.1f, 12.32f, .98f, 2.24f}};
    for (int k = 0; k < 3; k++) {
        eared(f, low[k][0], low[k][1], low[k][2], low[k][3], .2f, k ? .18f : .2f, k ? .3f : 0);
        sash(s, low[k][0], low[k][1], low[k][2], low[k][3], k == 2 ? 5 : 4, 2, 2, GREEN, GREEN.scale(1.12f), 20 + k);
    }
    const float door[3][3] = {{3.02f, 4.02f, 2.06f}, {5.54f, 6.62f, 2.08f}, {13.64f, 14.82f, 2.24f}};
    for (int k = 0; k < 3; k++) {
        const float a = door[k][0], b = door[k][1], t = door[k][2];
        f.hewn(block(a - .2f, a - .002f, -.2f, t), .035f, PALE.scale(.97f), .008f);
        f.hewn(block(b + .002f, b + .2f, -.2f, t), .035f, PALE, .008f);
        f.hewn(block(a - .2f, b + .2f, t + .004f, t + .23f), .035f, PALE.scale(1.01f), .008f);
        f.hewn(block(a, b, -.2f, .09f), .08f, PALE.scale(.86f), .012f);
        f.hole(block(a, b, 0, t));
        if (k == 0) planks(s, a, b, .09f, t, 6, GREEN.scale(1.05f), .12f, g);
        else if (k == 2) planks(s, a, b, .09f, t, 6, Color(104, 110, 70), .14f, g);
        else {  // glazed leaves over panels
            const float mid = (a + b) / 2;
            pane(s, a, b, .09f, t, -.17f, 31);
            for (int e = 0; e < 2; e++) {
                const float u0 = e ? mid : a, u1 = e ? b : mid;
                rail(s, u0, u0 + .1f, .09f, t, -.19f, -.12f, GREEN),
                    rail(s, u1 - .1f, u1, .09f, t, -.19f, -.12f, GREEN);
                rail(s, u0, u1, .09f, .3f, -.19f, -.12f, GREEN), rail(s, u0, u1, t - .1f, t, -.19f, -.12f, GREEN);
                rail(s, u0, u1, .66f, .8f, -.19f, -.12f, GREEN);
                rail(s, u0 + .1f, u1 - .1f, .3f, .66f, -.19f, -.15f, GREEN.scale(.92f));
                rail(s, u0 + .14f, u1 - .14f, .35f, .61f, -.17f, -.138f, GREEN.scale(1.06f));
                const float c = (u0 + u1) / 2;
                rail(s, c - .012f, c + .012f, .8f, t, -.18f, -.135f, GREEN);
                for (int i = 1; i < 4; i++) {
                    const float y = lerp(.8f, t - .1f, float(i) / 4);
                    rail(s, u0, u1, y - .012f, y + .012f, -.18f, -.135f, GREEN);
                }
            }
            s.turned(-.1f, mid + .06f, {{.0f, 1.02f}, {.03f, 1.03f}, {.03f, 1.07f}, {0, 1.08f}}, 9, M_ALLOY,
                     Color(196, 180, 120));
        }
    }
    {  // grey render along the foot
        Paths foot = subtract({path(block(-.3f, L, -.4f, .56f))}, f.taken);
        sheet(s, foot, .012f, 1, M_PLASTER, Color(176, 164, 142));
        for (const Poly& p : toPolys(foot))
            for (size_t i = 0; i < p.outer.size(); i++) {
                const vec2 a = p.outer[i], b = p.outer[(i + 1) % p.outer.size()];
                if (std::fabs(a.y - .56f) < .01f && std::fabs(b.y - .56f) < .01f)
                    s.m.quad(s.P(.012f, std::min(a.x, b.x), .56f), s.P(.012f, std::max(a.x, b.x), .56f),
                             s.P(-.04f, std::max(a.x, b.x), .56f), s.P(-.04f, std::min(a.x, b.x), .56f), {0, 1, 0},
                             M_PLASTER, Color(166, 154, 132), {0, 0}, {std::fabs(b.x - a.x), .05f});
            }
    }
    f.fill(block(-.3f, L, .54f, 5.45f), .47f, .82f, g);
    // eaves: a plain course, gutter, tiles
    s.box(.02f, L / 2, .1f, L / 2, 5.42f, 5.55f, M_GRANITE, PALE.scale(.86f), true, true);
    const float ez = 5.66f, eo = .38f, rz = 7.85f, ri = -5.7f;
    auto P = [&](float u, float in, float h) { return s.P(-in, u, h); };
    s.m.quad(P(0, 0, 5.55f), P(0, -eo, 5.6f), P(L + .1f, -eo, 5.6f), P(L + .1f, 0, 5.55f), s.D(0, 0, -1), M_WOOD,
             Color(92, 72, 56), {0, 0}, {.4f, L});
    m.tube(P(-.1f, -eo - .05f, 5.61f), P(L + .1f, -eo - .05f, 5.61f), .06f, .06f, 9, M_STEEL, Color(86, 122, 104));
    const Color red = TILE.scale(.95f);
    const float in1 = 10.7f, z1 = 5.78f, in2 = 13.3f, z2 = 4.88f;
    const vec3 A = P(-.3f, -eo, ez), B = P(L + .12f, -eo, ez), C = P(16.45f, -ri, rz), D = P(-.1f, -ri, rz);
    roofTri(m, A, B, C, red), roofTri(m, A, C, D, red);
    eaveTiles(m, P(0, -eo - .02f, ez + .02f), P(L + .1f, -eo - .02f, ez + .02f), s.D(1, 0), red);
    const vec3 E = P(17.0f, in1, z1), F = P(17.25f, in2, z2), G = P(10.0f, in2, z2), H = P(10.0f, in1, z1),
               N1 = P(-2.6f, in1, z1), N0 = P(-2.6f, 5.4f, z1);
    roofTri(m, D, C, E, red), roofTri(m, D, E, N1, red), roofTri(m, H, E, F, red), roofTri(m, H, F, G, red);
    roofTri(m, N0, N1, D, red);
    for (int k = 0; k < 40; k++) {  // ridge and hip
        const vec3 a = mix(D, C, float(k) / 40), b = mix(D, C, (float(k) + 1.08f) / 40);
        m.tube(a + vec3(0, .02f, 0), b, .11f, .095f, 7, M_BRICK, red.scale(.8f + .3f * hash2(k, 5, 3)), true);
        if (k < 14)
            m.tube(mix(N1, D, float(k) / 14) + vec3(0, .02f, 0), mix(N1, D, (float(k) + 1.08f) / 14), .11f, .095f, 7,
                   M_BRICK, red.scale(.8f + .3f * hash2(k, 6, 3)), true);
    }
    downpipe(s, 2.36f, 5.55f, .05f, Color(88, 122, 98), .08f);
    downpipe(s, L - .32f, 5.55f, .05f, Color(74, 110, 84), .08f);
    // the sides that only the garden sees: plaster, and the glazed room on posts
    const Ring o = manorOutline();
    for (size_t k = 3; k < 9; k++) {
        const Wall q(o[k], o[k + 1]);
        const float foot = std::min(world.ter.at(o[k]), world.ter.at(o[k + 1])) - .5f;
        const bool room = k == 7 || k == 8;
        const float top = k == 5 || k == 6 ? z + z2 + .05f : z + z1 - .05f;
        q.rect(m, 0, q.L, foot, room ? z + 4.1f : top, 0, M_PLASTER, LIME.scale(.96f));
        if (!room) continue;
        const float u0 = k == 7 ? q.L - 4.4f : 0, u1 = q.L;
        if (k == 7) q.rect(m, 0, u0, z + 4.1f, top, 0, M_PLASTER, LIME.scale(.96f));
        const Face v = face(m, q.at(u0), q.at(u1), z);
        q.slab(m, u0, u1, z + 4.05f, z + 4.16f, -.05f, .05f, M_PLASTER, LIME);
        q.slab(m, u0, u1, top - .16f, top, -.05f, .04f, M_WOOD, GREEN);
        const int n = std::max(1, int(v.L / 1.05f + .5f));
        for (int i = 0; i < n; i++) {
            const float a = v.L * float(i) / float(n), b = v.L * float(i + 1) / float(n);
            sash(v.s, a + .04f, b - .04f, 4.16f, top - z - .16f, 4, 2, 2, GREEN.scale(1.3f), GREEN.scale(1.4f), i,
                 .03f);
            rail(v.s, a - .05f, a + .05f, 4.1f, top - z - .1f, -.08f, .04f, LIME);
        }
    }
}

// The arched gate between the tower and the wall of the garden: two leaves of grey boards, a lattice above them.
void gate(Mesh& m, float z, Rng& g) {
    const Face w = face(m, GATE, NE, z);  // looked at from the street
    const Site& s = w.s;
    const float L = w.L, y0 = L - 2.86f, y1 = L - .5f, sp = 2.6f, cr = 3.36f;
    Front f{s, {}};
    const Ring gap = arch(y0, y1, -.2f, sp, cr);
    f.hole(gap);
    for (int k = 0; k < 9; k++) {
        const float t0 = PI * float(k) / 9, t1 = PI * float(k + 1) / 9, mid = (y0 + y1) / 2, r = (y1 - y0) / 2;
        Ring q;
        for (int i = 0; i <= 3; i++) {
            const float a = lerp(t0, t1, float(i) / 3);
            q.push_back({mid + r * std::cos(a), sp + (cr - sp) * std::sin(a)});
        }
        for (int i = 3; i >= 0; i--) {
            const float a = lerp(t0, t1, float(i) / 3);
            q.push_back({clampv(mid + (r + .34f) * std::cos(a), .01f, L - .01f), sp + (cr - sp + .36f) * std::sin(a)});
        }
        f.hewn(q, .03f, PALE.scale(g.range(.72f, .84f)), .012f, -.34f);
    }
    f.hewn(block(std::max(.01f, y0 - .3f), y0, -.2f, sp), .03f, PALE.scale(.78f), .014f, -.34f);
    f.hewn(block(y1, L - .01f, -.2f, sp), .03f, PALE.scale(.74f), .014f, -.34f);
    Ring wall = {{0, -.3f}, {L, -.3f}, {L, 3.6f}};
    for (int k = 0; k <= 8; k++) {
        const float t = float(k) / 8;
        wall.push_back({lerp(L - .1f, 0, t), 3.62f + .3f * std::sin(PI * t) - .3f * t});
    }
    f.fill(wall, .3f, 0, g);
    sheet(s, subtract({path(wall)}, {path(gap)}), -.4f, -1, M_RUBBLE, STONE.scale(.8f));
    for (size_t k = 2; k + 1 < wall.size(); k++) {  // its ridge, overgrown
        const vec2 a = wall[k], b = wall[k + 1];
        s.m.quad(s.P(.05f, b.x, b.y), s.P(.05f, a.x, a.y), s.P(-.45f, a.x, a.y), s.P(-.45f, b.x, b.y), M_ROCK,
                 Color(108, 104, 74));
    }
    lining(s, gap, -.4f, .0f, M_GRANITE, PALE.scale(.7f));
    const Color grey(120, 116, 104), sage(120, 134, 104);
    planks(s, y0, y1, -.05f, sp - .06f, 12, grey, .3f, g);
    rail(s, y0, y1, sp - .08f, sp + .04f, -.4f, -.26f, sage);
    const float mid = (y0 + y1) / 2, r = (y1 - y0) / 2;
    rail(s, mid - .04f, mid + .04f, sp, cr - .02f, -.38f, -.28f, sage);
    for (int o = -1; o <= 1; o += 2)
        for (int k = -14; k <= 14; k++) {  // laths crossing at an angle, cut by the arch
            const float x0 = mid + float(k) * .17f;
            auto in = [&](vec2 p) {
                const float u = (p.x - mid) / r, v = (p.y - sp) / (cr - sp);
                return p.y >= sp + .04f && u * u + v * v < .97f;
            };
            vec2 a, b;
            bool on = false;
            for (int i = 0; i <= 60; i++) {
                const float t = float(i) / 60;
                const vec2 p(x0 + float(o) * t * .52f, sp + .04f + t * (cr - sp));
                if (!in(p)) continue;
                if (!on) a = p;
                b = p, on = true;
            }
            if (on && length(b - a) > .05f)
                s.bar(s.P(-.34f + .01f * float(o), a.x, a.y), s.P(-.34f + .01f * float(o), b.x, b.y), .016f, .016f, 4,
                      M_WOOD, sage.scale(1.1f));
        }
}
}  // namespace

Ring manorOutline() {
    return {NW,
            SW,
            JOINT_N,
            JOINT_S,
            {26.15f, -40.15f},
            {34.22f, -44.91f},
            {37.18f, -38.56f},
            {34.78f, -37.44f},
            {40.03f, -26.16f},
            {35.81f, -23.94f},
            NE};
}

void meshManor(const World& w, const Building& b, Mesh& m) {
    const float z = w.ter.at({27.4f, -19.2f}) + .02f;
    Rng g(uint64_t(b.seed) + 120);
    const Face west = face(m, NW, SW, z), south = face(m, SW, SE, z), east = face(m, SE, NE, z),
               north = face(m, NE, NW, z);
    westSide(west, g);
    southSide(south, g);
    northSide(north, g);
    eastSide(east);
    // the foot of the tower: long smooth blocks
    for (const Face* f : {&west, &south, &north})
        for (float y = f == &west ? 0.f : 0.f; y < f->L - .05f;) {
            float e = std::min(f->L, y + g.range(1.2f, 1.75f));
            if (f == &south && y > 1.8f) break;
            if (f->L - e < .5f) e = f->L;
            const float a = y, c = e;
            y = e;
            for (vec2 k : f == &west ? std::vector<vec2>{{a, std::min(c, 2.03f)}, {std::max(a, 3.67f), c}}
                                     : std::vector<vec2>{{a, c}})
                if (k.y - k.x > .05f)
                    stoneSlab(f->s, block(k.x + .003f, k.y - .003f, -.45f, PLINTH), -.1f, .06f,
                              PALE.scale(g.range(.84f, .94f)), .012f, false);
        }
    {  // post, sill, lintel and shelf of the window at the corner go round it
        const Site& s = west.s;
        const vec2 d = north.s.r * -1.f, n = north.s.f;
        auto at = [&](vec2 p) { return vec2(dot(p - NW, s.f), dot(p - NW, s.r)); };
        const vec2 wn = s.f, wd = s.r;
        auto elbow = [&](float along, float out) {  // from the end on the west side round the corner
            // the outer corner lies where both faces, moved outwards, meet
            const float c = dot(wn, n);
            const vec2 q = NW + (wn * (out - c * out) + n * (out - c * out)) / std::max(.2f, 1 - c * c);
            Ring r = {at(NW + wd * along),
                      at(NW + wd * along + wn * out),
                      at(q),
                      at(NW + d * along + n * out),
                      at(NW + d * along),
                      at(NW)};
            makeCCW(r);
            return r;
        };
        auto ring = [&](float along, float out, float z0, float z1, Color c, bool caps = true) {
            s.loft(elbow(along, out), z0, elbow(along, out), z1, M_GRANITE, c, caps, caps);
        };
        ring(1.63f, .07f, 6.42f, 6.6f, PALE.scale(.86f));
        ring(1.63f, .18f, 6.6f, 6.68f, PALE.scale(.84f));
        ring(1.65f, .32f, 6.68f, 6.76f, PALE.scale(.8f));
        ring(1.68f, .47f, 6.76f, 6.86f, PALE.scale(.94f));
        ring(1.7f, .5f, 6.86f, 6.95f, PALE);
        ring(1.56f, .02f, 6.95f, 7.25f, PALE.scale(.9f));
        ring(1.56f, .06f, 7.25f, 7.6f, PALE.scale(.97f));
        ring(1.56f, .035f, 9.0f, 9.27f, PALE.scale(1.01f));
        // the post, turned like a small pillar
        const vec2 mid = at(NW - wn * .15f + wd * .0f - n * .15f);
        const std::vector<vec2> post = {{.17f, 7.58f}, {.17f, 7.72f}, {.15f, 7.76f}, {.14f, 8.7f}, {.15f, 8.74f},
                                        {.17f, 8.8f},  {.17f, 8.88f}, {.2f, 8.95f},  {.2f, 9.02f}};
        for (size_t k = 0; k + 1 < post.size(); k++) {
            auto r = [&](float h) {
                return Ring{mid + vec2(-h, -h), mid + vec2(h, -h), mid + vec2(h, h), mid + vec2(-h, h)};
            };
            s.loft(r(post[k].x), post[k].y, r(post[k + 1].x), post[k + 1].y, M_GRANITE, PALE);
        }
    }
    porchRoom(west.s);
    stair(south.s, g);
    buttress(west.s, west.L);
    crown(m, z);
    downpipe(south.s, .07f, 9.55f, 4.0f, Color(188, 196, 192));
    downpipe(south.s, .07f, 4.0f, .1f, Color(96, 128, 96));
    downpipe(north.s, north.L - 1.76f, 9.6f, .1f, Color(44, 82, 66));
    wing(m, w, z, g);
    gate(m, z, g);
}
}  // namespace vv
