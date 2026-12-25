// The fire station of Vila Verde, between two streets. On the avenue stands the old hall: seven gates between fins of
// concrete, keyhole windows and a heavy edge with seven arches; beside it the white block with the entrance. Behind
// them, on Rua Jose Feio Soares de Azevedo, are the training tower with its open stair and the new hall, whose upper
// floor wears a skin of red, orange and wine-coloured panels. Corners, openings and heights were worked out from
// thirty street pictures of May 2024 taken from fourteen places, the backs from the aerial photo of 2025.
#include <functional>
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
const float F = 80.f;  // the floors, metres above the sea: more than a metre over both streets
const vec2 N1(-250.41f, 311.81f), N2(-260.48f, 290.72f);  // new hall: north, south
const vec2 H1(-206.28f, 290.66f), H2(-219.88f, 264.22f), H3(-237.92f, 272.88f), H4(-224.34f, 299.3f);  // old hall
const vec2 M1(-230.28f, 245.83f), M2(-221.02f, 262.2f);  // entrance block, front
const vec2 T0(-240.57f, 316.52f);                        // north-west corner of the tower
const vec2 TE(.904f, -.428f), TN(.462f, .887f);          // along its sides: to the stair, to the street

const Color RAW(178, 174, 163, 66), OLDRAW(160, 157, 147, 80), LIME(228, 226, 220, 150), WHITEST(238, 239, 240, 205),
    ASH(118, 116, 124, 200), TILED(204, 180, 152, 190), OCHRE(202, 164, 106, 200), GREENS(92, 158, 74),
    CREAM(214, 204, 182), ALU(232, 234, 236), DARK(34, 36, 38);

