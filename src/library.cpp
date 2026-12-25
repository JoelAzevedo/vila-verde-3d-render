// The municipal library in the former town hall. Its front looks north over the square: a middle part with three round
// arches on each floor between white plaster, one long balcony, the arms in a round gable, two windows on each floor on
// either hand. Heights and places of all openings were worked out from two pictures of June 2026 taken at known places
// and one of April 2015, see docs/DATA.md. Heights count from the pavement at its foot (P).
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {

const vec2 EAST = normalize(vec2(.957f, -.29f)), SOUTH = normalize(vec2(-.29f, -.957f));  // the town's grid
const Color ST(208, 199, 180), OLD(160, 148, 128), LINE(24, 40, 34), SASH(242, 242, 238), LIME(244, 242, 236);
const float LOW0 = 1.53f, LOW1 = 4.08f, HIGH0 = 7.05f, HIGH1 = 9.58f;  // glass of the lower and the upper windows
const float COURSE = 5.8f, WALL = 10.35f, HALF = .56f;  // string course, foot of the cornice, half a window

// An outline standing on a wall (along it, height), `hole` cut out of it, as a slab from o0 to o1.
void figure(Mesh& m, const Wall& q, const Ring& outer, const Ring& hole, float o0, float o1, Mat mt, Color c) {
    Poly p;
    p.outer = outer;
    makeCCW(p.outer);
    if (!hole.empty()) {
        p.holes.push_back(hole);
        makeCCW(p.holes[0]);
        std::reverse(p.holes[0].begin(), p.holes[0].end());
    }
    Ring v;
    std::vector<uint32_t> ix;
    triangulate(p, v, ix);
    const uint32_t f = uint32_t(m.v.size());
    for (vec2 a : v) m.vert(q.P(a.x, a.y, o1), q.N(), mt, a.x, a.y, c);
    for (uint32_t i : ix) m.i.push_back(f + i);
    auto rim = [&](const Ring& r) {
        for (size_t i = 0; i < r.size(); i++) {
            const vec2 a = r[i], b = r[(i + 1) % r.size()], d = b - a;
            const float l = length(d);
            if (l < 1e-4f) continue;
            const vec3 n = normalize(q.D() * (d.y / l) + vec3(0, -d.x / l, 0));
            m.quad(q.P(a.x, a.y, o0), q.P(b.x, b.y, o0), q.P(b.x, b.y, o1), q.P(a.x, a.y, o1), n, mt, c, {0, 0},
                   {l, o1 - o0});
        }
    };
    rim(p.outer);
    for (auto& h : p.holes) rim(h);
}
Ring archOutline(float c, float half, float z0, float zs, int n = 20) {
    Ring r = {{c - half, z0}, {c + half, z0}};
    for (int k = 0; k <= n; k++) {
        const float a = PI * float(k) / float(n);
        r.push_back({c + half * std::cos(a), zs + half * std::sin(a)});
    }
    return r;
}
Ring boxOutline(float u0, float u1, float z0, float z1) { return {{u0, z0}, {u1, z0}, {u1, z1}, {u0, z1}}; }

void glass(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float o, int seed) {
    const float w = u1 - u0, h = z1 - z0;
    const Color c(clampv(int(w / 4 * 255), 1, 255), clampv(int(h / 4 * 255), 1, 255), 24 + seed % 8, 0);
    m.quad(q.P(u0, z0, o), q.P(u1, z0, o), q.P(u1, z1, o), q.P(u0, z1, o), q.N(), M_GLASS, c, {0, 0}, {w, h});
}
void bar(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float o0, float o1, Color c = SASH) {
    q.slab(m, u0, u1, z0, z1, o0, o1, M_PLAIN, c);
}
// A window of the town: a light on top, below it two leaves; on the ground floor their lower part is a white panel.
void casement(Mesh& m, const Wall& q, float c, float z0, float z1, float panel, int seed) {
    const float a = c - HALF, b = c + HALF, D = -.2f, over = z1 - .66f, F = .07f;
    glass(m, q, a, b, z0, z1, D, seed);
    for (int e = 0; e < 2; e++) {  // the dark line against the stone, the frame
        const float u = e ? b : a, s = e ? -1.f : 1.f;
        bar(m, q, std::min(u, u + s * .03f), std::max(u, u + s * .03f), z0, z1, D, -.05f, LINE);
        bar(m, q, std::min(u + s * .03f, u + s * (.03f + F)), std::max(u + s * .03f, u + s * (.03f + F)), z0, z1, D,
            -.1f);
    }
    bar(m, q, a, b, z1 - .03f, z1, D, -.05f, LINE);
    bar(m, q, a + .03f, b - .03f, z1 - .03f - F, z1 - .03f, D, -.1f);
    bar(m, q, a + .03f, b - .03f, over - .05f, over + .05f, D, -.085f);
    bar(m, q, a + .03f, b - .03f, z0, z0 + .08f, D, -.09f);
    bar(m, q, c - .055f, c + .055f, z0, over, D, -.085f);
    const float foot = z0 + .08f + panel;
    for (int e = 0; e < 2; e++) {
        const float u0 = e ? c + .055f : a + .03f + F, u1 = e ? b - .03f - F : c - .055f;
        bar(m, q, u0, u0 + .035f, z0, over, D, -.12f);
        bar(m, q, u1 - .035f, u1, z0, over, D, -.12f);
        if (panel > 0) {
            bar(m, q, u0, u1, z0 + .08f, foot, D, -.12f);
            bar(m, q, u0 + .07f, u1 - .07f, z0 + .16f, foot - .08f, -.12f, -.108f, SASH.scale(.95f));
            const float mid = (foot + over) / 2 + .05f;
            bar(m, q, u0, u1, mid - .012f, mid + .012f, D, -.13f);
        } else
            for (float t : {.36f, .68f}) {
                const float z = lerp(foot, over, t);
                bar(m, q, u0, u1, z - .012f, z + .012f, D, -.13f);
            }
    }
}
// Its frame of granite: ears at the top corners, which then slope inwards to a short flat head.
void hood(Mesh& m, const Wall& q, float c, float z0, float z1, Color col) {
    const float w = HALF + .27f, e = HALF + .36f;
    const Ring o = {{c - w, z0 - .02f}, {c + w, z0 - .02f},      {c + w, z1 + .06f},      {c + e, z1 + .12f},
                    {c + e, z1 + .36f}, {c + e - .2f, z1 + .6f}, {c - e + .2f, z1 + .6f}, {c - e, z1 + .36f},
                    {c - e, z1 + .12f}, {c - w, z1 + .06f}};
    figure(m, q, o, boxOutline(c - HALF, c + HALF, z0, z1), 0, .07f, M_GRANITE, col);
    q.slab(m, c - e + .14f, c + e - .14f, z1 + .6f, z1 + .68f, 0, .13f, M_GRANITE, col.scale(.93f));
    q.slab(m, c - w - .05f, c + w + .05f, z0 - .16f, z0, -.02f, .13f, M_GRANITE, col.scale(.95f));
    for (float z = z0 + .55f; z < z1; z += .62f)  // joints between the stones
        for (int s = -1; s <= 1; s += 2) {
            const float a = c + float(s) * HALF, b = c + float(s) * w;
            q.slab(m, std::min(a, b), std::max(a, b), z, z + .007f, .06f, .0725f, M_PLAIN, JOINT);
        }
}
// Walls of the reveal of an opening.
void reveal(Mesh& m, const Wall& q, const Ring& r, float deep, Color c) {
    for (size_t i = 0; i < r.size(); i++) {
        const vec2 a = r[i], b = r[(i + 1) % r.size()], d = b - a;
        const float l = length(d);
        if (l < 1e-4f) continue;
        const vec3 n = normalize(q.D() * (-d.y / l) + vec3(0, d.x / l, 0));
        m.quad(q.P(b.x, b.y, -deep), q.P(a.x, a.y, -deep), q.P(a.x, a.y, 0), q.P(b.x, b.y, 0), n, M_GRANITE, c, {0, 0},
               {l, deep});
    }
}
// Granite round an arch: posts with a projecting stone where the arch springs, a ring, a block that narrows upwards.
void archFrame(Mesh& m, const Wall& q, float c, float r, float z0, float zs, float top, Color col) {
    const float w = r + .25f, e = r + .32f;
    Ring o = {{c + w, z0},
              {c + w, zs + .06f},
              {c + e, zs + .1f},
              {c + e, zs + r * .62f},
              {c + e - .1f, zs + r * .9f},
              {c + r + .02f, top - .14f},
              {c + r + .06f, top},
              {c - r - .06f, top},
              {c - r - .02f, top - .14f},
              {c - e + .1f, zs + r * .9f},
              {c - e, zs + r * .62f},
              {c - e, zs + .1f},
              {c - w, zs + .06f},
              {c - w, z0},
              {c - r, z0}};
    const int n = 22;
    for (int k = 0; k <= n; k++) {
        const float a = PI * float(k) / float(n);
        o.push_back({c - r * std::cos(a), zs + r * std::sin(a)});
    }
    o.push_back({c + r, z0});
    figure(m, q, o, {}, 0, .07f, M_GRANITE, col);
    for (int k = 0; k < n; k++) {  // a moulding along the arch
        const float a = PI * float(k) / float(n), b = PI * float(k + 1) / float(n);
        auto P = [&](float t, float R, float out) { return q.P(c - R * std::cos(t), zs + R * std::sin(t), out); };
        const float R0 = r + .035f, R1 = r + .19f;
        m.quad(P(b, R0, .1f), P(a, R0, .1f), P(a, R1, .1f), P(b, R1, .1f), q.N(), M_GRANITE, col.scale(1.03f), {0, 0},
               {.1f, .15f});
        m.quad(P(b, R1, .1f), P(a, R1, .1f), P(a, R1, .06f), P(b, R1, .06f), M_GRANITE, col.scale(.9f));
        m.quad(P(a, R0, .1f), P(b, R0, .1f), P(b, R0, .06f), P(a, R0, .06f), M_GRANITE, col.scale(.8f));
    }
    for (int s = -1; s <= 1; s += 2) {
        const float a = c + float(s) * (r - .02f), b = c + float(s) * (r + .33f);
        q.slab(m, std::min(a, b), std::max(a, b), zs - .1f, zs + .05f, 0, .13f, M_GRANITE, col);
        for (float z = z0 + .6f; z < zs - .2f; z += .66f)
            q.slab(m, std::min(c + float(s) * r, c + float(s) * w), std::max(c + float(s) * r, c + float(s) * w), z,
                   z + .007f, .06f, .0725f, M_PLAIN, JOINT);
    }
    q.slab(m, c - r - .14f, c + r + .14f, top - .02f, top + .07f, 0, .15f, M_GRANITE, col.scale(.94f));
}
// Two tall leaves under a half round light. The panes end in small arches.
void archedLeaves(Mesh& m, const Wall& q, float c, float r, float z0, float zs, float panel, int bars, int seed) {
    const float D = -.24f;
    glass(m, q, c - r, c + r, z0, zs + r, D - .01f, seed);
    const int n = 18;
    auto ring = [&](float R0, float R1, float out, Color col) {
        for (int k = 0; k < n; k++) {
            const float a = PI * float(k) / float(n), b = PI * float(k + 1) / float(n);
            auto P = [&](float t, float R, float o) { return q.P(c - R * std::cos(t), zs + R * std::sin(t), o); };
            m.quad(P(b, R0, out), P(a, R0, out), P(a, R1, out), P(b, R1, out), q.N(), M_PLAIN, col, {0, 0}, {1, 1});
            m.quad(P(a, R0, out), P(b, R0, out), P(b, R0, D), P(a, R0, D), M_PLAIN, col.scale(.85f));
        }
    };
    ring(r - .03f, r, -.06f, LINE);
    ring(r - .11f, r - .03f, -.11f, SASH);
    for (int e = 0; e < 2; e++) {
        const float s = e ? -1.f : 1.f, u = c - s * r;
        bar(m, q, std::min(u, u + s * .03f), std::max(u, u + s * .03f), z0, zs, D, -.06f, LINE);
        bar(m, q, std::min(u + s * .03f, u + s * .11f), std::max(u + s * .03f, u + s * .11f), z0, zs, D, -.11f);
    }
    bar(m, q, c - r + .03f, c + r - .03f, zs - .09f, zs + .03f, D, -.09f);
    bar(m, q, c - .06f, c + .06f, z0, zs - .09f, D, -.09f);
    const float w = r - .11f - .06f, h = w / 2 - .055f, foot = z0 + panel, top = zs - .16f;
    for (int e = -1; e <= 1; e += 2) {
        const float x = c + float(e) * (.06f + w / 2);
        Ring hole = archOutline(x, h, foot + (panel > .6f ? h : 0.f), top - h, 10);
        if (panel > .6f) {  // round at the foot as well
            hole.clear();
            for (int k = 0; k <= 10; k++)
                hole.push_back({x + h * std::cos(PI * float(k) / 10), top - h + h * std::sin(PI * float(k) / 10)});
            for (int k = 0; k <= 10; k++)
                hole.push_back({x - h * std::cos(PI * float(k) / 10), foot + h - h * std::sin(PI * float(k) / 10)});
        }
        figure(m, q, boxOutline(x - w / 2, x + w / 2, z0, zs - .09f), hole, D, -.13f, M_PLAIN, SASH);
        bar(m, q, x - w / 2 + .07f, x + w / 2 - .07f, z0 + .1f, foot - .1f, -.13f, -.118f, SASH.scale(.95f));
        for (int k = 1; k <= bars; k++) {
            const float z = lerp(foot, top - h * .3f, float(k) / float(bars + 1));
            bar(m, q, x - h, x + h, z - .012f, z + .012f, D, -.15f);
        }
    }
}
void ironwork(Mesh& m, vec3 a, vec3 b, float h) {  // rail with rings in a row under the hand
    const Color iron(30, 32, 34);
    const float L = length(b - a);
    const vec3 d = (b - a) / L, up(0, 1, 0);
    auto P = [&](float s, float z) { return a + d * s + up * z; };
    m.tube(P(0, h), P(L, h), .022f, .022f, 6, M_STEEL, iron);
    for (float z : {.09f, h - .19f}) m.tube(P(0, z), P(L, z), .011f, .011f, 5, M_STEEL, iron);
    const int n = std::max(2, int(L / .118f));
    for (int k = 0; k <= n; k++) {
        const float s = L * float(k) / float(n);
        m.tube(P(s, k % 9 ? .09f : 0.f), P(s, k % 9 ? h - .19f : h), k % 9 ? .0075f : .014f, k % 9 ? .0075f : .014f, 4,
               M_STEEL, iron);
        if (k == n) break;
        const float c = s + L / float(n) / 2;
        vec3 last = P(c + .052f, h - .1f);
        for (int i = 1; i <= 8; i++) {
            const float t = 2 * PI * float(i) / 8;
            const vec3 p = P(c + .052f * std::cos(t), h - .1f + .075f * std::sin(t));
            m.tube(last, p, .006f, .006f, 4, M_STEEL, iron);
            last = p;
        }
        if (k % 3 == 1) {  // a leaf of iron on every third bar
            const vec3 o = P(s, .42f);
            m.quad(o - d * .03f, o - up * .07f, o + d * .03f, o + up * .07f, M_STEEL, iron);
            m.quad(o + up * .07f, o + d * .03f, o - up * .07f, o - d * .03f, M_STEEL, iron);
        }
    }
}
void handrail(Mesh& m, vec3 a, vec3 b, bool from, bool to) {
    const Color steel(186, 188, 190);
    const vec3 up(0, .92f, 0);
    m.tube(a + up, b + up, .021f, .021f, 8, M_ALLOY, steel, true);
    m.tube(a + up * .5f, b + up * .5f, .014f, .014f, 6, M_ALLOY, steel, true);
    if (from) m.tube(a - up * .1f, a + up, .021f, .021f, 8, M_ALLOY, steel);
    if (to) m.tube(b - up * .1f, b + up, .021f, .021f, 8, M_ALLOY, steel);
}

struct North {  // the front; u counts from its eastern corner
    const World& w;
    Mesh& m;
    const Wall q;
    float P;
    float z(float h) const { return P + h; }

    void wing(const Wall& e, const std::vector<float>& at, int seed) const {
        std::vector<Open> o;
        for (float x : at)
            for (int f = 0; f < 2; f++)
                o.push_back(
                    {x - HALF, x + HALF, z(f ? HIGH0 : LOW0), z(f ? HIGH1 : LOW1), OK::Void, false, 0, uint32_t(seed)});
        pierce(m, e, z(.42f), z(WALL), o, M_PLASTER, LIME);
        for (auto& k : o) {
            const float c = (k.u0 + k.u1) / 2;
            const bool low = k.z0 < z(3);
            reveal(m, e, boxOutline(k.u0, k.u1, k.z0, k.z1), .22f, ST.scale(.86f));
            hood(m, e, c, k.z0, k.z1, ST);
            casement(m, e, c, k.z0, k.z1, low ? .82f : 0, ++seed);
        }
    }
    void middle(float c, float H) const {
        const Wall k = part(q, c - H, c + H, .28f);
        for (float u : {c - H, c + H}) {
            const Wall j = u < c ? Wall(q.at(u), q.at(u, .28f)) : Wall(q.at(u, .28f), q.at(u));
            j.rect(m, 0, .28f, P - .8f, z(WALL), 0, M_GRANITE, ST);
        }
        const float R = .635f, DR = .82f, lowS = 3.93f, highS = 8.92f, floor = 6.02f, sill = .83f, doorS = 4.15f;
        const float X[3] = {H - 2.24f, H, H + 2.24f};
        std::vector<Open> o;
        for (int i = 0; i < 3; i++) {
            if (i != 1) o.push_back({X[i] - R, X[i] + R, z(LOW0), z(lowS + R), OK::Void, true, 0, 1});
            else o.push_back({H - DR, H + DR, z(sill), z(doorS + DR), OK::Void, true, 0, 1});
            o.push_back({X[i] - R, X[i] + R, z(floor), z(highS + R), OK::Void, true, 0, 1});
        }
        pierce(m, k, z(.42f), z(WALL), o, M_PLASTER, LIME);
        for (int i = 0; i < 3; i++) {
            if (i != 1) {
                reveal(m, k, archOutline(X[i], R, z(LOW0), z(lowS)), .26f, ST.scale(.86f));
                archedLeaves(m, k, X[i], R, z(LOW0), z(lowS), .92f, 0, 40 + i);
                archFrame(m, k, X[i], R, z(LOW0 - .16f), z(lowS), z(5.24f), ST);
                k.slab(m, X[i] - R - .3f, X[i] + R + .3f, z(LOW0 - .17f), z(LOW0), -.02f, .13f, M_GRANITE,
                       ST.scale(.95f));
            }
            reveal(m, k, archOutline(X[i], R, z(floor), z(highS)), .26f, ST.scale(.86f));
            archedLeaves(m, k, X[i], R, z(floor), z(highS), .5f, 2, 50 + i);
            archFrame(m, k, X[i], R, z(floor), z(highS), z(10.22f), ST);
        }
        archFrame(m, k, H, DR, z(sill), z(doorS), z(5.24f), ST);
        door(k, H, DR, sill, doorS);
        for (float u : {0.f, k.L - .55f}) {  // the pilasters on either hand
            k.slab(m, u, u + .55f, P - .8f, z(WALL), 0, .13f, M_GRANITE, ST);
            k.slab(m, u - .05f, u + .6f, P - .8f, z(.9f), 0, .2f, M_GRANITE, ST.scale(.9f));
            for (float h = 1.5f; h < WALL; h += .74f)
                k.slab(m, u, u + .55f, z(h), z(h) + .007f, .1f, .1325f, M_PLAIN, JOINT);
        }
        // the balcony: a slab on two mouldings
        k.slab(m, .2f, k.L - .2f, z(5.33f), z(5.52f), 0, .24f, M_GRANITE, ST.scale(.94f));
        k.slab(m, .1f, k.L - .1f, z(5.52f), z(5.74f), 0, .46f, M_GRANITE, ST.scale(.96f));
        k.slab(m, 0, k.L, z(5.74f), z(5.98f), 0, .8f, M_GRANITE, ST);
        const float a = .07f, b = k.L - .07f, out = .73f, y = z(5.98f);
        ironwork(m, k.P(a, y, .02f), k.P(a, y, out), 1.02f);
        ironwork(m, k.P(a, y, out), k.P(b, y, out), 1.02f);
        ironwork(m, k.P(b, y, out), k.P(b, y, .02f), 1.02f);
        Rng g(77);
        for (float u : {1.05f, 3.3f, 4.55f, 6.9f}) {  // pots with geraniums
            const vec3 p = k.P(u, y, .5f);
            m.tube(p, p + vec3(0, .22f, 0), .08f, .12f, 10, M_PLAIN, Color(120, 92, 74), true);
            bush(m, g, p + vec3(0, .16f, 0), .13f, .24f, 15, 40, .08f);
            flowerHead(m, g, p + vec3(.04f, .4f, .03f), .045f, Color(206, 40, 36), true);
        }
        // the round gable with the arms of the municipality; its foot stands in the parapet
        const float zg = z(WALL + 1.0f);
        k.slab(m, -.05f, k.L + .05f, zg - .05f, zg + .42f, -.45f, .16f, M_GRANITE, OLD);
        lunette(m, k, H, zg + .4f, 3.55f, 3.1f, -.35f, .06f, M_GRANITE, OLD);
        lunette(m, k, H, zg + .4f, 3.68f, 3.22f, -.4f, .2f, M_GRANITE, OLD.scale(.95f), .9f);
        arms(m, part(k, 0, k.L, .02f), H, zg + .75f, 1.5f);
        for (float u : {c - H - .45f, c + H + .45f}) wallLantern(m, q, u, z(4.95f));
        // a yellow board beside the door that says what the house is
        k.slab(m, H + 1.17f, H + 1.42f, z(1.75f), z(3.95f), 0, .1f, M_PLAIN, Color(226, 176, 44));
        const char* word = "BIBLIOTECA";
        for (int i = 0; i < 10; i++)
            plainLetters(m, std::string(1, word[i]), k.P(H + 1.225f, z(3.62f - .19f * float(i)), .104f), k.D(),
                         {0, 1, 0}, .13f, Color(40, 40, 44));
    }
    void door(const Wall& k, float H, float R, float sill, float zs) const {
        const Color wood(58, 38, 30), iron(30, 34, 32);
        reveal(m, k, archOutline(H, R, z(sill), z(zs)), .5f, ST.scale(.8f));
        const float D = -.42f;
        k.rect(m, H - R, H + R, z(sill), z(zs + R), D - .03f, M_PLAIN, Color(20, 18, 17));
        for (int e = 0; e < 2; e++) {  // leaves with four panels each
            const float a = e ? H + .012f : H - R + .03f, b = e ? H + R - .03f : H - .012f;
            k.slab(m, a, b, z(sill + .02f), z(zs - .06f), D - .03f, D + .04f, M_WOOD, wood);
            const float h = (zs - .06f - sill) / 4;
            for (int i = 0; i < 4; i++)
                k.slab(m, a + .1f, b - .1f, z(sill + .08f + h * float(i)), z(sill - .04f + h * float(i + 1)), D + .04f,
                       D + .065f, M_WOOD, wood.scale(1.2f));
        }
        k.slab(m, H - R, H + R, z(zs - .06f), z(zs + .06f), D - .03f, D + .09f, M_WOOD, wood.scale(1.1f));
        for (int i = 0; i <= 10; i++) {  // a fan of iron over them
            const float t = PI * float(i) / 10;
            m.tube(k.P(H + .17f * std::cos(t), z(zs + .06f) + .17f * std::sin(t), D + .05f),
                   k.P(H + (R - .05f) * std::cos(t), z(zs + .06f) + (R - .08f) * std::sin(t), D + .05f), .012f, .012f,
                   5, M_STEEL, iron);
        }
        for (float r : {.17f, .5f}) {
            vec3 last = k.P(H + r, z(zs + .06f), D + .05f);
            for (int i = 1; i <= 16; i++) {
                const float t = PI * float(i) / 16;
                const vec3 p = k.P(H + r * std::cos(t), z(zs + .06f) + r * std::sin(t), D + .05f);
                m.tube(last, p, .012f, .012f, 5, M_STEEL, iron);
                last = p;
            }
        }
        // a landing and steps before the door, a ramp along the wall from the east
        const Color c(196, 188, 172);
        const float half = 1.55f, deep = 1.35f, top = z(sill);
        const float ground = w.floorAt(k.at(H, 2.6f)), rise = (top - ground) / 5;
        k.slab(m, H - half, H + half, ground - .5f, top, .0f, deep, M_GRANITE, c);
        for (int i = 1; i < 5; i++)
            k.slab(m, H - half, H + half, ground - .5f, top - rise * float(i), deep + .33f * float(i - 1),
                   deep + .33f * float(i), M_GRANITE, c.scale(i & 1 ? .95f : 1.f));
        const float u1 = H - half, u0 = u1 - 6.4f, foot = w.floorAt(k.at(u0, .7f)) + .02f;
        const vec3 a = k.P(u0, foot, 1.3f), b = k.P(u1, top, 1.3f), a2 = k.P(u0, foot, .0f), b2 = k.P(u1, top, .0f);
        m.quad(a, b, b2, a2, normalize(vec3(0, 1, 0)), M_GRANITE, c, {0, 0}, {6.4f, 1.3f});
        const vec3 low(0, -1.2f, 0);
        m.quad(a + low, b + low, b, a, k.N(), M_GRANITE, c.scale(.92f), {0, 0}, {6.4f, 1});
        m.quad(a2 + low, a + low, a, a2, -k.D(), M_GRANITE, c.scale(.92f), {0, 0}, {1.3f, 1});
        const vec3 in = k.N() * -.08f;
        for (int i = 0; i < 4; i++)
            handrail(m, mix(a, b, float(i) / 4) + in, mix(a, b, float(i + 1) / 4) + in, true, i == 3);
        for (float u : {H - half + .07f, H + half - .07f}) {
            const vec3 p = k.P(u, top, deep - .1f), e = k.P(u, ground, deep + 1.32f);
            handrail(m, p, e, true, true);
            if (u > H) handrail(m, k.P(u, top, .1f), p, true, false);
        }
    }
};

}  // namespace

