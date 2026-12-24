// The low pavilion on the north side of the square: a cafe behind glass and the tourist office in a box of reddish
// boards, under one long slab of concrete, on a floor reached by broad steps. Its corners were triangulated from two
// street-level pictures of May 2024, see docs/DATA.md.
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {

const vec2 CORNER(.73f, 91.98f), ALONG(.9634f, -.2683f), INTO(.2683f, .9634f);  // u along its front, v into it
vec2 at(float u, float v) { return CORNER + ALONG * u + INTO * v; }
const float FLOOR = 82.f, UNDER = 85.06f, TOP = 85.38f;  // of the floor, below and above the slab, metres above the sea
const float ROOF = 33.6f, END = 34.9f, DEEP = 10.2f;     // where the slab and the box end, how deep both are
const float GLASS = 2.25f, CAFE = 16.3f, HALL = 18.5f, BOX = 21.4f;
const Color CAST(206, 202, 192), PALE(214, 210, 201), BOARDS(158, 106, 84), BLACK(34, 35, 37), ALU(196, 198, 200);

// Tall panes between dark posts.
void panes(Mesh& m, const Wall& q, float u0, float u1, float wide) {
    const int n = std::max(1, int((u1 - u0) / wide + .5f));
    const float w = (u1 - u0) / float(n), h = UNDER - FLOOR;
    for (int k = 0; k < n; k++) {
        const float a = u0 + w * float(k);
        const Wall one(q.at(a), q.at(a + w));
        m.quad(one.P(0, FLOOR), one.P(w, FLOOR), one.P(w, UNDER), one.P(0, UNDER), one.N(), M_CURTAIN,
               Color(44, 52, 54, 200), {0, 0}, {w, h});
        one.slab(m, -.03f, .03f, FLOOR, UNDER, -.04f, .05f, M_STEEL, BLACK);
    }
    q.slab(m, u1 - .03f, u1 + .03f, FLOOR, UNDER, -.04f, .05f, M_STEEL, BLACK);
    q.slab(m, u0, u1, FLOOR, FLOOR + .07f, -.02f, .045f, M_STEEL, BLACK);
    q.slab(m, u0, u1, UNDER - .09f, UNDER, -.02f, .045f, M_STEEL, BLACK);
}
// Horizontal boards with shadows between them.
void boards(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, int seed) {
    q.rect(m, u0, u1, z0, z1, 0, M_WOOD, BOARDS.scale(.42f));
    const float h = .118f;
    int k = 0;
    for (float z = z0 + .01f; z + h * .5f < z1; z += h, k++) {
        const float top = std::min(z + h - .013f, z1);
        float a = u0;
        while (a < u1 - .01f) {
            const float b = std::min(u1, a + 2.4f + 2.2f * hash2(k, int(a * 10) + seed, 3));
            q.slab(m, a, b - .004f, z, top, 0, .022f, M_WOOD,
                   BOARDS.scale(.82f + .34f * hash2(k, int(a * 10) + seed, 7)));
            a = b;
        }
    }
}
void slabOver(Mesh& m, const Ring& r, float z0, float z1, Mat mt, Color c, Color top, Mat topMat) {
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        q.rect(m, 0, q.L, z0, z1, 0, mt, c);
    }
    for (int s = 0; s < 2; s++) {
        const vec2 mid = centroid(r);
        const vec3 N(0, s ? -1.f : 1.f, 0);
        const float z = s ? z0 : z1;
        const uint32_t k = m.vert(toWorld(mid, z), N, s ? mt : topMat, mid.x, mid.y, s ? c : top),
                       n = uint32_t(r.size());
        for (vec2 p : r) m.vert(toWorld(p, z), N, s ? mt : topMat, p.x, p.y, s ? c : top);
        for (uint32_t i = 0; i < n; i++) {
            const uint32_t a = k + 1 + i, b = k + 1 + (i + 1) % n;
            if (s) m.tri(k, b, a);
            else m.tri(k, a, b);
        }
    }
}
void parasol(Mesh& m, vec2 c, float half, Color cloth) {
    const float z = FLOOR;
    m.tube(toWorld(c, z), toWorld(c, z + 2.86f), .026f, .022f, 8, M_ALLOY, ALU, true);
    const Site s(m, c, std::atan2(-INTO.x, -INTO.y) * 180 / PI, z, true);
    s.box(0, 0, .32f, .32f, 0, .09f, M_CONCRETE, Color(120, 118, 114));
    for (int k = 0; k < 4; k++) {
        const Site t(m, c, std::atan2(-INTO.x, -INTO.y) * 180 / PI + 90 * float(k), z, true);
        const vec3 a = t.P(half, -half, 2.24f), b = t.P(half, half, 2.24f), top = t.P(0, 0, 2.84f),
                   N = normalize(t.D(.6f, 0, half));
        for (int side = 0; side < 2; side++) {
            const vec3 n = side ? -N : N;
            const uint32_t i = m.vert(a, n, M_CLOTH, 0, 0, cloth.scale(side ? .72f : 1.f));
            m.vert(b, n, M_CLOTH, 2 * half, 0, cloth.scale(side ? .72f : 1.f));
            m.vert(top, n, M_CLOTH, half, half, cloth.scale(side ? .72f : 1.f));
            if (side) m.tri(i, i + 2, i + 1);
            else m.tri(i, i + 1, i + 2);
            const vec3 d(0, -.16f, 0);
            if (side) m.quad(b + d, a + d, a, b, -t.D(1, 0), M_CLOTH, cloth.scale(.7f), {0, 0}, {2 * half, .16f});
            else m.quad(a + d, b + d, b, a, t.D(1, 0), M_CLOTH, cloth, {0, 0}, {2 * half, .16f});
        }
        m.tube(t.P(0, 0, 2.78f), t.P(half, half, 2.24f), .008f, .008f, 4, M_ALLOY, ALU);
    }
}

}  // namespace

