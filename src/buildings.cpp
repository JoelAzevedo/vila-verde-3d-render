// Generic building generator: turns a footprint, a use and a seed into a believable Minho building.
#include "front.h"

namespace vv {

float h01(uint64_t seed, int a, int b, int c) {
    return (mix64(seed ^ uint64_t(a + 1) * 0x9E37 ^ uint64_t(b + 1) * 0xA5A5F1 ^ uint64_t(c + 1) * 0xC3D2E1F0ull) >>
            40) *
           (1.f / 16777216.f);
}

// ---- walls and openings ---------------------------------------------------------------------------------------------
void pierce(Mesh& m, const Wall& w, float z0, float z1, const std::vector<Open>& o, Mat mat, Color c) {
    std::vector<float> us = {0, w.L};
    for (auto& q : o) {
        us.push_back(q.u0);
        us.push_back(q.u1);
    }
    std::sort(us.begin(), us.end());
    for (size_t k = 0; k + 1 < us.size(); k++) {
        float a = us[k], b = us[k + 1], mid = (a + b) / 2, z = z0;
        if (b - a < .004f) continue;
        std::vector<const Open*> in;
        for (auto& q : o)
            if (q.u0 < mid && q.u1 > mid) in.push_back(&q);
        std::sort(in.begin(), in.end(), [](const Open* p, const Open* q) { return p->z0 < q->z0; });
        for (auto* q : in) {
            w.rect(m, a, b, z, std::min(z1, q->z0), 0, mat, c);
            z = std::max(z, q->z1);
        }
        w.rect(m, a, b, z, z1, 0, mat, c);
    }
    for (auto& q : o)
        if (q.arch) {  // spandrels turn the square head into a round one
            float r = (q.u1 - q.u0) / 2, uc = (q.u0 + q.u1) / 2, zs = q.z1 - r;
            const int N = 12;
            for (int k = 0; k < N; k++) {
                float a0 = PI * k / N, a1 = PI * (k + 1) / N, x0 = uc - r * std::cos(a0), x1 = uc - r * std::cos(a1),
                      y0 = zs + r * std::sin(a0), y1 = zs + r * std::sin(a1);
                uint32_t f = m.vert(w.P(x0, y0), w.N(), mat, x0, y0, c);
                m.vert(w.P(x1, y1), w.N(), mat, x1, y1, c);
                m.vert(w.P(x1, q.z1), w.N(), mat, x1, q.z1, c);
                m.vert(w.P(x0, q.z1), w.N(), mat, x0, q.z1, c);
                m.tri(f, f + 1, f + 2);
                m.tri(f, f + 2, f + 3);
            }
        }
}

void dress(Mesh& m, const Wall& w, const Open& o, const Trim& t) {
    float d = -t.depth, W = o.u1 - o.u0, H = o.z1 - o.z0;
    if (W < .05f || H < .05f) return;
    if (o.kind == OK::Void) d = -.6f;
    vec3 N = w.N(), D = w.D();
    Color rv = t.reveal;
    // reveals
    m.quad(w.P(o.u0, o.z0, 0), w.P(o.u0, o.z0, d), w.P(o.u0, o.z1, d), w.P(o.u0, o.z1, 0), D, M_PLASTER, rv, {0, 0},
           {-d, H});
    m.quad(w.P(o.u1, o.z0, d), w.P(o.u1, o.z0, 0), w.P(o.u1, o.z1, 0), w.P(o.u1, o.z1, d), -D, M_PLASTER, rv, {0, 0},
           {-d, H});
    m.quad(w.P(o.u0, o.z1, d), w.P(o.u1, o.z1, d), w.P(o.u1, o.z1, 0), w.P(o.u0, o.z1, 0), {0, -1, 0}, M_PLASTER,
           rv.scale(.8f), {0, 0}, {W, -d});
    m.quad(w.P(o.u0, o.z0, 0), w.P(o.u1, o.z0, 0), w.P(o.u1, o.z0, d), w.P(o.u0, o.z0, d), {0, 1, 0},
           t.sill ? t.mat : M_PLASTER, t.sill ? t.col : rv, {0, 0}, {W, -d});
    // infill. For glass the colour carries: size / 4 m, a random byte, and how far the roller shutter is down
    vec2 a(0, 0), b(W, H);
    const int style = o.z1 - o.z0 > 2.1f && !t.pane ? 1 : t.pane;
    const uint8_t rnd = uint8_t(o.kind == OK::Shop || o.kind == OK::Stained
                                    ? o.h & 255
                                    : uint32_t(t.glass ? 4 : t.frameNo) << 5 | uint32_t(style) << 3 | (o.h & 7));
    auto leaf = [&](Mat mt, Color c) {
        m.quad(w.P(o.u0, o.z0, d), w.P(o.u1, o.z0, d), w.P(o.u1, o.z1, d), w.P(o.u0, o.z1, d), N, mt, c, a, b);
    };
    Color size(int(W / 4 * 255), int(H / 4 * 255), rnd,
               int(clampv(o.shut, 0.f, 1.f) * 127) | (t.shutter.r + t.shutter.g + t.shutter.b < 420 ? 128 : 0));
    switch (o.kind) {
        case OK::Window:
        case OK::French:
        case OK::Arch: leaf(M_GLASS, size); break;
        case OK::Shop: leaf(M_SHOP, size.withA(255)); break;
        case OK::Stained: leaf(M_STAINED, size); break;
        case OK::Door: leaf(M_DOOR, t.door.withA(255)); break;
        case OK::Garage: leaf(M_METAL, t.shutter.scale(.96f)); break;
        case OK::Louvre: leaf(M_METAL, Color(92, 70, 52)); break;
        case OK::Blind: leaf(M_PLASTER, rv.scale(.92f)); break;
        case OK::Void: leaf(M_PLAIN, Color(28, 26, 26)); break;
    }
    // dressing
    if (t.w > 0) {
        float q = t.w, e = t.out;
        w.slab(m, o.u0 - q, o.u0, o.z0, o.z1 + (o.arch ? 0 : q), 0, e, t.mat, t.col);
        w.slab(m, o.u1, o.u1 + q, o.z0, o.z1 + (o.arch ? 0 : q), 0, e, t.mat, t.col);
        if (!o.arch) w.slab(m, o.u0, o.u1, o.z1, o.z1 + q, 0, e, t.mat, t.col);
        else {
            float r = W / 2, uc = (o.u0 + o.u1) / 2, zs = o.z1 - r;
            const int K = 12;
            for (int k = 0; k < K; k++) {
                float a0 = PI * k / K, a1 = PI * (k + 1) / K;
                auto P = [&](float an, float rr) { return w.P(uc - rr * std::cos(an), zs + rr * std::sin(an), e); };
                m.quad(P(a0, r), P(a1, r), P(a1, r + q), P(a0, r + q), N, t.mat, t.col, {0, 0}, {r * .4f, q});
            }
        }
        if (o.kind != OK::Door && o.kind != OK::Garage && o.kind != OK::Shop)
            w.slab(m, o.u0 - q - .04f, o.u1 + q + .04f, o.z0 - .13f, o.z0, 0, e + .05f, t.mat, t.col);
    } else if (t.sill && (o.kind == OK::Window))
        w.slab(m, o.u0 - .06f, o.u1 + .06f, o.z0 - .05f, o.z0, 0, .05f, t.mat, t.col);
}

void railing(Mesh& m, vec3 a, vec3 b, float h, Color c) {
    vec3 u(0, h, 0), d = b - a;
    float L = length(d);
    if (L < .02f) return;
    vec3 n = normalize(cross(d, {0, 1, 0}));
    m.quad(a, b, b + u, a + u, n, M_RAIL, c, {0, 0}, {L, h});
    vec3 t = u, k(0, .05f, 0), o = n * .025f;
    m.quad(a + t - o, b + t - o, b + t + k - o, a + t + k - o, -n, M_PLAIN, c, {0, 0}, {L, .05f});
    m.quad(a + t + o, b + t + o, b + t + k + o, a + t + k + o, n, M_PLAIN, c, {0, 0}, {L, .05f});
    m.quad(a + t + k - o, b + t + k - o, b + t + k + o, a + t + k + o, {0, 1, 0}, M_PLAIN, c, {0, 0}, {L, .05f});
}
void balcony(Mesh& m, const Wall& w, float u0, float u1, float z, float dp, int style, Color slab, Color rail) {
    w.slab(m, u0, u1, z - .16f, z, 0, dp, M_PLASTER, slab);
    if (style == 1) {  // solid plastered parapet
        float t = .1f;
        w.slab(m, u0, u1, z, z + .95f, dp - t, dp, M_PLASTER, slab);
        Wall l(w.at(u0), w.at(u0, dp)), r(w.at(u1, dp), w.at(u1));
        l.slab(m, 0, dp, z, z + .95f, -t, 0, M_PLASTER, slab);
        r.slab(m, 0, dp, z, z + .95f, -t, 0, M_PLASTER, slab);
    } else {
        float e = .05f;
        Color c = style == 2 ? Color(150, 178, 180, 60) : rail;
        railing(m, w.P(u0 + e, z, 0), w.P(u0 + e, z, dp - e), 1.f, c);
        railing(m, w.P(u0 + e, z, dp - e), w.P(u1 - e, z, dp - e), 1.f, c);
        railing(m, w.P(u1 - e, z, dp - e), w.P(u1 - e, z, 0), 1.f, c);
    }
}
static void roundBalcony(Mesh& m, const Wall& w, float u0, float u1, float z, float dp, Color c) {
    const int K = 10;
    const float h = .92f, t = .1f;
    auto P = [&](int k, float in, float y) {
        const float a = PI * float(k) / K, r = (u1 - u0) / 2 - in;
        return w.P((u0 + u1) / 2 - r * std::cos(a), y, .02f + (dp - in) * std::pow(std::max(0.f, std::sin(a)), .55f));
    };
    for (int k = 0; k < K; k++) {
        m.quad(P(k, 0, z - .2f), P(k + 1, 0, z - .2f), P(k + 1, 0, z + h), P(k, 0, z + h), M_CONCRETE, c);
        m.quad(P(k + 1, t, z), P(k, t, z), P(k, t, z + h), P(k + 1, t, z + h), M_CONCRETE, c.scale(.94f));
        m.quad(P(k, 0, z + h), P(k + 1, 0, z + h), P(k + 1, t, z + h), P(k, t, z + h), M_CONCRETE, c);
        const vec3 a = w.P((u0 + u1) / 2, z), b = w.P((u0 + u1) / 2, z - .2f);
        for (int s = 0; s < 2; s++) {
            const vec3 p = P(k, s ? 0.f : t, s ? z - .2f : z), q = P(k + 1, s ? 0.f : t, s ? z - .2f : z);
            const vec3 n(0, s ? -1.f : 1.f, 0);
            uint32_t f = m.vert(s ? b : a, n, M_CONCRETE, 0, 0, c);
            m.vert(p, n, M_CONCRETE, 1, 0, c);
            m.vert(q, n, M_CONCRETE, 1, 1, c);
            m.tri(f, s ? f + 2 : f + 1, s ? f + 1 : f + 2);
        }
        m.tube(P(k, t / 2, z + h + .12f), P(k + 1, t / 2, z + h + .12f), .018f, .018f, 4, M_PLAIN,
               Color(196, 198, 198));
    }
}
void stripWall(const World& w, Mesh& m, vec2 a, vec2 b, float h, float th, Mat mat, Color c, float below, bool cap) {
    float L = length(b - a);
    if (L < .05f) return;
    vec2 d = (b - a) / L, n = perpR(d);
    int K = std::max(1, int(std::ceil(L / 4)));
    for (int k = 0; k < K; k++) {
        vec2 p = mix(a, b, float(k) / K), q = mix(a, b, float(k + 1) / K);
        float zp = w.ter.at(p), zq = w.ter.at(q), s = length(q - p), u = k * s;
        vec2 o = n * (th / 2);
        m.quad(toWorld(p + o, zp - below), toWorld(q + o, zq - below), toWorld(q + o, zq + h), toWorld(p + o, zp + h),
               {n.x, 0, -n.y}, mat, c, {u, 0}, {u + s, h + below});
        m.quad(toWorld(q - o, zq - below), toWorld(p - o, zp - below), toWorld(p - o, zp + h), toWorld(q - o, zq + h),
               {-n.x, 0, n.y}, mat, c, {u + s, 0}, {u, h + below});
        if (cap)
            m.quad(toWorld(p + o, zp + h), toWorld(q + o, zq + h), toWorld(q - o, zq + h), toWorld(p - o, zp + h),
                   {0, 1, 0}, mat, c.scale(1.05f), {u, 0}, {u + s, th});
    }
    vec2 o = n * (th / 2);
    float za = w.ter.at(a), zb = w.ter.at(b);
    m.quad(toWorld(a - o, za - below), toWorld(a + o, za - below), toWorld(a + o, za + h), toWorld(a - o, za + h),
           {-d.x, 0, d.y}, mat, c, {0, 0}, {th, h});
    m.quad(toWorld(b + o, zb - below), toWorld(b - o, zb - below), toWorld(b - o, zb + h), toWorld(b + o, zb + h),
           {d.x, 0, -d.y}, mat, c, {0, 0}, {th, h});
}
void pediment(Mesh& m, const Wall& w, float u0, float u1, float z, float rise, float out, Mat mat, Color c,
              Color face) {
    float uc = (u0 + u1) / 2, t = .22f;
    vec3 N = w.N();
    uint32_t k = m.vert(w.P(u0 - .2f, z - .02f, out * .4f), N, M_PLASTER, u0, z, face);
    m.vert(w.P(u1 + .2f, z - .02f, out * .4f), N, M_PLASTER, u1, z, face);
    m.vert(w.P(uc, z + rise + t * .5f + .04f, out * .4f), N, M_PLASTER, uc, z + rise, face);
    m.tri(k, k + 1, k + 2);
    w.slab(m, u0 - .15f, u1 + .15f, z - .2f, z, 0, out, mat, c);
    for (int s = -1; s <= 1; s += 2) {
        float ue = s < 0 ? u0 - .2f : u1 + .2f;
        vec3 a = w.P(ue, z, out), b = w.P(uc, z + rise + t * .5f, out), a0 = w.P(ue, z, 0),
             b0 = w.P(uc, z + rise + t * .5f, 0), v(0, t, 0);
        m.quad(a, b, b + v, a + v, N, mat, c, {0, 0}, {length(b - a), t});
        m.quad(a + v, b + v, b0 + v, a0 + v, normalize(vec3(0, 1, 0) + w.D() * (.4f * s)), mat, c, {0, 0},
               {length(b - a), out});
        m.quad(a0, b0, b, a, {0, -1, 0}, mat, c, {0, 0}, {length(b - a), out});
    }
}
void cross3(Mesh& m, vec2 p, vec2 along, float z, float h, Color c) {
    m.box(p, along, .06f, .06f, z, z + h, M_GRANITE, c);
    m.box(p, along, h * .3f, .06f, z + h * .58f, z + h * .58f + .12f, M_GRANITE, c, true, true);
}

// ---- roofs ----------------------------------------------------------------------------------------------------------
static Mat roofMat = M_TILE;  // what the roof functions below lay
struct RoofOf {               // clay tiles, unless told otherwise for the life of this object
    explicit RoofOf(Mat t) { roofMat = t; }
    ~RoofOf() { roofMat = M_TILE; }
};
void roofTri(Mesh& m, vec3 a, vec3 b, vec3 c, Color col) {  // tile courses follow the slope
    vec3 n = normalize(cross(b - a, c - a));
    if (n.y < 0) {
        std::swap(b, c);
        n = -n;
    }
    vec2 g(n.x, n.z);
    float gl = length(g);
    vec2 dn = gl > 1e-4f ? g / gl : vec2(0, 1), al(-dn.y, dn.x);
    float k = 1 / std::max(.2f, n.y);
    auto V = [&](vec3 p) {
        vec2 q(p.x, p.z);
        // ribs of metal sheets run up the slope, courses of tiles across it
        if (roofMat == M_METAL) return m.vert(p, n, M_METAL, -dot(q, dn) * k, dot(q, al), col);
        return m.vert(p, n, roofMat, dot(q, al), -dot(q, dn) * k, col);
    };
    uint32_t i = V(a), j = V(b), l = V(c);
    m.tri(i, j, l);
}
void roofQuad(Mesh& m, vec3 a, vec3 b, vec3 c, vec3 d, Color col) {
    roofTri(m, a, b, c, col);
    roofTri(m, a, c, d, col);
}
static void ridge(Mesh& m, vec3 a, vec3 b, Color c) { m.tube(a, b, .1f, .1f, 5, roofMat, c.scale(.93f)); }

static void hipRect(Mesh& m, vec2 c, vec2 u, float hu, float hv, float over, float zEave, float pitch, Color tile,
                    Color soffit, bool detail) {
    if (hv > hu) {
        std::swap(hu, hv);
        u = perpL(u);
    }
    vec2 v = perpL(u);
    float Hu = hu + over, Hv = hv + over, z0 = zEave - over * pitch, z1 = z0 + Hv * pitch, r = Hu - Hv;
    const float T = .14f;
    auto P = [&](float a, float b, float z) { return toWorld(c + u * a + v * b, z); };
    vec3 A = P(-Hu, -Hv, z0 + T), B = P(Hu, -Hv, z0 + T), C = P(Hu, Hv, z0 + T), D = P(-Hu, Hv, z0 + T),
         E = P(-r, 0, z1 + T), F = P(r, 0, z1 + T);
    roofQuad(m, A, B, F, E, tile);
    roofQuad(m, C, D, E, F, tile);
    roofTri(m, B, C, F, tile);
    roofTri(m, D, A, E, tile);
    vec3 dn(0, -T, 0);
    m.quad(A + dn, B + dn, B, A, M_PLASTER, soffit);
    m.quad(B + dn, C + dn, C, B, M_PLASTER, soffit);
    m.quad(C + dn, D + dn, D, C, M_PLASTER, soffit);
    m.quad(D + dn, A + dn, A, D, M_PLASTER, soffit);
    m.quad(D + dn, C + dn, B + dn, A + dn, {0, -1, 0}, M_PLASTER, soffit.scale(.82f), {0, 0}, {2 * Hu, 2 * Hv});
    if (detail) {
        ridge(m, E, F, tile);
        ridge(m, A, E, tile);
        ridge(m, D, E, tile);
        ridge(m, B, F, tile);
        ridge(m, C, F, tile);
    }
}
void gableRoof(Mesh& m, vec2 c, vec2 u, float hu, float hv, float ou, float ov, float zEave, float pitch, Color tile,
               Color soffit, Color gw, Mat gm, int hipped) {
    vec2 v = perpL(u);
    const float T = .14f;
    float Hu = hu + ou, Hv = hv + ov, z0 = zEave - ov * pitch, z1 = zEave + hv * pitch;
    auto P = [&](float a, float b, float z) { return toWorld(c + u * a + v * b, z); };
    const float r0 = hipped < 0 ? Hv - Hu : -Hu, r1 = hipped > 0 ? Hu - Hv : Hu;  // the ends of the ridge
    roofQuad(m, P(-Hu, -Hv, z0 + T), P(Hu, -Hv, z0 + T), P(r1, 0, z1 + T), P(r0, 0, z1 + T), tile);
    roofQuad(m, P(Hu, Hv, z0 + T), P(-Hu, Hv, z0 + T), P(r0, 0, z1 + T), P(r1, 0, z1 + T), tile);
    if (hipped) {
        const float s = float(hipped);
        roofTri(m, P(Hu * s, -Hv * s, z0 + T), P(Hu * s, Hv * s, z0 + T), P((Hu - Hv) * s, 0, z1 + T), tile);
        for (float e : {-1.f, 1.f}) ridge(m, P(Hu * s, Hv * e, z0 + T), P((Hu - Hv) * s, 0, z1 + T), tile);
    }
    for (int s = -1; s <= 1; s += 2) {
        m.quad(P(-Hu, Hv * s, z0), P(Hu, Hv * s, z0), P(r1, 0, z1), P(r0, 0, z1), normalize(vec3(0, -1, 0)), M_PLASTER,
               soffit.scale(.82f), {0, 0}, {2 * Hu, Hv});
        vec2 n = v * float(s), e = u * float(s);
        m.quad(P(-Hu, Hv * s, z0), P(Hu, Hv * s, z0), P(Hu, Hv * s, z0 + T), P(-Hu, Hv * s, z0 + T), {n.x, 0, -n.y},
               M_PLASTER, soffit, {0, 0}, {2 * Hu, T});
        if (s == hipped) {
            m.quad(P(Hu * s, -Hv, z0), P(Hu * s, Hv, z0), P(Hu * s, Hv, z0 + T), P(Hu * s, -Hv, z0 + T), {e.x, 0, -e.y},
                   M_PLASTER, soffit, {0, 0}, {2 * Hv, T});
            continue;
        }
        for (int q = -1; q <= 1; q += 2)
            m.quad(P(Hu * s, Hv * q, z0), P(Hu * s, 0, z1), P(Hu * s, 0, z1 + T), P(Hu * s, Hv * q, z0 + T),
                   {e.x, 0, -e.y}, M_PLASTER, soffit, {0, 0}, {Hv, T});
        uint32_t k = m.vert(P(hu * s, -hv, zEave - .02f), {e.x, 0, -e.y}, gm, -hv, zEave, gw);
        m.vert(P(hu * s, hv, zEave - .02f), {e.x, 0, -e.y}, gm, hv, zEave, gw);
        m.vert(P(hu * s, 0, z1), {e.x, 0, -e.y}, gm, 0, z1, gw);
        m.tri(k, k + 1, k + 2);
    }
    ridge(m, P(r0, 0, z1 + T), P(r1, 0, z1 + T), tile);
}
// Hip roof over any outline. The outline is shrunk step by step and each ring stands higher than the last. Corners of
// successive rings are joined one to one, so every edge of the plan carries one true plane; where an edge disappears
// (the ring gets fewer corners) the step is halved until the change is too small to see.
void hipRoof(Mesh& m, const Ring& fp, float over, float zEave, float pitch, float maxRise, Color tile, Color soffit) {
    const Paths p = inflate({toPath(fp)}, over, true);
    if (p.empty()) return;
    const float z0 = zEave - over * pitch, T = .14f, top = maxRise / pitch, step = 1.6f;
    for (auto& q : toPolys(p)) {
        for (size_t i = 0; i < q.outer.size(); i++) {
            Wall w(q.outer[i], q.outer[(i + 1) % q.outer.size()]);
            w.rect(m, 0, w.L, z0, z0 + T, 0, M_PLASTER, soffit);
        }
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(q, v, ix);
        uint32_t f = uint32_t(m.v.size());
        for (vec2 a : v) m.vert(toWorld(a, z0), {0, -1, 0}, M_PLASTER, a.x, a.y, soffit.scale(.82f));
        for (uint32_t k : ix) m.i.push_back(f + k);
    }
    using Rings = std::vector<Ring>;
    auto z = [&](float d) { return z0 + T + d * pitch; };
    auto ringsAt = [&](float d) {
        Rings o;
        for (auto& q : d > 0 ? inflate(p, -d, true) : p) {
            Ring r;
            for (auto& a : q) r.push_back({float(a.x / 1000.), float(a.y / 1000.)});
            r = simplify(r, .008f);
            if (r.size() > 2 && areaOf(r) > .02f) o.push_back(r);
        }
        return o;
    };
    auto match = [&](const Ring& a, const Ring& b, float d) {
        if (a.size() != b.size()) return -1;
        size_t n = a.size();
        int best = -1;
        float bd = d * 3.3f;
        for (size_t k = 0; k < n; k++) {
            float w = 0;
            for (size_t i = 0; i < n; i++) w = std::max(w, length(a[i] - b[(i + k) % n]));
            if (w < bd) {
                bd = w;
                best = int(k);
            }
        }
        return best;
    };
    auto cap = [&](const Rings& r, float d) {
        Paths q;
        for (auto& a : r) q.push_back(toPath(a));
        for (auto& s : toPolys(q)) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(s, v, ix);
            for (size_t k = 0; k + 2 < ix.size(); k += 3)
                roofTri(m, toWorld(v[ix[k]], z(d)), toWorld(v[ix[k + 1]], z(d) + .01f), toWorld(v[ix[k + 2]], z(d)),
                        tile);
        }
    };
    std::function<Rings(const Rings&, float, float, int)> climb = [&](const Rings& a, float d0, float d1,
                                                                      int depth) -> Rings {
        Rings b = ringsAt(d1);
        std::vector<std::pair<int, int>> pair;
        bool ok = a.size() == b.size() && !a.empty();
        for (size_t i = 0; i < a.size() && ok; i++) {
            int k = -1, w = -1;
            for (size_t j = 0; j < b.size() && k < 0; j++) {
                k = match(a[i], b[j], d1 - d0);
                w = int(j);
            }
            pair.push_back({w, k});
            ok = k >= 0;
        }
        if (ok) {
            for (size_t i = 0; i < a.size(); i++) {
                const Ring &o = a[i], &q = b[size_t(pair[i].first)];
                size_t n = o.size();
                for (size_t e = 0; e < n; e++) {
                    vec2 A = o[e], B = o[(e + 1) % n], C = q[(e + 1 + size_t(pair[i].second)) % n],
                         D = q[(e + size_t(pair[i].second)) % n];
                    if (length(B - A) + length(C - D) < .02f) continue;
                    roofTri(m, toWorld(A, z(d0)), toWorld(B, z(d0)), toWorld(C, z(d1)), tile);
                    if (length(C - D) > .004f)
                        roofTri(m, toWorld(A, z(d0)), toWorld(C, z(d1)), toWorld(D, z(d1)), tile);
                }
            }
            return b;
        }
        if (depth > 0) {
            float mid = (d0 + d1) / 2;
            Rings c = climb(a, d0, mid, depth - 1);
            return c.empty() ? c : climb(c, mid, d1, depth - 1);
        }
        if (b.empty()) {
            cap(a, d0);
            return b;
        }
        Paths pa, pb;
        for (auto& r : a) pa.push_back(toPath(r));
        for (auto& r : b) pb.push_back(toPath(r));
        for (auto& q : toPolys(subtract(pa, pb))) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(q, v, ix);
            std::vector<float> h(v.size(), z(d0));
            for (size_t k = 0; k < v.size(); k++)
                for (auto& r : b)
                    if (distToRing(r, v[k]) < .006f) {
                        h[k] = z(d1);
                        break;
                    }
            for (size_t k = 0; k + 2 < ix.size(); k += 3)
                roofTri(m, toWorld(v[ix[k]], h[ix[k]]), toWorld(v[ix[k + 1]], h[ix[k + 1]]),
                        toWorld(v[ix[k + 2]], h[ix[k + 2]]), tile);
        }
        return b;
    };
    Rings cur = ringsAt(0);
    float d = 0;
    while (!cur.empty()) {
        if (d >= top) {
            cap(cur, d);
            break;
        }
        float nd = std::min(top, d + step);
        cur = climb(cur, d, nd, 6);
        d = nd;
    }
}
void flatRoof(Mesh& m, const Ring& fp, float z, float par, Color wall, Color deck) {
    Poly q;
    q.outer = fp;
    Ring v;
    std::vector<uint32_t> ix;
    triangulate(q, v, ix);
    uint32_t f = uint32_t(m.v.size());
    for (vec2 a : v) m.vert(toWorld(a, z), {0, 1, 0}, M_CONCRETE, a.x, a.y, deck);
    for (uint32_t k : ix) m.i.push_back(f + k);
    if (par <= 0) return;
    const float t = .22f;
    for (size_t i = 0; i < fp.size(); i++) {
        Wall w(fp[i], fp[(i + 1) % fp.size()]);
        w.rect(m, 0, w.L, z - .02f, z + par, 0, M_PLASTER, wall);
        m.quad(w.P(w.L, z, -t), w.P(0, z, -t), w.P(0, z + par, -t), w.P(w.L, z + par, -t), -w.N(), M_PLASTER,
               wall.scale(.9f), {0, 0}, {w.L, par});
        m.quad(w.P(0, z + par), w.P(w.L, z + par), w.P(w.L, z + par, -t), w.P(0, z + par, -t), {0, 1, 0}, M_CONCRETE,
               Color(200, 198, 192), {0, 0}, {w.L, t});
    }
}

