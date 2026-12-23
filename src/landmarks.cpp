// Churches and chapels, modelled one by one on their real footprints after photographs and written descriptions;
// docs/DATA.md says what is measured and what was judged by eye. The civic buildings are in civic.cpp.
#include "facade.h"

namespace vv {

void walls(Mesh& m, const Ring& r, float z0, float z1, Mat mt, Color c) {
    for (size_t i = 0; i < r.size(); i++) {
        Wall w(r[i], r[(i + 1) % r.size()]);
        w.rect(m, 0, w.L, z0, z1, 0, mt, c);
    }
}
void pinnacle(Mesh& m, vec2 p, vec2 u, float z, float s) {
    m.box(p, u, .2f * s, .2f * s, z, z + .35f * s, M_GRANITE, GRANITE);
    m.box(p, u, .27f * s, .27f * s, z + .35f * s, z + .45f * s, M_GRANITE, GRANITE);
    m.tube(toWorld(p, z + .45f * s), toWorld(p, z + 1.5f * s), .2f * s, .02f, 6, M_GRANITE, GRANITE);
    m.tube(toWorld(p, z + 1.45f * s), toWorld(p, z + 1.65f * s), .09f * s, .09f * s, 6, M_GRANITE, GRANITE, true);
}
void band(Mesh& m, const Ring& r, float z0, float z1, float out, Color c) {
    for (size_t i = 0; i < r.size(); i++) {
        Wall w(r[i], r[(i + 1) % r.size()]);
        w.slab(m, -out, w.L + out, z0, z1, 0, out, M_GRANITE, c);
    }
}
void quoins(Mesh& m, const Ring& r, float z0, float z1, float wd, float out) {
    for (size_t i = 0; i < r.size(); i++) {
        Wall w(r[i], r[(i + 1) % r.size()]);
        if (w.L < wd * 2.5f) continue;
        w.slab(m, -out, wd, z0, z1, 0, out, M_GRANITE, GRANITE);
        w.slab(m, w.L - wd, w.L + out, z0, z1, 0, out, M_GRANITE, GRANITE);
    }
}
void pyramid(Mesh& m, vec2 c, vec2 u, float h0, float z, float rise, Mat mt, Color col) {
    Ring r = rectRing(c, u, h0, h0);
    vec3 top = toWorld(c, z + rise);
    for (int k = 0; k < 4; k++) {
        vec3 a = toWorld(r[size_t(k)], z), b = toWorld(r[size_t(k + 1) % 4], z), n = normalize(cross(b - a, top - a));
        uint32_t i = m.vert(a, n, mt, 0, 0, col);
        m.vert(b, n, mt, 2 * h0, 0, col);
        m.vert(top, n, mt, h0, length(top - mix(a, b, .5f)), col);
        m.tri(i, i + 1, i + 2);
    }
}
void steps(Mesh& m, vec2 c, vec2 along, vec2 out, float half, float zTop, float zBot, float tread) {
    int n = std::max(1, int(std::ceil((zTop - zBot) / .17f)));
    float r = (zTop - zBot) / n;
    for (int k = 0; k < n; k++) {
        float d = tread * (n - k);
        vec2 p = c + out * (d / 2);
        m.box(p, along, half + (n - k) * .0f, d / 2, zBot - .3f, zBot + r * (k + 1), M_GRANITE, GRANITE);
    }
}

void disc(Mesh& m, const Wall& q, float c, float z, float rx, float ry, float out, Mat mt, Color col, int n) {
    vec3 N = q.N();
    uint32_t f = m.vert(q.P(c, z, out), N, mt, c, z, col);
    for (int s = 0; s <= n; s++) {
        float a = 2 * PI * s / n, x = c + rx * std::cos(a), y = z + ry * std::sin(a);
        m.vert(q.P(x, y, out), N, mt, x, y, col);
    }
    for (uint32_t s = 0; s < uint32_t(n); s++) m.tri(f, f + 1 + s, f + 2 + s);
}
void lunette(Mesh& m, const Wall& q, float c, float z, float rx, float ry, float o0, float o1, Mat mt, Color col,
             float inner) {
    const int K = 18;
    vec3 N = q.N();
    for (int k = 0; k < K; k++) {
        float a = PI * (K - k) / K, b = PI * (K - k - 1) / K;
        auto P = [&](float an, float s, float o) {
            return q.P(c + rx * s * std::cos(an), z + ry * s * std::sin(an), o);
        };
        vec2 ua(c + rx * std::cos(a), z), ub(c + rx * std::cos(b), z + ry * std::sin(b));
        m.quad(P(a, inner, o1), P(b, inner, o1), P(b, 1, o1), P(a, 1, o1), N, mt, col, ua, ub);
        if (inner <= 0) m.quad(P(b, inner, o0), P(a, inner, o0), P(a, 1, o0), P(b, 1, o0), -N, mt, col, ua, ub);
        vec3 n = normalize(q.D() * (std::cos((a + b) / 2) / rx) + vec3(0, std::sin((a + b) / 2) / ry, 0));
        m.quad(P(a, 1, o1), P(b, 1, o1), P(b, 1, o0), P(a, 1, o0), n, mt, col, {0, 0}, {rx * PI / K, o1 - o0});
        if (inner > 0)
            m.quad(P(b, inner, o1), P(a, inner, o1), P(a, inner, o0), P(b, inner, o0), -n, mt, col, {0, 0},
                   {rx * PI / K, o1 - o0});
    }
}
void arms(Mesh& m, const Wall& q, float c, float z, float h) {
    static const vec2 S[] = {{-.4f, .98f}, {-.42f, .5f}, {-.34f, .26f}, {-.18f, .09f}, {0, 0},
                             {.18f, .09f}, {.34f, .26f}, {.42f, .5f},   {.4f, .98f},   {0, .92f}};
    vec3 N = q.N();
    for (int g = 0; g < 2; g++) {
        float s = g ? .78f : 1.f, o = g ? .17f : .12f;
        Color col = g ? GRANITE_DK : GRANITE;
        uint32_t f = m.vert(q.P(c, z + h * .5f, o), N, M_GRANITE, 0, 0, col);
        for (int k = 0; k <= 10; k++) {
            vec2 p = S[k % 10];
            m.vert(q.P(c + p.x * s * h, z + h * (.5f + (p.y - .5f) * s), o), N, M_GRANITE, p.x, p.y, col);
        }
        for (uint32_t k = 0; k < 10; k++) m.tri(f, f + 1 + k, f + 2 + k);
    }
    q.slab(m, c - .3f * h, c + .3f * h, z + h * 1.02f, z + h * 1.12f, 0, .16f, M_GRANITE, GRANITE);
    for (int k = -2; k <= 2; k++)
        q.slab(m, c + (k * .135f - .045f) * h, c + (k * .135f + .045f) * h, z + h * 1.12f, z + h * 1.32f, 0, .14f,
               M_GRANITE, GRANITE);
    q.slab(m, c - .012f * h, c + .012f * h, z + h * .16f, z + h * .86f, .17f, .2f, M_GRANITE, GRANITE);
    q.slab(m, c - .3f * h, c + .3f * h, z + h * .52f, z + h * .56f, .17f, .2f, M_GRANITE, GRANITE);
}
void recess(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float d, Mat mt, Color c, Color side) {
    if (u1 - u0 < .02f) return;
    q.rect(m, u0, u1, z0, z1, -d, mt, c);
    m.quad(q.P(u0, z0, 0), q.P(u1, z0, 0), q.P(u1, z0, -d), q.P(u0, z0, -d), {0, 1, 0}, M_PLASTER, side, {u0, 0},
           {u1, d});
    m.quad(q.P(u0, z1, -d), q.P(u1, z1, -d), q.P(u1, z1, 0), q.P(u0, z1, 0), {0, -1, 0}, M_PLASTER, side.scale(.85f),
           {u0, 0}, {u1, d});
    m.quad(q.P(u0, z0, 0), q.P(u0, z0, -d), q.P(u0, z1, -d), q.P(u0, z1, 0), q.D(), M_PLASTER, side, {0, z0}, {d, z1});
    m.quad(q.P(u1, z0, -d), q.P(u1, z0, 0), q.P(u1, z1, 0), q.P(u1, z1, -d), -q.D(), M_PLASTER, side, {0, z0}, {d, z1});
}
Wall wallNear(const Ring& r, vec2 p) {
    size_t best = 0;
    float d = 1e9f;
    for (size_t i = 0; i < r.size(); i++) {
        vec2 a = r[i], e = r[(i + 1) % r.size()] - a;
        float q = length(p - (a + e * clampv(dot(p - a, e) / std::max(dot(e, e), 1e-6f), 0.f, 1.f)));
        if (q < d) {
            d = q;
            best = i;
        }
    }
    return Wall(r[best], r[(best + 1) % r.size()]);
}

// Square bell tower: shaft, belfry with round-headed openings, cornice, pinnacles and spire.
static void belfry(Mesh& m, vec2 c, vec2 u, float h, float z0, float zShaft, float zBell, float spire, Mat face,
                   Color faceCol, Mat spireMat, Color spireCol, bool pins, bool clock) {
    Ring r = rectRing(c, u, h, h);
    for (int k = 0; k < 4; k++) {
        Wall w(r[size_t(k)], r[size_t(k + 1) % 4]);
        w.rect(m, 0, w.L, z0, zShaft, 0, face, faceCol);
        float bw = w.L * .36f, H = zBell - zShaft;
        Open o{w.L / 2 - bw / 2, w.L / 2 + bw / 2, zShaft + H * .18f, zShaft + H * .84f, OK::Void, true, 0, 0};
        Trim t;
        t.w = .16f;
        t.out = .05f;
        t.col = GRANITE;
        t.reveal = GRANITE;
        pierce(m, w, zShaft, zBell, {o}, face, faceCol);
        dress(m, w, o, t);
        vec3 p = w.P(w.L / 2, zShaft + H * .5f, -.45f);
        m.tube(p + vec3(0, -.35f, 0), p + vec3(0, .1f, 0), .34f, .2f, 8, M_PLAIN, Color(112, 92, 52));
        m.tube(p + vec3(0, .1f, 0), p + vec3(0, .25f, 0), .2f, .06f, 8, M_PLAIN, Color(112, 92, 52));
        if (clock) {
            vec3 q = w.P(w.L / 2, zShaft - 1.3f, .05f), D = w.D(), N = w.N();
            uint32_t f = m.vert(q + N * .02f, N, M_PLAIN, 0, 0, Color(240, 238, 230));
            for (int s = 0; s <= 16; s++) {
                float a = 2 * PI * s / 16;
                m.vert(q + N * .02f + D * (.62f * std::cos(a)) + vec3(0, .62f * std::sin(a), 0), N, M_PLAIN, 0, 0,
                       Color(240, 238, 230));
            }
            for (uint32_t s = 0; s < 16; s++) m.tri(f, f + 1 + s, f + 2 + s);
            m.quad(q + N * .04f - D * .03f, q + N * .04f + D * .03f, q + N * .04f + D * .03f + vec3(0, .5f, 0),
                   q + N * .04f - D * .03f + vec3(0, .5f, 0), N, M_PLAIN, IRON, {0, 0}, {1, 1});
            m.quad(q + N * .04f + vec3(0, -.03f, 0), q + N * .04f + D * .36f + vec3(0, -.03f, 0),
                   q + N * .04f + D * .36f + vec3(0, .03f, 0), q + N * .04f + vec3(0, .03f, 0), N, M_PLAIN, IRON,
                   {0, 0}, {1, 1});
        }
    }
    quoins(m, r, z0, zBell, std::min(.6f, h * .24f), .07f);
    band(m, r, zShaft - .16f, zShaft + .14f, .16f);
    band(m, r, zBell - .1f, zBell + .34f, .28f);
    m.box(c, u, h + .27f, h + .27f, zBell + .3f, zBell + .36f, M_GRANITE, GRANITE);
    pyramid(m, c, u, h * .92f, zBell + .34f, spire, spireMat, spireCol);
    if (pins)
        for (int a = -1; a <= 1; a += 2)
            for (int b = -1; b <= 1; b += 2) pinnacle(m, c + u * (h * a) + perpL(u) * (h * b), u, zBell + .34f, .85f);
    m.tube(toWorld(c, zBell + .3f + spire - .25f), toWorld(c, zBell + .5f + spire), .1f, .1f, 6, M_GRANITE, GRANITE,
           true);
    vec3 q = toWorld(c, zBell + .45f + spire);
    vec2 v = perpL(u);
    m.box(c, v, .035f, .035f, q.y, q.y + 1.25f, M_PLAIN, IRON);
    m.box(c, v, .36f, .035f, q.y + .72f, q.y + .8f, M_PLAIN, IRON, true, true);
}

// ---------------------------------------------------------------- new parish church: tiled west front that narrows
// into one slim bell tower with an octagonal spire, white nave, low wings and the parish hall behind
static void chequer(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float out) {
    const float e = .16f;
    q.slab(m, u0, u1, z0, z1, 0, out, M_PLAIN, Color(44, 60, 112));
    int nu = std::max(1, int(std::lround((u1 - u0 - 2 * e) / .42f))),
        nz = std::max(1, int(std::lround((z1 - z0 - 2 * e) / .42f)));
    float du = (u1 - u0 - 2 * e) / float(nu), dz = (z1 - z0 - 2 * e) / float(nz);
    for (int i = 0; i < nu; i++)
        for (int j = 0; j < nz; j++)
            q.rect(m, u0 + e + du * float(i), u0 + e + du * float(i + 1), z0 + e + dz * float(j),
                   z0 + e + dz * float(j + 1), out + .006f, M_PLAIN,
                   (i + j) & 1 ? Color(236, 238, 238) : Color(176, 188, 204));
}
static void newChurch(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const vec2 A(-3.8f, -154.5f), B(-.6f, -143.9f);
    Frame f;
    f.o = mix(A, B, .5f);
    f.v = normalize(B - A);
    f.u = perpR(f.v);
    const float hv = length(B - A) / 2, z0 = std::max(w.ter.at(f.at(-1, 0)), w.ter.at(f.at(10, 0))) + .5f;
    const float eave = z0 + 8.4f, pitch = .58f, shoulder = z0 + 9.3f, neck = z0 + 12.9f, th = 2.15f, ts = z0 + 16.1f,
                tb = z0 + 20.5f, tip = z0 + 26.8f;
    const Color green(46, 98, 68);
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
    auto oval = [&](const Wall& q, float u, float z, float rx, float ry) {
        disc(m, q, u, z, rx + .17f, ry + .17f, .04f, M_GRANITE, GRANITE);
        disc(m, q, u, z, rx, ry, .055f, M_PLAIN, Color(40, 48, 60));
        q.slab(m, u - .02f, u + .02f, z - ry, z + ry, .05f, .075f, M_PLAIN, WHITE);
        q.slab(m, u - rx, u + rx, z - .02f, z + .02f, .05f, .075f, M_PLAIN, WHITE);
    };
    // nave
    Ring nave = R(0, 21.5f, -hv, hv);
    walls(m, nave, lo - .6f, z0, M_ASHLAR, GRANITE_DK);
    for (size_t i = 0; i < 4; i++) {
        Wall q(nave[i], nave[(i + 1) % 4]);
        if (std::fabs(dot(q.n, f.v)) < .9f) continue;
        std::vector<Open> o;
        for (int k = 0; k < 4; k++) {
            float c = q.L * (float(k) + .5f) / 4;
            o.push_back({c - .38f, c + .38f, z0 + 2.3f, z0 + 4.2f, OK::Stained, true, 0, uint32_t(k * 53)});
        }
        pierce(m, q, z0, eave, o, M_PLASTER, WHITE);
        for (auto& k : o) dress(m, q, k, t);
        for (int k = 0; k < 4; k++) oval(q, q.L * (float(k) + .5f) / 4, z0 + 6.3f, .62f, .46f);
        q.slab(m, 0, q.L, z0, z0 + .8f, 0, .08f, M_ASHLAR, GRANITE);
        q.slab(m, 0, q.L, eave - .3f, eave, 0, .2f, M_GRANITE, GRANITE);
    }
    gableRoof(m, f.at(11.5f, 0), f.u, 10.7f, hv, 0, .4f, eave + .05f, pitch, TILES, GRANITE, WHITE);
    // chancel, sacristies and side rooms: lower, under their own roofs
    auto wing = [&](float a0, float a1, float b0, float b1, float ev, int n) {
        Ring r = R(a0, a1, b0, b1);
        walls(m, r, lo - .6f, z0, M_ASHLAR, GRANITE_DK);
        for (size_t i = 0; i < 4; i++) {
            Wall q(r[i], r[(i + 1) % 4]);
            std::vector<Open> o;
            for (int k = 0; k < n && std::fabs(dot(q.n, f.v)) > .9f; k++) {
                float c = q.L * (float(k) + .5f) / float(n);
                o.push_back({c - .5f, c + .5f, z0 + 1.5f, z0 + 3.4f, OK::Window, false, 0, uint32_t(k * 31 + 3)});
            }
            pierce(m, q, z0, ev, o, M_PLASTER, WHITE);
            for (auto& k : o) dress(m, q, k, t);
            q.slab(m, 0, q.L, z0, z0 + .6f, 0, .07f, M_ASHLAR, GRANITE);
        }
        quoins(m, r, z0, ev, .5f, .06f);
        band(m, r, ev - .2f, ev + .05f, .16f);
        return r;
    };
    hipRoof(m, wing(21.4f, 38.3f, -11.9f, 5.2f, z0 + 7.2f, 4), .4f, z0 + 7.45f, .42f, 6, TILES, WHITE);
    for (float a : {21.8f, 30.4f}) {
        wing(a, a + 7.9f, 5.1f, 12.4f, z0 + 5.2f, 2);
        gableRoof(m, f.at(a + 3.95f, 7.4f), f.v, 5.f, 3.95f, .3f, .35f, z0 + 5.25f, .5f, TILES, GRANITE, WHITE);
    }
    // the west front: u runs from the north corner to the south corner
    Wall q(f.at(0, hv), f.at(0, -hv));
    const float c = q.L / 2, L = q.L;
    q.rect(m, 0, L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
    Open door{c - 1.4f, c + 1.4f, z0 + .02f, z0 + 4.7f, OK::Door, true, 0, 0};
    std::vector<Open> lights = {{c - 1.75f, c - .98f, z0 + 6.6f, z0 + 9.9f, OK::Stained, true, 0, 11},
                                {c - .5f, c + .5f, z0 + 6.6f, z0 + 11.f, OK::Stained, true, 0, 77},
                                {c + .98f, c + 1.75f, z0 + 6.6f, z0 + 9.9f, OK::Stained, true, 0, 40}};
    {  // wall up to the neck, narrowing above the shoulders
        std::vector<Open> all = lights;
        all.push_back(door);
        Wall mid = part(q, c - th, c + th);
        for (auto* o : {&all[0], &all[1], &all[2], &all[3]}) {
            o->u0 -= c - th;
            o->u1 -= c - th;
        }
        pierce(m, mid, z0, neck, all, M_ASHLAR, GRANITE);
        Trim k = t;
        k.w = .24f;
        k.out = .12f;
        k.reveal = GRANITE;
        for (auto& o : all) {
            if (o.kind == OK::Door) {
                k.w = .5f;
                k.out = .26f;
            }
            dress(m, mid, o, k);
        }
        for (int s = 0; s < 2; s++) {
            float a = s ? c + th : 0, e = s ? L : c - th, za = s ? neck - .4f : shoulder,
                  zb = s ? shoulder : neck - .4f;
            q.rect(m, a, e, z0, shoulder, 0, M_ASHLAR, GRANITE);
            vec3 N = q.N();
            uint32_t v = m.vert(q.P(a, shoulder, 0), N, M_ASHLAR, a, shoulder, GRANITE);
            m.vert(q.P(e, shoulder, 0), N, M_ASHLAR, e, shoulder, GRANITE);
            m.vert(q.P(e, zb, 0), N, M_ASHLAR, e, zb, GRANITE);
            m.vert(q.P(a, za, 0), N, M_ASHLAR, a, za, GRANITE);
            m.tri(v, v + 1, v + 2);
            m.tri(v, v + 2, v + 3);
            // back of the shoulder and its coping
            vec3 p0 = q.P(a, za, 0), p1 = q.P(e, zb, 0), up(0, .3f, 0), in = q.P(0, 0, -.55f) - q.P(0, 0, .22f);
            vec3 o0 = q.P(a, za, .22f), o1 = q.P(e, zb, .22f);
            m.quad(o0, o1, o1 + up, o0 + up, N, M_GRANITE, GRANITE, {0, 0}, {4, .3f});
            m.quad(o0 + up, o1 + up, o1 + up + in, o0 + up + in, M_GRANITE, GRANITE);
            m.quad(o1 + in, o0 + in, o0 + in + up, o1 + in + up, -N, M_GRANITE, GRANITE, {0, 0}, {4, .3f});
            m.quad(p1 + in * .7f + vec3(0, .1f, 0), p0 + in * .7f + vec3(0, .1f, 0), q.P(a, eave - .5f, -.5f),
                   q.P(e, eave - .5f, -.5f), -N, M_PLASTER, WHITE, {0, 0}, {4, 4});
            float x = s ? L - .55f : .55f;  // scroll at the foot of the slope
            Wall g = part(q, 0, L, .24f);
            disc(m, g, x, shoulder + .55f, .52f, .52f, 0, M_GRANITE, GRANITE);
            disc(m, g, x, shoulder + .55f, .2f, .2f, .03f, M_GRANITE, GRANITE_DK, 12);
        }
    }
    q.slab(m, 0, c - 2.f, z0, z0 + 1.f, 0, .14f, M_ASHLAR, GRANITE);
    q.slab(m, c + 2.f, L, z0, z0 + 1.f, 0, .14f, M_ASHLAR, GRANITE);
    for (float u : {0.f, L - .8f}) q.slab(m, u, u + .8f, z0, shoulder + .05f, 0, .2f, M_GRANITE, GRANITE);
    for (float u : {c - 2.75f, c + 2.25f}) q.slab(m, u, u + .5f, z0, neck - .5f, 0, .2f, M_GRANITE, GRANITE);
    chequer(m, q, .98f, c - 2.92f, z0 + 1.35f, z0 + 5.1f, .04f);
    chequer(m, q, .98f, c - 2.92f, z0 + 5.6f, z0 + 8.9f, .04f);
    chequer(m, q, c + 2.92f, L - .98f, z0 + 1.35f, z0 + 5.1f, .04f);
    chequer(m, q, c + 2.92f, L - .98f, z0 + 5.6f, z0 + 8.9f, .04f);
    q.slab(m, c - 2.3f, c + 2.3f, z0 + 5.65f, z0 + 5.92f, 0, .85f, M_GRANITE, GRANITE);  // ledge on corbels
    for (int k = 0; k < 6; k++) {
        float u = c - 1.95f + .78f * float(k);
        q.slab(m, u - .11f, u + .11f, z0 + 5.25f, z0 + 5.65f, 0, .55f, M_GRANITE, GRANITE);
    }
    q.slab(m, c - .02f, c + .02f, z0, z0 + 3.3f, -.3f, -.25f, M_PLAIN, Color(20, 40, 28));
    q.slab(m, c - 1.4f, c + 1.4f, z0 + 3.25f, z0 + 3.4f, -.3f, -.2f, M_GRANITE, GRANITE);
    // tower: tiled clock stage, open granite belfry, octagonal spire
    const vec2 tc = f.at(th - .1f, 0);
    Ring sq = rectRing(tc, f.u, th, th), bell = rectRing(tc, f.u, th - .22f, th - .22f);
    for (size_t i = 0; i < 4; i++) {
        Wall k(sq[i], sq[(i + 1) % 4]);
        k.rect(m, 0, k.L, dot(k.n, f.u) < -.9f ? neck - .3f : eave, ts, 0, M_ASHLAR, GRANITE);
        chequer(m, k, .55f, k.L - .55f, neck + .35f, ts - .3f, .04f);
        disc(m, k, k.L / 2, neck + 1.75f, .86f, .86f, .09f, M_GRANITE, GRANITE);
        disc(m, k, k.L / 2, neck + 1.75f, .72f, .72f, .11f, M_PLAIN, Color(242, 240, 232));
        for (int h = 0; h < 12; h++) {
            float a = PI * float(h) / 6;
            float x = k.L / 2 + .6f * std::sin(a), z = neck + 1.75f + .6f * std::cos(a);
            k.slab(m, x - .03f, x + .03f, z - .05f, z + .05f, .11f, .12f, M_PLAIN, IRON);
        }
        k.slab(m, k.L / 2 - .03f, k.L / 2 + .03f, neck + 1.7f, neck + 2.28f, .11f, .13f, M_PLAIN, IRON);
        k.slab(m, k.L / 2 - .03f, k.L / 2 + .4f, neck + 1.72f, neck + 1.78f, .11f, .13f, M_PLAIN, IRON);
        Wall e(bell[i], bell[(i + 1) % 4]);
        Open o{e.L / 2 - .72f, e.L / 2 + .72f, ts + .85f, tb - .75f, OK::Void, true, 0, 0};
        Trim g = t;
        g.reveal = GRANITE;
        g.out = .08f;
        pierce(m, e, ts, tb, {o}, M_ASHLAR, GRANITE);
        dress(m, e, o, g);
        vec3 p = e.P(e.L / 2, ts + 2.f, -.42f);
        m.tube(p + vec3(0, -.42f, 0), p + vec3(0, .15f, 0), .42f, .24f, 10, M_PLAIN, Color(116, 96, 56));
        m.tube(p + vec3(0, .15f, 0), p + vec3(0, .32f, 0), .24f, .06f, 10, M_PLAIN, Color(116, 96, 56));
    }
    quoins(m, sq, eave, ts, .5f, .07f);
    quoins(m, bell, ts, tb, .45f, .07f);
    band(m, sq, neck - .1f, neck + .16f, .14f);
    band(m, sq, ts - .16f, ts + .22f, .26f);
    m.box(tc, f.u, th + .24f, th + .24f, ts + .1f, ts + .24f, M_GRANITE, GRANITE);
    band(m, bell, tb - .12f, tb + .3f, .28f);
    m.box(tc, f.u, th + .04f, th + .04f, tb + .1f, tb + .32f, M_GRANITE, GRANITE);
    for (vec2 p : bell) pinnacle(m, mix(p, tc, .02f), f.u, tb + .3f, .85f);
    m.tube(toWorld(tc, tb + .3f), toWorld(tc, tb + 1.1f), 1.62f, 1.5f, 8, M_ASHLAR, GRANITE);
    m.tube(toWorld(tc, tb + 1.1f), toWorld(tc, tb + 1.28f), 1.66f, 1.58f, 8, M_GRANITE, GRANITE);
    m.tube(toWorld(tc, tb + 1.28f), toWorld(tc, tip), 1.5f, .1f, 8, M_ASHLAR, GRANITE);
    m.tube(toWorld(tc, tip - .1f), toWorld(tc, tip + .22f), .17f, .17f, 8, M_GRANITE, GRANITE, true);
    m.tube(toWorld(tc, tip + .2f), toWorld(tc, tip + 1.5f), .035f, .03f, 6, M_PLAIN, IRON);
    m.box(tc, f.v, .42f, .03f, tip + .85f, tip + .91f, M_PLAIN, IRON, true, true);
    m.box(tc + f.v * .1f, f.v, .3f, .025f, tip + 1.3f, tip + 1.62f, M_PLAIN, IRON, true, true);  // weathercock
    steps(m, f.at(0, 0), f.v, -f.u, 3.2f, z0, std::min(z0 - .1f, w.ter.at(f.at(-1.8f, 0)) + .02f), .42f);
    {  // statue on a column on the lawn to the north
        vec2 p = f.at(-5.5f, 19.f);
        float z = w.ter.at(p);
        m.box(p, f.u, .7f, .7f, z - .4f, z + .55f, M_GRANITE, GRANITE);
        m.box(p, f.u, .45f, .45f, z + .55f, z + 1.1f, M_GRANITE, GRANITE);
        m.tube(toWorld(p, z + 1.1f), toWorld(p, z + 3.9f), .26f, .22f, 12, M_GRANITE, GRANITE);
        m.box(p, f.u, .36f, .36f, z + 3.9f, z + 4.1f, M_GRANITE, GRANITE);
        m.tube(toWorld(p, z + 4.1f), toWorld(p, z + 5.35f), .27f, .15f, 10, M_PLAIN, WHITE);
        m.tube(toWorld(p, z + 5.35f), toWorld(p, z + 5.65f), .13f, .1f, 10, M_PLAIN, WHITE, true);
    }
}

static void parishHall(const World& w, const Building& b, Mesh& m) {  // plain white block behind the church
    OBB o = orientedBox(b.fp);
    const vec2 u = o.hu > o.hv ? o.u : o.v;
    const float hu = std::max(o.hu, o.hv), hv = std::min(o.hu, o.hv);
    Ring r = rectRing(o.c, u, hu, hv);
    float lo, hi;
    w.ter.range(r, lo, hi);
    const float h0 = hi + .2f, h1 = h0 + 6.4f;
    Trim t;
    t.depth = .25f;
    t.reveal = WHITE;
    t.door = Color(92, 58, 36);
    for (size_t i = 0; i < 4; i++) {
        Wall q(r[i], r[(i + 1) % 4]);
        std::vector<Open> g;
        const bool lng = q.L > 20;
        for (int k = 0; k < 9 && lng; k++)
            for (float z : {h0 + 1.f, h1 - 2.3f}) {
                float x = q.L * (float(k) + .5f) / 9;
                g.push_back({x - .8f, x + .8f, z, z + 1.35f, OK::Window, false, 0, uint32_t(k * 17 + int(z))});
            }
        if (!lng) g.push_back({q.L / 2 - .9f, q.L / 2 + .9f, h0 + .02f, h0 + 2.4f, OK::Door, false, 0, 0});
        q.rect(m, 0, q.L, lo - .7f, h0, 0, M_PLASTER, Color(206, 200, 190));
        pierce(m, q, h0, h1, g, M_PLASTER, WHITE);
        for (auto& k : g) dress(m, q, k, t);
    }
    gableRoof(m, o.c, u, hu, hv, .3f, .35f, h1, .3f, Color(142, 66, 58), WHITE, WHITE);
}

// ---------------------------------------------------------------- chapels and village churches
struct ChurchSpec {
    vec2 front;
    vec2 u;
    float len, half;
    float eave = 6.4f, pitch = .6f;
    int tower = 0;
    float towerHalf = 1.55f, towerH = 11.5f, spire = 2.6f;
    float chancel = .32f;
    bool quatrefoil = false, brokenPediment = false, lateral = false;
    float lateralAt = 0;
    Color wall = WHITE;
    Mat mat = M_PLASTER;  // bare masonry: M_ASHLAR
    Color door{84, 34, 28};
    bool square = false;     // square window over the door
    bool bulb = false;       // bulb-shaped tower top
    bool bellGable = false;  // small bell gable on the chancel
    float base = 0;
    bool whiteFront = false;  // plastered front on a church of bare stone
};

static void quatrefoil(Mesh& m, const Wall& q, float c, float z, float s) {  // four-lobed oculus in a granite surround
    vec3 N = q.N(), D = q.D();
    auto disc = [&](float x, float y, float r, float out, Mat mt, Color col) {
        vec3 p = q.P(c + x, z + y, out);
        uint32_t f = m.vert(p, N, mt, 0, 0, col);
        for (int k = 0; k <= 14; k++) {
            float a = 2 * PI * k / 14;
            m.vert(p + D * (r * std::cos(a)) + vec3(0, r * std::sin(a), 0), N, mt, r * std::cos(a), r * std::sin(a),
                   col);
        }
        for (uint32_t k = 0; k < 14; k++) m.tri(f, f + 1 + k, f + 2 + k);
    };
    for (int g = 0; g < 2; g++) {
        float r = g ? s * .5f : s * .5f + .13f, o = g ? .05f : .035f;
        Mat mt = g ? M_PLAIN : M_GRANITE;
        Color col = g ? Color(38, 44, 52) : GRANITE;
        disc(s * .42f, 0, r, o, mt, col);
        disc(-s * .42f, 0, r, o, mt, col);
        disc(0, s * .42f, r, o, mt, col);
        disc(0, -s * .42f, r, o, mt, col);
    }
}

static void church(const World& w, const ChurchSpec& s, Mesh& m) {
    Frame f{s.front, s.u, perpL(s.u)};
    Ring all = {f.at(0, -s.half), f.at(s.len, -s.half), f.at(s.len, s.half), f.at(0, s.half)};
    float lo, hi;
    w.ter.range(all, lo, hi);
    const float z0 = s.base > 0 ? s.base : hi + .25f, eave = z0 + s.eave, naveL = s.len * (1 - s.chancel);
    const float ch = s.half - .85f, ce = eave - 1.2f;
    Trim t;
    t.w = .2f;
    t.out = .05f;
    t.col = GRANITE;
    t.depth = .28f;
    t.reveal = s.wall;
    t.door = s.door;
    auto block = [&](float a0, float a1, float hw, float ev, bool front) {
        Ring r = {f.at(a0, -hw), f.at(a1, -hw), f.at(a1, hw), f.at(a0, hw)};
        walls(m, r, lo - .6f, z0, M_ASHLAR, GRANITE_DK);
        for (size_t i = 0; i < 4; i++) {
            Wall q(r[i], r[(i + 1) % 4]);
            float d = dot(q.n, f.u);
            std::vector<Open> o;
            float c = q.L / 2;
            if (front && d < -.9f) {
                o.push_back({c - .75f, c + .75f, z0 + .02f, z0 + 2.9f, OK::Door, false, 0, 0});
                if (!s.quatrefoil)
                    o.push_back(
                        {c - .5f, c + .5f, z0 + 4.f, z0 + (s.square ? 5.1f : 5.5f), OK::Stained, !s.square, 0, 5});
            } else if (std::fabs(d) < .3f) {
                int n = std::max(1, int(q.L / 5.2f));
                for (int k = 0; k < n; k++) {
                    float e = q.L * (k + .5f) / n;
                    o.push_back({e - .42f, e + .42f, z0 + ev - eave + s.eave - 3.f, z0 + ev - eave + s.eave - 1.1f,
                                 OK::Stained, false, 0, uint32_t(k * 31 + int(i))});
                    if (front && k == n - 1 && d * 0 == 0 && i == 0)
                        o.push_back({e + 1.2f, e + 2.2f, z0, z0 + 2.2f, OK::Door, false, 0, 0});
                }
            } else if (!front && d < 0) continue;
            const bool plaster = front && d < -.9f && s.whiteFront;
            pierce(m, q, z0, ev, o, plaster ? M_PLASTER : s.mat, plaster ? WHITE : s.wall);
            for (auto& k : o) dress(m, q, k, t);
            q.slab(m, 0, q.L, z0, z0 + .55f, 0, .06f, M_GRANITE, GRANITE);
        }
        quoins(m, r, z0, ev, .5f, .07f);
        band(m, r, ev - .22f, ev + .04f, .16f);
        gableRoof(m, f.at((a0 + a1) / 2, 0), f.u, (a1 - a0) / 2, hw, front ? .02f : .12f, .4f, ev + .05f, s.pitch,
                  TILES, GRANITE, s.wall, s.mat);
    };
    block(0, naveL, s.half, eave, true);
    block(naveL - .1f, s.len, ch, ce, false);
    Wall q(f.at(0, s.half), f.at(0, -s.half));
    float c = q.L / 2, rise = s.half * s.pitch + .35f;
    pediment(m, q, 0, q.L, eave + .1f, rise, .3f, M_GRANITE, GRANITE, s.whiteFront ? WHITE : s.wall);
    if (s.bellGable) {  // at the far end, with its own small pinnacles
        Wall g(f.at(s.len - .3f, -ch), f.at(s.len - .3f, ch));
        const float zg = ce + ch * s.pitch + .1f, k = g.L / 2;
        for (float a : {k - .75f, k + .4f})
            g.slab(m, a, a + .35f, zg - .9f, zg + 1.25f, -.25f, .25f, M_GRANITE, GRANITE);
        g.slab(m, k - .85f, k + .85f, zg + 1.25f, zg + 1.5f, -.3f, .3f, M_GRANITE, GRANITE);
        vec3 p = g.P(k, zg + .55f, 0);
        m.tube(p + vec3(0, -.3f, 0), p + vec3(0, .35f, 0), .27f, .13f, 8, M_PLAIN, Color(112, 92, 52));
        cross3(m, g.at(k), g.d, zg + 1.5f, .8f, GRANITE);
        for (float a : {-1.f, 1.f}) pinnacle(m, f.at(s.len - .1f, (ch - .1f) * a), f.u, ce + .2f, .95f);
    }
    cross3(m, f.at(.12f, 0), f.v, eave + rise + .35f, 1.35f, GRANITE);
    for (float k : {-1.f, 1.f}) pinnacle(m, f.at(.15f, (s.half - .1f) * k), f.u, eave + .25f, 1.05f);
    if (s.brokenPediment) {  // door: raking cornices that stop short of the middle
        float zt = z0 + 3.25f;
        q.slab(m, c - 1.15f, c + 1.15f, z0 + 3.1f, zt, 0, .22f, M_GRANITE, GRANITE);
        vec3 v(0, .2f, 0);
        for (int k = -1; k <= 1; k += 2) {
            vec3 a = q.P(c + 1.2f * k, zt, .24f), b = q.P(c + .42f * k, zt + .62f, .24f), a0 = q.P(c + 1.2f * k, zt, 0),
                 b0 = q.P(c + .42f * k, zt + .62f, 0);
            m.quad(a, b, b + v, a + v, q.N(), M_GRANITE, GRANITE, {0, 0}, {1, .2f});
            m.quad(a + v, b + v, b0 + v, a0 + v, {0, 1, 0}, M_GRANITE, GRANITE, {0, 0}, {1, .24f});
            m.quad(b, b0, b0 + v, b + v, q.D() * float(-k), M_GRANITE, GRANITE, {0, 0}, {.24f, .2f});
        }
        q.slab(m, c - .14f, c + .14f, zt, zt + .75f, 0, .16f, M_GRANITE, GRANITE);
    } else q.slab(m, c - 1.2f, c + 1.2f, z0 + 3.15f, z0 + 3.4f, 0, .22f, M_GRANITE, GRANITE);
    if (s.quatrefoil) {
        quatrefoil(m, q, c, z0 + 5.05f, .62f);
        for (float k : {-1.f, 1.f}) quatrefoil(m, q, c + k * s.half * .58f, z0 + 2.1f, .42f);
    }
    steps(m, f.at(0, 0), f.v, -f.u, 1.5f, z0, std::min(z0 - .1f, w.ter.at(f.at(-1.2f, 0)) + .02f));
    if (s.tower) {
        float side = float(s.tower), a = s.lateral ? s.lateralAt : s.towerHalf + .1f;
        vec2 tc = f.at(a, side * (s.half + s.towerHalf - .05f));
        float zt = z0 + s.towerH;
        walls(m, rectRing(tc, f.u, s.towerHalf, s.towerHalf), w.ter.at(tc) - .8f, z0, M_ASHLAR, GRANITE_DK);
        belfry(m, tc, f.u, s.towerHalf, z0, zt - 3.1f, zt, s.bulb ? .5f : s.spire, s.mat, s.wall, M_GRANITE, GRANITE,
               true, s.towerHalf > 1.7f && s.mat == M_PLASTER);
        if (s.bulb) {  // onion of dressed stone on a short drum
            static const vec2 prof[] = {{.62f, .3f},   {.7f, .7f},   {.86f, 1.15f}, {.84f, 1.6f},
                                        {.62f, 2.05f}, {.34f, 2.4f}, {.16f, 2.75f}, {.07f, 3.2f}};
            for (int k = 0; k < 7; k++)
                m.tube(toWorld(tc, zt + .2f + prof[k].y), toWorld(tc, zt + .2f + prof[k + 1].y),
                       prof[k].x * s.towerHalf, prof[k + 1].x * s.towerHalf, 14, M_GRANITE, GRANITE);
            cross3(m, tc, f.v, zt + 3.3f, 1.1f, IRON);
        }
    }
}

static ChurchSpec specFromBox(const World& w,
                              const Building& b) {  // village church: long axis, front towards the street
    OBB o = orientedBox(b.fp);
    ChurchSpec s;
    vec2 a = o.c - o.u * o.hu, c = o.c + o.u * o.hu;
    auto open = [&](vec2 p, vec2 d) {
        for (float k = 2; k < 40; k += 2)
            if (w.occ.get(p + d * k) & (OC_ROAD | OC_WALK)) return k;
        return 60.f;
    };
    float da = open(a, -o.u) + (o.u.x > 0 ? 0.f : 8.f), dc = open(c, o.u) + (o.u.x < 0 ? 0.f : 8.f);
    bool flip = dc < da;
    s.u = flip ? -o.u : o.u;
    float tw = o.hv > 4.7f ? 1.7f : 1.45f;
    s.tower = 1;
    s.towerHalf = tw;
    s.half = o.hv - tw;
    s.len = 2 * o.hu;
    vec2 v = perpL(s.u);
    s.front = (flip ? c : a) - v * tw;
    s.towerH = 12.5f;
    return s;
}

void meshLandmark(const World& w, const Building& b, Mesh& m) {
    switch (b.landmark) {
        case LM_LIBRARY: meshLibrary(w, b, m); break;
        case LM_MANOR: meshManor(w, b, m); break;
        case LM_NEWCHURCH: newChurch(w, b, m); break;
        case LM_HALL: parishHall(w, b, m); break;
        case LM_CHAPEL: {  // Santo Antonio: bare granite, gabled front to the south-west, terrace with a low wall
            OBB o = orientedBox(b.fp);
            ChurchSpec s;
            s.u = o.u.y > 0 ? o.u : -o.u;
            s.half = o.hv;
            s.len = 2 * o.hu;
            s.front = o.c - s.u * o.hu;
            s.eave = 5.6f;
            s.pitch = .62f;
            s.quatrefoil = s.brokenPediment = s.bellGable = true;
            s.chancel = .27f;
            s.mat = M_RUBBLE;
            s.wall = Color(250, 244, 232);
            s.whiteFront = true;
            float lo, hi;
            const vec2 v = perpL(s.u);
            Ring yard = rectRing(o.c - s.u * .6f - v * 1.4f, s.u, o.hu + 3.2f, o.hv + 2.6f);
            w.ter.range(yard, lo, hi);
            s.base = hi + .35f;
            walls(m, yard, lo - .7f, s.base - .12f, M_RUBBLE, Color(250, 244, 232));
            {
                Poly p;
                p.outer = yard;
                Ring q;
                std::vector<uint32_t> ix;
                triangulate(p, q, ix);
                uint32_t f = uint32_t(m.v.size());
                for (vec2 a : q) m.vert(toWorld(a, s.base - .12f), {0, 1, 0}, M_SETT, a.x, a.y, Color(224, 214, 200));
                for (uint32_t k : ix) m.i.push_back(f + k);
            }
            band(m, yard, s.base - .3f, s.base - .1f, .07f);
            church(w, s, m);
            for (size_t i = 0; i < 4; i++) {  // parapet, open in front of the door
                Wall q(yard[i], yard[(i + 1) % 4]);
                if (dot(q.n, s.u) > -.9f) {
                    q.slab(m, 0, q.L, s.base - .12f, s.base + .55f, -.32f, 0, M_RUBBLE, Color(250, 244, 232));
                    continue;
                }
                const float c = dot(s.front - q.a, q.d);
                q.slab(m, 0, c - 1.9f, s.base - .12f, s.base + .55f, -.32f, 0, M_RUBBLE, Color(250, 244, 232));
                q.slab(m, c + 1.9f, q.L, s.base - .12f, s.base + .55f, -.32f, 0, M_RUBBLE, Color(250, 244, 232));
                for (float k : {-1.f, 1.f}) {
                    vec2 p = q.at(c + 2.1f * k, -.16f);
                    m.box(p, s.u, .26f, .26f, s.base - .12f, s.base + .75f, M_GRANITE, GRANITE);
                    for (int j = 0; j < 7; j++) {  // a ball of granite
                        const float a = -1 + 2.f * float(j) / 7, e = a + 2.f / 7;
                        m.tube(toWorld(p, s.base + 1.02f + a * .27f), toWorld(p, s.base + 1.02f + e * .27f),
                               .27f * std::sqrt(std::max(0.f, 1 - a * a)), .27f * std::sqrt(std::max(0.f, 1 - e * e)), 16,
                               M_GRANITE, GRANITE);
                    }
                }
                steps(m, q.at(c), q.d, q.n, 1.8f, s.base - .12f,
                      std::min(s.base - .3f, w.ter.at(q.at(c, 1.6f)) + .02f));
            }
            break;
        }
        case LM_OLDCHURCH: {
            ChurchSpec s;
            vec2 A(402.4f, -684.7f), B(400.8f, -678.8f), C(421.4f, -673.2f);
            s.front = mix(A, B, .5f);
            s.u = normalize(C - B);
            s.half = length(B - A) / 2;
            s.len = length(C - B);
            s.eave = 5.6f;
            s.tower = -1;  // beside the front, on its right
            s.towerHalf = 1.5f;
            s.towerH = 11.6f;
            s.spire = 3.2f;
            s.chancel = .36f;
            s.mat = M_RUBBLE;
            s.wall = Color(236, 230, 218);
            s.door = Color(44, 92, 62);
            s.square = true;
            church(w, s, m);
            break;
        }
        case LM_BARBUDO: {
            ChurchSpec s;
            vec2 A(-1291.6f, -125.6f), B(-1283.6f, -117.7f);
            vec2 v = normalize(B - A);
            s.u = perpR(v);
            s.towerHalf = 1.85f;
            s.half = length(B - A) / 2 - .4f;
            s.front = mix(A, B, .5f);
            s.len = 30.4f;
            s.eave = 6.8f;
            s.tower = 1;
            s.lateral = true;
            s.lateralAt = 15.f;
            s.towerH = 15.5f;
            s.bulb = true;
            church(w, s, m);
            break;
        }
        case LM_RURALCHURCH: church(w, specFromBox(w, b), m); break;
        case LM_TOWNHALL:
            meshTownHall(w, b, m);
            meshSquares(w, m);
            break;
        case LM_COURT: meshCourt(w, b, m); break;
        default: break;
    }
}

}  // namespace vv