Paths::value_type path(Ring q) {
    makeCCW(q);
    return toPath(q);
}
// A flat piece of wall with a free outline: x along the wall, y the height.
void flat(Mesh& m, const Wall& q, const Paths& what, float out, Mat mt, Color c, bool inwards = false) {
    for (const Poly& p : toPolys(what)) {
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        const uint32_t k = uint32_t(m.v.size());
        const vec3 N = inwards ? -q.N() : q.N();
        for (vec2 a : v) m.vert(q.P(a.x, a.y, out), N, mt, a.x, a.y, c);
        for (size_t i = 0; i + 2 < ix.size(); i += 3) {
            const bool turn = (cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0) != inwards;
            m.tri(k + ix[i], k + ix[turn ? i + 2 : i + 1], k + ix[turn ? i + 1 : i + 2]);
        }
    }
}
Ring box(float u0, float u1, float z0, float z1) { return {{u0, z0}, {u1, z0}, {u1, z1}, {u0, z1}}; }
Ring round(float c, float r, float foot, float spring, int n = 22) {  // an opening with a round head
    Ring q = {{c - r, foot}, {c + r, foot}};
    for (int k = 0; k <= n; k++) {
        const float a = PI * float(k) / float(n);
        q.push_back({c + r * std::cos(a), spring + r * std::sin(a)});
    }
    return q;
}
// The underside or the reveal along a line on the wall, from one depth to another.
void reveal(Mesh& m, const Wall& q, const Ring& line, bool closed, float o0, float o1, Mat mt, Color c) {
    float run = 0;
    for (size_t i = 0; i + (closed ? 0 : 1) < line.size(); i++) {
        const vec2 a = line[i], b = line[(i + 1) % line.size()];
        const float l = length(b - a);
        if (l < 1e-3f) continue;
        const vec2 t = (b - a) * (1 / l), n(-t.y, t.x);  // to the inside of a line that runs counterclockwise
        m.quad(q.P(a.x, a.y, o0), q.P(b.x, b.y, o0), q.P(b.x, b.y, o1), q.P(a.x, a.y, o1),
               q.D() * n.x + vec3(0, n.y, 0), mt, c, {run, 0}, {run + l, std::fabs(o1 - o0)});
        run += l;
    }
}
// A window with bars of its own: cols by rows panes, drawn from the reveal to the glass.
void window(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float plane, float deep, int cols, int rows,
            Color frame, Color inside, Color side, bool fine, float bar = .05f) {
    recess(m, plane == 0 ? q : part(q, 0, q.L, plane), u0, u1, z0, z1, deep, M_PLAIN, DARK, side);
    const float o = plane - deep + .03f;
    q.rect(m, u0, u1, z0, z1, o, M_CURTAIN, inside.withA(255));
    if (!fine) return;
    for (int k = 0; k <= cols; k++) {
        const float u = lerp(u0 + bar / 2, u1 - bar / 2, float(k) / float(cols));
        q.slab(m, u - bar / 2, u + bar / 2, z0, z1, o, o + .05f, M_STEEL, frame);
    }
    for (int k = 0; k <= rows; k++) {
        const float z = lerp(z0 + bar / 2, z1 - bar / 2, float(k) / float(rows));
        q.slab(m, u0, u1, z - bar / 2, z + bar / 2, o, o + .045f, M_STEEL, frame);
    }
}
// What waits behind the gates: a lorry, a jeep or an ambulance, seen from the front.
void engine(const Site& s, int kind) {
    const Color red(176, 26, 24), pale(236, 236, 232), glass(24, 28, 32), steel(168, 172, 174);
    const Color body = kind == 2 ? pale : red;
    const float w = kind == 0   ? 1.2f
                    : kind == 2 ? 1.f
                                : .9f,
                h = kind == 0   ? 2.75f
                    : kind == 2 ? 2.35f
                                : 1.75f,
                hood = kind == 0 ? .1f : .75f, sill = kind == 0 ? 1.45f : 1.1f;
    s.box(-hood - .9f, 0, .9f, w, .5f, h, M_PLAIN, body, true);                             // cab
    s.box(-hood / 2, 0, hood / 2 + .02f, w * .97f, .5f, sill - .05f, M_PLAIN, body, true);  // bonnet
    s.box(-hood + .012f, 0, .01f, w * .86f, sill, h - .28f, M_CARGLASS, glass.withA(235), false);
    s.box(.02f, 0, .05f, w, .42f, .72f, M_PLAIN, kind == 1 ? steel : pale, true, true);
    s.box(.02f, 0, .03f, w * .5f, .78f, sill - .16f, M_PLAIN, Color(40, 40, 42), false);
    if (kind == 2) s.box(.03f, 0, .01f, w * .98f, .9f, 1.f, M_PLAIN, red, false);
    for (float e : {-1.f, 1.f}) {
        s.box(.05f, e * w * .76f, .02f, .13f, .8f, .98f, M_ALLOY, Color(220, 224, 226), false);
        s.box(-.35f, e * (w - .13f), .4f, .13f, 0, .8f, M_PLAIN, Color(26, 26, 27), false);
        s.box(-hood - .1f, e * (w + .12f), .05f, .09f, sill + .1f, sill + .45f, M_PLAIN, Color(30, 30, 32), true, true);
        s.box(-hood - .5f, e * w * .55f, .1f, .16f, h, h + .14f, M_LAMP, Color(40, 90, 230), true);
    }
    s.box(-hood - .5f, 0, .07f, w * .8f, h, h + .05f, M_PLAIN, steel, true);
}
// A gate of glass between bars, with a room behind it.
void gate(Mesh& m, const Wall& q, float u0, float u1, float z1, float plane, int cols, int rows, Color frame, float bar,
          int guest, bool fine) {
    const float deep = 3.4f, back = plane - deep;
    const Color floor_(120, 118, 112), dim(92, 90, 86), dusk(58, 57, 56);
    q.rect(m, u0, u1, F, z1, back, M_PLASTER, dusk);
    m.quad(q.P(u0, F + .01f, plane), q.P(u1, F + .01f, plane), q.P(u1, F + .01f, back), q.P(u0, F + .01f, back),
           {0, 1, 0}, M_CONCRETE, floor_, {0, 0}, {u1 - u0, deep});
    m.quad(q.P(u0, z1, back), q.P(u1, z1, back), q.P(u1, z1, plane), q.P(u0, z1, plane), {0, -1, 0}, M_PLASTER, dusk,
           {0, 0}, {u1 - u0, deep});
    m.quad(q.P(u0, F, plane), q.P(u0, F, back), q.P(u0, z1, back), q.P(u0, z1, plane), q.D(), M_PLASTER, dim, {0, 0},
           {deep, z1 - F});
    m.quad(q.P(u1, F, back), q.P(u1, F, plane), q.P(u1, z1, plane), q.P(u1, z1, back), -q.D(), M_PLASTER, dim, {0, 0},
           {deep, z1 - F});
    if (guest >= 0) {
        const vec2 c = q.at((u0 + u1) / 2, plane - .55f);
        engine(Site(m, c, std::atan2(q.n.x, q.n.y) * 180 / PI, F, true), guest);
    }
    m.quad(q.P(u0, F, plane), q.P(u1, F, plane), q.P(u1, z1, plane), q.P(u0, z1, plane), q.N(), M_RAIL,
           Color(30, 36, 38, 62), {0, 0}, {u1 - u0, z1 - F});
    const int step = fine ? 1 : 2;
    for (int k = 0; k <= cols; k += k ? step : 1) {
        const float u = lerp(u0 + bar / 2, u1 - bar / 2, float(k) / float(cols));
        q.slab(m, u - bar / 2, u + bar / 2, F, z1, plane, plane + .05f, M_STEEL, frame);
    }
    for (int k = 0; k <= rows; k++) {
        const float z = lerp(F + bar / 2, z1 - bar / 2, float(k) / float(rows));
        q.slab(m, u0, u1, z - bar / 2, z + bar / 2, plane, plane + .045f, M_STEEL, frame);
    }
}
// A flight between two landings with a solid parapet of concrete on one side or on both.
void flight(const Site& s, vec2 a, vec2 b, float za, float zb, float half, int sides, float high, Color c, bool fine) {
    const vec2 d = normalize(b - a), n(-d.y, d.x);
    const float L = length(b - a);
    const int k = std::max(3, int(std::fabs(zb - za) / .175f + .5f));
    auto Q = [&](float t, float o, float z) { return s.P(a.x + d.x * t + n.x * o, a.y + d.y * t + n.y * o, z); };
    const vec3 along = s.D(d.x, d.y), across = s.D(n.x, n.y);
    const float up = zb > za ? 1.f : -1.f, slope = (zb - za) / L;
    if (fine)
        for (int i = 0; i < k; i++) {
            const float t0 = L * float(i) / float(k), t1 = L * float(i + 1) / float(k),
                        z = lerp(za, zb, float(i + (up > 0 ? 1 : 0)) / float(k)),
                        low = lerp(za, zb, float(i + (up > 0 ? 0 : 1)) / float(k));
            const float riser = up > 0 ? t0 : t1;
            s.m.quad(Q(t0, -half, z), Q(t1, -half, z), Q(t1, half, z), Q(t0, half, z), {0, 1, 0}, M_CONCRETE, c, {0, 0},
                     {1, .3f});
            s.m.quad(Q(riser, -half, low), Q(riser, half, low), Q(riser, half, z), Q(riser, -half, z), along * -up,
                     M_CONCRETE, c.scale(.9f), {0, 0}, {1, .17f});
        }
    else
        s.m.quad(Q(0, -half, za), Q(L, -half, zb), Q(L, half, zb), Q(0, half, za), {0, 1, 0}, M_CONCRETE, c, {0, 0},
                 {L, 1});
    const vec3 under = normalize(vec3(along.x * slope, -1, along.z * slope));
    s.m.quad(Q(0, half, za - .22f), Q(L, half, zb - .22f), Q(L, -half, zb - .22f), Q(0, -half, za - .22f), under,
             M_CONCRETE, c.scale(.86f), {0, 0}, {L, 2 * half});
    for (int e = 0; e < 2; e++) {
        const float o = e ? half : -half, w = e ? .13f : -.13f, sg = e ? 1.f : -1.f, h = sides >> e & 1 ? high : .04f;
        auto side = [&](float at, float dir) {
            const vec3 A = Q(0, at, za - .24f), B = Q(L, at, zb - .24f), C = Q(L, at, zb + h), D = Q(0, at, za + h);
            if (dir > 0) s.m.quad(B, A, D, C, across, M_CONCRETE, c, {0, 0}, {L, h});
            else s.m.quad(A, B, C, D, across * -1.f, M_CONCRETE, c, {0, 0}, {L, h});
        };
        side(o + w, sg);
        side(o, -sg);
        const vec3 A = Q(0, o, za + h), B = Q(L, o, zb + h), C = Q(L, o + w, zb + h), D = Q(0, o + w, za + h);
        if (e) s.m.quad(A, B, C, D, {0, 1, 0}, M_CONCRETE, c.scale(1.05f), {0, 0}, {L, .13f});
        else s.m.quad(D, C, B, A, {0, 1, 0}, M_CONCRETE, c.scale(1.05f), {0, 0}, {L, .13f});
        for (int f = 0; f < 2; f++) {
            const float t = f ? L : 0, z = f ? zb : za;
            s.m.quad(Q(t, o, z - .24f), Q(t, o + w, z - .24f), Q(t, o + w, z + h), Q(t, o, z + h),
                     along * (f ? 1.f : -1.f), M_CONCRETE, c, {0, 0}, {.13f, h});
        }
    }
}
// Letters that stand out from a wall.
void sign(Mesh& m, const Wall& q, const std::string& text, float u, float z, float h, float out, float gap, Color c) {
    plainLetters(m, text, q.P(u, z, out), q.D(), {0, 1, 0}, h, c, .06f, gap);
}

// ---------------------------------------------------------------- the old hall
const float BAY = 3.925f, FIRST = 1.27f;  // width of a bay; from the north corner to the first fin