// ---- appearance -----------------------------------------------------------------------------------------------------
void World::styleBuilding(Building& b) const {
    const Color wall = b.wall, tile = b.roofCol;
    static const std::vector<Color> light = {
        Color::hex(0xF4F2EC), Color::hex(0xF4F2EC), Color::hex(0xF1EEE6), Color::hex(0xEFE9DB), Color::hex(0xF0E6CC),
        Color::hex(0xEBDDBE), Color::hex(0xE9E4DA), Color::hex(0xE3E1DC), Color::hex(0xEFD9B4), Color::hex(0xE8CDB2),
        Color::hex(0xE6D3A6), Color::hex(0xDDE2D6), Color::hex(0xEBC9B4), Color::hex(0xD8DEE2)};
    static const std::vector<Color> flats = {Color::hex(0xF0EEE8), Color::hex(0xEDE6D6), Color::hex(0xE8DDC6),
                                             Color::hex(0xDCD8CF), Color::hex(0xE9D8C0), Color::hex(0xD9CBB6),
                                             Color::hex(0xEDEBE6), Color::hex(0xE2C9A8), Color::hex(0xCFC9BE)};
    static const std::vector<Color> tiles = {Color::hex(0xB0694C), Color::hex(0xA6614A), Color::hex(0xB87556),
                                             Color::hex(0x9C5A46), Color::hex(0xB1735A), Color::hex(0x8F5545),
                                             Color::hex(0xBC8064)};
    static const std::vector<Color> shut = {Color::hex(0xEDEDEA), Color::hex(0xE6E2D8), Color::hex(0x8A5A3A),
                                            Color::hex(0x6E452C), Color::hex(0x2F5140), Color::hex(0xB9B4A8),
                                            Color::hex(0x7E8488)},
                                    doors = {Color::hex(0x6A4129), Color::hex(0x7C4A2B), Color::hex(0x2F4A3C),
                                             Color::hex(0x7A2E28), Color::hex(0xDADAD6), Color::hex(0x4A3A30),
                                             Color::hex(0x34495A)};
    Rng r(b.seed ^ 0x57);
    b.wall = r.pick(b.kind == BK::Apartment ? flats : light);
    b.roofCol = r.pick(tiles);
    b.shutter = r.pick(shut);
    b.door = r.pick(doors);
    b.trim = Color(198, 191, 180);
    b.pitch = r.range(.42f, .54f);
    const auto told = [&](const char* k) { return b.notes.count(k) ? std::atof(b.notes.at(k).c_str()) : 0.; };
    const float slope = float(told("pitch"));  // known from pictures
    if (slope > 0) b.pitch = slope;
    if (b.kind == BK::House || b.kind == BK::Row) {
        float k = r.f();
        if (b.flags & BF_OLD) {
            if (k < .45f) {
                b.flags |= BF_STONE;
                b.wall = Color(214, 206, 192);
            }
            b.flags |= BF_QUOINS;
            b.roofCol = Color::hex(0x946452);
        } else if (k < .13f) {
            b.flags |= BF_MODERN;
            b.wall = Color::hex(k < .09f ? 0xF6F6F4 : 0xD9D8D4);
            b.shutter = Color::hex(0x55595C);
            b.trim = Color(92, 94, 98);
        } else if (k < .24f) {
            b.flags |= BF_TILED;
        } else if (k < .5f) b.flags |= BF_QUOINS;
        if (r.chance(.06f)) b.roofCol = Color::hex(0x6B6460);
        if (r.chance(.8f)) b.flags |= BF_CHIMNEY;
        if (r.chance(.7f)) b.flags |= BF_BALCONY;
        if (b.kind == BK::House && r.chance(.6f)) b.flags |= BF_GARAGE;
    }
    if (b.kind == BK::Apartment) {
        if (r.chance(.75f)) b.flags |= BF_BALCONY;
        if (r.chance(.3f)) b.flags |= BF_MODERN;
        if (r.chance(.16f)) b.flags |= BF_TILED;
    }
    if (b.kind == BK::Public || b.kind == BK::School || b.kind == BK::Hall)
        b.wall = r.pick(std::vector<Color>{Color::hex(0xF3F1EB), Color::hex(0xEDE8DC), Color::hex(0xE6E2D8)});
    if (b.kind == BK::Market || b.kind == BK::Industrial) {
        b.wall = r.pick(
            std::vector<Color>{Color::hex(0xE4E4E2), Color::hex(0xD2D5D8), Color::hex(0xC9CCC8), Color::hex(0xDCD6C8)});
        b.shutter = r.pick(
            std::vector<Color>{Color::hex(0x2E6B4A), Color::hex(0x3A5F8A), Color::hex(0x9A3B34), Color::hex(0x56606A)});
    }
    if (b.wallSet) b.wall = wall;
    if (b.roofSet) b.roofCol = tile;
    if (b.frontSet) return;
    // what the walls are faced with and what the balconies look like
    const Color white(240, 239, 235);
    b.accent = mix(b.wall, white, .55f);
    if (b.flags & BF_STONE) b.skin = Skin::Granite;
    if (b.kind == BK::Apartment) {
        const float k = r.f();
        static const std::vector<Color> bricks = {Color::hex(0xB5633F), Color::hex(0xA8583C), Color::hex(0xB98A66),
                                                  Color::hex(0xC27A54)},
                                        mosaics = {Color::hex(0x9A8F82), Color::hex(0x8C8478), Color::hex(0xA79B86),
                                                   Color::hex(0x7F8A8E)},
                                        panels = {Color::hex(0x6E2430), Color::hex(0x35506E), Color::hex(0x3F5F4C),
                                                  Color::hex(0x8A5A2E)};
        if (b.wallSet || k < .46f) {
        } else if (k < .64f) {
            b.skin = Skin::Tiles;
            b.wall = Color::hex(r.chance(.7f) ? 0xECEDEA : 0xDFDACB);
        } else if (k < .78f) {
            b.skin = Skin::Brick;
            b.wall = r.pick(bricks);
            b.accent = white;
        } else if (k < .86f) {
            b.skin = Skin::Bands;
            b.accent = b.wall;
            b.wall = r.chance(.5f) ? Color::hex(0x4A4C50) : Color::hex(0x6A5A4C);
        } else if (k < .93f) {
            b.skin = Skin::Mosaic;
            b.wall = r.pick(mosaics);
            b.accent = Color(206, 201, 190);
        } else {
            b.skin = Skin::Panels;
            b.accent = r.pick(panels);
        }
        if (b.flags & BF_BALCONY && b.skin != Skin::Bands) {
            const float q = r.f();
            b.balcony = b.flags & BF_MODERN ? Balcony::Glass
                        : q < .42f          ? Balcony::Slab
                        : q < .78f          ? Balcony::Box
                        : q < .87f          ? Balcony::Round
                                            : Balcony::Iron;
            if (b.balcony == Balcony::Round) b.accent = Color::hex(r.chance(.6f) ? 0x6C6D6B : 0xD8D5CB);
        }
    } else {
        if (b.flags & BF_TILED) {
            b.skin = r.chance(.4f) ? Skin::Azulejo : Skin::Tiles;
            if (b.skin == Skin::Tiles)
                b.wall = r.pick(std::vector<Color>{Color::hex(0xE9EAE4), Color::hex(0xCFE0E4), Color::hex(0xDDE3C8),
                                                   Color::hex(0xE8D9BC)});
        }
        if (b.flags & BF_BALCONY) {
            const float q = r.f();
            b.balcony = b.flags & BF_MODERN ? Balcony::Glass
                        : b.flags & BF_OLD  ? Balcony::Iron
                        : q < .55f          ? Balcony::Iron
                        : q < .8f           ? Balcony::Box
                                            : Balcony::Slab;
        }
    }
    b.groundSkin = b.skin == Skin::Azulejo || b.skin == Skin::Tiles ? (b.kind == BK::Apartment ? Skin::Plaster : b.skin)
                   : b.skin == Skin::Bands                          ? Skin::Plaster
                                                                    : b.skin;
    b.ground = b.groundSkin == Skin::Plaster && b.skin != Skin::Plaster ? Color(214, 208, 196) : b.wall;
}
void World::finishBuilding(Building& b) const {
    b.c = centroid(b.fp);
    b.rad = 0;
    for (vec2 p : b.fp) b.rad = std::max(b.rad, length(p - b.c));
    b.chunk = chunkOf(b.c);
    float lo, hi;
    ter.range(b.fp, lo, hi);
    b.zmin = lo;
    // the long wall nearest to a street is the front
    float best = 1e9f;
    b.front = 0;
    for (size_t i = 0; i < b.fp.size() && b.notes.empty(); i++) {
        vec2 p = b.fp[i], q = b.fp[(i + 1) % b.fp.size()], n = perpR(normalize(q - p));
        float L = length(q - p);
        if (L < 2.4f) continue;
        float d = 60;
        for (float o = 1.5f; o < 60; o += 2)
            if (occ.get(mix(p, q, .5f) + n * o) & (OC_ROAD | OC_WALK | OC_PATH)) {
                d = o;
                break;
            }
        d -= std::min(L, 14.f) * .6f;
        if (d < best) {
            best = d;
            b.front = int(i);
        }
    }
    vec2 fp = mix(b.fp[size_t(b.front)], b.fp[size_t(b.front + 1) % b.fp.size()], .5f);
    float zf = ter.at(fp);
    b.base = clampv(zf + .18f, lo + .1f, std::max(lo + .2f, hi + .25f));
    if (hi - b.base > 1.6f) b.base = hi - 1.6f;
    if (const auto up = b.notes.find("lift"); up != b.notes.end()) b.base += std::strtof(up->second.c_str(), nullptr);
}
int World::addBuilding(Building b) {
    finishBuilding(b);
    styleBuilding(b);
    buildings.push_back(std::move(b));
    return int(buildings.size()) - 1;
}

