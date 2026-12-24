// Capela de Santo Antonio with its raised yard. The front and the sides were measured on street-level pictures of 2024
// and 2026, whose places are known: every corner of the outline, traced from the photo of 2025, was seen under the
// right angle to a few centimetres. Heights count from the floor of the yard. At the end of the file: the small chapel
// of Senhor do Ribeiro with its porch and bell gable, measured the same way.
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {

const vec2 FRONT(36.29f, -11.43f);  // the middle of the front, at the foot
constexpr float HEADING = 226.4f;   // that it looks to
constexpr float NAVE = 17.8f, LENGTH = 22.7f, HALF = 3.0f, NARROW = 2.25f, EAVE = 4.72f, LOW_EAVE = 4.3f;
// The yard, against the clock from the right hand pillar of the stairs in the west.
const Ring YARD = {{30.55f, -11.75f}, {37.48f, -16.35f}, {41.79f, -17.06f}, {47.75f, -11.29f}, {48.7f, -9.38f},
                   {57.76f, -.35f},   {56.31f, 2.85f},   {53.91f, 7.15f},   {50.78f, 10.73f},  {45.54f, 5.9f},
                   {40.29f, 1.9f},    {33.14f, -5.5f},   {30.3f, -9.45f}};
const Color STONE(222, 208, 180), WARM(212, 194, 160), OLD_STONE(176, 164, 138), WALL(250, 242, 226),
    PLASTER(250, 249, 245), IRON_(54, 56, 58), PIPE(112, 70, 54);

// A strip of stone that climbs from one point of a wall to another.
void rake(Mesh& m, const Wall& q, vec2 a, vec2 b, float h, float o0, float o1, Color c) {
    const vec3 up(0, h, 0), A = q.P(a.x, a.y, o1), B = q.P(b.x, b.y, o1), C = q.P(b.x, b.y, o0), D = q.P(a.x, a.y, o0);
    const float L = length(b - a);
    m.quad(A, B, B + up, A + up, q.N(), M_GRANITE, c, {0, 0}, {L, h});
    const vec3 n = normalize(cross(B - A, C - B)), top = n.y < 0 ? -n : n;
    m.quad(A + up, B + up, C + up, D + up, top, M_GRANITE, c, {0, 0}, {L, o1 - o0});
    m.quad(D, C, B, A, -top, M_GRANITE, c, {0, 0}, {L, o1 - o0});
    m.quad(C, D, D + up, C + up, -q.N(), M_GRANITE, c, {0, 0}, {L, h});
}
// A body of square plan whose half width changes with the height.
void squares(const Site& s, float x, float y, const std::vector<vec2>& line, Color c) {
    for (size_t i = 0; i + 1 < line.size(); i++) {
        auto r = [&](float h) { return Ring{{x - h, y - h}, {x + h, y - h}, {x + h, y + h}, {x - h, y + h}}; };
        s.loft(r(line[i].x), line[i].y, r(line[i + 1].x), line[i + 1].y, M_GRANITE, c, i + 2 == line.size());
    }
}
void ball(const Site& s, float x, float y, float up, float r, Color c) {
    std::vector<vec2> p;
    for (int k = 0; k <= 10; k++)
        p.push_back({r * std::sin(PI * float(k) / 10), up - r * std::cos(PI * float(k) / 10)});
    s.turned(x, y, p, 20, M_GRANITE, c);
}
void pinnacleOn(const Site& s, float x, float y, float up) {  // block, neck, a pear of four sides and a ball
    squares(s, x, y,
            {{.25f, up},
             {.27f, up + .05f},
             {.27f, up + .1f},
             {.17f, up + .12f},
             {.17f, up + .38f},
             {.2f, up + .42f},
             {.2f, up + .46f},
             {.1f, up + .5f},
             {.095f, up + .56f},
             {.185f, up + .68f},
             {.165f, up + .82f},
             {.05f, up + 1.24f}},
            OLD_STONE);
    ball(s, x, y, up + 1.33f, .1f, OLD_STONE);
}
void crossOn(const Site& s, float x, float up, float h, Color c) {
    squares(s, x, 0, {{.17f, up}, {.17f, up + .34f}, {.23f, up + .38f}, {.23f, up + .46f}, {.12f, up + .48f}}, c);
    s.box(x, 0, .075f, .085f, up + .46f, up + .46f + h, M_GRANITE, c);
    s.box(x, 0, .07f, h * .32f, up + .46f + h * .7f, up + .46f + h * .7f + .16f, M_GRANITE, c, true, true);
}
// Four lobes in a circle of stone: the frame stands out, bars cross the dark opening.
void lobes(Mesh& m, const Wall& q, float u, float z, float R, float r) {
    const int K = 48;
    auto edge = [&](float a, float size) {
        const float t = std::remainder(a, PI / 2), d = size * .46f, w = size * .54f;
        return d * std::cos(t) + std::sqrt(std::max(0.f, w * w - d * d * std::sin(t) * std::sin(t)));
    };
    auto P = [&](float a, float size, float out) {
        const float e = edge(a, size);
        return q.P(u + e * std::cos(a), z + e * std::sin(a), out);
    };
    const uint32_t f = m.vert(q.P(u, z, .012f), q.N(), M_PLAIN, 0, 0, Color(30, 33, 38));
    for (int k = 0; k <= K; k++) m.vert(P(2 * PI * float(k) / K, r, .012f), q.N(), M_PLAIN, 0, 0, Color(30, 33, 38));
    for (uint32_t k = 0; k < uint32_t(K); k++) m.tri(f, f + 1 + k, f + 2 + k);
    for (int k = 0; k < K; k++) {
        const float a = 2 * PI * float(k) / K, b = 2 * PI * float(k + 1) / K;
        m.quad(P(a, r, .11f), P(a, R, .11f), P(b, R, .11f), P(b, r, .11f), q.N(), M_GRANITE, STONE, {a * R, 0},
               {b * R, R - r});
        m.quad(P(a, R, .11f), P(a, R, 0), P(b, R, 0), P(b, R, .11f), M_GRANITE, STONE);
        m.quad(P(b, r, .11f), P(b, r, 0), P(a, r, 0), P(a, r, .11f), M_GRANITE, STONE.scale(.9f));
    }
    for (float d : {-.3f, 0.f, .3f}) {
        const float h = edge(PI / 2, r) * (d == 0 ? 1.f : .62f);
        q.slab(m, u + d * r - .008f, u + d * r + .008f, z - h, z + h, .02f, .035f, M_PLAIN, IRON_);
        q.slab(m, u - h, u + h, z + d * r - .008f, z + d * r + .008f, .02f, .035f, M_PLAIN, IRON_);
    }
}
// The gable at an end of nave or chancel: a pier at either side, raking cornice, pinnacles and a cross.
void gable(const Site& s, float x, float half, float eave, float pier, float pitch, bool front, float depth) {
    // s looks out of this end; x is the plane of the wall
    Mesh& m = s.m;
    const Wall q(s.at(x, -half - .1f), s.at(x, half + .1f));
    const float mid = q.L / 2, k = eave / 4.72f;
    const Color c = front ? WARM : STONE;
    for (float y : {-1.f, 1.f}) {
        const float cy = y * (half - pier / 2 + .04f), hy = pier / 2 + .02f, cx = x - depth / 2 + .1f, hx = depth / 2;
        auto layer = [&](float z0, float z1, float out, Color col) {
            s.box(cx, cy, hx + out, hy + out, z0, z1, M_GRANITE, col, true, true);
        };
        layer(-.35f, .42f, .05f, c.scale(.92f));
        layer(.4f, 3.84f * k, 0, c);
        layer(3.82f * k, 3.95f * k, .05f, c);
        layer(3.95f * k, 4.08f * k, .1f, c);
        layer(4.08f * k, 4.19f * k, .14f, c.scale(.96f));
        layer(4.19f * k, 4.42f * k, 0, c);
        layer(4.42f * k, 4.52f * k, .08f, c);
        layer(4.52f * k, 4.62f * k, .16f, c);
        layer(4.62f * k, 4.72f * k, .22f, OLD_STONE);
        layer(4.72f * k, 5.12f * k, .02f, OLD_STONE.scale(.95f));
        layer(5.12f * k, 5.23f * k, .1f, OLD_STONE);
        for (float up : {.95f, 1.55f, 2.2f, 2.75f, 3.3f})  // joints of the courses
            s.box(cx, cy, hx + .002f, hy + .002f, up * k, up * k + .008f, M_PLAIN, JOINT, false);
        pinnacleOn(s, cx + .05f, cy, 5.23f * k);
    }
    const float apex = eave + (mid - .1f) * pitch + .12f + (front ? .0f : -.05f);
    const float u0 = pier + .12f;
    for (int side = 0; side < 2; side++) {
        auto at = [&](float u, float drop) {
            const float z = apex - pitch * std::fabs(u - mid) - drop;
            return vec2(side ? q.L - u : u, z + s.z);
        };
        auto strip = [&](float drop, float h, float o0, float o1, Color col) {
            const vec2 a = at(u0 - .1f, drop), b = at(mid, drop);
            if (side) rake(m, q, b, a, h, o0, o1, col);
            else rake(m, q, a, b, h, o0, o1, col);
        };
        strip(.62f, .22f, -.3f, .08f, c);
        strip(.40f, .3f, -.3f, .17f, OLD_STONE);
        strip(.10f, .1f, -.36f, .27f, OLD_STONE.scale(.96f));
    }
    crossOn(s, x - .1f, apex - .06f, front ? 1.23f : .95f, front ? STONE : OLD_STONE);
}
void pipe(const Site& s, float x, float y, float top) {
    s.bar(s.P(x, y, .02f), s.P(x, y, top), .045f, .045f, 8, M_STEEL, PIPE);
    for (float up = .9f; up < top; up += 1.2f)
        s.bar(s.P(x, y, up), s.P(x, y, up + .04f), .055f, .055f, 8, M_STEEL, PIPE.scale(.8f));
}
// A long side: rubble, cornice, a narrow barred window near the altar end.
void flank(const Site& s, float x0, float x1, float y, float eave, const std::vector<Open>& holes, float slit) {
    Mesh& m = s.m;
    const bool right = y > 0;
    const Wall q =
        right ? Wall(s.at(x0, y), s.at(x1, y)) : Wall(s.at(x1, y), s.at(x0, y));  // u runs from left to right
    std::vector<Open> o = holes;
    for (auto& h : o) {
        if (!right) std::swap(h.u0, h.u1), h.u0 = q.L - h.u0, h.u1 = q.L - h.u1;
        h.z0 += s.z, h.z1 += s.z;
    }
    if (slit > 0) {
        const float u = right ? slit : q.L - slit;
        o.push_back({u - .17f, u + .17f, s.z + 2.15f, s.z + 3.45f, OK::Void, false, 0, 0});
    }
    pierce(m, q, s.z - .4f, s.z + eave - .35f, o, M_RUBBLE, WALL);
    Trim t;
    t.w = .22f;
    t.out = .02f;
    t.col = STONE;
    t.reveal = STONE;
    t.sill = false;
    t.depth = .4f;
    t.door = Color(112, 48, 38);
    for (auto& h : o) {
        dress(m, q, h, t);
        if (h.kind != OK::Void) continue;
        const float u = (h.u0 + h.u1) / 2;
        for (float z = h.z0 + .08f; z < h.z1; z += .15f)
            q.slab(m, h.u0, h.u1, z, z + .02f, -.12f, -.1f, M_PLAIN, IRON_);
        q.slab(m, u - .01f, u + .01f, h.z0, h.z1, -.12f, -.1f, M_PLAIN, IRON_);
    }
    q.slab(m, 0, q.L, s.z + eave - .37f, s.z + eave - .24f, 0, .05f, M_GRANITE, STONE);
    q.slab(m, 0, q.L, s.z + eave - .24f, s.z + eave - .12f, 0, .11f, M_GRANITE, STONE);
    q.slab(m, 0, q.L, s.z + eave - .12f, s.z + eave, 0, .18f, M_GRANITE, STONE.scale(.95f));
}
void door(const Site& s) {  // the main door: stone frame, cornice, and a pediment broken by two volutes
    Mesh& m = s.m;
    const Wall q(s.at(0, -3.1f), s.at(0, 3.1f));
    const float z = s.z, mid = 3.075f;
    q.slab(m, 2.21f, 2.44f, z, z + 2.51f, -.05f, .09f, M_GRANITE, WARM);
    q.slab(m, 3.71f, 3.94f, z, z + 2.51f, -.05f, .09f, M_GRANITE, WARM);
    q.slab(m, 2.44f, 3.71f, z + 2.28f, z + 2.51f, -.05f, .09f, M_GRANITE, WARM);
    for (float u : {2.41f, 3.71f}) q.slab(m, u, u + .03f, z, z + 2.28f, .08f, .115f, M_GRANITE, WARM.scale(1.04f));
    q.slab(m, 2.24f, 3.91f, z + 2.51f, z + 2.73f, 0, .065f, M_GRANITE, WARM.scale(1.03f));
    q.slab(m, 2.14f, 4.01f, z + 2.73f, z + 2.79f, 0, .13f, M_GRANITE, WARM);
    q.slab(m, 2.08f, 4.07f, z + 2.79f, z + 2.85f, 0, .19f, M_GRANITE, WARM);
    q.slab(m, 2.02f, 4.13f, z + 2.85f, z + 2.91f, 0, .25f, M_GRANITE, WARM.scale(.94f));
    static const vec2 S[] = {{-1.02f, 2.92f}, {-.88f, 2.93f}, {-.72f, 2.98f}, {-.57f, 3.08f},
                             {-.44f, 3.22f},  {-.33f, 3.38f}, {-.24f, 3.51f}, {-.14f, 3.57f}};
    for (float h : {-1.f, 1.f}) {
        for (int k = 0; k + 1 < 8; k++) {
            const vec2 a(mid + S[k].x * -h, z + S[k].y), b(mid + S[k + 1].x * -h, z + S[k + 1].y);
            if (h < 0) rake(m, q, a, b, .11f, 0, .24f, OLD_STONE);
            else rake(m, q, b, a, .11f, 0, .24f, OLD_STONE);
            // the stone field behind the curve
            const float foot = z + 2.9f;
            const vec2 l = a.x < b.x ? a : b, r = a.x < b.x ? b : a;
            m.quad(q.P(l.x, foot, .08f), q.P(r.x, foot, .08f), q.P(r.x, r.y, .08f), q.P(l.x, l.y, .08f), q.N(),
                   M_GRANITE, WARM, {l.x, foot}, {r.x, r.y});
        }
        const float u = mid + .13f * -h * -1.f * -1.f;  // the scroll at the upper end
        for (int g = 0; g < 3; g++) {
            const float r = .15f - .045f * float(g), o = .24f + .018f * float(g);
            disc(m, q, u, z + 3.49f, r, r, o, M_GRANITE, g & 1 ? OLD_STONE.scale(.72f) : WARM, 18);
        }
        for (int k = 0; k < 14; k++) {
            const float a = 2 * PI * float(k) / 14, b = 2 * PI * float(k + 1) / 14;
            m.quad(q.P(u + .15f * std::cos(a), z + 3.49f + .15f * std::sin(a), .24f),
                   q.P(u + .15f * std::cos(a), z + 3.49f + .15f * std::sin(a), 0),
                   q.P(u + .15f * std::cos(b), z + 3.49f + .15f * std::sin(b), 0),
                   q.P(u + .15f * std::cos(b), z + 3.49f + .15f * std::sin(b), .24f), M_GRANITE, WARM.scale(.95f));
        }
    }
    q.slab(m, mid - .1f, mid + .1f, z + 2.9f, z + 3.22f, 0, .13f, M_GRANITE, WARM);
}
// Walls between yard and street: rubble with a coping, seen from both sides.
void parapet(const World& w, Mesh& m, vec2 a, vec2 b, float z, float up) {
    const Wall q(a, b);
    const float lo =
        std::min({w.ter.at(q.at(0, .3f)), w.ter.at(q.at(q.L, .3f)), w.ter.at(q.at(q.L / 2, .3f)), z}) - .4f;
    q.slab(m, 0, q.L, lo, z + up - .1f, -.36f, 0, M_RUBBLE, WALL);
    const int n = std::max(1, int(q.L / 1.3f));
    for (int k = 0; k < n; k++)
        q.slab(m, q.L * float(k) / float(n) + .003f, q.L * float(k + 1) / float(n) - .003f, z + up - .1f, z + up, -.4f,
               .05f, M_GRANITE, STONE.scale(.94f + .02f * float((k * 5) % 6)));
}
void pillar(const Site& s, float up) {  // square post, waisted cap and a ball of granite
    squares(s, 0, 0,
            {{.24f, -.5f},
             {.24f, up},
             {.27f, up + .02f},
             {.27f, up + .12f},
             {.19f, up + .17f},
             {.14f, up + .28f},
             {.17f, up + .34f},
             {.17f, up + .37f}},
            STONE);
    ball(s, 0, 0, up + .59f, .235f, STONE.scale(.97f));
}

}  // namespace