void oldHall(Mesh& m, float yard) {
    const Wall E(H2, H1), N(H1, H4), W(H4, H3), S(H3, H2);
    const float L = E.L, D = N.L, TOP = 95.f, SPRING = 91.1f, R = 1.42f, LOW = 91.4f;
    const float east = -1.35f, west = -2.7f, north = -.45f, foot = F - .8f;
    // the edge of concrete: open arches to both long sides
    for (int s = 0; s < 2; s++) {
        const Wall& q = s ? W : E;
        const float from = s ? FIRST : L - FIRST - 7 * BAY;
        Paths edge = {path(box(0, L, SPRING, TOP))};
        std::vector<float> mid;
        for (int k = 0; k < 7; k++) mid.push_back(from + BAY * (float(k) + .5f));
        Paths holes;
        for (float c : mid) holes.push_back(path(round(c, R, SPRING - .5f, SPRING)));
        flat(m, q, subtract(edge, unite(holes)), 0, M_CONCRETE, RAW);
        const float in = s ? west : east;
        for (float c : mid) {  // the vault of each bay
            Ring arc;
            for (int k = 0; k <= 16; k++) {
                const float a = PI * float(k) / 16;
                arc.push_back({c + R * std::cos(a), SPRING + R * std::sin(a)});
            }
            reveal(m, q, arc, false, 0, in, M_CONCRETE, OLDRAW);
        }
        float u = 0;
        for (int k = 0; k <= 7; k++) {  // between the arches it is level
            const float e = k < 7 ? mid[size_t(k)] - R : L;
            m.quad(q.P(u, SPRING, in), q.P(e, SPRING, in), q.P(e, SPRING, 0), q.P(u, SPRING, 0), {0, -1, 0}, M_CONCRETE,
                   OLDRAW, {u, 0}, {e, 1.3f});
            if (k < 7) u = mid[size_t(k)] + R;
        }
    }
    for (int s = 0; s < 2; s++) {
        const Wall& q = s ? S : N;
        q.rect(m, 0, D, LOW, TOP, 0, M_CONCRETE, RAW);
        m.quad(q.P(0, LOW, -1), q.P(D, LOW, -1), q.P(D, LOW, 0), q.P(0, LOW, 0), {0, -1, 0}, M_CONCRETE, OLDRAW, {0, 0},
               {D, 1});
    }
    const float zr = TOP - .75f;  // the roof of pale sheets lies behind it
    for (const Wall* q : {&E, &N, &W, &S}) {
        m.quad(q->P(0, TOP, 0), q->P(q->L, TOP, 0), q->P(q->L - .3f, TOP, -.3f), q->P(.3f, TOP, -.3f), {0, 1, 0},
               M_CONCRETE, RAW.scale(1.05f), {0, 0}, {q->L, .3f});
        m.quad(q->P(q->L - .3f, zr, -.3f), q->P(.3f, zr, -.3f), q->P(.3f, TOP, -.3f), q->P(q->L - .3f, TOP, -.3f),
               -q->N(), M_CONCRETE, RAW, {0, 0}, {q->L, .75f});
    }
    const vec3 r0 = N.P(D / 2, zr + .8f, -.3f), r1 = S.P(D / 2, zr + .8f, -.3f);
    const Color sheet(206, 220, 227);
    m.quad(E.P(.3f, zr, -.3f), E.P(L - .3f, zr, -.3f), r0, r1, normalize(E.N() * .08f + vec3(0, 1, 0)), M_METAL, sheet,
           {0, 0}, {L, D / 2});
    m.quad(W.P(.3f, zr, -.3f), W.P(L - .3f, zr, -.3f), r1, r0, normalize(W.N() * .08f + vec3(0, 1, 0)), M_METAL, sheet,
           {0, 0}, {L, D / 2});

    // towards the avenue: gates, keyhole windows with green arcs, fins that step back
    const float e0 = L - FIRST - 7 * BAY;
    Paths wall = {path(box(.4f, L - .4f, 84.3f, SPRING + R + .1f))}, holes;
    for (int k = 0; k < 7; k++) {
        const float c = e0 + BAY * (float(k) + .5f);
        holes.push_back(path(round(c, 1.36f, 90.15f, 91.05f)));
        holes.push_back(path(box(c - .68f, c + .68f, 87.75f, 90.2f)));
    }
    holes = unite(holes);
    flat(m, E, subtract(wall, holes), east, M_GTILE, TILED);
    const Color drapes(112, 92, 78, 255);
    flat(m, E, holes, east - .2f, M_CURTAIN, drapes);
    for (int k = 0; k < 7; k++) {
        const float c = e0 + BAY * (float(k) + .5f), a = c - BAY / 2 + .28f, b = c + BAY / 2 - .28f, o = east - .17f;
        Ring rim = round(c, 1.36f, 90.15f, 91.05f);
        reveal(m, E, rim, true, east, east - .2f, M_PLASTER, TILED.scale(.8f));
        reveal(m, E, box(c - .68f, c + .68f, 87.75f, 90.15f), true, east, east - .2f, M_PLASTER, TILED.scale(.8f));
        for (float r : {1.33f, 1.02f})
            for (int i = 0; i < 16; i++) {
                const float p = PI * float(i) / 16, q = PI * float(i + 1) / 16;
                m.tube(E.P(c + r * std::cos(p), 91.05f + r * std::sin(p), o),
                       E.P(c + r * std::cos(q), 91.05f + r * std::sin(q), o), .035f, .035f, 5, M_STEEL, GREENS);
            }
        for (float r : {-1.33f, -1.02f, 1.02f, 1.33f})
            E.slab(m, c + r - .035f, c + r + .035f, 90.15f, 91.05f, o - .03f, o + .03f, M_STEEL, GREENS);
        E.slab(m, c - 1.36f, c + 1.36f, 90.12f, 90.2f, o - .03f, o + .03f, M_STEEL, GREENS);
        E.slab(m, c - 1.36f, c + 1.36f, 91.02f, 91.08f, o - .03f, o + .03f, M_STEEL, GREENS);
        for (float u : {-.66f, -.22f, .22f, .66f})
            E.slab(m, c + u - .025f, c + u + .025f, 87.75f, 92.2f, o - .03f, o + .02f, M_STEEL, CREAM);
        for (float z : {87.78f, 88.55f, 89.35f})
            E.slab(m, c - .68f, c + .68f, z - .025f, z + .025f, o - .03f, o + .02f, M_STEEL, CREAM);
        gate(m, E, a, b, 84.05f, -1.2f, 11, 9, CREAM, .05f, k == 2 || k == 6 ? 1 : k == 4 ? -1 : 0, true);
        E.slab(m, a, b, 84.05f, 84.32f, east - .1f, -1.08f, M_CONCRETE, OLDRAW.scale(1.1f));
        E.rect(m, a, b, foot, F + .02f, -1.2f, M_CONCRETE, OLDRAW);
    }
    for (int k = 0; k <= 7; k++) {
        const float u = e0 + BAY * float(k);
        E.slab(m, u - .21f, u + .21f, 86.1f, SPRING, east, -.62f, M_CONCRETE, RAW);
        E.slab(m, u - .28f, u + .28f, foot, 86.1f, east, -.15f, M_CONCRETE, RAW);
        if (k % 2 == 1) {  // lamps on the step
            m.tube(E.P(u, 86.1f, -.35f), E.P(u, 86.32f, -.35f), .025f, .025f, 6, M_STEEL, DARK);
            m.tube(E.P(u, 86.32f, -.42f), E.P(u, 86.38f, -.2f), .07f, .09f, 8, M_LAMP, Color(240, 236, 224), true);
        }
    }
    // the sides: the upper part stands out over the lower one
    for (int s = 0; s < 2; s++) {
        const Wall& q = s ? S : N;
        const float u0 = s ? -west : -east, u1 = s ? D + east : D + west;
        std::vector<Open> o;
        if (!s) {
            const float strip[4][2] = {{1.82f, 4.8f}, {4.98f, 7.87f}, {8.2f, 11.14f}, {11.5f, 14.17f}};
            for (auto& p : strip) o.push_back({p[0], p[1], 90.12f, 91.36f});
            const float small[6][2] = {{5.29f, 5.78f}, {5.96f, 6.44f},   {8.32f, 8.82f},
                                       {9.02f, 9.52f}, {11.62f, 12.11f}, {13.69f, 14.18f}};
            for (auto& p : small) o.push_back({p[0], p[1], 87.9f, 88.8f});
            o.push_back({16.02f, 16.48f, 88.88f, 91.36f});
        }
        const Wall up = part(q, u0, u1, north);
        std::vector<Open> t = o;
        for (auto& p : t) p.u0 -= u0, p.u1 -= u0;
        pierce(m, up, 86.05f, LOW + .02f, t, M_GTILE, TILED);
        for (auto& p : o)
            window(m, q, p.u0, p.u1, p.z0, p.z1, north, .16f, p.u1 - p.u0 > 1 ? 6 : 1, p.z1 - p.z0 > 2 ? 2 : 1, GREENS,
                   Color(84, 82, 78), TILED.scale(.8f), true, .055f);
        const float lower = -.9f;
        m.quad(q.P(u0, 85.6f, lower), q.P(u1, 85.6f, lower), q.P(u1, 86.05f, north), q.P(u0, 86.05f, north),
               normalize(q.N() - vec3(0, 1, 0)), M_PLASTER, TILED.scale(.9f), {u0, 0}, {u1, .6f});
        q.rect(m, u0, u1, foot, 85.6f, lower, M_GTILE, TILED);
        // where it ends at the gallery
        const Wall end =
            s ? Wall(q.at(u0, lower - 1.f), q.at(u0, north)) : Wall(q.at(u1, north), q.at(u1, lower - 1.f));
        end.rect(m, 0, end.L, 86.05f, SPRING + R, 0, M_GTILE, TILED);
        end.rect(m, s ? 0 : .45f, s ? 1.f : end.L, foot, 86.05f, 0, M_GTILE, TILED);
    }
    // towards the yard: a gallery behind the arches
    const float w0 = .9f, w1 = L - .9f, G = 85.6f;
    Paths rear = {path(box(w0, w1, foot, SPRING + R))}, doors;
    for (int k = 0; k < 7; k++) {
        const float c = FIRST + BAY * (float(k) + .5f);
        doors.push_back(path(box(c - .8f, c + .8f, G + .02f, 88.15f)));
        doors.push_back(path(box(c - 1.55f, c + 1.55f, F, 84.2f)));
    }
    flat(m, W, subtract(rear, unite(doors)), west, M_GTILE, TILED.scale(.96f));
    for (int k = 0; k < 7; k++) {
        const float c = FIRST + BAY * (float(k) + .5f);
        window(m, W, c - .8f, c + .8f, G + .02f, 88.15f, west, .14f, 2, 2, GREENS, Color(70, 74, 76), TILED.scale(.8f),
               true, .07f);
        window(m, W, c - 1.55f, c + 1.55f, F, 84.2f, west, .14f, 4, 4, CREAM, Color(46, 50, 52), TILED.scale(.8f), true,
               .06f);
    }
    for (int k = 0; k <= 7; k++) {
        const float u = clampv(FIRST + BAY * float(k), .3f, L - .3f);
        W.slab(m, u - .22f, u + .22f, std::min(yard, F) - .8f, SPRING, -.72f, -.1f, M_CONCRETE, OLDRAW);
    }
    W.slab(m, -.0f, L, G - .28f, G, west, -.05f, M_CONCRETE, OLDRAW);
    W.slab(m, .9f, L, G - .3f, 86.7f, -.05f, .1f, M_CONCRETE, RAW);
    for (int k = 0; k < 14; k++) {
        const float a = lerp(.9f, L, float(k) / 14), b = lerp(.9f, L, float(k + 1) / 14);
        m.tube(W.P(a, 87.f, .02f), W.P(b, 87.f, .02f), .025f, .025f, 6, M_STEEL, ALU);
        m.tube(W.P(a, 86.7f, .02f), W.P(a, 87.f, .02f), .018f, .018f, 5, M_STEEL, ALU);
    }
    N.slab(m, D - .95f - .22f, D - .95f + .22f, std::min(yard, F) - .8f, LOW, -.5f, -.06f, M_CONCRETE, OLDRAW);

    // the stair outside, three flights between parapets of concrete
    const float a = std::atan2(N.n.x, N.n.y) * 180 / PI;
    const Site s(m, N.at(17.5f), a, 0, true);  // x away from the wall, y to the right: westwards along it
    auto at = [](float along, float out) { return vec2(out, along - 17.5f); };
    const float g = yard, l1 = 82.75f, l2 = 83.7f, l3 = G;
    flight(s, at(14.6f, 2.35f), at(19.2f, 2.35f), g, l1, .6f, 2, .95f, RAW, true);
    flight(s, at(19.2f, .95f), at(15.7f, .95f), l1, l2, .6f, 0, .95f, OLDRAW, true);
    flight(s, at(15.7f, 2.35f), at(19.2f, 2.35f), l2, l3, .6f, 2, .95f, RAW, true);
    auto landing = [&](float along0, float along1, float o0, float o1, float z, int open) {  // parapets where not open
        const vec2 c = (at(along0, o0) + at(along1, o1)) * .5f;
        const float hx = std::fabs(o1 - o0) / 2, hy = (along1 - along0) / 2;
        s.box(c.x, c.y, hx, hy, z - .22f, z, M_CONCRETE, OLDRAW, true, true);
        if (!(open & 1)) s.box(c.x + hx - .065f, c.y, .065f, hy, z - .24f, z + .95f, M_CONCRETE, RAW, true);
        if (!(open & 2)) s.box(c.x, c.y + hy - .065f, hx, .065f, z - .24f, z + .95f, M_CONCRETE, RAW, true);
        if (!(open & 4)) s.box(c.x, c.y - hy + .065f, hx, .065f, z - .24f, z + .95f, M_CONCRETE, RAW, true);
    };
    landing(19.2f, 20.7f, .2f, 3.08f, l1, 4);
    landing(14.4f, 15.7f, .2f, 3.08f, l2, 2);
    landing(19.2f, 20.7f, -.6f, 3.08f, l3, 4);
    s.box(1.65f, 17.4f - 17.5f, .08f, 1.8f, g, l2 - .2f, M_CONCRETE, OLDRAW, true);  // the wall between the flights
    for (int k = 0; k < 2; k++) {                                                    // a thin rail on the parapets
        const float z0 = k ? l2 : g, z1 = k ? l3 : l1;
        const vec3 p = s.P(3.02f, 15.7f - 17.5f, z0 + 1.2f), q = s.P(3.02f, 19.2f - 17.5f, z1 + 1.2f),
                   e = s.P(3.02f, 20.6f - 17.5f, z1 + 1.2f);
        m.tube(p, q, .022f, .022f, 6, M_STEEL, ALU);
        m.tube(q, e, .022f, .022f, 6, M_STEEL, ALU);
        for (float t : {0.f, .33f, .66f, 1.f})
            m.tube(mix(p, q, t) - vec3(0, .26f, 0), mix(p, q, t), .015f, .015f, 5, M_STEEL, ALU);
    }
}

