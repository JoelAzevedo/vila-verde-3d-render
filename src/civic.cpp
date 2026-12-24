// The civic centre: library, town hall, stone manor and the paved squares between them. The outlines come from
// the map; storeys, openings, ornament and planting were modelled after street-level and aerial photographs of the
// real place (docs/DATA.md says what is measured and what was judged by eye).
#include "facade.h"
#include "text.h"

namespace vv {

static const vec2 EAST = normalize(vec2(.957f, -.29f)), SOUTH = normalize(vec2(-.29f, -.957f));  // the town's grid

// A run of openings on one wall, cut and dressed in one go.
static void face(Mesh& m, const Wall& q, float z0, float z1, std::vector<Open> o, const Trim& t, Mat mt, Color c,
                 uint32_t seed) {
    for (auto& k : o) k.h = seed += 37;
    pierce(m, q, z0, z1, o, mt, c);
    for (auto& k : o) dress(m, q, k, t);
}
static void ironBalcony(Mesh& m, const Wall& q, float u0, float u1, float z, float d, Color slab) {
    q.slab(m, u0, u1, z - .2f, z, 0, d, M_GRANITE, slab);
    railing(m, q.P(u0 + .05f, z, 0), q.P(u0 + .05f, z, d - .06f), 1, IRON);
    railing(m, q.P(u0 + .05f, z, d - .06f), q.P(u1 - .05f, z, d - .06f), 1, IRON);
    railing(m, q.P(u1 - .05f, z, d - .06f), q.P(u1 - .05f, z, 0), 1, IRON);
}
static void downpipe(Mesh& m, const Wall& q, float u, float z0, float z1) {
    m.tube(q.P(u, z0, .16f), q.P(u, z1, .16f), .055f, .055f, 6, M_PLAIN, Color(34, 36, 38));
}

// A picture of blue and white tiles: a frame of scrolls round lines of writing, not to be read from the street.
void tilePicture(Mesh& m, const Wall& q, float u, float z, float wide, float high) {
    const Color blue(58, 92, 158), pale(150, 176, 214);
    auto R = [&](float a, float b, float c, float d, Color k, float o) {
        q.rect(m, u + a * wide, u + b * wide, z + c * high, z + d * high, .031f + o, M_PLAIN, k);
    };
    R(-.5f, .5f, .44f, .5f, blue, 0), R(-.5f, .5f, -.5f, -.44f, blue, 0), R(-.5f, -.46f, -.5f, .5f, blue, 0),
        R(.46f, .5f, -.5f, .5f, blue, 0);
    for (int k = 0; k < 9; k++) {
        const float x = -.42f + .105f * float(k);
        for (float y : {-.38f, .38f})
            disc(m, q, u + x * wide, z + y * high, .05f, .035f, .034f, M_PLAIN, k & 1 ? pale : blue, 8);
    }
    for (int k = 0; k < 5; k++)
        for (float x : {-.41f, .41f})
            disc(m, q, u + x * wide, z + (-.26f + .13f * float(k)) * high, .035f, .05f, .034f, M_PLAIN,
                 k & 1 ? blue : pale, 8);
    disc(m, q, u, z + .24f * high, .09f, .08f, .034f, M_PLAIN, blue, 14);
    disc(m, q, u, z + .24f * high, .055f, .05f, .036f, M_PLAIN, Color(236, 240, 244), 12);
    for (int k = 0; k < 4; k++)
        R(-.3f + .03f * float(k % 2), .3f - .04f * float((k + 1) % 2), .06f - .1f * float(k), .09f - .1f * float(k),
          blue, .002f);
    for (float y = -.5f; y < .5f; y += .1667f) R(-.5f, .5f, y, y + .004f, Color(206, 210, 214), .004f);
    for (float x = -.5f; x < .5f; x += .1111f) R(x, x + .0025f, -.5f, .5f, Color(206, 210, 214), .004f);
}
// The old street lantern on a curled bracket.
void wallLantern(Mesh& m, const Wall& q, float u, float z) {
    const Color iron(30, 32, 34);
    m.tube(q.P(u, z - .55f, .02f), q.P(u, z + .1f, .02f), .018f, .018f, 6, M_STEEL, iron);
    m.tube(q.P(u, z, .02f), q.P(u, z + .06f, .68f), .016f, .014f, 6, M_STEEL, iron);
    vec3 last = q.P(u, z - .5f, .03f);
    for (int k = 1; k <= 8; k++) {
        const float t = float(k) / 8;
        const vec3 p = q.P(u, z - .5f + .5f * std::sin(t * PI / 2), .03f + .5f * (1 - std::cos(t * PI / 2)));
        m.tube(last, p, .012f, .012f, 5, M_STEEL, iron);
        last = p;
    }
    const vec2 c = q.at(u, .68f);
    const float y = z + .06f;
    m.tube(toWorld(c, y - .03f), toWorld(c, y + .08f), .05f, .02f, 6, M_STEEL, iron);
    for (int k = 0; k < 4; k++) {  // four panes that widen upwards
        const vec2 a = k == 0 ? q.d : k == 1 ? q.n : k == 2 ? -q.d : -q.n, b = perpL(a);
        const vec3 p0 = toWorld(c + (a + b) * .075f, y - .42f), p1 = toWorld(c + (a - b) * .075f, y - .42f),
                   p2 = toWorld(c + (a - b) * .13f, y - .1f), p3 = toWorld(c + (a + b) * .13f, y - .1f);
        m.quad(p1, p0, p3, p2, M_LAMP, Color(236, 232, 214));
        m.tube(p0, p3, .009f, .009f, 4, M_STEEL, iron);
        const vec3 top = toWorld(c, y + .02f);
        const uint32_t f = m.vert(p2, {a.x, .6f, -a.y}, M_STEEL, 0, 0, iron);
        m.vert(p3, {a.x, .6f, -a.y}, M_STEEL, 0, 0, iron);
        m.vert(top, {a.x, .6f, -a.y}, M_STEEL, 0, 0, iron);
        m.tri(f, f + 1, f + 2);
    }
    m.tube(toWorld(c, y - .45f), toWorld(c, y - .41f), .06f, .1f, 8, M_STEEL, iron);
}
// Joinery of a window as it is made in the town: a dark line against the stone, white frame and two leaves with one
// bar each under a fanlight; tall ones have a white panel at the foot.
void sashes(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float panel, Color line, bool arch) {
    const Color white(240, 240, 236);
    const float W = u1 - u0, r = arch ? W / 2 : 0, zs = z1 - r, mid = (u0 + u1) / 2;
    auto bar = [&](float a, float b, float lo, float hi, float o0, float o1, Color c) {
        q.slab(m, a, b, lo, hi, o0, o1, M_PLAIN, c);
    };
    bar(u0, u0 + .035f, z0, zs, -.2f, -.03f, line);
    bar(u1 - .035f, u1, z0, zs, -.2f, -.03f, line);
    if (!arch) bar(u0, u1, z1 - .035f, z1, -.2f, -.03f, line);
    const float a = u0 + .035f, b = u1 - .035f, top = arch ? zs : z1 - .035f,
                over = arch ? zs - .02f : z0 + (z1 - z0) * .72f;
    bar(a, a + .06f, z0, top, -.17f, -.08f, white);
    bar(b - .06f, b, z0, top, -.17f, -.08f, white);
    if (!arch) bar(a, b, top - .06f, top, -.17f, -.08f, white);
    bar(a, b, z0, z0 + .07f, -.17f, -.075f, white);
    bar(a, b, over - .035f, over + .035f, -.17f, -.07f, white);
    bar(mid - .045f, mid + .045f, z0, over, -.17f, -.07f, white);
    if (!arch) bar(mid - .02f, mid + .02f, over, top, -.17f, -.09f, white);
    const float foot = panel > 0 ? z0 + panel : z0;
    if (panel > 0) {
        bar(a, b, z0, foot, -.17f, -.1f, white);
        for (float u : {a + .1f, mid + .08f})
            bar(u, u + W / 2 - .24f, z0 + .13f, foot - .07f, -.1f, -.085f, white.scale(.94f));
    }
    const float cross = foot + (over - foot) * .5f;
    bar(a, b, cross - .015f, cross + .015f, -.17f, -.09f, white);
    if (!arch) return;
    const int K = 14;  // the round head: line, frame and three rays
    for (int k = 0; k < K; k++) {
        const float t0 = PI * float(k) / K, t1 = PI * float(k + 1) / K;
        auto P = [&](float t, float R, float o) { return q.P(mid - R * std::cos(t), zs + R * std::sin(t), o); };
        m.quad(P(t0, r - .035f, -.03f), P(t1, r - .035f, -.03f), P(t1, r, -.03f), P(t0, r, -.03f), q.N(), M_PLAIN, line,
               {0, 0}, {1, 1});
        m.quad(P(t0, r - .095f, -.08f), P(t1, r - .095f, -.08f), P(t1, r - .035f, -.08f), P(t0, r - .035f, -.08f),
               q.N(), M_PLAIN, white, {0, 0}, {1, 1});
    }
    for (float t : {PI / 4, PI / 2, 3 * PI / 4}) {
        const vec3 c = q.P(mid, zs, -.09f),
                   e = q.P(mid - (r - .06f) * std::cos(t), zs + (r - .06f) * std::sin(t), -.09f);
        m.tube(c, e, .016f, .016f, 5, M_PLAIN, white);
    }
}
// Round tiles seen from the front along the lower edge of a roof.
void eaveTiles(Mesh& m, vec3 a, vec3 b, vec3 out, Color c, float step) {
    const float L = length(b - a);
    const vec3 d = (b - a) / std::max(L, 1e-4f), back = normalize(vec3(-out.x, .42f, -out.z)) * .5f;
    const int n = std::max(1, int(L / step));
    for (int k = 0; k < n; k++) {
        const float w = L / float(n), r = w * .42f, h = .5f + .5f * std::sin(float(k) * 12.9898f + a.x);
        const vec3 p = a + d * (w * (float(k) + .5f));
        const Color t = c.scale(.82f + .3f * h);
        const int S = 5;
        for (int i = 0; i < S; i++) {
            const float t0 = PI * float(i) / S, t1 = PI * float(i + 1) / S;
            const vec3 n0 = d * -std::cos(t0) + vec3(0, std::sin(t0), 0),
                       n1 = d * -std::cos(t1) + vec3(0, std::sin(t1), 0);
            const vec3 A = p + n0 * r, B = p + n1 * r;
            const uint32_t v = m.vert(A, n0, M_BRICK, 0, 0, t);
            m.vert(B, n1, M_BRICK, .1f, 0, t);
            m.vert(B + back, n1, M_BRICK, .1f, .5f, t);
            m.vert(A + back, n0, M_BRICK, 0, .5f, t);
            m.tri(v, v + 1, v + 2);
            m.tri(v, v + 2, v + 3);
        }
        m.quad(p - d * r, p + d * r, p + d * (r * .7f) + vec3(0, r * .7f, 0), p - d * (r * .7f) + vec3(0, r * .7f, 0),
               out, M_PLAIN, Color(62, 44, 36), {0, 0}, {1, 1});
    }
}

// The glazed lantern on the ridge of the library and the dormer on its southern slope.
void roofLantern(Mesh& m, const Ring& r, float eave, float pitch) {
    OBB o = orientedBox(r);
    const float top = eave + std::min(o.hu, o.hv) * pitch;
    {  // lantern with an iron finial at the top, dormer on the south slope
        Ring l = rectRing(o.c, EAST, .8f, .8f);
        walls(m, l, top - 1.2f, top + .15f, M_PLASTER, WHITE);
        for (size_t i = 0; i < 4; i++) {
            Wall q(l[i], l[(i + 1) % 4]);
            q.rect(m, 0, q.L, top + .15f, top + 1.15f, 0, M_CURTAIN, Color(70, 84, 90, 26));
        }
        m.box(o.c, EAST, 1.02f, 1.02f, top + 1.15f, top + 1.27f, M_PLASTER, WHITE, true, true);
        pyramid(m, o.c, EAST, 1.05f, top + 1.27f, .85f, M_TILE, TILES);
        m.tube(toWorld(o.c, top + 2.f), toWorld(o.c, top + 4.1f), .05f, .02f, 6, M_PLAIN, IRON);
        for (float up : {2.35f, 2.8f, 3.2f})
            m.tube(toWorld(o.c, top + up), toWorld(o.c, top + up + .16f), up < 2.5f ? .2f : .12f, .03f, 10, M_PLAIN,
                   IRON);
        m.box(o.c, EAST, .3f, .025f, top + 3.5f, top + 3.55f, M_PLAIN, IRON, true, true);
        vec2 d = o.c + SOUTH * 7.4f;
        float z = eave + (std::min(o.hu, o.hv) - 7.4f) * pitch;
        m.box(d, SOUTH, 1.1f, .62f, z - .6f, z + 1.05f, M_PLASTER, WHITE);
        gableRoof(m, d - SOUTH * .3f, SOUTH, 1.3f, .62f, .1f, .16f, z + 1.05f, .5f, TILES, WHITE, WHITE);
        Wall q(d + SOUTH * 1.1f - EAST * .62f, d + SOUTH * 1.1f + EAST * .62f);
        q = Wall(q.at(q.L), q.at(0));
        if (dot(q.n, SOUTH) < 0) q = Wall(q.at(q.L), q.at(0));
        q.rect(m, .22f, q.L - .22f, z + .1f, z + .9f, .01f, M_GLASS, Color(50, 50, 20, 0));
    }
}

// ---------------------------------------------------------------- the town hall: two storeys of pale stone panels with
// long bands of green glass, a white wing to the north, dark metal at both ends, a low entrance hall in the corner.
// Heights were worked out from street pictures taken at known places.
void meshTownHall(const World& w, const Building& b, Mesh& m) {
    const Color stone(218, 213, 202), white(247, 246, 241), glass(146, 186, 176, 75), metal(92, 96, 100),
        roof(236, 236, 232), joint(156, 152, 143), grime(150, 146, 136);
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float z0 = std::max(w.floorAt(vec2(-38.7f, -72)), w.floorAt(vec2(-28.7f, -92))) + .02f, H = 10.7f;
    using Bands = std::vector<vec2>;
    const Bands office = {{.3f, .75f}, {2.1f, 4.3f}, {6.6f, 8.3f}}, wing = {{2.66f, 3.53f}, {6.65f, 7.5f}};
    auto clad = [&](const Wall& q, float a, float c, float z, float t, bool panels) {
        if (t <= z || c - a < .02f) return;
        q.rect(m, a, c, z0 + z, z0 + t, 0, M_PLASTER, panels ? stone : white);
        if (!panels) return;
        for (float u = std::ceil(a / 1.2f) * 1.2f; u < c; u += 1.2f)
            q.rect(m, u - .006f, u + .006f, z0 + z, z0 + t, .004f, M_PLAIN, joint);
        for (float v = std::ceil(z / .6f) * .6f; v < t; v += .6f)
            q.rect(m, a, c, z0 + v - .006f, z0 + v + .006f, .004f, M_PLAIN, joint);
    };
    // a wall with glass bands between u0 and u1
    auto banded = [&](const Wall& q, float u0, float u1, const Bands& at, bool panels) {
        q.rect(m, 0, q.L, lo - .8f, z0, 0, M_PLASTER, (panels ? stone : white).scale(.84f));
        float z = 0;
        for (vec2 g : at) {
            clad(q, 0, q.L, z, g.x, panels);
            clad(q, 0, u0, g.x, g.y, panels);
            clad(q, u1, q.L, g.x, g.y, panels);
            recess(m, q, u0, u1, z0 + g.x, z0 + g.y, .13f, M_CURTAIN, glass, panels ? stone : white);
            const float bar = z0 + (g.x + g.y) / 2;  // a thin bar half way up the taller panes
            if (g.y - g.x > 1.2f)
                q.slab(m, u0, u1, bar - .025f, bar + .025f, -.13f, -.08f, M_PLAIN, Color(172, 178, 174));
            z = g.y;
        }
        clad(q, 0, q.L, z, H, panels);
        if (panels)  // years of rain under the parapet
            for (float u = .05f; u < q.L - .15f; u += .11f) {
                const float r = hash2(int(u * 50), int(q.a.x * 10), 5), e = hash2(int(u * 1.3f), int(q.a.x * 10), 6),
                            l = .12f + (.35f + 1.2f * e) * r * r;
                q.rect(m, u, std::min(q.L, u + .05f + .1f * r), z0 + H - .16f - l, z0 + H - .16f, .006f, M_PLASTER,
                       mix(stone, grime, .25f + .6f * e));
            }
        q.slab(m, 0, q.L, z0 + H - .16f, z0 + H, 0, .04f, M_PLASTER, panels ? grime : white);
    };
    // horizontal sheets of dark metal
    auto sheets = [&](const Wall& q, float z, float t) {
        q.rect(m, 0, q.L, z, t, 0, M_METAL, metal);
        for (float v = z + .45f; v < t - .1f; v += .45f)
            q.rect(m, 0, q.L, v, v + .025f, .004f, M_PLAIN, Color(44, 46, 48));
    };
    const Ring& r = b.fp;
    const float top = z0 + H + 1.15f;
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        if (q.L < .02f) continue;
        const vec2 c = q.at(q.L / 2);
        const bool north = dot(q.n, SOUTH) < -.9f, east = dot(q.n, EAST) > .9f;
        if (c.y > -49.2f) {  // stairs behind glass, then the dark block at the north end
            if (north && std::fabs(q.L - 5.2f) < .5f) {
                q.rect(m, 0, q.L, lo - .8f, z0 + H, 0, M_CURTAIN, Color(104, 138, 134, 60));
                for (float z = .9f; z < H; z += 1.1f)
                    q.slab(m, 0, q.L, z0 + z - .03f, z0 + z + .03f, 0, .05f, M_PLAIN, Color(120, 124, 124));
                continue;
            }
            sheets(q, lo - .8f, top);
        } else if (c.y < -104.2f && c.x > -27.3f) {  // the pavilion at the south end, tall slits towards the avenue
            sheets(q, lo - .8f, top);
            if (east && q.L > 6)
                for (float u : {q.L * .3f, q.L * .62f}) {
                    q.slab(m, u, u + 1.1f, z0 + .4f, top - .9f, 0, .03f, M_PLASTER, white);
                    q.slab(m, u + .32f, u + .78f, z0 + .6f, top - 1.2f, .03f, .04f, M_SOLAR, Color(20, 26, 26));
                }
            if (north && q.L > 2) q.slab(m, .35f, q.L - .5f, z0 - .2f, top - .75f, 0, .04f, M_PLASTER, white);
        } else if (c.x > -47.2f && c.y > -64 && c.y < -48.4f) banded(q, 0, q.L > 9 ? 10.2f : q.L, wing, false);
        else if (north && q.L > 20 && c.x > -40) banded(q, 3.2f, q.L, office, true);  // towards the square
        else if (east && q.L > 12 && c.x < -46) banded(q, .6f, q.L, {{6.6f, 8.2f}}, true);
        else if (c.x > -54 && c.x < -49.5f && c.y > -92.1f && c.y < -84) {  // the corner: one tall window
            const float u = q.L / 2;
            banded(q, u - 1.3f, u + 1.3f, {{6.7f, 9.2f}}, true);
        } else if (q.L < 3.5f) {
            q.rect(m, 0, q.L, lo - .8f, z0, 0, M_PLASTER, stone.scale(.84f));
            clad(q, 0, q.L, 0, H, true);
        } else banded(q, .8f, q.L - .8f, office, true);
    }
    flatRoof(m, r, z0 + H - .45f, .45f, stone, roof);
    for (int k = 0; k < 2; k++) {  // the metal ends stand a little taller
        const Ring cut = k ? Ring{{-22.2f, -103.8f}, {-14, -101.3f}, {-18, -121}, {-30, -121}, {-26.7f, -112}}
                           : Ring{{-36.0f, -48.6f}, {-39.7f, -40}, {-45.1f, -38.5f}, {-51.0f, -40.5f}, {-55.9f, -48}};
        Ring head;
        float best = 0;
        for (auto& q : toPolys(intersect({toPath(r)}, {toPath(cut)})))
            if (areaOf(q.outer) > best) best = areaOf(q.outer), head = q.outer;
        if (head.size() < 3) continue;
        makeCCW(head);
        walls(m, head, z0 + H - .5f, top, M_METAL, metal);
        flatRoof(m, head, top - .25f, .25f, metal, metal.scale(1.15f));
    }
    for (vec2 p : {vec2(-56.7f, -78), vec2(-42.7f, -101), vec2(-32.7f, -104)})
        m.box(p, EAST, 1.7f, 1.1f, z0 + H - .5f, z0 + H + .75f, M_METAL, Color(196, 198, 196));
    m.box({-55.2f, -90.4f}, normalize(vec2(-3.6f, 7.3f)), 4.1f, 2.2f, z0 + H - .5f, z0 + H + 1.f, M_PLASTER, stone);
    m.tube(toWorld({-55.2f, -90.4f}, z0 + H), toWorld({-55.2f, -90.4f}, z0 + H + 8.5f), .035f, .015f, 6, M_STEEL,
           Color(150, 152, 152));
    for (vec2 p : {vec2(-41.2f, -62.3f), vec2(-40, -58.2f), vec2(-39, -54.7f), vec2(-37.9f, -51.1f)}) {  // roof lights
        const vec3 a = toWorld(p, z0 + H), t = toWorld(p + EAST * .75f, z0 + H + .42f);
        m.tube(a, t, .018f, .018f, 5, M_PLAIN, Color(60, 62, 62));
        m.box(p + EAST * .85f, EAST, .16f, .11f, z0 + H + .36f, z0 + H + .46f, M_PLAIN, Color(60, 62, 62), true, true);
    }