void World::raiseYard() {
    const vec2 mid = centroid(YARD);
    if (!in(mid)) return;
    const float z = ter.at({41.5f, -6}) + .72f;
    ter.decks.push_back({YARD, mid, 22, z});
    for (int j = 0; j < Terrain::N; j++)
        for (int i = 0; i < Terrain::N; i++) {
            const vec2 p = ter.pos(i, j);
            if (length(p - mid) < 24 && inside(YARD, p)) ter.H(i, j) = std::min(ter.H(i, j), z - .18f);
        }
}

void meshChapel(const World& w, const Building&, Mesh& m) {
    const float z = w.floorAt({42, -13}) - .03f;
    const Site s(m, FRONT, HEADING, z, true);
    // ---- the yard
    {
        Poly p;
        p.outer = YARD;
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        const uint32_t f = uint32_t(m.v.size());
        for (vec2 a : v) m.vert(toWorld(a, z), {0, 1, 0}, M_GRANITE, a.x, a.y, Color(222, 212, 192, 190));
        for (uint32_t k : ix) m.i.push_back(f + k);
    }
    const size_t n = YARD.size();
    static const float RISE[] = {.48f, .48f, .5f, 0,   .46f, .22f, .22f,
                                 .22f, .5f,  .5f, .5f, .48f, 0};  // wall along each side
    for (size_t i = 0; i < n; i++)
        if (RISE[i] > 0) parapet(w, m, YARD[i], YARD[(i + 1) % n], z, RISE[i]);
    pillar(Site(m, YARD[0], HEADING + 27, z, true), .5f);
    pillar(Site(m, YARD[n - 1], HEADING + 27, z, true), .5f);
    // six steps that widen like a fan down to the street
    {
        const vec2 tl(30.38f, -9.72f), tr(30.55f, -11.45f), bl(28.0f, -9.45f), br(28.95f, -12.5f);
        const vec2 down = normalize((bl + br) * .5f - (tl + tr) * .5f);
        const float foot = std::max(w.ter.at((bl + br) * .5f), w.ter.at((bl + br) * .5f + down * .6f)),
                    rise = (z - foot) / 6;
        for (int k = 0; k < 6; k++) {
            const float t = float(k) / 5.6f, up = z - rise * float(k);
            const vec2 l = mix(tl, bl, t), r = mix(tr, br, t);
            Ring q = {tr, tl};
            const int K = 12;
            for (int i = 0; i <= K; i++) {
                const float x = float(i) / K;
                q.push_back(mix(l, r, x) + down * (std::sin(PI * x) * .32f * std::min(1.f, .4f + t)));
            }
            makeCCW(q);
            const Site c(m, {0, 0}, 90, 0, true);  // map axes: x east, y north
            c.solid(q, foot - .5f, up - .04f, M_GRANITE, STONE.scale(.95f), false);
            Ring e;
            const vec2 mid = centroid(q);
            for (vec2 p : q) e.push_back(p + normalize(p - mid) * .025f);
            c.solid(e, up - .045f, up, M_GRANITE, STONE, true, true);
        }
        for (int side = 0; side < 2; side++) {  // sloping kerbs, a handrail on either
            const vec2 a = side ? tr : tl, b = (side ? br : bl) + down * .25f,
                       out = perpL(normalize(b - a)) * (side ? 1.f : -1.f);
            const Wall q = side ? Wall(a + out * .02f, b + out * .02f) : Wall(b + out * .02f, a + out * .02f);
            const float za = z + .1f, zb = foot + .16f, z0 = side ? za : zb, z1 = side ? zb : za,
                        d = side ? -.24f : -.24f;
            (void)d;
            const float o0 = side ? -.0f : -.0f, o1 = .24f;
            m.quad(q.P(0, foot - .4f, o1), q.P(q.L, foot - .4f, o1), q.P(q.L, z1, o1), q.P(0, z0, o1), q.N(), M_GRANITE,
                   STONE, {0, 0}, {q.L, .6f});
            m.quad(q.P(q.L, foot - .4f, o0), q.P(0, foot - .4f, o0), q.P(0, z0, o0), q.P(q.L, z1, o0), -q.N(),
                   M_GRANITE, STONE, {0, 0}, {q.L, .6f});
            m.quad(q.P(0, z0, o1), q.P(q.L, z1, o1), q.P(q.L, z1, o0), q.P(0, z0, o0), {0, 1, 0}, M_GRANITE,
                   STONE.scale(1.03f), {0, 0}, {q.L, .24f});
            const float ue = side ? q.L : 0;
            m.quad(q.P(ue, foot - .4f, side ? o1 : o0), q.P(ue, foot - .4f, side ? o0 : o1),
                   q.P(ue, foot + .16f, side ? o0 : o1), q.P(ue, foot + .16f, side ? o1 : o0), M_GRANITE, STONE);
            const vec3 lift(0, .82f, 0), A = q.P(side ? .05f : q.L - .05f, za, .12f),
                                         B = q.P(side ? q.L - .15f : .15f, zb + .06f, .12f);
            const Color rail(150, 154, 156);
            m.tube(B - vec3(0, .1f, 0), B + lift, .02f, .02f, 8, M_STEEL, rail);
            m.tube(B + lift, A + lift, .02f, .02f, 8, M_STEEL, rail);
            m.tube(A + lift, A + lift - vec3(0, .3f, 0), .02f, .02f, 8, M_STEEL, rail);
        }
    }
    // the way beside the yard in the south-east: a low wall, a ball at its end, steps down to the square
    {
        const vec2 u = -s.f, v = -s.r;
        auto L = [&](float a, float b) { return FRONT + u * a + v * b; };
        const float zs = z - .04f;
        Poly p;
        p.outer = {L(9.6f, -9.3f), L(17.6f, -9.3f), L(17.6f, -7.6f), L(9.6f, -7.9f)};
        makeCCW(p.outer);
        const Site c(m, {0, 0}, 90, 0, true);
        c.solid(p.outer, zs - .8f, zs, M_GRANITE, Color(206, 196, 176), true);
        for (int k = 1; k < 4; k++) {
            Ring q = {L(9.6f - .33f * float(k), -9.3f), L(9.7f, -9.3f), L(9.7f, -7.9f),
                      L(9.6f - .33f * float(k), -7.9f)};
            makeCCW(q);
            c.solid(q, zs - 1.2f, zs - .15f * float(k), M_GRANITE, STONE.scale(.95f), true);
        }
        parapet(w, m, L(8.4f, -9.3f), L(17.6f, -9.3f), zs - .1f, .5f);
        pillar(Site(m, L(8.55f, -7.95f), HEADING, zs - .25f, true), .55f);
        parapet(w, m, L(10.4f, -7.35f), L(8.6f, -7.55f), zs, .48f);
    }
    // ---- the front
    const Wall q(s.at(0, -3.1f), s.at(0, 3.1f));
    const std::vector<Open> hole = {{2.44f, 3.71f, z, z + 2.28f, OK::Door, false, 0, 0}};
    pierce(m, q, z - .35f, z + 4.3f, hole, M_PLASTER, PLASTER);
    Trim t;
    t.sill = false;
    t.depth = .38f;
    t.reveal = STONE;
    t.door = Color(84, 48, 36);
    dress(m, q, hole[0], t);
    {
        const std::vector<vec2> g = {{.7f, 4.3f}, {5.5f, 4.3f}, {5.5f, 4.78f}, {3.1f, 5.95f}, {.7f, 4.78f}};
        const uint32_t k = m.vert(q.P(3.1f, z + 4.7f), q.N(), M_PLASTER, 3.1f, 4.7f, PLASTER);
        for (vec2 a : g) m.vert(q.P(a.x, z + a.y), q.N(), M_PLASTER, a.x, a.y, PLASTER);
        for (uint32_t i = 0; i < 5; i++) m.tri(k, k + 1 + i, k + 1 + (i + 1) % 5);
    }
    door(s);
    lobes(m, q, 1.56f, z + 1.17f, .37f, .24f);
    lobes(m, q, 4.64f, z + 1.17f, .37f, .24f);
    lobes(m, q, 3.1f, z + 4.6f, .47f, .35f);
    gable(s, 0, HALF, EAVE, .76f, .48f, true, .8f);
    // ---- nave and chancel
    flank(s, -.7f, -NAVE, HALF - .02f, EAVE, {}, 15.35f - .7f);
    flank(s, -.7f, -NAVE, -HALF + .02f, EAVE, {}, 15.35f - .7f);
    const Site e(m, FRONT, HEADING + 180, z, true);  // looks out of the altar end
    gable(e, NAVE, HALF, EAVE, .6f, .48f, false, .6f);
    {
        const Wall r(e.at(NAVE, -HALF), e.at(NAVE, HALF));  // what of the nave's end shows over the chancel
        const std::vector<vec2> g = {{0, 3.6f}, {6, 3.6f}, {6, 4.75f}, {3, 6.05f}, {0, 4.75f}};
        const uint32_t k = m.vert(r.P(3, z + 4.6f), r.N(), M_RUBBLE, 3, 4.6f, WALL);
        for (vec2 a : g) m.vert(r.P(a.x, z + a.y), r.N(), M_RUBBLE, a.x, a.y, WALL);
        for (uint32_t i = 0; i < 5; i++) m.tri(k, k + 1 + i, k + 1 + (i + 1) % 5);
        for (float y : {-1.f, 1.f}) {  // beside it
            const Wall o =
                y < 0 ? Wall(e.at(NAVE, -HALF), e.at(NAVE, -NARROW)) : Wall(e.at(NAVE, NARROW), e.at(NAVE, HALF));
            o.rect(m, 0, o.L, z - .3f, z + 3.7f, 0, M_RUBBLE, WALL);
        }
    }
    const std::vector<Open> side = {{.98f, 2.02f, 0, 2.55f, OK::Door, false, 0, 0},
                                    {3.44f, 3.76f, 2.05f, 2.68f, OK::Void, false, 0, 0}};
    flank(s, -NAVE, -LENGTH, NARROW, LOW_EAVE, side, 0);
    flank(s, -NAVE, -LENGTH, -NARROW, LOW_EAVE, {}, 0);
    gable(e, LENGTH, NARROW, LOW_EAVE, .5f, .5f, false, .5f);
    {
        const Wall r(e.at(LENGTH, -NARROW), e.at(LENGTH, NARROW));
        r.rect(m, 0, r.L, z - .35f, z + 3.9f, 0, M_RUBBLE, WALL);
        const std::vector<vec2> g = {{0, 3.9f}, {4.5f, 3.9f}, {4.5f, 4.2f}, {2.25f, 5.35f}, {0, 4.2f}};
        const uint32_t k = m.vert(r.P(2.25f, z + 4.3f), r.N(), M_RUBBLE, 2.25f, 4.3f, WALL);
        for (vec2 a : g) m.vert(r.P(a.x, z + a.y), r.N(), M_RUBBLE, a.x, a.y, WALL);
        for (uint32_t i = 0; i < 5; i++) m.tri(k, k + 1 + i, k + 1 + (i + 1) % 5);
    }
    const Color tile(190, 104, 72);
    gableRoof(m, s.at(-NAVE / 2, 0), s.f, NAVE / 2 - .25f, HALF, 0, .3f, z + EAVE + .06f, .45f, tile, STONE, WALL,
              M_RUBBLE);
    gableRoof(m, s.at(-(NAVE + LENGTH) / 2, 0), s.f, (LENGTH - NAVE) / 2 - .1f, NARROW, 0, .3f, z + LOW_EAVE + .06f,
              .45f, tile, STONE, WALL, M_RUBBLE);
    for (float y : {-1.f, 1.f}) {
        pipe(s, -7.4f, y * (HALF + .06f), EAVE - .3f);
        pipe(s, -NAVE + .65f, y * (HALF + .06f), EAVE - .3f);
        pipe(s, -NAVE - 4.22f, y * (NARROW + .07f), LOW_EAVE - .3f);
    }
}