// ---------------------------------------------------------------- the block with the entrance
void entrance(Mesh& m) {
    const Wall q(M1, M2);  // read from its left corner
    const float L = q.L, foot = F - .8f, Z0 = 85.65f, Z1 = 89.7f, back = -.95f, G = 80.45f;
    const Wall side(q.at(0, -13.2f), q.at(0));
    // the white storey, standing out on two sides
    pierce(m, q, Z0, Z1, {{5.f, L - .02f, 86.47f, 88.17f}}, M_PLASTER, WHITEST);
    side.rect(m, 0, side.L, Z0, Z1, 0, M_PLASTER, WHITEST);
    q.slab(m, -.05f, L, Z1, Z1 + .08f, -.3f, .05f, M_METAL, Color(176, 178, 180));
    side.slab(m, 0, side.L, Z1, Z1 + .08f, -.3f, .05f, M_METAL, Color(176, 178, 180));
    recess(m, q, 5.f, L - .02f, 86.47f, 88.17f, .2f, M_PLAIN, DARK, WHITEST);
    q.rect(m, 5.f, L - .02f, 86.47f, 88.17f, -.17f, M_CURTAIN, Color(92, 84, 78, 255));
    for (int k = 0; k <= 12; k++) {
        const float u = lerp(5.03f, L - .06f, float(k) / 12);
        q.slab(m, u - .035f, u + .035f, 86.47f, 88.17f, -.18f, -.1f, M_STEEL, k % 3 ? ALU : GREENS);
        if (k < 12 && k % 2) q.slab(m, u, u + .42f, 86.52f, 88.12f, -.18f, -.14f, M_PLAIN, Color(44, 46, 48));
    }
    for (float z : {86.5f, 86.95f, 88.14f})
        q.slab(m, 5.f, L - .02f, z - .03f, z + .03f, -.18f, -.1f, M_STEEL, z > 88 ? GREENS : ALU);
    sign(m, q, "B V", 1.98f, 87.52f, .46f, .07f, .06f, Color(112, 108, 104));
    sign(m, q, "VILA VERDE", .72f, 86.74f, .46f, .07f, .02f, Color(112, 108, 104));
    m.quad(q.P(0, Z0, back - 4), q.P(L, Z0, back - 4), q.P(L, Z0, 0), q.P(0, Z0, 0), {0, -1, 0}, M_PLASTER,
           WHITEST.scale(.95f), {0, 0}, {L, 5});
    m.quad(side.P(0, Z0, -.6f), side.P(side.L, Z0, -.6f), side.P(side.L, Z0, 0), side.P(0, Z0, 0), {0, -1, 0},
           M_PLASTER, WHITEST.scale(.95f), {0, 0}, {side.L, .6f});
    // below it: a plain part in ochre, then an open porch of two storeys
    const float turn = 7.5f;
    std::vector<Open> o = {{.62f, 1.55f, 83.66f, 85.02f}, {4.4f, 4.9f, 83.6f, 85.02f}, {5.2f, 5.95f, 83.62f, 85.02f},
                           {.62f, 1.55f, 81.1f, 82.5f},   {5.24f, 5.9f, 81.1f, 82.5f}, {6.13f, 6.9f, 81.1f, 82.5f}};
    const Wall low = part(q, .45f, turn, back);
    std::vector<Open> t = o;
    for (auto& p : t) p.u0 -= .45f, p.u1 -= .45f;
    pierce(m, low, foot, Z0, t, M_PLASTER, OCHRE);
    for (size_t k = 0; k < o.size(); k++) {
        const Open& p = o[k];
        window(m, q, p.u0, p.u1, p.z0, p.z1, back, .15f, 1, 1, k == 1 ? GREENS : ALU,
               k < 3 ? Color(60, 62, 62) : Color(214, 216, 216), OCHRE.scale(.8f), true, .06f);
        if (k >= 3)
            q.rect(m, p.u0 + .05f, p.u1 - .05f, p.z0 + .04f, p.z1 - .04f, back - .1f, M_SLATS,
                   Color(226, 228, 228, 14));
    }
    const Wall flank = part(side, 0, side.L + back, -.45f);
    std::vector<Open> f;
    for (int k = 0; k < 4; k++)
        for (float z : {81.2f, 83.7f}) f.push_back({1.4f + 3.1f * float(k), 2.5f + 3.1f * float(k), z, z + 1.3f});
    pierce(m, flank, foot, Z0, f, M_PLASTER, OCHRE);
    for (auto& p : f)
        window(m, side, p.u0, p.u1, p.z0, p.z1, -.45f, .15f, 2, 1, ALU, Color(66, 68, 68), OCHRE.scale(.8f), true,
               .06f);
    const float in = back - 3.6f, B0 = 82.95f, B1 = 83.76f;
    Ring bend;  // the wall turns into the porch in a quarter circle
    for (int k = 0; k <= 8; k++) {
        const float a = PI / 2 * float(k) / 8;
        bend.push_back(q.at(turn + 1.9f * std::sin(a), back - 1.9f * (1 - std::cos(a))));
    }
    bend.push_back(q.at(turn + 1.9f, in));
    float run = 0;
    for (size_t k = 0; k + 1 < bend.size(); k++) {
        const Wall w(bend[k], bend[k + 1]);
        m.quad(w.P(0, foot), w.P(w.L, foot), w.P(w.L, Z0), w.P(0, Z0), w.N(), M_PLASTER, OCHRE.scale(1.04f),
               {run, foot}, {run + w.L, Z0});
        run += w.L;
    }
    const Wall deep = part(q, turn + 1.9f, L, in);
    std::vector<Open> p2 = {
        {.5f, 2.9f, G, 82.6f}, {4.6f, 5.7f, 81.2f, 82.4f}, {.5f, 2.9f, 83.9f, 85.2f}, {3.7f, 6.3f, 83.6f, 85.3f}};
    pierce(m, deep, foot, Z0, p2, M_PLASTER, Color(214, 158, 92, 205));
    for (auto& w : p2)
        window(m, deep, w.u0, w.u1, w.z0, w.z1, 0, .14f, w.u1 - w.u0 > 2 ? 4 : 2, 2, GREENS, Color(58, 64, 62),
               OCHRE.scale(.8f), true, .07f);
    m.quad(q.P(turn, G, back), q.P(L, G, back), q.P(L, G, in), q.P(turn, G, in), {0, 1, 0}, M_PAVER,
           Color(186, 176, 160), {0, 0}, {L - turn, 3.6f});
    q.rect(m, turn, L, foot, G, back, M_CONCRETE, OLDRAW);
    q.slab(m, turn + .9f, L, B0 - .02f, B0 + .22f, in, back, M_PLASTER, WHITEST);  // the balcony over the entrance
    q.slab(m, turn + 1.5f, L, B0, B1, back - .14f, back + .02f, M_PLASTER, WHITEST);
    m.tube(q.P(turn + 1.6f, 84.05f, back - .06f), q.P(L, 84.05f, back - .06f), .025f, .025f, 6, M_STEEL, ALU);
    for (int k = 0; k < 6; k++) {
        const float u = lerp(turn + 1.7f, L - .1f, float(k) / 5);
        m.tube(q.P(u, B1, back - .06f), q.P(u, 84.05f, back - .06f), .015f, .015f, 5, M_STEEL, ALU);
    }
    m.tube(q.P(13.65f, G, back - .5f), q.P(13.65f, Z0, back - .5f), .23f, .23f, 20, M_PLASTER, WHITEST);
    {  // the badge on the balcony is a plain ring here
        const Wall w = part(q, 0, L, back + .03f);
        for (int k = 0; k < 24; k++) {
            const float a = 2 * PI * float(k) / 24, b = 2 * PI * float(k + 1) / 24;
            m.tube(w.P(13.65f + .42f * std::cos(a), 83.4f + .42f * std::sin(a), .03f),
                   w.P(13.65f + .42f * std::cos(b), 83.4f + .42f * std::sin(b), .03f), .05f, .05f, 5, M_STEEL,
                   Color(150, 128, 84));
        }
    }
}
void entranceRest(Mesh& m, const Ring& r) {  // its back, and the roof
    const Color roof(98, 86, 86);
    flatRoof(m, r, 89.7f, .0f, WHITEST, roof);
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        if (q.L < .5f || length(q.a - M1) < .2f || length(q.at(q.L) - M1) < .2f) continue;
        std::vector<Open> o;
        const vec2 c = q.at(q.L / 2) - H2, along = normalize(H3 - H2);
        const bool hidden = std::fabs(cross(along, c)) < 1.2f || q.L < 3;  // against the old hall
        for (int k = 0, n = hidden ? 0 : int(q.L / 3.2f); k < n; k++)
            for (float z : {81.3f, 84.1f, 87.f}) {
                const float u = q.L * (float(k) + .5f) / float(n);
                o.push_back({u - .6f, u + .6f, z, z + 1.25f});
            }
        pierce(m, q, F - .8f, 89.7f, o, M_GTILE, TILED.scale(.9f));
        for (auto& p : o)
            window(m, q, p.u0, p.u1, p.z0, p.z1, 0, .15f, 2, 1, GREENS, Color(66, 68, 68), TILED.scale(.75f), true,
                   .06f);
    }
}