// ---------------------------------------------------------------- one generic building
bool partyWall(const World& w, const Building& b, const Wall& wl) {  // another building stands against this wall
    int hit = 0;
    int ci = b.chunk % NCH, cj = b.chunk / NCH;
    vec2 q[3] = {wl.at(wl.L * .2f, .55f), wl.at(wl.L * .5f, .55f), wl.at(wl.L * .8f, .55f)};
    for (int dj = -1; dj <= 1; dj++)
        for (int di = -1; di <= 1; di++) {
            int i = ci + di, j = cj + dj;
            if (i < 0 || j < 0 || i >= NCH || j >= NCH) continue;
            for (int k : w.chunks[size_t(j * NCH + i)].buildings) {
                auto& o = w.buildings[size_t(k)];
                if (&o == &b || o.kind == BK::Canopy || length(o.c - b.c) > o.rad + b.rad + 1) continue;
                for (vec2 p : q) hit += inside(o.fp, p);
            }
        }
    return hit >= 2;
}

static float baySize(BK k) {
    return k == BK::Apartment                                        ? 3.3f
           : k == BK::Public || k == BK::School                      ? 3.4f
           : k == BK::Row                                            ? 2.7f
           : k == BK::Market || k == BK::Industrial || k == BK::Hall ? 5.5f
                                                                     : 3.1f;
}
static void entranceBays(const Building& b, int n, int& door, int& garage) {
    door = n > 2 ? int(h01(b.seed, 3) * (n - 1.01f)) : 0;
    garage = (b.flags & BF_GARAGE) && n >= 3 ? (door < n / 2 ? n - 1 : 0) : -1;
}
bool garagePosition(const World& w, const Building& b, vec2& p, vec2& out) { return homeDoor(w, b, p, out); }

