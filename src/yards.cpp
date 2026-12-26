// What parts the gardens from the street: walls, railings, clipped hedges and gates, noted from street-level pictures
// as features of kind "fence" in data/traced.geojson. Also the glazed terraces of cafés and trees clipped into shapes.
//
//   wall   "rubble #cfc6b4 .9 .3"                            material as for house fronts, colour, height, thickness
//   cap    "#c8c4ba .06"                                     coping: colour and height
//   rail   "bars #2f5a48 .6"                                 kind as for balconies or "mesh", colour, height
//   posts  "2.4 #2f5a48 1.6 .06"                             metres from one to the next, colour, top, thickness
//   hedge  "1.7 .8 green"                                    top above the ground, thickness, plant
//   chain  "#5a5a55 .5"                                      rough posts of granite, a chain hanging from one to the
//   next:
//                                                            its colour and how high it is fixed
//   gates  "12:3.2 solid #efefe9 1.9 arch; 40:1 bars #222"   metres along the line, width, leaf, colour, height
//   foot   "#a9a498 .25"                                     strip of stone at the foot: colour and height
//   slots  "5:14 .45 .2 .36 .8"                              from, to; step, width, height of the holes, their sill
#include "front.h"

namespace vv {
namespace {

struct Gate {
    float at = 0, w = 1, h = 1.6f;
    Color c{235, 235, 230};
    std::string leaf = "bars";
    bool arch = false;
};
struct Fence {
    Face wall;
    float h = 0, th = .25f, wear = .45f, rail = 0, cap = 0, step = 0, postTop = 0, post = .06f, hedge = 0, deep = .7f;
    int kind = R_BARS;
    bool mesh = false;
    Color capC{204, 200, 190}, railC{52, 55, 57}, postC{52, 55, 57};
    std::string plant = "green";
    float foot = 0, chain = 0;
    Color footC{169, 164, 152}, chainC{92, 92, 86};
    std::vector<std::array<float, 6>> slots;
    std::vector<Gate> gates;
};
Fence fenceOf(const GeoFeature& g) {
    Fence f;
    float v;
    Color c;
    std::vector<float> n;
    auto numbers = [&](const char* key) {
        n.clear();
        for (auto& w : words(g.get(key), ' '))
            if (isNumber(w, v)) n.push_back(v);
    };
    f.wall = faceOf(g.get("wall"));
    numbers("wall");
    if (n.size() > 0) f.h = n[0];
    if (n.size() > 1) f.th = n[1];
    f.wear = g.num("wear", .45f);
    numbers("cap");
    if (!g.get("cap").empty()) f.cap = n.empty() ? .05f : n[0];
    for (auto& w : words(g.get("cap"), ' ')) isColour(w, f.capC);
    static const std::pair<const char*, int> KIND[] = {{"bars", R_BARS}, {"lattice", R_LATTICE}, {"scrolls", R_SCROLLS},
                                                       {"flat", R_FLAT}, {"tubes", R_TUBES},     {"glass", R_GLASS}};
    for (auto& w : words(g.get("rail"), ' ')) {
        for (auto& k : KIND)
            if (w == k.first) f.kind = k.second;
        if (w == "mesh") f.mesh = true;
        if (isColour(w, c)) f.railC = c;
        if (isNumber(w, v)) f.rail = v;
    }
    numbers("posts");
    if (n.size() > 0) f.step = n[0];
    f.postTop = n.size() > 1 ? n[1] : f.h + f.rail;
    if (n.size() > 2) f.post = n[2];
    f.postC = f.railC;
    for (auto& w : words(g.get("posts"), ' ')) isColour(w, f.postC);
    numbers("hedge");
    if (n.size() > 0) f.hedge = n[0];
    if (n.size() > 1) f.deep = n[1];
    for (auto& w : words(g.get("hedge"), ' '))
        if (!isNumber(w, v)) f.plant = w;
    numbers("chain");
    if (n.size() > 0) f.chain = n[0];
    for (auto& w : words(g.get("chain"), ' ')) isColour(w, f.chainC);
    numbers("foot");
    if (n.size() > 0) f.foot = n[0];
    for (auto& w : words(g.get("foot"), ' ')) isColour(w, f.footC);
    for (auto& s : words(g.get("slots"), ';')) {
        std::array<float, 6> q{0, 0, .45f, .2f, .36f, .8f};
        size_t k = 2;
        for (auto& w : words(s, ' ')) {
            const size_t colon = w.find(':');
            if (colon != std::string::npos)
                q[0] = std::strtof(w.c_str(), nullptr), q[1] = std::strtof(w.c_str() + colon + 1, nullptr);
            else if (isNumber(w, v) && k < 6) q[k++] = v;
        }
        f.slots.push_back(q);
    }
    for (auto& s : words(g.get("gates"), ';')) {
        Gate q;
        bool first = true;
        for (auto& w : words(s, ' ')) {
            const size_t colon = w.find(':');
            if (colon != std::string::npos) {
                q.at = std::strtof(w.c_str(), nullptr);
                q.w = std::strtof(w.c_str() + colon + 1, nullptr);
                first = false;
            } else if (isColour(w, q.c)) continue;
            else if (isNumber(w, v)) q.h = v;
            else if (w == "arch") q.arch = true;
            else q.leaf = w;
        }
        if (!first) f.gates.push_back(q);
    }
    std::sort(f.gates.begin(), f.gates.end(), [](const Gate& a, const Gate& b) { return a.at < b.at; });
    return f;
}
Color worn(Color c, float wear) { return c.withA(int(255 - 205 * clampv(wear, 0.f, 1.f))); }

// A wall between two points whose top follows the ground.
void wallPiece(Mesh& m, vec2 a, vec2 b, float za, float zb, float h, float th, const Face& f, float wear, float u,
               bool ends) {
    const float L = length(b - a), low = .4f;
    if (L < .02f) return;
    const vec2 d = (b - a) / L, n = perpR(d), o = n * (th / 2);
    const Color c = worn(f.c, wear);
    auto side = [&](vec2 p, vec2 q, float zp, float zq, vec2 nn, float u0, float u1) {
        m.quad(toWorld(p, zp - low), toWorld(q, zq - low), toWorld(q, zq + h), toWorld(p, zp + h), {nn.x, 0, -nn.y},
               f.mat, c, {u0 * f.su, -low * f.sv}, {u1 * f.su, h * f.sv});
    };
    side(a + o, b + o, za, zb, n, u, u + L);
    side(b - o, a - o, zb, za, -n, u + L, u);
    m.quad(toWorld(a + o, za + h), toWorld(b + o, zb + h), toWorld(b - o, zb + h), toWorld(a - o, za + h), {0, 1, 0},
           f.mat, worn(f.c.scale(.96f), wear), {u * f.su, 0}, {(u + L) * f.su, th * f.sv});
    if (ends) {
        side(a - o, a + o, za, za, -d, 0, th);
        side(b + o, b - o, zb, zb, d, 0, th);
    }
}
void leaves(Mesh& m, vec2 a, vec2 b, float z, const Gate& g) {
    const float L = length(b - a);
    if (L < .1f || g.leaf == "none") return;
    const vec2 d = (b - a) / L, n = perpR(d);
    const vec3 N{n.x, 0, -n.y};
    const int wings = L > 1.5f && g.leaf != "slats" ? 2 : 1;
    const float foot = z + .06f;
    for (int k = 0; k < wings; k++) {
        const float u0 = L * float(k) / float(wings) + .012f, u1 = L * float(k + 1) / float(wings) - .012f;
        const vec2 p = a + d * u0, q = a + d * u1;
        if (g.leaf == "bars") {
            m.quad(toWorld(p, foot), toWorld(q, foot), toWorld(q, z + g.h), toWorld(p, z + g.h), N, M_RAIL,
                   g.c.withA(R_BARS), {0, 0}, {u1 - u0, g.h});
            for (float y : {foot, foot + g.h * .5f, z + g.h})
                m.tube(toWorld(p, y), toWorld(q, y), .022f, .022f, 5, M_STEEL, g.c);
            for (vec2 e : {p, q}) m.tube(toWorld(e, foot), toWorld(e, z + g.h), .022f, .022f, 5, M_STEEL, g.c);
        } else if (g.arch) {  // sheet steel, its head cut round over both wings
            const int K = 8;
            for (int i = 0; i < K; i++) {
                const float s0 = lerp(u0, u1, float(i) / K), s1 = lerp(u0, u1, float(i + 1) / K);
                auto top = [&](float s) {
                    const float x = s / L * 2 - 1;
                    return z + g.h - .42f * (1 - std::sqrt(std::max(0.f, 1 - x * x * .94f)));
                };
                const uint32_t f = m.vert(toWorld(a + d * s0, foot), N, M_STEEL, s0, 0, g.c);
                m.vert(toWorld(a + d * s1, foot), N, M_STEEL, s1, 0, g.c);
                m.vert(toWorld(a + d * s1, top(s1)), N, M_STEEL, s1, top(s1) - z, g.c);
                m.vert(toWorld(a + d * s0, top(s0)), N, M_STEEL, s0, top(s0) - z, g.c);
                m.tri(f, f + 1, f + 2);
                m.tri(f, f + 2, f + 3);
            }
        } else if (g.leaf == "half") {  // sheet steel below, bars above
            const float mid = z + g.h * .44f;
            m.quad(toWorld(p, foot), toWorld(q, foot), toWorld(q, mid), toWorld(p, mid), N, M_STEEL, g.c, {0, 0},
                   {u1 - u0, mid - z});
            const int bars = std::max(2, int((u1 - u0) / .16f));
            for (int i = 0; i <= bars; i++) {
                const vec2 e = mix(p, q, float(i) / float(bars));
                m.box(e, d, .012f, .018f, mid, z + g.h, M_STEEL, g.c);
            }
            for (float y : {foot, mid, z + g.h - .1f, z + g.h})
                m.box((p + q) / 2, d, (u1 - u0) / 2, .022f, y - .025f, y + .025f, M_STEEL, g.c.scale(.9f), true, true);
        } else if (g.leaf == "slats") {
            m.quad(toWorld(p, foot), toWorld(q, foot), toWorld(q, z + g.h), toWorld(p, z + g.h), N, M_SLATS,
                   g.c.withA(26), {0, 0}, {u1 - u0, g.h});
        } else {
            m.quad(toWorld(p, foot), toWorld(q, foot), toWorld(q, z + g.h), toWorld(p, z + g.h), N, M_STEEL, g.c,
                   {0, 0}, {u1 - u0, g.h});
            for (float y : {foot + .05f, z + g.h - .04f})
                m.box((p + q) / 2, d, (u1 - u0) / 2, .025f, y - .03f, y + .03f, M_STEEL, g.c.scale(.94f));
        }
    }
}

}  // namespace

void meshFence(const World& w, const Drawn& d, Mesh& m, bool detail) {
    const Fence f = fenceOf(*d.f);
    Rng rnd(mix64(uint64_t(int64_t(d.c.x * 10)) << 20 ^ uint64_t(int64_t(d.c.y * 10))));
    auto ground = [&](vec2 p) { return w.floorAt(p); };
    const float total = [&] {
        float s = 0;
        for (size_t i = 0; i + 1 < d.r.size(); i++) s += length(d.r[i + 1] - d.r[i]);
        return s;
    }();
    auto at = [&](float s, vec2* dir = nullptr) {
        for (size_t i = 0; i + 1 < d.r.size(); i++) {
            const float l = length(d.r[i + 1] - d.r[i]);
            if (s <= l || i + 2 == d.r.size()) {
                if (dir) *dir = normalize(d.r[i + 1] - d.r[i]);
                return mix(d.r[i], d.r[i + 1], l > 0 ? s / l : 0.f);
            }
            s -= l;
        }
        return d.r.back();
    };
    // the stretches between the gates, cut again where the line bends
    std::vector<float> bend;
    {
        float s = 0;
        for (size_t i = 0; i + 1 < d.r.size(); i++) bend.push_back(s += length(d.r[i + 1] - d.r[i]));
    }
    auto run = [&](float from, float to) {
        for (float s = from; s < to - .03f;) {
            float e = std::min(to, s + 3.f);
            for (float b : bend)
                if (b > s + .02f && b < e) e = b;
            const vec2 a = at(s + .001f), b = at(e - .001f);
            const float za = ground(a), zb = ground(b), L = length(b - a);
            const vec2 dir = normalize(b - a), n = perpR(dir);
            const bool first = s <= from + .01f, last = e >= to - .01f;
            if (f.h > 0) {
                wallPiece(m, a, b, za, zb, f.h, f.th, f.wall, f.wear, s, first || last);
                if (f.cap > 0 && detail)
                    wallPiece(m, a, b, za + f.h + .4f, zb + f.h + .4f, f.cap - .4f, f.th + .07f,
                              Face{M_GRANITE, f.capC, 1, 1}, f.wear * .6f, s, true);
            }
            if (f.foot > 0 && detail)
                wallPiece(m, a, b, za, zb, f.foot, f.th + .08f, Face{M_GRANITE, f.footC, 1, 1}, f.wear, s, true);
            for (auto& q : f.slots)
                for (float t = q[0]; detail && t < q[1]; t += q[2]) {
                    if (t < s || t >= e) continue;
                    const vec2 c = mix(a, b, (t - s) / std::max(e - s, .01f));
                    const float zc = lerp(za, zb, (t - s) / std::max(e - s, .01f)) + q[5];
                    for (float sg : {-1.f, 1.f}) {  // a dark recess in either face
                        const vec2 o = c + n * (sg * (f.th / 2 + .004f)), h = dir * (q[3] / 2 * sg);
                        m.quad(toWorld(o - h, zc), toWorld(o + h, zc), toWorld(o + h, zc + q[4]),
                               toWorld(o - h, zc + q[4]), {n.x * sg, 0, -n.y * sg}, M_PLAIN, f.wall.c.scale(.3f),
                               {0, 0}, {1, 1});
                        m.quad(toWorld(o - h, zc), toWorld(o + h, zc), toWorld(o + h, zc + .07f),
                               toWorld(o - h, zc + .07f), {n.x * sg, 0, -n.y * sg}, M_PLASTER, f.wall.c.scale(.8f),
                               {0, 0}, {q[3], .07f});
                    }
                }
            const float top = f.h + (f.h > 0 ? f.cap : 0.f);
            if (f.rail > 0 && (detail || f.kind == R_GLASS)) {
                const vec3 p = toWorld(a, za + top), q = toWorld(b, zb + top), up(0, f.rail, 0);
                m.quad(p, q, q + up, p + up, {n.x, 0, -n.y}, f.mesh ? M_FENCE : M_RAIL,
                       f.railC.withA(f.mesh ? 255 : f.kind), {s, 0}, {s + L, f.rail});
                m.tube(p + up, q + up, .024f, .024f, 6, M_STEEL, f.railC);
                if (!f.mesh && f.kind != R_GLASS)
                    m.tube(p + vec3(0, .06f, 0), q + vec3(0, .06f, 0), .015f, .015f, 4, M_STEEL, f.railC);
            }
            if (f.hedge > 0) clippedHedge(m, rnd, a, b, f.deep / 2, f.hedge, f.plant, ground, detail ? 64.f : 0.f);
            s = e;
        }
        if (f.chain > 0) {
            const int n = std::max(1, int(std::lround((to - from) / f.step)));
            vec3 last;
            for (int k = 0; k <= n; k++) {
                vec2 dir;
                const vec2 p = at(lerp(from + f.post, to - f.post, float(k) / float(n)), &dir);
                const float z = ground(p), t = h01(uint64_t(k) + 77, int(p.x * 10), int(p.y * 10));
                const Color c = f.postC.scale(.86f + .2f * t);
                const vec2 q(dir.x + .16f * (t - .5f), dir.y);
                m.box(p, normalize(q), f.post / 2, f.post / 2, z - .1f, z + f.postTop * (.93f + .1f * t) - .07f,
                      M_GRANITE, c, false);
                // the head is a little narrower, as weather leaves it
                const vec2 u = normalize(q), v = perpL(u);
                const float a = f.post / 2, b = a * .72f, z0 = z + f.postTop * (.93f + .1f * t) - .07f, z1 = z0 + .07f;
                for (int e = 0; e < 4; e++) {
                    const vec2 o[4] = {u * -1.f - v, u - v, u + v, v - u};
                    const vec2 A = p + o[e] * a, B = p + o[(e + 1) & 3] * a, C = p + o[(e + 1) & 3] * b,
                               D = p + o[e] * b;
                    m.quad(toWorld(A, z0), toWorld(B, z0), toWorld(C, z1), toWorld(D, z1), M_GRANITE, c);
                }
                m.quad(toWorld(p + (u * -1.f - v) * b, z1), toWorld(p + (u - v) * b, z1), toWorld(p + (u + v) * b, z1),
                       toWorld(p + (v - u) * b, z1), {0, 1, 0}, M_GRANITE, c, {0, 0}, {2 * b, 2 * b});
                const vec3 hook = toWorld(p, z + f.chain);
                if (k && detail) {
                    const int links = 26;
                    vec3 e = last;
                    for (int i = 1; i <= links; i++) {
                        const float s = float(i) / links;
                        vec3 o = mix(last, hook, s);
                        o.y -= .2f * 4 * s * (1 - s);
                        const vec3 side(dir.y * .008f, i & 1 ? .008f : -.008f, dir.x * .008f);
                        m.tube(e - side, o + side, i & 1 ? .014f : .009f, i & 1 ? .014f : .009f, 5, M_STEEL, f.chainC);
                        e = o;
                    }
                } else if (k) {
                    vec3 low = mix(last, hook, .5f);
                    low.y -= .2f;
                    m.tube(last, low, .012f, .012f, 3, M_STEEL, f.chainC);
                    m.tube(low, hook, .012f, .012f, 3, M_STEEL, f.chainC);
                }
                last = hook;
            }
        } else if (f.step > 0 && detail)
            for (float s = from; s <= to + .01f;
                 s += std::max(.4f, (to - from) / std::max(1.f, std::round((to - from) / f.step)))) {
                vec2 dir;
                const vec2 p = at(clampv(s, from + f.post, std::max(from + f.post, to - f.post)), &dir);
                m.box(p, dir, f.post / 2, f.post / 2, ground(p) - .1f, ground(p) + f.postTop,
                      f.post > .15f ? f.wall.mat : M_STEEL, f.postC);
            }
    };
    float s = 0;
    for (auto& g : f.gates) {
        const float a = std::max(0.f, g.at - g.w / 2), b = std::min(total, g.at + g.w / 2);
        run(s, a);
        vec2 u;
        const vec2 p = at(a), q = at(b);
        at(g.at, &u);
        if (g.leaf != "none") {
            const float z = std::max(ground(p), ground(q));
            leaves(m, p, q, z, g);
            if (f.h > 0 && detail && g.h > .9f)
                for (vec2 e : {p - u * .17f, q + u * .17f}) {
                    const float ze = ground(e);
                    m.box(e, u, .17f, std::max(.17f, f.th / 2 + .02f), ze - .3f, z + g.h - (g.arch ? .36f : 0.f),
                          f.wall.mat, worn(f.wall.c, f.wear));
                    m.box(e, u, .2f, std::max(.2f, f.th / 2 + .05f), z + g.h - (g.arch ? .36f : 0.f),
                          z + g.h + (g.arch ? -.3f : .06f), M_GRANITE, f.capC, true, true);
                }
        }
        s = b;
    }
    run(s, total);
}

// "umbrella": a clear trunk under a crown clipped flat; "ball": a few bare stems under a round one; "cone": to the
// ground.
void meshClipped(const World& w, const Drawn& d, Mesh& m, bool detail) {
    const float R = d.f->num("crown", 3) / 2, z = w.floorAt(d.c);
    Rng g(mix64(uint64_t(int64_t(d.c.x * 10)) << 20 ^ uint64_t(int64_t(d.c.y * 10))));
    const std::string& kind = d.f->get("species");
    const bool umbrella = kind == "umbrella", cone = kind == "cone";
    const float H = d.f->num("height", umbrella ? 6.2f
                                       : cone   ? R * 5
                                                : R * 2 + .9f),
                foot = cone       ? .05f
                       : umbrella ? H * .4f
                                  : H - R * 1.8f;
    const Color bark(150, 138, 120);
    const vec3 at = toWorld(d.c, z);
    if (umbrella) {
        m.tube(at - vec3(0, .3f, 0), at + vec3(.1f, foot * .7f, .05f), .27f, .2f, 9, M_BARK, bark);
        for (int k = 0; k < 7; k++) {
            const float a = float(k) * .9f + g.f() * .4f, r = R * g.range(.35f, .7f);
            m.tube(at + vec3(.1f, foot * .68f, .05f), at + vec3(std::cos(a) * r, foot + .7f, std::sin(a) * r), .13f,
                   .05f, 6, M_BARK, bark);
        }
    } else if (!cone)
        for (int k = 0; k < 4; k++) {
            const float a = float(k) * 1.57f + g.f();
            m.tube(at + vec3(std::cos(a) * .1f, -.1f, std::sin(a) * .1f),
                   at + vec3(std::cos(a) * R * .45f, foot + R * .5f, std::sin(a) * R * .45f), .045f, .03f, 5, M_BARK,
                   bark.scale(1.1f));
        }
    const float skin = 4 * PI * R * (umbrella ? (R + H - foot) / 2 : R);
    bush(m, g, at + vec3(0, foot, 0), R, H - foot, 15, int(skin * (detail ? 20.f : 5.f)), detail ? .24f : .46f);
}

}  // namespace vv
