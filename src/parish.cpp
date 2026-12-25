// The parish church of Vila Verde and the terrace it stands on. Outline and position: OpenStreetMap and the aerial
// photo of 2025; heights, openings and walls were measured by eye on street-level pictures of 2024 and 2026.
#include "facade.h"

namespace vv {

// ---------------------------------------------------------------- the terrace
// Its walls follow the avenue: a counts metres from the church front towards the avenue, v along it to the north.
static const vec2 PORCH(-1.66f, -148.26f), ALONG = normalize(vec2(.2311f, .9729f)), OUT = perpL(ALONG);
static vec2 at(float a, float v) { return PORCH + OUT * a + ALONG * v; }
static float across(vec2 p) { return dot(p - PORCH, OUT); }
static const float WALL = 7.4f;  // the front wall stands here
static const vec2 STAIR[4] = {
    {.1f, -123.3f}, {3.9f, -125}, {8.2f, -121.6f}, {1.9f, -119.2f}};  // northern stairs: top edge, foot
static const Ring NORTH = {{3.9f, -125}, {23, -130.6f}, {40.6f, -135.6f}, {52.5f, -141.5f}};  // wall above the car park
static const Ring SOUTH = {{33.6f, -177.5f}, {22, -180.4f}, {-8, -173.3f}, {-9, -170}};  // wall above the empty plot
static const Ring LOW_N = {{1.5f, -119.6f},  {-.5f, -118.6f},   {-3, -118.3f},  {-6, -119.2f},
                           {-8.6f, -121.8f}, {-10.4f, -126.5f}, {-12.2f, -135}, {-12.8f, -138.5f}};
static const Ring LOW_S = {{-15.7f, -151.85f}, {-18.2f, -160}, {-20.6f, -168},    {-22, -175},       {-22, -180.2f},
                           {-20.4f, -182.3f},  {-18, -182.2f}, {-16.4f, -180.5f}, {-15.2f, -174.5f}, {-14.6f, -170.9f}};

static float along(const Ring& r, vec2 p) {  // distance to an open line
    float d = 1e9f;
    for (size_t i = 0; i + 1 < r.size(); i++) d = std::min(d, distToSegment(p, r[i], r[i + 1]));
    return d;
}
Ring churchForecourt() {
    return {at(WALL - .2f, 24.9f), STAIR[0],      STAIR[1],      {4.9f, -128.2f},   {.8f, -144},
            {-1.6f, -154.5f},      {-6.5f, -169}, {-8.9f, -170}, {-14.6f, -170.9f}, at(WALL - .2f, -20.3f)};
}
Ring churchRamp() {
    return {{-14.6f, -170.9f}, {-15.2f, -174.5f}, {-16.4f, -180.5f}, {-18, -182.2f}, {-20.4f, -182.3f}, {-23.8f, -182},
            {-24.3f, -187.4f}, {-19.6f, -187.6f}, {-12.6f, -185.4f}, {-9.9f, -174},  {-8.9f, -170}};
}

std::vector<Ring> churchLawns() {
    Ring a = LOW_N, b = LOW_S;
    for (vec2 p : {at(12.9f, 7.3f), at(9.7f, 5.4f), at(9.7f, 9.6f), at(WALL, 9.6f), at(WALL, 24.9f), STAIR[0]})
        a.push_back(p);
    for (vec2 p : {at(WALL, -20.3f), at(WALL, -7.8f), at(9.7f, -7.8f), at(9.7f, -3.6f), at(12.9f, -6.6f)})
        b.push_back(p);
    makeCCW(a);
    makeCCW(b);
    return {a, b};
}

void World::raiseTerrace() {
    const float street = ter.at(at(16.5f, 0));
    terrace = street + 2.75f;
    Ring r = {at(WALL - .2f, 24.9f), STAIR[0]};
    for (vec2 p : NORTH) r.push_back(p);
    for (vec2 p : {vec2(51.3f, -144.7f), vec2(45.5f, -169)}) r.push_back(p);
    for (vec2 p : SOUTH) r.push_back(p);
    r.push_back({-14.6f, -170.9f});
    r.push_back(at(WALL - .2f, -20.3f));
    makeCCW(r);
    const vec2 mid(18, -150);
    ter.decks.push_back({r, mid, 48, terrace});
    for (int j = 0; j < Terrain::N; j++)
        for (int i = 0; i < Terrain::N; i++) {
            const vec2 p = ter.pos(i, j);
            if (length(p - mid) > 60 || !inside(r, p)) continue;
            // below the paving near the walls the ground stays as low as in front of them
            float& h = ter.H(i, j);
            const float d = std::min({along(NORTH, p), along(SOUTH, p), std::max(0.f, WALL + 6 - across(p))});
            h = d < 7.2f || across(p) > -6 ? std::min(h, terrace - .4f) : terrace - .06f;
        }
}

// Four corners with their own heights, texture in metres along the wall.
static void panel(Mesh& m, const Wall& q, float a, float b, float za, float zb, float ya, float yb, float out,
                  bool back, Mat mt, Color c) {
    const vec3 N = back ? -q.N() : q.N();
    const uint32_t k = m.vert(q.P(a, za, out), N, mt, a, za, c);
    m.vert(q.P(b, zb, out), N, mt, b, zb, c);
    m.vert(q.P(b, yb, out), N, mt, b, yb, c);
    m.vert(q.P(a, ya, out), N, mt, a, ya, c);
    if (back) {
        m.tri(k, k + 2, k + 1);
        m.tri(k, k + 3, k + 2);
    } else {
        m.tri(k, k + 1, k + 2);
        m.tri(k, k + 2, k + 3);
    }
}
static const Color RUBBLE(250, 238, 216), OLD(206, 196, 178), STEP(232, 220, 198);
// Wall of rubble granite with a coping; top and foot give the heights at a place, its face is on the right of the line.
template <class T, class F>
static void rubbleWall(Mesh& m, const Ring& line, T top, F foot, Color c = RUBBLE, float thick = .45f) {
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const Wall q(line[i], line[i + 1]);
        const int n = std::max(1, int(std::ceil(q.L / 2.5f)));
        for (int k = 0; k < n; k++) {
            const float a = q.L * float(k) / float(n), b = q.L * float(k + 1) / float(n), cap = .14f;
            const float ha = top(q.at(a)), hb = top(q.at(b)), fa = foot(q.at(a, .3f)) - .4f,
                        fb = foot(q.at(b, .3f)) - .4f;
            panel(m, q, a, b, fa, fb, ha - cap, hb - cap, 0, false, M_RUBBLE, c);
            panel(m, q, a, b, fa, fb, ha - cap, hb - cap, -thick, true, M_RUBBLE, c);
            const float o = .07f, e0 = k ? 0 : -.05f, e1 = k + 1 < n ? 0 : .05f, A = a + e0, B = b + e1;
            panel(m, q, A, B, ha - cap, hb - cap, ha, hb, o, false, M_GRANITE, GRANITE);
            panel(m, q, A, B, ha - cap, hb - cap, ha, hb, -thick - o, true, M_GRANITE, GRANITE);
            m.quad(q.P(A, ha, o), q.P(B, hb, o), q.P(B, hb, -thick - o), q.P(A, ha, -thick - o),
                   normalize(vec3(0, 1, 0) - q.D() * ((hb - ha) / (b - a))), M_GRANITE, GRANITE, {A, 0},
                   {B, thick + 2 * o});
        }
        for (int e = 0; e < 2; e++) {  // closed ends
            const float u = e ? q.L : 0, h = top(q.at(u)), f = foot(q.at(u, .3f)) - .4f;
            const Wall s = e ? Wall(q.at(u, 0), q.at(u, -thick)) : Wall(q.at(u, -thick), q.at(u, 0));
            s.rect(m, 0, s.L, f, h, .01f, M_RUBBLE, c);
        }
    }
}
// Stairs between two edges: t0-t1 on top (height z1), b0-b1 at the foot (z0).
static void flight(Mesh& m, vec2 t0, vec2 t1, vec2 b0, vec2 b1, float z1, float z0, int risers) {
    const vec2 down = normalize((b0 + b1) * .5f - (t0 + t1) * .5f);
    const float rise = (z1 - z0) / float(risers);
    for (int k = 0; k < risers; k++) {
        const float a = float(k) / float(risers - 1), b = float(k + 1) / float(risers - 1), z = z1 - rise * float(k);
        const vec2 p = mix(t0, b0, a), q = mix(t1, b1, a);
        Wall r(p, q);
        if (dot(r.n, down) < 0) r = Wall(q, p);
        r.rect(m, 0, r.L, z - rise - .03f, z, 0, M_GRANITE, STEP);
        r.slab(m, 0, r.L, z - .05f, z + .004f, -.3f, .03f, M_GRANITE, STEP);
        if (k + 1 == risers) break;
        Ring s = {p, q, mix(t1, b1, b), mix(t0, b0, b)};
        makeCCW(s);
        const float y = z - rise;
        m.quad(toWorld(s[0], y), toWorld(s[1], y), toWorld(s[2], y), toWorld(s[3], y), {0, 1, 0}, M_GRANITE, STEP,
               {0, 0}, {r.L, .4f});
    }
}
// Ground of any height function, cut into cells so that it can bend.
template <class Z>
static void sheet(Mesh& m, const Ring& r, float cell, Mat mt, Color c, Z z) {
    vec2 lo, hi;
    bounds(r, lo, hi);
    for (float x = lo.x; x < hi.x; x += cell)
        for (float y = lo.y; y < hi.y; y += cell)
            for (auto& p : toPolys(clipRect({toPath(r)}, {x, y}, {x + cell, y + cell}))) {
                Ring v;
                std::vector<uint32_t> ix;
                triangulate(p, v, ix);
                const uint32_t f = uint32_t(m.v.size());
                for (vec2 q : v) {
                    const float h = z(q), e = .3f;
                    m.vert(toWorld(q, h), normalize(vec3(h - z(q + vec2(e, 0)), e, z(q + vec2(0, e)) - h)), mt, q.x,
                           q.y, c);
                }
                for (uint32_t i : ix) m.i.push_back(f + i);
            }
}
static void globeLamp(Mesh& m, vec2 p, float z) {  // dark iron, two white globes on scrolls
    const Color iron(34, 44, 42);
    m.tube(toWorld(p, z), toWorld(p, z + .5f), .13f, .1f, 10, M_PLAIN, iron);
    m.tube(toWorld(p, z + .5f), toWorld(p, z + 3.4f), .055f, .045f, 8, M_PLAIN, iron);
    m.tube(toWorld(p, z + .48f), toWorld(p, z + .56f), .15f, .15f, 10, M_PLAIN, iron, true);
    for (int s = -1; s <= 1; s += 2) {
        const vec2 e = p + ALONG * (.42f * float(s));
        m.tube(toWorld(p, z + 2.9f), toWorld(mix(p, e, .6f), z + 2.8f), .025f, .025f, 6, M_PLAIN, iron);
        m.tube(toWorld(mix(p, e, .6f), z + 2.8f), toWorld(e, z + 3.2f), .025f, .03f, 6, M_PLAIN, iron);
        m.tube(toWorld(e, z + 3.18f), toWorld(e, z + 3.28f), .1f, .12f, 10, M_PLAIN, iron, true);
        for (int k = 0; k < 6; k++) {  // globe
            const float a = PI * float(k) / 6, b = PI * float(k + 1) / 6, R = .23f;
            m.tube(toWorld(e, z + 3.5f - R * std::cos(a)), toWorld(e, z + 3.5f - R * std::cos(b)),
                   R * std::sin(a) + .001f, R * std::sin(b) + .001f, 14, M_LAMP, Color(255, 252, 244));
        }
    }
}
static void lantern(Mesh& m, vec2 p, float z) {  // green iron post with four glazed lanterns
    const Color iron(28, 58, 46);
    m.tube(toWorld(p, z), toWorld(p, z + .7f), .17f, .1f, 10, M_PLAIN, iron);
    m.tube(toWorld(p, z + .7f), toWorld(p, z + 3.1f), .06f, .05f, 8, M_PLAIN, iron);
    auto lamp = [&](vec2 c, float h) {
        m.box(c, ALONG, .11f, .11f, h, h + .3f, M_LAMP, Color(255, 246, 222), true, true);
        for (int i = 0; i < 4; i++) {
            const vec2 e = c + ALONG * (i & 1 ? .115f : -.115f) + OUT * (i & 2 ? .115f : -.115f);
            m.tube(toWorld(e, h - .02f), toWorld(e, h + .32f), .012f, .012f, 4, M_PLAIN, iron);
        }
        pyramid(m, c, ALONG, .17f, h + .3f, .18f, M_PLAIN, iron);
        m.box(c, ALONG, .13f, .13f, h - .05f, h, M_PLAIN, iron, true, true);
    };
    lamp(p, z + 3.15f);
    for (vec2 d : {ALONG, -ALONG, OUT, -OUT}) {
        m.tube(toWorld(p, z + 2.6f), toWorld(p + d * .42f, z + 2.72f), .02f, .02f, 5, M_PLAIN, iron);
        lamp(p + d * .42f, z + 2.75f);
    }
}
static void saint(Mesh& m, vec2 p, float z) {  // on a granite column at the corner of the terrace
    m.box(p, ALONG, .55f, .55f, z - .2f, z + .3f, M_GRANITE, GRANITE);
    m.tube(toWorld(p, z + .3f), toWorld(p, z + 2.1f), .31f, .28f, 16, M_GRANITE, GRANITE);
    m.box(p, ALONG, .38f, .38f, z + 2.1f, z + 2.28f, M_GRANITE, GRANITE);
    const Color stone(226, 222, 212);
    const vec2 f = OUT;  // looks at the avenue
    auto blob = [&](vec2 c, float h, float rx, float ry, int n = 6) {
        for (int k = 0; k < n; k++) {
            const float a = PI * float(k) / float(n), b = PI * float(k + 1) / float(n);
            m.tube(toWorld(c, h - ry * std::cos(a)), toWorld(c, h - ry * std::cos(b)), rx * std::sin(a) + .002f,
                   rx * std::sin(b) + .002f, 10, M_PLAIN, stone);
        }
    };
    m.tube(toWorld(p, z + 2.28f), toWorld(p, z + 2.9f), .25f, .2f, 12, M_PLAIN, stone);
    m.tube(toWorld(p, z + 2.9f), toWorld(p, z + 3.42f), .2f, .23f, 12, M_PLAIN, stone);
    m.tube(toWorld(p, z + 3.42f), toWorld(p, z + 3.62f), .23f, .08f, 12, M_PLAIN, stone);
    blob(p + f * .02f, z + 3.74f, .115f, .15f);
    for (int s = -1; s <= 1; s += 2)
        m.tube(toWorld(p + ALONG * (.2f * float(s)), z + 3.42f), toWorld(p + f * .2f, z + 3.16f), .06f, .045f, 8,
               M_PLAIN, stone);
}