// ---------------------------------------------------------------- the new hall
// Rows from the top, as they hang there: r red, w wine, o orange, a dot is a window.
const char* const SKIN[7] = {"owrrowowrwrwr.orowo", "wr.wrr.r.ororrwrrr.", ".rrowrrrwrr.rrr.ror", "rwrrr.wo.orrrowow.w",
                             "wo.wrorwrr.wr.r.rrr", "rwrowrwrrworrwrrowo", "wrowrwoworwrworwror"};

void panels(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, bool mirror) {
    const int C = 19, R = 7;
    const float w = (u1 - u0) / C, h = (z1 - z0) / R;
    for (int r = 0; r < R; r++) {
        for (int c = 0; c < C; c++) {
            const char k = SKIN[r][mirror ? C - 1 - (c * 7 + r * 3) % C : c];
            const float a = u0 + w * float(c), b = a + w, t = z1 - h * float(r), l = t - h;
            const float d = hash2(c * 3 + r, r * 5 + c, 23), out = .06f + .11f * d;
            if (k == '.') {  // a window in a white frame
                q.slab(m, a + .02f, b - .02f, l + .06f, t - .06f, 0, .1f, M_STEEL, ALU);
                m.quad(q.P(a + .1f, l + .13f, .105f), q.P(b - .1f, l + .13f, .105f), q.P(b - .1f, t - .13f, .105f),
                       q.P(a + .1f, t - .13f, .105f), q.N(), M_CURTAIN, Color(96, 102, 108, 255), {.2f, 0}, {w, h});
                continue;
            }
            const float s = .93f + .14f * hash2(r * 7 + c, c, 24);
            const Color col = k == 'o'   ? Color(228, 160, 52).scale(s)
                              : k == 'w' ? Color(86, 30, 46).scale(s)
                                         : Color(178, 36, 44).scale(s);
            q.slab(m, a + .006f, b - .006f, l + .006f, t - .006f, 0, out, M_STEEL, col);
        }
    }
}
void newHall(Mesh& m) {
    const Wall q(N1, N2);
    const float L = q.L, D1 = 7.9f, D2 = 15.95f, TOP = 89.1f, IN = -.9f, P0 = 84.45f, P1 = 88.76f, SIDE = 83.35f,
                REAR = 85.7f, foot = F - 1.6f;
    const Wall n1(q.at(0, -D1), q.at(0)), s1(q.at(L), q.at(L, -D1)), e1(q.at(L, -D1), q.at(0, -D1));
    // the white frame round the upper floor
    for (const Wall* w : {&n1, &s1}) {
        w->rect(m, 0, w->L, SIDE, TOP, 0, M_PLASTER, WHITEST);
        m.quad(w->P(0, SIDE, -.45f), w->P(w->L, SIDE, -.45f), w->P(w->L, SIDE, 0), w->P(0, SIDE, 0), {0, -1, 0},
               M_PLASTER, WHITEST.scale(.95f), {0, 0}, {D1, .45f});
    }
    for (int s = 0; s < 2; s++) {
        const Wall& w = s ? e1 : q;
        w.rect(m, 0, L, P1, TOP, 0, M_PLASTER, WHITEST);
        for (int e = 0; e < 2; e++) {
            const float a = e ? L - .3f : 0, b = e ? L : .3f, c = e ? L - .3f : .3f;
            w.rect(m, a, b, s ? REAR : SIDE, P1, 0, M_PLASTER, WHITEST);
            m.quad(w.P(c, SIDE, e ? IN : 0), w.P(c, SIDE, e ? 0 : IN), w.P(c, P1, e ? 0 : IN), w.P(c, P1, e ? IN : 0),
                   w.D() * (e ? -1.f : 1.f), M_PLASTER, WHITEST, {0, 0}, {-IN, P1 - SIDE});
        }
        m.quad(w.P(.3f, P1, IN), w.P(L - .3f, P1, IN), w.P(L - .3f, P1, 0), w.P(.3f, P1, 0), {0, -1, 0}, M_PLASTER,
               WHITEST, {0, 0}, {L, -IN});
        const Wall skin = part(w, .3f, L - .3f, IN - .02f);
        skin.rect(m, 0, skin.L, s ? REAR : P0, P1, 0, M_PLAIN, Color(40, 20, 26));
        panels(m, skin, 0, skin.L, s ? REAR + .05f : P0, P1, s);
        if (!s)
            m.quad(skin.P(0, P0, -.5f), skin.P(skin.L, P0, -.5f), skin.P(skin.L, P0, .12f), skin.P(0, P0, .12f),
                   {0, -1, 0}, M_PLASTER, Color(70, 60, 66), {0, 0}, {L, .6f});
    }
    flatRoof(m, {q.at(0), q.at(0, -D1), q.at(L, -D1), q.at(L)}, TOP - .12f, .12f, WHITEST, Color(120, 112, 112));
    // below: four gates between posts, then a grey wall with the small door
    const float plane = -1.2f, doors[4][2] = {{.9f, 4.8f}, {5.2f, 9.05f}, {9.5f, 13.38f}, {13.8f, 17.35f}};
    const int guest[4] = {0, 2, 1, 0};
    for (int k = 0; k < 4; k++) gate(m, q, doors[k][0], doors[k][1], P0, plane, 3, 7, ALU, .075f, guest[k], true);
    for (float u : {.6f, 5.f, 9.27f, 13.6f, 17.55f})
        q.slab(m, u - (u < 1 ? .15f : .2f), u + (u < 1 ? .3f : .2f), foot, P0, plane - .3f, plane + .12f, M_PLASTER,
               u < 1 ? ASH : Color(196, 196, 198, 200));
    q.rect(m, .45f, L, foot, F + .02f, plane, M_CONCRETE, OLDRAW);
    const Wall grey = part(q, 17.6f, L - .3f, plane);
    pierce(m, grey, F, P0, {{.55f, 1.5f, F + .03f, 82.2f}}, M_PLASTER, ASH);
    window(m, grey, .55f, 1.5f, F + .03f, 82.2f, 0, .14f, 1, 1, ALU, Color(72, 78, 78), ASH, true, .07f);
    q.slab(m, 18.2f, 21.3f, 82.28f, 82.52f, plane, plane + .85f, M_PLASTER, ASH.scale(1.1f));
    q.slab(m, .72f, 2.2f, 80.75f, 81.05f, plane + .06f, plane + .08f, M_PLAIN, Color(176, 24, 26));
    sign(m, q, "BOMBEIROS", .86f, 80.83f, .15f, plane + .15f, .01f, Color(240, 240, 240));
    // the long low part behind, and the ground floor of both
    const float set = -.45f;
    const Wall n2(q.at(0, -D2), q.at(0, plane)), s2(q.at(L, plane), q.at(L, -D2)), e2(q.at(L, -D2), q.at(0, -D2));
    const float a = n2.L;  // counted from the street on the drawing
    std::vector<Open> o = {{a - 5.1f, a - 1.1f, 81.08f, 81.68f}, {a - 7.75f, a - 6.3f, 81.08f, 81.68f}};
    pierce(m, part(n2, 0, a, set), foot, REAR, o, M_PLASTER, ASH);
    for (auto& p : o) window(m, n2, p.u0, p.u1, p.z0, p.z1, set, .16f, 2, 1, ALU, Color(70, 76, 80), ASH, true, .05f);
    part(s2, 0, s2.L, set).rect(m, 0, s2.L, foot, REAR, 0, M_PLASTER, ASH);
    const float yard = -1.4f, post[5] = {.45f, 6.f, 11.7f, 17.4f, L - .45f};
    for (int k = 0; k < 4; k++)
        gate(m, e2, post[k] + .3f, post[k + 1] - .3f, 84.6f, yard, 5, 6, ALU, .075f, k == 1 ? 0 : k == 3 ? 2 : 1, true);
    for (float u : post) e2.slab(m, u - .3f, u + .3f, foot, REAR - .5f, yard - .1f, -.05f, M_PLASTER, ASH);
    e2.rect(m, .15f, L - .15f, 84.6f, REAR - .5f, yard, M_PLASTER, ASH.scale(.9f));
    m.quad(e2.P(0, REAR - .5f, yard), e2.P(L, REAR - .5f, yard), e2.P(L, REAR - .5f, 0), e2.P(0, REAR - .5f, 0),
           {0, -1, 0}, M_PLASTER, ASH, {0, 0}, {L, -yard});
    e2.slab(m, 0, L, REAR - .5f, REAR, yard, .05f, M_PLASTER, Color(96, 95, 102, 205));
    e2.rect(m, 0, L, foot, F + .02f, yard + .02f, M_CONCRETE, OLDRAW);
    m.quad(e2.P(0, F + .02f, 0), e2.P(L, F + .02f, 0), e2.P(L, F + .02f, yard), e2.P(0, F + .02f, yard), {0, 1, 0},
           M_CONCRETE, OLDRAW, {0, 0}, {L, -yard});
    flatRoof(m, {q.at(.45f, -D1 + .2f), q.at(.45f, -D2), q.at(L - .45f, -D2), q.at(L - .45f, -D1 + .2f)}, REAR - .06f,
             .06f, ASH, Color(118, 110, 110));
}

