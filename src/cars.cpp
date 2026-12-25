// The models: the drawings they are made from, and what is fitted to the bare body afterwards.
#include "cars.h"

#include <memory>
#include <unordered_map>

#include "bodywork.h"

namespace vv {
using namespace body;
namespace {

struct Post {  // a pillar between the side windows: where it stands on the belt line, where it ends, how wide it is
    float low, high, width;
};
struct Lamp {
    std::vector<vec3> outline;           // round the corner of the car: distance from the middle, height, radius
    std::vector<vec3> eyes;              // projectors: distance, height, radius
    std::vector<std::vector<vec2>> led;  // light strips
};
struct Area {
    std::vector<vec3> outline;
    Look look;
    float in = 0;
    bool mesh = false;
};
struct Design {
    Shape s;
    CarFacts facts;
    float gap = .027f, frame = .045f;  // from the belt line to the glass; roof frame and pillars beside it
    std::vector<vec3> windows;         // the side windows end here
    std::vector<Post> posts;
    bool chrome = false;
    std::vector<std::vector<vec3>> doors;
    std::vector<vec2> handles;
    View screenView = TOP, backView = REAR;
    vec2 screen{.02f, .955f}, back{.05f, .93f};  // which part of its sheet is glass
    float screenSide = .05f, backSide = .07f;
    float darkFrom = -9;  // tinted glass behind this
    bool noBack = false;
    Lamp head;
    std::vector<vec3> tail, tailIn, tailBlink, tailBack;
    std::vector<Area> front, rear, frontWrap, rearWrap, sides;
    std::vector<std::vector<vec3>> lines, frontLines, rearLines;  // more shut lines: side view, round front and rear
    float bonnet = .1f, bonnetSide = .13f;  // its front edge behind the nose, its sides inside the body's
    vec2 plateF{.45f, 0}, plateR{.8f, 0};   // height
    float dash = .3f, seats[2] = {-.05f, -.88f}, hip = .5f;
    bool rails = false, cladding = false, fin = true, wiper = true;
    int spokes = 5;
    float rim = .68f;
    Look rimLook{M_RIM, {176, 178, 181, 175}};
    bool cover = false;  // plastic wheel cover
    vec3 mirror{0, 0, 0};
    std::function<void(Builder&, Mesh&)> more;
};

// ---- small solids
// A rounded box, a cushion or an egg: e = 1 is an ellipsoid, smaller values have flatter sides.
void blob(Mesh& m, vec3 c, vec3 half, float e, const Look& k, int n, float lean = 0, float turn = 0, float taper = 0) {
    auto pw = [](float v, float p) { return (v < 0 ? -1.f : 1.f) * std::pow(std::fabs(v), p); };
    const int U = n * 2, V = n;
    const float cl = std::cos(lean), sl = std::sin(lean), ct = std::cos(turn), st = std::sin(turn);
    const uint32_t b = uint32_t(m.v.size());
    for (int j = 0; j <= V; j++)
        for (int i = 0; i <= U; i++) {
            const float v = PI * (float(j) / float(V) - .5f), u = 2 * PI * float(i) / float(U);
            const float cv = std::cos(v), sv = std::sin(v), cu = std::cos(u), su = std::sin(u);
            vec3 p(half.x * pw(cv, e) * pw(cu, e), half.y * pw(sv, e), half.z * pw(cv, e) * pw(su, e));
            vec3 q = normalize(vec3(pw(cv, 2 - e) * pw(cu, 2 - e) / half.x, pw(sv, 2 - e) / half.y,
                                    pw(cv, 2 - e) * pw(su, 2 - e) / half.z));
            if (taper != 0) {  // smaller towards one end of z
                const float s = 1 - std::fabs(taper) * smoothst(-1, 1, p.z / half.z * (taper < 0 ? -1.f : 1.f));
                p.x *= s;
                p.y *= s;
                q = normalize(q + vec3(0, 0, taper * .5f * (1 - q.z * q.z)));
            }
            auto rot = [&](vec3 a) {
                a = vec3(a.x * cl - a.y * sl, a.x * sl + a.y * cl, a.z);  // leans back
                return vec3(a.x * ct + a.z * st, a.y, a.z * ct - a.x * st);
            };
            put(m, c + rot(p), rot(q), k);
        }
    for (int j = 0; j < V; j++)
        for (int i = 0; i < U; i++) {
            const uint32_t q = b + uint32_t(j * (U + 1) + i), r = q + uint32_t(U) + 1;
            m.tri(q, r, r + 1);
            m.tri(q, r + 1, q + 1);
        }
}
// Turned on a lathe round an axle that points along z; the profile gives radius and z.
void lathe(Mesh& m, vec3 c, const std::vector<vec2>& prof, int n, const Look& k, float sz = 1) {
    for (size_t j = 0; j + 1 < prof.size(); j++) {
        const vec2 a = prof[j], b = prof[j + 1], d = normalize(b - a);
        auto dir = [&](size_t at) {  // smooth where the profile bends gently
            vec2 o(d.y, -d.x);
            if (at > 0 && at + 1 < prof.size()) {
                const vec2 u = normalize(prof[at] - prof[at - 1]), v = normalize(prof[at + 1] - prof[at]);
                if (dot(u, v) > .6f) o = normalize(vec2(u.y + v.y, -(u.x + v.x)));
            }
            return o;
        };
        const vec2 na = dir(j), nb = dir(j + 1);
        const uint32_t f = uint32_t(m.v.size());
        for (int i = 0; i <= n; i++) {
            const float w = 2 * PI * float(i) / float(n), co = std::cos(w), si = std::sin(w);
            put(m, c + vec3(co * a.x, si * a.x, sz * a.y), {co * na.x, si * na.x, sz * na.y}, k);
            put(m, c + vec3(co * b.x, si * b.x, sz * b.y), {co * nb.x, si * nb.x, sz * nb.y}, k);
        }
        for (int i = 0; i < n; i++) {
            const uint32_t q = f + uint32_t(i) * 2;
            m.tri(q, q + 2, q + 3);
            m.tri(q, q + 3, q + 1);
        }
    }
}
void pipe(Mesh& m, const std::vector<vec3>& p, float r, int n, const Look& k) {
    uint32_t before = 0;
    vec3 side(0, 0, 0);
    for (size_t i = 0; i < p.size(); i++) {
        const vec3 d = normalize((i + 1 < p.size() ? p[i + 1] : p[i]) - (i ? p[i - 1] : p[i]));
        vec3 s = i ? normalize(side - d * dot(side, d))
                   : normalize(cross(d, std::fabs(d.y) < .9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
        side = s;
        const vec3 t = cross(d, s);
        const uint32_t f = uint32_t(m.v.size());
        for (int j = 0; j <= n; j++) {
            const float w = 2 * PI * float(j) / float(n);
            const vec3 q = s * std::cos(w) + t * std::sin(w);
            put(m, p[i] + q * r, q, k);
        }
        if (i)
            for (int j = 0; j < n; j++) {
                const uint32_t a = before + uint32_t(j), b = f + uint32_t(j);
                m.tri(a, a + 1, b + 1);
                m.tri(a, b + 1, b);
            }
        before = f;
    }
}
void sheet(Mesh& m, vec3 a, vec3 b, vec3 c, vec3 d, const Look& k) {
    const vec3 n = normalize(cross(b - a, d - a));
    const uint32_t q = put(m, a, n, k);
    put(m, b, n, k);
    put(m, c, n, k);
    put(m, d, n, k);
    m.tri(q, q + 1, q + 2);
    m.tri(q, q + 2, q + 3);
}
void crate(Mesh& m, vec3 lo, vec3 hi, const Look& k) {
    const vec3 p[8] = {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z},
                       {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}};
    sheet(m, p[3], p[2], p[6], p[7], k);
    sheet(m, p[1], p[0], p[4], p[5], k);
    sheet(m, p[2], p[1], p[5], p[6], k);
    sheet(m, p[0], p[3], p[7], p[4], k);
    sheet(m, p[7], p[6], p[5], p[4], k);
}

// ---- wheels
void wheel(Mesh& m, const Design& d, vec3 c, float sz, int lod) {
    const float R = d.s.R, w = d.s.tyre / 2, r = R * d.rim;
    const int n = lod == 0 ? 36 : lod == 1 ? 18 : 10;
    const Look rubber{M_TYRE, {26, 26, 27, 55}}, groove{M_TYRE, {9, 9, 9, 10}};
    const Look bright = d.rimLook, dark{M_RIM, {bright.c.scale(.5f).withA(90)}};
    if (lod) {
        lathe(m, c, {{r, w * .9f}, {R - .02f, w}, {R, w * .75f}, {R, -w * .75f}, {R - .02f, -w}}, n, rubber, sz);
        const Look mean{M_RIM, d.cover || lod > 1 ? bright.c.scale(.62f) : Color(70, 71, 73, 90)};
        lathe(m, c, {{.004f, w * .62f}, {r * 1.01f, w * .8f}}, n, mean, sz);
        if (lod == 1 && !d.cover)
            for (int i = 0, k = d.spokes % 20; i < k; i++) {
                const float a = 2 * PI * (float(i) + .25f) / float(k), ca = std::cos(a), sa = std::sin(a),
                            h = r * 1.25f / float(k);
                const vec3 u(ca, sa, 0), v(-sa, ca, 0), z(0, 0, sz * w * .84f);
                sheet(m, c + z + v * -h * .8f, c + z + u * r - v * h, c + z + u * r + v * h, c + z + v * h * .8f,
                      bright);
            }
        return;
    }
    lathe(m, c,
          {{r - .004f, w * .74f},
           {r + .006f, w * .88f},
           {r + .02f, w * .95f},
           {(r + R) / 2, w},
           {R - .026f, w * .955f},
           {R - .009f, w * .86f},
           {R - .002f, w * .74f},
           {R, w * .6f},
           {R, w * .42f}},
          n, rubber, sz);
    for (float g : {.42f, -.02f}) {  // the grooves of the tread
        lathe(m, c, {{R, w * g}, {R - .007f, w * (g - .01f)}, {R - .007f, w * (g - .09f)}, {R, w * (g - .1f)}}, n,
              groove, sz);
        lathe(m, c, {{R, w * (g - .1f)}, {R, w * (g - .44f)}}, n, rubber, sz);
    }
    lathe(m, c, {{R, -w * .46f}, {R - .004f, -w * .8f}, {R - .03f, -w * .97f}, {r, -w * .9f}}, n, rubber, sz);
    const float face = w * .86f;
    if (d.cover) {  // a plastic cover: shallow, with slots
        const int S = d.spokes;
        lathe(m, c, {{r + .002f, face * 1.02f}, {r - .008f, face * 1.05f}, {r * .9f, face * 1.02f}}, n, bright, sz);
        lathe(m, c, {{r * .42f, face * .97f}, {r * .2f, face * 1.03f}, {.001f, face * 1.05f}}, n, bright, sz);
        lathe(m, c, {{r * .95f, face * .6f}, {.03f, face * .55f}}, n, Look{M_RIM, {16, 16, 17, 40}}, sz);
        for (int i = 0; i < S; i++) {
            const float a = 2 * PI * float(i) / float(S), half = PI / float(S) * .74f;
            const int q = 4;
            uint32_t f = uint32_t(m.v.size());
            for (int j = 0; j <= q; j++) {
                const float t = float(j) / float(q), e = a + (t * 2 - 1) * half;
                for (float rr : {r * .41f, r * .91f}) {
                    const float b = a + (e - a) * (rr < r * .6f ? 1.05f : .95f);
                    const float z = face * (rr < r * .6f ? .97f : 1.02f) - .004f * sq(t * 2 - 1);
                    const vec3 nn =
                        normalize(vec3(-std::sin(b) * (t * 2 - 1) * .3f, std::cos(b) * (t * 2 - 1) * .3f, sz));
                    put(m, c + vec3(std::cos(b) * rr, std::sin(b) * rr, sz * z), nn, bright);
                }
            }
            for (int j = 0; j < q; j++) {
                const uint32_t k = f + uint32_t(j) * 2;
                m.tri(k, k + 1, k + 3);
                m.tri(k, k + 3, k + 2);
            }
        }
        return;
    }
    // rim: lip, well, spokes
    lathe(m, c,
          {{r + .003f, face * .9f},
           {r + .002f, face},
           {r - .004f, face * 1.02f},
           {r - .011f, face * .98f},
           {r - .015f, face * .8f}},
          n, bright, sz);
    lathe(m, c, {{r - .015f, face * .8f}, {r - .024f, 0}, {r - .02f, -w * .8f}}, n, dark, sz);
    lathe(m, c, {{r - .02f, -w * .3f}, {.02f, -w * .3f}}, 20, Look{M_RIM, {10, 10, 11, 20}}, sz);
    // brake
    const Look steel{M_ALLOY, {120, 118, 115, 130}};
    lathe(m, c, {{.075f, w * .1f}, {r * .78f, w * .1f}, {r * .78f, -w * .1f}}, 32, steel, sz);
    blob(m, c + vec3(-r * .56f, r * .22f, sz * w * .12f), {.04f, .075f, .035f}, .35f, Look{M_TRIM, {58, 58, 60, 80}}, 5,
         0, 0);
    const int S = d.spokes % 20;
    const bool twin = d.spokes > 20;
    const float hub = r * .27f, end = r - .012f;
    for (int i = 0; i < S * (twin ? 2 : 1); i++) {
        const float a =
            twin ? 2 * PI * (float(i / 2) + (i & 1 ? .135f : -.135f)) / float(S) : 2 * PI * float(i) / float(S);
        const float lean = twin ? (i & 1 ? 1.f : -1.f) : 0.f;
        const float wide = twin ? r * .062f : r * clampv(1.05f / float(S), .06f, .2f);
        const int q = 5;
        const uint32_t f = uint32_t(m.v.size());
        for (int j = 0; j <= q; j++) {
            const float t = float(j) / float(q), rr = lerp(hub * .8f, end, t),
                        z = lerp(face * .72f, face * .96f, std::pow(t, .8f)) - .012f * std::sin(t * PI),
                        h = wide * (twin ? 1.f : lerp(1.05f, .92f, t)) * (1 + .5f * std::pow(t, 6.f)),
                        o = lean * r * .035f * (t - .5f);
            const vec3 u(std::cos(a), std::sin(a), 0), v(-std::sin(a), std::cos(a), 0);
            auto P = [&](float x, float y) { return c + u * rr + v * (x + o) + vec3(0, 0, sz * y); };
            const vec3 up(0, 0, sz);
            put(m, P(-h, z - .03f), -v, dark);
            put(m, P(-h, z - .007f), normalize(up * .5f - v), bright);
            put(m, P(-h * .7f, z), normalize(up - v * .25f), bright);
            put(m, P(h * .7f, z), normalize(up + v * .25f), bright);
            put(m, P(h, z - .007f), normalize(up * .5f + v), bright);
            put(m, P(h, z - .03f), v, dark);
        }
        for (int j = 0; j < q; j++)
            for (uint32_t s = 0; s < 5; s++) {
                const uint32_t k = f + uint32_t(j) * 6 + s;
                m.tri(k, k + 1, k + 7);
                m.tri(k, k + 7, k + 6);
            }
    }
    lathe(m, c, {{hub * 1.12f, face * .5f}, {hub * 1.1f, face * .7f}, {hub, face * .76f}, {.031f, face * .72f}}, 24,
          bright, sz);
    lathe(m, c, {{.031f, face * .72f}, {.029f, face * .8f}, {.02f, face * .83f}, {.001f, face * .84f}}, 18,
          Look{M_RIM, {60, 62, 65, 200}}, sz);
    for (int i = 0; i < 5; i++) {
        const float a = 2 * PI * (float(i) + .5f) / 5;
        lathe(m, c + vec3(std::cos(a) * hub * .78f, std::sin(a) * hub * .78f, 0),
              {{.009f, face * .5f}, {.009f, face * .775f}, {.001f, face * .78f}}, 6, Look{M_RIM, {30, 30, 32, 160}},
              sz);
    }
}

// ---- fitting out
// The outline of a windscreen or rear window, both halves; s runs along the sheet from its foot (0) to its top (1).
Ring pane(const Shape& f, const Pane& p, vec2 n, vec2 t, float l, vec2 span, float side, View v) {
    auto at = [&](float s, float z) {
        const vec2 q = p.foot + t * (s * l) + n * (p.bulge * 4 * s * (1 - s) - p.arc * z * z);
        // along the surface at the same height, not straight in
        const float dy = n.y * p.arc * z * z;
        return vec3(q.x - (std::fabs(t.y) > .05f ? t.x / t.y * -dy : 0), q.y + dy, z);
    };
    auto edge = [&](float s) {
        float z = f.W * .38f;
        for (int i = 0; i < 12; i++) {
            const vec3 q = at(s, z);
            z = lerp(z, f.cab(q.x) - f.tum(q.y - f.deck(q.x)), .7f);
        }
        return z - side;
    };
    std::vector<vec3> half;
    const float z0 = edge(span.x), z1 = edge(span.y);
    for (int i = 0; i <= 10; i++) half.push_back(at(span.x, z0 * float(i) / 10));
    for (int i = 1; i < 12; i++) {
        const float s = lerp(span.x, span.y, float(i) / 12);
        half.push_back(at(s, edge(s)));
    }
    for (int i = 10; i >= 0; i--) half.push_back(at(span.y, z1 * float(i) / 10));
    Ring r;
    for (vec3 q : half) r.push_back(v == TOP ? vec2(q.x, q.z) : vec2(q.z, q.y));
    for (size_t i = half.size(); i-- > 0;) {
        const vec2 q = r[i];
        r.push_back(v == TOP ? vec2(q.x, -q.y) : vec2(-q.x, q.y));
    }
    return r;
}

void windows(Builder& b, const Design& d) {
    const Shape& f = d.s;
    const bool open = b.lod == 0;
    // sides
    Ring above;
    const float x0 = -f.L / 2, x1 = f.L / 2;
    for (int i = 0; i <= 90; i++) {
        const float x = lerp(x0, x1, float(i) / 90);
        above.push_back({x, f.deck(x) + d.gap - d.frame});
    }
    above.push_back({x1, f.H + .3f});
    above.push_back({x0, f.H + .3f});
    Ring below;  // the shoulder shows better from above, but the glass starts at the belt line all the same
    for (int i = 0; i <= 90; i++) below.push_back({above[size_t(i)].x, above[size_t(i)].y + .055f});
    below.push_back({x1, f.sill});
    below.push_back({x0, f.sill});
    Paths64 glass = grow(cut(join(b.ch[SIDE].domain, {path(below)}), {path(above)}), -d.frame, false);
    if (!d.windows.empty()) glass = cut(glass, {path(shape(d.windows))});
    glass = soften(glass, .03f);
    if (open) b.place(SIDE, grow(glass, .011f), d.chrome ? CHROME : SATIN, -.0015f, d.chrome ? &CHROME : &SATIN);
    b.place(SIDE, glass, BLACK);
    Paths64 panes = glass;
    for (const Post& p : d.posts) {
        const float y0 = f.deck(p.low) - .05f, y1 = f.H + .1f, h = p.width / 2;
        panes = minus(panes, {path({{p.low - h, y0}, {p.low + h, y0}, {p.high + h, y1}, {p.high - h, y1}})});
    }
    if (open) {
        const Paths64 dark = {path(bar((d.darkFrom + x0) / 2, f.H / 2, std::max((d.darkFrom - x0) / 2, 0.f), f.H, 0))};
        const Paths64 rest = d.darkFrom > x0 ? minus(panes, dark) : panes;
        b.place(SIDE, rest, GLASS, .003f, &BLACK);
        if (d.darkFrom > x0) b.place(SIDE, cut(panes, dark), DARKGLASS, .003f, &BLACK);
    } else b.place(SIDE, panes, SOLID);
    // front and rear: such a pane can lie half in the view from above and half in the one from the front
    auto big = [&](const Pane& p, vec2 n, vec2 t, float l, vec2 span, float side, bool rear) {
        for (View v : {TOP, rear ? REAR : FRONT}) {
            // its lower end does not show from above if the pane is steep
            float s0 = 1;
            for (float s = 1; s > -.2f; s -= .05f) {
                const vec2 q = p.foot + t * (s * l) + n * (p.bulge * 4 * s * (1 - s));
                if (b.share(v, f.normal({q.x, q.y, 0})) < -.24f) break;
                s0 = s;
            }
            if (v == TOP && s0 > .99f) continue;
            const vec2 span_ = v == TOP && s0 > span.x ? vec2(s0, span.y) : span;
            const bool whole = span_.x == span.x;
            auto lies = [&](vec2 s, float in) { return Paths64{path(pane(f, p, n, t, l, s, in, v))}; };
            const float edge = open ? .028f : .02f;
            if (open && !rear && whole && d.wiper)
                b.place(v, lies({span.x - .13f, span.x + .06f}, side - .035f), SATIN);  // for the wipers
            b.place(v, soften(lies(span_, side), whole ? .035f : .01f), BLACK);
            const Paths64 in =
                soften(lies({span_.x + (whole ? edge / l : 0), span.y - edge / l}, side + edge), whole ? .03f : .01f);
            if (open) b.place(v, in, rear && d.darkFrom > x0 ? DARKGLASS : GLASS, .001f);
            else b.place(v, in, SOLID);
        }
    };
    big(f.screen, f.sn, f.st, f.sl, d.screen, d.screenSide, false);
    if (!d.noBack) big(f.back, f.bn, f.bt, f.bl, d.back, d.backSide, true);
}

// Slats or a honeycomb in a grille.
void grille(Builder& b, const std::vector<vec3>& o, float in, bool wrapped, bool rear, const Look& back) {
    const Paths64 a = {path(shape(o))};
    if (b.lod) {
        if (wrapped) b.wrap(rear, a, back);
        else b.place(rear ? REAR : FRONT, a, back);
        return;
    }
    if (wrapped) b.wrap(rear, a, DEEP, in, &SATIN);
    else b.place(rear ? REAR : FRONT, a, DEEP, in, &SATIN);
    float y0 = 9, y1 = -9;
    for (vec3 p : o) {
        y0 = std::min(y0, p.y);
        y1 = std::max(y1, p.y);
    }
    Paths64 bars;
    const int n = std::max(2, int((y1 - y0) / .036f));
    for (int i = 1; i < n; i++) bars.push_back(path(bar(0, lerp(y0, y1, float(i) / float(n)), 2, .0045f, 0)));
    bars = cut(bars, grow(a, -.004f));
    if (wrapped) b.wrap(rear, bars, SATIN, in * .35f);
    else b.place(rear ? REAR : FRONT, bars, SATIN, in * .35f);
}

void plate(Builder& b, bool rear, float y, float wide = .52f, float high = .11f) {
    Mesh& m = b.out.body;
    const Spot s = b.lift(rear ? REAR : FRONT, .1f, y);
    if (!s.ok) return;
    const float dir = rear ? -1.f : 1.f;
    vec3 n = normalize(vec3(s.n.x, s.n.y, 0)), up = normalize(vec3(0, 1, 0) - n * n.y), side = cross(up, n);
    const vec3 c = vec3(s.p.x, s.p.y, 0) + n * (b.lod ? .012f : .016f);
    auto rect = [&](float a0, float a1, float h0, float h1, float out, const Look& k) {
        const vec3 o = c + n * out;
        sheet(m, o + side * a0 + up * h0, o + side * a1 + up * h0, o + side * a1 + up * h1, o + side * a0 + up * h1, k);
    };
    (void)dir;
    const Look white{M_TRIM, {214, 215, 212, 150}}, blue{M_TRIM, {16, 44, 132, 150}}, ink{M_TRIM, {14, 14, 15, 120}};
    const float hw = wide / 2, hh = high / 2;
    if (!b.lod) {
        const vec3 q[4] = {side * -(hw + .008f) - up * (hh + .008f), side * (hw + .008f) - up * (hh + .008f),
                           side * (hw + .008f) + up * (hh + .008f), side * -(hw + .008f) + up * (hh + .008f)};
        for (int i = 0; i < 4; i++)
            sheet(m, c + q[i] - n * .02f, c + q[(i + 1) & 3] - n * .02f, c + q[(i + 1) & 3], c + q[i], BLACK);
        rect(-(hw + .008f), hw + .008f, -(hh + .008f), hh + .008f, 0, BLACK);
    }
    rect(-hw, hw, -hh, hh, .002f, white);
    rect(-hw, -hw + .042f, -hh, hh, .003f, blue);
    if (b.lod > 1) return;
    // 00 VV 00: a number that was never given out
    const float ch = high * .7f, cw = high * .4f, w = high * .1f;
    auto stroke_ = [&](float x, vec2 p, vec2 q) {
        const vec2 e = normalize(q - p), o = perpL(e) * (w / 2);
        const vec3 base = c + n * .0035f;
        auto P = [&](vec2 a) { return base + side * (x + a.x) + up * a.y; };
        sheet(m, P(p - o), P(q - o), P(q + o), P(p + o), ink);
    };
    const float step = cw * 1.32f, gap = cw * .62f, all = 6 * step + 2 * gap;
    float x = -all / 2 + .021f + cw * .16f;
    for (int i = 0; i < 6; i++) {
        const float t = ch / 2 - w / 2, u = cw / 2 - w / 2;
        if (i == 2 || i == 3) {
            stroke_(x + cw / 2, {-u, t}, {0, -t});
            stroke_(x + cw / 2, {0, -t}, {u, t});
        } else {
            const float e = w * .5f;
            stroke_(x + cw / 2, {-u, -t + e}, {-u, t - e});
            stroke_(x + cw / 2, {u, -t + e}, {u, t - e});
            stroke_(x + cw / 2, {-u, t}, {u, t});
            stroke_(x + cw / 2, {-u, -t}, {u, -t});
        }
        x += step + (i & 1 ? gap : 0);
    }
}

void lamps(Builder& b, const Design& d) {
    const Paths64 h = {path(shape(d.head.outline))};
    Mesh& m = b.out.body;
    if (!d.head.outline.empty()) {
        if (b.lod) {
            b.wrap(false, h, Look{M_TRIM, {58, 61, 66, 250}});
            if (b.lod == 1)
                for (const auto& l : d.head.led)
                    b.wrap(false, cut(stroke(l, .02f), h), Look{M_TRIM, {238, 240, 244, 180}});
        } else {
            const Look inside{M_TRIM, {34, 35, 37, 170}}, rim{M_TRIM, {20, 20, 21, 190}};
            float deep_ = .05f;  // room for the lenses, however slanted the front is
            for (vec3 e : d.head.eyes) {
                const float nx = b.around(false, e.x, e.y).n.x;
                deep_ = std::max(deep_, 2.5f * e.z * std::sqrt(std::max(0.f, 1 - nx * nx)) + .022f);
            }
            // the housing narrows towards a point behind the lamp
            vec2 mid(0, 0);
            for (vec3 p : d.head.outline) mid += vec2(p.x, p.y) / float(d.head.outline.size());
            const Spot centre = b.around(false, mid.x, mid.y);
            const vec3 hub = centre.p - normalize(centre.n + vec3(.6f, 0, 0)) * .5f;
            b.hub = &hub;
            b.wrap(false, h, inside, deep_, &rim);
            const Look strip{M_TRIM, {238, 240, 244, 180}};
            for (const auto& l : d.head.led)
                b.wrap(false, cut(stroke(l, .013f), grow(h, -.006f)), strip, .012f, &inside, deep_);
            b.hub = nullptr;
            for (vec3 e : d.head.eyes) {
                const Spot s = b.around(false, e.x, e.y);
                const float deep =
                    (e.z * 1.25f * std::sqrt(std::max(0.f, 1 - s.n.x * s.n.x)) + .008f) / std::max(s.n.x, .3f);
                const vec3 c = s.p - vec3(deep, 0, 0);
                for (float sz : {1.f, -1.f}) {
                    const vec3 at(c.x, c.y, c.z * sz);
                    // the lens and the ring round it, facing forward
                    const int n = 20;
                    const uint32_t f = uint32_t(m.v.size());
                    const Look lens{M_TRIM, {70, 76, 84, 255}};
                    for (int j = 0; j <= 4; j++)
                        for (int i = 0; i <= n; i++) {
                            const float a = 2 * PI * float(i) / float(n), t = float(j) / 4 * .42f * PI, r = std::sin(t);
                            const vec3 q(std::cos(t), r * std::cos(a), r * std::sin(a));
                            put(m, at + q * e.z - vec3(e.z * 1.02f, 0, 0), q, lens);
                        }
                    for (int j = 0; j < 4; j++)
                        for (int i = 0; i < n; i++) {
                            const uint32_t q = f + uint32_t(j * (n + 1) + i), r = q + uint32_t(n) + 1;
                            m.tri(q, r, r + 1);
                            m.tri(q, r + 1, q + 1);
                        }
                    std::vector<vec3> ring;
                    for (int i = 0; i <= n; i++) {
                        const float a = 2 * PI * float(i) / float(n);
                        ring.push_back(at + vec3(-.006f, std::cos(a) * e.z * 1.12f, std::sin(a) * e.z * 1.12f));
                    }
                    pipe(m, ring, e.z * .13f, 6, CHROME);
                }
            }
            // the clear cover
            Paths64 a = h;
            const std::array<Chart*, 4> all = {&b.ch[FRONT], &b.ch[TOP], &b.ch[SIDE], &b.ch[VIEWS]};
            std::vector<std::vector<Part>> kept;
            for (Chart* c : all) {
                kept.push_back(c->parts);
                c->parts.clear();
            }
            b.wrap(false, a, COVER);
            for (size_t i = 0; i < all.size(); i++)
                kept[i].insert(kept[i].end(), all[i]->parts.begin(), all[i]->parts.end());
            for (size_t i = 0; i < all.size(); i++) all[i]->parts = kept[i];
        }
    }
    if (d.tail.empty()) return;
    b.wrap(true, {path(shape(d.tail))}, RED, b.lod ? 0 : -.004f, b.lod ? nullptr : &RED);
    if (b.lod > 1) return;
    if (!d.tailIn.empty()) b.wrap(true, {path(shape(d.tailIn))}, Look{M_TRIM, {205, 14, 16, 245}}, b.lod ? 0 : -.0046f);
    if (!d.tailBlink.empty())
        b.wrap(true, {path(shape(d.tailBlink))}, Look{M_TRIM, {214, 104, 22, 240}}, b.lod ? 0 : -.0046f);
    if (!d.tailBack.empty())
        b.wrap(true, {path(shape(d.tailBack))}, Look{M_TRIM, {206, 208, 210, 240}}, b.lod ? 0 : -.0046f);
}

void cabin(Builder& b, const Design& d) {  // what one sees through the windows
    Mesh& m = b.out.body;
    const Shape& f = d.s;
    const float half = std::min(f.W / 2, f.cab(f.screen.foot.x - .1f) + .04f) - .12f, floor_ = f.sill + .1f;
    const Look seat = CLOTH, hard{M_TRIM, {26, 26, 28, 70}};
    const float front = f.screen.foot.x - d.dash, back = d.backView == TOP ? f.back.foot.x : f.back.foot.x + .05f;
    sheet(m, {back, floor_, half}, {front + .5f, floor_, half}, {front + .5f, floor_, -half}, {back, floor_, -half},
          hard);
    // dashboard, with the hood over the dials and the screen in the middle
    const float top = f.deck(f.screen.foot.x) - .035f;
    blob(m, {front + .2f, top - .13f, 0}, {.27f, .15f, half + .03f}, .3f, hard, 8);
    blob(m, {front - .02f, top - .3f, 0}, {.13f, .3f, .15f}, .3f, hard, 6);
    const float side = -f.W * .205f;
    blob(m, {front - .03f, top + .005f, side}, {.09f, .05f, .17f}, .5f, hard, 6);
    crate(m, {front - .075f, top - .05f, -.12f}, {front - .06f, top + .07f, .12f}, Look{M_TRIM, {8, 9, 11, 240}});
    {  // steering wheel
        std::vector<vec3> ring;
        const vec3 c(front - .2f, top - .02f, side);
        const float r = .185f;
        for (int i = 0; i <= 28; i++) {
            const float a = 2 * PI * float(i) / 28;
            ring.push_back(c + vec3(std::cos(a) * r * .42f, std::cos(a) * r * .9f, std::sin(a) * r));
        }
        pipe(m, ring, .015f, 7, Look{M_TRIM, {16, 16, 17, 90}});
        blob(m, c + vec3(.03f, -.02f, 0), {.035f, .06f, .075f}, .6f, hard, 5, -.4f);
        for (float a : {-1.f, 1.f}) pipe(m, {c + vec3(.02f, -.01f, 0), c + vec3(0, -.01f, a * r)}, .014f, 5, hard);
    }
    auto chair = [&](float x, float z, float w, bool bench) {
        const float y = d.hip;
        blob(m, {x + .16f, y - .1f, z}, {.29f, .1f, w}, .42f, seat, 7, .1f);
        blob(m, {x - .14f, y + .27f, z}, {.085f, .34f, w * .98f}, .42f, seat, 8, .3f);
        const int heads = bench ? 3 : 1;
        for (int i = 0; i < heads; i++)
            blob(m, {x - .29f, y + .665f - (bench ? .03f : 0.f), z + (bench ? float(i - 1) * w * .66f : 0.f)},
                 {.05f, .085f, .125f}, .5f, seat, 6, .2f);
    };
    chair(d.seats[0], side, .25f, false);
    chair(d.seats[0], -side, .25f, false);
    if (d.seats[1] > -8) {
        chair(d.seats[1], 0, half - .06f, true);
        const float shelf = f.deck(back) - .03f, from = d.seats[1] - .27f;
        if (from > back + .1f)
            sheet(m, {back, shelf, half}, {from, shelf, half}, {from, shelf, -half}, {back, shelf, -half}, hard);
    }
    // the mirror behind the windscreen
    const vec2 t = f.screen.foot + f.st * (f.sl * .84f);
    blob(m, {t.x - .06f, t.y - .02f, 0}, {.018f, .034f, .11f}, .5f, BLACK, 5);
}

void fittings(Builder& b, const Design& d) {
    Mesh& m = b.out.body;
    const Shape& f = d.s;
    const int lod = b.lod;
    // under the body; at its ends the plate follows the round corners
    const Look low{M_TRIM, {8, 8, 9, 20}};
    auto inside = [&](float x, float z) {
        while (z > .1f && f.bodyOnly(x, f.sill + .016f, z) > -.004f) z -= .01f;
        return z;
    };
    const int n = lod ? 16 : 44;
    const float tunnel = f.W / 2 - .42f, y = f.sill + .006f;
    float before = 0, xb = 0;
    for (int i = 0; i <= n; i++) {
        const float x =
            lerp(-f.L / 2 + f.tail(f.sill + .02f) + .05f, f.L / 2 - f.nose(f.sill + .02f) - .05f, float(i) / float(n));
        float z = f.side(x, f.sill + .016f) - .008f;
        z = std::min(z, inside(x, z));
        for (float a : {f.fa, f.ra})
            if (std::fabs(x - a) < f.R + f.arch) z = tunnel;
        if (i) sheet(m, {xb, y, -before}, {x, y, -z}, {x, y, z}, {xb, y, before}, low);
        before = z;
        xb = x;
    }
    const int seg = lod ? 8 : 26;
    for (float a : {f.fa, f.ra})
        for (float sz : {1.f, -1.f}) {
            const float r = f.R + f.arch - .001f, zo = f.side(a, f.R + r * .9f) - .03f,
                        end = std::asin(clampv((f.sill + .01f - f.R) / r, -.9f, .9f));
            for (int i = 0; i < seg; i++) {
                const float w0 = lerp(end, PI - end, float(i) / float(seg)),
                            w1 = lerp(end, PI - end, float(i + 1) / float(seg));
                const vec3 p0(a + std::cos(w0) * r, f.R + std::sin(w0) * r, 0),
                    p1(a + std::cos(w1) * r, f.R + std::sin(w1) * r, 0), zi(0, 0, sz * tunnel), zz(0, 0, sz * zo);
                sheet(m, p0 + zi, p1 + zi, p1 + zz, p0 + zz, DEEP);
                const uint32_t q = put(m, vec3(a, f.R, 0) + zi, {0, 0, sz}, DEEP);
                put(m, p0 + zi, {0, 0, sz}, DEEP);
                put(m, p1 + zi, {0, 0, sz}, DEEP);
                m.tri(q, q + 1, q + 2);
            }
            wheel(m, d, {a, f.R, sz * (f.side(a, f.R + r * .9f) - .012f - f.tyre / 2)}, sz, lod);
        }
    // door mirrors
    if (d.mirror.x != 0 || d.mirror.y != 0)
        for (float sz : {1.f, -1.f}) {
            const vec3 c(d.mirror.x, d.mirror.y, sz * d.mirror.z);
            const bool tall = f.H > 2;
            const vec3 half = tall ? vec3(.07f, .17f, .11f) : vec3(.058f, .064f, .1f);
            if (lod < 2) {
                blob(m, c, half, .62f, d.cladding || tall ? SATIN : PAINT, lod ? 5 : 10, 0, sz * -.16f,
                     tall ? 0.f : sz * .3f);
                const vec3 g = c + vec3(-half.x * .93f, .002f, 0);
                const Look glass{M_ALLOY, {150, 156, 162, 255}};
                std::vector<vec3> e;
                for (vec2 q : bar(0, 0, half.z * .83f, half.y * .8f, .03f))
                    e.push_back(g + vec3(0, q.y * (tall ? 1.f : 1 - .3f * smoothst(-1, 1, q.x * sz / half.z)), q.x));
                const uint32_t k = put(m, g, {-1, 0, 0}, glass);
                for (vec3 q : e) put(m, q, {-1, 0, 0}, glass);
                for (size_t i = 0; i < e.size(); i++)
                    m.tri(k, k + 1 + uint32_t(i), k + 1 + uint32_t((i + 1) % e.size()));
                const float in = f.side(d.mirror.x, f.deck(d.mirror.x) - .06f) - .03f;
                blob(m, {c.x - .005f, c.y - half.y * .72f, sz * (in + d.mirror.z - half.z * .3f) / 2},
                     {.035f, .02f, (d.mirror.z - in) / 2 + .02f}, .6f, SATIN, lod ? 3 : 6);
            }
        }
    if (lod) return;
    for (vec2 h : d.handles)
        for (float sz : {1.f, -1.f}) {
            const Spot s = b.lift(SIDE, h.x, h.y);
            blob(m, {s.p.x, s.p.y, sz * (s.p.z + .022f)}, {.093f, .0125f, .011f}, .5f,
                 d.cladding || d.cover ? SATIN : PAINT, 8);
            for (float e : {-.07f, .07f})
                blob(m, {s.p.x + e, s.p.y, sz * (s.p.z + .008f)}, {.02f, .011f, .018f}, .6f, SATIN, 5);
        }
    // wipers rest at the foot of the windscreen
    if (d.wiper)
        for (int k = 0; k < 2; k++) {
            std::vector<vec3> arm, blade;
            const float z0 = k ? .06f : -.52f, z1 = k ? .6f : .02f;
            for (int i = 0; i <= 8; i++) {
                const float t = float(i) / 8, z = lerp(z0, z1, t);
                const float s = d.screen.x + .025f + .045f * t;
                const vec2 q = f.screen.foot + f.st * (s * f.sl) + f.sn * (f.screen.bulge * 4 * s * (1 - s));
                const float dx = f.screen.arc * z * z / std::max(f.sn.x, .2f);
                Spot at = d.screenView == TOP ? b.lift(TOP, q.x - dx, std::fabs(z)) : b.lift(FRONT, std::fabs(z), q.y);
                if (!at.ok) continue;
                const vec3 e(at.p.x + at.n.x * .014f, at.p.y + at.n.y * .014f, z);
                blade.push_back(e);
                if (t < .56f)
                    arm.push_back(e + vec3(at.n.x, at.n.y, 0) * .014f +
                                  vec3(f.sn.x, -f.sn.y * .2f, 0) * (.05f * (1 - t / .56f)));
            }
            if (blade.size() > 1) pipe(m, blade, .006f, 5, SATIN);
            if (arm.size() > 1) pipe(m, arm, .008f, 5, SATIN);
        }
    if (d.fin) {
        const float x = f.back.top.x + .22f;
        const Spot s = b.lift(TOP, x, .001f);
        if (s.ok) blob(m, {x, s.p.y + .012f, 0}, {.075f, .032f, .018f}, .9f, PAINT, 8, -.15f);
    }
    if (d.rails)
        for (float sz : {1.f, -1.f}) {
            std::vector<vec3> r;
            const float a = f.screen.top.x - .12f, e = f.back.top.x + .16f;
            for (int i = 0; i <= 20; i++) {
                const float t = float(i) / 20, x = lerp(a, e, t), h = .045f * std::min(1.f, std::min(t, 1 - t) * 9);
                const float z = f.cab(x) - f.tum(f.roof(x) - f.deck(x)) - .055f;
                const Spot s = b.lift(TOP, x, z);
                if (s.ok) r.push_back({x, s.p.y + h, sz * z});
            }
            pipe(m, r, .013f, 7, Look{M_ALLOY, {70, 71, 73, 150}});
        }
}

CarMesh build(const Design& d, int lod, const Builder::Known* known) {
    Builder b(d.s, lod, known);
    const Shape& f = d.s;
    // lines of the doors, bonnet and tailgate first: whatever covers them comes later
    for (const auto& r : d.doors) b.line(SIDE, shape(r), .0055f);
    if (lod == 0) {
        Ring r;  // the bonnet
        const float zb = f.plan(f.L / 2 - .3f) - d.bonnetSide - .02f;
        auto nose = [&](float z) { return f.L / 2 - d.bonnet - z * z * (f.noseA + f.noseB * z * z); };
        for (int i = 0; i <= 14; i++) {
            const float x = lerp(f.screen.foot.x - .1f, nose(zb) - .06f, float(i) / 14);
            r.push_back(
                {x, f.plan(x) - d.bonnetSide + .03f * smoothst(f.screen.foot.x + .3f, f.screen.foot.x - .1f, x)});
        }
        for (int i = 0; i <= 12; i++) {
            const float z = zb * (1 - float(i) / 12) - .001f;
            r.push_back({nose(z), z});
        }
        b.line(TOP, r, .006f);
    }
    if (d.cladding && lod < 2) {
        Paths64 a = {path(shape({{-f.L / 2, f.sill - .1f, 0},
                                 {f.L / 2, f.sill - .1f, 0},
                                 {f.L / 2, f.sill + .1f, 0},
                                 {-f.L / 2, f.sill + .1f, 0}}))};
        for (float x : {f.fa, f.ra}) a = join(a, {path(disc(x, f.R, f.R + f.arch + .055f, 48))});
        b.place(SIDE, a, PLASTIC, lod ? 0 : -.004f, lod ? nullptr : &PLASTIC);
    }
    for (const Area& a : d.sides)
        b.place(SIDE, {path(shape(a.outline))}, a.look, lod ? 0 : a.in, a.in != 0 && !lod ? &a.look : nullptr);
    for (const auto& r : d.lines) b.line(SIDE, shape(r), .005f);
    if (lod == 0 && !d.head.outline.empty()) {  // the seam from the headlamp down to the wheel
        const Ring lamp = shape(d.head.outline);
        vec2 e = lamp[0];
        for (vec2 p : lamp)
            if (p.x - p.y * .3f > e.x - e.y * .3f) e = p;
        const vec3 s = b.around(false, e.x, e.y).p;
        const float a = .92f, r = f.R + f.arch - .004f;
        const vec2 to(f.fa + std::cos(a) * r, f.R + std::sin(a) * r), from(s.x, s.y), way = to - from;
        Ring seam;
        for (int i = 0; i <= 8; i++) {
            const float t = float(i) / 8;
            seam.push_back(from + way * t + perpL(way) * (.45f * t * (1 - t)));
        }
        b.line(SIDE, seam, .0045f);
    }
    windows(b, d);
    for (const Area& a : d.frontWrap) {
        if (a.mesh) grille(b, a.outline, a.in, true, false, BLACK);
        else b.wrap(false, {path(shape(a.outline))}, a.look, lod ? 0 : a.in, a.in != 0 && !lod ? &SATIN : nullptr);
    }
    for (const Area& a : d.rearWrap)
        b.wrap(true, {path(shape(a.outline))}, a.look, lod ? 0 : a.in, a.in != 0 && !lod ? &a.look : nullptr);
    if (lod == 0) {
        for (const auto& r : d.frontLines) b.line(false, shape(r), .0045f);
        for (const auto& r : d.rearLines) b.line(true, shape(r), .0055f);
    }
    for (const Area& a : d.front) {
        std::vector<vec3> o = a.outline;
        if (a.mesh) grille(b, o, a.in, false, false, BLACK);
        else b.place(FRONT, {path(shape(o))}, a.look, lod ? 0 : a.in, a.in != 0 && !lod ? &SATIN : nullptr);
    }
    for (const Area& a : d.rear)
        b.place(REAR, {path(shape(a.outline))}, a.look, lod ? 0 : a.in, a.in != 0 && !lod ? &SATIN : nullptr);
    lamps(b, d);
    for (float x : {f.fa, f.ra})
        b.place(SIDE,
                {path(disc(x, f.R, f.R + f.arch,
                           lod == 0   ? 64
                           : lod == 1 ? 24
                                      : 14))},
                DEEP, .035f, d.cladding ? &PLASTIC : &PAINT, d.cladding ? -.004f : 0.f, true);
    b.finish();
    if (lod < 2 && d.plateF.x > 0) plate(b, false, d.plateF.x);
    if (lod < 2 && d.plateR.x > 0) plate(b, true, d.plateR.x);
    fittings(b, d);
    if (lod == 0) cabin(b, d);
    if (d.more) d.more(b, b.out.body);
    for (Vertex& v : b.out.body.v)  // road dust on the lower part
        if (v.mat == M_CAR) {
            const float k = smoothst(f.sill - .02f, f.sill + .42f, v.p.y);
            v.c = Color(int(lerp(206, 255, k)), int(lerp(199, 255, k)), int(lerp(188, 255, k)), v.c.a);
        }
    return std::move(b.out);
}

// ---- the drawings
// A shape and its mirror image, for things that lie across the middle: the right half is given from top to bottom.
std::vector<vec3> across(std::vector<vec3> half) {
    std::vector<vec3> o = half;
    for (size_t i = half.size(); i-- > 0;) o.push_back({-half[i].x, half[i].y, half[i].z});
    return o;
}

void common(Shape& s) {
    s.sec0 = {{-.8f, .034f}, {-.5f, .006f}, {-.42f, 0},   {-.34f, .006f}, {-.2f, .017f}, {-.08f, .013f},
              {0, 0},        {.05f, .014f}, {.1f, .032f}, {.2f, .078f},   {.4f, .2f}};
    s.foot0 = {{.1f, .07f}, {.2f, .036f}, {.27f, .012f}, {.33f, 0}, {.6f, 0}, {3.5f, 0}};
    s.tum0 = {{-1.2f, 0},   {-.04f, 0},   {0, .003f},   {.1f, .031f}, {.2f, .069f},
              {.3f, .117f}, {.4f, .175f}, {.5f, .243f}, {.7f, .4f}};
}

Design compact() {
    Design d;
    Shape& s = d.s;
    common(s);
    s.L = 4.28f, s.W = 1.79f, s.H = 1.46f, s.fa = 1.27f, s.ra = -1.36f, s.R = .316f, s.tyre = .205f;
    s.sill = .18f;
    s.plan0 = {{2.3f, .77f}, {2.14f, .80f}, {1.9f, .845f},   {1.6f, .877f},  {1.27f, .89f}, {.8f, .893f},
               {0, .895f},   {-.8f, .895f}, {-1.37f, .892f}, {-1.7f, .872f}, {-2.f, .835f}, {-2.3f, .79f}};
    s.deck0 = {{2.3f, .6f},  {2.12f, .69f}, {1.95f, .745f}, {1.6f, .815f},  {1.2f, .87f}, {.9f, .903f},
               {.6f, .918f}, {0, .938f},    {-.8f, .962f},  {-1.4f, .985f}, {-2, 1.f},    {-2.3f, 1.f}};
    s.crown0 = {{2.3f, .015f}, {2.f, .035f},  {1.6f, .055f}, {1.1f, .07f},
                {.6f, .07f},   {-1.6f, .02f}, {-2.f, 0},     {-2.3f, 0}};
    s.crease0 = {{2.3f, .69f}, {1.6f, .735f}, {.8f, .765f}, {-.6f, .81f}, {-1.6f, .85f}, {-2.3f, .87f}};
    s.roof0 = {{.7f, 1.33f},   {.4f, 1.395f},   {.1f, 1.435f},   {-.2f, 1.455f}, {-.5f, 1.458f},
               {-.9f, 1.445f}, {-1.4f, 1.405f}, {-1.9f, 1.345f}, {-2.3f, 1.29f}};
    s.cab0 = {{1.3f, .79f},  {.9f, .822f}, {.5f, .843f},  {-.4f, .845f},
              {-1.f, .832f}, {-1.5f, .8f}, {-2.f, .735f}, {-2.3f, .7f}};
    s.nose0 = {{.1f, .13f},   {.17f, .085f}, {.23f, .04f}, {.3f, .012f}, {.4f, 0},  {.5f, 0},
               {.57f, .012f}, {.64f, .036f}, {.7f, .075f}, {.78f, .15f}, {1.f, .4f}};
    s.tail0 = {{.1f, .11f},  {.19f, .06f},  {.28f, .02f}, {.37f, .002f}, {.52f, 0},    {.6f, .012f}, {.635f, .035f},
               {.67f, .05f}, {.82f, .062f}, {.95f, .08f}, {.985f, .1f},  {1.05f, .2f}, {1.4f, .8f}};
    s.screen = {{1.03f, .965f}, {.17f, 1.41f}, .013f, .2f};
    s.back = {{-2.057f, .97f}, {-1.67f, 1.385f}, .02f, .1f};
    d.windows = {{1.5f, .8f, 0},      {1.5f, 1.7f, 0},       {-1.2f, 1.7f, 0},
                 {-1.38f, 1.3f, .1f}, {-1.56f, 1.03f, .03f}, {-1.52f, .8f, 0}};
    d.posts = {{-.19f, -.27f, .085f}, {-1.2f, -1.12f, .03f}};
    d.doors = {{{.72f, .93f, 0}, {.85f, .8f, .1f}, {.83f, .5f, .2f}, {.76f, .27f, .05f}, {-.13f, .265f, 0}},
               {{-.13f, .265f, 0}, {-.16f, .6f, .3f}, {-.19f, .98f, 0}},
               {{-.13f, .265f, 0}, {-.88f, .265f, .08f}, {-1.f, .5f, .25f}, {-1.17f, .73f, .2f}, {-1.2f, 1.02f, 0}}};
    d.handles = {{-.03f, .8f}, {-1.0f, .835f}};
    d.head.outline = {{.4f, .645f, .02f}, {.44f, .69f, .02f},  {.72f, .745f, .1f},
                      {1.06f, .8f, .03f}, {1.0f, .725f, .05f}, {.8f, .655f, .05f}};
    d.head.eyes = {{.57f, .678f, .027f}, {.7f, .69f, .03f}};
    d.head.led = {{{.42f, .652f}, {.8f, .664f}, {.96f, .725f}}};
    d.front = {{across({{.41f, .69f, .01f}, {.385f, .632f, .015f}}), SATIN, .02f, true},
               {across({{.56f, .4f, .03f}, {.5f, .25f, .04f}}), DEEP, .03f, true}};
    d.frontWrap = {{{{.62f, .4f, .02f}, {.86f, .45f, .03f}, {.84f, .28f, .03f}, {.6f, .27f, .02f}}, DEEP, .025f, true}};
    d.tail = {{.5f, .79f, .02f},   {.52f, .925f, .03f}, {.8f, .945f, .05f},
              {1.08f, .95f, .03f}, {1.02f, .84f, .05f}, {.86f, .775f, .04f}};
    d.tailIn = {
        {.54f, .815f, .012f}, {.55f, .86f, .012f}, {.95f, .885f, .02f}, {.93f, .85f, .02f}, {.84f, .805f, .02f}};
    d.tailBlink = {{.74f, .895f, .01f}, {.74f, .925f, .01f}, {.95f, .93f, .01f}, {.95f, .905f, .01f}};
    d.tailBack = {{.56f, .885f, .01f}, {.56f, .91f, .01f}, {.7f, .92f, .01f}, {.7f, .89f, .01f}};
    d.rear = {{across({{.6f, .37f, .03f}, {.55f, .15f, 0}}), PLASTIC, .008f}};
    d.rearWrap = {{{{.62f, .5f, .01f}, {.62f, .525f, .01f}, {.78f, .53f, .01f}, {.78f, .505f, .01f}}, RED, -.002f}};
    d.rearLines = {{{0, .635f, 0}, {.55f, .64f, .05f}, {.66f, .8f, .1f}, {.68f, 1.05f, 0}},
                   {{.66f, .77f, 0}, {.9f, .7f, 0}, {1.12f, .62f, 0}}};
    d.plateF = {.5f, 0}, d.plateR = {.76f, 0};
    d.mirror = {.68f, .975f, .955f};
    d.spokes = 25;
    d.seats[0] = -.08f, d.seats[1] = -.9f, d.hip = .52f;
    d.dash = .33f;
    return d;
}

Design smallHatch() {
    Design d = compact();
    Shape& s = d.s;
    s.L = 4.03f, s.W = 1.745f, s.H = 1.45f, s.fa = 1.205f, s.ra = -1.335f, s.R = .305f, s.tyre = .19f;
    s.plan0 = {{2.2f, .74f}, {2.01f, .775f}, {1.8f, .818f},  {1.5f, .852f},  {1.2f, .866f}, {.7f, .871f},
               {0, .8725f},  {-.8f, .8725f}, {-1.33f, .87f}, {-1.62f, .85f}, {-1.9f, .81f}, {-2.2f, .76f}};
    s.deck0 = {{2.2f, .62f}, {2.f, .72f}, {1.85f, .775f}, {1.5f, .845f},  {1.1f, .895f},  {.85f, .922f},
               {.5f, .935f}, {0, .955f},  {-.8f, .985f},  {-1.3f, 1.01f}, {-1.9f, 1.03f}, {-2.2f, 1.03f}};
    s.crown0 = {{2.2f, .015f}, {1.9f, .035f}, {1.5f, .055f}, {1.f, .065f},
                {.5f, .065f},  {-1.5f, .02f}, {-1.9f, 0},    {-2.2f, 0}};
    s.crease0 = {{2.2f, .74f}, {1.5f, .765f}, {.7f, .785f}, {-.6f, .83f}, {-1.5f, .88f}, {-2.2f, .9f}};
    s.roof0 = {{.65f, 1.32f},   {.35f, 1.39f},   {.05f, 1.43f},   {-.25f, 1.45f}, {-.55f, 1.452f},
               {-.95f, 1.435f}, {-1.4f, 1.395f}, {-1.8f, 1.345f}, {-2.2f, 1.29f}};
    s.cab0 = {{1.2f, .765f},  {.85f, .798f}, {.45f, .818f},   {-.4f, .82f},
              {-.95f, .805f}, {-1.4f, .77f}, {-1.85f, .705f}, {-2.2f, .66f}};
    s.nose0 = {{.1f, .14f},  {.17f, .09f},  {.23f, .045f}, {.3f, .014f}, {.4f, 0},    {.52f, 0},
               {.6f, .012f}, {.68f, .035f}, {.75f, .075f}, {.83f, .15f}, {1.05f, .4f}};
    s.tail0 = {{.1f, .11f},   {.19f, .06f},  {.28f, .02f},  {.37f, .002f},  {.54f, 0},    {.62f, .014f}, {.655f, .035f},
               {.69f, .048f}, {.84f, .058f}, {.97f, .075f}, {1.01f, .095f}, {1.08f, .2f}, {1.4f, .8f}};
    s.noseA = .13f, s.noseB = .3f;
    s.screen = {{1.0f, .985f}, {.13f, 1.4f}, .013f, .2f};
    s.back = {{-1.93f, .995f}, {-1.62f, 1.375f}, .02f, .1f};
    s.crisp = .016f;
    d.windows = {{1.4f, .8f, 0},       {1.4f, 1.7f, 0},      {-1.12f, 1.7f, 0},
                 {-1.28f, 1.3f, .08f}, {-1.4f, 1.05f, .03f}, {-1.36f, .8f, 0}};
    d.posts = {{-.2f, -.28f, .08f}, {-1.12f, -1.06f, .028f}};
    d.doors = {{{.7f, .94f, 0}, {.8f, .8f, .1f}, {.78f, .5f, .2f}, {.7f, .275f, .05f}, {-.15f, .27f, 0}},
               {{-.15f, .27f, 0}, {-.18f, .6f, .3f}, {-.2f, .99f, 0}},
               {{-.15f, .27f, 0}, {-.86f, .27f, .08f}, {-.97f, .5f, .25f}, {-1.12f, .73f, .2f}, {-1.12f, 1.04f, 0}}};
    d.handles = {{-.05f, .845f}, {-.95f, .875f}};
    d.head.outline = {{.36f, .69f, .02f}, {.4f, .735f, .03f}, {.62f, .82f, .12f}, {1.0f, .885f, .04f},
                      {.96f, .79f, .06f}, {.74f, .69f, .08f}, {.5f, .665f, .05f}};
    d.head.eyes = {{.52f, .722f, .034f}, {.67f, .753f, .038f}};
    d.head.led = {{{.4f, .682f}, {.55f, .677f}, {.76f, .712f}, {.92f, .8f}}};
    d.front = {{across({{.36f, .725f, .01f}, {.31f, .675f, .03f}}), BLACK, .008f, true},
               {across({{.5f, .43f, .05f}, {.43f, .245f, .06f}}), DEEP, .03f, true}};
    d.frontWrap = {{{{.6f, .42f, .03f}, {.8f, .46f, .05f}, {.78f, .3f, .05f}, {.6f, .27f, .03f}}, DEEP, .025f, true}};
    d.tail = {{.62f, .7f, .03f},  {.6f, .84f, .05f}, {.66f, .985f, .05f}, {.9f, .99f, .06f},
              {1.0f, .93f, .06f}, {.92f, .8f, .08f}, {.82f, .7f, .04f}};
    d.tailIn = {{.66f, .75f, .02f}, {.65f, .86f, .02f}, {.86f, .88f, .03f}, {.82f, .75f, .03f}};
    d.tailBlink = {{.67f, .895f, .015f}, {.69f, .945f, .02f}, {.9f, .955f, .03f}, {.89f, .905f, .02f}};
    d.tailBack = {{.7f, .715f, .008f}, {.7f, .735f, .008f}, {.8f, .735f, .008f}, {.79f, .715f, .008f}};
    d.rear = {{across({{.52f, .34f, .05f}, {.5f, .15f, 0}}), PLASTIC, .008f}};
    d.rearWrap = {{{{.6f, .43f, .01f}, {.6f, .455f, .01f}, {.74f, .46f, .01f}, {.74f, .435f, .01f}}, RED, -.002f}};
    d.rearLines = {{{0, .655f, 0}, {.5f, .66f, .06f}, {.58f, .84f, .15f}, {.62f, 1.07f, 0}},
                   {{.55f, .67f, 0}, {.85f, .66f, 0}, {1.05f, .62f, 0}}};
    d.plateF = {.53f, 0}, d.plateR = {.8f, 0};
    d.mirror = {.66f, .995f, .93f};
    d.spokes = 7;
    d.rim = .665f;
    d.seats[0] = -.1f, d.seats[1] = -.88f, d.hip = .54f;
    return d;
}

Design city() {
    Design d = smallHatch();
    Shape& s = d.s;
    s.L = 3.5f, s.W = 1.63f, s.H = 1.475f, s.fa = 1.09f, s.ra = -1.25f, s.R = .285f, s.tyre = .165f, s.sill = .17f;
    s.plan0 = {{1.95f, .67f}, {1.75f, .705f}, {1.5f, .762f}, {1.25f, .796f},  {1.0f, .81f},  {.6f, .815f},
               {0, .815f},    {-.7f, .815f},  {-1.2f, .81f}, {-1.45f, .785f}, {-1.7f, .74f}, {-1.95f, .69f}};
    s.deck0 = {{1.95f, .64f}, {1.73f, .755f}, {1.58f, .81f}, {1.3f, .87f},   {1.f, .912f},   {.8f, .932f},
               {.45f, .945f}, {0, .96f},      {-.7f, .985f}, {-1.2f, 1.01f}, {-1.7f, 1.03f}, {-1.95f, 1.03f}};
    s.crown0 = {{1.95f, .02f}, {1.6f, .045f}, {1.2f, .065f}, {.8f, .07f}, {-1.3f, .02f}, {-1.65f, 0}, {-1.95f, 0}};
    s.crease0 = {{1.95f, .76f}, {1.3f, .775f}, {.6f, .79f}, {-.6f, .825f}, {-1.3f, .86f}, {-1.95f, .87f}};
    s.roof0 = {{.7f, 1.3f},    {.4f, 1.385f},   {.1f, 1.44f},   {-.2f, 1.47f},  {-.5f, 1.476f},
               {-.85f, 1.46f}, {-1.2f, 1.425f}, {-1.6f, 1.37f}, {-1.95f, 1.32f}};
    s.cab0 = {{1.15f, .7f},   {.8f, .735f},   {.4f, .757f},   {-.4f, .76f},
              {-.85f, .745f}, {-1.25f, .71f}, {-1.65f, .65f}, {-1.95f, .61f}};
    s.nose0 = {{.08f, .15f}, {.15f, .1f}, {.22f, .045f}, {.3f, .012f}, {.4f, 0},    {.5f, .004f},
               {.6f, .025f}, {.7f, .06f}, {.78f, .105f}, {.87f, .19f}, {1.05f, .4f}};
    s.tail0 = {{.08f, .11f}, {.17f, .06f}, {.27f, .02f},  {.36f, .002f},   {.52f, 0},   {.6f, .012f}, {.64f, .03f},
               {.7f, .04f},  {.85f, .05f}, {.98f, .065f}, {1.015f, .085f}, {1.1f, .2f}, {1.45f, .8f}};
    s.noseA = .17f, s.noseB = .38f, s.tailA = .05f, s.tailB = .3f;
    s.screen = {{.95f, .985f}, {.2f, 1.415f}, .014f, .21f};
    s.back = {{-1.68f, 1.0f}, {-1.44f, 1.395f}, .02f, .13f};
    d.windows = {{1.3f, .8f, 0},      {1.3f, 1.7f, 0},       {-.95f, 1.7f, 0},
                 {-1.08f, 1.3f, .1f}, {-1.16f, 1.05f, .05f}, {-1.12f, .8f, 0}};
    d.posts = {{-.36f, -.44f, .08f}};
    d.doors = {{{.68f, .95f, 0},
                {.76f, .8f, .1f},
                {.74f, .5f, .2f},
                {.66f, .265f, .06f},
                {-.31f, .26f, .05f},
                {-.35f, .6f, .3f},
                {-.36f, 1.0f, 0}}};
    d.handles = {{-.21f, .845f}};
    d.head.outline = {{.38f, .7f, .05f},  {.4f, .79f, .06f}, {.58f, .87f, .1f},  {.82f, .885f, .06f},
                      {.88f, .82f, .06f}, {.74f, .7f, .1f},  {.52f, .655f, .08f}};
    d.head.eyes = {{.56f, .752f, .05f}, {.7f, .79f, .04f}};
    d.head.led = {};
    d.front = {{across({{.42f, .47f, .05f}, {.46f, .36f, .06f}, {.36f, .25f, .06f}}), DEEP, .03f, true}};
    d.frontWrap = {{{{.56f, .34f, .03f}, {.58f, .41f, .03f}, {.68f, .42f, .03f}, {.68f, .33f, .03f}}, CHROME, .012f}};
    d.tail = {{.6f, .72f, .05f},   {.58f, .86f, .05f}, {.61f, .99f, .05f},
              {.78f, .995f, .06f}, {.84f, .86f, .1f},  {.78f, .71f, .05f}};
    d.tailIn = {{.63f, .87f, .03f}, {.64f, .96f, .03f}, {.77f, .965f, .03f}, {.79f, .875f, .03f}};
    d.tailBlink = {{.63f, .8f, .02f}, {.63f, .85f, .02f}, {.8f, .855f, .02f}, {.79f, .8f, .02f}};
    d.tailBack = {{.64f, .74f, .02f}, {.64f, .785f, .02f}, {.785f, .785f, .02f}, {.76f, .74f, .02f}};
    d.rear = {{across({{.42f, .32f, .05f}, {.4f, .12f, 0}}), PLASTIC, .008f}};
    d.rearWrap = {};
    d.rearLines = {{{0, .64f, 0}, {.47f, .645f, .08f}, {.56f, .85f, .2f}, {.57f, 1.08f, 0}},
                   {{.5f, .655f, 0}, {.75f, .64f, 0}, {.93f, .58f, 0}}};
    d.plateF = {.565f, 0}, d.plateR = {.8f, 0};
    d.bonnet = .15f, d.bonnetSide = .14f;
    d.mirror = {.64f, 1.0f, .875f};
    d.spokes = 8, d.cover = true, d.rim = .66f, d.rimLook = {M_RIM, {158, 160, 163, 110}};
    d.fin = false;
    d.seats[0] = -.12f, d.seats[1] = -.82f, d.hip = .55f, d.dash = .28f;
    return d;
}

// A small car of the nineties: flat sheets, large windows, unpainted bumpers.
Design nineties() {
    Design d = compact();
    Shape& s = d.s;
    s.L = 3.72f, s.W = 1.62f, s.H = 1.405f, s.fa = 1.135f, s.ra = -1.305f, s.R = .28f, s.tyre = .165f, s.sill = .19f,
    s.arch = .045f;
    s.plan0 = {{2.05f, .745f}, {1.86f, .765f}, {1.6f, .788f},  {1.2f, .803f},   {.7f, .809f},   {0, .81f},
               {-.8f, .81f},   {-1.3f, .806f}, {-1.6f, .795f}, {-1.86f, .775f}, {-2.05f, .755f}};
    s.deck0 = {{2.05f, .68f}, {1.84f, .74f}, {1.6f, .785f},  {1.2f, .832f},  {.9f, .862f},  {.7f, .872f},
               {0, .885f},    {-.8f, .895f}, {-1.3f, .905f}, {-1.86f, .91f}, {-2.05f, .91f}};
    s.crown0 = {{2.05f, .01f}, {1.6f, .025f}, {1.f, .035f}, {-1.4f, .01f}, {-1.8f, 0}, {-2.05f, 0}};
    s.crease0 = {{2.05f, .7f}, {1.2f, .725f}, {-1.f, .745f}, {-2.05f, .75f}};
    s.sec0 = {{-.8f, .05f},  {-.5f, .02f}, {-.3f, .006f}, {-.1f, 0},  {0, 0},
              {.04f, .008f}, {.1f, .024f}, {.2f, .06f},   {.4f, .16f}};
    s.crisp = .02f, s.flare = .008f, s.edge = .04f, s.cornerF = .1f, s.cornerR = .07f, s.front = .035f;
    s.roof0 = {{.7f, 1.29f},   {.4f, 1.355f},  {.1f, 1.39f},    {-.2f, 1.403f},
               {-.6f, 1.405f}, {-1.f, 1.395f}, {-1.4f, 1.372f}, {-2.05f, 1.32f}};
    s.cab0 = {{1.1f, .735f}, {.8f, .752f}, {.4f, .765f}, {-.4f, .767f}, {-1.f, .757f}, {-1.5f, .735f}, {-2.05f, .7f}};
    s.tum0 = {{-1.2f, 0},   {-.04f, 0},   {0, .004f},   {.1f, .036f}, {.2f, .073f},
              {.3f, .115f}, {.4f, .162f}, {.5f, .215f}, {.7f, .33f}};
    s.nose0 = {{.1f, .1f},     {.2f, .06f},  {.27f, .02f}, {.33f, .002f}, {.45f, 0}, {.5f, .01f},
               {.525f, .035f}, {.6f, .045f}, {.7f, .062f}, {.78f, .1f},   {1.f, .3f}};
    s.tail0 = {{.1f, .09f},   {.2f, .05f},  {.28f, .012f}, {.34f, 0},   {.48f, 0},  {.53f, .012f},
               {.55f, .036f}, {.7f, .045f}, {.86f, .055f}, {.9f, .07f}, {1.f, .2f}, {1.4f, .7f}};
    s.noseA = .06f, s.noseB = .14f, s.tailA = .02f, s.tailB = .12f;
    s.screen = {{.88f, .905f}, {.23f, 1.35f}, .01f, .13f};
    s.back = {{-1.798f, .895f}, {-1.51f, 1.335f}, .012f, .07f};
    s.roofArc = .09f, s.roofEdge = .05f, s.pillar = .03f, s.brow = .12f;
    d.gap = .024f, d.frame = .04f;
    d.windows = {{1.4f, .7f, 0},        {1.4f, 1.6f, 0},     {-1.12f, 1.6f, 0},
                 {-1.22f, 1.25f, .05f}, {-1.3f, .93f, .03f}, {-1.27f, .7f, 0}};
    d.posts = {{-.2f, -.28f, .09f}, {-1.05f, -1.02f, .025f}};
    d.doors = {{{.66f, .9f, 0}, {.72f, .7f, .1f}, {.68f, .28f, .04f}, {-.18f, .28f, 0}},
               {{-.18f, .28f, 0}, {-.2f, .9f, 0}},
               {{-.18f, .28f, 0}, {-.86f, .28f, .05f}, {-1.f, .55f, .2f}, {-1.05f, .9f, 0}}};
    d.handles = {{-.06f, .79f}, {-.92f, .8f}};
    // bumpers of dark plastic, a strip along the doors
    d.sides = {{{{1.42f, .1f, 0}, {1.42f, .515f, 0}, {2.f, .515f, 0}, {2.f, .1f, 0}}, PLASTIC, 0},
               {{{-1.6f, .1f, 0}, {-1.6f, .54f, 0}, {-2.f, .54f, 0}, {-2.f, .1f, 0}}, PLASTIC, 0},
               {{{.66f, .5f, .02f}, {-.92f, .5f, .02f}, {-.92f, .555f, .02f}, {.66f, .555f, .02f}}, PLASTIC, -.006f}};
    d.head.outline = {{.38f, .565f, .015f}, {.38f, .69f, .015f}, {.74f, .7f, .02f}, {.75f, .575f, .02f}};
    d.head.eyes = {};
    d.head.led = {};
    d.front = {{across({{.9f, .52f, 0}, {.9f, .1f, 0}}), PLASTIC, 0},
               {across({{.36f, .68f, .01f}, {.36f, .575f, .01f}}), BLACK, .015f, true},
               {across({{.42f, .38f, .02f}, {.4f, .29f, .02f}}), DEEP, .02f, true}};
    d.frontWrap = {{{{.765f, .58f, .012f}, {.755f, .695f, .012f}, {.88f, .7f, .02f}, {.87f, .59f, .02f}},
                    Look{M_TRIM, {214, 118, 30, 235}},
                    0}};
    d.tail = {{.62f, .62f, .015f}, {.62f, .87f, .015f}, {.86f, .875f, .02f}, {.86f, .625f, .02f}};
    d.tailIn = {};
    d.tailBlink = {{.625f, .795f, .01f}, {.625f, .865f, .01f}, {.855f, .87f, .015f}, {.855f, .8f, .015f}};
    d.tailBack = {{.625f, .73f, .008f}, {.625f, .785f, .008f}, {.76f, .787f, .008f}, {.76f, .732f, .008f}};
    d.rear = {{across({{.9f, .54f, 0}, {.9f, .1f, 0}}), PLASTIC, 0}};
    d.rearWrap = {};
    d.rearLines = {{{0, .565f, 0}, {.58f, .57f, .03f}, {.6f, .75f, 0}, {.6f, .97f, 0}}};
    d.plateF = {.43f, 0}, d.plateR = {.72f, 0};
    d.bonnet = .11f, d.bonnetSide = .09f;
    d.mirror = {.62f, .945f, .86f};
    d.spokes = 7, d.cover = true, d.rim = .63f, d.rimLook = {M_RIM, {140, 142, 144, 90}};
    d.fin = false;
    d.seats[0] = -.1f, d.seats[1] = -.86f, d.hip = .49f, d.dash = .26f;
    return d;
}

Design saloon() {
    Design d = compact();
    Shape& s = d.s;
    s.L = 4.68f, s.W = 1.82f, s.H = 1.44f, s.fa = 1.51f, s.ra = -1.31f, s.R = .322f, s.tyre = .215f, s.sill = .17f;
    s.plan0 = {{2.5f, .79f}, {2.34f, .82f}, {2.1f, .865f},  {1.8f, .893f},  {1.5f, .905f},  {1.f, .909f},
               {0, .91f},    {-.8f, .91f},  {-1.4f, .905f}, {-1.8f, .885f}, {-2.2f, .845f}, {-2.5f, .8f}};
    s.deck0 = {{2.5f, .63f},   {2.31f, .7f}, {2.1f, .745f},    {1.7f, .805f}, {1.3f, .855f},
               {1.f, .89f},    {.7f, .905f}, {0, .925f},       {-.8f, .945f}, {-1.2f, .96f},
               {-1.6f, .985f}, {-2.f, 1.f},  {-2.25f, 1.005f}, {-2.5f, 1.f}};
    s.crown0 = {{2.5f, .015f}, {2.1f, .035f},  {1.6f, .055f}, {1.1f, .068f},
                {.6f, .065f},  {-1.5f, .035f}, {-2.5f, .03f}};
    s.crease0 = {{2.5f, .7f}, {1.8f, .74f}, {1.f, .77f}, {-.6f, .805f}, {-1.6f, .84f}, {-2.5f, .86f}};
    s.roof0 = {{.8f, 1.29f},   {.45f, 1.365f}, {.1f, 1.415f},  {-.25f, 1.437f}, {-.55f, 1.436f},
               {-.9f, 1.415f}, {-1.3f, 1.36f}, {-1.7f, 1.27f}, {-2.5f, 1.05f}};
    s.cab0 = {{1.4f, .795f}, {1.f, .83f},    {.6f, .853f},  {-.3f, .855f},
              {-.9f, .838f}, {-1.4f, .795f}, {-1.9f, .72f}, {-2.5f, .65f}};
    s.nose0 = {{.1f, .13f},   {.17f, .085f}, {.23f, .04f}, {.3f, .012f}, {.4f, 0},   {.5f, 0},
               {.58f, .012f}, {.65f, .034f}, {.71f, .07f}, {.79f, .14f}, {1.f, .36f}};
    s.tail0 = {{.1f, .12f},   {.18f, .07f},  {.28f, .022f}, {.38f, .002f}, {.54f, 0},    {.62f, .012f}, {.66f, .03f},
               {.72f, .036f}, {.86f, .032f}, {.96f, .02f},  {1.02f, .03f}, {1.1f, .09f}, {1.4f, .4f}};
    s.tailA = .05f, s.tailB = .25f;
    s.screen = {{1.17f, .945f}, {.23f, 1.39f}, .014f, .2f};
    s.back = {{-1.78f, 1.015f}, {-1.f, 1.4f}, .018f, .17f};
    s.lip = .12f, s.rear = .03f;
    d.windows = {{1.7f, .8f, 0},        {1.7f, 1.7f, 0},      {-1.f, 1.7f, 0},
                 {-1.28f, 1.24f, .08f}, {-1.42f, 1.0f, .03f}, {-1.38f, .8f, 0}};
    d.posts = {{-.14f, -.23f, .085f}, {-1.05f, -.93f, .03f}};
    d.chrome = true;
    d.doors = {{{.83f, .92f, 0}, {.95f, .8f, .1f}, {.93f, .5f, .2f}, {.85f, .262f, .05f}, {-.08f, .257f, 0}},
               {{-.08f, .257f, 0}, {-.11f, .6f, .3f}, {-.14f, .97f, 0}},
               {{-.08f, .257f, 0}, {-.83f, .257f, .08f}, {-.95f, .5f, .25f}, {-1.12f, .73f, .2f}, {-1.1f, 1.0f, 0}}};
    d.handles = {{.02f, .805f}, {-.93f, .84f}};
    d.backView = TOP, d.back = {.05f, .95f}, d.backSide = .075f;
    d.head.outline = {{.42f, .635f, .015f}, {.42f, .7f, .015f},  {.75f, .74f, .1f},
                      {1.05f, .775f, .03f}, {1.0f, .705f, .05f}, {.8f, .635f, .06f}};
    d.head.eyes = {{.55f, .668f, .031f}, {.72f, .68f, .031f}};
    d.head.led = {{{.45f, .645f}, {.62f, .643f}, {.66f, .69f}}, {{.67f, .645f}, {.8f, .65f}, {.93f, .71f}}};
    d.front = {{across({{.39f, .7f, .02f}, {.4f, .6f, .05f}, {.33f, .52f, .04f}}), CHROME, -.004f},
               {across({{.375f, .69f, .015f}, {.385f, .6f, .045f}, {.32f, .533f, .035f}}), DEEP, .025f, true},
               {across({{.4f, .34f, .03f}, {.36f, .23f, .03f}}), DEEP, .03f, true}};
    d.frontWrap = {{{{.5f, .33f, .02f}, {.84f, .4f, .03f}, {.84f, .27f, .03f}, {.5f, .235f, .02f}}, DEEP, .025f, true}};
    d.tail = {{.43f, .79f, .015f}, {.43f, .9f, .015f}, {.72f, .925f, .04f},
              {1.06f, .93f, .03f}, {1.0f, .82f, .05f}, {.84f, .765f, .05f}};
    d.tailIn = {{.47f, .81f, .01f}, {.47f, .84f, .01f}, {.95f, .86f, .02f}, {.92f, .825f, .02f}, {.82f, .79f, .02f}};
    d.tailBlink = {{.68f, .875f, .01f}, {.68f, .9f, .01f}, {.96f, .91f, .01f}, {.95f, .885f, .01f}};
    d.tailBack = {{.47f, .86f, .008f}, {.47f, .885f, .008f}, {.64f, .895f, .008f}, {.64f, .87f, .008f}};
    d.rear = {{across({{.62f, .36f, .03f}, {.55f, .14f, 0}}), PLASTIC, .008f}};
    d.rearWrap = {{{{.66f, .45f, .01f}, {.66f, .472f, .01f}, {.84f, .478f, .01f}, {.84f, .456f, .01f}}, RED, -.002f}};
    d.rearLines = {{{0, .645f, 0}, {.5f, .65f, .05f}, {.58f, .78f, .08f}, {.6f, 1.0f, 0}},
                   {{.55f, .7f, 0}, {.9f, .7f, 0}, {1.1f, .63f, 0}}};
    d.lines = {{{-1.62f, 1.05f, 0}, {-2.2f, 1.04f, 0}}};
    d.plateF = {.44f, 0}, d.plateR = {.78f, 0};
    d.wiper = true;
    d.mirror = {.8f, .96f, .965f};
    d.spokes = 30;
    d.rim = .69f;
    d.seats[0] = .06f, d.seats[1] = -.8f, d.hip = .48f, d.dash = .36f;
    return d;
}

Design estate() {
    Design d = compact();
    Shape& s = d.s;
    s.L = 4.62f, s.W = 1.8f, s.H = 1.47f, s.fa = 1.43f, s.ra = -1.25f;
    s.plan0 = {{2.5f, .775f}, {2.31f, .805f}, {2.05f, .85f},  {1.75f, .882f},  {1.43f, .895f}, {1.f, .899f},
               {0, .9f},      {-.8f, .9f},    {-1.3f, .897f}, {-1.75f, .882f}, {-2.2f, .845f}, {-2.5f, .8f}};
    s.deck0 = {{2.5f, .6f},  {2.29f, .69f}, {2.1f, .745f}, {1.75f, .815f}, {1.35f, .87f}, {1.05f, .903f},
               {.7f, .918f}, {0, .938f},    {-.8f, .955f}, {-1.4f, .972f}, {-2.f, .985f}, {-2.5f, .99f}};
    s.crown0 = {{2.5f, .015f}, {2.15f, .035f}, {1.75f, .055f}, {1.25f, .07f},
                {.7f, .07f},   {-1.8f, .02f},  {-2.2f, 0},     {-2.5f, 0}};
    s.crease0 = {{2.5f, .69f}, {1.75f, .735f}, {.95f, .765f}, {-.6f, .805f}, {-1.6f, .835f}, {-2.5f, .85f}};
    s.roof0 = {{.85f, 1.33f},  {.55f, 1.395f}, {.25f, 1.435f}, {-.1f, 1.458f}, {-.5f, 1.465f},
               {-1.f, 1.457f}, {-1.6f, 1.43f}, {-2.1f, 1.39f}, {-2.5f, 1.35f}};
    s.cab0 = {{1.45f, .79f}, {1.05f, .825f}, {.65f, .846f},  {-.4f, .85f},
              {-1.f, .842f}, {-1.6f, .815f}, {-2.1f, .765f}, {-2.5f, .72f}};
    s.screen = {{1.17f, .965f}, {.31f, 1.41f}, .013f, .2f};
    s.back = {{-2.228f, .965f}, {-1.93f, 1.4f}, .02f, .1f};
    d.windows = {{1.6f, .8f, 0},      {1.6f, 1.7f, 0},       {-1.68f, 1.7f, 0},
                 {-1.8f, 1.3f, .08f}, {-1.97f, 1.01f, .03f}, {-1.93f, .8f, 0}};
    d.posts = {{-.12f, -.2f, .085f}, {-1.1f, -1.05f, .1f}};
    d.doors = {{{.86f, .93f, 0}, {.98f, .8f, .1f}, {.96f, .5f, .2f}, {.88f, .27f, .05f}, {-.06f, .265f, 0}},
               {{-.06f, .265f, 0}, {-.09f, .6f, .3f}, {-.12f, .98f, 0}},
               {{-.06f, .265f, 0}, {-.78f, .265f, .08f}, {-.9f, .5f, .25f}, {-1.07f, .73f, .2f}, {-1.1f, 1.0f, 0}}};
    d.handles = {{.04f, .8f}, {-.92f, .83f}};
    d.head.outline = {{.4f, .64f, .02f},   {.43f, .7f, .03f},   {.68f, .76f, .1f}, {1.0f, .81f, .04f},
                      {1.02f, .74f, .06f}, {.86f, .655f, .06f}, {.6f, .625f, .1f}};
    d.head.eyes = {{.56f, .68f, .036f}, {.73f, .7f, .036f}};
    d.head.led = {{{.45f, .642f}, {.62f, .64f}, {.85f, .67f}, {.97f, .74f}}};
    d.front = {{across({{.38f, .7f, .02f}, {.36f, .62f, .03f}}), DEEP, .02f, true},
               {across({{.38f, .665f, 0}, {.38f, .655f, 0}}), CHROME, -.003f},
               {across({{.52f, .39f, .04f}, {.46f, .25f, .04f}}), DEEP, .03f, true}};
    d.tail = {{.6f, .728f, .03f},   {.58f, .831f, .03f}, {.62f, .939f, .04f}, {.84f, .952f, .04f},
              {1.04f, .917f, .04f}, {1.0f, .797f, .06f}, {.9f, .728f, .04f}};
    d.tailIn = {{.64f, .754f, .02f}, {.63f, .823f, .02f}, {.95f, .84f, .03f}, {.88f, .754f, .03f}};
    d.tailBlink = {{.64f, .887f, .012f}, {.65f, .921f, .012f}, {.94f, .921f, .012f}, {.94f, .887f, .012f}};
    d.tailBack = {{.64f, .844f, .012f}, {.64f, .87f, .012f}, {.82f, .87f, .012f}, {.82f, .846f, .012f}};
    d.mirror = {.83f, .975f, .955f};
    d.rails = true;
    d.spokes = 10;
    d.seats[0] = .06f, d.seats[1] = -.78f;
    d.darkFrom = -1.2f;
    return d;
}

Design crossover() {
    Design d = compact();
    Shape& s = d.s;
    s.L = 4.38f, s.W = 1.835f, s.H = 1.6f, s.fa = 1.32f, s.ra = -1.33f, s.R = .345f, s.tyre = .22f, s.sill = .24f,
    s.arch = .055f;
    s.plan0 = {{2.4f, .81f}, {2.19f, .838f}, {1.9f, .882f},   {1.6f, .907f},  {1.3f, .9165f}, {.8f, .9175f},
               {0, .9175f},  {-.8f, .9175f}, {-1.35f, .915f}, {-1.7f, .897f}, {-2.05f, .86f}, {-2.4f, .81f}};
    s.deck0 = {{2.4f, .8f},   {2.17f, .885f}, {2.f, .925f},   {1.65f, .98f},   {1.25f, 1.02f}, {.95f, 1.042f},
               {.6f, 1.053f}, {0, 1.07f},     {-.8f, 1.093f}, {-1.4f, 1.115f}, {-2.f, 1.13f},  {-2.4f, 1.13f}};
    s.crown0 = {{2.4f, .02f}, {2.f, .04f},   {1.6f, .055f}, {1.1f, .07f},
                {.6f, .07f},  {-1.6f, .02f}, {-2.05f, 0},   {-2.4f, 0}};
    s.crease0 = {{2.4f, .87f}, {1.6f, .885f}, {.8f, .9f}, {-.6f, .94f}, {-1.6f, .985f}, {-2.4f, 1.f}};
    s.sec0 = {{-.95f, .04f}, {-.62f, .008f}, {-.52f, 0},   {-.42f, .008f}, {-.25f, .021f}, {-.1f, .015f},
              {0, 0},        {.05f, .014f},  {.1f, .032f}, {.2f, .078f},   {.4f, .2f}};
    s.foot0 = {{.1f, .07f}, {.24f, .04f}, {.32f, .012f}, {.39f, 0}, {.6f, 0}, {3.5f, 0}};
    s.roof0 = {{.75f, 1.45f},  {.45f, 1.52f},   {.15f, 1.565f}, {-.15f, 1.59f}, {-.5f, 1.597f},
               {-1.f, 1.583f}, {-1.5f, 1.548f}, {-1.95f, 1.5f}, {-2.4f, 1.44f}};
    s.cab0 = {{1.3f, .8f},   {.95f, .833f},  {.55f, .855f}, {-.4f, .858f},
              {-1.f, .846f}, {-1.5f, .815f}, {-2.f, .755f}, {-2.4f, .71f}};
    s.nose0 = {{.15f, .16f}, {.24f, .1f},  {.31f, .045f}, {.38f, .014f}, {.48f, 0},  {.62f, 0},
               {.72f, .01f}, {.8f, .024f}, {.87f, .05f},  {.94f, .1f},   {1.1f, .3f}};
    s.tail0 = {{.15f, .14f}, {.24f, .08f},  {.34f, .025f},  {.44f, .003f}, {.6f, 0},     {.7f, .012f}, {.74f, .035f},
               {.78f, .05f}, {.94f, .062f}, {1.08f, .082f}, {1.115f, .1f}, {1.18f, .2f}, {1.5f, .8f}};
    s.screen = {{1.07f, 1.105f}, {.27f, 1.545f}, .013f, .2f};
    s.back = {{-2.106f, 1.1f}, {-1.77f, 1.52f}, .02f, .1f};
    s.flare = .016f;
    d.windows = {{1.5f, .9f, 0},      {1.5f, 1.8f, 0},       {-1.3f, 1.8f, 0},
                 {-1.5f, 1.44f, .1f}, {-1.66f, 1.16f, .03f}, {-1.62f, .9f, 0}};
    d.posts = {{-.17f, -.25f, .085f}, {-1.17f, -1.09f, .03f}};
    d.doors = {{{.77f, 1.06f, 0}, {.88f, .92f, .1f}, {.86f, .6f, .2f}, {.79f, .345f, .05f}, {-.11f, .34f, 0}},
               {{-.11f, .34f, 0}, {-.14f, .7f, .3f}, {-.17f, 1.12f, 0}},
               {{-.11f, .34f, 0}, {-.83f, .34f, .08f}, {-.95f, .58f, .25f}, {-1.13f, .84f, .2f}, {-1.17f, 1.15f, 0}}};
    d.handles = {{-.01f, .925f}, {-.98f, .965f}};
    d.cladding = true;
    d.head.outline = {{.46f, .82f, .015f},  {.48f, .875f, .02f}, {.72f, .91f, .1f},
                      {1.04f, .935f, .03f}, {1.0f, .875f, .05f}, {.82f, .82f, .06f}};
    d.head.eyes = {{.6f, .852f, .026f}, {.74f, .862f, .026f}};
    d.head.led = {{{.48f, .828f}, {.82f, .832f}, {.97f, .885f}}};
    d.front = {{across({{.45f, .87f, .02f}, {.42f, .68f, .06f}}), BLACK, .02f, true},
               {across({{.5f, .53f, .03f}, {.44f, .43f, .03f}}), DEEP, .03f, true},
               {across({{.34f, .345f, .02f}, {.3f, .285f, .02f}}), CHROME, -.003f}};
    d.frontWrap = {
        {{{-.02f, .1f, 0}, {-.02f, .4f, 0}, {.66f, .4f, .05f}, {.78f, .34f, .05f}, {1.4f, .34f, 0}, {1.4f, .1f, 0}},
         PLASTIC,
         0},
        {{{.62f, .57f, .03f}, {.84f, .6f, .03f}, {.82f, .46f, .03f}, {.62f, .45f, .02f}}, DEEP, .022f, true}};
    d.tail = {{.52f, .899f, .015f},  {.52f, .994f, .02f}, {.8f, 1.017f, .05f},
              {1.06f, 1.027f, .03f}, {1.0f, .927f, .05f}, {.84f, .87f, .04f}};
    d.tailIn = {
        {.55f, .917f, .012f}, {.55f, .951f, .012f}, {.95f, .965f, .02f}, {.92f, .932f, .02f}, {.82f, .894f, .02f}};
    d.tailBlink = {{.74f, .974f, .01f}, {.74f, .998f, .01f}, {.95f, 1.008f, .01f}, {.95f, .984f, .01f}};
    d.tailBack = {{.56f, .965f, .008f}, {.56f, .984f, .008f}, {.7f, .994f, .008f}, {.7f, .972f, .008f}};
    d.rear = {};
    d.rearWrap = {
        {{{-.02f, .1f, 0}, {-.02f, .47f, 0}, {.68f, .47f, .05f}, {.8f, .34f, .05f}, {1.4f, .34f, 0}, {1.4f, .1f, 0}},
         PLASTIC,
         0},
        {{{.64f, .6f, .01f}, {.64f, .624f, .01f}, {.8f, .63f, .01f}, {.8f, .606f, .01f}}, RED, -.002f}};
    d.rearLines = {{{0, .74f, 0}, {.55f, .745f, .05f}, {.68f, .92f, .1f}, {.7f, 1.2f, 0}},
                   {{.66f, .88f, 0}, {.9f, .82f, 0}, {1.12f, .74f, 0}}};
    d.plateF = {.62f, 0}, d.plateR = {.88f, 0};
    d.mirror = {.72f, 1.11f, .98f};
    d.rails = true;
    d.spokes = 25;
    d.rim = .67f;
    d.seats[0] = -.06f, d.seats[1] = -.88f, d.hip = .66f, d.dash = .33f;
    d.darkFrom = -.25f;
    return d;
}

// Half car, half van: tall, short in front, the back upright.
Design family() {
    Design d = compact();
    Shape& s = d.s;
    s.L = 4.4f, s.W = 1.82f, s.H = 1.81f, s.fa = 1.3f, s.ra = -1.43f, s.R = .317f, s.tyre = .195f, s.sill = .19f;
    s.plan0 = {{2.4f, .79f}, {2.2f, .825f}, {1.95f, .868f}, {1.65f, .897f}, {1.3f, .908f}, {.8f, .91f},
               {0, .91f},    {-1.4f, .91f}, {-1.8f, .904f}, {-2.1f, .89f},  {-2.4f, .87f}};
    s.deck0 = {{2.4f, .72f},   {2.18f, .83f}, {2.f, .885f}, {1.7f, .95f},    {1.4f, .995f},
               {1.15f, 1.02f}, {.7f, 1.03f},  {0, 1.037f},  {-1.4f, 1.045f}, {-2.4f, 1.05f}};
    s.crown0 = {{2.4f, .02f}, {2.f, .045f}, {1.6f, .06f}, {1.2f, .07f}, {-1.6f, .02f}, {-2.05f, 0}, {-2.4f, 0}};
    s.crease0 = {{2.4f, .78f}, {1.6f, .82f}, {.8f, .84f}, {-1.4f, .855f}, {-2.4f, .86f}};
    s.roof0 = {{1.1f, 1.6f},   {.8f, 1.69f},    {.45f, 1.755f},  {.1f, 1.79f},
               {-.4f, 1.805f}, {-1.2f, 1.805f}, {-1.9f, 1.785f}, {-2.4f, 1.76f}};
    s.cab0 = {{1.6f, .8f}, {1.25f, .84f}, {.9f, .865f}, {.3f, .872f}, {-1.4f, .872f}, {-2.f, .858f}, {-2.4f, .84f}};
    s.tum0 = {{-1.2f, 0},   {-.04f, 0},  {0, .003f},  {.15f, .02f}, {.3f, .05f},
              {.45f, .09f}, {.6f, .14f}, {.75f, .2f}, {.95f, .3f}};
    s.nose0 = {{.1f, .13f},   {.18f, .08f},  {.25f, .035f}, {.33f, .008f}, {.42f, 0},   {.55f, .002f},
               {.65f, .018f}, {.75f, .045f}, {.84f, .09f},  {.92f, .16f},  {1.1f, .36f}};
    s.tail0 = {{.1f, .1f},    {.2f, .05f},  {.3f, .012f},   {.38f, 0},     {.54f, 0},    {.6f, .012f}, {.63f, .035f},
               {.68f, .043f}, {.9f, .045f}, {1.03f, .052f}, {1.06f, .07f}, {1.13f, .2f}, {1.8f, .9f}};
    s.tailA = .02f, s.tailB = .1f, s.cornerR = .06f, s.noseA = .13f, s.noseB = .28f;
    s.screen = {{1.36f, 1.075f}, {.63f, 1.69f}, .014f, .18f};
    s.back = {{-2.155f, 1.05f}, {-2.06f, 1.75f}, .012f, .05f};
    s.roofEdge = .08f, s.lip = .04f;
    d.windows = {{1.9f, .9f, 0}, {1.9f, 2.f, 0}, {-1.86f, 2.f, 0}, {-1.93f, 1.07f, .05f}, {-1.93f, .9f, 0}};
    d.posts = {{.84f, .5f, .05f}, {-.12f, -.17f, .1f}, {-1.12f, -1.12f, .12f}};
    d.doors = {{{.86f, 1.05f, 0}, {.98f, .9f, .1f}, {.96f, .5f, .2f}, {.86f, .28f, .05f}, {-.08f, .275f, 0}},
               {{-.08f, .275f, 0}, {-.1f, .6f, .3f}, {-.12f, 1.09f, 0}},
               {{-.08f, .275f, 0}, {-.86f, .275f, .05f}, {-1.02f, .55f, .2f}, {-1.13f, .8f, .2f}, {-1.13f, 1.1f, 0}},
               {{-1.14f, .93f, 0}, {-2.0f, .93f, 0}}};
    d.handles = {{.02f, .93f}, {-.22f, .93f}};
    d.sides = {{{{.86f, .44f, .02f}, {-.94f, .44f, .02f}, {-.96f, .52f, .02f}, {.9f, .52f, .02f}}, PLASTIC, -.006f}};
    d.head.outline = {{.44f, .74f, .03f}, {.45f, .83f, .04f},  {.6f, .93f, .1f},  {.96f, .995f, .05f},
                      {.94f, .88f, .08f}, {.78f, .745f, .08f}, {.58f, .71f, .06f}};
    d.head.eyes = {{.58f, .79f, .045f}, {.73f, .835f, .042f}};
    d.head.led = {};
    d.front = {{across({{.42f, .8f, .02f}, {.4f, .72f, .03f}}), BLACK, .015f, true},
               {across({{.6f, .42f, .04f}, {.52f, .235f, .04f}}), DEEP, .03f, true}};
    d.frontWrap = {{{{.66f, .4f, .03f}, {.67f, .46f, .03f}, {.77f, .47f, .03f}, {.77f, .39f, .03f}}, CHROME, .012f}};
    d.tail = {{.74f, .78f, .02f}, {.735f, 1.2f, .03f}, {.82f, 1.22f, .03f},
              {.9f, 1.18f, .03f}, {.92f, .8f, .03f},   {.84f, .77f, .02f}};
    d.tailIn = {{.755f, .98f, .01f}, {.752f, 1.17f, .015f}, {.88f, 1.16f, .015f}, {.89f, .99f, .01f}};
    d.tailBlink = {{.76f, .89f, .008f}, {.758f, .96f, .008f}, {.893f, .965f, .008f}, {.897f, .895f, .008f}};
    d.tailBack = {{.765f, .805f, .008f}, {.762f, .87f, .008f}, {.897f, .875f, .008f}, {.9f, .815f, .008f}};
    d.rear = {{across({{.9f, .55f, 0}, {.9f, .1f, 0}}), PLASTIC, 0}};
    d.rearWrap = {};
    d.rearLines = {{{0, .645f, 0}, {.68f, .65f, .04f}, {.72f, .8f, 0}, {.72f, 1.76f, 0}}};
    d.plateF = {.6f, 0}, d.plateR = {.84f, 0};
    d.mirror = {1.02f, 1.13f, .985f};
    d.backView = REAR;
    d.back = {.04f, .92f}, d.backSide = .09f;
    d.spokes = 7, d.cover = true, d.rim = .66f, d.rimLook = {M_RIM, {150, 152, 155, 100}};
    d.seats[0] = .16f, d.seats[1] = -.72f, d.hip = .66f, d.dash = .42f;
    d.darkFrom = -1.12f;
    return d;
}

// A large van, windows only in front.
Design van() {
    Design d = family();
    Shape& s = d.s;
    s.L = 5.45f, s.W = 2.04f, s.H = 2.45f, s.fa = 1.72f, s.ra = -1.72f, s.R = .345f, s.tyre = .215f, s.sill = .24f,
    s.arch = .06f;
    s.plan0 = {{3.f, .88f}, {2.7f, .925f},  {2.4f, .975f},   {2.1f, 1.003f},   {1.7f, 1.017f}, {1.2f, 1.02f},
               {0, 1.02f},  {-1.9f, 1.02f}, {-2.4f, 1.015f}, {-2.72f, 1.005f}, {-3.f, .995f}};
    s.deck0 = {{3.f, .86f},   {2.7f, .98f},  {2.5f, 1.04f}, {2.2f, 1.11f}, {1.95f, 1.155f},
               {1.7f, 1.18f}, {1.2f, 1.19f}, {0, 1.2f},     {-3.f, 1.2f}};
    s.crown0 = {{3.f, .03f}, {2.5f, .055f}, {2.f, .075f}, {1.6f, .08f}, {-3.f, .03f}};
    s.crease0 = {{3.f, .9f}, {2.f, .95f}, {1.f, .97f}, {-3.f, .97f}};
    s.sec0 = {{-1.2f, .05f}, {-.6f, .012f}, {-.5f, .004f}, {-.3f, .014f}, {-.1f, .01f},
              {0, 0},        {.05f, .004f}, {.2f, .014f},  {.4f, .03f}};
    s.foot0 = {{.1f, .08f}, {.24f, .045f}, {.32f, .015f}, {.4f, 0}, {.8f, 0}, {3.5f, 0}};
    s.roof0 = {{1.75f, 1.98f}, {1.4f, 2.17f},   {1.05f, 2.3f},  {.7f, 2.38f}, {.3f, 2.425f},
               {-.4f, 2.445f}, {-1.8f, 2.445f}, {-2.5f, 2.43f}, {-3.f, 2.41f}};
    s.cab0 = {{2.3f, .86f},  {1.9f, .93f},    {1.5f, .975f},  {1.1f, .995f},
              {.6f, 1.003f}, {-2.2f, 1.003f}, {-2.7f, .995f}, {-3.f, .985f}};
    s.tum0 = {{-1.2f, 0},  {-.04f, 0},   {0, .002f},    {.2f, .014f}, {.5f, .045f},
              {.8f, .09f}, {1.1f, .15f}, {1.25f, .19f}, {1.5f, .27f}};
    s.nose0 = {{.12f, .14f}, {.24f, .08f}, {.34f, .03f}, {.44f, .004f}, {.6f, 0},   {.7f, .016f},
               {.8f, .04f},  {.9f, .075f}, {1.f, .125f}, {1.1f, .2f},   {1.3f, .4f}};
    s.tail0 = {{.12f, .08f}, {.24f, .03f}, {.34f, .004f}, {.44f, 0},   {.52f, .004f},
               {.56f, .05f}, {.7f, .056f}, {1.5f, .06f},  {2.5f, .09f}};
    s.noseA = .11f, s.noseB = .2f, s.tailA = .01f, s.tailB = .03f, s.cornerF = .18f, s.cornerR = .04f;
    s.screen = {{2.02f, 1.2f}, {1.22f, 2.13f}, .016f, .17f};
    s.back = {{-2.665f, 1.2f}, {-2.635f, 2.35f}, .004f, .015f};
    s.roofArc = .06f, s.roofEdge = .09f, s.pillar = .06f, s.lip = .04f, s.brow = .3f;
    d.gap = -.03f, d.frame = .07f;
    d.windows = {{2.4f, 1.f, 0},     {2.4f, 1.95f, 0},   {1.45f, 1.95f, 0}, {.63f, 1.95f, .06f},
                 {.58f, 1.1f, .06f}, {1.2f, 1.09f, .1f}, {1.5f, 1.0f, .03f}};
    d.posts = {{1.42f, 1.02f, .045f}};
    d.doors = {{{1.42f, 1.17f, 0},
                {1.53f, 1.05f, .1f},
                {1.5f, .6f, .2f},
                {1.32f, .34f, .05f},
                {.52f, .335f, .04f},
                {.47f, 1.1f, .2f},
                {.56f, 2.05f, .1f},
                {.9f, 2.07f, 0}},
               {{.42f, .335f, .02f}, {.4f, 2.1f, .02f}, {-.85f, 2.1f, .02f}, {-.87f, .335f, .02f}, {.42f, .335f, .0f}},
               {{-.88f, 1.32f, 0}, {-2.45f, 1.32f, 0}}};
    d.handles = {{.62f, 1.08f}, {.3f, 1.08f}};
    d.sides = {
        {{{1.33f, .52f, .02f}, {-1.28f, .52f, .02f}, {-1.28f, .62f, .02f}, {1.33f, .62f, .02f}}, PLASTIC, -.008f},
        {{{-2.13f, .52f, .02f}, {-2.6f, .52f, .02f}, {-2.6f, .62f, .02f}, {-2.13f, .62f, .02f}}, PLASTIC, -.008f}};
    d.head.outline = {{.56f, .8f, .03f},  {.56f, .95f, .05f}, {.72f, 1.06f, .1f}, {1.0f, 1.14f, .05f},
                      {1.0f, 1.0f, .08f}, {.86f, .82f, .1f},  {.7f, .77f, .06f}};
    d.head.eyes = {{.69f, .87f, .05f}, {.85f, .96f, .05f}};
    d.front = {{across({{1.f, .66f, 0}, {1.f, .1f, 0}}), PLASTIC, 0},
               {across({{.52f, .93f, .03f}, {.5f, .72f, .05f}}), BLACK, .02f, true},
               {across({{.55f, .44f, .04f}, {.5f, .3f, .04f}}), DEEP, .03f, true}};
    d.sides.push_back({{{2.05f, .1f, 0}, {2.05f, .64f, 0}, {2.9f, .66f, 0}, {2.9f, .1f, 0}}, PLASTIC, 0});
    d.frontWrap = {{{{.66f, .4f, .03f}, {.67f, .47f, .03f}, {.79f, .48f, .03f}, {.79f, .4f, .03f}}, CHROME, .012f}};
    d.tail = {{.95f, .92f, .02f}, {.95f, 1.42f, .02f}, {1.045f, 1.42f, .02f}, {1.05f, .92f, .02f}};
    d.tailIn = {{.96f, 1.2f, .01f}, {.96f, 1.4f, .01f}, {1.035f, 1.4f, .01f}, {1.036f, 1.2f, .01f}};
    d.tailBlink = {{.96f, 1.08f, .008f}, {.96f, 1.18f, .008f}, {1.036f, 1.18f, .008f}, {1.037f, 1.08f, .008f}};
    d.tailBack = {{.96f, .96f, .008f}, {.96f, 1.06f, .008f}, {1.037f, 1.06f, .008f}, {1.038f, .96f, .008f}};
    d.rear = {{across({{1.f, .53f, 0}, {1.f, .1f, 0}}), PLASTIC, 0}};
    d.rearLines = {{{0, .6f, 0}, {.9f, .605f, .03f}, {.905f, 2.32f, .03f}, {0, 2.36f, 0}},
                   {{.001f, .6f, 0}, {.001f, 2.36f, 0}}};
    d.plateF = {.52f, 0}, d.plateR = {.78f, 0};
    d.mirror = {1.42f, 1.36f, 1.15f};
    d.noBack = true;
    d.screen = {.03f, .93f}, d.screenSide = .07f;
    d.spokes = 8, d.cover = true, d.rim = .62f, d.rimLook = {M_RIM, {128, 130, 132, 90}};
    d.bonnet = .19f, d.bonnetSide = .2f;
    d.fin = false;
    d.seats[0] = .92f, d.seats[1] = -9, d.hip = .95f, d.dash = .5f;
    d.darkFrom = -9;
    d.more = [](Builder& b, Mesh& m) {  // the wall behind the seats
        if (b.lod == 0)
            sheet(m, {.5f, .4f, .93f}, {.5f, 2.3f, .7f}, {.5f, 2.3f, -.7f}, {.5f, .4f, -.93f},
                  Look{M_TRIM, {70, 71, 74, 40}});
    };
    return d;
}

Design pickup() {
    Design d = crossover();
    Shape& s = d.s;
    s.L = 5.3f, s.W = 1.85f, s.H = 1.79f, s.fa = 1.74f, s.ra = -1.35f, s.R = .38f, s.tyre = .25f, s.sill = .36f,
    s.arch = .07f;
    s.plan0 = {{2.9f, .81f}, {2.65f, .845f}, {2.35f, .888f}, {2.05f, .912f}, {1.7f, .923f}, {1.2f, .925f},
               {0, .925f},   {-1.4f, .925f}, {-2.f, .92f},   {-2.4f, .91f},  {-2.65f, .9f}, {-2.9f, .89f}};
    s.deck0 = {{2.9f, .94f},   {2.63f, 1.03f}, {2.45f, 1.06f}, {2.1f, 1.1f},  {1.7f, 1.135f},
               {1.35f, 1.16f}, {1.f, 1.17f},   {0, 1.18f},     {-.8f, 1.19f}, {-2.9f, 1.2f}};
    s.crown0 = {{2.9f, .02f}, {2.4f, .04f}, {1.9f, .055f}, {1.4f, .065f},
                {.8f, .06f},  {-.7f, .01f}, {-.9f, 0},     {-2.9f, 0}};
    s.crease0 = {{2.9f, .98f}, {2.f, 1.f}, {1.f, 1.02f}, {-2.9f, 1.05f}};
    s.sec0 = {{-1.f, .04f}, {-.62f, .008f}, {-.52f, 0},    {-.42f, .006f}, {-.25f, .014f}, {-.1f, .01f},
              {0, 0},       {.05f, .008f},  {.12f, .024f}, {.25f, .07f},   {.4f, .15f}};
    s.foot0 = {{.2f, .07f}, {.36f, .035f}, {.44f, .01f}, {.52f, 0}, {.8f, 0}, {3.5f, 0}};
    s.roof0 = {{1.15f, 1.6f},  {.85f, 1.685f}, {.5f, 1.745f},  {.15f, 1.778f}, {-.2f, 1.785f},
               {-.55f, 1.77f}, {-.85f, 1.74f}, {-1.3f, 1.68f}, {-2.9f, 1.4f}};
    s.cab0 = {{1.6f, .8f}, {1.25f, .835f}, {.8f, .86f}, {0, .865f}, {-.5f, .855f}, {-.9f, .835f}, {-2.9f, .7f}};
    s.nose0 = {{.25f, .16f},  {.36f, .1f},   {.44f, .045f},  {.52f, .01f}, {.62f, 0},   {.75f, .0f},
               {.86f, .008f}, {.95f, .025f}, {1.02f, .055f}, {1.1f, .11f}, {1.25f, .3f}};
    s.tail0 = {{.25f, .3f}, {.36f, .24f}, {.44f, .12f}, {.5f, .1f},
               {.62f, .1f}, {1.f, .1f},   {1.2f, .11f}, {1.4f, .14f}};
    s.noseA = .09f, s.noseB = .22f, s.tailA = 0, s.tailB = .02f, s.cornerR = .03f, s.rear = .02f, s.seam = .008f;
    s.screen = {{1.38f, 1.215f}, {.62f, 1.72f}, .012f, .17f};
    s.back = {{-.86f, 1.18f}, {-.74f, 1.735f}, .008f, .05f};
    d.windows = {{1.9f, 1.f, 0}, {1.9f, 1.9f, 0}, {-.55f, 1.9f, 0}, {-.7f, 1.22f, .05f}, {-.7f, 1.f, 0}};
    d.posts = {{.18f, .12f, .09f}};
    d.doors = {{{1.12f, 1.18f, 0}, {1.22f, 1.05f, .1f}, {1.2f, .7f, .2f}, {1.13f, .45f, .05f}, {.22f, .445f, 0}},
               {{.22f, .445f, 0}, {.2f, .8f, .3f}, {.18f, 1.24f, 0}},
               {{.22f, .445f, 0}, {-.62f, .445f, .06f}, {-.72f, .7f, .2f}, {-.74f, 1.24f, 0}},
               {{-.93f, .47f, 0}, {-.93f, 1.3f, 0}}};
    d.handles = {{.34f, 1.05f}, {-.56f, 1.06f}};
    d.head.outline = {{.5f, .86f, .02f},   {.5f, .97f, .02f},  {.74f, 1.02f, .08f},
                      {1.0f, 1.05f, .03f}, {.98f, .93f, .05f}, {.84f, .86f, .05f}};
    d.head.eyes = {{.62f, .915f, .034f}, {.77f, .935f, .034f}};
    d.head.led = {{{.53f, .872f}, {.83f, .876f}, {.94f, .93f}}};
    d.front = {{across({{.475f, .97f, .02f}, {.45f, .73f, .05f}}), BLACK, .02f, true},
               {across({{.465f, .865f, .0f}, {.465f, .84f, .0f}}), CHROME, -.004f},
               {across({{.5f, .66f, .03f}, {.44f, .56f, .03f}}), DEEP, .03f, true}};
    d.frontWrap = {
        {{{-.02f, .2f, 0}, {-.02f, .52f, 0}, {.64f, .52f, .05f}, {.78f, .46f, .05f}, {1.4f, .46f, 0}, {1.4f, .2f, 0}},
         PLASTIC,
         0},
        {{{.62f, .7f, .03f}, {.8f, .72f, .03f}, {.8f, .57f, .03f}, {.62f, .56f, .02f}}, DEEP, .022f, true}};
    d.tail = {{.76f, .8f, .02f}, {.76f, 1.15f, .02f}, {.93f, 1.15f, .02f}, {.93f, .8f, .02f}};
    d.tailIn = {{.775f, 1.03f, .01f}, {.775f, 1.135f, .01f}, {.915f, 1.135f, .01f}, {.915f, 1.03f, .01f}};
    d.tailBlink = {{.775f, .935f, .008f}, {.775f, 1.01f, .008f}, {.915f, 1.01f, .008f}, {.915f, .935f, .008f}};
    d.tailBack = {{.775f, .83f, .008f}, {.775f, .91f, .008f}, {.915f, .91f, .008f}, {.915f, .83f, .008f}};
    d.rear = {};
    d.rearWrap = {};
    d.rearLines = {{{.74f, .56f, 0}, {.74f, 1.3f, 0}}};
    d.plateF = {.69f, 0}, d.plateR = {0, 0};
    d.mirror = {1.02f, 1.25f, 1.02f};
    d.rails = false, d.fin = true;
    d.back = {.12f, .9f}, d.backSide = .1f;
    d.spokes = 6;
    d.rim = .58f;
    d.seats[0] = .38f, d.seats[1] = -.42f, d.hip = .8f, d.dash = .36f;
    d.darkFrom = .13f;
    d.more = [](Builder& b, Mesh& m) {
        const Shape& f = b.f;
        // bumper with a step, the number plate on it, the mouldings on top of the load bed
        if (b.lod < 2) {
            const float x = -f.L / 2;
            blob(m, {x + .09f, .56f, 0}, {.1f, .085f, .86f}, .3f, SATIN, b.lod ? 5 : 9);
            const Look white{M_TRIM, {214, 215, 212, 150}}, blue{M_TRIM, {16, 44, 132, 150}};
            sheet(m, {x - .014f, .505f, -.26f}, {x - .014f, .505f, .26f}, {x - .014f, .615f, .26f},
                  {x - .014f, .615f, -.26f}, white);
            sheet(m, {x - .016f, .505f, -.26f}, {x - .016f, .505f, -.215f}, {x - .016f, .615f, -.215f},
                  {x - .016f, .615f, -.26f}, blue);
        }
    };
    return d;
}

Design coach() {
    Design d = van();
    Shape& s = d.s;
    s.L = 12.2f, s.W = 2.55f, s.H = 3.42f, s.fa = 3.4f, s.ra = -2.75f, s.R = .5f, s.tyre = .32f, s.sill = .3f,
    s.arch = .07f;
    s.plan0 = {{6.4f, 1.13f}, {6.1f, 1.19f},   {5.8f, 1.235f}, {5.4f, 1.262f},  {5.f, 1.274f},
               {4.f, 1.275f}, {-5.2f, 1.275f}, {-5.8f, 1.27f}, {-6.1f, 1.255f}, {-6.4f, 1.23f}};
    s.deck0 = {{6.4f, 1.36f}, {5.f, 1.4f}, {-6.4f, 1.4f}};
    s.crown0 = {{6.4f, .02f}, {-6.4f, .02f}};
    s.crease0 = {{6.4f, 1.1f}, {-6.4f, 1.1f}};
    s.sec0 = {{-1.f, .03f}, {-.5f, .004f}, {0, 0}, {.3f, .004f}, {.6f, .02f}};
    s.foot0 = {{.15f, .09f}, {.3f, .045f}, {.42f, .012f}, {.52f, 0}, {.9f, 0}, {3.5f, 0}};
    s.roof0 = {{6.4f, 3.2f}, {5.9f, 3.29f}, {5.4f, 3.36f},  {4.6f, 3.405f},
               {3.f, 3.42f}, {-5.f, 3.42f}, {-5.8f, 3.39f}, {-6.4f, 3.33f}};
    s.cab0 = {{6.4f, 1.12f}, {6.f, 1.205f},  {5.6f, 1.245f}, {5.f, 1.268f},
              {4.f, 1.27f},  {-5.2f, 1.27f}, {-5.9f, 1.26f}, {-6.4f, 1.235f}};
    s.tum0 = {{-1.2f, 0},   {-.04f, 0},    {0, .001f},   {.4f, .012f},
              {.9f, .035f}, {1.4f, .075f}, {1.8f, .12f}, {2.2f, .19f}};
    s.nose0 = {{.2f, .16f},   {.32f, .08f}, {.42f, .025f}, {.55f, .004f}, {.8f, 0},
               {1.1f, .012f}, {1.3f, .03f}, {1.5f, .06f},  {2.f, .16f}};
    s.tail0 = {{.2f, .16f}, {.32f, .08f}, {.42f, .02f}, {.55f, 0}, {1.f, 0}, {1.5f, .02f}, {2.f, .05f}};
    s.noseA = .1f, s.noseB = .06f, s.tailA = .03f, s.tailB = .02f, s.cornerF = .22f, s.cornerR = .12f, s.edge = .03f;
    s.screen = {{6.075f, 1.2f}, {5.74f, 3.16f}, .03f, .15f};
    s.back = {{-6.07f, 1.3f}, {-5.98f, 3.25f}, .02f, .05f};
    s.roofArc = .035f, s.roofEdge = .16f, s.pillar = .12f, s.lip = .14f, s.brow = .25f, s.flare = .004f, s.seam = .02f;
    d.gap = .02f, d.frame = .12f;
    d.windows = {{6.f, 1.2f, 0}, {6.f, 3.05f, 0}, {-5.75f, 3.05f, .1f}, {-5.8f, 1.2f, .1f}};
    d.posts = {};
    for (float x : {4.62f, 3.28f, 1.72f, .16f, -1.4f, -2.96f, -4.52f}) d.posts.push_back({x, x, .05f});
    d.doors = {{{5.55f, .42f, .03f}, {5.55f, 1.5f, 0}},
               {{4.66f, .42f, .03f}, {4.66f, 1.5f, 0}},
               {{5.55f, .42f, 0}, {4.66f, .42f, 0}},
               {{2.55f, .52f, 0}, {2.55f, 1.22f, 0}, {-2.05f, 1.22f, 0}, {-2.05f, .52f, 0}},
               {{1.f, .52f, 0}, {1.f, 1.22f, 0}},
               {{-.55f, .52f, 0}, {-.55f, 1.22f, 0}}};
    d.handles = {};
    d.sides = {};
    d.head.outline = {{.72f, .62f, .04f}, {.72f, .86f, .06f}, {1.0f, .93f, .1f},
                      {1.3f, .93f, .05f}, {1.28f, .7f, .08f}, {1.0f, .62f, .08f}};
    d.head.eyes = {{.84f, .74f, .06f}, {1.02f, .77f, .06f}};
    d.front = {{across({{.5f, .5f, .03f}, {.45f, .38f, .03f}}), DEEP, .03f, true}};
    d.frontWrap = {};
    d.tail = {{1.08f, .75f, .03f}, {1.08f, 1.32f, .03f}, {1.24f, 1.32f, .03f}, {1.24f, .75f, .03f}};
    d.tailIn = {{1.1f, 1.12f, .015f}, {1.1f, 1.29f, .015f}, {1.22f, 1.29f, .015f}, {1.22f, 1.12f, .015f}};
    d.tailBlink = {{1.1f, .95f, .015f}, {1.1f, 1.08f, .015f}, {1.22f, 1.08f, .015f}, {1.22f, .95f, .015f}};
    d.tailBack = {{1.1f, .79f, .015f}, {1.1f, .91f, .015f}, {1.22f, .91f, .015f}, {1.22f, .79f, .015f}};
    d.rear = {{across({{.85f, 1.2f, .03f}, {.85f, .75f, .03f}}), PLASTIC, .01f, true}};
    d.rearLines = {{{0, 1.3f, 0}, {.98f, 1.3f, .03f}, {.98f, .55f, .03f}, {0, .55f, 0}}};
    d.plateF = {.56f, 0}, d.plateR = {.62f, 0};
    d.mirror = {0, 0, 0};
    d.noBack = false;
    d.back = {.12f, .8f}, d.backSide = .16f;
    d.screen = {.03f, .93f}, d.screenSide = .1f;
    d.spokes = 10, d.cover = true, d.rim = .58f, d.rimLook = {M_RIM, {150, 152, 155, 120}};
    d.bonnet = .02f, d.bonnetSide = .6f;
    d.wiper = false;
    d.seats[0] = 4.95f, d.seats[1] = -9, d.hip = 1.5f, d.dash = .55f;
    d.darkFrom = 5.f;
    d.more = [](Builder& b, Mesh& m) {
        // mirrors that hang like feelers in front of the windscreen, rows of seats, the air conditioning on the roof
        for (float sz : {1.f, -1.f}) {
            if (b.lod == 0)
                pipe(m,
                     {{5.72f, 3.05f, sz * 1.12f},
                      {6.12f, 3.02f, sz * 1.24f},
                      {6.3f, 2.85f, sz * 1.3f},
                      {6.3f, 2.6f, sz * 1.3f}},
                     .025f, 6, SATIN);
            if (b.lod < 2) blob(m, {6.27f, 2.42f, sz * 1.29f}, {.07f, .22f, .13f}, .4f, SATIN, b.lod ? 4 : 8);
        }
        blob(m, {-1.f, 3.44f, 0}, {1.5f, .1f, .8f}, .25f, Look{M_TRIM, {200, 202, 204, 110}}, b.lod ? 4 : 8);
        if (b.lod == 0) {
            sheet(m, {-5.8f, .95f, 1.15f}, {4.3f, .95f, 1.15f}, {4.3f, .95f, -1.15f}, {-5.8f, .95f, -1.15f},
                  Look{M_TRIM, {40, 40, 43, 30}});
            for (float x = 3.7f; x > -5.4f; x -= .82f)
                for (float z : {-.98f, -.52f, .52f, .98f}) {
                    blob(m, {x, 1.72f, z}, {.075f, .42f, .205f}, .35f, Look{M_TRIM, {52, 58, 82, 20}}, 5, .2f);
                    blob(m, {x + .2f, 1.36f, z}, {.23f, .08f, .2f}, .35f, Look{M_TRIM, {52, 58, 82, 20}}, 4);
                }
        }
    };
    return d;
}

Design design(CarType t) {
    switch (t) {
        case CAR_CITY: return city();
        case CAR_SMALL: return smallHatch();
        case CAR_NINETIES: return nineties();
        case CAR_SALOON: return saloon();
        case CAR_ESTATE: return estate();
        case CAR_SUV: return crossover();
        case CAR_FAMILY: return family();
        case CAR_VAN: return van();
        case CAR_PICKUP: return pickup();
        case CAR_COACH: return coach();
        default: return compact();
    }
}

}  // namespace

// A model for far away: corners that lie in the same small cube become one, but keep their colours apart.
static Mesh coarse(const Mesh& m, float cell) {
    struct Spot {
        vec3 p;
        float n = 0;
    };
    std::unordered_map<uint64_t, Spot> spots;
    std::unordered_map<uint64_t, uint32_t> made;
    std::vector<uint64_t> in(m.v.size());
    for (size_t k = 0; k < m.v.size(); k++) {
        const vec3 p = m.v[k].p;
        auto part = [&](float x) { return uint64_t(int(std::floor(x / cell)) + 512) & 1023; };
        in[k] = part(p.x) << 20 | part(p.y) << 10 | part(p.z + cell / 2);
        Spot& s = spots[in[k]];
        s.p += p;
        s.n++;
    }
    Mesh o;
    std::vector<vec3> facing;
    auto corner = [&](uint32_t k) {
        const Vertex& v = m.v[k];
        // walls that face different ways stay apart as well, or the edges would be shaded like a ball
        const uint64_t way = uint64_t(v.ny > 80 ? 1 : std::abs(int(v.nx)) > std::abs(int(v.nz)) ? 2 : 3);
        const uint64_t key = in[k] << 32 | uint64_t(v.mat) << 24 | uint64_t(v.c.r >> 5) << 20 |
                             uint64_t(v.c.g >> 5) << 16 | uint64_t(v.c.b >> 5) << 12 | way;
        auto [it, fresh] = made.try_emplace(key, uint32_t(o.v.size()));
        if (fresh) {
            const Spot& s = spots[in[k]];
            o.v.push_back(v);
            o.v.back().p = s.p / s.n;
            facing.push_back({0, 0, 0});
        }
        facing[it->second] += vec3(v.nx, v.ny, v.nz);
        return it->second;
    };
    for (size_t k = 0; k + 2 < m.i.size(); k += 3) {
        const uint32_t a = m.i[k], b = m.i[k + 1], c = m.i[k + 2];
        if (in[a] == in[b] || in[b] == in[c] || in[a] == in[c]) continue;
        const uint32_t x = corner(a), y = corner(b), z = corner(c);
        o.tri(x, y, z);
    }
    for (size_t k = 0; k < o.v.size(); k++) {
        const vec3 n = normalize(facing[k] + vec3(0, 1e-4f, 0));
        o.v[k].nx = snorm(n.x), o.v[k].ny = snorm(n.y), o.v[k].nz = snorm(n.z);
    }
    return o;
}

CarMesh carMesh(CarType type, int lod) {
    struct Kept {
        Design d;
        Builder::Known known;
    };
    static std::unique_ptr<Kept> all[CAR_TYPES];
    std::unique_ptr<Kept>& k = all[type];
    if (!k) {
        k = std::make_unique<Kept>();
        k->d = design(type);
        k->d.s.trace();
        k->known = Builder(k->d.s, 0).known();
    }
    CarMesh m = build(k->d, std::min(lod, 2), &k->known);
    if (lod == 3) {
        m.body = coarse(m.body, .3f);
        k.reset();  // the models are made from the closest to the farthest
    }
    return m;
}

const CarFacts& carFacts(CarType type) {
    static const std::array<CarFacts, CAR_TYPES> all = [] {
        std::array<CarFacts, CAR_TYPES> o;
        for (int t = 0; t < CAR_TYPES; t++) {
            Design d = design(CarType(t));
            Shape& s = d.s;
            s.trace();
            vec2 h(.6f, s.W * .4f), r(.75f, s.W * .45f);
            if (!d.head.eyes.empty()) h = {d.head.eyes[0].x, d.head.eyes[0].y};
            if (!d.tail.empty()) {
                r = {0, 0};
                for (vec3 p : d.tail) r += vec2(p.x, p.y) / float(d.tail.size());
            }
            const float zh = h.x * .94f, zr = std::min(r.x * .92f, s.W * .44f);
            o[size_t(t)] = {s.L,
                            s.W,
                            s.fa,
                            s.ra,
                            s.R,
                            {s.L / 2 - s.nose(h.y) - zh * zh * (s.noseA + s.noseB * zh * zh), h.y, zh},
                            {-s.L / 2 + s.tail(r.y) + zr * zr * (s.tailA + s.tailB * zr * zr), r.y, zr},
                            {d.seats[0], d.hip, -s.W * .205f}};
        }
        return o;
    }();
    return all[size_t(type)];
}

Berth berthOf(CarType type, vec2 p, float yaw) {
    const CarFacts& f = carFacts(type);
    return {p, {std::cos(yaw), std::sin(yaw)}, f.length / 2, f.width / 2};
}
bool Berth::meets(const Berth& o, float room) const {  // no line between them parts the two
    for (int k = 0; k < 2; k++) {
        const Berth &a = k ? o : *this, &b = k ? *this : o;
        const vec2 q = a.in(b.c);
        const float co = std::fabs(dot(a.u, b.u)), si = std::fabs(cross(a.u, b.u));
        if (std::fabs(q.x) > a.l + co * b.l + si * b.w + room || std::fabs(q.y) > a.w + si * b.l + co * b.w + room)
            return false;
    }
    return true;
}
bool Berth::crosses(vec2 a, vec2 b, float room) const {
    const vec2 p = in(a), d = in(b) - p;
    float lo = 0, hi = 1;
    for (int k = 0; k < 2; k++) {
        const float o = k ? p.y : p.x, e = k ? d.y : d.x, h = (k ? w : l) + room;
        if (std::fabs(e) < 1e-6f) {
            if (std::fabs(o) > h) return false;
            continue;
        }
        const float s = (-h - o) / e, t = (h - o) / e;
        lo = std::max(lo, std::min(s, t));
        hi = std::min(hi, std::max(s, t));
        if (lo > hi) return false;
    }
    return true;
}
bool Berth::stands(const std::vector<vec2>& r) const {
    bool in_ = false;
    for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++) {
        if (crosses(r[j], r[i], -.05f)) return true;
        if ((r[i].y > c.y) != (r[j].y > c.y) && c.x < (r[j].x - r[i].x) * (c.y - r[i].y) / (r[j].y - r[i].y) + r[i].x)
            in_ = !in_;
    }
    return in_;
}

CarChoice anyCar(Rng& g, bool parked) {
    // about what stands and drives about in a small town of the north
    static const float kinds[CAR_TYPES] = {.09f, .25f, .2f, .1f, .08f, .08f, .115f, .045f, .03f, .01f, 0};
    float k = g.f();
    int t = 0;
    while (t < CAR_COACH - 1 && (k -= kinds[t]) > 0) t++;
    if (!parked && g.chance(.03f)) t = CAR_VAN;
    // white, silver, light, middle and dark grey, black, dark blue, blue, red, dark red, champagne, dark green,
    // pearl, petrol, copper, yellow
    static const float usual[16] = {.17f, .1f,   .08f, .15f, .12f, .14f, .06f,  .035f,
                                    .04f, .015f, .02f, .01f, .05f, .01f, .007f, .003f},
                       old[16] = {.17f, .1f,  .03f, .05f, .03f, .07f, .1f, .08f,
                                  .15f, .07f, .03f, .08f, .01f, .02f, 0,   .01f},
                       works[16] = {.78f, .06f, .02f, .02f, .02f, .02f, .02f, .02f, .02f, 0, 0, 0, .01f, 0, 0, .01f};
    const float* p = t == CAR_NINETIES ? old : t == CAR_VAN || (t == CAR_FAMILY && g.chance(.4f)) ? works : usual;
    float q = g.f();
    int n = 0;
    while (n < 15 && (q -= p[n]) > 0) n++;
    return {CarType(t), (float(n) + .5f) / 16};
}

}  // namespace vv
