// The civic centre: library, court, town hall, stone manor and the paved squares between them. The outlines come from
// the map; storeys, openings, ornament and planting were modelled after street-level and aerial photographs of the
// real place (docs/DATA.md says what is measured and what was judged by eye).
#include "facade.h"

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

// ---------------------------------------------------------------- the town hall: flat roofs, pale stone, green glass
// bands
void meshTownHall(const World& w, const Building& b, Mesh& m) {
    const Color stone(238, 231, 216), glass(112, 186, 166, 80), metal(86, 90, 94), roof(214, 211, 203);
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float z0 = std::max(w.ter.at(vec2(-38.7f, -72)), w.ter.at(vec2(-28.7f, -92))) + .12f, H = 9.15f;
    auto clad = [&](const Wall& q, float a, float c, float z, float t) {  // stone panels one metre square
        if (t > z)
            m.quad(q.P(a, z0 + z), q.P(c, z0 + z), q.P(c, z0 + t), q.P(a, z0 + t), q.N(), M_PAVER, stone,
                   {a * .5f, z * .5f}, {c * .5f, t * .5f});
    };
    auto banded = [&](const Wall& q) {
        q.rect(m, 0, q.L, lo - .8f, z0, 0, M_PLASTER, stone.scale(.8f));
        float z = 0;
        for (vec2 g : {vec2(.75f, 1.1f), vec2(2.2f, 4.f), vec2(6.f, 7.3f)}) {
            clad(q, 0, q.L, z, g.x);
            recess(m, q, 0, q.L, z0 + g.x, z0 + g.y, .14f, M_CURTAIN, glass, stone);
            z = g.y;
        }
        clad(q, 0, q.L, z, H);
        q.slab(m, 0, q.L, z0 + H - .12f, z0 + H, 0, .05f, M_PLASTER, stone);
    };
    const Ring& r = b.fp;
    for (size_t i = 0; i < r.size(); i++) {
        Wall q(r[i], r[(i + 1) % r.size()]);
        if (q.L < .02f) continue;
        if (q.at(q.L / 2).y < -49.2f) {
            banded(q);
            continue;
        }
        q.rect(m, 0, q.L, lo - .8f, z0 + H + 1.1f, 0, M_METAL, metal);  // grey metal block at the north end
        if (q.L > 4)
            for (float z : {2.2f, 6.f})
                recess(m, q, .8f, q.L - .8f, z0 + z, z0 + z + 1.4f, .15f, M_CURTAIN, glass, metal);
    }
    flatRoof(m, r, z0 + H - .45f, .45f, stone, roof);
    {  // the metal block stands a little taller
        Ring top, cut = {{-36.0f, -48.6f}, {-39.7f, -40}, {-45.1f, -40.5f}, {-51.0f, -41.5f}, {-55.9f, -48}};
        for (auto& q : toPolys(intersect({toPath(r)}, {toPath(cut)}))) top = q.outer;
        if (top.size() > 2) {
            walls(m, top, z0 + H - .5f, z0 + H + 1.1f, M_METAL, metal);
            flatRoof(m, top, z0 + H + .9f, .2f, metal, metal.scale(1.15f));
        }
    }
    for (vec2 p : {vec2(-53.7f, -64), vec2(-56.7f, -78), vec2(-42.7f, -101), vec2(-32.7f, -104)})
        m.box(p, EAST, 1.7f, 1.1f, z0 + H - .5f, z0 + H + .75f, M_METAL, Color(196, 198, 196));
    // front part in the inner corner, under a darker roof, with the entrance
    Ring hall = {{-39.9f, -68.2f}, {-46.3f, -65.2f}, {-52.3f, -84.8f}, {-48.5f, -91.6f}};
    makeCCW(hall);
    for (size_t i = 0; i < 4; i++) {
        Wall q(hall[i], hall[(i + 1) % 4]);
        banded(q);
        if (q.L < 20 || dot(q.n, EAST) < .5f) continue;
        const float c = q.L * .42f;
        q.rect(m, c - 3.2f, c + 3.2f, z0, z0 + 4, .02f, M_CURTAIN, glass.withA(54));
        for (float u : {c - 3.3f, c + 3.2f}) q.slab(m, u, u + .1f, z0, z0 + 4, 0, .1f, M_METAL, metal);
        for (float u : {c - 1.15f, c + .05f})
            q.slab(m, u, u + 1.1f, z0 + .05f, z0 + 2.5f, .02f, .07f, M_GLASS, Color(70, 153, 40, 128));
        q.slab(m, c - 3.6f, c + 3.6f, z0 + 2.8f, z0 + 3.02f, 0, 2.6f, M_METAL, metal);
    }
    flatRoof(m, hall, z0 + H - .6f, .6f, stone, Color(112, 114, 114));
}