// Height of the lawns on the bank below the terrace.
float churchLawn(const World& w, vec2 p) {
    const float a = across(p), v = dot(p - PORCH, ALONG), kerb = w.ter.at(at(16.5f, clampv(v, -36.f, 23.f))) + .13f;
    const float low = kerb + (v < 0 ? .72f + .3f * smoothst(-12, -28, v) : .5f);
    const float d = std::min(along(LOW_N, p), along(LOW_S, p));
    const float t = clampv(d / std::max(.4f, d + std::max(0.f, a - WALL)), 0.f, 1.f);
    return lerp(low, std::max(low, w.terrace - 1.3f), v < -20 ? t * smoothst(-32, -20, v) : t);
}

void meshTerrace(const World& w, Mesh& m) {
    Rng g(77);
    const float top = w.terrace, street = w.ter.at(at(16.5f, 0));
    auto ground = [&](vec2 p) { return w.ter.at(p); };
    auto kerb = [&](vec2 p) { return w.ter.at(at(16.5f, clampv(dot(p - PORCH, ALONG), -36.f, 23.f))) + .13f; };
    const Color iron(38, 44, 42);
    auto flat = [&](float h) { return [=](vec2) { return h; }; };
    auto slope = [](vec2 a, vec2 b, float za, float zb) {
        return [=](vec2 p) { return lerp(za, zb, clampv(dot(p - a, b - a) / dot(b - a, b - a), 0.f, 1.f)); };
    };
    // ---- north and south: high walls, a light rail between granite posts, a planted strip behind them
    {
        Ring n(NORTH.rbegin(), NORTH.rend());
        rubbleWall(m, n, flat(top + .16f), ground);
        for (size_t i = 0; i + 1 < n.size(); i++) {
            const Wall q(n[i], n[i + 1]);
            const int k = std::max(1, int(std::lround(q.L / 4.4f)));
            for (int j = 0; j <= k; j++) {
                const float u = q.L * float(j) / float(k);
                m.box(q.at(u, -.22f), q.d, .13f, .13f, top + .14f, top + 1.02f, M_GRANITE, GRANITE);
                m.box(q.at(u, -.22f), q.d, .16f, .16f, top + 1.02f, top + 1.1f, M_GRANITE, GRANITE);
            }
            for (float h : {.52f, .92f})
                m.tube(q.P(0, top + h, -.22f), q.P(q.L, top + h, -.22f), .024f, .024f, 6, M_PLAIN,
                       Color(120, 126, 124));
            m.quad(q.P(0, top + .02f, -.4f), q.P(q.L, top + .02f, -.4f), q.P(q.L, top + .02f, -4.6f),
                   q.P(0, top + .02f, -4.6f), {0, 1, 0}, M_GRASS, Color(156, 160, 112), {0, 0}, {q.L, 4.2f});
            for (float u = q.L - 3.5f; u > 2; u -= 6.8f)
                bush(m, g, q.P(u, top, -2.4f), .8f, 1.15f, g.f() < .5f ? 1 : 15, 300, .26f);
        }
        rubbleWall(m, SOUTH, flat(top + .2f), ground, OLD);
        const Wall q(SOUTH[1], SOUTH[2]);
        m.quad(q.P(0, top + .02f, -.4f), q.P(q.L, top + .02f, -.4f), q.P(q.L, top + .02f, -4.1f),
               q.P(0, top + .02f, -4.1f), {0, 1, 0}, M_GRASS, Color(166, 160, 114), {0, 0}, {q.L, 3.7f});
        for (float u = 4; u < q.L; u += 8.5f) bush(m, g, q.P(u, top, -2), 1.05f, 1.6f, 15, 420, .28f);
    }
    // ---- stairs at the northern corner
    {
        const float foot = std::max(ground(STAIR[2]), ground(STAIR[3])) + .03f;
        flight(m, STAIR[0], STAIR[1], STAIR[3], STAIR[2], top + .03f, foot,
               std::max(6, int(std::lround((top - foot) / .165f))));
        rubbleWall(m, {STAIR[1], STAIR[2]}, slope(STAIR[1], STAIR[2], top + .16f, foot + .3f), ground);
        rubbleWall(m, {STAIR[3], STAIR[0]}, slope(STAIR[3], STAIR[0], foot + .6f, top + .5f), ground);
        const Wall q(STAIR[1], STAIR[2]);
        m.tube(q.P(0, top + 1.05f, -.2f), q.P(q.L, foot + 1.15f, -.2f), .024f, .024f, 6, M_PLAIN, iron);
        for (float t : {0.f, .5f, 1.f})
            m.tube(q.P(q.L * t, lerp(top, foot + .2f, t), -.2f), q.P(q.L * t, lerp(top + 1.05f, foot + 1.15f, t), -.2f),
                   .02f, .02f, 6, M_PLAIN, iron);
    }
    // ---- lawns on the bank, held by low walls along the pavement
    auto lawn = [&](vec2 p) { return churchLawn(w, p); };
    for (auto& r : churchLawns()) sheet(m, r, 2, M_GRASS, Color(146, 164, 106), lawn);
    rubbleWall(m, LOW_N, [&](vec2 p) { return kerb(p) + .66f; }, ground, OLD, .38f);
    rubbleWall(m, LOW_S, [&](vec2 p) { return lawn(p) + .16f; }, ground, OLD, .38f);
    // ---- the front wall, higher beside the stairs
    const float land = street + 1.55f, step = street + .15f;
    rubbleWall(m, {STAIR[0], at(WALL, 24.9f), at(WALL, 9.6f)}, flat(top + .48f), lawn);
    rubbleWall(m, {at(WALL, 9.6f), at(9.7f, 9.6f), at(9.7f, 5.4f)}, flat(top + .55f), flat(land - .8f));
    rubbleWall(m, {at(9.7f, 5.4f), at(12.9f, 7.2f)}, slope(at(9.7f, 5.4f), at(12.9f, 7.2f), top + .5f, step + .62f),
               flat(street - .2f));
    rubbleWall(m, {at(WALL, 7.4f), at(WALL, -5.6f)}, flat(top + .05f), flat(land));
    rubbleWall(m, {at(12.9f, -6.6f), at(9.7f, -3.6f)}, slope(at(12.9f, -6.6f), at(9.7f, -3.6f), step + .62f, top + .5f),
               flat(street - .2f));
    rubbleWall(m, {at(9.7f, -3.6f), at(9.7f, -7.8f), at(WALL, -7.8f)}, flat(top + .55f), flat(land - .8f));
    rubbleWall(m, {at(WALL, -7.8f), at(WALL, -20.3f)}, flat(top + .5f), lawn);
    for (int s = 0; s < 2; s++) {  // green handrails on the falling walls
        const vec2 a = s ? at(9.8f, -3.75f) : at(9.8f, 5.55f), b = s ? at(12.9f, -6.7f) : at(12.9f, 7.3f);
        m.tube(toWorld(a, top + .72f), toWorld(b, step + .84f), .026f, .026f, 6, M_PLAIN, Color(46, 88, 72));
        for (float t : {.06f, .5f, .94f})
            m.tube(toWorld(mix(a, b, t), lerp(top + .5f, step + .62f, t)),
                   toWorld(mix(a, b, t), lerp(top + .72f, step + .84f, t)), .016f, .016f, 5, M_PLAIN,
                   Color(46, 88, 72));
    }
    {
        const Wall q(at(WALL, 7.4f), at(WALL, -5.6f));
        const float s[] = {.12f, 3.1f, q.L - 3.6f, q.L - .12f};
        for (float u : s) {
            m.box(q.at(u, -.22f), q.d, .2f, .2f, top, top + 1.12f, M_GRANITE, GRANITE);
            m.box(q.at(u, -.22f), q.d, .24f, .24f, top + 1.12f, top + 1.2f, M_GRANITE, GRANITE);
        }
        for (int k = 0; k < 3; k++) {  // belly-shaped bars
            const float a = s[k] + .2f, b = s[k + 1] - .2f;
            for (float h : {.12f, 1.02f})
                m.tube(q.P(a, top + h, -.22f), q.P(b, top + h, -.22f), .02f, .02f, 6, M_PLAIN, iron);
            for (float u = a + .07f; u < b; u += .145f) {
                const float bend = .1f;
                m.tube(q.P(u, top + .12f, -.22f), q.P(u, top + .4f, -.22f + bend), .009f, .009f, 4, M_PLAIN, iron);
                m.tube(q.P(u, top + .4f, -.22f + bend), q.P(u, top + 1.02f, -.22f), .009f, .009f, 4, M_PLAIN, iron);
            }
        }
    }
    // main flight, landing, and the short flights at both ends of it
    flight(m, at(10.2f, 5.6f), at(10.2f, -3.8f), at(12.9f, 7), at(12.9f, -6.4f), land, street + .1f, 9);
    const Wall l(at(10.2f, 5.7f), at(10.2f, -3.9f));
    m.quad(l.P(0, land, 0), l.P(l.L, land, 0), l.P(l.L, land, -2.8f), l.P(0, land, -2.8f), {0, 1, 0}, M_GRANITE, STEP,
           {0, 0}, {l.L, 2.8f});
    flight(m, at(WALL - .1f, 7.4f), at(9.7f, 7.4f), at(WALL - .1f, 5.4f), at(9.7f, 5.4f), top + .03f, land, 8);
    flight(m, at(WALL - .1f, -5.6f), at(9.7f, -5.6f), at(WALL - .1f, -3.6f), at(9.7f, -3.6f), top + .03f, land, 8);
    for (float v : {8.5f, -6.7f}) m.box(at(8.4f, v), ALONG, 1.1f, 1.3f, top - .2f, top + .03f, M_GRANITE, STEP, true);
    // ---- the setts ramp up to the southern court, with its low wall
    {
        const Ring path = {{-23.5f, -185.4f}, {-16.8f, -185.8f}, {-13, -182.6f}, {-11.9f, -176}, {-11.7f, -170.6f}};
        auto z = [&](vec2 p) {
            float best = 1e9f, s = 0, run = 0;
            for (size_t i = 0; i + 1 < path.size(); i++) {
                const vec2 a = path[i], e = path[i + 1] - a;
                const float L = length(e), t = clampv(dot(p - a, e) / dot(e, e), 0.f, 1.f), d = length(p - a - e * t);
                if (d < best) {
                    best = d;
                    s = run + L * t;
                }
                run += L;
            }
            const float t = clampv((s - 6.5f) / (run - 6.5f), 0.f, 1.f),
                        k = ground(p) + lerp(.15f, .04f, clampv(s / 9, 0.f, 1.f));
            return lerp(k, std::max(k, top + .035f), t * (.6f + .4f * smoothst(0, 1, t)));
        };
        Ring r = churchRamp();
        r.front().y += .4f, r.back().y += .4f;  // it reaches a little over the court, or a foot could fall between them
        makeCCW(r);
        sheet(m, r, 1.6f, M_SETT, Color(206, 200, 190), z);
        const Ring side = {{-13.4f, -185.7f}, {-12.6f, -185.4f}, {-9.9f, -174}, {-8.9f, -170}};
        rubbleWall(m, {side[1], side[2], side[3]}, [&](vec2 p) { return z(p) + .5f; }, ground, OLD);
    }
    // ---- what grows and stands on it
    struct Bush {
        vec2 at;
        float r, h;
        int tint;
    };
    for (const Bush& b : {Bush{{-10.9f, -135.3f}, 1.5f, 2.2f, 1}, Bush{{-7.1f, -122.6f}, 1.2f, 1.7f, 1},
                          Bush{{-18.4f, -163.4f}, 1.5f, 2.1f, 1}, Bush{{-7.9f, -130.5f}, .9f, 1.4f, 15},
                          Bush{{-5.4f, -127.6f}, .8f, 1.2f, 15}, Bush{{-1.6f, -120.4f}, .55f, .9f, 1},
                          Bush{{-13.3f, -156.6f}, 1.6f, 2.5f, 1}})
        bush(m, g, toWorld(b.at, lawn(b.at) - .1f), b.r, b.h, b.tint, int(330 * b.r * b.r), .26f);
    globeLamp(m, at(6.4f, -8.8f), top + .03f);
    globeLamp(m, at(5.6f, 14.5f), top + .03f);
    lantern(m, {-8.4f, -120.2f}, kerb({-8.4f, -120.2f}) - .1f);
    lantern(m, {-20.6f, -178.6f}, lawn({-20.6f, -178.6f}) - .05f);
    saint(m, {-1.6f, -126.6f}, top + .03f);
    placeModel(m, "shrine", {-14.3f, -153.3f}, 287, lawn({-14.3f, -153.3f}) - .06f);
    placeModel(m, "green lantern", {-14.9f, -151.6f}, 287, lawn({-14.9f, -151.6f}) - .05f);
}

