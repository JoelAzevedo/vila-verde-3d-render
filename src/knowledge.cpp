// The House of Knowledge, a building by Eduardo Souto de Moura on the north side of Praca 5 de Outubro: one low body
// behind a skin of dark green glass, with a band of zinc that grows from west to east and vines on wires before it. The
// joints, doors and heights of the long side were read from two street pictures of May 2024, the outline and the roof
// from the aerial photo of 2025.
#include <functional>
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
const vec2 SW(70.4f, 365.8f), SE(123.3f, 345.3f), NE(128.f, 361.6f), NN(84.3f, 371.1f), NW(72.1f, 372.9f);
const float SILL = 87.45f;  // top of the glass under the zinc, metres above the sea
const Color GREEN(66, 90, 80, 0), FRAME(50, 54, 54), ZINC(86, 93, 95), PLINTH(150, 150, 144);

vec3 onUnit(Rng& g) {
    const float z = g.range(-1, 1), a = g.f() * 2 * PI, r = std::sqrt(1 - z * z);
    return {r * std::cos(a), z, r * std::sin(a)};
}
float topAt(float u) { return u < 39 ? 87.55f + .0231f * u : 88.45f + .031f * (u - 39); }  // u along the south side

// Glass between slim posts, from the plinth up to a line that may rise.
void skin(Mesh& m, const World& w, const Wall& q, const std::vector<float>& joints,
          const std::function<float(float)>& top, float lift) {
    auto foot = [&](float u) { return w.ter.at(q.at(u, .3f)) + lift; };
    for (size_t k = 0; k + 1 < joints.size(); k++) {
        const float a = joints[k], b = joints[k + 1], za = foot(a), zb = foot(b), ta = top(a), tb = top(b);
        const Color g = GREEN.withA(int(clampv((b - a) * 50.f, 1.f, 255.f)));
        const float low = std::min(za, zb) - .5f;
        q.slab(m, a, b, low, std::min(za, zb), -.1f, .16f, M_CONCRETE, PLINTH);  // the plinth steps with the ground
        const uint32_t i = m.vert(q.P(a, std::min(za, zb)), q.N(), M_CURTAIN, 0, 0, g);
        m.vert(q.P(b, std::min(za, zb)), q.N(), M_CURTAIN, b - a, 0, g);
        m.vert(q.P(b, tb), q.N(), M_CURTAIN, b - a, tb - zb, g);
        m.vert(q.P(a, ta), q.N(), M_CURTAIN, 0, ta - za, g);
        m.tri(i, i + 1, i + 2);
        m.tri(i, i + 2, i + 3);
        q.slab(m, a - .028f, a + .028f, std::min(za, foot(std::max(0.f, a - .5f))) - .02f, ta, -.05f, .035f, M_STEEL,
               FRAME);
        q.slab(m, a, b, std::min(za, zb), std::min(za, zb) + .05f, -.05f, .04f, M_STEEL, FRAME);
        q.slab(m, a, b, std::min(ta, tb) - .05f, std::min(ta, tb), -.05f, .04f, M_STEEL, FRAME);
    }
    const float e = joints.back();
    q.slab(m, e - .028f, e + .028f, foot(e) - .02f, top(e), -.05f, .035f, M_STEEL, FRAME);
}
// Sheets of zinc with upright folds, between two lines.
void zinc(Mesh& m, const Wall& q, float u0, float u1, const std::function<float(float)>& lo,
          const std::function<float(float)>& hi, float out, bool fine) {
    const int n = std::max(1, int((u1 - u0) / (fine ? .43f : 3.f) + .5f));
    for (int k = 0; k < n; k++) {
        const float a = lerp(u0, u1, float(k) / float(n)), b = lerp(u0, u1, float(k + 1) / float(n));
        const Color c = ZINC.scale(.95f + .1f * hash2(k, int(u0 * 3 + 50), 11));
        const uint32_t i = m.vert(q.P(a, lo(a), out), q.N(), M_STEEL, a, 0, c);
        m.vert(q.P(b, lo(b), out), q.N(), M_STEEL, b, 0, c);
        m.vert(q.P(b, hi(b), out), q.N(), M_STEEL, b, 1, c);
        m.vert(q.P(a, hi(a), out), q.N(), M_STEEL, a, 1, c);
        m.tri(i, i + 1, i + 2);
        m.tri(i, i + 2, i + 3);
        if (fine && k)
            m.tube(q.P(a, lo(a), out + .01f), q.P(a, hi(a), out + .01f), .011f, .011f, 4, M_STEEL, ZINC.scale(.86f));
    }
}
// A double door of clear glass in a dark frame.
void door(Mesh& m, const World& w, const Wall& q, float a, float b, float up, float head) {
    const float z = w.ter.at(q.at((a + b) / 2, .5f)) + .05f;
    q.slab(m, a, b, z - .5f, z, -.3f, .16f, M_CONCRETE, PLINTH);
    const float mid = (a + b) / 2, h = z + up;
    for (int k = 0; k < 2; k++) {
        const float u0 = k ? mid : a, u1 = k ? b : mid;
        m.quad(q.P(u0, z, -.05f), q.P(u1, z, -.05f), q.P(u1, h, -.05f), q.P(u0, h, -.05f), q.N(), M_SHOP,
               Color(int((u1 - u0) / 4 * 255), int(up / 4 * 255), 3 * 32 + 9, 120), {0, 0}, {u1 - u0, up});
        for (float u : {u0, u1}) q.slab(m, u - .035f, u + .035f, z, h, -.08f, .03f, M_STEEL, FRAME);
        q.slab(m, u0, u1, z, z + .08f, -.08f, .03f, M_STEEL, FRAME);
        q.slab(m, u0, u1, h - .06f, h, -.08f, .03f, M_STEEL, FRAME);
        const float grip = k ? mid + .09f : mid - .09f;
        m.tube(q.P(grip, z + .85f, .07f), q.P(grip, z + 1.35f, .07f), .013f, .013f, 6, M_ALLOY, Color(186, 190, 192),
               true);
    }
    if (head > h + .1f) {
        m.quad(q.P(a, h, -.02f), q.P(b, h, -.02f), q.P(b, head, -.02f), q.P(a, head, -.02f), q.N(), M_CURTAIN,
               GREEN.withA(int((b - a) * 50)), {0, 0}, {b - a, head - h});
        q.slab(m, a, b, head - .05f, head, -.05f, .04f, M_STEEL, FRAME);
    }
}
// Vines on wires: old stems at the posts, a long line of leaves, shoots that hang down.
void vines(Mesh& m, const World& w, const Wall& q, const std::vector<float>& posts,
           const std::function<float(float)>& line, uint64_t seed) {
    Rng g(seed);
    const float out = 1.05f;
    const Color steel(70, 74, 74), stem(84, 70, 56);
    for (size_t k = 0; k < posts.size(); k++) {
        const float u = posts[k], z = w.ter.at(q.at(u, out)), h = line(u);
        m.tube(q.P(u, z - .2f, out), q.P(u, h + .42f, out), .017f, .015f, 5, M_STEEL, steel, true);
        m.tube(q.P(u, h + .1f, out), q.P(u, h + .1f, 0), .008f, .008f, 4, M_STEEL, steel);
        vec3 was = q.P(u + .06f, z - .05f, out + .03f);  // the stem winds up along the post
        for (int i = 1; i <= 7; i++) {
            const float t = float(i) / 7;
            const vec3 p = q.P(u + .05f * std::cos(t * 9), lerp(z, h, t), out + .05f * std::sin(t * 9));
            m.tube(was, p, .028f - .012f * t, .026f - .012f * t, 5, M_BARK, stem);
            was = p;
        }
        for (int i = 0; i < 26; i++) {  // leaves down the stem
            const float t = g.f() * g.f();
            const vec3 d = onUnit(g);
            twig(m, g, q.P(u + g.range(-.22f, .22f), h - t * 1.7f, out + g.range(-.18f, .22f)), d, g.range(.16f, .28f),
                 15, .9f);
        }
        if (k + 1 == posts.size()) break;
        const float v = posts[k + 1];
        for (float up : {-.12f, .1f, .34f})
            m.tube(q.P(u, h + up, out), q.P(v, line(v) + up, out), .0045f, .0045f, 3, M_STEEL, steel);
        m.tube(q.P(u, h - .02f, out), q.P(lerp(u, v, .9f), line(lerp(u, v, .9f)) + .02f, out), .016f, .008f, 5, M_BARK,
               stem);
        const int n = int((v - u) * 170);
        for (int i = 0; i < n; i++) {
            const float s = g.range(u - .2f, v + .2f), e = g.range(-.3f, .3f) + g.range(-.12f, .16f);
            const vec3 d = normalize(q.N() * g.range(-.4f, 1.f) + vec3(0, g.range(-.2f, .8f), 0));
            twig(m, g, q.P(s, line(s) + e * (.8f + .4f * std::sin(s * 2.3f)), out + g.range(-.4f, .42f)), d,
                 g.range(.24f, .4f), g.f() < .1f ? 3 : 15, g.range(.85f, 1.f));
        }
        for (int i = 0; i < int((v - u) * 2.2f); i++) {  // hanging shoots
            const float s = g.range(u, v), l = g.range(.3f, .95f), o = out + g.range(-.1f, .35f);
            for (float t = 0; t < l; t += .11f)
                twig(m, g, q.P(s + g.range(-.07f, .07f), line(s) - .25f - t, o), onUnit(g), g.range(.13f, .22f), 15,
                     .85f);
        }
    }
}
}  // namespace