// ---------------------------------------------------------------- the granite manor across the avenue: square tower
// with pinnacles and an outside stair, long two-floor wing
void meshManor(const World& w, const Building& b, Mesh& m) {
    const Color rough(184, 170, 148), door(42, 84, 60);
    OBB o = orientedBox(b.fp);
    vec2 u = o.hu > o.hv ? o.u : o.v;
    if (u.y < 0) u = -u;
    const float L = std::max(o.hu, o.hv), h = 4.6f;
    const vec2 v = perpL(u), tc = o.c + u * (L - h), wc = o.c - u * h;
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float z0 = std::max(w.ter.at(tc + v * (h + .6f)), w.ter.at(wc + v * (h + .6f))) + .2f, F = 3.45f;
    Trim t;
    t.w = .2f;
    t.out = .05f;
    t.col = GRANITE;
    t.depth = .3f;
    t.reveal = rough;
    t.door = door;
    auto tower = rectRing(tc, u, h, h), wing = rectRing(wc, u, L - h, h - .15f);
    for (int k = 0; k < 2; k++) {
        const Ring& r = k ? wing : tower;
        const int floors = k ? 2 : 3;
        for (size_t i = 0; i < 4; i++) {
            Wall q(r[i], r[(i + 1) % 4]);
            const bool west = dot(q.n, v) > .9f, joint = dot(q.n, u) * (k ? 1.f : -1.f) > .9f;
            q.rect(m, 0, q.L, lo - .7f, z0, 0, M_ASHLAR, rough.scale(.9f));
            for (int f = 0; f < floors; f++) {
                const float z = z0 + F * float(f);
                if (joint && (k || f < 2)) continue;
                std::vector<Open> at;
                const int n = joint ? 1 : k ? std::max(1, int(q.L / 3.1f)) : 2;
                for (int j = 0; j < n; j++) {
                    float x = q.L * (float(j) + .5f) / float(n);
                    if (!k && f == 1 && west && j == 1)
                        at.push_back({x - .7f, x + .7f, z + .02f, z + 2.75f, OK::Door, true, 0, 0});
                    else if (f == 0 && west && (k ? j % 2 == 0 : false))
                        at.push_back({x - .65f, x + .65f, z + .02f, z + 2.5f, OK::Door, false, 0, 0});
                    else at.push_back({x - .5f, x + .5f, z + .95f, z + 2.45f, OK::Window, false, 0, 0});
                }
                face(m, q, z, z + F, at, t, M_ASHLAR, rough,
                     uint32_t(b.seed) + uint32_t(i * 31 + size_t(f) * 7 + size_t(k)));
            }
        }
        const float top = z0 + F * float(floors);
        quoins(m, r, z0, top, .6f, .05f);
        band(m, r, top - .05f, top + .3f, .28f);
        hipRoof(m, r, .4f, top + .3f + .4f * .5f, .5f, 6, TILES, GRANITE);
        if (!k)
            for (vec2 p : tower) pinnacle(m, mix(p, tc, .05f), u, top + .3f, 1.25f);
    }
    // stair along the avenue front, up to the arched door
    Wall q(tower[0], tower[1]);
    for (size_t i = 0; i < 4; i++) {
        Wall e(tower[i], tower[(i + 1) % 4]);
        if (dot(e.n, v) > .9f) q = e;
    }
    const int n = 18;
    const float s0 = q.L * .75f - 1.f, ground = w.ter.at(q.at(.5f, .8f));
    for (int k = 0; k < n; k++) {
        float a = s0 - .3f * float(n - k), z = ground + (z0 + F - ground) * float(k + 1) / float(n);
        if (a < -2.2f) continue;
        q.slab(m, a, a + .31f, lo - .3f, z, 0, 1.35f, M_GRANITE, GRANITE);
    }
    q.slab(m, s0, s0 + 2.f, lo - .3f, z0 + F, 0, 1.35f, M_GRANITE, GRANITE);
    railing(m, q.P(s0, z0 + F, 1.3f), q.P(s0 + 2.f, z0 + F, 1.3f), .95f, IRON);
    railing(m, q.P(s0 + 1.97f, z0 + F, 1.3f), q.P(s0 + 1.97f, z0 + F, 0), .95f, IRON);
}

