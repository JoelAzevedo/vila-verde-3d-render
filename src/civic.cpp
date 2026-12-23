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

// ---------------------------------------------------------------- the library, in the former town hall. Its front
// looks north over the square: a granite centre with three arches, one long balcony and the arms in a round gable.
void meshLibrary(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float z0 = hi + .45f, z1 = z0 + 4.7f, z2 = z1 + 4.6f, H = 3.55f;
    const Ring& r = b.fp;
    Trim t;
    t.w = .22f;
    t.out = .06f;
    t.col = GRANITE;
    t.depth = .3f;
    t.reveal = WHITE;
    t.door = Color(74, 50, 36);
    for (size_t i = 0; i < r.size(); i++) {
        Wall q(r[i], r[(i + 1) % r.size()]);
        const bool north = dot(q.n, SOUTH) < -.9f, south = dot(q.n, SOUTH) > .9f, east = dot(q.n, EAST) > .9f;
        const float c = q.L / 2;
        const uint32_t seed = uint32_t(i * 911 + 5);
        q.rect(m, 0, q.L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
        auto windows = [&](const Wall& e, const std::vector<float>& at) {
            std::vector<Open> g, u;
            for (float x : at) {
                g.push_back({x - .575f, x + .575f, z0 + 1.05f, z0 + 3.55f, OK::Window, false, 0, 0});
                u.push_back({x - .575f, x + .575f, z1 + .95f, z1 + 3.2f, OK::Window, false, 0, 0});
            }
            face(m, e, z0, z1, g, t, M_PLASTER, WHITE, seed);
            face(m, e, z1, z2, u, t, M_PLASTER, WHITE, seed + 7);
            if (north)
                for (float x : at)
                    for (float z : {z0 + 3.95f, z1 + 3.6f})
                        e.slab(m, x - .95f, x + .95f, z, z + .16f, 0, .2f, M_GRANITE, GRANITE);
        };
        if (!north) {
            const int n = south ? 7 : 8;
            std::vector<float> at;
            for (int k = 0; k < n; k++) at.push_back(1.95f + (q.L - 3.9f) * k / float(n - 1));
            windows(q, at);
            for (float u : {1.05f, q.L - 1.05f}) downpipe(m, q, u, z0 + .1f, z2);
            if (east) {  // tile picture between the middle windows
                q.slab(m, c - .72f, c + .72f, z0 + 1.7f, z0 + 3.2f, 0, .05f, M_GRANITE, GRANITE);
                q.rect(m, c - .6f, c + .6f, z0 + 1.82f, z0 + 3.08f, .06f, M_AZULEJO, Color(214, 226, 240));
            }
        } else {
            Wall a = part(q, 0, c - H), e = part(q, c + H, q.L), k = part(q, c - H, c + H, .28f);
            windows(a, {2.85f, 5.95f});
            windows(e, {e.L - 5.95f, e.L - 2.85f});
            Wall(q.at(c - H), q.at(c - H, .28f)).rect(m, 0, .28f, lo - .6f, z2, 0, M_GRANITE, GRANITE);
            Wall(q.at(c + H, .28f), q.at(c + H)).rect(m, 0, .28f, lo - .6f, z2, 0, M_GRANITE, GRANITE);
            k.rect(m, 0, k.L, lo - .6f, z0, 0, M_GRANITE, GRANITE_DK);
            Trim s = t;
            s.reveal = GRANITE;
            s.w = .2f;
            face(m, k, z0, z1,
                 {{H - 3.f, H - 1.7f, z0 + .02f, z0 + 3.45f, OK::Arch, true, 0, 0},
                  {H - .8f, H + .8f, z0 + .02f, z0 + 3.7f, OK::Door, true, 0, 0},
                  {H + 1.7f, H + 3.f, z0 + .02f, z0 + 3.45f, OK::Arch, true, 0, 0}},
                 s, M_GRANITE, GRANITE, seed);
            face(m, k, z1, z2,
                 {{H - 2.98f, H - 1.72f, z1 + .06f, z1 + 3.3f, OK::French, true, 0, 0},
                  {H - .68f, H + .68f, z1 + .06f, z1 + 3.45f, OK::French, true, 0, 0},
                  {H + 1.72f, H + 2.98f, z1 + .06f, z1 + 3.3f, OK::French, true, 0, 0}},
                 s, M_GRANITE, GRANITE, seed + 9);
            for (float u : {0.f, k.L - .42f}) k.slab(m, u, u + .42f, z0, z2, 0, .1f, M_GRANITE, GRANITE);
            for (float u : {H - 1.36f, H + 1.02f}) k.slab(m, u, u + .34f, z0, z2, 0, .07f, M_GRANITE, GRANITE);
            for (float u = .5f; u < k.L; u += (k.L - 1) / 6)
                k.slab(m, u - .1f, u + .1f, z1 - .62f, z1 - .2f, 0, .62f, M_GRANITE, GRANITE);
            ironBalcony(m, k, .1f, k.L - .1f, z1, .98f, GRANITE);
            k.slab(m, -.1f, k.L + .1f, z2 - .02f, z2 + .52f, 0, .46f, M_GRANITE, GRANITE);
            // round gable with the arms of the municipality
            const float zg = z2 + .5f;
            k.slab(m, -.05f, k.L + .05f, zg, zg + .3f, -.45f, .2f, M_GRANITE, GRANITE);
            lunette(m, k, H, zg + .28f, 3.4f, 2.75f, -.35f, .06f, M_GRANITE, GRANITE);
            lunette(m, k, H, zg + .28f, 3.52f, 2.87f, -.4f, .2f, M_GRANITE, GRANITE, .89f);
            arms(m, part(k, 0, k.L, .06f), H, zg + .42f, 1.5f);
            for (int s2 = -1; s2 <= 1; s2 += 2) {  // scrolls at its foot
                disc(m, k, H + 2.1f * float(s2), zg + .85f, .42f, .42f, .12f, M_GRANITE, GRANITE_DK, 14);
                pinnacle(m, k.at(H + (H - .1f) * float(s2), -.12f), q.d, zg + .3f, .8f);
            }
            steps(m, k.at(H), q.d, q.n, 3.1f, z0, std::min(z0 - .1f, w.ter.at(k.at(H, 1.6f)) + .02f));
        }
        q.slab(m, 0, q.L, z0 - .02f, z0 + .75f, 0, .08f, M_ASHLAR, GRANITE);
    }
    quoins(m, r, z0 - .3f, z2, .85f, .09f);
    band(m, r, z1 - .14f, z1 + .1f, .12f);
    band(m, r, z2 - .02f, z2 + .3f, .2f);
    band(m, r, z2 + .3f, z2 + .52f, .42f);
    const float pitch = .42f, eave = z2 + .52f + .5f * pitch;
    hipRoof(m, r, .5f, eave, pitch, 9, TILES, GRANITE);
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
        m.tube(toWorld(o.c, top + 2.f), toWorld(o.c, top + 3.5f), .05f, .02f, 6, M_PLAIN, IRON);
        m.box(o.c, EAST, .4f, .025f, top + 2.75f, top + 2.8f, M_PLAIN, IRON, true, true);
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
    Ring head = {E.at(S), E.at(E.L), E.at(E.L, -D), E.at(S, -D)};
    makeCCW(head);
    walls(m, head, z2, z3, M_PLASTER, WHITE);
    band(m, head, z3 - .05f, z3 + .3f, .3f);
    hipRoof(m, head, .25f, z3 + .3f + .25f * .42f, .42f, 5, dark, WHITE);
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
    const Color rough(250, 241, 224), frame(212, 199, 172), green(58, 98, 78), teal(58, 112, 116), gutter(54, 88, 74);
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

}  // namespace vv