Ring knowledgeOutline() { return {SW, SE, NE, NN, NW}; }

void meshKnowledge(const World& w, const Building&, Mesh& m) {
    const Wall south(SW, SE), east(SE, NE), north(NE, NN), back(NN, NW), west(NW, SW);
    auto sill = [](float) { return SILL; };
    // ---- the long side: panes 1.9 m wide, two doors where the paths arrive
    skin(m, w, south, {0, 1.6f, 3.4f, 5.2f, 7.05f, 8.9f, 10.75f, 12.62f}, sill, .4f);
    door(m, w, south, 12.68f, 14.32f, 2.15f, SILL);
    skin(m, w, south, {14.4f, 16.4f, 18.3f, 20.3f, 22.25f, 24.2f, 26.1f, 28.05f, 30.f, 31.9f, 33.8f, 35.55f, 37.25f},
         sill, .12f);
    door(m, w, south, 37.32f, 39.12f, 2.62f, SILL);
    zinc(m, south, 0, 39.2f, sill, topAt, .02f, true);
    skin(m, w, south, {39.2f, 40.95f, 42.7f, 44.55f, 46.4f, 48.3f, 50.3f, 52.3f, 54.4f, south.L}, topAt, .1f);
    south.slab(m, 39.12f, 39.24f, SILL - .3f, topAt(39.2f) + .02f, -.1f, .06f, M_STEEL, FRAME);
    // ---- the side towards the main street, glass and then zinc; the other sides are seen by nobody but the car park
    const float a = topAt(south.L), b = a + .5f;
    auto eastTop = [&](float u) { return lerp(a, b, u / east.L); };
    skin(m, w, east, {0, 1.95f, 3.9f, 5.85f, 7.8f, 9.75f, 11.7f}, eastTop, .05f);
    auto ground = [&](const Wall& q) { return [&w, q](float u) { return w.ter.at(q.at(u, .3f)) - .4f; }; };
    zinc(m, east, 11.7f, east.L, ground(east), eastTop, .02f, true);
    const float c = 87.95f, d = topAt(0);
    zinc(m, north, 0, north.L, ground(north), [&](float u) { return lerp(b, c, u / north.L); }, .02f, true);
    zinc(m, back, 0, back.L, ground(back), [&](float u) { return lerp(c, d, u / back.L); }, .02f, true);
    skin(m, w, west, {0, 1.75f, 3.5f}, [&](float) { return d; }, .3f);
    door(m, w, west, 3.55f, 5.25f, 2.2f, d);
    skin(m, w, west, {5.3f, west.L}, [&](float) { return d; }, .3f);
    // ---- the roof slopes with the zinc: gravel, a wide edge of sheet, a small court with a tree
    const float over = .08f;
    auto roofAt = [&](vec2 p) {  // plane through three corners
        const vec2 u = SE - SW, v = NE - SW;
        const float det = cross(u, v), s = cross(p - SW, v) / det, t = cross(u, p - SW) / det;
        return d + s * (a - d) + t * (b - d);
    };
    auto cover = [&](const Poly& p, Mat mt, Color col, float up) {
        Ring v;
        std::vector<uint32_t> idx;
        triangulate(p, v, idx);
        const uint32_t k = uint32_t(m.v.size());
        for (vec2 q : v) m.vert(toWorld(q, roofAt(q) + up), {0, 1, 0}, mt, q.x, q.y, col);
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            const bool turn = cross(v[idx[i + 1]] - v[idx[i]], v[idx[i + 2]] - v[idx[i]]) < 0;
            m.tri(k + idx[i], k + idx[i + (turn ? 2 : 1)], k + idx[i + (turn ? 1 : 2)]);
        }
    };
    Ring court = {{114.9f, 360.4f}, {113.1f, 352.8f}, {117.8f, 350.9f}, {119.7f, 358.5f}};
    makeCCW(court);
    Ring hole(court.rbegin(), court.rend());
    const Paths whole = {toPath(knowledgeOutline())};
    const Ring band = {SW, SE, NE, east.at(east.L - 3.f, -2.2f), east.at(3.4f, -2.2f), south.at(1.6f, -3.3f)};
    cover({knowledgeOutline(), {hole}}, M_GRAVEL, Color(178, 174, 166), over);
    for (const Poly& p : toPolys(subtract(intersect(whole, {toPath(band)}), {toPath(court)})))
        cover(p, M_STEEL, Color(142, 152, 160), over + .03f);
    for (size_t i = 0; i < court.size(); i++) {
        const Wall q(court[(i + 1) % court.size()], court[i]);
        const float z = roofAt(q.at(q.L / 2)) + over;
        q.rect(m, 0, q.L, w.ter.at(q.at(q.L / 2)) - .2f, z, 0, M_CURTAIN, GREEN.withA(95));
    }
    for (vec2 p : {vec2(79.3f, 368.6f), vec2(86.4f, 366.8f), vec2(104.4f, 360.6f)}) {  // machines
        const Site s(m, p, 113, roofAt(p) + over, true);
        s.box(0, 0, .8f, 1.3f, 0, .75f, M_STEEL, Color(212, 214, 212), true);
        s.box(1.6f, .4f, .45f, .7f, 0, .5f, M_STEEL, Color(196, 198, 196), true);
    }
    // ---- vines before the glass: low on the zinc, up at the edge where the glass is tall
    vines(
        m, w, south, {2.6f, 7.f, 11.2f, 15.4f, 19.9f, 24.6f, 28.9f, 33.2f, 37.f}, [](float) { return SILL + .02f; },
        41);
    vines(m, w, south, {39.6f, 43.6f, 47.9f, 52.4f, 56.f}, [](float u) { return topAt(u) - .12f; }, 42);
    vines(m, w, east, {1.2f, 5.2f, 9.2f, 12.6f}, [&](float u) { return eastTop(u) - .1f; }, 43);
}
}  // namespace vv