void meshLibrary(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float P = hi + .05f, top = P + WALL;
    const Ring& r = b.fp;
    const Color dk(172, 158, 134);
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        const bool north = dot(q.n, SOUTH) < -.9f, south = dot(q.n, SOUTH) > .9f, east = dot(q.n, EAST) > .9f;
        q.rect(m, 0, q.L, lo - .6f, P + .42f, 0, M_GRANITE, dk);
        q.slab(m, 0, q.L, P + .02f, P + .42f, 0, .07f, M_GRANITE, dk.scale(.96f));
        for (float u = 1.4f; u < q.L; u += 1.55f)
            q.slab(m, u - .004f, u + .004f, P + .04f, P + .41f, .07f, .073f, M_PLAIN, JOINT);
        const North f{w, m, q, P};
        if (north) {
            const float c = q.L / 2, H = 3.95f;
            f.wing(part(q, 0, c - H), {2.8f, 5.95f}, 100);
            f.wing(part(q, c + H, q.L), {18.85f - c - H, 21.8f - c - H}, 200);
            f.middle(c, H);
            // the parapet that hides the roof on this side, weathered dark
            for (float s : {0.f, 1.f}) {
                const float a = s > 0 ? c + H - .05f : -.12f, e = s > 0 ? q.L + .12f : c - H + .05f;
                q.slab(m, a, e, top + 1.0f, top + 1.92f, -.38f, .1f, M_GRANITE, OLD);
                q.slab(m, a - .04f, e + .04f, top + 1.92f, top + 2.06f, -.46f, .2f, M_GRANITE, OLD.scale(1.06f));
                for (float u = a + 1.3f; u < e - .3f; u += 1.45f)
                    q.slab(m, u, u + .007f, top + 1.02f, top + 1.9f, .1f, .103f, M_PLAIN, JOINT.scale(.8f));
            }
            for (float u : {-.12f, q.L + .12f}) {  // it turns the corner
                const Wall t = u < 0 ? Wall(q.at(u, -1.5f), q.at(u, .1f)) : Wall(q.at(u, .1f), q.at(u, -1.5f));
                t.slab(m, 0, t.L, top + 1.0f, top + 1.92f, -.4f, 0, M_GRANITE, OLD);
                t.slab(m, -.06f, t.L + .06f, top + 1.92f, top + 2.06f, -.46f, .1f, M_GRANITE, OLD.scale(1.06f));
            }
            continue;
        }
        const int n = south ? 7 : 8;
        std::vector<float> at;
        for (int k = 0; k < n; k++) at.push_back(2.8f + (q.L - 5.6f) * float(k) / float(n - 1));
        f.wing(q, at, int(i) * 300);
        for (float u : {1.45f, q.L * .63f, q.L - 1.05f})
            m.tube(q.P(u, P + .05f, .16f), q.P(u, top, .16f), .055f, .055f, 8, M_STEEL, Color(34, 36, 38));
        if (east) {  // tile picture between the middle windows, box of the electricity company
            const float u = at[3] + 1.4f;
            q.slab(m, u - .7f, u + .7f, P + 4.42f, P + 5.32f, 0, .03f, M_PLASTER, Color(232, 236, 240));
            tilePicture(m, q, u, P + 4.87f, 1.36f, .88f);
            const float k = 2.2f;
            q.slab(m, k, k + .62f, P, P + 1.02f, 0, .26f, M_CONCRETE, Color(196, 190, 180));
            q.slab(m, k - .03f, k + .65f, P + 1.02f, P + 1.08f, 0, .3f, M_CONCRETE, Color(184, 178, 168));
            wallLantern(m, q, .35f, P + 5.2f);
        }
    }
    // corner piers in courses, string course, cornice in steps, round tiles along its edge
    auto pier = [&](float z0, float z1, float wide, float out, Color c) {
        for (size_t i = 0; i < r.size(); i++) {
            const Wall q(r[i], r[(i + 1) % r.size()]);
            q.slab(m, -out, wide, z0, z1, 0, out, M_GRANITE, c);
            q.slab(m, q.L - wide, q.L + out, z0, z1, 0, out, M_GRANITE, c);
        }
    };
    pier(P - .25f, top, .82f, .09f, ST);
    pier(P - .28f, P + .88f, .88f, .17f, ST.scale(.92f));
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        for (float z = P + 1.35f; z < top - .2f; z += .62f)
            for (float u : {-.09f, q.L - .82f}) q.slab(m, u, u + .91f, z, z + .008f, .09f, .093f, M_PLAIN, JOINT);
    }
    auto ledge = [&](float z, float h, float out, Color c) { band(m, r, z, z + h, out, c); };
    ledge(P + COURSE, .12f, .07f, ST);
    ledge(P + COURSE + .12f, .2f, .11f, ST);
    ledge(P + COURSE + .32f, .08f, .16f, ST.scale(.95f));
    ledge(top - .02f, .36f, .1f, ST);
    ledge(top + .34f, .14f, .2f, ST.scale(.97f));
    ledge(top + .48f, .24f, .32f, ST);
    ledge(top + .72f, .28f, .5f, ST.scale(.92f));
    const float pitch = .42f, eave = top + 1.02f + .5f * pitch;
    const Color roof(140, 94, 78);  // brown with age
    hipRoof(m, r, .5f, eave, pitch, 9, roof, dk);
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        if (dot(q.n, SOUTH) > -.9f)
            eaveTiles(m, q.P(-.5f, top + 1.07f, .56f), q.P(q.L + .5f, top + 1.07f, .56f), q.N(), roof, .21f);
    }
    roofLantern(m, r, eave, pitch);
}

}  // namespace vv
