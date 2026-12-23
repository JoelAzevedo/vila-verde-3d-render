#include "models.h"

namespace vv {

static Color leafC(Color c, int layer) { return c.withA(layer); }
static void card(Mesh& m, vec3 c, vec3 x, vec3 y, vec3 n, Color col) {
    uint32_t k = m.vert(c - x - y, n, M_LEAF, 0, 0, col);
    m.vert(c + x - y, n, M_LEAF, 1, 0, col);
    m.vert(c + x + y, n, M_LEAF, 1, 1, col);
    m.vert(c - x + y, n, M_LEAF, 0, 1, col);
    m.tri(k, k + 1, k + 2);
    m.tri(k, k + 2, k + 3);
}
static vec3 onSphere(Rng& g) {
    float z = g.range(-1, 1), a = g.f() * 2 * PI, r = std::sqrt(1 - z * z);
    return {r * std::cos(a), z, r * std::sin(a)};
}

// Puffs of foliage: crossed cards whose normals point away from the crown so light wraps around it.
static void puff(Mesh& m, Rng& g, vec3 c, float r, int n, vec3 crown, int layer, float dark, float squash = 1) {
    for (int k = 0; k < n; k++) {
        vec3 o = onSphere(g) * (r * .42f);
        vec3 p = c + vec3(o.x, o.y * squash, o.z), a = onSphere(g), x = normalize(cross(a, onSphere(g))),
             y = normalize(cross(a, x));
        y.y *= squash;
        vec3 nn = normalize(normalize(p - crown) + vec3(0, .35f, 0) + normalize(o) * .25f);
        float ro = g.f() * 2 * PI;
        vec3 x2 = x * std::cos(ro) + y * std::sin(ro), y2 = y * std::cos(ro) - x * std::sin(ro);
        x = x2;
        y = y2;
        float h = clampv(.5f + .5f * nn.y, 0.f, 1.f), s = dark + (1 - dark) * h;
        int v = int(255 * s);
        card(m, p, x * r, y * r, nn, leafC(Color(v, v, v), layer));
    }
}
static Mesh broadleaf(int lod, int layer, float trunkH, float rad, vec3 rx, int puffs, Color bark, uint64_t seed,
                      float puffR) {
    Mesh m;
    Rng g(seed);
    vec3 top(g.range(-.2f, .2f), trunkH, g.range(-.2f, .2f)), crown(0, trunkH + rx.y * .82f, 0);
    int sides = lod ? 5 : 8;
    m.tube({0, -.4f, 0}, {top.x * .5f, trunkH * .5f, top.z * .5f}, rad * 1.25f, rad * .95f, sides, M_BARK, bark);
    m.tube({top.x * .5f, trunkH * .5f, top.z * .5f}, top, rad * .95f, rad * .8f, sides, M_BARK, bark);
    int n = lod ? puffs / 2 : puffs;
    for (int k = 0; k < n; k++) {  // points spread over an egg-shaped shell, a third of them inside it
        float y = 1 - 2 * (k + .5f) / n, r = std::sqrt(std::max(0.f, 1 - y * y)), a = k * 2.39996f + g.range(-.4f, .4f),
              q = k % 3 == 1 ? g.range(.35f, .6f) : g.range(.74f, .93f), w = y > 0 ? 1 - .22f * y * y : 1 - .1f * y * y;
        vec3 p = crown + vec3(rx.x * r * std::cos(a) * q * w, rx.y * y * q, rx.z * r * std::sin(a) * q * w);
        p.y = std::max(p.y, trunkH * .82f + .3f * g.f());
        if (!lod && k % 4 == 0) {
            vec3 mid = mix(top, p, .55f) + vec3(0, .25f, 0);
            m.tube(top, mid, rad * .42f, rad * .2f, 5, M_BARK, bark);
            m.tube(mid, p, rad * .2f, .02f, 4, M_BARK, bark);
        }
        puff(m, g, p, puffR * g.range(.8f, 1.15f) * (lod ? 1.42f : 1), lod ? 2 : 4, crown - vec3(0, rx.y * .25f, 0),
             layer, .36f);
    }
    return m;
}
static Mesh pine(int lod) {
    Mesh m;
    Rng g(77);
    const Color bark(150, 104, 80);
    m.tube({0, -.4f, 0}, {.25f, 8, .1f}, .3f, .22f, lod ? 5 : 8, M_BARK, bark);
    m.tube({.25f, 8, .1f}, {.05f, 16, 0}, .22f, .05f, lod ? 4 : 7, M_BARK, bark);
    int n = lod ? 13 : 30;
    for (int k = 0; k < n; k++) {
        float t = float(k) / n, y = 8.6f + 7.6f * t, r = 3.5f * std::pow(1 - t, .62f) * (.75f + .5f * g.f()) + .35f,
              a = k * 2.4f + g.range(-.3f, .3f);
        vec3 p(r * std::cos(a), y + .4f, r * std::sin(a));
        if (!lod) m.tube({.15f, y - .3f, .05f}, p, .07f, .02f, 4, M_BARK, bark);
        puff(m, g, p, 1.35f * (lod ? 1.5f : 1) * (1 - .3f * t), lod ? 2 : 4, {0, y - 1.6f, 0}, LF_PINE, .45f, .72f);
    }
    return m;
}
static Mesh eucalypt(int lod) {
    Mesh m;
    Rng g(55);
    const Color bark(224, 214, 200);
    vec3 a(0, -.4f, 0);
    for (int k = 1; k <= 5; k++) {
        vec3 b(.22f * std::sin(k * 1.7f), k * 4.4f, .2f * std::cos(k * 1.3f));
        m.tube(a, b, .3f - .048f * (k - 1), .3f - .048f * k, lod ? 5 : 8, M_BARK, bark);
        a = b;
    }
    int n = lod ? 15 : 36;
    for (int k = 0; k < n; k++) {
        float t = float(k) / n, y = 8.5f + 15 * t,
              r = (2.5f * std::sin(PI * std::min(1.f, .18f + t * .84f)) + .3f) * (.7f + .55f * g.f()),
              an = k * 2.4f + g.range(-.4f, .4f);
        vec3 p(r * std::cos(an), y, r * std::sin(an));
        if (!lod && k % 2) m.tube({.1f, y - 1.6f, .05f}, p, .06f, .02f, 4, M_BARK, bark);
        puff(m, g, p, 1.38f * (lod ? 1.5f : 1), lod ? 2 : 4, {0, y - 2.2f, 0}, LF_EUCALYPT, .5f, 1.15f);
    }
    return m;
}
static Mesh cypress(int lod) {
    Mesh m;
    Rng g(33);
    m.tube({0, -.3f, 0}, {0, 2, 0}, .16f, .12f, 6, M_BARK, Color(130, 104, 84));
    int n = lod ? 26 : 64;
    for (int k = 0; k < n; k++) {
        float t = (k + .5f) / n, y = .35f + 8.5f * t,
              r = .92f * std::sin(PI * std::min(1.f, .16f + t * .84f)) * (1 - .25f * t), a = k * 2.4f;
        vec3 p(r * .7f * std::cos(a), y, r * .7f * std::sin(a));
        puff(m, g, p, .62f * (lod ? 1.4f : 1) * (1 - .4f * t), 2, {0, y - .5f, 0}, LF_CYPRESS, .45f, 1.5f);
    }
    return m;
}
static Mesh palm(int lod) {
    Mesh m;
    Rng g(11);
    for (int k = 0; k < 6; k++)
        m.tube({.05f * k * k * .1f, k * 1.05f - (k ? 0 : .4f), 0}, {.05f * (k + 1) * (k + 1) * .1f, (k + 1) * 1.05f, 0},
               .3f - .012f * k, .3f - .012f * (k + 1), lod ? 5 : 9, M_BARK, Color(168, 146, 118));
    vec3 c(.18f, 6.35f, 0);
    int n = lod ? 16 : 30;
    for (int k = 0; k < n; k++) {
        float a = k * 2.4f, up = .95f - 1.35f * float(k) / n;
        vec3 d(std::cos(a), 0, std::sin(a)), s(-d.z, 0, d.x), p = c;
        float L = 2.7f;
        const int K = 4;
        vec3 dir = normalize(d + vec3(0, up, 0));
        for (int q = 0; q < K; q++) {
            vec3 e = p + dir * (L / K);
            float w = .52f;
            int v = int(150 + 90 * clampv(.5f + dir.y, 0.f, 1.f));
            vec3 nn = normalize(cross(s, dir) * -1.f + vec3(0, .6f, 0));
            if (nn.y < 0) nn = -nn;
            Color col = leafC(Color(v, v, v), LF_PALM);
            uint32_t i = m.vert(p - s * w, nn, M_LEAF, float(q) / K, 0, col);
            m.vert(e - s * w, nn, M_LEAF, float(q + 1) / K, 0, col);
            m.vert(e + s * w, nn, M_LEAF, float(q + 1) / K, 1, col);
            m.vert(p + s * w, nn, M_LEAF, float(q) / K, 1, col);
            m.tri(i, i + 1, i + 2);
            m.tri(i, i + 2, i + 3);
            p = e;
            dir = normalize(dir + vec3(0, -.34f, 0));
        }
    }
    return m;
}

static void bar(Mesh& m, vec3 a, vec3 b, float r, Color c, Mat mt = M_PLAIN, int s = 5) {
    m.tube(a, b, r, r, s, mt, c);
}
static void block(Mesh& m, vec3 lo, vec3 hi, Mat mt, Color c) {
    m.box({(lo.x + hi.x) / 2, -(lo.z + hi.z) / 2}, {1, 0}, (hi.x - lo.x) / 2, (hi.z - lo.z) / 2, lo.y, hi.y, mt, c);
}

static Mesh car(bool van) {
    Mesh m;
    const Color body(255, 255, 255), glass(14, 17, 20), dark(24, 24, 26);
    struct P {
        float x, y;
    };
    const float W = van ? .93f : .88f;  // side profile, extruded, with a narrower cabin
    std::vector<P> low =
        van ? std::vector<P>{{-2.2f, .32f}, {2.2f, .32f}, {2.26f, .62f}, {2.12f, .98f}, {1.5f, 1.12f}, {-2.24f, 1.12f}}
            : std::vector<P>{{-2.05f, .3f}, {2.05f, .3f},   {2.12f, .56f}, {1.98f, .78f},
                             {.98f, .93f},  {-1.98f, .95f}, {-2.1f, .72f}};
    std::vector<P> cab = van ? std::vector<P>{{1.5f, 1.12f}, {.92f, 1.82f}, {-2.12f, 1.86f}, {-2.24f, 1.12f}}
                             : std::vector<P>{{.98f, .93f}, {.3f, 1.4f}, {-1.12f, 1.43f}, {-1.86f, .95f}};
    auto extrude = [&](const std::vector<P>& p, float w0, float w1, float y0, float y1, bool cabin) {
        auto w = [&](float y) { return lerp(w0, w1, clampv((y - y0) / std::max(.01f, y1 - y0), 0.f, 1.f)); };
        size_t n = p.size();
        for (size_t k = 0; k < n; k++) {
            P a = p[k], b = p[(k + 1) % n];
            if (cabin && k == n - 1) continue;
            if (!cabin && k == 0) continue;
            vec3 A(a.x, a.y, w(a.y)), B(b.x, b.y, w(b.y)), C(b.x, b.y, -w(b.y)), D(a.x, a.y, -w(a.y));
            bool g = cabin && (k == 0 || k == n - 2);
            vec3 nn = normalize(cross(B - A, D - A));
            vec3 mid = (A + C) * .5f - vec3(0, .8f, 0);
            if (dot(nn, mid) < 0) nn = -nn;
            m.quad(A, B, C, D, nn, g ? M_SOLAR : M_CAR, g ? glass : body, {.1f, .1f}, {.4f, .4f});
            if (g) {
                vec3 e = nn * .008f;
                m.quad(mix(A, B, .06f) + e, mix(A, B, .94f) + e, mix(D, C, .94f) + e, mix(D, C, .06f) + e, nn, M_SOLAR,
                       glass, {.1f, .1f}, {.4f, .4f});
            }
        }
        for (int s = -1; s <= 1; s += 2) {
            uint32_t f = uint32_t(m.v.size());
            vec3 nn = normalize(vec3(0, cabin ? .3f : .08f, float(s)));
            for (auto& q : p) m.vert({q.x, q.y, w(q.y) * s}, nn, M_CAR, .1f, .1f, body);
            for (uint32_t k = 1; k + 1 < n; k++) m.tri(f, f + k, f + k + 1);
            if (cabin) {
                auto in = [&](P a, P c, float t) { return P{lerp(a.x, c.x, t), lerp(a.y, c.y, t)}; };
                P c{0, 0};
                for (auto& q : p) {
                    c.x += q.x / n;
                    c.y += q.y / n;
                }
                uint32_t h = uint32_t(m.v.size());
                for (auto& q : p) {
                    P r = in(q, c, .16f);
                    m.vert({r.x, r.y, (w(r.y) + .012f) * s}, nn, M_SOLAR, .1f, .1f, glass);
                }
                for (uint32_t k = 1; k + 1 < n; k++) m.tri(h, h + k, h + k + 1);
                float px = van ? -.35f : -.38f;
                m.quad({px - .05f, y0 + .06f, (w(y0) + .016f) * s}, {px + .05f, y0 + .06f, (w(y0) + .016f) * s},
                       {px + .05f, y1 - .08f, (w(y1) + .016f) * s}, {px - .05f, y1 - .08f, (w(y1) + .016f) * s}, nn,
                       M_CAR, body, {.1f, .1f}, {.2f, .2f});
            }
        }
    };
    extrude(low, W, W - .03f, .3f, 1, false);
    extrude(cab, W - .05f, W - .24f, van ? 1.12f : .93f, van ? 1.86f : 1.43f, true);
    float wx = van ? 1.42f : 1.3f, wr = van ? .34f : .32f;
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2) {
            vec3 c(wx * a, wr, (W - .02f) * b);
            m.tube(c - vec3(0, 0, .2f * b), c + vec3(0, 0, .015f * b), wr, wr, 12, M_PLAIN, dark, true);
            m.tube(c, c + vec3(0, 0, .022f * b), wr * .6f, wr * .55f, 10, M_CAR, Color(120, 122, 126), true);
        }
    float fx = van ? 2.27f : 2.1f, by = van ? .74f : .62f;
    for (int s = -1; s <= 1; s += 2) {
        block(m, {fx - .12f, by, .5f * s - .18f}, {fx + .01f, by + .15f, .5f * s + .18f}, M_SOLAR,
              Color(210, 214, 220));
        block(m, {-fx - .005f, by + .08f, .6f * s - .14f}, {-fx + .1f, by + .24f, .6f * s + .14f}, M_PLAIN,
              Color(150, 20, 18));
        block(m, {.62f, van ? 1.2f : .98f, (W + .02f) * s - .05f},
              {.78f, van ? 1.38f : 1.1f, (W + .02f) * s + .08f * s + .05f}, M_CAR, body);
    }
    block(m, {-1.98f, .22f, -W + .1f}, {1.98f, .36f, W - .1f}, M_PLAIN, dark);
    return m;
}

