// Two buildings of Avenida Dr. Bernardo Brito Ferreira, opposite the hospital. The white one stands at the mouth of
// the lane: an end wall that leans, three boxes of dark metal with windows in them, and storeys that turn away from
// each other like the leaves of a fan. Next to it is an arcade of the seventies, eight bays of dark glass between black
// posts, each a little askew. Corners and heights were worked out from street pictures of June 2026 taken from seven
// places, the backs and roofs from the aerial photo of 2025.
#include <iterator>

#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
const Color WHITE_(250, 250, 248, 244), LIP(224, 227, 228), GREY(196, 199, 201), DARKMETAL(62, 67, 73),
    SLATE(92, 97, 104), GLASS_(74, 92, 98), SMOKED(56, 50, 48), STONE_(218, 209, 192, 96), BLACK_(34, 36, 40),
    CASTDARK(104, 99, 92, 120);
const vec2 SW(165.89f, 391.69f), SE(174.02f, 384.87f), PW(164.46f, 392.89f);  // foot of the end wall; storeys above
const vec2 N1(173.85f, 414.f), N0(179.4f, 420.f), E0(194.9f, 401.8f), B0(181.6f, 415.7f);
const vec2 YS(177.45f, 421.75f), YN(200.4f, 454.7f);  // the arcade, from south to north
constexpr int BAYS = 8;                               // pillars; the glass front has joints of its own
constexpr float ARCADE = 90.45f, SOFFIT = 93.45f;

Paths::value_type path(Ring q) {
    makeCCW(q);
    return toPath(q);
}
void level(Mesh& m, const Paths& what, float z, bool up, Mat mt, Color c) {
    for (const Poly& p : toPolys(what)) {
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        const uint32_t k = uint32_t(m.v.size());
        for (vec2 a : v) m.vert(toWorld(a, z), {0, up ? 1.f : -1.f, 0}, mt, a.x, a.y, c);
        for (size_t i = 0; i + 2 < ix.size(); i += 3) {
            const bool turn = (cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0) == up;
            m.tri(k + ix[i], k + ix[turn ? i + 2 : i + 1], k + ix[turn ? i + 1 : i + 2]);
        }
    }
}
Ring firstOf(const Paths& p) {
    const Polys q = toPolys(p);
    return q.empty() ? Ring() : q[0].outer;
}
// A ledge of sheet metal round a floor: it stands out a little and closes what is below it.
void ledge(Mesh& m, const Ring& r, float z0, float z1, float out, Color c, Color above) {
    const Paths big = inflate({path(r)}, out, true);
    walls(m, firstOf(big), z0, z1, M_PLAIN, c);
    level(m, big, z1, true, M_CONCRETE, above);
    level(m, big, z0, false, M_PLAIN, c.scale(.86f));
}
struct Pane {
    float u0, u1;
};
// One storey: a white wall with a ribbon of windows, thick posts between them.
void ribbon(Mesh& m, vec2 a, vec2 b, float foot, float sill, float head, const std::vector<Pane>& w, float mullion,
            bool fine) {
    const Wall q(a, b);
    q.rect(m, 0, q.L, foot, w.empty() ? head : sill, 0, M_PLASTER, WHITE_);
    if (w.empty()) return;
    const float deep = -.14f;
    float u = 0;
    for (const Pane& p : w) {
        if (p.u0 > u + .01f) q.rect(m, u, p.u0, sill, head, 0, M_PLASTER, WHITE_);
        q.rect(m, p.u0, p.u1, sill, head, deep, M_CURTAIN, GLASS_.withA(int(mullion * 50)));
        m.quad(q.P(p.u0, sill, deep), q.P(p.u1, sill, deep), q.P(p.u1, sill, 0), q.P(p.u0, sill, 0), {0, 1, 0}, M_PLAIN,
               LIP, {0, 0}, {1, .1f});
        m.quad(q.P(p.u0, sill, 0), q.P(p.u0, sill, deep), q.P(p.u0, head, deep), q.P(p.u0, head, 0), q.D(), M_PLAIN,
               LIP, {0, 0}, {.1f, 1});
        m.quad(q.P(p.u1, sill, deep), q.P(p.u1, sill, 0), q.P(p.u1, head, 0), q.P(p.u1, head, deep), -q.D(), M_PLAIN,
               LIP, {0, 0}, {.1f, 1});
        if (fine) {
            const int n = std::max(1, int((p.u1 - p.u0) / mullion + .5f));
            for (int k = 0; k <= n; k++) {
                const float x = lerp(p.u0 + .025f, p.u1 - .025f, float(k) / float(n));
                q.slab(m, x - .025f, x + .025f, sill, head, deep, deep + .06f, M_STEEL, Color(206, 210, 212));
            }
            for (float z : {sill + .025f, head - .025f})
                q.slab(m, p.u0, p.u1, z - .025f, z + .025f, deep, deep + .06f, M_STEEL, Color(206, 210, 212));
        }
        u = p.u1;
    }
    if (u < q.L) q.rect(m, u, q.L, sill, head, 0, M_PLASTER, WHITE_);
}
// Panels of sheet metal: narrow joints along a face.
void joints(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float step, float out) {
    for (float z = z0 + step; z < z1 - .1f; z += step)
        q.rect(m, u0, u1, z - .008f, z + .008f, out, M_PLAIN, Color(168, 172, 174));
}
void shop(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float deep, int rnd, bool door, bool fine) {
    const float W = u1 - u0, H = z1 - z0;
    recess(m, q, u0, u1, z0, z1, deep, M_PLAIN, BLACK_, GREY);
    const float o = -deep + .02f;
    m.quad(q.P(u0, z0, o), q.P(u1, z0, o), q.P(u1, z1, o), q.P(u0, z1, o), q.N(), M_SHOP,
           Color(int(W / 4 * 255), int(H / 4 * 255), rnd, 255), {0, 0}, {W, H});
    if (!fine) return;
    const Color frame = door ? DARKMETAL : LIP;
    for (float u : {u0 + .03f, u1 - .03f}) q.slab(m, u - .03f, u + .03f, z0, z1, o, o + .06f, M_STEEL, frame);
    for (float z : {z0 + .03f, z1 - .03f}) q.slab(m, u0, u1, z - .03f, z + .03f, o, o + .06f, M_STEEL, frame);
    if (door) {
        q.slab(m, u0, u1, z0 + 2.2f, z0 + 2.26f, o, o + .06f, M_STEEL, frame);
        q.slab(m, u1 - .16f, u1 - .13f, z0 + .8f, z0 + 1.5f, o + .06f, o + .11f, M_ALLOY, Color(206, 210, 212));
    }
}