// ---------------------------------------------------------------- furniture and planting of Praca do Municipio
static void stroke(Mesh& m, const Wall& q, vec2 a, vec2 b, float w, float d, Color f, Color side) {
    vec2 e = normalize(b - a), n = perpL(e) * (w / 2);
    a = a - e * (w / 2);
    b = b + e * (w / 2);
    vec2 c[4] = {a - n, b - n, b + n, a + n};
    auto P = [&](int i, float o) { return q.P(c[i].x, c[i].y, o); };
    m.quad(P(0, d), P(1, d), P(2, d), P(3, d), q.N(), M_PLAIN, f, {0, 0}, {1, 1});
    m.quad(P(1, 0), P(0, 0), P(3, 0), P(2, 0), -q.N(), M_PLAIN, side, {0, 0}, {1, 1});
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        m.quad(P(i, 0), P(j, 0), P(j, d), P(i, d), M_PLAIN, side);
    }
}
static void letters(Mesh& m, const Wall& q, float z, float h, const char* s) {
    const float w = h * .62f, gap = h * .3f, T = h * .17f;
    auto glyph = [](char c) -> std::vector<std::pair<vec2, vec2>> {
        switch (c) {
            case 'V': return {{{0, 1}, {.5f, 0}}, {{.5f, 0}, {1, 1}}};
            case 'I': return {{{.5f, 0}, {.5f, 1}}};
            case 'L': return {{{0, 1}, {0, 0}}, {{0, 0}, {1, 0}}};
            case 'A': return {{{0, 0}, {.5f, 1}}, {{.5f, 1}, {1, 0}}, {{.22f, .34f}, {.78f, .34f}}};
            case 'E': return {{{0, 0}, {0, 1}}, {{0, 1}, {1, 1}}, {{0, .5f}, {.8f, .5f}}, {{0, 0}, {1, 0}}};
            case 'R':
                return {{{0, 0}, {0, 1}},        {{0, 1}, {.8f, 1}},     {{.8f, 1}, {1, .76f}},
                        {{1, .76f}, {.8f, .5f}}, {{.8f, .5f}, {0, .5f}}, {{.45f, .5f}, {1, 0}}};
            case 'D':
                return {{{0, 0}, {0, 1}},     {{0, 1}, {.6f, 1}},   {{.6f, 1}, {1, .7f}},
                        {{1, .7f}, {1, .3f}}, {{1, .3f}, {.6f, 0}}, {{.6f, 0}, {0, 0}}};
            default: return {};
        }
    };
    float total = 0;
    for (const char* p = s; *p; p++) total += *p == ' ' ? gap * 1.6f : (*p == 'I' ? w * .35f : w) + gap;
    float x = (q.L - total + gap) / 2;
    for (const char* p = s; *p; p++) {
        if (*p == ' ') {
            x += gap * 1.6f;
            continue;
        }
        float W = *p == 'I' ? w * .35f : w;
        for (auto& k : glyph(*p))
            stroke(m, q, {x + k.first.x * W, z + T / 2 + k.first.y * (h - T)},
                   {x + k.second.x * W, z + T / 2 + k.second.y * (h - T)}, T, .26f, Color(244, 245, 240),
                   Color(46, 132, 78));
        x += W + gap;
    }
}