Ring pavilionOutline() {  // what is closed; the floor in front of it is open
    return {at(.8f, GLASS),   at(HALL, GLASS), at(HALL, 6.2f),  at(BOX, 6.2f),    at(BOX, 0),
            at(END, 0),       at(END, DEEP),   at(17.6f, DEEP), at(17.6f, 13.9f), at(13.5f, 13.9f),
            at(13.5f, 14.8f), at(9.4f, 14.8f), at(9.4f, 15.0f), at(.7f, 15.0f)};
}

void meshPavilion(const World& w, const Building&, Mesh& m) {
    const Wall front(at(.8f, GLASS), at(HALL, GLASS)), west(at(.7f, 15.f), at(.8f, GLASS)),
        hall(at(HALL, GLASS), at(HALL, 6.2f)), doors(at(HALL, 6.2f), at(BOX, 6.2f)), flank(at(BOX, 6.2f), at(BOX, 0)),
        office(at(BOX, 0), at(END, 0)), east(at(END, 0), at(END, DEEP)), park(at(END, DEEP), at(.7f, DEEP));
    // ---- the floor and the steps along it
    slabOver(m,
             {at(-.7f, -1.45f), at(END + 1.6f, -1.45f), at(END + 1.6f, 1.2f), at(END + .05f, 1.2f),
              at(END + .05f, DEEP + .3f), at(-.35f, DEEP + .3f)},
             80.4f, FLOOR, M_CONCRETE, PALE, PALE, M_CONCRETE);
    for (int k = 1; k <= 5; k++) {
        const float v0 = -1.45f - .6f * float(k - 1), v1 = v0 - .6f, z = FLOOR - .16f * float(k);
        const Wall q(at(-.7f, v1), at(END + 1.6f, v1));
        const Color c = PALE.scale(k & 1 ? .95f : .99f);
        q.slab(m, 0, q.L, z - 1.2f, z, -.62f, 0, M_CONCRETE, c);
        q.slab(m, 0, q.L, z - .012f, z + .002f, -.05f, .004f, M_CONCRETE, c.scale(.8f));  // worn edge
    }
    for (float v : {-1.44f}) {
        const Wall q(at(-.7f, v), at(END + 1.6f, v));
        for (float u = 2.4f; u < q.L; u += 2.4f)
            q.slab(m, u - .004f, u + .004f, FLOOR - .5f, FLOOR + .002f, -1.6f, .003f, M_PLAIN, CAST.scale(.55f));
    }
    {  // the low wall at the western end
        const Wall q(at(-4.6f, -1.55f), at(-.7f, -2.9f));
        const float z = w.ter.at(q.at(q.L / 2)) + .62f;
        q.slab(m, 0, q.L, z - 1.4f, z, -.45f, 0, M_CONCRETE, CAST.scale(.9f));
    }
    // ---- the cafe: glass on three sides, a wall of bare concrete beside the way in
    panes(m, front, 0, CAFE - .8f, 2.25f);
    {
        const Wall& q = front;
        q.slab(m, CAFE - .8f, q.L, FLOOR - .2f, UNDER, -.2f, .02f, M_CONCRETE, CAST.scale(.88f));
        for (float z : {FLOOR + 1.25f, FLOOR + 2.5f})
            q.slab(m, CAFE - .78f, q.L, z, z + .008f, 0, .022f, M_PLAIN, CAST.scale(.5f));
    }
    panes(m, west, 0, west.L, 2.3f);
    hall.rect(m, 0, hall.L, FLOOR - .2f, UNDER, 0, M_CONCRETE, CAST.scale(.86f));
    boards(m, doors, 0, doors.L, FLOOR, UNDER, 5);
    doors.slab(m, .35f, doors.L - .35f, FLOOR + .02f, FLOOR + 2.25f, 0, .03f, M_WOOD, BOARDS.scale(.6f));
    doors.slab(m, doors.L / 2 - .01f, doors.L / 2 + .01f, FLOOR + .02f, FLOOR + 2.25f, .02f, .034f, M_PLAIN, BLACK);
    boards(m, flank, 0, flank.L, FLOOR, UNDER, 9);
    // ---- the tourist office
    {
        const Wall& q = office;
        const float a = 5.37f, b = 12.35f, top = UNDER - .02f;
        boards(m, q, 0, a, FLOOR - .1f, top, 1);
        boards(m, q, b, q.L, FLOOR - .1f, top, 2);
        boards(m, q, a, b, UNDER - .32f, top, 4);
        q.rect(m, 0, q.L, 80.6f, FLOOR - .1f, 0, M_CONCRETE, CAST.scale(.8f));
        const Wall g = part(q, a, b, -.1f);
        const float h = UNDER - .32f - FLOOR, wide = g.L / 5;
        for (int k = 0; k < 5; k++) {
            m.quad(g.P(wide * float(k), FLOOR), g.P(wide * float(k + 1), FLOOR), g.P(wide * float(k + 1), FLOOR + h),
                   g.P(wide * float(k), FLOOR + h), g.N(), M_CURTAIN, Color(46, 54, 58, 200), {0, 0}, {wide, h});
            g.slab(m, wide * float(k) - .03f, wide * float(k) + .03f, FLOOR, FLOOR + h, 0, .06f, M_STEEL, BLACK);
        }
        g.slab(m, g.L - .05f, g.L, FLOOR, FLOOR + h, 0, .1f, M_STEEL, BLACK);
        g.slab(m, 0, .05f, FLOOR, FLOOR + h, 0, .1f, M_STEEL, BLACK);
        g.slab(m, 0, g.L, FLOOR + h - .07f, FLOOR + h, 0, .1f, M_STEEL, BLACK);
        g.slab(m, 0, g.L, FLOOR - .02f, FLOOR + .05f, 0, .1f, M_STEEL, BLACK);
    }
    boards(m, east, 0, east.L, FLOOR - .1f, UNDER - .02f, 11);
    east.rect(m, 0, east.L, 80.6f, FLOOR - .1f, 0, M_CONCRETE, CAST.scale(.8f));
    {
        const Wall& q = park;
        boards(m, q, 0, END - BOX, FLOOR - .1f, UNDER, 13);
        q.slab(m, END - BOX, END - CAFE, FLOOR - .2f, UNDER, -.2f, .02f, M_CONCRETE, CAST.scale(.88f));
        q.slab(m, END - CAFE, END - 9.4f, FLOOR - .2f, UNDER, -.2f, 0, M_CONCRETE, CAST.scale(.84f));
        q.rect(m, 0, END - CAFE, 80.4f, FLOOR - .1f, 0, M_CONCRETE, CAST.scale(.8f));
        // rooms of glass added on this side: one under a dark roof, two under white ones
        const float low = FLOOR + 2.62f;
        auto lean = [&](const Ring& r, Color roof, Mat mt) {
            for (size_t i = 0; i + 1 < r.size(); i++) {
                const Wall g(r[i], r[i + 1]);
                g.rect(m, 0, g.L, 80.4f, FLOOR + .3f, 0, M_CONCRETE, CAST.scale(.82f));
                const int n = std::max(1, int(g.L / 1.5f + .5f));
                const float wide = g.L / float(n), h = low - FLOOR - .3f;
                for (int k = 0; k < n; k++) {
                    const float a = wide * float(k), b = a + wide;
                    m.quad(g.P(a, FLOOR + .3f), g.P(b, FLOOR + .3f), g.P(b, low), g.P(a, low), g.N(), M_CURTAIN,
                           Color(48, 56, 60, 200), {0, 0}, {wide, h});
                    g.slab(m, a - .025f, a + .025f, FLOOR + .3f, low, -.03f, .04f, M_STEEL, BLACK);
                }
            }
            slabOver(m, r, low, low + .16f, M_STEEL, roof.scale(.8f), roof, mt);
        };
        lean({at(9.4f, DEEP), at(9.4f, 15.f), at(.7f, 15.f), at(.7f, DEEP)}, Color(92, 92, 96), M_ASPHALT);
        lean({at(13.4f, DEEP), at(13.4f, 14.8f), at(9.6f, 14.8f), at(9.6f, DEEP)}, Color(228, 232, 238), M_STEEL);
        lean({at(17.6f, DEEP), at(17.6f, 13.9f), at(13.6f, 13.9f), at(13.6f, DEEP)}, Color(228, 232, 238), M_STEEL);
    }
    {  // the post that carries the slab before the way in
        const Wall q(at(17.24f, .3f), at(17.48f, .3f));
        q.slab(m, 0, q.L, FLOOR, UNDER, -.08f, .02f, M_STEEL, BLACK);
    }
    // ---- the slab, what stands on it, the name of the cafe
    slabOver(m, {at(-.05f, -.02f), at(ROOF, -.02f), at(ROOF, DEEP + .05f), at(.15f, DEEP + .05f)}, UNDER, TOP,
             M_CONCRETE, CAST, CAST.scale(.94f), M_CONCRETE);
    slabOver(m, {at(.3f, .3f), at(ROOF - .3f, .3f), at(ROOF - .3f, DEEP - .25f), at(.4f, DEEP - .25f)}, TOP - .02f,
             TOP + .012f, M_CONCRETE, CAST, Color(134, 131, 126), M_ASPHALT);
    slabOver(m, {at(ROOF, -.01f), at(END + .03f, -.01f), at(END + .03f, DEEP + .03f), at(ROOF, DEEP + .03f)},
             UNDER - .06f, UNDER - .02f, M_STEEL, BOARDS.scale(.5f), Color(118, 112, 106), M_STEEL);
    {
        const Ring s = {at(12.5f, 1.8f), at(20.8f, 1.8f), at(20.8f, 6.8f), at(12.5f, 6.8f)};
        for (size_t i = 0; i < 4; i++) {
            const Wall q(s[i], s[(i + 1) % 4]);
            for (float u = .03f; u < q.L; u += .15f)
                q.slab(m, u, u + .035f, TOP + .08f, TOP + 1.2f, -.12f, 0, M_STEEL, Color(66, 67, 70));
            for (float z : {TOP + .12f, TOP + 1.1f})
                q.slab(m, 0, q.L, z, z + .05f, -.09f, -.04f, M_STEEL, Color(58, 59, 62));
        }
        for (vec2 p : {vec2(14.6f, 4.2f), vec2(17.6f, 4.4f)}) {
            const Site b(m, at(p.x, p.y), std::atan2(ALONG.x, ALONG.y) * 180 / PI, TOP, true);
            b.box(0, 0, 1.1f, .8f, 0, 1.0f, M_STEEL, Color(214, 216, 214));
        }
    }
    {
        const Wall q(at(0, .12f), at(ROOF, .12f));
        Mesh none;
        const float h = .62f, natural = plainLetters(none, "CHAFARIZ", {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, WHITE);
        plainLetters(m, "CHAFARIZ", q.P(4.85f, TOP + .1f, .05f), q.D(), {0, 1, 0}, h, Color(238, 238, 236), .09f,
                     (4.75f - natural) / 7);
        q.slab(m, 4.8f, 9.65f, TOP + .03f, TOP + .07f, 0, .04f, M_STEEL, Color(200, 200, 198));
        q.slab(m, 3.7f, 4.25f, TOP + .1f, TOP + .68f, -.02f, .06f, M_STEEL, Color(82, 58, 46));
    }
    // ---- on the floor: parasols, tables, a bench of concrete with a word on it, a black column with a screen
    static const Color RED(176, 42, 40);
    for (int k = 0; k < 5; k++) {
        const float u = 2.3f + 3.1f * float(k);
        parasol(m, at(u, -.35f), 1.36f, RED);
        const Site s(m, at(u, -.35f), 20.f * float(k), FLOOR, true);
        meshTable(s, .95f, .5f, 35.f * float(k));
        if (k & 1) meshTable(s, -.4f, -1.0f, 80);
    }
    {
        const Wall q(at(35.55f, -.3f), at(38.1f, -.3f));
        const float z = w.ter.at(q.at(q.L / 2)) + .58f;
        q.slab(m, 0, q.L, z - 1.1f, z, -.5f, 0, M_CONCRETE, PALE.scale(1.03f));
        plainLetters(m, "TURISMO", q.P(.24f, z - .42f, .03f), q.D(), {0, 1, 0}, .26f, PALE.scale(.8f), .03f, .085f);
        const Wall t(at(35.6f, 1.5f), at(36.4f, 1.5f));
        const float g = w.ter.at(t.at(.4f)) + .1f;
        t.slab(m, 0, t.L, g - .5f, g + 2.05f, -.16f, 0, M_STEEL, BLACK);
        t.rect(m, .08f, t.L - .08f, g + .55f, g + 1.85f, .004f, M_PLAIN, Color(16, 18, 22));
    }
}

}  // namespace vv