    // ---- the entrance hall: steps, a wide opening, a white wall with three small windows, all under one thin white
    // slab
    const vec2 A(-49.6f, -92.1f), B(-40.4f, -65.4f), C(-47.7f, -64.8f), D(-53.7f, -84.7f), E(-50.1f, -92);
    const Wall q(A, B);
    const float floor = z0 + 1.7f, under = z0 + 4.55f, slab = .33f, in0 = .5f, in1 = 11.4f, deep = 2.4f;
    // the opening
    q.rect(m, in0, in1, floor, under, -deep, M_CURTAIN, Color(64, 74, 74, 110));
    for (float u = in0 + 1.9f; u < in1 - .5f; u += 2.2f)
        q.slab(m, u - .05f, u + .05f, floor, under, -deep, -deep + .12f, M_METAL, metal);
    q.slab(m, in0, in1, floor + 2.3f, floor + 2.36f, -deep, -deep + .1f, M_METAL, metal);
    m.quad(q.P(in0, floor, 0), q.P(in1, floor, 0), q.P(in1, floor, -deep), q.P(in0, floor, -deep), {0, 1, 0}, M_GRANITE,
           stone, {0, 0}, {in1 - in0, deep});
    for (int k = 0; k < 2; k++) {
        const float u = k ? in1 : in0;
        const Wall e = k ? Wall(q.at(u), q.at(u, -deep)) : Wall(q.at(u, -deep), q.at(u));
        e.rect(m, 0, deep, floor, under, 0, M_PLASTER, k ? white : Color(116, 62, 48));
    }
    for (float u : {in0 + 3.9f, in0 + 7.6f})
        m.tube(q.P(u, floor, -.6f), q.P(u, under, -.6f), .13f, .13f, 14, M_PLAIN, Color(150, 154, 154));
    steps(m, q.at((in0 + in1) / 2), q.d, q.n, (in1 - in0) / 2 + .1f, floor, w.floorAt(q.at(5.9f, 4.2f)) + .01f, .34f);
    railing(m, q.P(in0 - .1f, floor, .05f), q.P(in0 - .1f, z0 + .1f, 3.6f), .95f, Color(150, 154, 154));
    // the white wall and the glass above it
    std::vector<Open> holes;
    for (float t : {.527f, .703f, .886f})
        holes.push_back({t * q.L - .42f, t * q.L + .42f, z0 + 1.7f, z0 + 3.f, OK::Void, false, 0, 0});
    const Wall front = part(q, in1, q.L);
    for (auto& h : holes) h.u0 -= in1, h.u1 -= in1;
    front.rect(m, 0, front.L, lo - .8f, z0, 0, M_PLASTER, white.scale(.9f));
    pierce(m, front, z0, z0 + 3.8f, holes, M_PLASTER, white);
    for (auto& h : holes) recess(m, front, h.u0, h.u1, h.z0, h.z1, .3f, M_SOLAR, Color(16, 19, 20), white);
    m.quad(front.P(0, z0 + 3.8f, 0), front.P(front.L, z0 + 3.8f, 0), front.P(front.L, z0 + 3.8f, -.5f),
           front.P(0, z0 + 3.8f, -.5f), {0, 1, 0}, M_PLASTER, white, {0, 0}, {front.L, .5f});
    front.rect(m, 0, front.L, z0 + 3.8f, under, -.5f, M_CURTAIN, Color(92, 122, 118, 80));
    const Wall side(B, C);
    side.rect(m, 0, side.L, lo - .8f, under, -.02f, M_CURTAIN, Color(128, 166, 158, 65));
    {  // the name on the wall, letters far apart
        const std::vector<Letter> text = letterShapes("Município de Vila Verde", "TownSignSerif.ttf");
        const float h = .3f, from = .5f * q.L, to = .935f * q.L;
        if (!text.empty()) {
            const float gap = (to - from - text.back().to * h) / float(text.size() - 1);
            for (size_t k = 0; k < text.size(); k++)
                for (auto& p : text[k].shape) {
                    Ring v;
                    std::vector<uint32_t> ix;
                    triangulate(p, v, ix);
                    const uint32_t f = uint32_t(m.v.size());
                    for (vec2 a : v)
                        m.vert(q.P(from + a.x * h + gap * float(k), z0 + 1.05f + a.y * h, .03f), q.N(), M_METAL, a.x,
                               a.y, Color(92, 90, 86));
                    for (uint32_t i : ix) m.i.push_back(f + i);
                }
        }
    }
    // the slab over everything
    Ring cover = {q.at(-.5f, 1.4f), q.at(q.L + .35f, 1.4f), C, D, E};
    makeCCW(cover);
    walls(m, cover, under, under + slab, M_PLASTER, white);
    flatRoof(m, cover, under + slab, 0, white, Color(150, 150, 146));
    {
        Poly p;
        p.outer = cover;
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        const uint32_t f = uint32_t(m.v.size());
        for (vec2 a : v) m.vert(toWorld(a, under), {0, -1, 0}, M_PLASTER, a.x, a.y, white);
        for (size_t i = 0; i + 2 < ix.size(); i += 3) m.tri(f + ix[i], f + ix[i + 2], f + ix[i + 1]);
    }
}