void meshSquares(const World& w, Mesh& m) {
    const Color stone(222, 215, 202), box(150, 172, 124), red(176, 104, 88), soil(196, 150, 108);
    auto at = [](vec2 c, float e, float s) { return c + EAST * e + SOUTH * s; };
    auto Z = [&](vec2 p) { return w.ter.at(p); };
    // a low bar along one of the two grid directions, cut into short pieces that follow the ground
    auto bar = [&](vec2 c, vec2 d, float half, float hv, float h, Mat mt, Color col) {
        const int n = std::max(1, int(std::ceil(half / 1.5f)));
        const vec2 v = perpL(d) * hv;
        for (int k = 0; k < n; k++) {
            vec2 a = c + d * (half * (2 * float(k) / float(n) - 1)),
                 b = c + d * (half * (2 * float(k + 1) / float(n) - 1));
            const float za = Z(a), zb = Z(b), L = length(b - a), u = L * float(k);
            for (int g = 0; g < 2; g++) {
                vec2 o = g ? v : -v, p = g ? b : a, q = g ? a : b;
                float zp = g ? zb : za, zq = g ? za : zb;
                vec2 e = normalize(o);
                m.quad(toWorld(p + o, zp - .3f), toWorld(q + o, zq - .3f), toWorld(q + o, zq + h),
                       toWorld(p + o, zp + h), {e.x, 0, -e.y}, mt, col, {u, 0}, {u + L, h + .3f});
            }
            m.quad(toWorld(a - v, za + h), toWorld(b - v, zb + h), toWorld(b + v, zb + h), toWorld(a + v, za + h),
                   {0, 1, 0}, mt, col, {u, 0}, {u + L, 2 * hv});
            if (k == 0)
                m.quad(toWorld(a + v, za - .3f), toWorld(a - v, za - .3f), toWorld(a - v, za + h),
                       toWorld(a + v, za + h), {-d.x, 0, d.y}, mt, col, {0, 0}, {2 * hv, h + .3f});
            if (k == n - 1)
                m.quad(toWorld(b - v, zb - .3f), toWorld(b + v, zb - .3f), toWorld(b + v, zb + h),
                       toWorld(b - v, zb + h), {d.x, 0, -d.y}, mt, col, {0, 0}, {2 * hv, h + .3f});
        }
    };
    // a bed that follows the ground
    auto bed = [&](vec2 c, float he, float hs, float lift, Mat mt, Color col) {
        const int a = std::max(1, int(he / 2)), b = std::max(1, int(hs / 2));
        for (int i = 0; i < a; i++)
            for (int j = 0; j < b; j++) {
                auto P = [&](int x, int y) {
                    vec2 p = at(c, he * (2 * float(x) / float(a) - 1), hs * (2 * float(y) / float(b) - 1));
                    return toWorld(p, Z(p) + lift);
                };
                vec2 uv(float(i) * 2 * he / float(a), float(j) * 2 * hs / float(b));
                m.quad(P(i, j + 1), P(i + 1, j + 1), P(i + 1, j), P(i, j), {0, 1, 0}, mt, col, uv,
                       uv + vec2(2 * he / float(a), 2 * hs / float(b)));
            }
    };
    // rows of long stone benches between the library and the garden
    for (int k = 0; k < 6; k++)
        for (float s : {-4.7f, 4.7f}) {
            float half = 3.2f + .5f * float((k * 7 + (s > 0 ? 3 : 0)) % 3);
            bar(at({-9.6f, -19.6f}, s, (float(k) - 2.5f) * 1.95f), EAST, half, .27f, .46f, M_CONCRETE, stone);
        }
    // long beds: clipped hedges, lavender and gravel in stripes
    const vec2 beds(-12.6f, -32.6f);
    bed(beds, 8.6f, 7, .03f, M_GRAVEL, soil);
    for (int k = 0; k < 9; k++) {
        vec2 c = at(beds, float((k * 5) % 3 - 1) * .7f, (float(k) - 4) * 1.6f);
        if (k == 3 || k == 6) continue;
        bar(c, EAST, 7.6f, k % 3 == 1 ? .34f : .48f, k % 3 == 1 ? .42f : .62f, M_HEDGE,
            k == 2 || k == 5 ? red
            : k % 3 == 1     ? Color(176, 172, 158)
                             : box);
    }
    // two parterres
    const vec2 p1(-16.5f, -47.8f), p2(-20.2f, -60.2f);
    bed(p1, 7, 7, .03f, M_GRAVEL, soil);
    for (float s : {5.6f, 3.9f, 2.2f})
        for (int k = 0; k < 2; k++) {
            float g = k ? 1.f : -1.f;
            bar(at(p1, 0, s * g), EAST, s + .4f, .4f, .55f, M_HEDGE, box);
            bar(at(p1, s * g, 0), SOUTH, s - .4f, .4f, .55f, M_HEDGE, s == 3.9f ? red : box);
        }
    bed(p2, 9, 5.6f, .03f, M_GRAVEL, Color(168, 160, 132));
    for (int k = 0; k < 2; k++) {
        float g = k ? 1.f : -1.f;
        bar(at(p2, 0, 3.f * g), EAST, 3.4f, .4f, .5f, M_HEDGE, box);
        bar(at(p2, 3.f * g, 0), SOUTH, 2.6f, .4f, .5f, M_HEDGE, box);
    }
    bed(p2, 2.6f, 2.6f, .05f, M_GRAVEL, soil);
    m.box(p2, EAST, .55f, .55f, Z(p2) - .2f, Z(p2) + 1.1f, M_GRANITE, GRANITE);
    const vec2 p3(-24.3f, -72.1f);
    bed(p3, 7.2f, 3.2f, .03f, M_GRAVEL, Color(186, 116, 88));
    for (int k = 0; k < 2; k++) {
        float g = k ? 1.f : -1.f;
        bar(at(p3, 0, 3.3f * g), EAST, 7.4f, .12f, .14f, M_GRANITE, GRANITE);
        bar(at(p3, 7.3f * g, 0), SOUTH, 3.2f, .12f, .14f, M_GRANITE, GRANITE);
    }
    {  // round basin with a bronze, in a star of white stone
        const vec2 c(-29.2f, -7);
        const float z = Z(c);
        for (int k = 0; k < 24; k++) {
            float a = 2 * PI * float(k) / 24, len = k % 3 == 0 ? 6.4f : k % 3 == 1 ? 5.f : 3.8f;
            vec2 d(std::cos(a), std::sin(a)), n = perpL(d);
            vec2 p = c + d * 1.9f, e = c + d * len;
            float hw = .2f, hw2 = .52f;
            auto P = [&](vec2 q) { return toWorld(q, Z(q) + .035f); };
            m.quad(P(p - n * hw), P(e - n * hw2), P(e + n * hw2), P(p + n * hw), {0, 1, 0}, M_PAVER,
                   Color(250, 248, 242), {0, 0}, {len - 1.9f, 1});
        }
        m.tube(toWorld(c, z - .3f), toWorld(c, z + .5f), 1.75f, 1.75f, 28, M_GRANITE, GRANITE, true);
        m.tube(toWorld(c, z + .5f), toWorld(c, z + .52f), 1.5f, 1.5f, 28, M_WATER, Color(90, 120, 120), true);
        const Color bronze(96, 78, 52);
        vec3 q = toWorld(c, z + .45f);
        for (int k = 0; k < 12; k++) {  // twisted column of metal leaves
            float a = float(k) * .9f, y = float(k) * .2f, s = .55f - float(k) * .035f;
            vec3 d(std::cos(a) * s, .34f, std::sin(a) * s);
            m.tube(q + vec3(0, y, 0), q + vec3(0, y, 0) + d, .13f, .03f, 6, M_PLAIN, bronze);
        }
        m.tube(q, q + vec3(0, 2.7f, 0), .17f, .05f, 8, M_PLAIN, bronze);
    }
    // green glass stair houses of the underground car park
    for (vec2 c : {vec2(5.9f, -18.5f), vec2(-36, -59.5f)}) {
        const float z = Z(c), he = c.x > 0 ? 1.15f : 1.5f, hs = c.x > 0 ? 2.8f : 3.2f;
        Ring r = {at(c, -he, -hs), at(c, he, -hs), at(c, he, hs), at(c, -he, hs)};
        makeCCW(r);
        for (size_t i = 0; i < 4; i++) {
            Wall q(r[i], r[(i + 1) % 4]);
            q.rect(m, 0, q.L, z - .3f, z + 2.5f, 0, M_CURTAIN, Color(92, 170, 140, 60));
        }
        m.box(c, EAST, he + .12f, hs + .12f, z + 2.5f, z + 2.66f, M_METAL, Color(96, 100, 104), true, true);
    }
    // box hedges round the young trees along the avenue, low hedges between them
    static const vec2 trees[] = {{8, -26.4f},     {3.9f, -41.7f},  {-.8f, -57.3f},
                                 {-5.3f, -71.5f}, {-9.8f, -86.3f}, {-13.9f, -99.6f}};
    for (int k = 0; k < 6; k++) {
        const vec2 c = trees[k];
        for (int s = -1; s <= 1; s += 2) {
            bar(at(c, 0, .95f * float(s)), EAST, 1.1f, .16f, .62f, M_HEDGE, box);
            bar(at(c, .95f * float(s), 0), SOUTH, .8f, .16f, .62f, M_HEDGE, box);
        }
        if (k < 5) bar(at(mix(c, trees[k + 1], .5f), 0, 0), SOUTH, 2.9f, .28f, .5f, M_HEDGE, box);
    }
    {  // the town's name in front of the town hall, flags behind it
        Wall q(vec2(-25.3f, -82.3f), vec2(-16.4f, -77.2f));
        const float z = std::max(Z(q.at(0)), Z(q.at(q.L)));
        m.box(q.at(q.L / 2, -.2f), q.d, q.L / 2, .48f, z - .5f, z + .55f, M_GRANITE, GRANITE);
        letters(m, Wall(q.at(0, -.25f), q.at(q.L, -.25f)), z + .55f, 1.15f, "VILA VERDE");
        static const Color cloth[] = {Color(34, 116, 66), Color(38, 66, 150), Color(240, 240, 234), Color(48, 132, 74),
                                      Color(236, 236, 230)};
        for (int k = 0; k < 5; k++) {
            vec2 p = q.at(.6f + 1.72f * float(k), -1.9f);
            const float g = Z(p);
            m.tube(toWorld(p, g), toWorld(p, g + 9), .06f, .035f, 8, M_PLAIN, WHITE);
            vec3 a = toWorld(p, g + 7.4f), d(1.8f, -.3f, .7f), h(0, 1.3f, 0), n = normalize(cross(d, h)), o = n * .012f;
            m.quad(a, a + d, a + d + h, a + h, n, M_PLAIN, cloth[k], {0, 0}, {1, 1});
            if (k == 0)  // green and red
                m.quad(a + d * .4f + o, a + d + o, a + d + h + o, a + d * .4f + h + o, n, M_PLAIN, Color(196, 44, 40),
                       {0, 0}, {1, 1});
        }
    }
}

}  // namespace vv