// ---------------------------------------------------------------- the white house
Ring floorOf(int k) {
    switch (k) {
        case 0: return {SW, SE, {190.9f, 398.9f}, E0, B0, {177.9f, 417.f}, {174.93f, 412.71f}};
        case 1: return {PW, {174.7f, 384.3f}, {192.1f, 397.9f}, E0, B0, N0, N1};
        case 2:
            return {PW,
                    {174.7f, 384.3f},
                    {192.1f, 397.9f},
                    E0,
                    {181.0f, 414.6f},
                    {178.4f, 415.f},
                    {172.8f, 409.3f},
                    {172.35f, 403.8f}};
        case 3:
            return {PW,
                    {173.8f, 385.1f},
                    {188.2f, 401.1f},
                    {191.6f, 405.3f},
                    {182.f, 414.6f},
                    {178.2f, 411.4f},
                    {174.9f, 404.7f},
                    {171.9f, 401.4f}};
        default:
            return {PW,
                    {173.8f, 385.1f},
                    {188.2f, 401.1f},
                    {191.6f, 405.3f},
                    {181.f, 415.4f},
                    {178.4f, 415.6f},
                    {172.35f, 409.6f},
                    {172.1f, 402.7f},
                    {171.9f, 401.4f}};
    }
}
void whiteHouse(const World& w, Mesh& m, bool fine) {
    const Color deck(172, 166, 156);
    struct Tier {
        float foot, sill, head, cap;
    };
    static const Tier T[4] = {
        {93.35f, 95.05f, 96.42f, 97.02f}, {97.02f, 98.75f, 100.25f, 100.87f}, {100.87f, 102.25f, 103.75f, 104.5f}, {}};
    // what is open on which side, metres from the left end as seen from outside
    static const std::vector<std::vector<Pane>> OPEN[3] = {
        {{},
         {{1.f, 5.2f}, {5.8f, 10.f}, {10.6f, 14.8f}, {15.4f, 19.6f}},
         {},
         {},
         {},
         {{.7f, 7.4f}},
         {{.8f, 4.5f}, {5.35f, 9.25f}, {9.8f, 13.6f}, {14.1f, 17.9f}, {18.4f, 22.2f}}},
        {{},
         {{1.f, 5.2f}, {5.8f, 10.f}, {10.6f, 14.8f}, {15.4f, 19.6f}},
         {},
         {},
         {},
         {{.6f, 7.3f}},
         {{1.f, 4.6f}},
         {{.7f, 4.4f}, {4.8f, 8.4f}, {8.85f, 12.1f}}},
        {{},
         {{1.f, 5.2f}, {5.8f, 10.f}, {10.6f, 14.8f}, {15.4f, 19.6f}},
         {},
         {},
         {{.4f, 4.2f}},
         {{.4f, 6.8f}},
         {{.4f, 3.6f}},
         {{.5f, 2.3f}, {2.7f, 6.3f}, {6.8f, 10.f}}}};
    for (int k = 0; k < 3; k++) {
        const Ring r = floorOf(k + 1);
        const Tier& t = T[k];
        for (size_t i = 0; i < r.size(); i++) {
            const vec2 a = r[i], b = r[(i + 1) % r.size()];
            ribbon(m, a, b, t.foot, t.sill, t.head, OPEN[k][i], k == 0 && i == 6 ? 1.92f : 1.86f, fine);
        }
        ledge(m, k == 2 ? floorOf(4) : r, t.head, t.cap, k == 2 ? .06f : .2f, LIP,
              k == 2 ? deck : Color(206, 202, 194));
    }
    ledge(m, floorOf(1), 93.35f, 93.98f, .2f, LIP, GREY);
    {  // the ends of the storeys beside the end wall
        const Wall q(PW, floorOf(1)[1]);
        const float right[3] = {q.L, q.L, q.L - 1.18f};
        for (int k = 0; k < 3; k++) {
            const float z0 = k ? T[k].foot - .3f : 93.35f, z1 = T[k].cap - (k == 2 ? 0 : .3f);
            q.rect(m, -.2f, right[k] + (k == 2 ? .06f : .2f), z0, z1, .215f, M_PLASTER, WHITE_);
            if (fine) joints(m, q, -.2f, right[k] + .2f, z0, z1, .6f, .22f);
        }
    }
    // the end wall itself, wider at its foot
    const Wall s(SW, SE);
    const float top = 105.32f, foot = 88.f, hi = 8.92f, lo = 10.76f, face = .42f, back = -.1f;
    auto edge = [&](float z) { return lerp(lo, hi, (z - 89.2f) / (top - 89.2f)); };
    {
        const Ring outline = {{0, foot}, {edge(foot), foot}, {hi, top}, {0, top}},
                   window = {{1.8f, 89.28f}, {4.52f, 89.28f}, {4.52f, 92.1f}, {1.8f, 92.1f}},
                   door = {{5.45f, 89.28f}, {6.22f, 89.28f}, {6.22f, 92.1f}, {5.45f, 92.1f}};
        for (const Poly& p : toPolys(subtract({path(outline)}, {path(window), path(door)}))) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const uint32_t k = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(s.P(a.x, a.y, face), s.N(), M_PLASTER, a.x, a.y, WHITE_);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const bool turn = cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0;
                m.tri(k + ix[i], k + ix[turn ? i + 2 : i + 1], k + ix[turn ? i + 1 : i + 2]);
            }
        }
        const Wall f = part(s, 0, s.L, face);
        recess(m, f, 1.8f, 4.52f, 89.28f, 92.1f, .16f, M_PLAIN, Color(206, 200, 172), GREY);
        f.rect(m, 1.84f, 4.48f, 89.32f, 90.8f, -.13f, M_PLAIN, Color(158, 62, 58));  // a sheet with a picture of fruit
        if (fine) f.slab(m, 3.13f, 3.19f, 89.28f, 92.1f, -.15f, -.09f, M_STEEL, LIP);
        recess(m, f, 5.45f, 6.22f, 89.28f, 92.1f, .16f, M_PLAIN, BLACK_, GREY);
        f.rect(m, 5.49f, 6.18f, 89.3f, 92.06f, -.13f, M_GLASS, Color(44, 176, 3 << 5 | 1 << 3 | 3, 0));
        const vec3 slope = normalize(s.D() * (top - foot) + vec3(0, edge(foot) - hi, 0));
        m.quad(s.P(edge(foot), foot, face), s.P(edge(foot), foot, back), s.P(hi, top, back), s.P(hi, top, face), slope,
               M_PLASTER, WHITE_, {0, 0}, {face - back, top - foot});
        m.quad(s.P(0, foot, back), s.P(0, foot, face), s.P(0, top, face), s.P(0, top, back), -s.D(), M_PLASTER, WHITE_,
               {0, 0}, {face - back, top - foot});
        m.quad(s.P(0, top, face), s.P(hi, top, face), s.P(hi, top, back), s.P(0, top, back), {0, 1, 0}, M_PLASTER,
               WHITE_, {0, 0}, {hi, face - back});
        m.quad(s.P(hi, 104.4f, back), s.P(0, 104.4f, back), s.P(0, top, back), s.P(hi, top, back), -s.N(), M_PLASTER,
               WHITE_, {0, 0}, {hi, 1});
    }
    for (int k = 0; k < 3; k++) {  // boxes of dark metal, windows in their left part
        static const float Z[3][2] = {{95.2f, 96.36f}, {98.85f, 100.05f}, {102.62f, 103.86f}},
                           R[3] = {9.45f, 9.02f, 8.42f},
                           G[3][3] = {{1.95f, 2.75f, 6.1f}, {2.f, 4.7f, 6.05f}, {2.f, 4.6f, 5.95f}};
        const Wall f = part(s, 0, s.L, face);
        const float z0 = Z[k][0], z1 = Z[k][1], u0 = 1.68f, u1 = R[k], out = .46f, t = .15f, end = G[k][2] + .1f;
        f.slab(m, u0, u1, z0, z0 + t, 0, out, M_STEEL, DARKMETAL);
        f.slab(m, u0, u1, z1 - t, z1, 0, out, M_STEEL, DARKMETAL);
        f.slab(m, u0, u0 + t, z0 + t, z1 - t, 0, out, M_STEEL, DARKMETAL);
        f.slab(m, end, u1, z0 + t, z1 - t, 0, out - .015f, M_STEEL, DARKMETAL.scale(1.08f));
        f.rect(m, u0 + t, end, z0 + t, z1 - t, .05f, M_STEEL, DARKMETAL.scale(.8f));
        auto light = [&](float a, float e) {
            f.rect(m, a, e, z0 + t + .06f, z1 - t - .02f, .07f, M_CURTAIN,
                   Color(70, 84, 92).withA(int((e - a) * 50 / 2)));
        };
        light(G[k][0], G[k][1] - .1f);
        light(G[k][1] + .35f, G[k][2]);
        if (fine)
            for (float u = end + (u1 - end) / 3; u < u1 - .2f; u += (u1 - end) / 3)
                f.rect(m, u - .008f, u + .008f, z0 + t, z1 - t, out - .01f, M_PLAIN, BLACK_);
    }
    // the shops on the avenue
    const Ring g = floorOf(0);
    {
        const Wall q(g[6], g[0]);
        const float z0 = 89.3f, z1 = 92.35f;
        struct Front {
            float u0, u1;
            int kind;  // 0 window, 1 door, 2 the way in to the floors above
        };
        static const Front F[] = {{.15f, 2.33f, 2},   {2.66f, 3.85f, 0},   {4.08f, 7.49f, 0},   {7.53f, 8.4f, 1},
                                  {8.99f, 12.09f, 0}, {12.13f, 13.28f, 1}, {13.56f, 16.72f, 0}, {16.76f, 17.76f, 1},
                                  {18.14f, 21.f, 0},  {21.04f, 22.44f, 1}};
        float u = 0;
        for (const Front& f : F) {
            q.rect(m, u, f.u0, foot, z1, 0, M_PLAIN, GREY);
            if (f.kind == 2) {
                recess(m, q, f.u0, f.u1, z0, z1 + .15f, 2.4f, M_PLAIN, BLACK_, GREY.scale(.9f));
                shop(m, part(q, 0, q.L, -2.38f), f.u0 + .1f, f.u1 - .1f, z0, z1, .02f, 40, true, fine);
                m.quad(q.P(f.u0, z0, 0), q.P(f.u1, z0, 0), q.P(f.u1, z0, -2.4f), q.P(f.u0, z0, -2.4f), {0, 1, 0},
                       M_CONCRETE, Color(188, 184, 174), {0, 0}, {2, 2.4f});
            } else
                shop(m, q, f.u0, f.u1, z0, z1, f.kind ? .5f : .1f, f.u0 > 21 ? 4 << 5 | 9 : int(f.u0 * 11) & 255,
                     f.kind == 1, fine);
            q.rect(m, f.u0, f.u1, foot, z0, 0, M_CONCRETE, Color(196, 192, 182));
            u = f.u1;
        }
        q.rect(m, u, q.L, foot, z1, 0, M_PLAIN, GREY);
        q.rect(m, 0, q.L, z1, 93.4f, 0, M_PLAIN, Color(206, 209, 211));
        if (fine)
            for (float x = 2.f; x < q.L; x += 2.35f)
                q.rect(m, x - .008f, x + .008f, z1, 93.4f, .005f, M_PLAIN, Color(120, 124, 128));
        q.slab(m, 13.5f, 17.8f, 91.85f, 92.5f, 0, .09f, M_PLAIN, Color(30, 33, 42));  // boards over two of the shops
        q.slab(m, 18.1f, 22.5f, 92.0f, 92.5f, 0, .4f, M_CLOTH, Color(74, 150, 62));
        q.rect(m, 18.22f, 20.92f, z0 + .06f, z0 + .74f, -.072f, M_PLAIN, Color(52, 118, 64));
        q.rect(m, 18.22f, 20.92f, z0 + .74f, z0 + .86f, -.072f, M_PLAIN, Color(206, 92, 42));
        if (fine) {
            const Color pale(240, 243, 238);
            plainLetters(m, "DO POMAR PARA A SUA MESA", q.P(18.62f, 92.17f, .406f), q.D(), {0, 1, 0}, .17f, pale);
            plainLetters(m, "ÓPTICA DIAS", q.P(13.85f, 92.08f, .096f), q.D(), {0, 1, 0}, .2f, pale);
        }
        q.slab(m, 7.5f, 8.42f, 91.75f, 92.35f, 0, .05f, M_PLAIN, Color(226, 238, 246));
    }
    ribbon(m, g[5], g[6], foot, 89.6f, 93.4f, {{.3f, 4.8f}}, 1.6f, fine);  // milky glass beside the way in
    {  // towards the lane: dark tiles, low windows under the ledge
        const Wall q(g[1], g[2]);
        q.rect(m, 0, q.L, foot, 92.5f, 0, M_GTILE, Color(120, 118, 116));
        ribbon(m, g[1], g[2], 92.5f, 92.55f, 93.2f, {{.5f, 5.2f}, {5.8f, 10.f}, {10.6f, 14.8f}, {15.4f, 19.6f}}, 1.9f,
               fine);
        q.rect(m, 0, q.L, 93.2f, 93.4f, 0, M_PLASTER, WHITE_);
        q.slab(m, -.05f, .9f, foot, 93.4f, 0, .55f, M_STEEL, LIP);  // a pier of metal panels at the corner
        if (fine)
            for (float z = 89.f; z < 93.3f; z += .74f) {
                q.slab(m, -.052f, .902f, z, z + .012f, 0, .552f, M_PLAIN, Color(112, 115, 118));
            }
    }
    walls(m, {g[2], g[3], g[4], g[5]}, foot, 93.4f, M_PLASTER, WHITE_);
    // the terrace under the point of the roof, with the one column that holds it
    m.tube(toWorld(vec2(173.05f, 408.6f), 100.87f), toWorld(vec2(173.05f, 408.6f), 103.8f), .16f, .16f, fine ? 18 : 8,
           M_PLASTER, WHITE_);
    // plant on the roof
    for (const vec3 b :
         {vec3(179.7f, 403.2f, 1.1f), vec3(176.9f, 398.3f, .6f), vec3(178.4f, 399.9f, .7f), vec3(185.5f, 402.4f, .5f),
          vec3(177.2f, 394.2f, .6f), vec3(173.9f, 387.2f, .5f), vec3(188.2f, 401.9f, .5f)})
        m.box({b.x, b.y}, normalize(vec2(.66f, .75f)), b.z, b.z * .9f, 104.5f, 104.75f + b.z * .5f, M_METAL,
              Color(214, 216, 214));
    // the stair tower and the block at the end of the pavement, both in slate-coloured panels
    walls(m, {{177.7f, 413.9f}, {181.8f, 412.7f}, {183.f, 416.8f}, {178.9f, 418.f}}, 96, 104.25f, M_SLABS, SLATE);
    level(m, {path({{177.7f, 413.9f}, {181.8f, 412.7f}, {183.f, 416.8f}, {178.9f, 418.f}})}, 104.25f, true, M_CONCRETE,
          SLATE);
    {
        const Wall q(vec2(183.f, 416.8f), vec2(178.9f, 418.f));
        recess(m, q, 1.5f, 2.7f, 100.6f, 102.7f, .1f, M_PLAIN, BLACK_, SLATE.scale(.8f));
        q.rect(m, 1.54f, 2.66f, 100.64f, 102.66f, -.07f, M_CURTAIN, GLASS_.withA(60));
        walls(m, {{176.66f, 417.1f}, {180.f, 416.1f}, {181.2f, 420.f}, {177.1f, 421.3f}}, foot, 93.4f, M_SLABS, SLATE);
        level(m, {path({{176.66f, 417.1f}, {180.f, 416.1f}, {181.2f, 420.f}, {177.1f, 421.3f}})}, 93.4f, true,
              M_CONCRETE, SLATE);
    }
}