struct Facing {
    Mat mat;
    Color c;
};
static Facing facing(Skin s, Color c) {
    switch (s) {
        case Skin::Granite: return {M_RUBBLE, Color(238, 232, 220)};
        case Skin::Azulejo: return {M_AZULEJO, Color(238, 241, 246)};
        case Skin::Tiles:
        case Skin::Mosaic: return {M_GTILE, c};
        case Skin::Brick:
            return {M_BRICK,
                    mix(Color(int(c.r * 1.16f), int(c.g * 1.2f), int(c.b * 1.24f)), Color(178, 160, 148), .3f)};
        case Skin::Concrete: return {M_CONCRETE, c};
        case Skin::Metal: return {M_METAL, c};
        case Skin::Wood: return {M_WOOD, c};
        default: return {M_PLASTER, c};
    }
}
static Color tone(Skin s, Color c) {
    return s == Skin::Azulejo ? Color(176, 192, 220) : s == Skin::Granite ? Color(200, 193, 182) : c;
}

bool signPlace(const World& w, const Building& b, vec2 near, Sign& s) {
    if (b.landmark || b.kind == BK::Canopy || b.kind == BK::Frame || b.kind == BK::Ruin || b.kind == BK::Shed)
        return false;
    if (b.kind == BK::House || b.kind == BK::Row || b.kind == BK::Apartment || !b.notes.empty())
        return homeSign(w, b, near, s);
    const bool shops = b.flags & BF_SHOPS;
    float best = 1e9f;
    for (size_t i = 0; i < b.fp.size(); i++) {
        const Wall wl(b.fp[i], b.fp[(i + 1) % b.fp.size()]);
        if (wl.L < 2.4f || partyWall(w, b, wl)) continue;
        const bool front = int(i) == b.front;
        bool street = front;
        for (float o = 2; o < 11 && !street; o += 1.5f)
            street = (w.occ.get(wl.at(wl.L / 2, o)) & (OC_ROAD | OC_WALK)) != 0 && (b.kind == BK::Apartment || !shops);
        if (!street) continue;
        const int n = std::max(1, int((wl.L - .4f) / baySize(b.kind) + .4f));
        int door = -1, garage = -1;
        if (front) entranceBays(b, n, door, garage);
        const float bw = wl.L / float(n);
        for (int k = 0; k < n; k++) {
            if (shops && k == door && n > 1) continue;
            const float uc = (float(k) + .5f) * bw, d = length(wl.at(uc) - near) + (front ? 0.f : 2.f);
            if (d >= best) continue;
            best = d;
            s.board = shops;
            s.width = shops ? bw * .84f : std::min(wl.L * .8f, 5.f);
            s.height = shops ? .5f : .42f;
            s.p = wl.P(shops ? uc : clampv(uc, s.width / 2, wl.L - s.width / 2), b.base + (shops ? 3.285f : 2.95f),
                       shops ? .112f : .03f);
            s.along = wl.D();
        }
    }
    return best < 22;
}

// Halls and shops in sheet metal: a concrete foot, a strip of light under the eaves, a band in the colour of the firm.
static void hallTrim(const Building& b, const Wall& wl, int side, float eave, Mesh& m, bool detail) {
    if (wl.L < 5) return;
    static const std::vector<Color> firm = {Color::hex(0x2F5A86), Color::hex(0x8E3A34), Color::hex(0x3E6A50),
                                            Color::hex(0x666C72), Color::hex(0xB58F3E), Color::hex(0x3B4046)};
    const Color own = firm[size_t(h01(b.seed, 81) * 5.99f)];
    const bool shed = b.kind == BK::Industrial, tall = eave - b.base > 4.4f;
    if (h01(b.seed, 82) < .66f) wl.slab(m, 0, wl.L, eave - (tall ? .95f : .6f), eave - .08f, 0, .05f, M_METAL, own);
    wl.slab(m, 0, wl.L, eave - .06f, eave + .08f, 0, .09f, M_METAL, own.scale(.8f));
    if (shed || !detail) wl.slab(m, 0, wl.L, b.base - .1f, b.base + 1.05f, 0, .045f, M_CONCRETE, Color(200, 196, 188));
    if (shed && tall && wl.L > 11 && h01(b.seed, 83, side) < .75f) {
        const int n = std::max(1, int(wl.L / 6));
        for (int k = 0; k < n; k++) {
            const float u = wl.L * (float(k) + .5f) / float(n), hw = wl.L / float(n) * .4f;
            wl.slab(m, u - hw, u + hw, eave - 2.35f, eave - 1.3f, 0, .03f, M_PLAIN, Color(188, 202, 204));
            if (detail)
                for (float x = -hw; x < hw + .05f; x += hw)
                    wl.slab(m, u + x - .03f, u + x + .03f, eave - 2.38f, eave - 1.27f, 0, .05f, M_METAL,
                            Color(150, 154, 156));
        }
    }
    if (detail && wl.L > 9)
        for (float u = .6f; u < wl.L; u += std::max(8.f, wl.L / std::floor(wl.L / 9.f) - .2f))
            m.tube(wl.P(u, eave, .11f), wl.P(u, b.base + .1f, .11f), .055f, .055f, 6, M_PLAIN, b.wall.scale(.86f));
}