// ---------------------------------------------------------------- the church: a tiled front that narrows into the bell
// tower, a white nave, two gabled chapels under a lantern with round windows
static const Color NAVY(38, 58, 122);
static void tiles(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float out) {
    const float e = .27f;
    const int nu = std::max(1, int(std::lround((u1 - u0) / e))), nz = std::max(1, int(std::lround((z1 - z0) / e)));
    const float du = (u1 - u0) / float(nu), dz = (z1 - z0) / float(nz);
    q.rect(m, u0, u1, z0, z1, out, M_PLAIN, Color(244, 245, 243));
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nu; i++) {
            const float r = hash2(i + int(u0 * 40), j + int(z0 * 40), 9);
            if (r < .4f) continue;
            q.rect(m, u0 + du * float(i) + .004f, u0 + du * float(i + 1) - .004f, z0 + dz * float(j) + .004f,
                   z0 + dz * float(j + 1) - .004f, out + .004f, M_PLAIN,
                   r < .7f ? Color(222, 224, 220) : Color(204, 209, 206));
        }
}
static void framed(Mesh& m, const Wall& q, float u0, float u1, float z0,
                   float z1) {  // tiles in a navy border, corners cut in
    const float e = .11f, n = .26f, o = .035f;
    q.rect(m, u0, u1, z0, z1, o, M_PLAIN, NAVY);
    q.rect(m, u0 + e, u1 - e, z0 + e, z1 - e, o + .003f, M_PLAIN, Color(244, 245, 243));
    tiles(m, q, u0 + e + .06f, u1 - e - .06f, z0 + e + .06f, z1 - e - .06f, o + .005f);
    for (int k = 0; k < 4; k++) {
        const float a = k & 1 ? u1 - n : u0, z = k & 2 ? z1 - n : z0, x = k & 1 ? u1 - n : u0 + n - e,
                    y = k & 2 ? z1 - n : z0 + n - e;
        q.rect(m, a - (k & 1 ? .0f : .02f), a + n + (k & 1 ? .02f : 0), z - (k & 2 ? 0.f : .02f),
               z + n + (k & 2 ? .02f : 0), o + .012f, M_PLAIN, Color(246, 247, 245));
        q.rect(m, x, x + e, z, z + n, o + .015f, M_PLAIN, NAVY);
        q.rect(m, a, a + n, y, y + e, o + .015f, M_PLAIN, NAVY);
    }
}