// ---------------------------------------------------------------- the arcade
struct Line {  // along the bays, from south to north; `out` is to the avenue
    vec2 a = YS, d = normalize(YN - YS), n = perpL(normalize(YN - YS));
    float one = length(YN - YS) / float(BAYS);
    vec2 at(float s, float out) const { return a + d * s + n * out; }
};
const float JOINT[] = {0, 6, 10, 14, 18, 22, 28, 32};  // from the south, counted in windows: here the front steps back
Ring bodyOf() {                                        // upper floor
    const Line l;
    Ring r = {B0, E0, {209.2f, 427.1f}, {217.6f, 440.9f}, {205.6f, 450.8f}};
    r.push_back(l.at(l.one * BAYS, -.3f));
    for (int k = int(std::size(JOINT)) - 1; k-- > 0;) {
        const float s = JOINT[k] * l.one / 4;
        r.push_back(l.at(s + .32f, .4f)), r.push_back(l.at(s, k ? -.3f : -1.3f));
    }
    return r;
}
void arcade(const World& w, Mesh& m, bool fine) {
    const Line l;
    const float SILL = 94.32f, HEAD = 96.62f, TOP = 97.72f, FOOT = 88.6f;
    const Ring body = bodyOf();
    const size_t first = 6;  // where the bays begin in that outline
    auto bay = [&](vec2 a, vec2 b, int panes, uint32_t rnd) {
        const Wall q(a, b);
        q.rect(m, 0, q.L, SOFFIT, SILL, 0, M_SLABS, STONE_);
        q.rect(m, 0, q.L, HEAD, TOP, 0, M_SLABS, STONE_);
        q.rect(m, 0, q.L, SILL, HEAD, -.1f, M_CURTAIN, SMOKED.withA(int(q.L / float(panes) * 50)));
        for (float z : {SILL, HEAD})
            m.quad(q.P(0, z, z == SILL ? -.1f : 0), q.P(q.L, z, z == SILL ? -.1f : 0),
                   q.P(q.L, z, z == SILL ? 0 : -.1f), q.P(0, z, z == SILL ? 0 : -.1f), {0, z == SILL ? 1.f : -1.f, 0},
                   M_SLABS, STONE_, {0, 0}, {q.L, .1f});
        for (int k = 0; k <= panes; k++) {  // black posts that run on above and below the glass
            const float u = lerp(.045f, q.L - .045f, float(k) / float(panes));
            if (fine) q.slab(m, u - .03f, u + .03f, SILL - .34f, HEAD + .3f, 0, .15f, M_STEEL, BLACK_);
            else q.rect(m, u - .06f, u + .06f, SILL - .34f, HEAD + .3f, .1f, M_STEEL, BLACK_);
        }
        if (fine) {
            q.slab(m, 0, q.L, HEAD - .42f, HEAD - .37f, -.1f, -.03f, M_STEEL, BLACK_);
            for (int k = 0; k < panes; k++)  // here and there louvres in the upper light
                if ((rnd >> k & 3) == 1)
                    for (int s = 0; s < 4; s++)
                        q.slab(m, q.L * float(k) / float(panes) + .05f, q.L * float(k + 1) / float(panes) - .05f,
                               HEAD - .34f + .085f * float(s), HEAD - .3f + .085f * float(s), -.09f, -.03f, M_STEEL,
                               Color(92, 76, 58));
        }
        for (float z : {.16f, .42f})  // rails on the parapet
            q.slab(m, 0, q.L, TOP + z, TOP + z + .07f, -.05f, .0f, M_STEEL, BLACK_);
        const int n = std::max(1, int(q.L / 1.6f + .5f));
        for (int k = 0; k <= n; k++) {
            const float u = lerp(.04f, q.L - .04f, float(k) / float(n));
            q.slab(m, u - .035f, u + .035f, TOP - .25f, TOP + .5f, -.07f, .06f, M_STEEL, BLACK_);
        }
    };
    for (size_t i = 0; i < body.size(); i++) {
        const vec2 a = body[i], b = body[(i + 1) % body.size()];
        const Wall q(a, b);
        if (i + 1 >= first && i + 1 < first + 2 * (std::size(JOINT) - 1)) {
            const bool front = (i + 1 - first) % 2 == 0;
            bay(a, b, front ? int(q.L / 1.255f + .3f) : 1, uint32_t(mix64(i * 977) & 0xFFFF));
            continue;
        }
        q.rect(m, 0, q.L, SOFFIT, TOP, 0, M_PLASTER,
               i == 0 || i + 1 == body.size() ? WHITE_ : Color(214, 206, 192, 120));
        if (i == 1 || i == 2)  // towards the lane: windows with white frames, half of them glazed balconies
            for (float u = .8f; u + 2.6f < q.L; u += 3.4f) {
                q.rect(m, u, u + 2.6f, 95.05f, 96.9f, .02f, M_CURTAIN, Color(96, 104, 104).withA(65));
                if (fine)
                    for (float x : {u, u + 1.3f, u + 2.6f})
                        q.slab(m, x - .03f, x + .03f, 95.02f, 96.93f, 0, .06f, M_STEEL, LIP);
            }
    }
    level(m, {path(body)}, TOP - .32f, true, M_CONCRETE, Color(240, 241, 240));
    level(m, {path(body)}, SOFFIT, false, M_PLASTER, Color(206, 200, 188));
    // the shops behind it
    const float back = -3.15f, z1 = 93.f;
    const Wall q(l.at(l.one * BAYS, back), l.at(0, back));
    const Color marble(222, 214, 200, 170);
    q.rect(m, 0, q.L, FOOT, SOFFIT, -.4f, M_PLASTER, Color(120, 114, 106));
    for (int k = 0; k < BAYS; k++) {  // counted from the north
        const float a = l.one * float(k), e = a + l.one;
        static const int KIND[BAYS] = {0, 1, 1, 2, 3, 3, 3, 3};  // open shop, cafe, way in, window over a low wall
        q.slab(m, a, a + .42f, FOOT, SOFFIT, -.4f, 0, M_SLABS, marble);
        q.slab(m, a + .42f, e, z1, SOFFIT, -.4f, 0, M_SLABS, marble);
        const float low = KIND[k] == 3 ? ARCADE + .95f : ARCADE + .05f;
        if (KIND[k] == 3) {
            q.slab(m, a + .42f, e, FOOT, low, -.4f, 0, M_SLABS, marble);
            if (fine)
                for (float u : {a + .9f, a + 2.9f})
                    q.slab(m, u, u + 1.1f, ARCADE + .12f, ARCADE + .42f, 0, .012f, M_SLATS, Color(52, 54, 58, 14));
        }
        const float mid = KIND[k] == 2 ? a + 1.5f : a + 2.7f;
        shop(m, part(q, 0, q.L, -.12f), a + .46f, mid, low, z1, .08f, 17 * k + 31, KIND[k] != 3, fine);
        shop(m, part(q, 0, q.L, -.12f), mid + .08f, e - .06f, low, z1, .08f, 23 * k + 5, false, fine);
        q.rect(m, mid, mid + .08f, low, z1, -.1f, M_STEEL, BLACK_);
        q.rect(m, e - .06f, e, low, z1, -.1f, M_STEEL, BLACK_);
        if (k == 6) {  // one awning of cloth inside
            const vec3 A = q.P(a + .5f, z1 + .15f, .02f), B = q.P(e - .1f, z1 + .15f, .02f),
                       C = q.P(e - .1f, z1 - .35f, .7f), D = q.P(a + .5f, z1 - .35f, .7f);
            m.quad(D, C, B, A, normalize(vec3(0, 1, 0) + q.N()), M_CLOTH, Color(196, 182, 150), {0, 0}, {4, 1});
            m.quad(D - vec3(0, .28f, 0), C - vec3(0, .28f, 0), C, D, q.N(), M_CLOTH, Color(214, 204, 178), {0, 0},
                   {4, .28f});
        }
    }
    {  // its floor, one step above the pavement
        const Ring f = {l.at(-.3f, .35f), l.at(-.3f, back - .4f), l.at(l.one * BAYS, back - .4f),
                        l.at(l.one * BAYS, .35f)};
        level(m, {path(f)}, ARCADE, true, M_PAVER, Color(186, 180, 168));
        Ring r = f;
        makeCCW(r);
        walls(m, r, FOOT, ARCADE, M_CONCRETE, Color(176, 170, 158));
    }
    for (int k = 0; k <= BAYS; k++) {  // dark round columns, one where two bays meet
        const vec2 c = l.at(clampv(l.one * float(k), .3f, l.one * BAYS - .3f), -.35f);
        m.tube(toWorld(c, ARCADE - .1f), toWorld(c, SOFFIT + .02f), .18f, .18f, fine ? 18 : 8, M_CONCRETE, CASTDARK);
    }
    for (size_t k = 1; k + 1 < std::size(JOINT); k++) {  // black pipes come down where the front steps back
        const vec2 p = l.at(JOINT[k] * l.one / 4 - .08f, -.2f);
        m.tube(toWorld(p, TOP + .3f), toWorld(p, SOFFIT - .1f), .05f, .05f, 6, M_STEEL, BLACK_);
    }
    if (fine)
        for (int k = 1; k < BAYS; k += 2) {  // air conditioning hung under the floor
            const vec2 c = l.at(l.one * float(k) + 1.6f, -1.2f);
            m.box(c, l.d, .42f, .3f, SOFFIT - .5f, SOFFIT, M_METAL, Color(170, 168, 160));
        }
    // the far end of the arcade: a wall with a door
    const Wall end(l.at(-.02f, back - .4f), l.at(-.02f, .1f));
    end.rect(m, 0, end.L, FOOT, SOFFIT, 0, M_PLASTER, Color(208, 194, 172));
    const Wall inner(l.at(.02f, .1f), l.at(.02f, back - .4f));
    inner.rect(m, 0, inner.L, FOOT, SOFFIT, 0, M_PLASTER, Color(214, 200, 178));
    inner.rect(m, 1.5f, 2.5f, ARCADE, ARCADE + 2.2f, .01f, M_DOOR, Color(186, 170, 144, 150));
    // towards the lane a lower storey with a parapet that the rain has blackened
    const Ring low = {
        E0, {197.6f, 406.2f}, {203.8f, 412.1f}, {211.4f, 420.6f}, {219.1f, 429.f}, {214.2f, 434.6f}, {209.2f, 427.1f}};
    for (size_t i = 0; i + 1 < low.size(); i++) {
        const Wall e(low[i], low[i + 1]);
        e.rect(m, 0, e.L, FOOT, 93.6f, 0, M_GTILE, Color(86, 60, 52));
        e.rect(m, 0, e.L, 93.6f, 94.75f, .05f, M_CONCRETE, Color(170, 166, 156, 40));
        if (i > 3) continue;
        for (float u = .5f; u + 3.f < e.L; u += 3.6f) {
            e.rect(m, u, u + 3.f, 91.f, 93.f, .012f, M_CURTAIN, Color(120, 118, 108).withA(50));
            if (fine)
                for (float x = u; x < u + 3.01f; x += .15f)
                    e.slab(m, x - .01f, x + .01f, 90.95f, 93.05f, .03f, .06f, M_STEEL, Color(66, 44, 38));
        }
    }
    level(m, {path(low)}, 94.2f, true, M_CONCRETE, Color(216, 202, 178));
    for (const Wall& e : {Wall(low[5], body[3]), Wall(body[3], body[4]), Wall(body[4], l.at(l.one * BAYS, back - .4f))})
        e.rect(m, 0, e.L, FOOT, SOFFIT, 0, M_PLASTER, Color(206, 200, 188, 120));
}
}  // namespace