// Everything above the walls: tiles or sheet metal or a flat deck, chimney, aerials, solar panels, lift rooms.
void meshRoof(const Building& b, Mesh& m, bool detail, float ze, const RoofSpec& rs) {
    const Color stone(200, 193, 182), white(240, 239, 235);
    const bool house = b.kind == BK::House || b.kind == BK::Row, flat = b.kind == BK::Apartment,
               box = b.kind == BK::Market || b.kind == BK::Industrial, hall = b.kind == BK::Hall;
    const float topH = rs.parapet, over = rs.over, pitch = rs.pitch;
    const Mat wm = rs.gable;
    OBB o = orientedBox(b.fp);
    bool rect = b.fp.size() == 4 && areaOf(b.fp) > o.hu * o.hv * 4 * .93f;
    vec2 down(0, 1);  // `fall`: a single slope of metal sheets, "170 1.5" comes down 1.5 m towards that heading
    float rise = 0, near = 0, far = 1;
    if (const auto f = b.notes.find("fall"); f != b.notes.end()) {
        float to = 0;
        std::sscanf(f->second.c_str(), "%f %f", &to, &rise);
        down = {std::sin(to * PI / 180), std::cos(to * PI / 180)}, near = 1e9f, far = -1e9f;
        for (vec2 p : b.fp) near = std::min(near, dot(p, down)), far = std::max(far, dot(p, down));
    }
    auto lean = [&](vec2 p) { return rise * (far - dot(p, down)) / (far - near); };
    if (rise > 0) {
        Poly q;
        q.outer = b.fp;
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(q, v, ix);
        const Color c = b.roofSet ? b.roofCol : Color(214, 218, 220);
        const vec3 n = normalize(vec3(down.x * rise / (far - near), 1, -down.y * rise / (far - near)));
        const vec2 side = perpL(down);
        const uint32_t k = uint32_t(m.v.size());
        for (vec2 p : v) m.vert(toWorld(p, ze + lean(p) + .06f), n, M_METAL, dot(p, side), dot(p, down), c);
        for (uint32_t i : ix) m.i.push_back(k + i);
        for (size_t i = 0; i < b.fp.size(); i++) {
            const Wall w(b.fp[i], b.fp[(i + 1) % b.fp.size()]);
            const float a = ze + lean(w.a) + .1f, e = ze + lean(w.at(w.L)) + .1f;
            m.quad(w.P(0, ze - .02f), w.P(w.L, ze - .02f), w.P(w.L, e), w.P(0, a), w.N(), wm, b.wall, {0, 0},
                   {w.L, std::max(a, e) - ze});
            m.quad(w.P(0, a - .16f, .05f), w.P(w.L, e - .16f, .05f), w.P(w.L, e + .02f, .05f), w.P(0, a + .02f, .05f),
                   w.N(), M_METAL, c.scale(.92f), {0, 0}, {w.L, .18f});
            m.quad(w.P(0, a + .02f, .05f), w.P(w.L, e + .02f, .05f), w.P(w.L, e + .02f, -.1f), w.P(0, a + .02f, -.1f),
                   {0, 1, 0}, M_METAL, c.scale(.92f), {0, 0}, {w.L, .15f});
        }
    } else if (b.roof == RK::Flat) {
        flatRoof(m, b.fp, ze, topH, b.wall, b.roofSet ? b.roofCol : box ? Color(188, 190, 192) : Color(176, 168, 158));
        if (detail && flat) {
            vec2 c = o.c + o.u * (o.hu * .3f * (h01(b.seed, 21) - .5f));
            if (inside(b.fp, c)) m.box(c, o.u, 1.7f, 1.5f, ze, ze + 2.6f, M_PLASTER, b.wall);
            for (int k = 0; k < 3; k++) {
                vec2 p = o.c + o.u * (o.hu * 1.3f * (h01(b.seed, 22, k) - .5f)) +
                         o.v * (o.hv * 1.2f * (h01(b.seed, 23, k) - .5f));
                if (inside(b.fp, p)) m.box(p, o.u, .45f, .4f, ze, ze + .9f, M_METAL, Color(206, 208, 208));
            }
        }
        if (detail && box)
            for (int k = 0; k < 5; k++) {
                vec2 p = o.c + o.u * (o.hu * 1.5f * (h01(b.seed, 22, k) - .5f)) +
                         o.v * (o.hv * 1.3f * (h01(b.seed, 23, k) - .5f));
                if (inside(b.fp, p)) m.box(p, o.u, 1.4f, .9f, ze, ze + 1.3f, M_METAL, Color(206, 208, 208));
            }
    } else if (b.flags & BF_SHEET) {  // low roofs of ribbed metal
        RoofOf sheet(M_METAL);
        const float pitch = o.hv > 9 ? .1f : .14f;
        if (rect)
            gableRoof(m, o.c, o.u, o.hu, o.hv, .12f, .15f, ze, pitch, b.roofCol, b.roofCol.scale(.8f), b.wall, wm);
        else hipRoof(m, b.fp, .15f, ze, pitch, 1.6f, b.roofCol, b.roofCol.scale(.8f));
    } else if (hall || b.kind == BK::Industrial) {
        if (rect) {
            Mesh t;
            const Color c = b.roofSet ? b.roofCol : Color(200, 204, 206);
            const bool tiles = std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b}) > 26;  // else metal sheets
            gableRoof(t, o.c, o.u, o.hu, o.hv, .3f, .3f, ze, tiles ? .3f : .16f, c, white, b.wall, M_METAL);
            for (auto& v : t.v)
                if (v.mat == M_TILE && !tiles) v.mat = M_METAL;
            m.append(t);
        } else flatRoof(m, b.fp, ze, .5f, b.wall, b.roofSet ? b.roofCol : Color(188, 190, 192));
    } else {
        const Color sof = rs.soffit;
        if (rect && b.roof == RK::Gable) {
            vec2 u = o.u;
            float hu = o.hu, hv = o.hv;
            const auto told = b.notes.find("ridge");  // `front`: along the street, `deep`: away from it
            if (b.front >= 0 && (b.kind == BK::Row || told != b.notes.end())) {
                vec2 f = normalize(b.fp[size_t(b.front + 1) % 4] - b.fp[size_t(b.front)]);
                if (told != b.notes.end() && told->second == "deep") f = perpL(f);
                if (std::fabs(dot(f, u)) < .7f) {
                    u = o.v;
                    std::swap(hu, hv);
                }
            }
            int hipped = 0;  // one end may slope back: `hip` tells where it looks
            if (const auto h = b.notes.find("hip"); h != b.notes.end()) {
                const float t = float(std::atof(h->second.c_str())) * PI / 180;
                hipped = dot(u, vec2(std::sin(t), std::cos(t))) > 0 ? 1 : -1;
            }
            gableRoof(m, o.c, u, hu, hv, b.kind == BK::Row ? .02f : over * .7f, over, ze, pitch, b.roofCol, sof, b.wall,
                      wm == M_METAL ? M_PLASTER : wm, hipped);
        } else if (rect) hipRect(m, o.c, o.u, o.hu, o.hv, over, ze, pitch, b.roofCol, sof, detail);
        else hipRoof(m, b.fp, over, ze, pitch, b.boxes.empty() ? 4.2f : 1.9f, b.roofCol, sof);
        if ((b.flags & BF_CHIMNEY) && rect && !b.notes.count("chimney")) {
            vec2 c = o.c + o.u * (o.hu * .45f * (h01(b.seed, 31) < .5f ? -1 : 1)) + o.v * (o.hv * .35f);
            float z = ze + o.hv * .5f * pitch;
            m.box(c, o.u, .42f, .3f, z - .6f, z + 1.55f, h01(b.seed, 32) < .3f ? M_BRICK : M_PLASTER,
                  h01(b.seed, 32) < .3f ? Color(200, 130, 100) : mix(b.wall, white, .4f));
            m.box(c, o.u, .52f, .4f, z + 1.55f, z + 1.65f, M_CONCRETE, stone);
            if (detail) m.box(c, o.u, .3f, .2f, z + 1.65f, z + 1.95f, M_TILE, b.roofCol);
        }
        if (rect && house && h01(b.seed, 41) < .14f) {
            vec2 s = o.v.y < 0 ? o.v : -o.v;
            float sx = std::fabs(dot(s, vec2(0, -1))) > .5f ? 1.f : 0.f;
            if (sx > 0) {
                float a = o.hv * .28f, bb = o.hv * .78f, w2 = std::min(o.hu * .5f, 2.6f);
                auto P = [&](float x, float y) {
                    return toWorld(o.c + o.u * x + s * y, ze + (o.hv - y) * pitch + .24f);
                };
                vec3 q[4] = {P(-w2, bb), P(w2, bb), P(w2, a), P(-w2, a)};
                vec3 n = normalize(cross(q[1] - q[0], q[3] - q[0]));
                if (n.y < 0) n = -n;
                m.quad(q[0], q[1], q[2], q[3], n, M_SOLAR, Color(30, 38, 62), {0, 0}, {2 * w2, (bb - a) * 1.1f});
            }
        }
    }
    if (detail && (house || flat) && h01(b.seed, 61) < (flat ? .8f : .4f)) {  // television aerial, dish
        const vec2 p = o.c + o.u * (o.hu * (.7f * h01(b.seed, 62) - .35f)) + o.v * (o.hv * .1f);
        if (inside(b.fp, p)) {
            const float z = b.roof == RK::Flat ? ze : ze + o.hv * .8f * pitch, h = 1.5f + 1.3f * h01(b.seed, 63);
            const Color al(168, 172, 174);
            m.tube(toWorld(p, z - .3f), toWorld(p, z + h), .018f, .014f, 4, M_PLAIN, al);
            const vec2 f = normalize(vec2(-.5f, -.86f)), e = perpL(f);  // they all look at the transmitter
            m.tube(toWorld(p - f * .15f, z + h - .08f), toWorld(p + f * 1.f, z + h - .08f), .01f, .01f, 3, M_PLAIN, al);
            for (int k = 0; k < 7; k++) {
                const vec2 q = p + f * (.02f + .15f * k);
                const float l = .24f - .018f * k;
                m.tube(toWorld(q - e * l, z + h - .08f), toWorld(q + e * l, z + h - .08f), .006f, .006f, 3, M_PLAIN,
                       al);
            }
        }
    }
    for (auto& r : b.solar) {  // solar panels: on frames that face south, or flat on a pitched roof
        const OBB q = orientedBox(r);
        const bool pitched = b.roof != RK::Flat || rise > 0;
        const vec2 s = q.v.y < 0 ? q.v : -q.v;
        const float slope = (b.flags & BF_SHEET) ? (o.hv > 9 ? .1f : .14f) : box || hall ? .16f : pitch;
        auto roofAt = [&](vec2 p) {
            if (rise > 0) return ze + lean(p) + .16f;
            return !pitched ? ze + .22f : ze + .24f + std::max(0.f, o.hv - std::fabs(dot(p - o.c, o.v))) * slope;
        };
        for (float y = -q.hv + .9f; y < q.hv - .7f; y += pitched ? 1.72f : 2.2f) {
            float from = 1e9f;
            for (float x = -q.hu + .5f; x <= q.hu + 1.1f; x += 1.04f) {
                const vec2 c = q.c + q.u * x + s * y;
                const bool in = x < q.hu - .4f && inside(r, c - s * .7f) && inside(r, c + s * .7f) && inside(b.fp, c);
                if (in && from > 1e8f) from = x - .5f;
                if (in || from > 1e8f) continue;
                const float to = x - .52f;
                auto P = [&](float a, float e, float lift) {
                    const vec2 k = q.c + q.u * a + s * (y + e);
                    return toWorld(k, roofAt(k) + lift);
                };
                const float up = pitched ? 0.f : .42f;
                const vec3 A = P(from, .8f, 0), B = P(to, .8f, 0), C = P(to, -.8f, up), D = P(from, -.8f, up);
                vec3 n = normalize(cross(B - A, D - A));
                if (n.y < 0) n = -n;
                m.quad(A, B, C, D, n, M_SOLAR, Color(30, 38, 62), {0, 0}, {to - from, 1.65f});
                if (!pitched) {
                    const vec3 E = P(from, -.8f, 0), G = P(to, -.8f, 0);
                    m.quad(G, E, D, C, {-s.x, 0, s.y}, M_METAL, Color(176, 180, 182), {0, 0}, {to - from, .4f});
                }
                from = 1e9f;
            }
        }
    }
    for (auto& q : b.boxes) {  // lift rooms, plant and glazed terraces above the roof
        const float top = ze + (b.roof == RK::Flat ? 2.5f : 2.7f);
        for (size_t i = 0; i < q.first.size(); i++) {
            Wall wl(q.first[i], q.first[(i + 1) % q.first.size()]);
            wl.rect(m, 0, wl.L, ze - .1f, top, 0, M_PLASTER, mix(b.wall, white, .3f));
        }
        flatRoof(m, q.first, top, .12f, mix(b.wall, white, .3f), q.second);
    }
}