// ---------------------------------------------------------------- the old manor across the avenue: a tower of rubble
// granite with an arched porch at its corner, and a long wing of two storeys with green doors and small panes
void meshManor(const World& w, const Building& b, Mesh& m) {
    const Color rough(242, 228, 203), frame(208, 194, 166), green(58, 98, 78), teal(58, 112, 116), gutter(54, 88, 74);
    const OBB o = orientedBox(b.fp);
    vec2 u = o.hu > o.hv ? o.u : o.v;
    if (u.y < 0) u = -u;
    const float L = std::max(o.hu, o.hv), h = 4.6f, back = .65f;
    const vec2 v = perpL(u), tc = o.c + u * (L - h), wc = o.c - u * h - v * back;  // v points to the avenue
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float z0 = std::max(w.ter.at(tc + v * (h + .6f)), w.ter.at(wc + v * (h + .6f))) + .2f, F = 3.45f;
    Trim t;
    t.w = .22f;
    t.out = .02f;
    t.col = frame;
    t.depth = .3f;
    t.reveal = frame;
    t.door = green;
    t.frame = green;
    // painted bars that part a window into small panes
    auto bars = [&](const Wall& q, const Open& k, int nx, int ny) {
        const float d = -t.depth + .05f;
        for (int i = 1; i < nx; i++) {
            const float x = lerp(k.u0, k.u1, float(i) / float(nx));
            q.slab(m, x - .016f, x + .016f, k.z0 + .05f, k.z1 - .04f, d - .03f, d, M_PLAIN, green);
        }
        for (int i = 1; i < ny; i++) {
            const float z = lerp(k.z0, k.z1, float(i) / float(ny)), r = i == ny / 2 ? .03f : .016f;
            q.slab(m, k.u0 + .03f, k.u1 - .03f, z - r, z + r, d - .03f, d, M_PLAIN, green);
        }
        for (int i = 0; i < 2; i++) {
            const float x = i ? k.u1 - .035f : k.u0 + .035f;
            q.slab(m, x - .035f, x + .035f, k.z0, k.z1, d - .03f, d + .01f, M_PLAIN, green);
        }
    };
    const auto tower = rectRing(tc, u, h, h), wing = rectRing(wc, u, L - h, h - .15f);
    const uint32_t seed = uint32_t(b.seed);
    for (int k = 0; k < 2; k++) {
        const Ring& r = k ? wing : tower;
        const int floors = k ? 2 : 3;
        const float top = z0 + F * float(floors);
        for (size_t i = 0; i < 4; i++) {
            const Wall q(r[i], r[(i + 1) % 4]);
            const bool west = dot(q.n, v) > .9f, joint = dot(q.n, u) * (k ? 1.f : -1.f) > .9f;
            if (k && joint) continue;
            q.rect(m, 0, q.L, lo - .7f, z0, 0, M_RUBBLE, rough.scale(.9f));
            std::vector<Open> at;
            auto window = [&](float x, float z, float wd, float ht, bool arch = false) {
                at.push_back({x - wd / 2, x + wd / 2, z0 + z, z0 + z + ht, OK::Window, arch, 0, 0});
            };
            if (west && k) {  // the wing towards the avenue
                for (float x : {.08f, .21f, .36f, .48f, .71f, .88f}) window(x * q.L, F + 1.f, 1.02f, 1.35f);
                for (float x : {.075f, .49f, .73f}) window(x * q.L, .95f, x > .7f ? 1.35f : 1.05f, 1.3f);
                for (float x : {.2f, .36f, .905f})
                    at.push_back({x * q.L - (x > .8f ? .68f : .5f), x * q.L + (x > .8f ? .68f : .5f), z0 + .02f,
                                  z0 + 2.45f, OK::Door, false, 0, 0});
            } else if (west) {
                window(3.5f, 4.15f, 1.f, 1.85f, true);
                window(7.35f, 5.7f, .62f, .68f);
                window(2.3f, 7.75f, 1.02f, 1.5f);
                window(7.2f, 7.75f, 1.02f, 1.5f);
                at.push_back({2.4f, 3.45f, z0 + .02f, z0 + 2.65f, OK::Door, false, 0, 0});
            } else if (joint) window(q.L * .5f, 7.6f, 1.02f, 1.5f);
            else
                for (int f = 0; f < floors; f++) {
                    const int n = k ? std::max(1, int(q.L / 3.1f)) : 2;
                    for (int j = 0; j < n; j++)
                        window(q.L * (float(j) + .5f) / float(n), F * float(f) + 1.f, 1.f, 1.4f);
                }
            const bool niche = west && !k;
            std::vector<Open> cut = at;
            if (niche) cut.push_back({5.95f, 7.7f, z0 + 1.5f, z0 + 4.05f, OK::Void, true, 0, 0});
            const bool porch = joint && !k;  // the part of the tower that stands out past the wing
            const float pu = dot(q.d, v) > 0 ? q.L - .72f : .72f;
            if (porch) cut.push_back({pu - .42f, pu + .42f, z0 + 2.2f, z0 + 4.45f, OK::Void, true, 0, 0});
            pierce(m, q, z0, top, cut, M_RUBBLE, rough);
            for (auto& e : at) {
                Trim s = t;
                if (niche && e.kind == OK::Door) s.door = teal;
                e.h = seed + uint32_t(e.u0 * 97) + uint32_t(i * 13);
                dress(m, q, e, s);
                if (e.kind == OK::Window) bars(q, e, e.u1 - e.u0 > .8f ? 6 : 3, e.z1 - e.z0 > 1 ? 6 : 3);
            }
            if (niche) {  // a niche with a tablet under it
                Trim s = t;
                s.reveal = Color(206, 194, 176);
                q.rect(m, 5.9f, 7.75f, z0 + 1.45f, z0 + 4.1f, -.62f, M_PLASTER, Color(198, 188, 172));
                for (float x : {5.95f, 7.7f})
                    m.quad(q.P(x, z0 + 1.5f, 0), q.P(x, z0 + 1.5f, -.62f), q.P(x, z0 + 3.9f, -.62f),
                           q.P(x, z0 + 3.9f, 0), x < 6 ? q.D() : -q.D(), M_GRANITE, frame, {0, 0}, {.62f, 2.4f});
                lunette(m, q, 6.825f, z0 + 3.18f, 1.08f, 1.08f, 0, .03f, M_GRANITE, frame, .875f);
                q.slab(m, 5.75f, 7.9f, z0 + 1.32f, z0 + 1.5f, -.6f, .12f, M_GRANITE, frame);
                q.slab(m, 6.05f, 7.6f, z0 + .62f, z0 + 1.24f, 0, .05f, M_GRANITE, frame);
                q.slab(m, 6.2f, 7.45f, z0 + .74f, z0 + 1.12f, .05f, .07f, M_GRANITE, Color(196, 184, 160));
            }
            if (porch) {  // the way in at the head of the stairs
                q.rect(m, pu - .42f, pu + .42f, z0 + 2.2f, z0 + 4.4f, -.9f, M_PLAIN, Color(24, 22, 20));
                lunette(m, q, pu, z0 + 4.03f, .62f, .62f, 0, .03f, M_GRANITE, frame, .42f);
            }
        }
        // tiles that stand out over the wall, a green gutter
        const float over = k ? .42f : .55f;
        hipRoof(m, r, over, top + .12f, k ? .42f : .5f, 6, Color(186, 122, 88), frame);
        for (size_t i = 0; i < 4; i++) {
            const Wall q(r[i], r[(i + 1) % 4]);
            if (k && dot(q.n, u) > .9f) continue;
            m.tube(q.P(-over, top + .05f, over + .05f), q.P(q.L + over, top + .05f, over + .05f), .045f, .045f, 7,
                   M_PLAIN, gutter);
            q.slab(m, 0, q.L, top - .02f, top + .12f, 0, .16f, M_GRANITE, frame);
            const float rim = top + .12f - over * (k ? .42f : .5f) + .1f;
            eaveTiles(m, q.P(-over, rim, over + .02f), q.P(q.L + over, rim, over + .02f), q.N(), Color(196, 128, 92));
            if (dot(q.n, v) > .9f)
                for (float x : k ? std::vector<float>{q.L * .135f, q.L * .95f} : std::vector<float>{q.L - .5f})
                    m.tube(q.P(x, z0 - .2f, .1f), q.P(x, top + .05f, .1f), .038f, .038f, 7, M_PLAIN, gutter);
        }
        if (!k)
            for (vec2 p : tower) pinnacle(m, mix(p, tc, -.05f), u, top + .2f, .95f);
    }
    // the stairs along the wing, up to the porch; a stone scroll ends their wall
    const Wall q = [&] {
        for (size_t i = 0; i < 4; i++)
            if (Wall e(wing[i], wing[(i + 1) % 4]); dot(e.n, v) > .9f) return e;
        return Wall(wing[0], wing[1]);
    }();
    const float reach = back + .15f + .35f, ground = w.ter.at(q.at(2, 1));
    const int n = 13;
    for (int k = 0; k < n; k++) {
        const float a = .27f * float(n - 1 - k), z = lerp(ground, z0 + 2.2f, float(k + 1) / float(n));
        q.slab(m, a, a + .3f, lo - .4f, z, 0, reach, M_GRANITE, frame);
    }
    for (int s = 0; s < 2; s++) {
        const float d0 = reach + .22f * float(s);
        const vec3 a = q.P(.02f, z0 + 2.75f, d0), e = q.P(3.6f, ground + .52f, d0), f = q.P(3.6f, ground - .3f, d0),
                   g = q.P(.02f, ground - .3f, d0);
        if (s) m.quad(g, f, e, a, q.N(), M_RUBBLE, rough, {0, 0}, {3.5f, 2.6f});
        else m.quad(f, g, a, e, -q.N(), M_RUBBLE, rough, {0, 0}, {3.5f, 2.6f});
    }
    m.quad(q.P(3.62f, ground + .53f, reach + .25f), q.P(3.62f, ground + .53f, reach - .03f),
           q.P(0, z0 + 2.77f, reach - .03f), q.P(0, z0 + 2.77f, reach + .25f), {0, 1, 0}, M_GRANITE, frame, {0, 0},
           {.28f, 4});
    m.tube(q.P(3.72f, ground + .38f, reach - .06f), q.P(3.72f, ground + .38f, reach + .28f), .3f, .3f, 18, M_GRANITE,
           frame, true);
    m.tube(q.P(3.95f, ground + .13f, reach - .04f), q.P(3.95f, ground + .13f, reach + .26f), .16f, .16f, 14, M_GRANITE,
           frame, true);
}

