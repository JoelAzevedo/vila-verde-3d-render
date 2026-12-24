// The civic centre: library, court, town hall, stone manor and the paved squares between them. The outlines come from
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
static void tilePicture(Mesh& m, const Wall& q, float u, float z, float wide, float high) {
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
static void wallLantern(Mesh& m, const Wall& q, float u, float z) {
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

// ---------------------------------------------------------------- the library, in the former town hall. Its front
// looks north over the square: a granite centre with three arches, one long balcony and the arms in a round gable.
// Heights and places of the openings were measured on two pictures of June 2026 (one of the front, one of the east
// side); P is the pavement at its foot.
void meshLibrary(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float P = hi + .05f, z0 = P + .6f, z1 = P + 5.15f, z2 = P + 9.25f, H = 3.95f;
    const Ring& r = b.fp;
    const Color st(204, 184, 152), dk(178, 162, 136), green(28, 52, 42);
    Trim t;
    t.w = .23f;
    t.out = .06f;
    t.col = st;
    t.depth = .22f;
    t.reveal = st;
    t.door = Color(74, 50, 36);
    t.pane = 3;
    for (size_t i = 0; i < r.size(); i++) {
        Wall q(r[i], r[(i + 1) % r.size()]);
        const bool north = dot(q.n, SOUTH) < -.9f, south = dot(q.n, SOUTH) > .9f, east = dot(q.n, EAST) > .9f;
        const float c = q.L / 2;
        const uint32_t seed = uint32_t(i * 911 + 5);
        q.rect(m, 0, q.L, lo - .6f, P - .05f, 0, M_GRANITE, dk);
        q.slab(m, 0, q.L, P - .3f, z0, 0, .07f, M_GRANITE, dk.scale(.96f));
        for (float u = 1.4f; u < q.L; u += 1.55f)
            q.slab(m, u - .004f, u + .004f, P - .2f, z0 - .01f, .07f, .073f, M_PLAIN, Color(92, 82, 66));
        auto windows = [&](const Wall& e, const std::vector<float>& at) {
            std::vector<Open> g, u;
            for (float x : at) {
                g.push_back({x - .515f, x + .515f, P + 1.5f, P + 3.86f, OK::Window, false, 0, 0});
                u.push_back({x - .515f, x + .515f, P + 6.62f, P + 8.92f, OK::Window, false, 0, 0});
            }
            face(m, e, z0, z1, g, t, M_PLASTER, WHITE, seed);
            face(m, e, z1, z2, u, t, M_PLASTER, WHITE, seed + 7);
            for (auto& k : g) sashes(m, e, k.u0, k.u1, k.z0, k.z1, .42f, green, false);
            for (auto& k : u) sashes(m, e, k.u0, k.u1, k.z0, k.z1, 0, green, false);
            if (north)
                for (float x : at)
                    for (float z : {P + 4.09f, P + 9.15f}) {
                        e.slab(m, x - .85f, x + .85f, z - .13f, z - .02f, 0, .075f, M_GRANITE,
                               st);  // ears and a small cornice
                        e.slab(m, x - .9f, x + .9f, z - .02f, z + .09f, 0, .19f, M_GRANITE, st.scale(.95f));
                    }
        };
        if (!north) {
            const int n = south ? 7 : 8;
            std::vector<float> at;
            for (int k = 0; k < n; k++) at.push_back(2.8f + (q.L - 5.6f) * float(k) / float(n - 1));
            windows(q, at);
            for (float u : {1.45f, q.L * .63f, q.L - 1.05f}) downpipe(m, q, u, P + .05f, z2);
            if (east) {  // tile picture between the middle windows
                const float u = at[3] + 1.33f;
                q.slab(m, u - .7f, u + .7f, P + 4.12f, P + 5.02f, 0, .03f, M_PLASTER, Color(232, 236, 240));
                tilePicture(m, q, u, P + 4.57f, 1.36f, .88f);
                const float k = 2.2f;  // box of the electricity company
                q.slab(m, k, k + .62f, P, P + 1.02f, 0, .26f, M_CONCRETE, Color(196, 190, 180));
                q.slab(m, k - .03f, k + .65f, P + 1.02f, P + 1.08f, 0, .3f, M_CONCRETE, Color(184, 178, 168));
                wallLantern(m, q, .35f, P + 4.75f);
            }
        } else {
            Wall a = part(q, 0, c - H), e = part(q, c + H, q.L), k = part(q, c - H, c + H, .28f);
            windows(a, {2.6f, 5.65f});
            windows(e, {e.L - 5.65f, e.L - 2.6f});
            Wall(q.at(c - H), q.at(c - H, .28f)).rect(m, 0, .28f, lo - .6f, z2, 0, M_GRANITE, st);
            Wall(q.at(c + H, .28f), q.at(c + H)).rect(m, 0, .28f, lo - .6f, z2, 0, M_GRANITE, st);
            k.rect(m, 0, H - .8f, lo - .6f, z0, 0, M_GRANITE, dk);
            k.rect(m, H + .8f, k.L, lo - .6f, z0, 0, M_GRANITE, dk);
            Trim s = t;
            s.w = .2f;
            const std::vector<Open> low = {{H - 2.95f, H - 1.65f, z0 + .45f, P + 4.4f, OK::Arch, true, 0, 0},
                                           {H - .8f, H + .8f, z0, P + 4.62f, OK::Void, true, 0, 0},
                                           {H + 1.65f, H + 2.95f, z0 + .45f, P + 4.4f, OK::Arch, true, 0, 0}},
                                    high = {{H - 2.92f, H - 1.68f, z1 + .3f, z2 - .32f, OK::French, true, 0, 0},
                                            {H - .66f, H + .66f, z1 + .3f, z2 - .2f, OK::French, true, 0, 0},
                                            {H + 1.68f, H + 2.92f, z1 + .3f, z2 - .32f, OK::French, true, 0, 0}};
            face(m, k, z0, z1, low, s, M_GRANITE, st, seed);
            face(m, k, z1, z2, high, s, M_GRANITE, st, seed + 9);
            sashes(m, k, low[0].u0, low[0].u1, low[0].z0, low[0].z1, .5f, green, true);
            sashes(m, k, low[2].u0, low[2].u1, low[2].z0, low[2].z1, .5f, green, true);
            for (auto& o : high) sashes(m, k, o.u0, o.u1, o.z0, o.z1, .55f, green, true);
            for (float u : {0.f, k.L - .5f}) k.slab(m, u, u + .5f, P - .2f, z2, 0, .1f, M_GRANITE, st);
            for (float u : {H - 1.36f, H + 1.0f}) {
                k.slab(m, u, u + .36f, z0, z1 - .7f, 0, .08f, M_GRANITE, st);
                k.slab(m, u, u + .36f, z1 + .3f, z2, 0, .08f, M_GRANITE, st);
            }
            for (float u = .55f; u < k.L; u += (k.L - 1.1f) / 6) {  // brackets under the balcony
                k.slab(m, u - .11f, u + .11f, z1 - .5f, z1 - .02f, 0, .3f, M_GRANITE, st);
                k.slab(m, u - .11f, u + .11f, z1 - .28f, z1 - .02f, .3f, .72f, M_GRANITE, st.scale(.97f));
            }
            ironBalcony(m, k, .1f, k.L - .1f, z1 + .2f, 1.0f, st);
            // round gable with the arms of the municipality
            const float zg = z2 + .85f;
            k.slab(m, -.05f, k.L + .05f, zg - .02f, zg + .3f, -.45f, .2f, M_GRANITE, dk);
            lunette(m, k, H, zg + .28f, 3.4f, 2.6f, -.35f, .06f, M_GRANITE, dk);
            lunette(m, k, H, zg + .28f, 3.52f, 2.72f, -.4f, .2f, M_GRANITE, dk.scale(.95f), .89f);
            arms(m, part(k, 0, k.L, .06f), H, zg + .42f, 1.42f);
            for (int s2 = -1; s2 <= 1; s2 += 2) {  // scrolls at its foot
                disc(m, k, H + 2.1f * float(s2), zg + .85f, .42f, .42f, .12f, M_GRANITE, dk, 18);
                disc(m, k, H + 2.1f * float(s2), zg + .85f, .26f, .26f, .16f, M_GRANITE, st, 14);
                pinnacle(m, k.at(H + (H - .1f) * float(s2), -.12f), q.d, zg + .3f, .8f);
            }
            {  // the way in goes down to the pavement: four steps inside, the leaves folded back
                const float deep = 1.9f;
                const Color shade(120, 108, 90), wood(82, 54, 40);
                for (float u : {H - .8f, H + .8f}) {
                    const Wall j = u < H ? Wall(k.at(u), k.at(u, -deep)) : Wall(k.at(u, -deep), k.at(u));
                    j.rect(m, 0, deep, P - .1f, P + 3.82f, 0, M_GRANITE, shade);
                    j.rect(m, u < H ? .35f : deep - 1.25f, u < H ? 1.25f : deep - .35f, P + .62f, P + 3.7f, .04f,
                           M_DOOR, wood.withA(255));
                }
                for (int n = 0; n < 4; n++)
                    m.box(k.at(H, -.45f - .3f * float(n) - .5f), q.d, .8f, .5f, P - .2f, P + .15f * float(n + 1),
                          M_GRANITE, st.scale(.7f));
                k.rect(m, H - .8f, H + .8f, P, P + 4.62f, -deep, M_PLAIN, Color(34, 30, 28));
            }
            for (float u : {c - H - .45f, c + H + .45f}) wallLantern(m, q, u, P + 4.6f);
        }
    }
    // corner piers in courses, string course, cornice in three steps, round tiles along its edge
    quoins(m, r, P - .25f, z2, .82f, .09f);
    quoins(m, r, P - .28f, z0 + .28f, .86f, .16f);
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        for (float z = z0 + .75f; z < z2 - .2f; z += .52f)
            for (float u : {-.09f, q.L - .82f})
                q.slab(m, u, u + .91f, z, z + .008f, .09f, .093f, M_PLAIN, Color(96, 86, 68));
    }
    auto ledge = [&](float z, float h, float out, Color c) { band(m, r, z, z + h, out, c); };
    ledge(z1, .1f, .1f, st);
    ledge(z1 + .1f, .12f, .13f, st);
    ledge(z1 + .22f, .08f, .18f, st.scale(.95f));
    ledge(z2 - .05f, .25f, .1f, st);
    ledge(z2 + .2f, .2f, .2f, st.scale(.97f));
    ledge(z2 + .4f, .22f, .34f, st);
    ledge(z2 + .62f, .23f, .5f, dk);
    const float pitch = .42f, eave = z2 + .87f + .5f * pitch;
    hipRoof(m, r, .5f, eave, pitch, 9, TILES, dk);
    for (size_t i = 0; i < r.size(); i++) {
        const Wall q(r[i], r[(i + 1) % r.size()]);
        if (dot(q.n, SOUTH) < -.9f) {  // the round gable stands before the middle of the front
            eaveTiles(m, q.P(-.5f, z2 + .92f, .56f), q.P(q.L / 2 - H - .1f, z2 + .92f, .56f), q.N(), TILES, .21f);
            eaveTiles(m, q.P(q.L / 2 + H + .1f, z2 + .92f, .56f), q.P(q.L + .5f, z2 + .92f, .56f), q.N(), TILES, .21f);
        } else eaveTiles(m, q.P(-.5f, z2 + .92f, .56f), q.P(q.L + .5f, z2 + .92f, .56f), q.N(), TILES, .21f);
    }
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

// ---------------------------------------------------------------- the court: long white front with small iron
// balconies, dark roofs, a taller north block with obelisks and an open gallery beside it
void meshCourt(const World& w, const Building& b, Mesh& m) {
    const Color dark(116, 102, 96);
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const Wall E(vec2(-20.7f, 19.5f),
                 vec2(-8.1f, 61.9f));  // from the south end to the north corner, seen from the square
    const float z0 = std::max(w.ter.at(E.at(12, 1)), w.ter.at(E.at(36, 1))) + .35f, z1 = z0 + 4.3f, z2 = z1 + 4.3f,
                D = 17.3f, S = 35.9f, z3 = z2 + 1.35f;
    const Ring& r = b.fp;
    const Wall N = wallNear(r, {-16.4f, 64.4f}), G = wallNear(r, {-34.9f, 63.6f});
    Trim t;
    t.w = .2f;
    t.out = .05f;
    t.col = GRANITE;
    t.depth = .28f;
    t.reveal = WHITE;
    t.door = Color(64, 44, 34);
    for (size_t i = 0; i < r.size(); i++) {
        Wall q(r[i], r[(i + 1) % r.size()]);
        const uint32_t seed = uint32_t(i * 577 + 3);
        q.rect(m, 0, q.L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
        q.slab(m, 0, q.L, z0, z0 + .6f, 0, .06f, M_ASHLAR, GRANITE);
        if (length(q.a - E.a) < 2 && q.L > 40) {  // the front
            const float P = 19.6f;
            std::vector<Open> g, u;
            for (int k = 0; k < 11; k++) {
                float x = 2.1f + 3.12f * float(k);
                if (std::fabs(x - P) < 2.9f || x > S - 1.6f) continue;
                g.push_back({x - .6f, x + .6f, z0 + 1.15f, z0 + 3.35f, OK::Window, false, 0, 0});
                u.push_back({x - .6f, x + .6f, z1 + .06f, z1 + 2.85f, OK::French, false, 0, 0});
            }
            Open door{P - 1.35f, P + 1.35f, z0 + .02f, z0 + 3.5f, OK::Door, false, 0, 0},
                over{P - 1.35f, P + 1.35f, z1 + .1f, z1 + 2.9f, OK::Window, false, 0, 0};
            std::vector<Open> g2 = g, u2 = u;
            g2.push_back(door);
            u2.push_back(over);
            face(m, q, z0, z1, g2, t, M_PLASTER, WHITE, seed);
            face(m, q, z1, z2, u2, t, M_PLASTER, WHITE, seed + 9);
            for (auto& k : g) sashes(m, q, k.u0, k.u1, k.z0, k.z1, 0, Color(222, 222, 216), false);
            for (auto& k : u) sashes(m, q, k.u0, k.u1, k.z0, k.z1, .55f, Color(222, 222, 216), false);
            for (auto& k : g)  // window grilles
                m.quad(q.P(k.u0, k.z0, .03f), q.P(k.u1, k.z0, .03f), q.P(k.u1, k.z1, .03f), q.P(k.u0, k.z1, .03f),
                       q.N(), M_RAIL, IRON, {0, 0}, {k.u1 - k.u0, 1});
            for (auto& k : u) {
                ironBalcony(m, q, k.u0 - .3f, k.u1 + .3f, z1 + .02f, .46f, GRANITE);
                q.slab(m, k.u0 - .36f, k.u1 + .36f, k.z1 + .26f, k.z1 + .42f, 0, .24f, M_GRANITE, GRANITE);
            }
            for (float s : {P - 2.15f, P + 1.6f})
                q.slab(m, s, s + .55f, z0 - .3f, z1 + 3.5f, 0, .38f, M_GRANITE, GRANITE);
            q.slab(m, P - 1.6f, P + 1.6f, z0 + 3.6f, z1 + .02f, 0, .3f, M_GRANITE, GRANITE);
            q.slab(m, P - 2.35f, P + 2.35f, z1 + 3.1f, z1 + 3.75f, 0, .52f, M_GRANITE, GRANITE);
            steps(m, q.at(P), q.d, q.n, 2.2f, z0, std::min(z0 - .1f, w.ter.at(q.at(P, 1.2f)) + .02f));
            {  // the blank end wall carries a stone relief
                const float c = (S + q.L) / 2;
                q.slab(m, c - 1.35f, c + 1.35f, z0 + 2.2f, z0 + 7.1f, 0, .1f, M_GRANITE, GRANITE);
                q.slab(m, c - .34f, c + .34f, z0 + 2.7f, z0 + 5.7f, .1f, .26f, M_GRANITE, GRANITE_DK);
                disc(m, q, c, z0 + 6.05f, .3f, .36f, .24f, M_GRANITE, GRANITE_DK, 14);
                q.slab(m, c - 1.f, c + 1.f, z0 + 5.1f, z0 + 5.3f, .1f, .2f, M_GRANITE, GRANITE_DK);
                for (float s : {-.95f, .95f})
                    disc(m, q, c + s, z0 + 4.55f, .27f, .13f, .16f, M_GRANITE, GRANITE_DK, 12);
            }
        } else if (length(q.at(q.L / 2) - N.at(N.L / 2)) < 1) {  // north end: arms above one tall window
            const float c = q.L / 2;
            Open tall{c - .85f, c + .85f, z0 + 1.3f, z0 + 5.6f, OK::Window, false, 0, 0};
            Trim k = t;
            k.w = .38f;
            k.out = .12f;
            face(m, q, z0, z2, {tall}, k, M_PLASTER, WHITE, seed);
            m.quad(q.P(tall.u0, tall.z0, .05f), q.P(tall.u1, tall.z0, .05f), q.P(tall.u1, tall.z1, .05f),
                   q.P(tall.u0, tall.z1, .05f), q.N(), M_RAIL, IRON, {0, 0}, {1.7f, 1});
            arms(m, q, c, z0 + 6.35f, 1.7f);
        } else if (length(q.at(q.L / 2) - G.at(G.L / 2)) < 1) {  // upper gallery on columns
            const float d = 2.3f, zt = z2 - .75f;
            std::vector<Open> g;
            const int n = 5;
            for (int k = 0; k < n; k++) {
                float x = q.L * (float(k) + .5f) / float(n);
                g.push_back({x - .65f, x + .65f, z0 + 1.f, z0 + 3.3f, OK::Window, false, 0, 0});
            }
            face(m, q, z0, z1, g, t, M_PLASTER, WHITE, seed);
            Wall in = part(q, .3f, q.L - .3f, -d);
            std::vector<Open> u;
            for (int k = 0; k < n; k++) {
                float x = in.L * (float(k) + .5f) / float(n);
                u.push_back({x - .65f, x + .65f, z1 + .05f, z1 + 2.6f, OK::French, false, 0, 0});
            }
            face(m, in, z1, zt, u, t, M_PLASTER, WHITE, seed + 5);
            for (int s = 0; s < 2; s++) {
                float x = s ? q.L - .3f : .3f;
                Wall e = s ? Wall(q.at(x), q.at(x, -d)) : Wall(q.at(x, -d), q.at(x));
                e.rect(m, 0, d, z1, zt, 0, M_PLASTER, WHITE);
                q.rect(m, s ? x : 0, s ? q.L : x, z1, zt, 0, M_PLASTER, WHITE);
            }
            m.quad(q.P(0, z1, 0), q.P(q.L, z1, 0), q.P(q.L, z1, -d), q.P(0, z1, -d), {0, 1, 0}, M_SETT,
                   Color(206, 200, 190), {0, 0}, {q.L, d});
            m.quad(q.P(0, zt, -d), q.P(q.L, zt, -d), q.P(q.L, zt, 0), q.P(0, zt, 0), {0, -1, 0}, M_PLASTER, WHITE,
                   {0, 0}, {q.L, d});
            q.rect(m, 0, q.L, zt, z2, 0, M_PLASTER, WHITE);
            q.slab(m, 0, q.L, z1 - .2f, z1 + .02f, 0, .1f, M_GRANITE, GRANITE);
            for (int k = 0; k <= n; k++) {
                float x = .3f + (q.L - .6f) * float(k) / float(n);
                q.slab(m, x - .24f, x + .24f, z1, z1 + .3f, -.44f, .02f, M_GRANITE, GRANITE);
                m.tube(q.P(x, z1 + .3f, -.21f), q.P(x, zt - .25f, -.21f), .19f, .16f, 12, M_GRANITE, GRANITE);
                q.slab(m, x - .26f, x + .26f, zt - .25f, zt, -.47f, .05f, M_GRANITE, GRANITE);
                if (k < n)
                    railing(m, q.P(x + .2f, z1, -.2f), q.P(.3f + (q.L - .6f) * float(k + 1) / float(n) - .2f, z1, -.2f),
                            1.05f, IRON);
            }
        } else {
            const int n = q.L > 5 ? int(q.L / 3.4f) : 0;
            std::vector<Open> g, u;
            for (int k = 0; k < n; k++) {
                float x = q.L * (float(k) + .5f) / float(n);
                g.push_back({x - .6f, x + .6f, z0 + 1.15f, z0 + 3.2f, OK::Window, false, 0, 0});
                u.push_back({x - .6f, x + .6f, z1 + .95f, z1 + 3.f, OK::Window, false, 0, 0});
            }
            face(m, q, z0, z1, g, t, M_PLASTER, WHITE, seed);
            face(m, q, z1, z2, u, t, M_PLASTER, WHITE, seed + 9);
        }
    }
    quoins(m, r, z0, z2, .55f, .06f);
    band(m, r, z2 - .05f, z2 + .22f, .22f);
    // everything south and west of the taller block shares one hipped roof
    Ring low = {E.at(0), E.at(S), E.at(S, -D), G.at(0), G.at(G.L)};
    if (length(G.at(0) - vec2(-26.4f, 61.1f)) > 3) std::swap(low[3], low[4]);
    for (vec2 p :
         {vec2(-47.3f, 52.9f), vec2(-30.3f, 47.9f), vec2(-39.5f, 16.8f), vec2(-24.5f, 12.4f), vec2(-22.2f, 19.9f)})
        low.push_back(p);
    makeCCW(low);
    hipRoof(m, low, .55f, z2 + .22f + .55f * .4f, .4f, 7, dark, WHITE);
    auto rims = [&](const Ring& e, float over, float z) {
        const Ring o = toPolys(inflate({toPath(e)}, over, true))[0].outer;
        for (size_t i = 0; i < o.size(); i++) {
            const Wall q(o[i], o[(i + 1) % o.size()]);
            if (q.L > .6f) eaveTiles(m, q.P(0, z, .02f), q.P(q.L, z, .02f), q.N(), dark);
        }
    };
    rims(low, .55f, z2 + .3f);
    Ring head = {E.at(S), E.at(E.L), E.at(E.L, -D), E.at(S, -D)};
    makeCCW(head);
    walls(m, head, z2, z3, M_PLASTER, WHITE);
    band(m, head, z3 - .05f, z3 + .3f, .3f);
    hipRoof(m, head, .25f, z3 + .3f + .25f * .42f, .42f, 5, dark, WHITE);
    rims(head, .25f, z3 + .38f);
    for (float u : {.9f, 3.2f, N.L - 3.2f, N.L - .9f}) {
        vec2 p = N.at(u, -.1f);
        m.box(p, N.d, .34f, .34f, z3 + .3f, z3 + .85f, M_GRANITE, GRANITE);
        Ring q = rectRing(p, N.d, .24f, .24f), s = rectRing(p, N.d, .13f, .13f);
        for (size_t i = 0; i < 4; i++) {
            size_t j = (i + 1) % 4;
            m.quad(toWorld(q[i], z3 + .85f), toWorld(q[j], z3 + .85f), toWorld(s[j], z3 + 2.7f),
                   toWorld(s[i], z3 + 2.7f), M_GRANITE, GRANITE);
        }
        pyramid(m, p, N.d, .13f, z3 + 2.7f, .3f, M_GRANITE, GRANITE);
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
    m.tube(toWorld({-55.2f, -90.4f}, z0 + H), toWorld({-55.2f, -90.4f}, z0 + H + 8.5f), .035f, .015f, 6, M_METAL,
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