void meshBuilding(const World& w, const Building& b, Mesh& m, bool detail) {
    if (b.landmark) return;  // drawn by landmarks.cpp and civic.cpp
    const Color stone(200, 193, 182), white(240, 239, 235);
    const float eave = b.eave();
    Rng rng(b.seed);
    if (b.kind == BK::Canopy) {                    // open roof on columns
        const auto noted = b.notes.find("posts");  // "thin": slim posts along the edge; "v": pairs that spread upwards
        const std::string posts = noted == b.notes.end() ? "" : noted->second;
        const bool cast = posts == "round";  // two rows of round columns under a plate of concrete
        const float thick = posts.empty() || cast ? .5f : .28f, top = b.base + b.levelH, z = top - thick;
        const Color sheet = b.roofSet ? b.roofCol : white;
        const Ring& r = b.fp;
        Poly p;
        p.outer = r;
        for (float zz : {z, top}) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            uint32_t f = uint32_t(m.v.size());
            for (vec2 a : v)
                m.vert(toWorld(a, zz), {0, zz > z ? 1.f : -1.f, 0}, cast ? M_CONCRETE : M_METAL, a.x, a.y,
                       zz > z ? sheet
                       : cast ? Color(206, 199, 184)
                              : white);
            for (uint32_t k : ix) m.i.push_back(f + k);
        }
        const bool fuel = b.flags & BF_SHOPS;
        for (size_t i = 0; i < r.size(); i++) {
            Wall wl(r[i], r[(i + 1) % r.size()]);
            wl.rect(m, 0, wl.L, z, top, 0, cast ? M_CONCRETE : M_PLAIN,
                    fuel   ? b.shutter
                    : cast ? Color(202, 194, 178, 120)
                           : mix(sheet, white, .4f));
        }
        const OBB o = orientedBox(r);
        if (cast) {
            const int n = std::max(1, int(o.hu * 1.86f / 3.3f + .5f));
            for (int i = 0; i <= n; i++)
                for (float s : {-1.f, 1.f}) {
                    const vec2 c =
                        o.c + o.u * (o.hu * .93f * (2.f * float(i) / float(n) - 1)) + o.v * (s * o.hv * .52f);
                    if (inside(r, c))
                        m.tube(toWorld(c, w.ter.at(c) - .3f), toWorld(c, z + .02f), .21f, .21f, detail ? 16 : 7,
                               M_CONCRETE, Color(200, 192, 174, 150));
                }
            return;
        }
        if (posts == "thin") {
            const Ring edge = [&] {
                Paths q = inflate({toPath(r)}, -.7f, true);
                Ring e;
                if (!q.empty())
                    for (auto& a : q[0]) e.push_back({float(a.x / 1000.), float(a.y / 1000.)});
                return e;
            }();
            for (size_t i = 0; i < edge.size(); i++) {
                const vec2 a = edge[i], e = edge[(i + 1) % edge.size()];
                const int n = std::max(1, int(length(e - a) / 3.8f));
                for (int k = 0; k < n; k++) {
                    const vec2 c = mix(a, e, float(k) / float(n));
                    m.tube(toWorld(c, w.ter.at(c) - .2f), toWorld(c, z), .06f, .06f, 8, M_STEEL, white);
                }
            }
            return;
        }
        if (posts == "v") {
            const int n = std::max(2, int(o.hu * 2 / 8.5f));
            for (int i = 0; i < n; i++) {
                const vec2 c = o.c + o.u * (o.hu * (2.f * (float(i) + .5f) / float(n) - 1));
                const float g = w.ter.at(c);
                m.box(c, o.u, .45f, .45f, g - .2f, g + .35f, M_CONCRETE, stone);
                for (float s : {-1.f, 1.f}) {
                    const vec2 e = c + o.v * (s * std::min(o.hv * .55f, 2.4f));
                    m.tube(toWorld(c, g + .3f), toWorld(e, z), .11f, .09f, 8, M_STEEL, Color(92, 96, 100));
                }
            }
            return;
        }
        const int n = std::max(2, int(o.hu * 1.5f / 6.5f) + 1), rows = o.hv > 2.6f ? 2 : 1;
        for (int i = 0; i < n; i++)
            for (int j = 0; j < rows; j++) {
                const float a = o.hu * .78f * (2.f * float(i) / float(n - 1) - 1);
                const vec2 c = o.c + o.u * a + o.v * (rows == 1 ? 0.f : o.hv * .62f * (j ? 1.f : -1.f));
                if (!inside(r, c)) continue;
                m.box(c, o.u, .16f, .16f, w.ter.at(c) - .2f, z, M_PLAIN, white, false);
                if (!fuel || j) continue;
                const vec2 k = o.c + o.u * a;
                m.box(k, o.u, .5f, .28f, w.ter.at(k), w.ter.at(k) + 1.7f, M_PLAIN, b.shutter);
                m.box(k, o.u, 1.6f, .6f, w.ter.at(k) - .1f, w.ter.at(k) + .16f, M_CONCRETE, stone);
            }
        return;
    }
    if (b.kind == BK::Stand) {  // rows of seats that rise away from the pitch, under a light roof
        const OBB o = orientedBox(b.fp);
        vec2 to = o.c + o.v;
        float near = 1e9f;
        for (auto& a : w.areas)
            if (a.kind == AK::Pitch && a.area > 3000 && length(a.c - o.c) < near) {
                near = length(a.c - o.c);
                to = a.c;
            }
        const vec2 n = dot(to - o.c, o.v) > 0 ? o.v : -o.v;
        const float z = w.ter.at(o.c + n * o.hv), H = b.levelH, d = std::min(2 * o.hv - 1.2f, 9.6f);
        const int rows = std::max(2, int(d / .8f));
        for (int k = 0; k < rows; k++) {
            const vec2 c = o.c + n * (o.hv - 1.f - .8f * k);
            const float h = z + .45f + .4f * k;
            m.box(c, o.u, o.hu - .4f, .4f, z - 1.2f, h, M_CONCRETE, Color(198, 196, 190));
            m.box(c - n * .16f, o.u, o.hu - .7f, .2f, h, h + .38f, M_PLAIN,
                  k % 2 ? Color(214, 216, 214) : Color(58, 112, 80));
        }
        const vec2 back = o.c - n * (o.hv - .2f), front = o.c + n * (o.hv - .1f);
        m.box(back, o.u, o.hu - .1f, .12f, z - 1.2f, z + H - .5f, M_PLASTER, white);
        for (float s : {-1.f, 1.f})
            m.box(o.c + o.u * (s * (o.hu - .12f)) - n * (o.hv * .3f), n, o.hv * .68f, .1f, z - 1.2f, z + H * .8f,
                  M_PLASTER, white);
        const float z0 = z + H - .55f, z1 = z + H + .1f;  // the roof lifts towards the pitch
        const vec3 A = toWorld(back - o.u * o.hu, z0), B = toWorld(back + o.u * o.hu, z0),
                   C = toWorld(front + o.u * o.hu, z1), D = toWorld(front - o.u * o.hu, z1), t(0, .16f, 0);
        vec3 up = normalize(cross(B - A, D - A));
        if (up.y < 0) up = -up;
        m.quad(A + t, B + t, C + t, D + t, up, M_METAL, b.roofSet ? b.roofCol : white, {0, 0}, {2 * o.hu, 2 * o.hv});
        m.quad(A, B, C, D, -up, M_METAL, white, {0, 0}, {2 * o.hu, 2 * o.hv});
        m.quad(D, C, C + t, D + t, {n.x, 0, -n.y}, M_PLAIN, white, {0, 0}, {2 * o.hu, .16f});
        const int posts = std::max(2, int(o.hu / 3.2f));
        for (int i = 0; i <= posts; i++) {
            const vec2 c = o.c + o.u * ((o.hu - .5f) * (2.f * float(i) / float(posts) - 1)) + n * (o.hv * .1f);
            m.box(c, o.u, .1f, .1f, z, z + H - .3f, M_PLAIN, white, false);
        }
        return;
    }
    if (b.kind == BK::Frame) {  // concrete skeleton: slabs, columns, stairs
        OBB o = orientedBox(b.fp);
        const Color raw(206, 203, 196);
        const int A = std::max(1, int(o.hu / 2.7f)), B = std::max(1, int(o.hv / 2.7f));
        for (int lv = 0; lv <= b.levels; lv++) {
            const float z = b.base + lv * b.levelH;
            Poly p;
            p.outer = b.fp;
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            for (int s = 0; s < 2; s++) {
                uint32_t f = uint32_t(m.v.size());
                for (vec2 a : v)
                    m.vert(toWorld(a, z - (s ? 0 : .26f)), {0, s ? 1.f : -1.f, 0}, M_CONCRETE, a.x, a.y, raw);
                for (uint32_t k : ix) m.i.push_back(f + k);
            }
            for (size_t i = 0; i < b.fp.size(); i++) {
                Wall wl(b.fp[i], b.fp[(i + 1) % b.fp.size()]);
                wl.rect(m, 0, wl.L, lv ? z - .26f : b.zmin - .5f, z, 0, M_CONCRETE, raw);
            }
            if (lv == b.levels) break;
            for (int i = -A; i <= A; i++)
                for (int j = -B; j <= B; j++) {
                    vec2 c =
                        o.c + o.u * ((o.hu - .35f) * float(i) / float(A)) + o.v * ((o.hv - .35f) * float(j) / float(B));
                    if (inside(b.fp, c)) m.box(c, o.u, .16f, .16f, z, z + b.levelH - .26f, M_CONCRETE, raw, false);
                }
            if (lv < b.levels - 1 && A > 1)  // brick infill on some bays
                for (int s = -1; s <= 1; s += 2)
                    for (int i = -A; i < A; i++)
                        if (h01(b.seed, i, lv, s) < .45f) {
                            float a0 = (o.hu - .35f) * float(i) / float(A),
                                  a1 = (o.hu - .35f) * float(i + 1) / float(A);
                            vec2 c = o.c + o.u * ((a0 + a1) / 2) + o.v * ((o.hv - .35f) * s);
                            if (inside(b.fp, c))
                                m.box(c, o.u, (a1 - a0) / 2 - .16f, .1f, z, z + b.levelH - .26f, M_BRICK,
                                      Color(214, 128, 96), false);
                        }
        }
        return;
    }
    if (b.kind == BK::Greenhouse) {  // a tunnel of plastic film
        OBB o = orientedBox(b.fp);
        const int K = 10;
        const float z = w.ter.at(o.c), h = std::min(3.4f, o.hv * 1.1f);
        const Color film = b.roofSet ? b.roofCol.scale(.9f) : Color(214, 220, 216);
        for (int k = 0; k < K; k++) {
            float a0 = PI * k / K, a1 = PI * (k + 1) / K;
            auto P = [&](float a, float s) {
                return toWorld(o.c + o.u * (o.hu * s) - o.v * (o.hv * std::cos(a)), z - .1f + h * std::sin(a));
            };
            m.quad(P(a0, -1), P(a0, 1), P(a1, 1), P(a1, -1), M_PLAIN, film);
            for (float s : {-1.f, 1.f}) {
                uint32_t f = m.vert(toWorld(o.c + o.u * (o.hu * s), z), {s * o.u.x, 0, -s * o.u.y}, M_PLAIN, 0, 0,
                                    film.scale(.92f));
                m.vert(P(a0, s), {s * o.u.x, 0, -s * o.u.y}, M_PLAIN, 0, 0, film.scale(.92f));
                m.vert(P(a1, s), {s * o.u.x, 0, -s * o.u.y}, M_PLAIN, 0, 0, film.scale(.92f));
                m.tri(f, s > 0 ? f + 1 : f + 2, s > 0 ? f + 2 : f + 1);
            }
        }
        return;
    }
    if (b.kind == BK::Ruin) {
        for (size_t i = 0; i < b.fp.size(); i++) {
            Wall wl(b.fp[i], b.fp[(i + 1) % b.fp.size()]);
            int k = std::max(1, int(wl.L / 1.6f));
            for (int q = 0; q < k; q++) {
                float h = 1.2f + 3.2f * h01(b.seed, int(i), q);
                wl.slab(m, wl.L * q / k, wl.L * (q + 1) / k, b.zmin - .5f, b.base + h, -.5f, 0, M_ASHLAR,
                        Color(178, 170, 156));
            }
        }
        return;
    }
    if (b.kind == BK::Substation) {  // tall whitewashed transformer tower
        OBB o = orientedBox(b.fp);
        m.box(o.c, o.u, o.hu, o.hv, b.zmin - .5f, b.base + 7.4f, M_PLASTER, white, false);
        hipRect(m, o.c, o.u, o.hu, o.hv, .25f, b.base + 7.4f, .5f, b.roofCol, white, detail);
        Wall wl(b.fp[size_t(b.front)], b.fp[size_t(b.front + 1) % b.fp.size()]);
        wl.slab(m, wl.L * .22f, wl.L * .78f, b.base, b.base + 2.2f, 0, .04f, M_METAL, Color(110, 118, 116));
        wl.slab(m, wl.L * .3f, wl.L * .7f, b.base + 5.6f, b.base + 6.2f, 0, .04f, M_METAL, Color(120, 126, 124));
        return;
    }

    if (b.kind == BK::House || b.kind == BK::Row || b.kind == BK::Apartment || !b.notes.empty()) {
        meshHome(w, b, m, detail);
        return;
    }

    const bool house = b.kind == BK::House || b.kind == BK::Row, flat = b.kind == BK::Apartment,
               pub = b.kind == BK::Public || b.kind == BK::School,
               box = b.kind == BK::Market || b.kind == BK::Industrial, hall = b.kind == BK::Hall,
               shed = b.kind == BK::Shed;
    const bool old = b.flags & BF_OLD, modern = b.flags & BF_MODERN, shops = b.flags & BF_SHOPS;
    const Facing upper =
                     box || hall ? Facing{M_METAL, b.wall} : facing(b.skin, b.skin == Skin::Bands ? b.accent : b.wall),
                 lower = box || hall ? upper : facing(b.groundSkin, b.ground);
    const Mat wm = upper.mat;
    const float target = baySize(b.kind);
    Trim tr;
    tr.shutter = b.shutter;
    tr.door = b.door;
    tr.reveal = b.flags & BF_STONE ? stone : b.wall.scale(.97f);
    tr.col = old || (b.flags & BF_QUOINS) ? stone : modern ? b.trim : Color(222, 218, 208);
    tr.w = old || (b.flags & BF_QUOINS) ? .15f : 0;
    tr.glass = modern;
    tr.depth = b.flags & BF_STONE ? .26f : .15f;
    const float topH = b.roof == RK::Flat ? .75f : 0;
    const Color plinth = old || (b.flags & BF_QUOINS) || pub ? stone : b.wall.scale(.72f);
    const float shopH = shops ? 3.9f : b.levelH,
                extra = shops ? shopH - b.levelH : 0;  // taller commercial ground floor

    for (size_t i = 0; i < b.fp.size(); i++) {
        Wall wl(b.fp[i], b.fp[(i + 1) % b.fp.size()]);
        if (wl.L < .05f) continue;
        const bool front = int(i) == b.front, blind = wl.L < 1.7f || (b.flags & BF_NOWINDOWS) || partyWall(w, b, wl);
        float ga = w.ter.at(wl.a), gb = w.ter.at(wl.at(wl.L)), low = std::min({ga, gb, b.base}) - .5f,
              gmax = std::max(ga, gb);
        int n = blind ? 0 : std::max(1, int((wl.L - .4f) / target + .4f));
        float bw = n ? wl.L / n : 0;
        bool street = front;
        if (!street && !blind && flat) {
            vec2 p = wl.at(wl.L / 2);
            for (float o = 2; o < 11; o += 1.5f) street |= (w.occ.get(p + wl.n * o) & (OC_ROAD | OC_WALK)) != 0;
        }
        // Where the ground falls away, the storey below the ground floor shows: garages and small windows.
        const float drop = b.base - std::min(ga, gb);
        if (drop > 1.7f && !box && !hall && !shed && wl.L > 2.4f && !partyWall(w, b, wl)) {
            const float h = 2.7f;
            const int below = clampv(int(std::ceil((drop - .4f) / h)), 1, 3), nb = std::max(1, int(wl.L / 3.4f));
            const float bb = wl.L / float(nb);
            std::vector<Open> op;
            for (int q = 0; q < below; q++)
                for (int k = 0; k < nb; k++) {
                    const float uc = (float(k) + .5f) * bb, g0 = lerp(ga, gb, uc / wl.L),
                                z0 = b.base - h * float(q + 1), r = h01(b.seed, int(i) + 70, q, k);
                    Open o{uc, uc, z0, z0, OK::Window, false, r < .5f ? 0.f : r < .7f ? .5f : 1.f, uint32_t(r * 65535)};
                    if (g0 < z0 + .3f && g0 > z0 - .7f && bb > 2.9f && r < (house ? .5f : .75f)) {
                        o.kind = OK::Garage;
                        o.u0 = uc - 1.25f, o.u1 = uc + 1.25f;
                        o.z0 = std::max(g0, z0) + .04f, o.z1 = z0 + 2.3f;
                    } else if (g0 < z0 + 1.15f) {
                        if (r > .88f) continue;
                        const float hw = q || flat ? .55f : .45f;
                        o.u0 = uc - hw, o.u1 = uc + hw;
                        o.z0 = z0 + 1.25f, o.z1 = z0 + 2.25f;
                    } else continue;
                    op.push_back(o);
                }
            const Color wc = lower.c;
            if (detail) {
                pierce(m, wl, low, b.base + .02f, op, lower.mat, wc);
                for (auto& o : op) {
                    Trim t = tr;
                    if (o.kind == OK::Garage) t.w = 0;
                    dress(m, wl, o, t);
                }
                wl.slab(m, 0, wl.L, low, std::min(ga, gb) + .5f, 0, .03f, M_GRANITE, stone);
            } else {
                wl.rect(m, 0, wl.L, low, b.base + .02f, 0, lower.mat, wc);
                for (auto& o : op)
                    wl.rect(m, o.u0, o.u1, o.z0, o.z1, .02f, M_PLAIN,
                            o.kind == OK::Garage ? Color(150, 150, 146) : Color(52, 58, 64));
            }
        } else wl.rect(m, 0, wl.L, low, b.base + .02f, 0, pub || old ? M_ASHLAR : M_PLASTER, plinth);
        if (detail && !box)
            wl.slab(m, 0, wl.L, b.base, b.base + .45f, 0, .025f, tr.w > 0 || pub ? M_GRANITE : M_PLASTER, plinth);
        const float top = eave + extra + topH;
        if (!detail) {  // distant version: windows are painted by the shader
            float z = b.base;
            if (shops && street && !blind) {
                wl.rect(m, 0, wl.L, z + .4f, z + shopH - .8f, .01f, M_SHOP,
                        Color(int(clampv(bw / 4, 0.f, 1.f) * 255), int(2.7f / 4 * 255), int(h01(b.seed, int(i)) * 255),
                              255));
                wl.rect(m, 0, wl.L, z, z + shopH, 0, lower.mat, lower.c);
                z += shopH;
            } else if (shops) {
                wl.rect(m, 0, wl.L, z, z + shopH, 0, lower.mat, lower.c);
                z += shopH;
            }
            float zt = eave + extra;
            int lv = shops ? b.levels - 1 : b.levels;
            if (blind || !lv || shed || box || hall) wl.rect(m, 0, wl.L, z, zt, 0, upper.mat, upper.c);
            else
                m.quad(wl.P(0, z), wl.P(wl.L, z), wl.P(wl.L, zt), wl.P(0, zt), wl.N(), M_FACADE,
                       tone(b.skin, b.skin == Skin::Bands ? mix(b.wall, b.accent, .6f) : b.wall)
                           .withA((pub    ? 2
                                   : flat ? 1
                                          : 0) *
                                      64 +
                                  int(h01(b.seed, 5) * 63)),
                       {0, 0}, {float(n), float(lv)});
            if (topH > 0) wl.rect(m, 0, wl.L, zt, top, 0, upper.mat, upper.c);
            if ((box || hall) && !blind) hallTrim(b, wl, int(i), top, m, false);
            continue;
        }
        float z = b.base;
        for (int lv = 0; lv < b.levels; lv++) {
            float H = lv == 0 ? shopH : b.levelH, z1 = z + H;
            std::vector<Open> op;
            std::vector<std::array<float, 3>> balc;
            int doorBay = -1, garBay = -1;
            if (front && lv == 0) entranceBays(b, n, doorBay, garBay);
            for (int k = 0; k < n; k++) {
                float uc = (k + .5f) * bw, r = h01(b.seed, int(i), lv, k);
                uint32_t rh = uint32_t(r * 65535);
                Open o{uc, uc, z, z, OK::Window, false, 0, rh};
                float shut = h01(b.seed, int(i) + 40, lv, k);
                o.shut = shut < .5f ? 0 : shut < .85f ? (shut - .5f) * 1.7f : 1.f;
                float ww = std::min(bw * (flat ? .5f : .42f), 1.9f);
                const bool ribbon = b.skin == Skin::Bands && (lv > 0 || !shops);
                if (box) {
                    if (!street && !front) continue;
                    if (lv) continue;
                    bool mid = std::abs(k - n / 2) <= (n > 4 ? 1 : 0);
                    if (b.kind == BK::Market ? mid || (n > 3 && k % 2 == 0) : k % 2 == 0) {
                        o.kind = b.kind == BK::Market ? OK::Shop : OK::Garage;
                        o.u0 = uc - bw * .42f;
                        o.u1 = uc + bw * .42f;
                        o.z0 = z + (mid ? .05f : .5f);
                        o.z1 = z + std::min(H - 1.2f, b.kind == BK::Market ? 3.4f : 4.4f);
                        o.shut = 0;
                        op.push_back(o);
                    }
                    continue;
                }
                if (hall) {
                    o.u0 = uc - bw * .4f;
                    o.u1 = uc + bw * .4f;
                    o.z0 = z1 - 2.3f;
                    o.z1 = z1 - .7f;
                    o.shut = 0;
                    if (front && k == n / 2) {
                        Open d{uc - 1.2f, uc + 1.2f, z + .02f, z + 2.6f, OK::Shop, false, 0, rh};
                        op.push_back(d);
                    }
                    op.push_back(o);
                    continue;
                }
                if (shed) {
                    if (front && k == 0) {
                        o.kind = OK::Door;
                        o.u0 = uc - .6f;
                        o.u1 = uc + .6f;
                        o.z0 = z + .02f;
                        o.z1 = z + 2.1f;
                        op.push_back(o);
                    }
                    continue;
                }
                if (shops && lv == 0) {
                    if (!street) {
                        if (r < .5f) {
                            o.u0 = uc - .4f;
                            o.u1 = uc + .4f;
                            o.z0 = z + 1.9f;
                            o.z1 = z + 2.6f;
                            op.push_back(o);
                        }
                        continue;
                    }
                    bool entry = k == doorBay;
                    o.kind = entry ? OK::Door : OK::Shop;
                    float hw = entry ? .65f : bw * .43f;
                    o.u0 = uc - hw;
                    o.u1 = uc + hw;
                    o.z0 = z + (entry ? .03f : r < .4f ? .05f : .4f);
                    o.z1 = z + (entry ? 2.35f : 2.95f);
                    op.push_back(o);
                    if (!entry) {
                        wl.slab(m, o.u0 - .02f, o.u1 + .02f, z + 3.02f, z + 3.55f, 0, .1f, M_PLAIN,
                                mix(b.shutter,
                                    Color::hex(r < .25f  ? 0x7C3A34
                                               : r < .5f ? 0x34495A
                                               : r < .7f ? 0x3F5546
                                                         : 0x474543),
                                    .8f));
                        if (r > .62f) {
                            vec3 A = wl.P(o.u0 - .1f, z + 2.98f, .1f), B = wl.P(o.u1 + .1f, z + 2.98f, .1f),
                                 C = wl.P(o.u1 + .1f, z + 2.5f, 1.25f), D = wl.P(o.u0 - .1f, z + 2.5f, 1.25f);
                            Color aw = r > .85f   ? Color::hex(0x9A4A3E)
                                       : r > .74f ? Color::hex(0xE9E3D2)
                                                  : Color::hex(0x3F6B55);
                            m.quad(D, C, B, A, normalize(vec3(0, 1, 0) + wl.N() * .4f), M_PLAIN, aw, {0, 0}, {1, 1});
                            m.quad(D - vec3(0, .2f, 0), C - vec3(0, .2f, 0), C, D, wl.N(), M_PLAIN, aw.scale(.9f),
                                   {0, 0}, {1, 1});
                        }
                    }
                    continue;
                }
                if (k == doorBay) {
                    o.kind = OK::Door;
                    float hw = pub ? .95f : .52f;
                    o.u0 = uc - hw;
                    o.u1 = uc + hw;
                    o.z0 = z + .02f;
                    o.z1 = z + (pub ? 2.5f : 2.15f);
                    op.push_back(o);
                    if (!pub)
                        wl.slab(m, uc - hw - .35f, uc + hw + .35f, o.z1 + .3f, o.z1 + .42f, 0, .85f,
                                tr.w > 0 ? M_GRANITE : M_PLASTER, tr.col);
                    wl.slab(m, uc - hw - .3f, uc + hw + .3f, low, z + .02f, 0, .75f, M_GRANITE, stone);
                    continue;
                }
                if (k == garBay && bw > 2.6f) {
                    o.kind = OK::Garage;
                    float hw = std::min(1.3f, bw * .44f);
                    o.u0 = uc - hw;
                    o.u1 = uc + hw;
                    o.z0 = z + .02f;
                    o.z1 = z + 2.3f;
                    op.push_back(o);
                    continue;
                }
                if (lv == 0 && z + .95f < gmax + .15f && !front) {
                    float u = uc / wl.L;
                    if (z + .9f < lerp(ga, gb, u) + .15f) continue;
                }  // buried in the slope
                if (house && !front && r < .22f) continue;
                if (pub) {
                    float hw = bw * .36f;
                    o.u0 = uc - hw;
                    o.u1 = uc + hw;
                    o.z0 = z + .95f;
                    o.z1 = z1 - .55f;
                    o.shut = b.kind == BK::School ? 0 : o.shut * .6f;
                    op.push_back(o);
                    continue;
                }
                if (ribbon) {  // windows from pier to pier between stone bands
                    if (!street && !front && r < .4f) continue;
                    o.u0 = uc - bw * .485f;
                    o.u1 = uc + bw * .485f;
                    o.z0 = z + 1.02f;
                    o.z1 = z1 - .28f;
                    o.shut = shut < .7f ? 0 : (shut - .7f) * 2;
                    op.push_back(o);
                    continue;
                }
                bool bal = lv > 0 && b.balcony != Balcony::None &&
                           (flat ? h01(b.seed, 90, k, int(i)) < .62f && (street || h01(b.seed, 91, int(i)) < .6f)
                                 : front && std::abs(k - n / 2) <= (n > 3 ? 1 : 0));
                if (bal) {
                    o.kind = OK::French;
                    float hw = std::min(bw * (flat ? .36f : .32f), 1.2f);
                    o.u0 = uc - hw;
                    o.u1 = uc + hw;
                    o.z0 = z + .06f;
                    o.z1 = z + 2.2f;
                    balc.push_back({k * bw + (flat ? .12f : 0), (k + 1) * bw - (flat ? .12f : 0), z});
                } else {
                    bool small = r > .9f;
                    if (small) ww *= .55f;
                    o.u0 = uc - ww / 2;
                    o.u1 = uc + ww / 2;
                    o.z0 = z + (small ? 1.45f : .92f);
                    o.z1 = z + std::min(2.2f, H - .45f);
                }
                op.push_back(o);
            }
            Mat mt = lv ? upper.mat : lower.mat;
            Color wc = lv ? upper.c : lower.c;
            if ((b.skin == Skin::Azulejo || (b.skin == Skin::Tiles && house)) && !street && !front) {
                mt = M_PLASTER;  // only the show side is tiled
                wc = Color(226, 222, 212);
            } else if (lv == 0 && modern && house && !b.frontSet) {
                mt = M_ASHLAR;
                wc = Color(170, 166, 160);
            }
            pierce(m, wl, z, z1, op, mt, wc);
            for (auto& o : op) {
                Trim t = tr;
                if (o.kind == OK::Shop) {
                    t.w = 0;
                    t.glass = 0;
                    t.reveal = Color(70, 72, 74);
                    t.depth = .12f;
                } else if (o.kind == OK::Garage) t.w = 0;
                dress(m, wl, o, t);
            }
            if (b.skin == Skin::Panels && lv)
                for (auto& o : op) {  // glazed panels above and below the windows
                    wl.slab(m, o.u0 - .12f, o.u1 + .12f, z + .06f, o.z0, 0, .03f, M_GTILE, b.accent);
                    wl.slab(m, o.u0 - .12f, o.u1 + .12f, o.z1, z1 - .04f, 0, .03f, M_GTILE, b.accent);
                }
            if (b.skin == Skin::Bands && (lv || !shops))
                wl.slab(m, 0, wl.L, z - .22f, z + .98f, 0, .13f, M_GRANITE, b.accent);
            for (size_t q = 0; q < balc.size(); q++) {
                float u0 = balc[q][0], u1 = balc[q][1];
                const float zb = balc[q][2];
                if (!flat)
                    while (q + 1 < balc.size() && std::fabs(balc[q + 1][0] - u1) < .01f) u1 = balc[++q][1];
                switch (b.balcony) {
                    case Balcony::Round: roundBalcony(m, wl, u0, u1, zb, 1.3f, b.accent); break;
                    case Balcony::Box: balcony(m, wl, u0, u1, zb, flat ? 1.25f : 1.35f, 1, b.accent, {}); break;
                    case Balcony::Glass:
                        balcony(m, wl, u0, u1, zb, 1.3f, 2, mix(b.wall, white, .5f), Color(64, 66, 70));
                        break;
                    case Balcony::Iron:
                        balcony(m, wl, u0, u1, zb, old ? .72f : 1.1f, 0, old ? stone : b.accent, Color(40, 44, 44));
                        break;
                    default: balcony(m, wl, u0, u1, zb, 1.25f, 0, b.accent, Color(120, 124, 124)); break;
                }
            }
            if (lv && (flat || pub) && b.skin != Skin::Bands && h01(b.seed, 12) < .5f)
                wl.slab(m, 0, wl.L, z - .12f, z + .1f, 0, .04f, M_PLASTER, white);
            z = z1;
        }
        if (box || hall) hallTrim(b, wl, int(i), top, m, true);
        if (topH > 0) wl.rect(m, 0, wl.L, z, top, 0, upper.mat, upper.c);
        if (b.skin == Skin::Bands && topH > 0) wl.slab(m, 0, wl.L, z - .22f, top, 0, .13f, M_GRANITE, b.accent);
        if ((house || flat || pub) && b.roof != RK::Flat && !blind && wl.L > 3) {  // gutter and downpipe
            const Color zinc = h01(b.seed, 51) < .6f ? Color(172, 176, 176) : b.wall.scale(.92f);
            const float over = (flat || pub         ? .55f
                                : modern            ? .3f
                                : b.kind == BK::Row ? .35f
                                                    : .5f) +
                               .05f,
                        zg = z - over * (flat || pub ? .36f : b.pitch) + .08f, u = (int(i) & 1 ? .22f : wl.L - .22f);
            m.tube(wl.P(-over * .5f, zg, over), wl.P(wl.L + over * .5f, zg, over), .06f, .06f, 6, M_PLAIN, zinc);
            m.tube(wl.P(u, zg, over), wl.P(u, z - .45f, .07f), .04f, .04f, 5, M_PLAIN, zinc);
            m.tube(wl.P(u, z - .45f, .07f), wl.P(u, b.base + .1f, .07f), .04f, .04f, 5, M_PLAIN, zinc);
        }
        if (tr.w > 0 && wl.L > 1.5f)
            for (float u : {0.f, wl.L - .38f}) wl.slab(m, u, u + .38f, b.base, z, 0, .035f, M_GRANITE, stone);
        if (flat && !blind && !street && h01(b.seed, 14, int(i)) < .7f)
            for (int lv = 1; lv < b.levels; lv++) {
                float u = wl.L * (.2f + .5f * h01(b.seed, 15, lv));
                wl.slab(m, u, u + .8f, b.base + extra + lv * b.levelH + .3f, b.base + extra + lv * b.levelH + .85f, 0,
                        .32f, M_METAL, white);
            }
    }
    RoofSpec rs;
    rs.over = flat || pub ? .55f : modern ? .3f : b.kind == BK::Row ? .35f : .5f;
    rs.pitch = flat || pub ? .36f : b.pitch;
    rs.soffit = modern ? Color(90, 92, 94) : white;
    rs.parapet = topH;
    rs.gable = wm;
    meshRoof(b, m, detail, eave + extra, rs);
}