// ---------------------------------------------------------------- Capela do Senhor do Ribeiro
// u counts metres along the front from its left corner, v into the depth of the chapel, h from the street before it.
void meshWayside(const World& w, const Building&, Mesh& m) {
    const vec2 corner(-80.9f, 283.4f);
    const float z = std::min(w.ter.at(corner), w.ter.at({-78.4f, 279.2f})) + .02f;
    const Site s(m, corner, 239, z, true);
    const Color ash(196, 184, 162), dark(168, 156, 136), wood(74, 46, 36), clay(170, 100, 74), rust(104, 44, 36),
        iron(40, 40, 42);
    auto P = [&](float u, float v, float h) { return s.P(-v, u, h); };
    auto block = [&](float u0, float u1, float v0, float v1, float h0, float h1, Mat mt, Color c, bool under = false) {
        s.box(-(v0 + v1) / 2, (u0 + u1) / 2, (v1 - v0) / 2, (u1 - u0) / 2, h0, h1, mt, c, true, under);
    };
    // ---- the porch: parapet, floor, steps, columns, beam
    for (auto& r : {std::array<float, 4>{.05f, 2.06f, .27f, .66f},
                    {2.94f, 4.5f, .27f, .66f},
                    {.05f, .44f, .66f, 4},
                    {4.1f, 4.5f, .66f, 4}}) {
        block(r[0], r[1], r[2], r[3], -.4f, 1.29f, M_ASHLAR, ash);
        block(r[0] - .03f, r[1] + .03f, r[2] - .03f, r[3], 1.29f, 1.36f, M_GRANITE, dark);
    }
    block(.44f, 4.1f, .66f, 4, -.4f, .87f, M_GRANITE, dark);
    for (int k = 0; k < 4; k++)
        block(2.06f, 2.94f, .66f - .29f * float(4 - k), .7f, -.4f, .87f - .2f * float(4 - k) + .02f, M_GRANITE,
              dark.scale(1.04f));
    for (float u : {2.13f, 2.87f}) s.bar(P(u, .46f, .1f), P(u, .46f, 1.66f), .018f, .018f, 6, M_STEEL, iron);
    for (float u = 2.13f; u < 2.9f; u += .105f)
        s.bar(P(u, .46f, .5f), P(u, .46f, 1.6f), .009f, .006f, 5, M_STEEL, iron);
    block(2.13f, 2.87f, .45f, .47f, .12f, .56f, M_STEEL, rust, true);
    s.bar(P(2.13f, .46f, 1.42f), P(2.87f, .46f, 1.42f), .012f, .012f, 5, M_STEEL, iron);
    auto rail = [&](vec2 a, vec2 b) {  // bars on the parapet
        const float L = length(b - a);
        for (float up : {1.42f, 1.68f}) s.bar(P(a.x, a.y, up), P(b.x, b.y, up), .01f, .01f, 5, M_STEEL, iron);
        for (float t = .06f; t < L; t += .12f) {
            const vec2 p = mix(a, b, t / L);
            s.bar(P(p.x, p.y, 1.36f), P(p.x, p.y, 1.78f), .008f, .005f, 5, M_STEEL, iron);
        }
    };
    rail({.36f, .46f}, {1.4f, .46f});
    rail({1.64f, .46f}, {2.02f, .46f});
    rail({3.12f, .46f}, {4.16f, .46f});
    rail({4.3f, .58f}, {4.3f, 2.18f});
    rail({4.3f, 2.42f}, {4.3f, 3.95f});
    for (vec2 c : {vec2(.24f, .46f), vec2(1.52f, .46f), vec2(3.01f, .46f), vec2(4.29f, .46f), vec2(4.29f, 2.3f),
                   vec2(.24f, 2.3f)}) {
        s.turned(
            -c.y, c.x,
            {{.15f, 1.36f}, {.15f, 1.42f}, {.112f, 1.47f}, {.118f, 1.6f}, {.108f, 2.6f}, {.13f, 2.64f}, {.13f, 2.68f}},
            18, M_GRANITE, ash.scale(.97f));
        block(c.x - .16f, c.x + .16f, c.y - .16f, c.y + .16f, 2.68f, 2.84f, M_GRANITE, ash, true);
    }
    block(.06f, 4.47f, .34f, .58f, 2.84f, 3.0f, M_WOOD, wood, true);
    block(.12f, .36f, .58f, 4, 2.84f, 3.0f, M_WOOD, wood, true);
    block(4.17f, 4.41f, .58f, 4, 2.84f, 3.0f, M_WOOD, wood, true);
    // ---- nave and annexe
    const std::vector<vec2> body = {{-.05f, 4}, {4.7f, 4}, {4.7f, 10.1f}, {-.05f, 10.1f}},
                            side = {{4.65f, 4.4f}, {5.45f, 3.35f}, {7.93f, 6.2f}, {4.65f, 10.05f}};
    auto ring = [&](const std::vector<vec2>& q) {
        Ring r;
        for (vec2 p : q) r.push_back(s.at(-p.y, p.x));
        makeCCW(r);
        return r;
    };
    auto wall = [&](vec2 a, vec2 b, float top, std::vector<Open> holes, Color c) {
        const Wall q(s.at(-a.y, a.x), s.at(-b.y, b.x));
        for (auto& o : holes) o.z0 += z, o.z1 += z;
        pierce(m, q, z - .4f, z + top, holes, M_ASHLAR, c);
        Trim t;
        t.w = .16f;
        t.out = .025f;
        t.col = ash.scale(1.05f);
        t.reveal = ash;
        t.sill = false;
        t.depth = .28f;
        t.door = Color(66, 40, 34);
        for (auto& o : holes) {
            dress(m, q, o, t);
            if (o.kind != OK::Void) continue;
            for (float u = o.u0 + .08f; u < o.u1; u += .125f)
                q.slab(m, u, u + .018f, o.z0, o.z1, -.08f, -.06f, M_STEEL, iron);
            for (float h : {.3f, .7f})
                q.slab(m, o.u0, o.u1, lerp(o.z0, o.z1, h), lerp(o.z0, o.z1, h) + .02f, -.085f, -.065f, M_STEEL, iron);
        }
    };
    wall({-.05f, 4}, {4.7f, 4}, 3.1f,
         {{.87f, 1.49f, 1.62f, 2.37f, OK::Void, false, 0, 0}, {2.18f, 3.23f, .87f, 2.42f, OK::Door, false, 0, 0}}, ash);
    wall({4.7f, 4}, {4.7f, 10.1f}, 2.8f, {}, dark);
    wall({4.7f, 10.1f}, {-.05f, 10.1f}, 2.8f, {}, dark);
    wall({-.05f, 10.1f}, {-.05f, 4}, 2.8f, {}, dark);
    wall({4.65f, 4.4f}, {5.45f, 3.35f}, 2.55f, {}, ash);
    wall({5.45f, 3.35f}, {7.93f, 6.2f}, 2.55f,
         {{.5f, 1.32f, .1f, 1.95f, OK::Door, false, 0, 0}, {2.6f, 3.2f, 1.19f, 1.93f, OK::Void, false, 0, 0}}, ash);
    wall({7.93f, 6.2f}, {4.65f, 10.05f}, 2.55f, {}, dark);
    hipRoof(m, ring({{.05f, .4f}, {4.7f, .4f}, {4.7f, 10.1f}, {.05f, 10.1f}}), .36f, z + 3.1f, .5f, 9, clay, wood);
    hipRoof(m, ring(side), .24f, z + 2.62f, .42f, 9, clay, wood);
    auto tiles = [&](vec2 a, vec2 b, float h) {  // the round tiles along an eave
        const Wall q(s.at(-a.y, a.x), s.at(-b.y, b.x));
        eaveTiles(m, q.P(0, z + h), q.P(q.L, z + h), q.N(), clay, .235f);
    };
    tiles({-.31f, .04f}, {5.06f, .04f}, 3.04f);
    tiles({5.06f, .04f}, {5.06f, 4}, 3.04f);
    tiles({-.31f, 4.9f}, {-.31f, .04f}, 3.04f);
    tiles({5.42f, 3.0f}, {8.26f, 6.2f}, 2.62f);
    (void)body;
    // ---- cross and niche above the front wall
    block(2.18f, 2.48f, 3.86f, 4.14f, 3.7f, 4.36f, M_GRANITE, ash);
    block(2.28f, 2.38f, 3.95f, 4.05f, 4.36f, 4.98f, M_GRANITE, dark);
    block(2.13f, 2.53f, 3.955f, 4.045f, 4.68f, 4.78f, M_GRANITE, dark, true);
    for (float u : {3.62f, 4.28f}) block(u, u + .2f, 3.84f, 4.16f, 3.1f, 4.16f, M_GRANITE, ash);
    for (int k = 0; k < 10; k++) {  // a curved cap
        const float a = PI * float(k) / 10, b = PI * float(k + 1) / 10;
        auto arc = [&](float t, float rx, float ry) { return vec2(4.05f - rx * std::cos(t), 4.1f + ry * std::sin(t)); };
        const vec2 i0 = arc(a, .24f, .2f), i1 = arc(b, .24f, .2f), o0 = arc(a, .56f, .4f), o1 = arc(b, .56f, .4f);
        for (float v : {3.8f, 4.2f}) {
            const vec3 n = s.D(v < 4 ? 1.f : -1.f, 0);
            m.quad(P(i0.x, v, i0.y), P(i1.x, v, i1.y), P(o1.x, v, o1.y), P(o0.x, v, o0.y), n, M_GRANITE, ash,
                   {i0.x, i0.y}, {o1.x, o1.y});
        }
        m.quad(P(o0.x, 3.8f, o0.y), P(o1.x, 3.8f, o1.y), P(o1.x, 4.2f, o1.y), P(o0.x, 4.2f, o0.y), M_GRANITE, dark);
        m.quad(P(i1.x, 3.8f, i1.y), P(i0.x, 3.8f, i0.y), P(i0.x, 4.2f, i0.y), P(i1.x, 4.2f, i1.y), M_GRANITE, dark);
    }
    // ---- the bell gable: one wall with an arched opening for the bell and a door at its foot
    const float v0 = 5, v1 = 5.46f, mid = -1.47f;
    Poly g;
    g.outer = {{-3.27f, -.4f}, {.06f, -.4f}, {.06f, 5}, {mid, 6.33f}, {-3, 5}, {-3, 3.2f}, {-3.27f, 3.2f}};
    Ring arch = {{mid - .33f, 3.7f}, {mid + .33f, 3.7f}};
    for (int k = 0; k <= 12; k++)
        arch.push_back({mid + .33f * std::cos(PI * float(k) / 12), 4.9f + .33f * std::sin(PI * float(k) / 12)});
    const Ring gate = {{-1.88f, .1f}, {-.78f, .1f}, {-.78f, 2.51f}, {-1.88f, 2.51f}};
    g.holes = {Ring(arch.rbegin(), arch.rend()), Ring(gate.rbegin(), gate.rend())};
    Ring gv;
    std::vector<uint32_t> gi;
    triangulate(g, gv, gi);
    for (int back = 0; back < 2; back++) {
        const uint32_t k = uint32_t(m.v.size());
        for (vec2 p : gv) m.vert(P(p.x, back ? v1 : v0, p.y), s.D(back ? -1.f : 1.f, 0), M_ASHLAR, p.x, p.y, ash);
        for (size_t t = 0; t + 2 < gi.size(); t += 3)
            m.tri(k + gi[t], k + gi[t + (back ? 2 : 1)], k + gi[t + (back ? 1 : 2)]);
    }
    auto edge = [&](const Ring& q, bool hole, Color c) {
        for (size_t i = 0; i < q.size(); i++) {
            const vec2 a = q[i], b = q[(i + 1) % q.size()];
            const vec3 n = cross(P(b.x, v0, b.y) - P(a.x, v0, a.y), P(a.x, v1, a.y) - P(a.x, v0, a.y));
            if (length(n) < 1e-6f) continue;
            const vec2 c0 = centroid(q), h = (a + b) * .5f - c0;
            const vec3 out = s.D(0, h.x, h.y);
            const vec3 N = normalize(dot(n, out) * (hole ? -1.f : 1.f) < 0 ? -n : n);
            m.quad(P(a.x, v0, a.y), P(b.x, v0, b.y), P(b.x, v1, b.y), P(a.x, v1, a.y), N, M_GRANITE, c, {0, 0},
                   {length(b - a), v1 - v0});
        }
    };
    edge(g.outer, false, dark);
    edge(arch, true, ash);
    edge(gate, true, ash);
    block(-1.88f, -.78f, 5.2f, 5.26f, .1f, 2.51f, M_WOOD, rust);
    for (float u = -1.88f; u < -.8f; u += .157f)
        block(u, u + .012f, 5.188f, 5.2f, .1f, 2.51f, M_PLAIN, rust.scale(.4f));
    for (float sg : {-1.f, 1.f}) {  // tiles on the slopes
        const vec2 a(mid + sg * 1.74f, 6.36f - 1.74f * .872f), b(mid, 6.36f);
        const vec3 up(0, .075f, 0);
        const vec3 A = P(a.x, v0 - .12f, a.y), B = P(b.x, v0 - .12f, b.y), C = P(b.x, v1 + .12f, b.y),
                   D = P(a.x, v1 + .12f, a.y);
        vec3 n = normalize(cross(B - A, D - A));
        if (n.y < 0) n = -n;
        m.quad(A + up, B + up, C + up, D + up, n, M_TILE, clay, {0, 0}, {2, .7f});
        m.quad(A, B, B + up, A + up, s.D(1, 0), M_PLASTER, clay.scale(.8f), {0, 0}, {2, .08f});
        m.quad(D, C, C + up, D + up, s.D(-1, 0), M_PLASTER, clay.scale(.8f), {0, 0}, {2, .08f});
        m.quad(A, B, C, D, -n, M_PLASTER, clay.scale(.7f), {0, 0}, {2, .7f});
        m.quad(D, A, A + up, D + up, s.D(0, sg), M_PLASTER, clay.scale(.8f), {0, 0}, {.7f, .08f});
    }
    const float vm = (v0 + v1) / 2;
    const Color bronze(96, 82, 58);
    s.turned(-vm, mid,
             {{.25f, 4.04f},
              {.255f, 4.07f},
              {.215f, 4.16f},
              {.175f, 4.3f},
              {.158f, 4.46f},
              {.13f, 4.52f},
              {.04f, 4.55f},
              {0, 4.56f}},
             22, M_STEEL, bronze);
    s.bar(P(mid, vm, 4.05f), P(mid, vm, 3.98f), .035f, .045f, 8, M_STEEL, iron, true);
    block(mid - .24f, mid + .24f, vm - .06f, vm + .06f, 4.6f, 4.72f, M_WOOD, wood, true);
    block(mid - .1f, mid + .1f, vm - .05f, vm + .05f, 4.72f, 4.98f, M_WOOD, wood, true);
    s.bar(P(mid - .34f, vm, 4.65f), P(mid + .34f, vm, 4.65f), .022f, .022f, 8, M_STEEL, iron);
    // wrought iron cross on the top
    s.bar(P(mid, vm, 6.3f), P(mid, vm, 7.1f), .014f, .014f, 6, M_STEEL, iron, true);
    s.bar(P(mid - .22f, vm, 6.82f), P(mid + .22f, vm, 6.82f), .013f, .013f, 6, M_STEEL, iron, true);
    for (int k = 0; k < 4; k++) {
        const float a = PI / 4 + PI / 2 * float(k);
        s.bar(P(mid, vm, 6.82f), P(mid + .12f * std::cos(a), vm, 6.82f + .12f * std::sin(a)), .007f, .004f, 5, M_STEEL,
              iron);
    }
}

}  // namespace vv