// ---------------------------------------------------------------- the training tower
void tower(Mesh& m, float ground) {
    // y runs to the stair, x to the street; both count from the corner of the shaft that looks to the crossing
    const Site s(m, T0, std::atan2(TN.x, TN.y) * 180 / PI, 0, true);
    auto Y = [](float e) { return -e; };  // the stair is to the left of whoever looks from the street
    auto at = [&](float n, float e) { return s.at(n, Y(e)); };
    const float W = 3.96f, B = 4.32f, foot = ground - 1.f, DECK = 96.2f, RIM = 97.25f;
    const Wall north(at(0, B), at(0, 0)), west(at(0, 0), at(-W, 0)), south(at(-W, 0), at(-W, B)),
        east(at(-W, B), at(0, B));
    const Color white = LIME;
    struct Hole_ {
        const Wall* w;
        float u0, u1, z0, z1;
    };
    std::vector<Open> on, ow, os, oe;
    for (float z : {86.62f, 90.22f, 93.76f}) {
        on.push_back({B - .97f, B - .53f, z, z + 1.5f});
        ow.push_back({.31f, .75f, z, z + 1.5f});
        os.push_back({.5f, 1.35f, z - 1.6f, z + .7f});
        os.push_back({2.2f, 2.75f, z - .4f, z + 1.1f});
        oe.push_back({1.4f, 2.3f, z - 1.6f, z + .5f});
    }
    ow.push_back({1.95f, 2.95f, 80.96f, 81.84f});
    os.push_back({.35f, .95f, 81.6f, 84.2f});
    const std::vector<Open>* all[4] = {&on, &ow, &os, &oe};
    const Wall* side[4] = {&north, &west, &south, &east};
    for (int k = 0; k < 4; k++) {
        pierce(m, *side[k], foot, 95.9f, *all[k], M_PLASTER, white);
        for (auto& p : *all[k])
            window(m, *side[k], p.u0, p.u1, p.z0, p.z1, 0, .16f, p.u1 - p.u0 > .9f ? 2 : 1, 1,
                   k < 2 ? ALU : Color(70, 74, 74), Color(74, 82, 90), white.scale(.85f), true, .05f);
    }
    for (float z : {84.85f, 88.45f, 92.05f}) {  // small balconies away from the street
        south.slab(m, .2f, 1.75f, z - .15f, z + .35f, 0, .95f, M_CONCRETE, RAW);
        for (int k = 0; k <= 9; k++) {
            const float u = lerp(.25f, 1.7f, float(k) / 9);
            m.tube(south.P(u, z + .35f, .9f), south.P(u, z + 1.f, .9f), .012f, .012f, 4, M_STEEL, Color(90, 92, 92));
        }
        m.tube(south.P(.22f, z + 1.f, .9f), south.P(1.73f, z + 1.f, .9f), .02f, .02f, 6, M_STEEL, Color(90, 92, 92));
        for (float u : {.22f, 1.73f})
            m.tube(south.P(u, z + 1.f, .9f), south.P(u, z + 1.f, 0), .02f, .02f, 6, M_STEEL, Color(90, 92, 92));
    }
    // the deck with its slanting underside, and the roof on four posts
    const float out = .9f;
    auto grown = [&](float d) {
        return Ring{at(d, -d), at(-W - d, -d), at(-W - d, B + d * .55f), at(d, B + d * .55f)};
    };
    const Ring wall = grown(0), rim = grown(out), inner = grown(out - .16f);
    for (size_t i = 0; i < 4; i++) {
        const Wall r(rim[i], rim[(i + 1) % 4]), c(wall[i], wall[(i + 1) % 4]), n(inner[i], inner[(i + 1) % 4]);
        m.quad(c.P(0, 95.85f), c.P(c.L, 95.85f), r.P(r.L, DECK), r.P(0, DECK), normalize(r.N() - vec3(0, 2, 0)),
               M_CONCRETE, OLDRAW, {0, 0}, {r.L, 1});
        r.rect(m, 0, r.L, DECK, RIM, 0, M_CONCRETE, OLDRAW);
        m.quad(n.P(n.L, DECK), n.P(0, DECK), n.P(0, RIM), n.P(n.L, RIM), -n.N(), M_CONCRETE, OLDRAW, {0, 0}, {n.L, 1});
        m.quad(r.P(0, RIM), r.P(r.L, RIM), n.P(n.L, RIM), n.P(0, RIM), {0, 1, 0}, M_CONCRETE, RAW, {0, 0}, {r.L, .16f});
    }
    auto slab = [&](float n0, float n1, float e0, float e1, float z0, float z1, Color c) {
        s.box((n0 + n1) / 2, Y((e0 + e1) / 2), std::fabs(n1 - n0) / 2, std::fabs(e1 - e0) / 2, z0, z1, M_CONCRETE, c,
              true, true);
    };
    slab(-W - .7f, .7f, -.7f, B + .3f, DECK - .02f, DECK + .02f, OLDRAW.scale(1.1f));
    slab(-W - .5f, .5f, -.5f, B + .3f, 98.45f, 98.92f, OLDRAW);
    for (float n : {-.18f, -W + .18f})
        for (float e : {.18f, B - .18f}) slab(n - .15f, n + .15f, e - .15f, e + .15f, DECK, 98.45f, OLDRAW);

    // the open stair: four posts, landings by turns towards the street and away from it
    const float e0 = 4.95f, e1 = 8.3f, n0 = -2.1f, n1 = 1.6f, mid = (e0 + e1) / 2;
    for (float n : {n0, n1})
        for (float e : {e0, e1}) slab(n - .18f, n + .18f, e - .18f, e + .18f, foot, 99.15f, RAW);
    slab(-3.3f, 2.1f, 4.45f, 8.75f, 99.15f, 99.62f, OLDRAW);
    auto rail = [&](float n, float a, float b, float z) { slab(n - .065f, n + .065f, a, b, z - .24f, z + 1.05f, RAW); };
    auto cheek = [&](float e, float a, float b, float z) {
        slab(a, b, e - .065f, e + .065f, z - .24f, z + 1.05f, RAW);
    };
    const float half = (e1 - e0) / 4;
    for (int k = 0; k < 5; k++) {
        const float S = DECK - 3.6f * float(k), N = S - 1.65f;  // floors of the two landings
        slab(-3.05f, n0 + .25f, e0 - .15f, e1 + .15f, S - .22f, S, OLDRAW);
        rail(-3.f, e0 - .1f, e1 + .1f, S);
        cheek(e1 + .12f, -3.05f, n0 + .25f, S);
        cheek(e0 - .12f, -3.05f, n0 - .1f, S);
        if (k == 4) {
            flight(s, {n0 + .25f, Y(mid + half)}, {n1 - 1.1f, Y(mid + half)}, S, ground, half - .1f, 3, .95f, RAW,
                   true);
            break;
        }
        slab(n1 - 1.1f, n1 + .12f, e0 - .1f, e1 + .1f, N - .22f, N, OLDRAW);
        rail(n1 + .1f, e0 + .1f, e1 - .1f, N);
        cheek(e1 + .12f, n1 - 1.1f, n1 + .1f, N);
        flight(s, {n0 + .25f, Y(mid + half)}, {n1 - 1.1f, Y(mid + half)}, S - 3.6f, N, half - .1f, 1, .95f, RAW, true);
        flight(s, {n1 - 1.1f, Y(mid - half)}, {n0 + .25f, Y(mid - half)}, N, S, half - .1f, 2, .95f, OLDRAW, true);
    }
    // the mast: three legs with braces, a few aerials
    const vec2 c(-1.4f, Y(3.6f));
    const Color zinc(184, 188, 190);
    auto leg = [&](int k, float z) {
        const float a = 2 * PI * float(k % 3) / 3, r = .24f - .012f * (z - 98.9f);
        return s.P(c.x + r * std::cos(a), c.y + r * std::sin(a), z);
    };
    for (int k = 0; k < 3; k++) m.tube(leg(k, 98.9f), leg(k, 109.4f), .02f, .016f, 5, M_STEEL, zinc);
    for (int i = 0; i < 21; i++)
        for (int k = 0; k < 3; k++)
            m.tube(leg(k + i % 2, 98.9f + .5f * float(i)), leg(k + 1 - i % 2, 99.4f + .5f * float(i)), .009f, .009f, 4,
                   M_STEEL, zinc);
    m.tube(s.P(c.x, c.y, 109.4f), s.P(c.x, c.y, 111.6f), .016f, .008f, 5, M_STEEL, zinc);
    for (float z : {104.2f, 106.f, 107.6f}) {
        m.tube(s.P(c.x - .1f, c.y - 1.f, z), s.P(c.x + .1f, c.y + 1.f, z), .012f, .012f, 4, M_STEEL, zinc);
        for (float y : {-1.f, 1.f})
            m.tube(s.P(c.x + .1f * y, c.y + y, z - .6f), s.P(c.x + .1f * y, c.y + y, z + .8f), .012f, .012f, 4, M_STEEL,
                   zinc);
    }
    m.tube(s.P(-W + .1f, Y(.3f), 98.9f), s.P(-W + .1f, Y(.3f), 101.2f), .012f, .008f, 5, M_STEEL, zinc);

    // the low store before it
    const float top = 83.2f;
    const Ring block1 = {at(1.9f, 4.25f), at(1.9f, 8.7f), at(4.95f, 8.7f), at(4.95f, 4.25f)},
               block2 = {at(0, 0), at(0, 4.25f), at(2.5f, 4.25f), at(2.5f, 0)};
    for (const Ring* b : {&block1, &block2}) {
        Ring q = *b;
        makeCCW(q);
        flatRoof(m, q, top - .06f, .06f, LIME, Color(112, 106, 102));
        for (size_t i = 0; i < 4; i++) {
            const Wall w(q[i], q[(i + 1) % 4]);
            w.rect(m, 0, w.L, foot, top, 0, M_PLASTER, LIME);
        }
    }
    const Wall lou(at(4.95f, 8.7f), at(4.95f, 4.25f)), small(at(2.5f, 4.25f), at(2.5f, 0)),
        door(at(4.95f, 4.25f), at(2.5f, 4.25f)), twin(at(2.5f, 0), at(0, 0));
    auto slats = [&](const Wall& w, float u0, float u1, float z0, float z1, int leaves) {
        w.slab(m, u0 - .05f, u1 + .05f, z0 - .05f, z1 + .05f, 0, .03f, M_STEEL, ALU);
        for (int k = 0; k < leaves; k++)
            w.rect(m, lerp(u0, u1, float(k) / float(leaves)) + .03f, lerp(u0, u1, float(k + 1) / float(leaves)) - .03f,
                   z0, z1, .035f, M_SLATS, Color(226, 228, 228, 18));
    };
    slats(lou, .65f, 4.f, 81.75f, 82.45f, 4);
    slats(small, 3.3f, 3.75f, 81.95f, 82.6f, 1);
    for (const Wall* w : {&door, &twin}) {
        w->slab(m, .45f, 1.95f, ground - .1f, 82.3f, 0, .04f, M_METAL, Color(230, 231, 230));
        slats(*w, .55f, 1.85f, 81.55f, 82.15f, 2);
        w->slab(m, 1.185f, 1.215f, ground - .1f, 82.3f, .04f, .045f, M_PLAIN, Color(120, 122, 122));
    }
}
}  // namespace