// The plans above were drawn from the places the pictures give for themselves. Paint on the road that is also in the
// aerial photo shows that these lie a metre and a half too far north-west. The backs come from that photo, where walls
// lean by a metre at the height of the roofs.
static vec2 settled(vec2 p, int part) {
    const vec2 o = part ? YS : SW, in = part ? vec2(.8206f, -.5716f) : vec2(.9184f, -.3955f);
    return p + mix(vec2(1.f, -1.5f), vec2(.5f, -.9f), clampv((dot(p - o, in) - 11.f) / 5.f, 0.f, 1.f));
}

Ring avenueOutline(int part) {
    Ring r = floorOf(0);
    const Line l;
    if (part)
        r = {l.at(0, -3.55f),
             B0,
             E0,
             {197.6f, 406.2f},
             {203.8f, 412.1f},
             {211.4f, 420.6f},
             {219.1f, 429.f},
             {214.2f, 434.6f},
             {217.6f, 440.9f},
             {205.6f, 450.8f},
             l.at(l.one * BAYS, -3.55f)};
    for (vec2& p : r) p = settled(p, part);
    return r;
}
void meshAvenue(const World& w, const Building&, Mesh& m, int part) {
    const size_t first = m.v.size();
    if (part == 0) whiteHouse(w, m, true);
    else arcade(w, m, true);
    for (size_t k = first; k < m.v.size(); k++) m.v[k].p = toWorld(settled(toMap(m.v[k].p), part), m.v[k].p.y);
}

}  // namespace vv
