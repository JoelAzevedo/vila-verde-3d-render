// Landmarks modelled individually on their real footprints. Proportions and ornament follow written
// descriptions (municipal heritage pages, visitor accounts); see docs/DATA.md for what is documented and
// what is an interpretation.
#include "facade.h"

namespace vv {

static const Color GRANITE(203, 197, 187), GRANITE_DK(176, 169, 158), WHITE(244, 242, 236), CREAM(241, 233, 214),
    TILES(168, 100, 76), IRON(46, 50, 50), BLUE(150, 184, 222);

struct Frame {
    vec2 o, u, v;
    vec2 at(float a, float b) const { return o + u * a + v * b; }
};  // u runs into the building, v to its left

static void walls(Mesh& m, const Ring& r, float z0, float z1, Mat mt, Color c) {
    for (size_t i = 0; i < r.size(); i++) {
        Wall w(r[i], r[(i + 1) % r.size()]);
        w.rect(m, 0, w.L, z0, z1, 0, mt, c);
    }
}
static void pinnacle(Mesh& m, vec2 p, vec2 u, float z, float s) {
    m.box(p, u, .2f * s, .2f * s, z, z + .35f * s, M_GRANITE, GRANITE);
    m.box(p, u, .27f * s, .27f * s, z + .35f * s, z + .45f * s, M_GRANITE, GRANITE);
    m.tube(toWorld(p, z + .45f * s), toWorld(p, z + 1.5f * s), .2f * s, .02f, 6, M_GRANITE, GRANITE);
    m.tube(toWorld(p, z + 1.45f * s), toWorld(p, z + 1.65f * s), .09f * s, .09f * s, 6, M_GRANITE, GRANITE, true);
}
static void band(Mesh& m, const Ring& r, float z0, float z1, float out, Color c = GRANITE) {
    for (size_t i = 0; i < r.size(); i++) {
        Wall w(r[i], r[(i + 1) % r.size()]);
        w.slab(m, -out, w.L + out, z0, z1, 0, out, M_GRANITE, c);
    }
}
static void quoins(Mesh& m, const Ring& r, float z0, float z1, float wd, float out = .06f) {
    for (size_t i = 0; i < r.size(); i++) {
        Wall w(r[i], r[(i + 1) % r.size()]);
        if (w.L < wd * 2.5f) continue;
        w.slab(m, -out, wd, z0, z1, 0, out, M_GRANITE, GRANITE);
        w.slab(m, w.L - wd, w.L + out, z0, z1, 0, out, M_GRANITE, GRANITE);
    }
}
static void pyramid(Mesh& m, vec2 c, vec2 u, float h0, float z, float rise, Mat mt, Color col) {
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
static void steps(Mesh& m, vec2 c, vec2 along, vec2 out, float half, float zTop, float zBot, float tread = .34f) {
    int n = std::max(1, int(std::ceil((zTop - zBot) / .17f)));
    float r = (zTop - zBot) / n;
    for (int k = 0; k < n; k++) {
        float d = tread * (n - k);
        vec2 p = c + out * (d / 2);
        m.box(p, along, half + (n - k) * .0f, d / 2, zBot - .3f, zBot + r * (k + 1), M_GRANITE, GRANITE);
    }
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

// ---- the library: 19th-century former town hall, two floors, hipped roof
// ---------------------------------------------
static void library(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float z0 = hi + .45f, G = 4.7f, U = 4.6f, z1 = z0 + G, z2 = z1 + U;
    const Ring& r = b.fp;
    size_t main = 0;
    float best = -9;
    for (size_t i = 0; i < r.size(); i++) {
        Wall q(r[i], r[(i + 1) % r.size()]);
        float s = dot(q.n, normalize(vec2(1, -.25f)));
        if (s > best) {
            best = s;
            main = i;
        }
    }
    for (size_t i = 0; i < r.size(); i++) {
        Wall q(r[i], r[(i + 1) % r.size()]);
        bool front = i == main;
        int n = 7;
        float mg = 1.1f, bw = (q.L - 2 * mg) / n;
        std::vector<Open> g, u;
        Trim t;
        t.w = .2f;
        t.out = .06f;
        t.col = GRANITE;
        t.depth = .3f;
        t.reveal = WHITE;
        t.door = Color(66, 82, 62);
        for (int k = 0; k < n; k++) {
            float c = mg + (k + .5f) * bw;
            bool mid = k == 3;
            uint32_t h = uint32_t(k * 37 + int(i) * 91);
            if (front && mid) g.push_back({c - 1.05f, c + 1.05f, z0 + .02f, z0 + 3.75f, OK::Door, true, 0, h});
            else g.push_back({c - .66f, c + .66f, z0 + (front ? .95f : 1.15f), z0 + 3.55f, OK::Arch, front, 0, h});
            u.push_back({c - .64f, c + .64f, z1 + (front ? .12f : .85f), z1 + 3.25f, front ? OK::French : OK::Window,
                         false, 0, h * 7});
        }
        q.rect(m, 0, q.L, lo - .6f, z0, 0, M_ASHLAR, GRANITE_DK);
        pierce(m, q, z0, z1, g, M_PLASTER, WHITE);
        pierce(m, q, z1, z2, u, M_PLASTER, WHITE);
        for (auto& o : g) dress(m, q, o, t);
        for (auto& o : u) {
            dress(m, q, o, t);
            q.slab(m, o.u0 - .32f, o.u1 + .32f, o.z1 + .32f, o.z1 + .5f, 0, .2f, M_GRANITE, GRANITE);
        }
        q.slab(m, 0, q.L, z0 - .02f, z0 + .7f, 0, .08f, M_ASHLAR, GRANITE);
        if (front) {  // projecting centre with arms and pediment
            float c = q.L / 2, h = bw * 1.5f;
            for (float a : {c - h - .28f, c + h - .28f}) q.slab(m, a, a + .56f, z0, z2, 0, .16f, M_GRANITE, GRANITE);
            float zb = z1 + .1f;
            q.slab(m, c - h - .1f, c + h + .1f, zb - .24f, zb, 0, .95f, M_GRANITE, GRANITE);
            railing(m, q.P(c - h, zb, 0), q.P(c - h, zb, .88f), 1, IRON);
            railing(m, q.P(c - h, zb, .88f), q.P(c + h, zb, .88f), 1, IRON);
            railing(m, q.P(c + h, zb, .88f), q.P(c + h, zb, 0), 1, IRON);
            for (float a = c - h + .3f; a <= c + h; a += (2 * h - .6f) / 4)
                q.slab(m, a - .12f, a + .12f, zb - .75f, zb - .24f, 0, .5f, M_GRANITE, GRANITE);
            for (int k : {0, 1, 5, 6}) {
                float e = mg + (k + .5f) * bw;
                q.slab(m, e - .95f, e + .95f, zb - .16f, zb, 0, .5f, M_GRANITE, GRANITE);
                railing(m, q.P(e - .9f, zb, 0), q.P(e - .9f, zb, .44f), 1, IRON);
                railing(m, q.P(e - .9f, zb, .44f), q.P(e + .9f, zb, .44f), 1, IRON);
                railing(m, q.P(e + .9f, zb, .44f), q.P(e + .9f, zb, 0), 1, IRON);
            }
            pediment(m, q, c - h - .3f, c + h + .3f, z2 + .52f, 2.1f, .5f, M_GRANITE, GRANITE, WHITE);
            vec3 N = q.N(), D = q.D(), p = q.P(c, z2 + 1.3f, .26f);
            uint32_t f = m.vert(p, N, M_GRANITE, 0, 0, GRANITE);
            for (int s = 0; s <= 14; s++) {
                float a = 2 * PI * s / 14;
                m.vert(p + D * (.48f * std::cos(a)) + vec3(0, .6f * std::sin(a), 0), N, M_GRANITE, std::cos(a),
                       std::sin(a), GRANITE);
            }
            for (uint32_t s = 0; s < 14; s++) m.tri(f, f + 1 + s, f + 2 + s);
            steps(m, q.at(c, 0), q.d, q.n, 2.4f, z0, std::min(z0 - .1f, w.ter.at(q.at(c, 1.6f)) + .02f));
            vec3 fp = q.P(c, z2 + 2.4f, .1f);
            m.tube(fp, fp + vec3(0, 5, 0), .05f, .03f, 6, M_PLAIN, WHITE);
        }
    }
    quoins(m, r, z0 - .3f, z2, .7f, .09f);
    band(m, r, z1 - .14f, z1 + .1f, .12f);
    band(m, r, z2 - .02f, z2 + .3f, .2f);
    band(m, r, z2 + .3f, z2 + .52f, .42f);
    hipRoof(m, r, .5f, z2 + .52f + .5f * .4f, .4f, 9, TILES, GRANITE);
    OBB o = orientedBox(r);
    for (int s = -1; s <= 1; s += 2) {
        vec2 c = o.c + o.u * (5.f * s) + o.v * 4.f;
        m.box(c, o.u, .5f, .35f, z2 + 2.6f, z2 + 6.2f, M_PLASTER, WHITE);
        m.box(c, o.u, .6f, .45f, z2 + 6.2f, z2 + 6.35f, M_GRANITE, GRANITE);
    }
}

// ---- new parish church of Sao Paio: slender tiled front with one central bell tower, short nave, wide crossing
// ---------
static void newChurch(const World& w, const Building& b, Mesh& m) {
    float lo, hi;
    w.ter.range(b.fp, lo, hi);
    const float z0 = hi + .5f;
    vec2 A(-3.8f, -154.5f), B(-.6f, -143.9f);
    Frame f;
    f.o = mix(A, B, .5f);
    f.v = normalize(B - A);
    f.u = perpR(f.v);
    const float hv = length(B - A) / 2;
    const float eave = z0 + 10.4f, pitch = .62f, crossL = 20.4f, endL = 39.6f, hw = 11.6f;
    auto R = [&](float a0, float a1, float b0, float b1) {
        return Ring{f.at(a0, b0), f.at(a1, b0), f.at(a1, b1), f.at(a0, b1)};
    };
    Ring nave = R(0, crossL, -hv, hv), wide = R(crossL, endL, -hw, hw);
    Trim t;
    t.w = .2f;
    t.out = .06f;
    t.col = GRANITE;
    t.depth = .3f;
    t.reveal = WHITE;
    t.door = Color(92, 58, 36);
    walls(m, nave, lo - .6f, z0, M_ASHLAR, GRANITE_DK);
    walls(m, wide, lo - .6f, z0, M_ASHLAR, GRANITE_DK);
    for (size_t i = 0; i < 4; i++)
        for (int part = 0; part < 2; part++) {
            const Ring& r = part ? wide : nave;
            Wall q(r[i], r[(i + 1) % 4]);
            std::vector<Open> o;
            float d = dot(q.n, f.u);
            bool west = d < -.9f, side = std::fabs(d) < .3f;
            if (!part && d > .9f) continue;
            if (side) {
                int n = part ? 4 : 4;
                for (int k = 0; k < n; k++) {
                    float c = q.L * (k + .5f) / n;
                    o.push_back({c - .55f, c + .55f, z0 + 4.2f, z0 + 8.2f, OK::Stained, true, 0, uint32_t(k * 53)});
                    if (part && k == 1) o.push_back({c + 1.4f, c + 2.9f, z0, z0 + 2.5f, OK::Door, false, 0, 0});
                }
            }
            if (part && west)
                for (float c : {2.4f, q.L - 2.4f})
                    o.push_back({c - .5f, c + .5f, z0 + 4.2f, z0 + 7.6f, OK::Stained, true, 0, 9});
            if (part && d > .9f)
                for (float c : {q.L * .5f})
                    o.push_back({c - 1.3f, c + 1.3f, z0 + 5.f, z0 + 9.f, OK::Stained, true, 0, 3});
            Mat mt = !part && west ? M_AZULEJO : M_PLASTER;
            Color c = !part && west ? BLUE : WHITE;
            if (!part && west)
                for (float e : {1.75f, q.L - 1.75f})
                    o.push_back({e - .45f, e + .45f, z0 + 4.6f, z0 + 7.6f, OK::Stained, true, 0, 21});
            pierce(m, q, z0, eave, o, mt, c);
            for (auto& k : o) dress(m, q, k, t);
            q.slab(m, 0, q.L, z0, z0 + .8f, 0, .08f, M_ASHLAR, GRANITE);
            if (side)
                for (int k = 1; k < 4; k++)
                    q.slab(m, q.L * k / 4 - .3f, q.L * k / 4 + .3f, z0, eave - .4f, 0, .22f, M_GRANITE, GRANITE);
        }
    quoins(m, nave, z0, eave, .65f, .08f);
    quoins(m, wide, z0, eave, .65f, .08f);
    for (auto* r : {&nave, &wide}) band(m, *r, eave - .3f, eave + .05f, .22f);
    gableRoof(m, f.at((crossL + 5) / 2, 0), f.u, (crossL + 5) / 2 + 1, hv, -.2f, .45f, eave + .05f, pitch, TILES,
              GRANITE, WHITE);
    gableRoof(m, f.at(crossL + 6.8f, 0), f.v, hw, 6.8f, .4f, .4f, eave + .05f, pitch * .82f, TILES, GRANITE, WHITE);
    gableRoof(m, f.at(crossL + 14.5f, 0), f.u, endL - crossL - 14.5f, hv + 1.5f, .35f, .4f, eave - .1f, pitch * .8f,
              TILES, GRANITE, WHITE);
    {
        Ring lowR = R(crossL + 13.6f, endL, -hw, hw);
        Mesh t2;
        flatRoof(t2, lowR, eave - .12f, 0, WHITE, Color(178, 100, 70));
        for (auto& v : t2.v) v.mat = M_TILE;
        m.append(t2);
    }
    // west front: gable shoulders behind the tower
    Wall q(A, B);
    q = Wall(f.at(0, hv), f.at(0, -hv));
    {
        vec3 N = q.N();
        float rise = hv * pitch + .5f;
        uint32_t k = m.vert(q.P(0, eave, .02f), N, M_AZULEJO, 0, eave, BLUE);
        m.vert(q.P(q.L, eave, .02f), N, M_AZULEJO, q.L, eave, BLUE);
        m.vert(q.P(q.L / 2, eave + rise, .02f), N, M_AZULEJO, q.L / 2, eave + rise, BLUE);
        m.tri(k, k + 1, k + 2);
        pediment(m, q, 0, q.L, eave + .05f, rise, .35f, M_GRANITE, GRANITE, BLUE);
    }
    for (float s : {-1.f, 1.f}) pinnacle(m, f.at(.1f, (hv - .1f) * s), f.u, eave + .3f, 1.3f);
    const float th = 2.7f, tz = z0 + 21.5f, tb = z0 + 27.2f;
    vec2 tc = f.at(th - 1.1f, 0);
    belfry(m, tc, f.u, th, z0, tz, tb, 7.4f, M_AZULEJO, BLUE, M_GRANITE, GRANITE, true, true);
    Wall tw(tc - f.u * th + f.v * th, tc - f.u * th - f.v * th);
    Open door{th - 1.05f, th + 1.05f, z0 + .02f, z0 + 4.3f, OK::Door, true, 0, 0},
        win{th - .7f, th + .7f, z0 + 7.6f, z0 + 12.2f, OK::Stained, true, 0, 77};
    Trim dt = t;
    dt.w = .34f;
    dt.out = .16f;
    dt.depth = -.05f;
    for (auto* o : {&door, &win}) {
        Trim k = dt;
        dress(m, tw, *o, k);
    }
    pediment(m, tw, th - 1.7f, th + 1.7f, z0 + 5.f, 1.2f, .5f, M_GRANITE, GRANITE, WHITE);
    band(m, rectRing(tc, f.u, th, th), z0 + 13.4f, z0 + 13.7f, .14f);
    steps(m, tc - f.u * th, f.v, -f.u, 3.4f, z0, std::min(z0 - .1f, w.ter.at(tc - f.u * (th + 2.4f)) + .02f), .42f);
}

// ---- chapels and village churches
// --------------------------------------------------------------------------------------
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
    float base = 0;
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
    t.door = Color(84, 34, 28);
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
                if (!s.quatrefoil) o.push_back({c - .5f, c + .5f, z0 + 4.f, z0 + 5.5f, OK::Stained, true, 0, 5});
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
            pierce(m, q, z0, ev, o, M_PLASTER, s.wall);
            for (auto& k : o) dress(m, q, k, t);
            q.slab(m, 0, q.L, z0, z0 + .55f, 0, .06f, M_GRANITE, GRANITE);
        }
        quoins(m, r, z0, ev, .5f, .07f);
        band(m, r, ev - .22f, ev + .04f, .16f);
        gableRoof(m, f.at((a0 + a1) / 2, 0), f.u, (a1 - a0) / 2, hw, front ? .02f : .12f, .4f, ev + .05f, s.pitch,
                  TILES, GRANITE, s.wall);
    };
    block(0, naveL, s.half, eave, true);
    block(naveL - .1f, s.len, ch, ce, false);
    Wall q(f.at(0, s.half), f.at(0, -s.half));
    float c = q.L / 2, rise = s.half * s.pitch + .35f;
    pediment(m, q, 0, q.L, eave + .1f, rise, .3f, M_GRANITE, GRANITE, s.wall);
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
        belfry(m, tc, f.u, s.towerHalf, z0, zt - 3.1f, zt, s.spire, M_PLASTER, s.wall, M_GRANITE, GRANITE, true,
               s.towerHalf > 1.7f);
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
        case LM_LIBRARY: library(w, b, m); break;
        case LM_NEWCHURCH: newChurch(w, b, m); break;
        case LM_CHAPEL: {  // Santo Antonio: Baroque, gabled, raised above the avenue
            OBB o = orientedBox(b.fp);
            ChurchSpec s;
            s.u = o.u.x > 0 ? o.u : -o.u;
            s.half = o.hv;
            s.len = 2 * o.hu;
            s.front = o.c - s.u * o.hu;
            s.eave = 5.9f;
            s.pitch = .7f;
            s.quatrefoil = s.brokenPediment = true;
            s.chancel = .3f;
            float lo, hi;
            Ring yard = rectRing(o.c - s.u * 1.6f, s.u, o.hu + 3.4f, o.hv + 2.6f);
            w.ter.range(yard, lo, hi);
            s.base = hi + .75f;
            walls(m, yard, lo - .7f, s.base - .12f, M_ASHLAR, GRANITE);
            {
                Poly p;
                p.outer = yard;
                Ring v;
                std::vector<uint32_t> ix;
                triangulate(p, v, ix);
                uint32_t f = uint32_t(m.v.size());
                for (vec2 a : v) m.vert(toWorld(a, s.base - .12f), {0, 1, 0}, M_SETT, a.x, a.y, Color(232, 226, 216));
                for (uint32_t k : ix) m.i.push_back(f + k);
            }
            band(m, yard, s.base - .3f, s.base - .1f, .07f);
            church(w, s, m);
            vec2 e = o.c - s.u * (1.6f + o.hu + 3.4f);
            steps(m, e, perpL(s.u), -s.u, 1.9f, s.base - .12f, std::min(s.base - .3f, w.ter.at(e - s.u * 2.f) + .02f));
            vec2 v = perpL(s.u);
            for (int k = -1; k <= 1; k += 2) {
                vec2 p = e + v * ((o.hv + 2.4f) * k) + s.u * .3f;
                m.box(p, s.u, .3f, .3f, s.base - .1f, s.base + .75f, M_GRANITE, GRANITE);
                pinnacle(m, p, s.u, s.base + .75f, .8f);
                railing(m, toWorld(e + v * (2.f * k) + s.u * .2f, s.base - .1f),
                        toWorld(e + v * ((o.hv + 2.1f) * k) + s.u * .2f, s.base - .1f), .9f, IRON);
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
            s.tower = -1;
            s.lateral = true;
            s.lateralAt = 17.2f;
            s.towerHalf = 1.5f;
            s.towerH = 10.8f;
            s.spire = 2.2f;
            s.chancel = .36f;
            church(w, s, m);
            break;
        }
        case LM_BARBUDO: {
            ChurchSpec s;
            vec2 A(-1291.6f, -125.6f), B(-1283.6f, -117.7f);
            vec2 v = normalize(B - A);
            s.u = perpR(v);
            s.towerHalf = 1.85f;
            s.half = length(B - A) / 2 - 1.85f;
            s.front = A + v * s.half;
            s.len = 30.4f;
            s.eave = 7.4f;
            s.tower = 1;
            s.towerH = 15.5f;
            s.spire = 3.4f;
            church(w, s, m);
            break;
        }
        case LM_RURALCHURCH: church(w, specFromBox(w, b), m); break;
        case LM_TOWNHALL: {  // flags on the square side
            for (int k = 0; k < 3; k++) {
                vec2 p(-15.5f + k * .75f, -96.f - k * 2.6f);
                float z = w.ter.at(p);
                m.tube(toWorld(p, z), toWorld(p, z + 9), .06f, .035f, 8, M_PLAIN, WHITE);
                Color c = k == 0 ? Color(38, 110, 62) : k == 1 ? Color(236, 236, 230) : Color(38, 66, 140);
                vec3 a = toWorld(p, z + 7.3f), d(1.9f, -.25f, .6f), h(0, 1.35f, 0);
                m.quad(a, a + d, a + d + h, a + h, normalize(cross(d, h)), M_PLAIN, c, {0, 0}, {1, 1});
                if (k == 0)
                    m.quad(a + d * .4f + vec3(.02f, 0, .02f), a + d + vec3(.02f, 0, .02f),
                           a + d + h + vec3(.02f, 0, .02f), a + d * .4f + h + vec3(.02f, 0, .02f),
                           normalize(cross(d, h)), M_PLAIN, Color(196, 44, 40), {0, 0}, {1, 1});
            }
            break;
        }
        case LM_COURT: {  // granite portico on the garden side
            Wall q(vec2(-22.f, 19.5f), vec2(-9.4f, 61.9f));
            float z = b.base;
            float c = q.L / 2;
            for (int k = 0; k < 6; k++) {
                float u = c - 7.5f + k * 3;
                q.slab(m, u - .35f, u + .35f, z - .5f, z + 6.6f, 1.9f, 2.6f, M_GRANITE, GRANITE);
            }
            q.slab(m, c - 8.3f, c + 8.3f, z + 6.6f, z + 7.5f, 0, 2.8f, M_GRANITE, GRANITE);
            q.slab(m, c - 8.6f, c + 8.6f, w.ter.at(q.at(c, 3)) - .4f, z, 0, 3.f, M_GRANITE, GRANITE);
            steps(m, q.at(c, 3), q.d, q.n, 7, z, std::min(z - .1f, w.ter.at(q.at(c, 4.6f)) + .02f));
            break;
        }
        default: break;
    }
}

}  // namespace vv