// The music academy, once the jail of the district: yellow panels in a frame of granite, a portal with a round
// pediment, two round windows with iron bars, a coat of arms. The front was read off a street-level picture of 2024
// whose place is known; the left end of the roof comes down lower than the rest.
void meshAcademy(const World& w, const Building&, Mesh& m) {
    const vec2 a(-174.56f, 176.83f), b(-159.33f, 168.84f), in = normalize(vec2(.4647f, .8857f)) * 8.f;
    const Wall q(a, b);
    const float g = w.floorAt(q.at(q.L / 2, 1.2f)), L = q.L;
    const Color stone(196, 190, 176), old(168, 163, 150), yellow(238, 222, 160), cream(230, 224, 208), red(112, 32, 40),
        white(236, 238, 236), glass(34, 38, 44), iron(44, 44, 46), tile(150, 96, 74), wood(96, 72, 56);
    // a flat piece of the front with holes, at some distance before the wall
    auto sheet = [&](const Wall& f, Ring outer, std::vector<Ring> holes, float out, Mat mt, Color c) {
        Poly y;
        makeCCW(outer);
        y.outer = outer;
        for (auto& h : holes) {
            makeCCW(h);
            y.holes.push_back(Ring(h.rbegin(), h.rend()));
        }
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(y, v, ix);
        const uint32_t k = uint32_t(m.v.size());
        for (vec2 p : v) m.vert(f.P(p.x, g + p.y, out), f.N(), mt, p.x, p.y, c);
        for (uint32_t t : ix) m.i.push_back(k + t);
    };
    auto rect = [](float u0, float u1, float z0, float z1) { return Ring{{u0, z0}, {u1, z0}, {u1, z1}, {u0, z1}}; };
    auto round = [](float u, float z, float r, int n = 40) {
        Ring o;
        for (int k = 0; k < n; k++)
            o.push_back(
                {u + r * std::cos(2 * PI * float(k) / float(n)), z + r * std::sin(2 * PI * float(k) / float(n))});
        return o;
    };
    auto lining = [&](const Ring& r, float o0, float o1, Color c) {  // the inner faces of a hole
        for (size_t k = 0; k < r.size(); k++) {
            const vec2 e = r[k], f = r[(k + 1) % r.size()];
            m.quad(q.P(f.x, g + f.y, o1), q.P(e.x, g + e.y, o1), q.P(e.x, g + e.y, o0), q.P(f.x, g + f.y, o0),
                   M_GRANITE, c);
        }
    };
    const Ring left = rect(.62f, 5.81f, .6f, 5.58f), right = rect(10.89f, L - .56f, .6f, 5.78f),
               roundL = round(3.29f, 2.03f, .58f), roundR = round(13.8f, 2.0f, .58f),
               small = rect(13.42f, 14.35f, 4.64f, 5.73f), door = rect(7.2f, 8.58f, .36f, 2.52f),
               middle = rect(7.05f, 8.72f, 4.42f, 5.48f);
    sheet(q, {{-.02f, -.8f}, {L + .02f, -.8f}, {L + .02f, 7.42f}, {3.75f, 7.42f}, {-.02f, 6.2f}},
          {left, right, door, middle}, .045f, M_ASHLAR, stone);
    sheet(q, left, {roundL}, 0, M_PLASTER, yellow);
    sheet(q, right, {roundR, small}, 0, M_PLASTER, yellow);
    for (auto& r : {left, right}) lining(r, 0, .045f, stone);
    for (float u : {3.29f, 13.8f}) {
        const float z = u < 5 ? 2.03f : 2.0f;
        sheet(q, round(u, z, .85f), {round(u, z, .58f)}, .07f, M_GRANITE, old);
        for (int k = 0; k < 40; k++) {
            const float t0 = 2 * PI * float(k) / 40, t1 = 2 * PI * float(k + 1) / 40;
            m.quad(q.P(u + .85f * std::cos(t0), g + z + .85f * std::sin(t0), .07f),
                   q.P(u + .85f * std::cos(t0), g + z + .85f * std::sin(t0), 0),
                   q.P(u + .85f * std::cos(t1), g + z + .85f * std::sin(t1), 0),
                   q.P(u + .85f * std::cos(t1), g + z + .85f * std::sin(t1), .07f), M_GRANITE, old);
        }
        lining(round(u, z, .58f), -.26f, .07f, old);
        disc(m, q, u, g + z, .6f, .6f, -.24f, M_GLASS, glass, 40);
        for (int k = -2; k <= 2; k++) {
            const float d = .19f * float(k), h = std::sqrt(std::max(0.f, .58f * .58f - d * d));
            q.slab(m, u + d - .011f, u + d + .011f, g + z - h, g + z + h, -.03f, -.008f, M_STEEL, iron);
            q.slab(m, u - h, u + h, g + z + d - .011f, g + z + d + .011f, -.035f, -.012f, M_STEEL, iron);
        }
        for (int k = 0; k < 24; k++) {  // stones of the ring
            const float t = 2 * PI * float(k) / 24;
            m.tube(q.P(u + .59f * std::cos(t), g + z + .59f * std::sin(t), .073f),
                   q.P(u + .84f * std::cos(t), g + z + .84f * std::sin(t), .073f), .006f, .006f, 3, M_PLAIN,
                   Color(110, 104, 92));
        }
    }
    auto casement = [&](const Ring& r, int leaves, float frame) {  // white windows
        const float u0 = r[0].x, u1 = r[1].x, z0 = g + r[0].y, z1 = g + r[2].y;
        lining(r, -.2f, .05f, stone);
        q.rect(m, u0, u1, z0, z1, -.17f, M_GLASS, glass);
        for (int k = 0; k < leaves; k++) {
            const float l = lerp(u0, u1, float(k) / float(leaves)), e = lerp(u0, u1, float(k + 1) / float(leaves));
            for (auto& s4 : {std::array<float, 4>{l, l + .06f, z0, z1},
                             {e - .06f, e, z0, z1},
                             {l, e, z0, z0 + .07f},
                             {l, e, z1 - .07f, z1}})
                q.slab(m, s4[0], s4[1], s4[2], s4[3], -.17f, -.11f, M_PLAIN, white);
        }
        if (frame <= 0) return;
        for (auto& s4 : {std::array<float, 4>{u0 - frame, u0, z0 - frame, z1 + frame},
                         {u1, u1 + frame, z0 - frame, z1 + frame},
                         {u0, u1, z0 - frame, z0},
                         {u0, u1, z1, z1 + frame}})
            q.slab(m, s4[0], s4[1], s4[2], s4[3], 0, .06f, M_GRANITE, stone);
    };
    casement(small, 2, .3f);
    casement(middle, 3, 0);
    // the portal: frame, cornice, a round pediment
    lining(door, -.35f, .05f, stone);
    q.slab(m, 6.72f, 7.2f, g + .1f, g + 2.95f, 0, .13f, M_GRANITE, stone);
    q.slab(m, 8.58f, 9.06f, g + .1f, g + 2.95f, 0, .13f, M_GRANITE, stone);
    q.slab(m, 7.2f, 8.58f, g + 2.52f, g + 2.95f, 0, .13f, M_GRANITE, stone);
    q.slab(m, 6.4f, 9.38f, g + 2.95f, g + 3.07f, 0, .24f, M_GRANITE, old);
    q.slab(m, 6.24f, 9.54f, g + 3.07f, g + 3.17f, 0, .36f, M_GRANITE, old);
    lunette(m, q, 7.89f, g + 3.17f, 1.6f, .62f, 0, .16f, M_GRANITE, stone, 0);
    lunette(m, q, 7.89f, g + 3.17f, 1.68f, .72f, 0, .34f, M_GRANITE, old, .84f);
    q.rect(m, 7.2f, 8.58f, g + .36f, g + 2.52f, -.33f, M_STEEL, red);
    for (int k = 0; k < 2; k++)  // two leaves with panes
        for (int c = 0; c < 2; c++)
            for (int r = 0; r < 4; r++) {
                const float u = 7.28f + .67f * float(k) + .29f * float(c), z = g + 1.02f + .36f * float(r);
                q.rect(m, u, u + .25f, z, z + .32f, -.325f, M_GLASS, glass);
            }
    q.slab(m, 7.885f, 7.895f, g + .36f, g + 2.52f, -.33f, -.315f, M_PLAIN, Color(40, 14, 18));
    for (int k = 0; k < 3; k++)
        q.slab(m, 5.2f + .45f * float(k), 10.6f - .45f * float(k), g - .5f, g + .12f * float(k + 1), 0,
               1.35f - .36f * float(k), M_GRANITE, stone.scale(.97f));
    // the coat of arms
    {
        Ring shield = {{2.74f, 5.42f}, {2.74f, 4.8f}};
        for (int k = 0; k <= 10; k++)
            shield.push_back(
                {3.275f - .535f * std::cos(PI * float(k) / 10), 4.8f - .55f * std::sin(PI * float(k) / 10)});
        shield.push_back({3.81f, 5.42f});
        makeCCW(shield);
        sheet(q, shield, {}, .13f, M_GRANITE, old);
        for (size_t k = 0; k < shield.size(); k++) {
            const vec2 e = shield[k], f = shield[(k + 1) % shield.size()];
            m.quad(q.P(e.x, g + e.y, .13f), q.P(e.x, g + e.y, 0), q.P(f.x, g + f.y, 0), q.P(f.x, g + f.y, .13f),
                   M_GRANITE, old);
        }
        for (float x : {-.36f, -.12f, .12f, .36f}) {  // the crown of a town: four towers on a wall
            q.slab(m, 3.275f + x - .085f, 3.275f + x + .085f, g + 5.56f, g + 5.9f, 0, .15f, M_GRANITE, old);
            q.slab(m, 3.275f + x - .028f, 3.275f + x + .028f, g + 5.62f, g + 5.76f, .15f, .152f, M_PLAIN,
                   Color(70, 66, 58));
        }
        q.slab(m, 2.76f, 3.79f, g + 5.42f, g + 5.58f, 0, .15f, M_GRANITE, old);
        q.slab(m, 3.06f, 3.49f, g + 4.66f, g + 5.2f, .13f, .16f, M_GRANITE, stone);  // arms on it are too worn to read
    }
    // ---- the other sides
    const vec2 c = b + in, d = a + in;
    const Wall e(b, c), n(c, d), l(d, a);
    Trim t;
    t.w = .16f;
    t.col = stone;
    t.frame = white;
    t.reveal = stone;
    t.door = red;
    face(m, e, g - .8f, g + 7.4f,
         {{2.2f, 3.15f, g + 4.55f, g + 5.65f},
          {1.5f, 2.1f, g + 1.1f, g + 1.75f},
          {2.35f, 3.25f, g + .1f, g + 2.2f, OK::Door},
          {3.5f, 4.1f, g + 1.1f, g + 1.75f}},
         t, M_PLASTER, cream, 771);
    face(m, l, g - .8f, g + 6.15f, {{2.4f, 3.35f, g + 1.3f, g + 2.6f}, {5, 5.95f, g + 1.3f, g + 2.6f}}, t, M_PLASTER,
         cream, 772);
    n.rect(m, 0, L, g - .8f, g + 7.4f, 0, M_PLASTER, cream);
    for (const Wall* k : {&e, &l}) {
        k->slab(m, 0, k->L, g - .8f, g + .5f, 0, .04f, M_GRANITE, stone);
        k->slab(m, k == &e ? 0.f : k->L - .5f, k == &e ? .5f : k->L, g, g + (k == &e ? 7.4f : 6.15f), 0, .045f,
                M_ASHLAR, stone);
    }
    // ---- cornice and roof
    q.slab(m, 3.75f, L + .1f, g + 7.18f, g + 7.42f, 0, .16f, M_GRANITE, old);
    e.slab(m, 0, e.L, g + 7.22f, g + 7.42f, 0, .1f, M_GRANITE, old);
    const vec2 k0 = q.at(3.75f), k1 = k0 + in;
    hipRoof(m, {k0, b, c, k1}, .62f, g + 7.7f, .44f, 9, tile, wood);
    eaveTiles(m, q.P(3.2f, g + 7.52f, .64f), q.P(L + .62f, g + 7.52f, .64f), q.N(), tile);
    eaveTiles(m, e.P(-.62f, g + 7.52f, .64f), e.P(e.L + .62f, g + 7.52f, .64f), e.N(), tile);
    {  // the lower slope over the left end
        const float u0 = -.6f, u1 = 3.78f, z0 = g + 6.12f, z1 = g + 7.5f, T = .16f;
        const vec2 back = in + normalize(in) * .6f;
        auto P = [&](float u, float v, float z) {
            return toWorld(q.at(u, .62f) + (back + normalize(in) * .62f) * v, z);
        };
        const vec3 N = normalize(cross(P(u1, 0, z1) - P(u0, 0, z0), P(u0, 1, z0) - P(u0, 0, z0)));
        const vec3 up = N.y < 0 ? -N : N;
        m.quad(P(u0, 0, z0 + T), P(u1, 0, z1 + T), P(u1, 1, z1 + T), P(u0, 1, z0 + T), up, M_TILE, tile, {0, 0},
               {4.4f, 9});
        m.quad(P(u0, 1, z0), P(u1, 1, z1), P(u1, 0, z1), P(u0, 0, z0), -up, M_WOOD, wood, {0, 0}, {4.4f, 9});
        m.quad(P(u0, 0, z0), P(u1, 0, z1), P(u1, 0, z1 + T), P(u0, 0, z0 + T), q.N(), M_PLASTER, tile.scale(.8f),
               {0, 0}, {4.4f, T});
        m.quad(P(u0, 1, z0), P(u0, 0, z0), P(u0, 0, z0 + T), P(u0, 1, z0 + T), l.N(), M_PLASTER, tile.scale(.8f),
               {0, 0}, {9, T});
        eaveTiles(m, P(u0, 1, z0 + T * .6f), P(u0, 0, z0 + T * .6f), l.N(), tile);
        const vec2 y0 = q.at(0) + in, y1 = q.at(3.75f) + in;
        m.quad(toWorld(y1, g + 6), toWorld(y0, g + 6), toWorld(y0, g + 6.2f), toWorld(y1, g + 7.45f), n.N(), M_PLASTER,
               cream, {0, 0}, {3.75f, 1.2f});
    }
    for (float u : {.12f, L - .12f}) downpipe(m, q, u, g, g + (u < 1 ? 6.1f : 7.4f));
}

}  // namespace vv