Mesh propMesh(IT t, int lod) {
    Mesh m;
    const Color steel(92, 98, 100), conc(196, 192, 182), white(238, 238, 234);
    switch (t) {
        case I_OAK: return broadleaf(lod, LF_OAK, 2.6f, .27f, {4.2f, 3.7f, 4.2f}, 58, Color(146, 126, 106), 5, 1.32f);
        case I_PLANE:
            return broadleaf(lod, LF_PLANE, 3.1f, .22f, {3.3f, 4.1f, 3.3f}, 54, Color(190, 182, 160), 8, 1.22f);
        case I_PINE: return pine(lod);
        case I_EUCALYPT: return eucalypt(lod);
        case I_CYPRESS: return cypress(lod);
        case I_PALM: return palm(lod);
        case I_OLIVE:
            return broadleaf(lod, LF_OLIVE, 1.3f, .15f, {2.0f, 1.75f, 2.0f}, 34, Color(150, 136, 116), 13, .78f);
        case I_SHRUB: {
            Rng g(3);
            for (int k = 0; k < (lod ? 5 : 12); k++) {
                float a = k * 2.4f, r = .42f * g.f();
                vec3 p(r * std::cos(a), .3f + .75f * g.f(), r * std::sin(a));
                puff(m, g, p, .55f * (lod ? 1.3f : 1), 2, {0, .1f, 0}, LF_SHRUB, .5f);
            }
            return m;
        }
        case I_VINE: {  // one 5 m length of trellis
            Rng g(21);
            for (float x : {-2.5f, 0.f}) bar(m, {x, -.3f, 0}, {x, 1.95f, 0}, .045f, Color(150, 140, 122), M_PLAIN, 4);
            for (float y : {1.05f, 1.85f}) bar(m, {-2.5f, y, 0}, {2.5f, y, 0}, .008f, steel, M_PLAIN, 3);
            for (int k = 0; k < 3; k++) {
                float x = -2 + k * 1.7f;
                m.tube({x, -.2f, 0}, {x + .1f, 1, .03f}, .04f, .03f, 4, M_BARK, Color(120, 98, 80));
            }
            for (int k = 0; k < 13; k++) {
                float x = -2.45f + k * .41f, y = 1.05f + .75f * g.f();
                vec3 a = onSphere(g), X = normalize(cross(a, {0, 1, .2f})), Y = normalize(cross(X, a));
                int v = 165 + int(80 * g.f());
                card(m, {x, y, g.range(-.14f, .14f)}, X * .52f, Y * .5f,
                     normalize(vec3(g.range(-.4f, .4f), .8f, g.f() < .5f ? -.6f : .6f)),
                     leafC(Color(v, v, v), LF_VINE));
            }
            return m;
        }
        case I_HEDGE: {
            m.box({0, 0}, {1, 0}, .82f, .3f, -.2f, 1.32f, M_HEDGE, Color(182, 214, 140));
            Rng g(4);
            for (int k = 0; k < 7; k++) {
                int v = 170 + int(60 * g.f());
                card(m, {g.range(-.7f, .7f), g.range(.5f, 1.38f), g.f() < .5f ? .3f : -.3f}, {.32f, 0, .05f},
                     {0, .3f, 0}, normalize(vec3(0, .5f, g.f() < .5f ? .8f : -.8f)), leafC(Color(v, v, v), LF_SHRUB));
            }
            return m;
        }
        case I_LAMP: {
            m.tube({0, -.2f, 0}, {0, 8, 0}, .09f, .055f, 8, M_PLAIN, steel);
            m.tube({0, 0, 0}, {0, .9f, 0}, .13f, .11f, 8, M_PLAIN, steel);
            bar(m, {0, 7.95f, 0}, {1.7f, 8.35f, 0}, .035f, steel);
            block(m, {1.45f, 8.28f, -.13f}, {2.1f, 8.4f, .13f}, M_PLAIN, steel);
            m.quad({1.52f, 8.275f, -.1f}, {2.04f, 8.275f, -.1f}, {2.04f, 8.275f, .1f}, {1.52f, 8.275f, .1f}, {0, -1, 0},
                   M_LAMP, white, {0, 0}, {1, 1});
            return m;
        }
        case I_LAMP2: {
            const Color ir(40, 46, 46);
            m.tube({0, -.2f, 0}, {0, .5f, 0}, .12f, .07f, 8, M_PLAIN, ir);
            m.tube({0, .5f, 0}, {0, 3.6f, 0}, .05f, .04f, 8, M_PLAIN, ir);
            m.tube({0, 3.6f, 0}, {0, 4.05f, 0}, .11f, .19f, 6, M_LAMP, white);
            m.tube({0, 4.05f, 0}, {0, 4.28f, 0}, .25f, .04f, 6, M_PLAIN, ir);
            m.tube({0, 3.54f, 0}, {0, 3.62f, 0}, .13f, .13f, 6, M_PLAIN, ir, true);
            return m;
        }
        case I_POLE: {
            m.tube({0, -.5f, 0}, {0, 10, 0}, .17f, .11f, 8, M_CONCRETE, conc);
            block(m, {-.06f, 9.3f, -1.35f}, {.06f, 9.42f, 1.35f}, M_PLAIN, steel);
            for (float z : {-1.15f, 0.f, 1.15f})
                m.tube({0, z == 0 ? 10.f : 9.42f, z}, {0, z == 0 ? 10.2f : 9.64f, z}, .05f, .07f, 6, M_PLAIN,
                       Color(110, 62, 44));
            return m;
        }
        case I_TOWER: {
            auto L = [&](float y) { return lerp(1.5f, .3f, clampv(y / 15.f, 0.f, 1.f)); };
            const Color g(158, 162, 162);
            float ys[] = {0, 3.2f, 6, 8.6f, 11, 13.2f, 15.2f, 17.4f};
            for (int s = 0; s < 4; s++) {
                float a = s & 1 ? 1.f : -1.f, b = s & 2 ? 1.f : -1.f;
                bar(m, {a * L(0), -.4f, b * L(0)}, {a * L(15), 15, b * L(15)}, .06f, g, M_PLAIN, 4);
                bar(m, {a * .3f, 15, b * .3f}, {a * .12f, 18, b * .12f}, .05f, g, M_PLAIN, 4);
            }
            for (int k = 0; k < 7; k++) {
                float y0 = ys[k], y1 = ys[k + 1], p = L(y0), q = L(y1);
                for (int s = 0; s < 4; s++) {
                    auto C = [&](int i, float h, float y) {
                        static const float X[] = {-1, 1, 1, -1}, Z[] = {-1, -1, 1, 1};
                        return vec3(X[i & 3] * h, y, Z[i & 3] * h);
                    };
                    bar(m, C(s, p, y0), C(s + 1, q, y1), .028f, g, M_PLAIN, 3);
                    bar(m, C(s + 1, p, y0), C(s, q, y1), .028f, g, M_PLAIN, 3);
                    bar(m, C(s, q, y1), C(s + 1, q, y1), .028f, g, M_PLAIN, 3);
                }
            }
            for (float y : {15.2f, 17.f}) {
                bar(m, {0, y, -1.7f}, {0, y, 1.7f}, .05f, g, M_PLAIN, 4);
                bar(m, {0, y - .8f, 0}, {0, y, 1.7f}, .03f, g, M_PLAIN, 3);
                bar(m, {0, y - .8f, 0}, {0, y, -1.7f}, .03f, g, M_PLAIN, 3);
            }
            return m;
        }
        case I_CAR: return car(false);
        case I_VAN: return car(true);
        case I_BENCH: {
            const Color w(150, 104, 66);
            for (float x : {-.7f, .7f}) {
                block(m, {x - .04f, 0, -.22f}, {x + .04f, .42f, .22f}, M_PLAIN, steel);
                block(m, {x - .03f, .42f, .16f}, {x + .03f, .86f, .24f}, M_PLAIN, steel);
            }
            for (float z : {-.18f, -.04f, .1f}) block(m, {-.9f, .42f, z - .055f}, {.9f, .465f, z + .055f}, M_WOOD, w);
            for (float y : {.58f, .74f}) block(m, {-.9f, y, .14f}, {.9f, y + .1f, .17f}, M_WOOD, w);
            return m;
        }
        case I_BINS: {
            const Color c[3] = {Color(38, 96, 168), Color(226, 186, 44), Color(44, 132, 70)};
            for (int k = 0; k < 3; k++) {
                float x = (k - 1) * 1.55f;
                block(m, {x - .66f, .05f, -.62f}, {x + .66f, 1.5f, .62f}, M_PLAIN, c[k]);
                block(m, {x - .7f, 1.5f, -.66f}, {x + .7f, 1.62f, .66f}, M_PLAIN, c[k].scale(.8f));
                m.tube({x, 1.12f, .6f}, {x, 1.12f, .66f}, .17f, .17f, 10, M_PLAIN, Color(24, 24, 26), true);
            }
            return m;
        }
        case I_BUSSTOP: {
            for (float x : {-1.9f, 1.9f})
                for (float z : {-.6f, .6f}) bar(m, {x, 0, z}, {x, 2.4f, z}, .04f, steel);
            block(m, {-2.1f, 2.4f, -.85f}, {2.1f, 2.5f, .85f}, M_PLAIN, Color(70, 78, 80));
            m.quad({-1.9f, .3f, -.6f}, {1.9f, .3f, -.6f}, {1.9f, 2.2f, -.6f}, {-1.9f, 2.2f, -.6f}, {0, 0, 1}, M_RAIL,
                   Color(170, 196, 200, 60), {0, 0}, {3.8f, 1.9f});
            block(m, {-1.3f, .42f, -.5f}, {1.3f, .47f, -.12f}, M_WOOD, Color(150, 104, 66));
            bar(m, {2.5f, 0, .5f}, {2.5f, 2.6f, .5f}, .035f, steel);
            block(m, {2.28f, 2.1f, .48f}, {2.72f, 2.6f, .52f}, M_PLAIN, Color(40, 88, 160));
            return m;
        }
        case I_MAST: {
            m.tube({0, -.5f, 0}, {0, 18, 0}, .2f, .1f, 8, M_PLAIN, Color(176, 180, 180));
            block(m, {-.12f, 17.2f, -1.5f}, {.12f, 17.35f, 1.5f}, M_PLAIN, steel);
            for (float z : {-1.2f, -.4f, .4f, 1.2f})
                block(m, {.1f, 17.3f, z - .24f}, {.36f, 17.75f, z + .24f}, M_LAMP, white);
            return m;
        }
        case I_TOMB: {
            block(m, {-1.05f, 0, -.5f}, {1.05f, .42f, .5f}, M_GRANITE, Color(210, 206, 200));
            block(m, {-1, .42f, -.45f}, {1, .5f, .45f}, M_SOLAR, Color(64, 62, 64));
            block(m, {.86f, .5f, -.42f}, {.98f, 1.15f, .42f}, M_GRANITE, Color(226, 222, 216));
            block(m, {.9f, 1.15f, -.04f}, {.95f, 1.62f, .04f}, M_GRANITE, white);
            block(m, {.9f, 1.4f, -.18f}, {.95f, 1.47f, .18f}, M_GRANITE, white);
            return m;
        }
        default: return m;
    }
}

float propRange(IT t) {
    switch (t) {
        case I_VINE: return 420;
        case I_HEDGE: return 520;
        case I_LAMP: return 800;
        case I_LAMP2: return 520;
        case I_POLE: return 1300;
        case I_TOWER: return 2600;
        case I_CAR:
        case I_VAN: return 900;
        case I_BENCH: return 160;
        case I_BINS: return 420;
        case I_BUSSTOP: return 520;
        case I_MAST: return 2400;
        case I_TOMB: return 420;
        case I_SHRUB: return 320;
        default: return 1e9f;
    }
}

}  // namespace vv