// The tiles of the front, line by line as they were measured on a picture of May 2024: x counts from the middle, z from
// the threshold. Squares in three greys, navy bands round every field, thin frames with corners cut in.
static void tiledFront(Mesh& m, const Wall& q, float c, float z0) {
    const Color navy(34, 48, 104, 215),
        shade[3] = {Color(240, 243, 244, 200), Color(216, 223, 230, 200), Color(197, 207, 217, 200)};
    const float e = .2f;
    auto top = [](float x) { return x < 1.8f ? 13.1f : 12.55f - (x - 1.8f) * .533f; };
    for (int j = 0; j < 66; j++)
        for (int i = -23; i < 23; i++) {
            const float x0 = e * float(i), x = std::fabs(x0 + e / 2), z = -.07f + e * float(j) + e / 2;
            if (x > 4.5f || z > top(x)) continue;
            if (x < 2.1f && z < 4.15f) continue;  // behind the stone of the portal and of the three lights
            if (z > 4 && length(vec2(x, z - 4.15f)) < 2) continue;
            if (x < 1.9f && z > 7.3f && z < 10.7f) continue;
            const Color k = shade[int(hash2(i + 71, j, 9) * 2.99f)];
            q.rect(m, c + x0 + .004f, c + x0 + e - .004f, z0 + z - e / 2 + .004f, z0 + z + e / 2 - .004f, .012f, M_TRIM,
                   k);
        }
    auto line = [&](std::vector<vec2> p, float w, bool closed) {
        if (closed) p.push_back(p[0]);
        for (int side = -1; side <= 1; side += 2)
            for (size_t k = 0; k + 1 < p.size(); k++) {
                const vec2 a(p[k].x * float(side), p[k].y), b(p[k + 1].x * float(side), p[k + 1].y),
                    d = normalize(b - a), n = perpL(d) * (w / 2), t = d * (w / 2);
                vec2 r[4] = {a - t - n, b + t - n, b + t + n, a - t + n};
                m.quad(q.P(c + r[0].x, z0 + r[0].y, .02f), q.P(c + r[1].x, z0 + r[1].y, .02f),
                       q.P(c + r[2].x, z0 + r[2].y, .02f), q.P(c + r[3].x, z0 + r[3].y, .02f), q.N(), M_TRIM, navy,
                       {0, 0}, {1, 1});
            }
    };
    line({{2.28f, 4.15f}, {2.28f, .02f}, {4.435f, .02f}, {4.435f, 11.15f}, {1.8f, 12.5f}, {1.8f, 13.08f}, {0, 13.08f}},
         .17f, false);
    line({{2.36f, 3.86f}, {4.435f, 3.86f}}, .17f, false);
    line({{0, 6.4f}, {4.435f, 6.4f}}, .18f, false);
    line({{2.2f, 10.94f}, {4.435f, 10.94f}}, .17f, false);
    std::vector<vec2> arch = {{2.2f, 6.5f}, {2.2f, 10.5f}};
    for (int k = 1; k <= 24; k++) {  // round the side light, then round the middle one
        const float a = PI * float(k) / 24;
        const vec2 p(1.25f + .97f * std::cos(a), 10.5f + .97f * std::sin(a));
        if (length(p - vec2(0, 11.3f)) < 1.12f) break;
        arch.push_back(p);
    }
    for (int k = 0; k <= 24; k++) {
        const float a = PI / 2 * float(k) / 24;
        const vec2 p(1.12f * std::cos(a), 11.3f + 1.12f * std::sin(a));
        if (p.y > arch.back().y - .02f) arch.push_back(p);
    }
    line(arch, .16f, false);
    std::vector<vec2> fan;
    for (int k = 0; k <= 18; k++)
        fan.push_back({2.34f * std::cos(PI / 2 * float(k) / 18), 4.15f + 2.34f * std::sin(PI / 2 * float(k) / 18)});
    line(fan, .16f, false);
    line({{4.2f, .33f},
          {4.2f, 3.5f},
          {2.78f, 3.5f},
          {2.78f, 3.1f},
          {2.55f, 3.1f},
          {2.55f, .75f},
          {2.7f, .75f},
          {2.7f, .33f}},
         .07f, true);
    line({{4.18f, 4.17f},
          {4.18f, 6.06f},
          {2.42f, 6.06f},
          {2.42f, 5.84f},
          {2.6f, 5.53f},
          {2.76f, 5.14f},
          {2.86f, 4.7f},
          {2.9f, 4.3f},
          {2.9f, 4.17f}},
         .07f, true);
    line({{4.2f, 6.73f}, {4.2f, 10.6f}, {2.45f, 10.6f}, {2.45f, 7.75f}, {2.9f, 7.75f}, {2.9f, 6.73f}}, .07f, true);
    for (float side : {-1.f, 1.f})
        for (vec2 p : {vec2(1.24f, 12.67f), vec2(2.6f, 11.46f)})
            q.rect(m, c + side * p.x - .165f, c + side * p.x + .165f, z0 + p.y - .165f, z0 + p.y + .165f, .024f, M_TRIM,
                   navy);
}

