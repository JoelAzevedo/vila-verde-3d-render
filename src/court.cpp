// The courthouse, built one by one from its real fronts: outline from the aerial photo of 2025, openings, balconies and
// levels from ten street pictures of 2010, 2015, 2024 and 2026 (docs/DATA.md says how). The main block looks east over
// the square and turns a tower-like end with a tall grille to the avenue; a gallery on two columns stands beside it,
// and a wing runs west. Heights are metres above the sea, as in the survey.
#include "facade.h"
#include "figures.h"
#include "text.h"

namespace vv {

namespace {

// Places in the frame of the building: w metres west of its north-east corner, n metres north of its north front.
const vec2 CORNER(-8.75f, 61.25f), WEST(-.95476f, .29737f), NORTH(.29737f, .95476f);
vec2 at(float w, float n) { return CORNER + WEST * w + NORTH * n; }

const float FRONT = 43.1f, WIDE = 16.15f, TOWER = 8.3f, WING = 34.05f, BACK = 50.65f;
const float TERRACE = 81.28f,  // the pavement north of it, level, on five granite steps
    SILL = 82.35f,             // threshold of the main door
    FLOOR = 86.55f,            // upper storey
    HIGH = 91.55f,             // top of the walls towards the square
    MID = 90.35f,              // of the wing
    LOWER = 89.35f;            // of the gallery and the back

const Color STONE(228, 216, 204), PALE(238, 230, 220), DARK(196, 182, 166), LIME(243, 241, 236), INK(46, 44, 43),
    ROOF(136, 121, 108), JOINT(132, 120, 106);

// ---------------------------------------------------------------- the roofs: each block has planes that rise from its
// eaves, and where blocks run into each other the higher surface shows
struct Slope {
    vec2 g;
    float c;
    float z(vec2 p) const { return c + dot(g, p); }
};
struct Block {
    Ring r;
    std::vector<Slope> s;
};
// A slope that rises inwards from the wall through p whose outside is n; the eave lies `over` outside it at height z.
Slope slope(vec2 p, vec2 n, float over, float z, float pitch) { return {n * -pitch, z + pitch * (over + dot(p, n))}; }
// Where a - b is positive (or zero too, for ties).
Paths above(const Slope& a, const Slope& b, bool ties) {
    const vec2 g = a.g - b.g;
    const float c = a.c - b.c, l = length(g), R = 150;
    const vec2 mid = at(15, -25);
    if (l < 1e-5f) {
        if (c > 1e-3f || (ties && c > -1e-3f)) return {toPath(rectRing(mid, {1, 0}, R, R))};
        return {};
    }
    const vec2 n = g / l, p = mid - n * ((dot(g, mid) + c) / l);  // p on the line, n towards the higher side
    return {toPath(rectRing(p + n * R, n, R, R))};
}
struct Roofs {
    std::vector<Block> b;
    float top(vec2 p) const {
        float best = -1e9f;
        for (auto& k : b) {
            if (!inside(k.r, p)) continue;
            float z = 1e9f;
            for (auto& s : k.s) z = std::min(z, s.z(p));
            best = std::max(best, z);
        }
        return best;
    }
    void lay(Mesh& m) const {
        for (size_t i = 0; i < b.size(); i++)
            for (size_t j = 0; j < b[i].s.size(); j++) {
                const Slope& s = b[i].s[j];
                Paths p = {toPath(b[i].r)};
                for (size_t k = 0; k < b[i].s.size(); k++)
                    if (k != j) p = intersect(p, above(b[i].s[k], s, true));
                for (size_t o = 0; o < b.size() && !p.empty(); o++) {
                    if (o == i) continue;
                    Paths q = {toPath(b[o].r)};
                    for (auto& t : b[o].s) q = intersect(q, above(t, s, o < i));
                    p = subtract(p, q);
                }
                p = inflate(inflate(p, -.02f, true), .02f, true);  // no slivers along shared edges
                for (auto& q : toPolys(p)) plane(m, q, s);
            }
    }

private:
    void plane(Mesh& m, const Poly& q, const Slope& s) const {
        const vec3 N = normalize(vec3(-s.g.x, 1, s.g.y));
        const float steep = std::sqrt(1 + dot(s.g, s.g));
        const vec2 down = normalize(-s.g), side = perpL(down);
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(q, v, ix);
        const uint32_t f = uint32_t(m.v.size());
        for (vec2 p : v) m.vert(toWorld(p, s.z(p)), N, M_TILE, dot(p, side), -dot(p, down) * steep, ROOF);
        for (uint32_t i : ix) m.i.push_back(f + i);
        const Ring& r = q.outer;
        for (size_t i = 0; i < r.size(); i++) {
            const vec2 a = r[i], c = r[(i + 1) % r.size()];
            const float L = length(c - a);
            if (L < .3f) continue;
            const vec2 n = perpR((c - a) / L), mid = (a + c) * .5f;
            const float here = s.z(mid), out = top(mid + n * .06f), in = top(mid - n * .06f);
            if (out < here - .3f) {  // an eave: round tiles along it, the gutter board and the soffit behind
                if (std::fabs(s.z(a) - s.z(c)) > .02f) continue;
                eaveTiles(m, toWorld(a, here + .01f), toWorld(c, here + .01f), {n.x, 0, -n.y}, ROOF);
                const Wall w(a, c);
                w.slab(m, 0, L, here - .16f, here - .02f, -.5f, -.02f, M_PLASTER, PALE.scale(.8f));
            } else if (here > out + .012f && here > in + .012f)  // a ridge or a hip
                m.tube(toWorld(a, s.z(a) + .02f), toWorld(c, s.z(c) + .02f), .11f, .11f, 6, M_TILE, ROOF.scale(.96f));
        }
    }
};
Roofs roofs() {
    const float O = .56f, P = .45f, Q = .4f, ze = 92.38f, zl = 90.1f, zw = 91.1f;
    const vec2 E = -WEST, N = NORTH;
    auto rect = [](float w0, float w1, float n0, float n1) {
        Ring r = {at(w0, n0), at(w0, n1), at(w1, n1), at(w1, n0)};
        makeCCW(r);
        return r;
    };
    Roofs r;
    r.b.push_back({rect(-O, TOWER + O, -FRONT - O, O),  // the tall block along the square
                   {slope(at(0, 0), E, O, ze, P), slope(at(0, 0), N, O, ze, P), slope(at(TOWER, 0), WEST, O, ze, P),
                    slope(at(0, -FRONT), -N, O, ze, P)}});
    r.b.push_back({rect(-O, WIDE + O, -FRONT - O, O),  // its long back slope, down to the lower eaves
                   {slope(at(0, 0), E, O, ze, P), slope(at(0, 0), N, O, zl, P), slope(at(WIDE, 0), WEST, O, zl, P),
                    slope(at(0, -FRONT), -N, O, ze, P)}});
    r.b.push_back(
        {rect(1.46f - O, WIDE + O, -BACK - O, -FRONT + 9),  // the south end
         {slope(at(1.46f, 0), E, O, zl, P), slope(at(WIDE, 0), WEST, O, zl, P), slope(at(0, -BACK), -N, O, zl, P)}});
    r.b.push_back(
        {rect(WIDE - 11, WING + O, -19.15f - O, -5.85f + O),  // the wing
         {slope(at(0, -5.85f), N, O, zw, Q), slope(at(WING, 0), WEST, O, zw, Q), slope(at(0, -19.15f), -N, O, zw, Q)}});
    return r;
}

// ---------------------------------------------------------------- stone, iron and joinery
void frame(Mesh& m, const Wall& q, float c, float half, float z0, float z1, float side, float foot, float head,
           float out = .07f, Color col = STONE) {
    q.slab(m, c - half - side, c - half, z0 - foot, z1 + head, 0, out, M_GRANITE, col);
    q.slab(m, c + half, c + half + side, z0 - foot, z1 + head, 0, out, M_GRANITE, col);
    if (head > 0) q.slab(m, c - half, c + half, z1, z1 + head, 0, out, M_GRANITE, col);
    if (foot > 0) q.slab(m, c - half, c + half, z0 - foot, z0, 0, out + .02f, M_GRANITE, col);
}
void ledge(Mesh& m, const Wall& q, float u0, float u1, float z, float h, float out, Color col = PALE) {
    q.slab(m, u0 + out * .3f, u1 - out * .3f, z - h * .45f, z, 0, out * .55f, M_GRANITE, col.scale(.96f));
    q.slab(m, u0, u1, z, z + h, 0, out, M_GRANITE, col);
}
void flat(Mesh& m, vec3 a, vec3 b, float r = .009f) { m.tube(a, b, r, r, 4, M_STEEL, INK); }
// A scroll of flat iron: starts at p, turns by `turn` full circles and closes in.
void scroll(Mesh& m, const Wall& q, float u, float z, float out, float r, float from, float turn, float thick = .008f) {
    const int K = 14;
    vec3 last;
    for (int k = 0; k <= K; k++) {
        const float t = float(k) / K, a = from + turn * 2 * PI * t, R = r * (1 - .78f * t);
        const vec3 p = q.P(u + R * std::cos(a), z + R * std::sin(a), out);
        if (k) m.tube(last, p, thick, thick, 4, M_STEEL, INK);
        last = p;
    }
}
// Bars before a window, standing off the wall; the ones towards the square carry a crest of scrolls.
void grille(Mesh& m, const Wall& q, float c, float half, float z0, float z1, bool crest) {
    const float o = .17f, a = c - half - .05f, b = c + half + .05f, lo = z0 - .12f, hi = z1 + .07f;
    const int n = 7;
    for (int k = 0; k <= n; k++) {
        const float u = lerp(a, b, float(k) / n);
        flat(m, q.P(u, lo, o), q.P(u, hi, o), k % n ? .008f : .011f);
        if (k % n == 0)
            for (float z : {z0 + .02f, z1 - .06f}) flat(m, q.P(u, z, .05f), q.P(u, z, o), .011f);
    }
    for (float z : {z0 + .02f, z0 + .24f, z1 - .28f, z1 - .06f}) flat(m, q.P(a, z, o), q.P(b, z, o), .011f);
    if (!crest) return;
    scroll(m, q, c - .2f, hi + .1f, o, .12f, 0, 1.4f);
    scroll(m, q, c + .2f, hi + .1f, o, .12f, PI, -1.4f);
    scroll(m, q, c - .43f, hi + .05f, o, .08f, 0, 1.3f);
    scroll(m, q, c + .43f, hi + .05f, o, .08f, PI, -1.3f);
    scroll(m, q, c, hi + .27f, o, .075f, -PI / 2, 1.3f);
    flat(m, q.P(c, hi, o), q.P(c, hi + .4f, o));
}
void rails(Mesh& m, const Wall& q, float u0, float u1, float z, float out, bool left = true, bool right = true) {
    const float h = 1.02f, e = out - .05f;
    railing(m, q.P(u0, z, e), q.P(u1, z, e), h, INK);
    if (left) railing(m, q.P(u0, z, 0), q.P(u0, z, e), h, INK);
    if (right) railing(m, q.P(u1, z, e), q.P(u1, z, 0), h, INK);
    for (float u : {u0, u1}) {
        flat(m, q.P(u, z - .02f, e), q.P(u, z + h + .05f, e), .016f);
        m.tube(q.P(u, z + h + .05f, e), q.P(u, z + h + .13f, e), .03f, .012f, 6, M_STEEL, INK);
    }
    for (float up : {.1f, h - .13f}) flat(m, q.P(u0, z + up, e), q.P(u1, z + up, e));
}
void balconyOf(Mesh& m, const Wall& q, float c, float half, float out) {
    q.slab(m, c - half + .1f, c + half - .1f, FLOOR - .36f, FLOOR - .22f, 0, out * .7f, M_GRANITE, STONE);
    q.slab(m, c - half, c + half, FLOOR - .22f, FLOOR, 0, out, M_GRANITE, PALE);
    rails(m, q, c - half + .05f, c + half - .05f, FLOOR, out);
}
const Trim& plain() {
    static const Trim t = [] {
        Trim k;
        k.w = 0;
        k.sill = false;
        k.depth = .24f;
        k.reveal = Color(226, 218, 206);
        k.pane = 3;
        k.door = Color(58, 50, 44);
        return k;
    }();
    return t;
}
const Color FRAMES(236, 236, 232);

// A wall between two heights with its openings: first the holes, then what fills them.
struct Front {
    Mesh& m;
    Wall q;
    uint32_t seed;
    std::vector<Open> low, high;
    void window(float c, float half, float z0, float z1, bool upper) {
        (upper ? high : low).push_back({c - half, c + half, z0, z1, OK::Window, false, 0, seed += 41});
    }
    void close(float z0, float z1) {
        const float split = 86.1f;
        pierce(m, q, z0, split, low, M_PLASTER, LIME);
        pierce(m, q, split, z1, high, M_PLASTER, LIME);
        for (auto* v : {&low, &high})
            for (auto& o : *v) {
                if (o.kind == OK::Void) continue;
                dress(m, q, o, plain());
                if (o.kind == OK::Window)
                    sashes(m, q, o.u0, o.u1, o.z0, o.z1, o.z1 - o.z0 > 2.4f ? .5f : 0, FRAMES, false);
            }
    }
    // The bays: a glazed door on its own balcony above a window behind bars.
    void bay(float c, bool square, bool own = true) {
        if (square) {  // towards the square: tall stone surrounds with a cornice, down to the window below
            window(c, .54f, FLOOR + .02f, 89.55f, true), window(c, .6f, 83.6f, 85.1f, false);
            frame(m, q, c, .54f, FLOOR + .02f, 89.55f, .42f, 0, .8f);
            ledge(m, q, c - 1.24f, c + 1.24f, 90.38f, .26f, .4f);
            frame(m, q, c, .6f, 83.6f, 85.1f, .27f, .25f, 1.2f);
            grille(m, q, c, .6f, 83.6f, 85.1f, true);
            balconyOf(m, q, c, 1.3f, .64f);
        } else {
            window(c, .53f, FLOOR + .02f, 89.38f, true), window(c, .53f, 83.57f, 85.0f, false);
            frame(m, q, c, .53f, FLOOR + .02f, 89.38f, .31f, 0, .3f);
            frame(m, q, c, .53f, 83.57f, 85.0f, .29f, .27f, .27f);
            grille(m, q, c, .53f, 83.57f, 85.0f, false);
            if (own) balconyOf(m, q, c, 1.1f, .62f);
        }
    }
};

void plinth(Mesh& m, const Wall& q, float lo, float top, float u0 = 0, float u1 = -1) {
    if (u1 < 0) u1 = q.L;
    q.slab(m, u0 - .05f, u1 + .05f, lo, top, 0, .06f, M_GRANITE, DARK);
    for (float u = u0 + 1.15f; u < u1 - .2f; u += 1.6f)
        q.slab(m, u - .004f, u + .004f, lo, top - .01f, .06f, .063f, M_PLAIN, JOINT);
}
void cornice(Mesh& m, const Wall& q, float z, float u0, float u1, float more = 0) {
    for (float u = u0 + .1f; u < u1; u += .2f)  // a row of small teeth under it
        q.slab(m, u, u + .1f, z - .1f, z - .02f, 0, .05f + more, M_PLASTER, LIME.scale(.93f));
    q.slab(m, u0 - .08f - more, u1 + .08f + more, z, z + .14f, 0, .1f + more, M_GRANITE, PALE);
    q.slab(m, u0 - .2f - more, u1 + .2f + more, z + .14f, z + .36f, 0, .24f + more, M_GRANITE, STONE);
    q.slab(m, u0 - .4f - more, u1 + .4f + more, z + .36f, z + .56f, 0, .42f + more, M_GRANITE, PALE);
}
void pilaster(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1) {
    q.slab(m, u0, u1, z0, z1, 0, .16f, M_GRANITE, STONE);
    q.slab(m, u0 - .05f, u1 + .05f, z0, z0 + .3f, 0, .21f, M_GRANITE, DARK);
    for (float z = z0 + 1.1f; z < z1 - .3f; z += 1.13f)
        q.slab(m, u0, u1, z - .004f, z + .004f, .16f, .163f, M_PLAIN, JOINT);
}
// A slim pyramid on a stepped foot, two and three quarter metres high.
void spire(Mesh& m, vec2 p, float z) {
    m.box(p, WEST, .3f, .3f, z - .5f, z + .16f, M_GRANITE, STONE);
    m.box(p, WEST, .36f, .36f, z + .16f, z + .26f, M_GRANITE, PALE);
    m.box(p, WEST, .2f, .2f, z + .26f, z + .44f, M_GRANITE, STONE);
    m.box(p, WEST, .31f, .31f, z + .44f, z + .52f, M_GRANITE, PALE);
    pyramid(m, p, WEST, .27f, z + .52f, 2.25f, M_GRANITE, STONE);
}

// The arms of the municipality with their crown, held by stone scrolls.
void carvedArms(Mesh& m, const Wall& q, float c, float z) {
    arms(m, part(q, 0, q.L, .06f), c, z + .12f, 1.18f);
    auto stoneScroll = [&](float u, float y, float r, float from, float turn) {
        const int K = 18;
        vec3 last;
        for (int k = 0; k <= K; k++) {
            const float t = float(k) / K, a = from + turn * 2 * PI * t, R = r * (1 - .72f * t);
            const vec3 p = q.P(u + R * std::cos(a), y + R * std::sin(a), .12f);
            const float w = .085f - .04f * t;
            if (k) m.tube(last, p, w, w, 6, M_GRANITE, GRANITE);
            last = p;
        }
    };
    for (float s : {-1.f, 1.f}) {
        const float start = s < 0 ? 0.f : PI;
        stoneScroll(c + s * .92f, z + .42f, .34f, start, -s * 1.35f);
        stoneScroll(c + s * 1.45f, z + .22f, .2f, start, -s * 1.3f);
        stoneScroll(c + s * .78f, z + 1.0f, .2f, start + PI, s * 1.2f);
        m.tube(q.P(c + s * 1.15f, z + .08f, .1f), q.P(c + s * 1.75f, z + .06f, .1f), .07f, .03f, 6, M_GRANITE, GRANITE);
    }
    q.slab(m, c - 1.0f, c + 1.0f, z - .02f, z + .12f, 0, .22f, M_GRANITE, GRANITE_DK);
}

// A flag that hangs from the upper end of its pole and stirs a little.
void nationalFlag(Mesh& m, vec3 tip, vec3 down, vec3 along, vec3 out) {
    const int U = 18, V = 10;
    const float wide = 1.35f, high = .9f;
    auto P = [&](float u, float v) {
        const float wave = std::sin(u * 7.5f + v * 1.1f) * .09f * u;
        return tip + down * (v * high) + along * (u * wide * .74f) + out * wave - vec3(0, u * u * .42f + u * .1f, 0);
    };
    for (int i = 0; i < U; i++)
        for (int j = 0; j < V; j++) {
            const float u0 = float(i) / U, u1 = float(i + 1) / U, v0 = float(j) / V, v1 = float(j + 1) / V;
            const float um = (u0 + u1) / 2, vm = (v0 + v1) / 2, r = length(vec2((um - .4f) * wide / high, vm - .5f));
            Color c = um < .4f ? Color(20, 104, 48) : Color(196, 28, 32);
            if (r < .26f) c = Color(236, 200, 40);
            if (r < .13f) c = Color(206, 40, 40);
            if (r < .075f) c = Color(236, 236, 232);
            const vec3 a = P(u0, v0), b = P(u1, v0), d = P(u1, v1), e = P(u0, v1);
            vec3 n = normalize(cross(b - a, e - a));
            if (dot(n, out) < 0) n = -n;
            m.quad(e, d, b, a, n, M_CLOTH, c, {u0, v0}, {u1, v1});
            m.quad(a, b, d, e, -n, M_CLOTH, c, {u0, v0}, {u1, v1});
        }
}
void hangingLantern(Mesh& m, vec2 c, float top, float drop) {
    m.tube(toWorld(c, top), toWorld(c, top - drop), .01f, .01f, 5, M_STEEL, INK);
    const float z = top - drop;
    pyramid(m, c, WEST, .15f, z - .1f, .14f, M_STEEL, INK);
    const Ring hi = rectRing(c, WEST, .13f, .13f), lo = rectRing(c, WEST, .08f, .08f);
    for (size_t k = 0; k < 4; k++) {
        const size_t j = (k + 1) % 4;
        m.quad(toWorld(lo[k], z - .46f), toWorld(lo[j], z - .46f), toWorld(hi[j], z - .1f), toWorld(hi[k], z - .1f),
               M_LAMP, Color(236, 232, 214));
        m.tube(toWorld(lo[k], z - .46f), toWorld(hi[k], z - .1f), .01f, .01f, 4, M_STEEL, INK);
    }
    m.box(c, WEST, .09f, .09f, z - .5f, z - .46f, M_STEEL, INK, true, true);
}

// ---------------------------------------------------------------- the fronts
// The north end: two pairs of flat pillars, between them a window four and a half metres high behind a woven grille.
void towerEnd(Mesh& m, const Wall& q, float lo) {
    const float c = TOWER / 2, h = 1.34f, z0 = 84.6f, z1 = 89.1f;
    const Wall t = part(q, 0, TOWER);
    std::vector<Open> hole = {{c - h, c + h, z0, z1, OK::Void, false, 0, 1},
                              {c - 1.42f, c + 1.42f, 83.22f, 84.16f, OK::Void, false, 0, 2}};
    pierce(m, t, lo, HIGH + .4f, hole, M_PLASTER, LIME);
    for (auto& o : hole)
        recess(m, t, o.u0, o.u1, o.z0, o.z1, .42f, M_CURTAIN, Color(58, 64, 70, o.z1 > 85 ? 67 : 71), STONE);
    for (float s : {0.f, 1.f})
        for (float u : {0.f, 1.02f}) {
            const float a = s > 0 ? TOWER - u - .74f : u;
            pilaster(m, t, a, a + .74f, lo, HIGH);
        }
    // the stone round both windows, the ledge between them and the cornice that carries the arms
    t.slab(m, c - 2.08f, c - h, lo, z1 + .32f, 0, .2f, M_GRANITE, STONE);
    t.slab(m, c + h, c + 2.08f, lo, z1 + .32f, 0, .2f, M_GRANITE, STONE);
    t.slab(m, c - h, c + h, z1, z1 + .32f, 0, .2f, M_GRANITE, STONE);
    t.slab(m, c - h, c + h, 84.16f, z0, 0, .12f, M_GRANITE, PALE);
    t.slab(m, c - 2.0f, c + 2.0f, 84.27f, 84.55f, 0, .5f, M_GRANITE, PALE);
    ledge(m, t, c - 2.5f, c + 2.5f, z1 + .34f, .3f, .55f);
    carvedArms(m, t, c, z1 + .66f);
    // bars that bend towards each other and touch, so that they draw long lozenges
    const int n = 15, K = 18;
    for (int k = 0; k <= n; k++) {
        const float u = lerp(c - h + .03f, c + h - .03f, float(k) / n), s = k & 1 ? 1.f : -1.f;
        vec3 last;
        for (int i = 0; i <= K; i++) {
            const float z = lerp(z0, z1, float(i) / K), w = k % n ? .075f * s * (i & 1 ? 1.f : -1.f) : 0.f;
            const vec3 p = t.P(u + w, z, -.06f);
            if (i) m.tube(last, p, .013f, .013f, 4, M_STEEL, INK);
            last = p;
        }
    }
    for (float z : {z0 + .02f, 87.0f, z1 - .02f})
        t.slab(m, c - h, c + h, z - .03f, z + .03f, -.3f, -.24f, M_PLAIN, FRAMES);
    for (float u : {c - .45f, c + .45f}) t.slab(m, u - .03f, u + .03f, z0, z1, -.3f, -.24f, M_PLAIN, FRAMES);
    t.slab(m, c - .06f, c + .06f, 83.22f, 84.16f, -.2f, .02f, M_GRANITE, STONE);
    for (int k = 1; k < 15; k++) {
        const float u = lerp(c - 1.42f, c + 1.42f, float(k) / 15);
        flat(m, t.P(u, 83.22f, -.08f), t.P(u, 84.16f, -.08f), .011f);
    }
    cornice(m, t, HIGH, 0, TOWER);
    for (float u : {0.f, TOWER - 1.76f}) t.slab(m, u, u + 1.76f, HIGH, HIGH + .5f, 0, .5f, M_GRANITE, STONE);
    for (float u : {.37f, 1.39f, TOWER - 1.39f, TOWER - .37f}) spire(m, t.at(u, -.12f), 92.42f);
}

// The gallery: three openings on two columns, walls of blue and white tiles, a ceiling on dark beams.
void gallery(Mesh& m, const Wall& front, float lo) {
    const Wall q = part(front, TOWER, WIDE);
    const float a = .33f, b = q.L - .84f, top = 89.2f, deep = 2.5f;
    const float c1 = lerp(a, b, 1 / 3.f), c2 = lerp(a, b, 2 / 3.f);
    Front f{m, q, 311, {}, {}};
    for (float c : {c1 - .1f, c2}) {
        f.window(c, .58f, 83.58f, 85.0f, false);
        frame(m, q, c, .58f, 83.58f, 85.0f, .23f, .25f, .25f);
        grille(m, q, c, .58f, 83.58f, 85.0f, true);
    }
    f.high.push_back({a, b, FLOOR, top, OK::Void, false, 0, 3});
    f.close(lo, LOWER);
    const Wall in = part(q, a, b, -deep);
    const Color tiles(248, 234, 206);
    const float door = in.L / 2;
    std::vector<Open> h = {{door - .62f, door + .62f, FLOOR, FLOOR + 2.3f, OK::French, false, .0f, 77}};
    pierce(m, in, FLOOR, top + .1f, h, M_AZULEJO, tiles);
    dress(m, in, h[0], plain());
    sashes(m, in, h[0].u0, h[0].u1, h[0].z0, h[0].z1, .5f, FRAMES, false);
    frame(m, in, door, .62f, FLOOR, FLOOR + 2.3f, .22f, 0, .22f, .05f);
    for (int s = 0; s < 2; s++) {
        const Wall e = s ? Wall(q.at(b), q.at(b, -deep)) : Wall(q.at(a, -deep), q.at(a));
        const Wall face(e.at(e.L), e.at(0));
        face.rect(m, 0, face.L, FLOOR, top + .1f, 0, M_AZULEJO, tiles);
        for (float z : {FLOOR, top - .14f}) face.rect(m, 0, face.L, z, z + .14f, .004f, M_PLAIN, Color(84, 112, 168));
    }
    for (float z : {FLOOR, top - .14f})
        for (auto [u0, u1] : {std::pair{0.f, door - .84f}, std::pair{door + .84f, in.L}})
            in.rect(m, u0, u1, z, z + .14f, .004f, M_PLAIN, Color(84, 112, 168));
    m.quad(q.P(a, FLOOR, 0), q.P(b, FLOOR, 0), q.P(b, FLOOR, -deep), q.P(a, FLOOR, -deep), {0, 1, 0}, M_PAVER, PALE,
           {0, 0}, {b - a, deep});
    m.quad(q.P(a, top + .1f, -deep), q.P(b, top + .1f, -deep), q.P(b, top + .1f, 0), q.P(a, top + .1f, 0), {0, -1, 0},
           M_PLASTER, LIME, {0, 0}, {b - a, deep});
    for (int k = 0; k < 9; k++) {
        const float u = lerp(a + .3f, b - .3f, float(k) / 8);
        m.box(q.at(u, -deep / 2), q.n, deep / 2, .07f, top - .1f, top + .1f, M_WOOD, Color(112, 74, 52), false, true);
    }
    ledge(m, q, a - .15f, b + .15f, top + .02f, .16f, .12f, STONE);
    for (float s : {a, b})
        q.slab(m, s - (s < 1 ? .2f : 0.f), s + (s < 1 ? 0.f : .2f), FLOOR, top, 0, .05f, M_GRANITE, STONE);
    // the balcony goes on a little beyond the openings
    q.slab(m, -.2f, q.L - .2f, FLOOR - .36f, FLOOR - .22f, 0, .5f, M_GRANITE, STONE);
    q.slab(m, -.3f, q.L - .1f, FLOOR - .22f, FLOOR, 0, .78f, M_GRANITE, PALE);
    rails(m, q, -.24f, q.L - .16f, FLOOR, .78f);
    for (float c : {c1, c2}) {
        const vec2 p = q.at(c, -.14f);
        m.box(p, q.d, .17f, .17f, FLOOR, FLOOR + .95f, M_GRANITE, STONE);
        m.box(p, q.d, .21f, .21f, FLOOR + .95f, FLOOR + 1.05f, M_GRANITE, PALE);
        m.box(p, q.d, .21f, .21f, FLOOR, FLOOR + .1f, M_GRANITE, PALE);
        m.tube(toWorld(p, FLOOR + 1.05f), toWorld(p, top - .16f), .125f, .108f, 14, M_GRANITE, PALE);
        m.tube(toWorld(p, top - .16f), toWorld(p, top - .06f), .11f, .17f, 14, M_GRANITE, PALE);
        m.box(p, q.d, .2f, .2f, top - .06f, top + .02f, M_GRANITE, PALE);
    }
    hangingLantern(m, q.at((a + b) / 2, -1.1f), top + .1f, .55f);
    cornice(m, q, LOWER, 0, q.L);
}

// Towards the square: seven bays, the entrance with its great window, and a plain wall for the relief.
void squareFront(const World& w, Mesh& m, const Wall& q, float lo) {
    Front f{m, q, 977, {}, {}};
    auto U = [&](float south) { return FRONT - south; };  // measured from the north corner
    for (int k = 0; k < 7; k++) f.bay(U(20.4f + 3.238f * float(k)), true);
    const float c = U(12.83f), h = 2.0f;
    f.low.push_back({c - h, c + h, SILL, 85.1f, OK::Void, false, 0, 5});
    f.high.push_back({c - h, c + h, 86.66f, 90.87f, OK::Void, false, 0, 6});
    f.close(lo, HIGH + .4f);
    const Color glass(44, 46, 47, 50), steel(66, 62, 58);
    recess(m, q, c - h, c + h, 86.66f, 90.87f, .4f, M_CURTAIN, glass, STONE);
    recess(m, q, c - h, c + h, SILL, 85.1f, .55f, M_CURTAIN, Color(38, 42, 46, 50), STONE);
    for (float s : {-1.f, 1.f}) {
        const float a = c + s * h;
        q.slab(m, std::min(a, a + s * .33f), std::max(a, a + s * .33f), 86.6f, 91.2f, 0, .1f, M_GRANITE, STONE);
        q.slab(m, std::min(a, a + s * .36f), std::max(a, a + s * .36f), lo, 85.44f, 0, .1f, M_GRANITE, STONE);
    }
    q.slab(m, c - h, c + h, 90.87f, 91.2f, 0, .1f, M_GRANITE, STONE);
    q.slab(m, c - h, c + h, 85.1f, 85.44f, 0, .1f, M_GRANITE, STONE);
    ledge(m, q, c - 2.95f, c + 2.95f, 86.32f, .3f, .5f);
    for (int k = 0; k <= 26; k++) {  // bars before the great window
        const float u = lerp(c - h + .02f, c + h - .02f, float(k) / 26);
        flat(m, q.P(u, 86.66f, -.05f), q.P(u, 90.87f, -.05f), .012f);
    }
    for (float z : {86.75f, 88.72f, 90.78f})
        q.slab(m, c - h, c + h, z - .035f, z + .035f, -.36f, -.28f, M_STEEL, steel);
    for (int k = 1; k < 4; k++) {
        const float u = c - h + float(k);
        q.slab(m, u - .035f, u + .035f, 86.66f, 90.87f, -.36f, -.28f, M_STEEL, steel);
        q.slab(m, u - .05f, u + .05f, SILL, 85.1f, -.42f, -.3f, M_STEEL, steel);
    }
    for (float z : {SILL + .05f, 83.3f, 83.42f, 84.55f, 85.05f})
        q.slab(m, c - h, c + h, z - .03f, z + .03f, -.42f, -.32f, M_STEEL, steel);
    for (int k = 0; k <= 20; k++) {
        const float u = c - h + .2f * float(k);
        flat(m, q.P(u, SILL, -.3f), q.P(u, 85.1f, -.3f), .011f);
    }
    for (float s : {8.46f, 9.57f, 15.47f, 16.58f}) {
        pilaster(m, q, U(s + .62f), U(s), lo, HIGH);
        spire(m, q.at(U(s + .31f), -.12f), 92.42f);
        q.slab(m, U(s + .72f), U(s - .1f), HIGH, HIGH + .56f, 0, .56f, M_GRANITE, STONE);
    }
    for (float s : {.37f, 1.39f}) spire(m, q.at(U(s), -.12f), 92.42f);
    plinth(m, q, lo, SILL, 0, U(17.3f));
    plinth(m, q, lo, SILL + .05f, U(8.4f), q.L);
    cornice(m, q, HIGH, 0, q.L);
    {  // the name of the house in raised letters
        const std::vector<Letter> text = letterShapes("CASA DA JUSTI\u00c7A", "TownSignSerif.ttf");
        if (!text.empty()) {
            const float cap = .33f, from = U(7.6f), gap = (2.89f - text.back().to * cap) / float(text.size() - 1);
            for (size_t k = 0; k < text.size(); k++)
                for (auto& p : text[k].shape) {
                    Ring v;
                    std::vector<uint32_t> ix;
                    triangulate(p, v, ix);
                    const uint32_t i0 = uint32_t(m.v.size());
                    for (vec2 a : v)
                        m.vert(q.P(from + a.x * cap + gap * float(k), 86.0f + a.y * cap, .07f), q.N(), M_STEEL, a.x,
                               a.y, Color(150, 144, 136));
                    for (uint32_t i : ix) m.i.push_back(i0 + i);
                    for (size_t i = 0; i < p.outer.size(); i++) {
                        const vec2 a = p.outer[i] * cap, b = p.outer[(i + 1) % p.outer.size()] * cap;
                        const float o = from + gap * float(k);
                        m.quad(q.P(o + a.x, 86.0f + a.y, .02f), q.P(o + b.x, 86.0f + b.y, .02f),
                               q.P(o + b.x, 86.0f + b.y, .07f), q.P(o + a.x, 86.0f + a.y, .07f), M_STEEL,
                               Color(112, 106, 98));
                    }
                }
        }
    }
    {  // two robed figures with a balance and a wheel, cut in pale stone: our own composition in the place of the real
       // one
        const float wide = 2.87f / 1.366f, deep = 1.05f, mid = U(2.995f);
        meshFigure(
            m, "justice", true, M_CARVED, Color(214, 209, 198),
            [&](vec3 p) { return q.P(mid + (p.x + .05f) * wide, 84.44f + p.y * wide, p.z * deep - .01f); },
            [&](vec3 n) { return q.D() * (n.x / wide) + vec3(0, n.y / wide, 0) + q.N() * (n.z / deep); });
    }
    {  // the flag beside the entrance, on a leaning pole
        const float u = U(18.7f);
        const vec3 foot = q.P(u, 86.5f, .1f), tip = q.P(u, 91.05f, 1.35f);
        m.tube(foot, tip, .032f, .022f, 8, M_STEEL, Color(212, 208, 198));
        m.tube(q.P(u, 87.0f, 0), q.P(u, 87.0f, .24f), .02f, .02f, 6, M_STEEL, INK);
        m.tube(tip, tip + (tip - foot) * .02f, .05f, .05f, 8, M_STEEL, Color(200, 170, 90));
        nationalFlag(m, tip - (tip - foot) * .03f, normalize(foot - tip), q.D(), q.N());
    }
    // the way up: a broad landing on five steps, a ramp along the wall south of it
    const float g = w.ter.at(q.at(U(12), 6)), r = (SILL - g) / 5;
    const float S0[] = {8.0f, 6.9f, 6.5f, 6.1f, 5.7f}, S1[] = {17.4f, 18.2f, 18.6f, 19.0f, 19.4f},
                OUT[] = {3.7f, 4.12f, 4.54f, 4.96f, 5.38f};
    for (int k = 0; k < 5; k++) {
        const float z = SILL - r * float(k);
        q.slab(m, U(S1[k]), U(S0[k]), g - .4f, z, -.05f, OUT[k], M_GRANITE,
               (k ? STONE : PALE).scale(.94f - .01f * float(k)));
        q.slab(m, U(S1[k]) - .02f, U(S0[k]) + .02f, z - .05f, z - .001f, OUT[k] - .03f, OUT[k] + .03f, M_GRANITE, DARK);
    }
    {
        const float a = 17.4f, b = 33.f, wide = 3.3f, z1 = SILL - .01f, z0 = w.ter.at(q.at(U(b), 2)) + .03f;
        const int n = 12;
        for (int k = 0; k < n; k++) {
            const float s0 = lerp(a, b, float(k) / n), s1 = lerp(a, b, float(k + 1) / n),
                        h0 = lerp(z1, z0, float(k) / n), h1 = lerp(z1, z0, float(k + 1) / n);
            const vec3 A = q.P(U(s1), h1, 0), B = q.P(U(s0), h0, 0), C = q.P(U(s0), h0, wide), D = q.P(U(s1), h1, wide);
            m.quad(D, C, B, A, M_CONCRETE, Color(206, 196, 184));
            const float low = g - .5f;
            for (int o = 0; o < 2; o++) {  // the wall that holds it, white and stained, under a cap of granite
                const float e = o ? wide + .2f : wide;
                m.quad(q.P(U(s1), low, e), q.P(U(s0), low, e), q.P(U(s0), h0 + .12f, e), q.P(U(s1), h1 + .12f, e),
                       o ? q.N() : -q.N(), M_PLASTER, Color(222, 214, 204), {s1, 0}, {s0, 1});
            }
            m.quad(q.P(U(s1), h1 + .13f, wide + .23f), q.P(U(s0), h0 + .13f, wide + .23f),
                   q.P(U(s0), h0 + .13f, wide - .03f), q.P(U(s1), h1 + .13f, wide - .03f), M_GRANITE, DARK);
            m.quad(q.P(U(s1), h1 + .05f, wide + .23f), q.P(U(s0), h0 + .05f, wide + .23f),
                   q.P(U(s0), h0 + .13f, wide + .23f), q.P(U(s1), h1 + .13f, wide + .23f), M_GRANITE, DARK);
        }
        const Color white(232, 230, 224);
        const int posts = 8;
        for (int k = 0; k <= posts; k++) {
            const float s = lerp(a + .3f, b - .2f, float(k) / posts), z = lerp(z1, z0, (s - a) / (b - a)) + .1f;
            m.tube(q.P(U(s), z, wide + .1f), q.P(U(s), z + .92f, wide + .1f), .022f, .022f, 7, M_STEEL, white);
            if (k == posts) break;
            const float t = lerp(a + .3f, b - .2f, float(k + 1) / posts), y = lerp(z1, z0, (t - a) / (b - a)) + .1f;
            for (float up : {.92f, .5f})
                m.tube(q.P(U(s), z + up, wide + .1f), q.P(U(t), y + up, wide + .1f), .02f, .02f, 7, M_STEEL, white);
        }
    }
}

// The long back: plain windows, a tall barred one over the stairs, two doors under straight cornices.
void backFront(const World& w, Mesh& m, const Wall& q, float lo) {
    Front f{m, q, 1511, {}, {}};
    for (float c : {2.68f, 5.96f, 9.38f, 12.78f, 19.8f, 23.4f}) {
        f.window(c, .51f, 87.15f, 88.6f, true), f.window(c, .5f, 83.42f, 84.85f, false);
        frame(m, q, c, .51f, 87.15f, 88.6f, .3f, .27f, .33f);
        frame(m, q, c, .5f, 83.42f, 84.85f, .31f, .3f, .27f);
        grille(m, q, c, .5f, 83.42f, 84.85f, false);
    }
    const float s = 16.3f;
    f.high.push_back({s - .62f, s + .62f, 86.12f, 88.6f, OK::Window, false, 0, 11});
    const float D[] = {s, 26.9f}, Z[] = {80.65f, 80.95f}, T[] = {83.35f, 83.65f};
    for (int k = 0; k < 2; k++)
        f.low.push_back({D[k] - .56f, D[k] + .56f, Z[k], T[k], OK::Door, false, 0, uint32_t(12 + k)});
    f.close(lo, LOWER);
    frame(m, q, s, .62f, 86.12f, 88.6f, .24f, .28f, .28f);
    for (int k = 0; k <= 8; k++) {
        const float u = lerp(s - .58f, s + .58f, float(k) / 8);
        flat(m, q.P(u, 86.12f, .03f), q.P(u, 88.6f, .03f), .011f);
    }
    plinth(m, q, lo, 81.55f);
    for (int k = 0; k < 2; k++) {
        frame(m, q, D[k], .56f, Z[k], T[k], .25f, 0, .92f, .09f);
        ledge(m, q, D[k] - 1.15f, D[k] + 1.15f, T[k] + .94f, .25f, .42f);
        for (int i = 0; i <= 7; i++) {
            const float u = lerp(D[k] - .5f, D[k] + .5f, float(i) / 7);
            flat(m, q.P(u, Z[k] + .9f, -.14f), q.P(u, T[k] - .1f, -.14f), .01f);
        }
        const float g = w.ter.at(q.at(D[k], 1.6f));
        steps(m, q.at(D[k]), q.d, q.n, k ? 1.5f : 1.1f, Z[k], std::min(g, Z[k] - .2f), .36f);
        wallLantern(m, q, D[k], k ? 86.0f : 85.5f);
    }
    cornice(m, q, LOWER, 0, q.L);
}

}  // namespace

Ring courtOutline() {
    return {at(0, 0),          at(WIDE, 0),     at(WIDE, -5.85f), at(WING, -5.85f),  at(WING, -19.15f),
            at(WIDE, -19.15f), at(WIDE, -BACK), at(1.46f, -BACK), at(1.46f, -FRONT), at(0, -FRONT)};
}
// The level pavement north and west of it, up to the first step.
Ring courtTerrace() {
    return {at(20.4f, 8.1f), at(20.4f, -5.85f), at(WIDE, -5.85f), at(WIDE, 0),
            at(-3.4f, 0),    at(-3.4f, 5.2f),   at(-14.f, 5.2f),  at(-14.f, 8.1f)};
}

void World::raiseCourt() {
    const vec2 mid = at(8, 0);
    if (!in(mid)) return;
    Ring terrace = courtTerrace();
    makeCCW(terrace);
    // The square rises from the terrace to the door by a hand's breadth; the street beside it falls away to the west.
    for (int j = 0; j < Terrain::N; j++)
        for (int i = 0; i < Terrain::N; i++) {
            const vec2 p = ter.pos(i, j);
            if (length(p - at(-4, -14)) > 60) continue;
            const float west = dot(p - CORNER, WEST), north = dot(p - CORNER, NORTH);
            float& h = ter.H(i, j);
            if (north < 5.6f && north > -46 && west < 18.5f && west > -46 && (west < 2 || north > -6.5f)) {
                const float level = TERRACE + .0052f * clampv(5.6f - north, 0.f, 32.f) - .02f;
                const float keep = std::max(smoothst(-31, -44, north), std::max(smoothst(-24, -40, west), 0.f));
                h = lerp(std::max(h, level), h, keep);
            } else if (north >= 5.6f && north < 8.6f && west < 18.5f && west > -11.5f) h = std::min(h, TERRACE - .2f);
            else if (north >= 5.6f && north < 12 && west <= -11.5f && west > -28)  // it runs out into the square
                h = lerp(std::max(h, TERRACE + (west > -14 ? -.012f : .022f)), h,
                         std::max(smoothst(-14.5f, -28, west), smoothst(8.4f, 12, north)));
        }
    ter.decks.push_back({terrace, centroid(terrace), 30, TERRACE});
}

void meshCourt(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    lo = std::min(lo, 80.f) - .6f;
    const Ring r = courtOutline();
    auto side = [&](size_t i) { return Wall(r[i], r[(i + 1) % r.size()]); };
    {  // north: the tall end and the gallery beside it
        const Wall q = side(0);
        towerEnd(m, q, lo);
        gallery(m, q, lo);
        const Wall t(at(TOWER, 0), at(TOWER, -9));  // the tall block above the gallery's roof
        t.rect(m, 0, t.L, LOWER - .3f, HIGH + .4f, 0, M_PLASTER, LIME);
        cornice(m, t, HIGH, 0, t.L);
    }
    {  // between the gallery and the wing: a covered corner on both floors
        const Wall q = side(1);
        const float a = 3.7f, b1 = q.L;
        const std::vector<Open> h = {{a, b1, 81.6f, 85.4f, OK::Void, false, 0, 1},
                                     {a, b1, FLOOR, 89.1f, OK::Void, false, 0, 2}};
        pierce(m, q, lo, LOWER, h, M_PLASTER, LIME);
        for (auto& o : h) recess(m, q, o.u0, o.u1, o.z0, o.z1, 1.7f, M_PLASTER, LIME.scale(.9f), LIME.scale(.95f));
        const Wall in = part(q, a, b1, -1.68f);
        in.rect(m, .6f, 1.6f, 81.62f, 83.9f, .01f, M_DOOR, Color(64, 56, 50));
        in.rect(m, .6f, 1.6f, FLOOR, FLOOR + 2.2f, .01f, M_DOOR, Color(84, 72, 62));
        q.slab(m, a - .3f, b1, FLOOR - .22f, FLOOR, 0, .62f, M_GRANITE, PALE);
        rails(m, q, a - .25f, b1 - .02f, FLOOR, .62f, true, false);
        railing(m, q.P(a, 81.6f, -.05f), q.P(b1, 81.6f, -.05f), 1.05f, INK);
        q.slab(m, a - .2f, a, lo, 89.1f, 0, .04f, M_GRANITE, STONE);
        plinth(m, q, lo, 81.6f);
        cornice(m, q, LOWER, 0, q.L);
    }
    {
        const Wall q = side(2);
        Front f{m, q, 2111, {}, {}};
        for (int k = 0; k < 5; k++) f.bay(1.93f + 2.622f * float(k), false);
        f.close(lo, MID);
        plinth(m, q, lo, 81.65f);
        q.slab(m, 3.1f, 3.6f, 81.0f, 81.4f, .06f, .09f, M_STEEL, INK);
        cornice(m, q, MID, 0, q.L);
    }
    {
        const Wall q = side(3);
        Front f{m, q, 2333, {}, {}};
        for (float c : {3.72f, 6.65f, 9.58f}) f.bay(c, false);
        f.close(lo, MID);
        plinth(m, q, lo, 81.65f);
        cornice(m, q, MID, 0, q.L);
    }
    {  // one long balcony on stone brackets
        const Wall q = side(4);
        Front f{m, q, 2551, {}, {}};
        for (int k = 0; k < 5; k++) f.bay(q.L - 1.86f - 2.66f * float(k), false, false);
        f.close(lo, MID);
        const float a = 3.85f;
        q.slab(m, a + .1f, q.L, FLOOR - .36f, FLOOR - .22f, 0, .6f, M_GRANITE, STONE);
        q.slab(m, a, q.L, FLOOR - .22f, FLOOR, 0, .86f, M_GRANITE, PALE);
        rails(m, q, a + .05f, q.L - .05f, FLOOR, .86f, true, false);
        for (int k = 0; k < 6; k++) {
            const float u = q.L - .53f - 2.66f * float(k);
            if (u < a + .1f) break;
            q.slab(m, u - .13f, u + .13f, FLOOR - .8f, FLOOR - .36f, 0, .3f, M_GRANITE, PALE);
            q.slab(m, u - .13f, u + .13f, FLOOR - .56f, FLOOR - .36f, .3f, .52f, M_GRANITE, PALE);
        }
        plinth(m, q, lo, 81.6f);
        cornice(m, q, MID, 0, q.L);
    }
    backFront(w, m, side(5), lo);
    {  // south: three bays, a low garage before the western half
        const Wall q = side(6);
        Front f{m, q, 2789, {}, {}};
        for (float c : {3.9f, 7.35f, 10.8f}) f.bay(c, false);
        f.close(lo, LOWER);
        plinth(m, q, lo, 81.7f);
        cornice(m, q, LOWER, 0, q.L);
        const Wall g = part(q, 1.6f, 6.7f, 2.7f);
        const float z = std::max(w.ter.at(g.at(1)), w.ter.at(g.at(4))) - .02f, top = z + 2.55f;
        const Color dark(74, 64, 58);
        std::vector<Open> d = {{.45f, 2.35f, z, z + 2.15f, OK::Garage, false, 0, 1},
                               {2.75f, 4.65f, z, z + 2.15f, OK::Garage, false, 0, 2}};
        pierce(m, g, z - .5f, top, d, M_PLASTER, LIME);
        Trim t = plain();
        t.shutter = dark;
        for (auto& o : d) dress(m, g, o, t);
        for (int s = 0; s < 2; s++) {
            const Wall e = s ? Wall(g.at(g.L), q.at(6.7f)) : Wall(q.at(1.6f), g.at(0));
            e.rect(m, 0, e.L, z - .5f, top, 0, M_PLASTER, LIME);
        }
        Ring cover = {g.at(-.1f, .15f), g.at(g.L + .1f, .15f), q.at(6.8f), q.at(1.5f)};
        makeCCW(cover);
        walls(m, cover, top, top + .16f, M_CONCRETE, Color(206, 202, 194));
        flatRoof(m, cover, top + .16f, 0, Color(206, 202, 194), Color(168, 164, 158));
    }
    {
        const Wall q = side(7);
        Front f{m, q, 2917, {}, {}};
        f.bay(q.L - 2.6f, true);
        f.close(lo, LOWER);
        plinth(m, q, lo, 82.2f);
        cornice(m, q, LOWER, 0, q.L);
        const Wall t(at(TOWER, -FRONT), at(0, -FRONT));  // the tall block above that roof
        t.rect(m, 0, t.L, LOWER - .3f, HIGH + .4f, 0, M_PLASTER, LIME);
        cornice(m, t, HIGH, 0, t.L);
        side(8).rect(m, 0, side(8).L, lo, LOWER, 0, M_PLASTER, LIME);
        plinth(m, side(8), lo, SILL);
    }
    squareFront(w, m, side(9), lo);
    roofs().lay(m);
    {  // five granite steps lead down to the avenue and to the garden in the west
        const float rise = .17f, tread = .42f, e = 20.4f, n = 8.1f;
        for (int k = 5; k >= 0; k--) {
            const float d = tread * float(k), z = TERRACE + .02f - rise * float(k);
            const Color c = (k & 1 ? STONE : PALE).scale(.88f);
            const vec2 a = at(e + d, n + d), start = at(-14, n + d), end = at(e + d, -5.9f);
            const Wall north(start, a), west(a, end);
            north.slab(m, 0, north.L, z - rise - .35f, z, -tread - .05f, 0, M_GRANITE, c);
            west.slab(m, 0, west.L, z - rise - .35f, z, -tread - .05f, 0, M_GRANITE, c);
            for (const Wall* l : {&north, &west})  // joints between the stones
                for (float u = .9f + .55f * float(k % 3); u < l->L; u += 1.7f)
                    l->slab(m, u - .005f, u + .005f, z - rise, z + .003f, -tread, .003f, M_PLAIN, JOINT.scale(.8f));
        }
    }
}

}  // namespace vv