// ---------------------------------------------------------------- plot around an estimated house: walls, gate, hedge
void meshLot(const World& w, const Lot& l, Mesh& m, bool detail) {
    float k = h01(l.seed, 1);
    const Building& b = w.buildings[size_t(l.building)];
    Mat mt = k < .16f ? M_SPLIT : k < .3f ? M_ASHLAR : M_PLASTER;
    Color c = k < .16f ? Color(255, 250, 240) : k < .3f ? Color(196, 188, 175) : mix(b.wall, Color(236, 234, 228), .4f);
    float h = l.urban ? 1.f + .35f * h01(l.seed, 2) : .9f + .5f * h01(l.seed, 2);
    auto P = [&](float a, float d) { return l.o + l.t * a + l.n * d; };
    const float W = l.w / 2, e = .12f, g = 1.55f;
    if (detail || l.urban) {
        stripWall(w, m, P(-W, e), P(l.gate - g, e), h, .2f, mt, c);
        stripWall(w, m, P(l.gate + g, e), P(W, e), h, .2f, mt, c);
    }
    if (!detail) return;
    for (int s = -1; s <= 1; s += 2) {
        vec2 p = P(l.gate + g * s, e);
        float z = w.ter.at(p);
        m.box(p, l.t, .19f, .19f, z - .3f, z + h + .42f, mt, c);
        m.box(p, l.t, .24f, .24f, z + h + .42f, z + h + .5f, M_GRANITE, Color(200, 193, 182));
    }
    vec2 a = P(l.gate - g + .2f, e), q = P(l.gate + g - .2f, e);
    float za = w.ter.at(a), zq = w.ter.at(q);
    railing(m, toWorld(a, za + .08f), toWorld(q, zq + .08f), h + .15f, b.shutter.scale(.62f));
    if (h01(l.seed, 3) < .55f && l.urban)
        railing(m, toWorld(P(-W, e), w.ter.at(P(-W, e)) + h), toWorld(P(l.gate - g, e), w.ter.at(P(l.gate - g, e)) + h),
                .5f, b.shutter.scale(.62f));
    if (h01(l.seed, 4) < .8f)
        for (int s = -1; s <= 1; s += 2) {
            float D = l.d * (.65f + .35f * h01(l.seed, 5 + s));
            stripWall(w, m, P(W * s, e), P(W * s, D), h * .95f, .18f, h01(l.seed, 8 + s) < .4f ? M_ASHLAR : M_PLASTER,
                      c.scale(.96f));
        }
}

}  // namespace vv