Ring fireOutline(int part_) {
    const Wall q(N1, N2);
    auto T = [](float n, float e) { return T0 + TN * n + TE * e; };
    Ring r;
    switch (part_) {
        case 0: r = {H1, H4, H3, H2}; break;
        case 1:
            r = {M1,
                 M2,
                 vec2(-219.95f, 264.1f),
                 vec2(-237.95f, 272.75f),
                 vec2(-239.2f, 273.7f),
                 vec2(-247.6f, 262.1f),
                 vec2(-244.4f, 259.3f),
                 vec2(-239.6f, 256.5f),
                 Wall(M1, M2).at(0, -13.2f)};
            break;
        case 2: r = {q.at(0), q.at(0, -15.95f), q.at(q.L, -15.95f), q.at(q.L)}; break;
        default:
            r = {T(0, 0),        T(-3.96f, 0),    T(-3.96f, 4.32f), T(-3.05f, 4.32f), T(-3.05f, 8.5f),
                 T(4.95f, 8.7f), T(4.95f, 4.25f), T(2.5f, 4.25f),   T(2.5f, 0)};
    }
    makeCCW(r);
    return r;
}
void meshFireStation(const World& w, const Building& b, Mesh& m, int part_) {
    auto low = [&](const Ring& r) {
        float z = 1e9f;
        for (vec2 p : r) z = std::min(z, w.ter.at(p));
        return z;
    };
    switch (part_) {
        case 0: oldHall(m, w.ter.at(Wall(H1, H4).at(14.6f, 2.4f)) + .04f); break;
        case 1:
            entrance(m);
            entranceRest(m, b.fp);
            break;
        case 2: newHall(m); break;
        default: tower(m, low(b.fp) + .1f);
    }
}
}  // namespace vv