void meshParishChurch(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const vec2 A(-3.8f, -154.5f), B(-.6f, -143.9f);
    Frame f;
    f.v = normalize(B - A);
    f.u = perpR(f.v);
    f.o = mix(A, B, .5f) + f.u * 1.9f + f.v * .6f;  // between the map and what the pictures say
    // all heights from the threshold, as measured on the pictures
    const float hv = 5.1f, z0 = w.terrace + .4f, eave = z0 + 11.1f, pitch = .62f, shoulder = z0 + 11.3f,
                neck = z0 + 13.2f, th = 2.45f, ts = z0 + 17.3f, tb = z0 + 20.9f, tip = z0 + 28.4f;
    const Color green(40, 84, 62);
    auto R = [&](float a0, float a1, float b0, float b1) {
        return Ring{f.at(a0, b0), f.at(a1, b0), f.at(a1, b1), f.at(a0, b1)};
    };
    Trim t;
    t.w = .2f;
    t.out = .06f;
    t.col = GRANITE;
    t.depth = .3f;
    t.reveal = WHITE;
    t.door = green;
    auto oculus = [&](const Wall& q, float u, float z, float r) {
        disc(m, q, u, z, r + .2f, r + .2f, .05f, M_GRANITE, GRANITE, 24);
        disc(m, q, u, z, r, r, .065f, M_SOLAR, Color(28, 32, 38), 24);
        q.slab(m, u - .015f, u + .015f, z - r, z + r, .06f, .085f, M_PLAIN, Color(70, 72, 74));
        q.slab(m, u - r, u + r, z - .015f, z + .015f, .06f, .085f, M_PLAIN, Color(70, 72, 74));
    };
    auto lancet = [&](float u, float z, float half, float h) {
        return Open{u - half, u + half, z, z + h, OK::Stained, true, 0, uint32_t(u * 7 + z)};
    };
    auto skin = [&](const Wall& q, float z1, std::vector<Open> o) {  // white plaster on a granite base
        q.rect(m, 0, q.L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
        pierce(m, q, z0, z1, o, M_PLASTER, WHITE);
        for (auto& k : o) dress(m, q, k, t);
        std::sort(o.begin(), o.end(), [](const Open& a, const Open& b) { return a.u0 < b.u0; });
        float u = 0;
        for (auto& k : o)
            if (k.kind == OK::Door) {
                q.slab(m, u, k.u0 - .25f, z0 - .05f, z0 + .7f, 0, .08f, M_ASHLAR, GRANITE);
                u = k.u1 + .25f;
            }
        q.slab(m, u, q.L, z0 - .05f, z0 + .7f, 0, .08f, M_ASHLAR, GRANITE);
    };
    // ---- nave
    const Ring nave = R(0, 21.6f, -hv, hv);
    for (size_t i = 0; i < 4; i += 2) {
        const Wall q(nave[i], nave[i + 1]);
        auto U = [&](float a) { return i ? q.L - a : a; };  // metres from the front
        std::vector<Open> o = {lancet(U(2.9f), z0 + 2.4f, .3f, 1.9f),
                               lancet(U(2.9f), z0 + 7.9f, .3f, 1.75f),
                               {U(10.6f) - .8f, U(10.6f) + .8f, z0 + .02f, z0 + 3.1f, OK::Door, true, 0, 0}};
        skin(q, eave, o);
        for (float a : {7.1f, 13.7f, 19.8f}) oculus(q, U(a), z0 + 6.9f, .56f);
        for (int k = 0; k < 36; k++) {  // corbels under the eaves
            const float u = .5f + .6f * float(k);
            if (u < q.L) q.slab(m, u - .09f, u + .09f, eave - .62f, eave - .36f, 0, .22f, M_GRANITE, GRANITE);
        }
        q.slab(m, 0, q.L, eave - .36f, eave - .05f, 0, .3f, M_GRANITE, GRANITE);
        for (float a : {4.6f, 16.6f})
            m.tube(q.P(U(a), z0, .1f), q.P(U(a), eave - .4f, .1f), .05f, .05f, 6, M_PLAIN, Color(196, 198, 196));
    }
    gableRoof(m, f.at(11.2f, 0), f.u, 10.5f, hv, 0, .45f, eave + .05f, pitch, TILES, GRANITE, WHITE);
    // ---- chapels with gabled ends, their annexes, and the block in the middle that carries the lantern
    auto chapel = [&](bool north) {
        const float s = north ? 1.f : -1.f, b1 = 12.9f;
        auto side = [&](float a0, float a1, float v) {
            return north ? Wall(f.at(a1, v), f.at(a0, v)) : Wall(f.at(a0, -v), f.at(a1, -v));
        };
        const Wall g = side(24.2f, 31.3f, b1);
        const float c = g.L / 2, ev = z0 + 8.6f;
        std::vector<Open> o = {lancet(c, z0 + 5, .42f, 3.3f)};
        for (int k = -1; k <= 1; k += 2)
            for (float z : {4.3f, 6.1f})
                o.push_back({c + 1.75f * float(k) - .42f, c + 1.75f * float(k) + .42f, z0 + z, z0 + z + 1, OK::Stained,
                             true, 0, uint32_t(z * 9)});
        skin(g, ev, o);
        for (int k = -1; k <= 1; k += 2) oculus(g, c + 1.75f * float(k), z0 + 1.9f, .33f);
        const Ring r = north ? R(24.2f, 31.3f, 4.8f, b1) : R(24.2f, 31.3f, -b1, -4.8f);
        for (size_t i = 0; i < 4; i++) {
            const Wall q(r[i], r[(i + 1) % 4]);
            if (dot(q.n, g.n) < .9f) {
                q.rect(m, 0, q.L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
                q.rect(m, 0, q.L, z0, ev, 0, M_PLASTER, WHITE);
            }
        }
        quoins(m, r, z0, ev, .55f, .07f);
        gableRoof(m, f.at(27.75f, s * 8.85f), f.v, 4.05f, 3.55f, .1f, .3f, ev + .03f, .4f, TILES, GRANITE, WHITE);
        // annex: half a gable that climbs to the chapel
        const Wall q = side(17.2f, 24.2f, 11);
        const float zl = z0 + 6.3f, zh = z0 + 9.1f;
        q.rect(m, 0, q.L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
        auto U = [&](float a) { return north ? 24.2f - a : a - 17.2f; };
        std::vector<Open> p = {{U(18.7f) - .55f, U(18.7f) + .55f, z0 + .02f, z0 + 2.5f, OK::Door, true, 0, 0},
                               {U(19.6f) - .42f, U(19.6f) + .42f, z0 + 4.3f, z0 + 5.3f, OK::Stained, true, 0, 5},
                               {U(22.1f) - .42f, U(22.1f) + .42f, z0 + 4.3f, z0 + 5.3f, OK::Stained, true, 0, 8},
                               {U(22.1f) - .45f, U(22.1f) + .45f, z0 + 1.2f, z0 + 2.2f, OK::Window, false, 0, 3}};
        pierce(m, q, z0, zl, p, M_PLASTER, WHITE);
        for (auto& k : p) dress(m, q, k, t);
        const float za = north ? zh : zl, zb = north ? zl : zh;
        panel(m, q, 0, q.L, zl, zl, za, zb, 0, false, M_PLASTER, WHITE);
        panel(m, q, 0, q.L, za - .3f, zb - .3f, za + .02f, zb + .02f, .12f, false, M_GRANITE, GRANITE);
        const Wall e = north ? Wall(f.at(17.2f, 11), f.at(17.2f, 5)) : Wall(f.at(17.2f, -5), f.at(17.2f, -11));
        e.rect(m, 0, e.L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
        e.rect(m, 0, e.L, z0, zl, 0, M_PLASTER, WHITE);
        q.slab(m, U(17.2f) - (north ? .5f : 0), U(17.2f) + (north ? 0 : .5f), z0, zl - .2f, 0, .07f, M_GRANITE,
               GRANITE);
        // its roof
        const vec2 r0 = f.at(16.9f, s * 11.3f), r1 = f.at(24.2f, s * 11.3f), r2 = f.at(24.2f, s * 4.9f),
                   r3 = f.at(16.9f, s * 4.9f);
        vec3 c4[4] = {toWorld(r0, zl - .06f), toWorld(r1, zh + .06f), toWorld(r2, zh + .06f), toWorld(r3, zl - .06f)};
        if (north) std::swap(c4[1], c4[3]);
        for (auto& v : c4) v.y += .1f;
        const vec3 N = normalize(cross(c4[1] - c4[0], c4[3] - c4[0]));
        const uint32_t i0 = m.vert(c4[0], N, M_TILE, north ? 0 : 0, 0, TILES);
        m.vert(c4[1], N, M_TILE, north ? 6.4f : 0, north ? 0 : 7.8f, TILES);
        m.vert(c4[2], N, M_TILE, 6.4f, 7.8f, TILES);
        m.vert(c4[3], N, M_TILE, north ? 0 : 6.4f, north ? 7.8f : 0, TILES);
        m.tri(i0, i0 + 1, i0 + 2);
        m.tri(i0, i0 + 2, i0 + 3);
    };
    chapel(true);
    chapel(false);
    {
        const Ring r = R(21.4f, 36.6f, -5.6f, 5.6f), l = R(26, 34.2f, -3.3f, 3.3f), back = R(30.8f, 38.3f, -8, 5.2f);
        walls(m, back, lo - .6f, z0 + 7, M_PLASTER, WHITE);
        hipRoof(m, back, .35f, z0 + 7.05f, .42f, 3, TILES, WHITE);
        walls(m, r, z0 + 5, z0 + 10.4f, M_PLASTER, WHITE);
        band(m, r, z0 + 10.2f, z0 + 10.45f, .14f);
        hipRoof(m, r, .3f, z0 + 10.45f, .45f, 2.6f, TILES, WHITE);
        walls(m, l, z0 + 9, z0 + 14.2f, M_PLASTER, WHITE);
        for (size_t i = 0; i < 4; i++) {
            const Wall q(l[i], l[(i + 1) % 4]);
            const int n = q.L > 7 ? 3 : 2;
            for (int k = 0; k < n; k++) oculus(q, q.L * (float(k) + .5f) / float(n), z0 + 13, .5f);
        }
        band(m, l, z0 + 14, z0 + 14.25f, .16f);
        hipRoof(m, l, .4f, z0 + 14.25f, .62f, 3, TILES, WHITE);
        // white canopy over the southern side door
        const Ring c = R(13.4f, 17.3f, -12.6f, -6.6f);
        const OBB o = orientedBox(c);
        m.box(o.c, o.u, o.hu, o.hv, z0 + 2.75f, z0 + 2.98f, M_PLASTER, WHITE, true, true);
        for (vec2 p : c) m.box(mix(p, o.c, .1f), o.u, .13f, .13f, z0 - .4f, z0 + 2.75f, M_PLASTER, WHITE);
    }
    // ---- the west front: u runs from its north corner to its south corner
    const Wall q(f.at(0, hv), f.at(0, -hv));
    const float c = q.L / 2, L = q.L, rd = 1.12f, spring = z0 + 4.15f;
    q.rect(m, 0, L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
    const Color tile(243, 244, 242);
    std::vector<Open> lights = {{c - 1.58f, c - .92f, z0 + 7.45f, z0 + 10.8f, OK::Stained, true, 0, 11},
                                {c - .38f, c + .38f, z0 + 7.45f, z0 + 11.65f, OK::Stained, true, 0, 77},
                                {c + .92f, c + 1.58f, z0 + 7.45f, z0 + 10.8f, OK::Stained, true, 0, 40}};
    const Open door{c - rd, c + rd, z0 + .02f, spring + rd, OK::Void, true, 0, 0};
    {
        std::vector<Open> all = lights;
        all.push_back(door);
        for (auto& o : all) {
            o.u0 -= c - th;
            o.u1 -= c - th;
        }
        const Wall mid = part(q, c - th, c + th);
        pierce(m, mid, z0, neck, all, M_PLASTER, tile);
        Trim k = t;
        k.w = .1f;
        k.out = .2f;
        k.reveal = GRANITE;
        k.sill = false;
        for (auto& o : all) {
            if (o.kind == OK::Void) k.w = 0;
            dress(m, mid, o, k);
        }
    }
    for (int s = 0; s < 2; s++) {
        const float a = s ? c + th : 0, e = s ? L : c - th, za = s ? neck : shoulder, zb = s ? shoulder : neck;
        q.rect(m, a, e, z0, shoulder, 0, M_PLASTER, tile);
        panel(m, q, a, e, shoulder, shoulder, za, zb, 0, false, M_PLASTER, tile);
        // coping of the gable and the wall behind it
        panel(m, q, a, e, za - .02f, zb - .02f, za + .34f, zb + .34f, .25f, false, M_GRANITE, GRANITE);
        panel(m, q, a, e, eave - 1, eave - 1, za + .34f, zb + .34f, -.5f, true, M_GRANITE, GRANITE);
        m.quad(q.P(a, za + .34f, .25f), q.P(e, zb + .34f, .25f), q.P(e, zb + .34f, -.5f), q.P(a, za + .34f, -.5f),
               normalize(vec3(0, 1, 0) - q.D() * ((zb - za) / (e - a))), M_GRANITE, GRANITE, {0, 0}, {e - a, .75f});
        m.quad(q.P(e, zb - .02f, .25f), q.P(a, za - .02f, .25f), q.P(a, za - .02f, 0), q.P(e, zb - .02f, 0), {0, -1, 0},
               M_GRANITE, GRANITE, {0, 0}, {e - a, .25f});
        const float x = s ? L : 0;  // corner pilaster, carved end of the coping
        q.slab(m, s ? L - .6f : -.06f, s ? L + .06f : .6f, z0, shoulder - .3f, 0, .16f, M_GRANITE, GRANITE);
        q.slab(m, s ? L - .75f : -.3f, s ? L + .3f : .75f, shoulder - .3f, shoulder + .3f, -.5f, .36f, M_GRANITE,
               GRANITE);
        const Wall g = part(q, 0, L, .36f);
        disc(m, g, s ? L - .16f : .16f, shoulder - .02f, .24f, .24f, .03f, M_GRANITE, GRANITE_DK, 14);
        pinnacle(m, q.at(s ? L - .2f : .2f, -.05f), q.d, shoulder + .3f, .55f);
        const Wall r =
            s ? Wall(q.at(L, 0), q.at(L, -1)) : Wall(q.at(0, -1), q.at(0, 0));  // the pilaster turns the corner
        r.slab(m, s ? 0 : .3f, s ? .7f : 1, z0, eave - .6f, 0, .1f, M_GRANITE, GRANITE);
        (void)x;
    }
    tiledFront(m, q, c, z0);
    // portal: stone rings, pilasters, lintel, dark fan light, green leaves of which one stands open
    lunette(m, q, c, spring, 2.2f, 2.2f, 0, .3f, M_GRANITE, GRANITE, .8f);
    lunette(m, q, c, spring, 1.78f, 1.78f, 0, .16f, M_GRANITE, GRANITE_DK, .8f);
    lunette(m, q, c, spring, 1.46f, 1.46f, 0, .24f, M_GRANITE, GRANITE, .765f);
    for (int s = -1; s <= 1; s += 2) {
        const float x = float(s);
        q.slab(m, std::min(c + x * 1.76f, c + x * 2.2f), std::max(c + x * 1.76f, c + x * 2.2f), z0, spring, 0, .3f,
               M_GRANITE, GRANITE);
        q.slab(m, std::min(c + x * 1.44f, c + x * 1.78f), std::max(c + x * 1.44f, c + x * 1.78f), z0, spring, 0, .16f,
               M_GRANITE, GRANITE_DK);
        q.slab(m, std::min(c + x * rd, c + x * 1.46f), std::max(c + x * rd, c + x * 1.46f), z0, spring, 0, .24f,
               M_GRANITE, GRANITE);
        q.slab(m, std::min(c + x * 1.05f, c + x * 2.28f), std::max(c + x * 1.05f, c + x * 2.28f), spring - .2f,
               spring + .04f, 0, .36f, M_GRANITE, GRANITE);
        q.slab(m, std::min(c + x * .8f, c + x * rd), std::max(c + x * .8f, c + x * rd), z0, spring - .5f, -.45f, -.1f,
               M_GRANITE, GRANITE);
    }
    q.slab(m, c - rd, c + rd, spring - .5f, spring, -.45f, -.08f, M_GRANITE, GRANITE);
    lunette(m, q, c, spring, rd - .02f, rd - .02f, -.3f, -.24f, M_SOLAR, Color(24, 27, 32));
    for (int k = 0; k <= 8; k++) {
        const float a = PI * float(k) / 8;
        m.tube(q.P(c, spring + .02f, -.22f), q.P(c + 1.08f * std::cos(a), spring + 1.08f * std::sin(a), -.22f), .014f,
               .014f, 4, M_PLAIN, Color(92, 94, 92));
    }
    q.rect(m, c - .8f, c + .8f, z0, spring - .5f, -1.6f, M_PLAIN, Color(16, 15, 14));  // the dim nave
    q.slab(m, c - .8f, c - .03f, z0 + .02f, spring - .52f, -.36f, -.3f, M_DOOR, green);
    {
        const Wall leaf(q.at(c + .8f, -1.05f), q.at(c + .8f, -.33f));
        leaf.slab(m, 0, leaf.L, z0 + .02f, spring - .52f, .02f, .08f, M_DOOR, green);
    }
    // balcony-like ledge on corbels, then the frame of the three lights: columns and round heads
    q.slab(m, c - 2.35f, c + 2.35f, z0 + 7.05f, z0 + 7.32f, 0, .75f, M_GRANITE, GRANITE);
    q.slab(m, c - 2.25f, c + 2.25f, z0 + 6.92f, z0 + 7.05f, 0, .62f, M_GRANITE, GRANITE);
    for (int k = 0; k < 9; k++) {
        const float u = c - 2.1f + .525f * float(k);
        q.slab(m, u - .1f, u + .1f, z0 + 6.6f, z0 + 6.92f, 0, .5f, M_GRANITE, GRANITE);
    }
    for (float u : {c - 2.02f, c - .92f, c + .38f, c + 1.58f})
        q.slab(m, u, u + (std::fabs(u + .27f - c) > 1.4f ? .44f : .54f), z0 + 7.32f,
               u < c - 1.5f || u > c + 1.5f ? z0 + 10.35f : z0 + 11.2f, 0, .22f, M_GRANITE, GRANITE);
    for (int k = -1; k <= 1; k++) {
        const float x = c + 1.25f * float(k), z = k ? z0 + 10.47f : z0 + 11.27f, r = k ? .77f : .92f;
        lunette(m, q, x, z, r, r, 0, .22f, M_GRANITE, GRANITE, k ? .43f : .42f);
        lunette(m, q, x, z, r + .1f, r + .1f, .18f, .28f, M_GRANITE, GRANITE, .86f);
    }
    // ---- tower
    const vec2 tc = f.at(th - .04f, 0);
    const Ring sq = rectRing(tc, f.u, th, th), mid = rectRing(tc, f.u, 2.2f, 2.2f),
               bell = rectRing(tc, f.u, 1.95f, 1.95f);
    const float c1 = z0 + 14.2f, c2 = z0 + 16.35f;
    for (size_t i = 0; i < 4; i++) {
        const Wall s(sq[i], sq[(i + 1) % 4]), k(mid[i], mid[(i + 1) % 4]), e(bell[i], bell[(i + 1) % 4]);
        const bool front = dot(k.n, f.u) < -.9f;
        s.rect(m, 0, s.L, front ? neck - .1f : eave, c1, 0, M_ASHLAR, GRANITE);
        for (int j = 0; j < 9; j++)
            s.slab(m, .15f + .54f * float(j), .4f + .54f * float(j), neck + .05f, neck + .32f, 0, .3f, M_GRANITE,
                   GRANITE);
        k.rect(m, 0, k.L, c1, c2, 0, M_PLASTER, WHITE);
        if (front) {
            framed(m, k, .5f, k.L - .5f, c1 + .12f, c2 - .1f);
            disc(m, k, k.L / 2, c1 + 1.12f, .8f, .8f, .1f, M_GRANITE, GRANITE, 28);
            disc(m, k, k.L / 2, c1 + 1.12f, .62f, .62f, .12f, M_PLAIN, Color(206, 200, 186), 28);
            for (int h = 0; h < 12; h++) {
                const float a = PI * float(h) / 6, x = k.L / 2 + .52f * std::sin(a),
                            z = c1 + 1.12f + .52f * std::cos(a);
                k.slab(m, x - .025f, x + .025f, z - .045f, z + .045f, .12f, .13f, M_PLAIN, IRON);
            }
            k.slab(m, k.L / 2 - .025f, k.L / 2 + .025f, c1 + 1.08f, c1 + 1.6f, .12f, .14f, M_PLAIN, IRON);
            k.slab(m, k.L / 2 - .025f, k.L / 2 + .36f, c1 + 1.09f, c1 + 1.15f, .12f, .14f, M_PLAIN, IRON);
        }
        // belfry: round-headed opening, a gable over it, set back between corner piers
        const float x = e.L / 2;
        const Open o{x - .74f, x + .74f, ts + .55f, ts + 3.3f, OK::Void, true, 0, 0};
        Trim g = t;
        g.reveal = GRANITE;
        g.out = .1f;
        g.w = .24f;
        pierce(m, e, ts, tb, {o}, M_ASHLAR, GRANITE);
        dress(m, e, o, g);
        for (float u : {0.f, e.L - .5f})
            e.slab(m, u - (u > 0 ? 0 : .08f), u + .5f + (u > 0 ? .08f : 0), ts, tb - .1f, 0, .08f, M_GRANITE, GRANITE);
        e.slab(m, x - 1.05f, x + 1.05f, ts + .28f, ts + .5f, 0, .2f, M_GRANITE, GRANITE);
        const vec3 p = e.P(x, ts + 2.25f, -.5f);
        m.tube(p + vec3(0, -.62f, 0), p + vec3(0, -.5f, 0), .5f, .44f, 14, M_PLAIN, Color(74, 84, 72));
        m.tube(p + vec3(0, -.5f, 0), p + vec3(0, .12f, 0), .44f, .27f, 14, M_PLAIN, Color(74, 84, 72));
        m.tube(p + vec3(0, .12f, 0), p + vec3(0, .32f, 0), .27f, .06f, 14, M_PLAIN, Color(74, 84, 72));
        m.box(e.at(x, -.5f), e.d, .78f, .08f, ts + 2.55f, ts + 2.75f, M_WOOD, Color(120, 92, 66), true, true);
        const float ov = .22f, za = tb - .1f, zt = tb + 1.65f, H = e.L / 2 + ov;
        const uint32_t n = m.vert(e.P(x - H, za, .16f), e.N(), M_ASHLAR, -H, za, GRANITE);
        m.vert(e.P(x + H, za, .16f), e.N(), M_ASHLAR, H, za, GRANITE);
        m.vert(e.P(x, zt, .16f), e.N(), M_ASHLAR, 0, zt, GRANITE);
        m.tri(n, n + 1, n + 2);
        disc(m, e, x, tb + .55f, .3f, .3f, .2f, M_GRANITE, GRANITE_DK, 16);
        for (int j = -1; j <= 1; j += 2) {  // sloping stones that run back to the spire
            const vec3 a0 = e.P(x + H * float(j), za, .3f), a1 = e.P(x, zt, .3f),
                       r0 = e.P(x + H * float(j), za, -e.L / 2), r1 = e.P(x, zt, -e.L / 2), up(0, .22f, 0);
            const vec3 nn = normalize(e.D() * (float(j) * (zt - za)) + vec3(0, H, 0));
            if (j < 0) {
                m.quad(a0 + up, a1 + up, r1 + up, r0 + up, nn, M_GRANITE, GRANITE, {0, 0}, {2.6f, 2.3f});
                m.quad(a0, a1, a1 + up, a0 + up, e.N(), M_GRANITE, GRANITE, {0, 0}, {2.6f, .22f});
                m.quad(a1, a0, r0, r1, -nn, M_GRANITE, GRANITE, {0, 0}, {2.6f, 2.3f});
            } else {
                m.quad(a1 + up, a0 + up, r0 + up, r1 + up, nn, M_GRANITE, GRANITE, {0, 0}, {2.6f, 2.3f});
                m.quad(a1, a0, a0 + up, a1 + up, e.N(), M_GRANITE, GRANITE, {0, 0}, {2.6f, .22f});
                m.quad(a0, a1, r1, r0, -nn, M_GRANITE, GRANITE, {0, 0}, {2.6f, 2.3f});
            }
        }
    }
    quoins(m, mid, c1, c2, .42f, .06f);
    band(m, sq, neck + .32f, neck + .62f, .34f);
    band(m, sq, neck + .62f, c1, .44f);
    m.box(tc, f.u, th + .4f, th + .4f, c1 - .06f, c1 + .02f, M_GRANITE, GRANITE);
    band(m, mid, c2, c2 + .4f, .2f);
    band(m, mid, c2 + .4f, ts, .34f);
    m.box(tc, f.u, 2.5f, 2.5f, ts - .06f, ts + .02f, M_GRANITE, GRANITE);
    for (vec2 p : bell) pinnacle(m, tc + (p - tc) * 1.02f, f.u, tb - .1f, 1.15f);
    m.tube(toWorld(tc, tb + .2f), toWorld(tc, tip), 1.72f, .1f, 8, M_ASHLAR, GRANITE);
    for (float s : {.45f, .72f}) {
        const float z = lerp(tb + .2f, tip, s), r = lerp(1.72f, .1f, s);
        m.tube(toWorld(tc, z), toWorld(tc, z + .1f), r + .05f, r + .03f, 8, M_GRANITE, GRANITE);
    }
    m.tube(toWorld(tc, tip - .15f), toWorld(tc, tip + .25f), .19f, .15f, 8, M_GRANITE, GRANITE, true);
    m.tube(toWorld(tc, tip + .2f), toWorld(tc, tip + 2.6f), .035f, .028f, 6, M_PLAIN, IRON);
    m.box(tc, f.v, .42f, .025f, tip + 1.25f, tip + 1.3f, M_PLAIN, IRON, true, true);
    m.box(tc, f.u, .42f, .025f, tip + 1.25f, tip + 1.3f, M_PLAIN, IRON, true, true);
    m.box(tc + f.v * .06f, f.v, .3f, .02f, tip + 2, tip + 2.22f, M_PLAIN, IRON, true, true);  // weathercock
    m.box(tc + f.v * .3f, f.v, .07f, .02f, tip + 2.15f, tip + 2.42f, M_PLAIN, IRON, true, true);
    steps(m, f.at(-.05f, 0), f.v, -f.u, 2.7f, z0, w.terrace + .04f, .4f);
}

}  // namespace vv
