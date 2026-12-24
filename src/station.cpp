// The filling station on the plane avenue and what stands round it: roof, pillars, pumps, kiosk, drains, the price sign
// and the things on the grass beside it. Everything was measured in six street-level pictures of 2024 and 2026, tied to
// the ground marks in the aerial photo of 2025, see docs/DATA.md. Only the letters "BP" are on it: no emblem, no
// advertising.
#include "carve.h"
#include "facade.h"
#include "text.h"

namespace vv {
namespace {

const Color GREEN(44, 158, 116), LEAF(96, 190, 66), CREAM(224, 214, 190), SHELL(238, 238, 234), DARK(44, 46, 48),
    HOSE(28, 28, 30), LIME(206, 208, 52), CAGE(20, 120, 84);
const float LOW = 4.3f, HIGH = 5.22f;  // the roof over the pumps, above the ground in its middle
const float ISLE = .17f;               // the island on which the pumps stand

// Letters lying on a plane: o is where the first one begins, `along` the way one reads.
void letters(Mesh& m, const std::string& text, vec3 o, vec3 along, vec3 up, float h, Color c) {
    static const std::vector<Letter> BP = letterShapes("BP", "Inter-SemiBold-latin.ttf"),
                                     HOSPITAL = letterShapes("hospital", "Inter-SemiBold-latin.ttf"),
                                     H = letterShapes("H", "Inter-SemiBold-latin.ttf");
    const std::vector<Letter>& s = text == "BP" ? BP : text == "H" ? H : HOSPITAL;
    const vec3 N = normalize(cross(along, up));
    for (auto& l : s)
        for (auto& p : l.shape) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const uint32_t f = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(o + along * (a.x * h) + up * (a.y * h), N, M_PLAIN, a.x, a.y, c);
            for (uint32_t i : ix) m.i.push_back(f + i);
        }
}
float widthOf(const std::string& text) {
    static const std::vector<Letter> BP = letterShapes("BP", "Inter-SemiBold-latin.ttf");
    return BP.empty() ? 1.f : text == "BP" ? BP.back().to : 4;
}

struct Pumps {  // u runs along the row of pumps to the north, v from the avenue towards the houses
    const World& w;
    const Site s;
    Mesh& m;
    bool fine;
    vec2 at(float u, float v) const { return s.at(u, -v); }
    float ground(float u, float v) const { return w.floorAt(at(u, v)) - s.z; }
    vec3 P(float u, float v, float up) const { return s.P(u, -v, up); }
    vec3 D(float u, float v, float up = 0) const { return s.D(u, -v, up); }
    void box(float u, float v, float hu, float hv, float z0, float z1, Mat t, Color c, bool under = false) const {
        s.box(u, -v, hu, hv, z0, z1, t, c, true, under);
    }

    // ---- the roof: flat sides, ends rounded like the edge of a board
    void roof() const {
        const float hu = 7.5f, hv = 3.5f, R = .42f, zc = (LOW + HIGH) / 2, hz = (HIGH - LOW) / 2, flat = hu - R;
        const int n = fine ? 14 : 6;
        auto edge = [&](float a) { return vec2(flat + R * std::cos(a), zc + hz * std::sin(a)); };
        for (int e = -1; e <= 1; e += 2) {
            for (int k = 0; k < n; k++) {  // the round ends
                const float a0 = -PI / 2 + PI * float(k) / float(n), a1 = -PI / 2 + PI * float(k + 1) / float(n);
                const vec2 p = edge(a0), q = edge(a1);
                const float se = float(e);
                const uint32_t i = uint32_t(m.v.size());
                for (int j = 0; j < 4; j++) {
                    const float a = j == 1 || j == 2 ? a1 : a0;
                    const vec2 z = j == 1 || j == 2 ? q : p;
                    m.vert(P(se * z.x, j < 2 ? -hv : hv, z.y), normalize(D(se * std::cos(a) / R, 0, std::sin(a) / hz)),
                           M_STEEL, j < 2 ? 0.f : 2 * hv, z.y, GREEN);
                }
                m.tri(i, i + 1, i + 2);
                m.tri(i, i + 2, i + 3);
            }
            const float side = float(e);
            Ring line;  // the long sides end in the same curve
            for (int k = 0; k <= n; k++) line.push_back(edge(-PI / 2 + PI * float(k) / float(n)));
            const uint32_t i = m.vert(P(0, side * hv, zc), D(0, side), M_STEEL, 0, zc, GREEN);
            for (vec2 p : line) m.vert(P(p.x, side * hv, p.y), D(0, side), M_STEEL, p.x, p.y, GREEN);
            for (size_t k = line.size(); k-- > 0;)
                m.vert(P(-line[k].x, side * hv, line[k].y), D(0, side), M_STEEL, -line[k].x, line[k].y, GREEN);
            const uint32_t c = uint32_t(2 * line.size());
            for (uint32_t k = 0; k < c; k++) m.tri(i, i + 1 + k, i + 1 + (k + 1) % c);
            if (fine)
                for (float u : {-5.8f, -2.9f, 0.f, 2.9f, 5.8f})  // joints of the panels
                    m.quad(P(u - .005f, side * (hv + .003f), LOW), P(u + .005f, side * (hv + .003f), LOW),
                           P(u + .005f, side * (hv + .003f), HIGH), P(u - .005f, side * (hv + .003f), HIGH), D(0, side),
                           M_PLAIN, GREEN.scale(.45f), {0, 0}, {1, 1});
        }
        // sheet metal on top, white boards below
        m.quad(P(-flat, -hv, HIGH - .05f), P(flat, -hv, HIGH - .05f), P(flat, hv, HIGH - .05f),
               P(-flat, hv, HIGH - .05f), {0, 1, 0}, M_STEEL, Color(222, 227, 226), {0, 0}, {2 * flat, 2 * hv});
        for (float u = -flat + .3f; fine && u < flat; u += .5f)
            box(u, 0, .03f, hv - .06f, HIGH - .05f, HIGH - .015f, M_STEEL, Color(206, 212, 211));
        for (int e = -1; e <= 1; e += 2) box(0, float(e) * (hv - .03f), flat, .03f, HIGH - .06f, HIGH, M_STEEL, GREEN);
        const float in = .16f, z = LOW + .05f;
        const Color board(236, 232, 224);
        m.quad(P(-flat, hv - in, z), P(flat, hv - in, z), P(flat, -hv + in, z), P(-flat, -hv + in, z), {0, -1, 0},
               M_STEEL, board, {0, 0}, {2 * flat, 2 * hv});
        for (int e = -1; e <= 1; e += 2) {  // the green edge turns in below
            const float a = float(e) * hv, b = float(e) * (hv - in);
            m.quad(P(-flat, a, LOW), P(flat, a, LOW), P(flat, b, z), P(-flat, b, z), {0, -1, 0}, M_STEEL,
                   GREEN.scale(.9f), {0, 0}, {2 * flat, in});
        }
        if (fine)
            for (float u = -flat + .3f; u < flat; u += .3f)
                m.quad(P(u - .004f, hv - in, z - .002f), P(u + .004f, hv - in, z - .002f),
                       P(u + .004f, -hv + in, z - .002f), P(u - .004f, -hv + in, z - .002f), {0, -1, 0}, M_PLAIN,
                       board.scale(.66f), {0, 0}, {1, 1});
        for (float u : {4.9f, 1.6f, -1.7f, -5.1f})  // lights let into it
            for (float v : {-2.1f, 2.1f}) {
                box(u, v, .36f, .2f, z - .02f, z, M_STEEL, Color(196, 196, 192), true);
                m.quad(P(u - .3f, v + .15f, z - .024f), P(u + .3f, v + .15f, z - .024f),
                       P(u + .3f, v - .15f, z - .024f), P(u - .3f, v - .15f, z - .024f), {0, -1, 0}, M_LAMP,
                       Color(255, 250, 238), {0, 0}, {1, 1});
            }
        for (int e = -1; e <= 1; e += 2) {  // a round plate with the two letters at each end
            const float se = float(e), out = se * (hu + .01f), v = -2.35f;
            const vec3 c = P(out, v, zc), nn = D(se, 0);
            m.tube(c, c + nn * .07f, .4f, .4f, fine ? 32 : 14, M_STEEL, SHELL, true);
            m.tube(c + nn * .071f, c + nn * .073f, .38f, .38f, fine ? 32 : 14, M_PLAIN, GREEN, true);
            m.tube(c + nn * .074f, c + nn * .076f, .335f, .335f, fine ? 32 : 14, M_PLAIN, SHELL, true);
            const vec3 along = D(0, -se);
            const float h = .27f;
            letters(m, "BP", c + nn * .08f - along * (widthOf("BP") * h / 2) - vec3(0, h * .5f, 0), along, {0, 1, 0}, h,
                    GREEN);
        }
        for (float u : {4.26f, 2.83f, -2.76f, -4.23f}) {
            const float g = ground(u, 0) + ISLE;
            s.solid(moved(cut(.14f, .14f, .025f), {u, 0}), g - .1f, z, M_STEEL, CREAM, false);
            if (fine) box(u, 0, .2f, .2f, g - .02f, g + .012f, M_STEEL, CREAM.scale(.8f));
        }
    }
    static Ring moved(Ring q, vec2 by) {
        for (vec2& p : q) p += by;
        return q;
    }

    // ---- a strip that follows the rise of the street: half width w0 at each station along it
    void isle() const {
        const float a = -6.9f, b = 6.5f, half = .78f, r = .6f;
        std::vector<vec2> st;  // place along it, half width
        for (int k = 0; k <= 5; k++) {
            const float t = float(k) / 5 * PI / 2;
            st.push_back({a + r - r * std::cos(t), half - r + r * std::sin(t)});
        }
        for (float u = a + 1.6f; u < b - 1; u += 1.2f) st.push_back({u, half});
        for (int k = 5; k >= 0; k--) {
            const float t = float(k) / 5 * PI / 2;
            st.push_back({b - r + r * std::cos(t), half - r + r * std::sin(t)});
        }
        const Color top(204, 201, 192), rim(228, 227, 220);
        for (size_t i = 0; i + 1 < st.size(); i++) {
            const vec2 p = st[i], q = st[i + 1];
            const float zp = ground(p.x, 0) + ISLE, zq = ground(q.x, 0) + ISLE;
            m.quad(P(p.x, p.y, zp), P(p.x, -p.y, zp), P(q.x, -q.y, zq), P(q.x, q.y, zq), {0, 1, 0}, M_CONCRETE, top,
                   {p.x, -p.y}, {q.x, q.y});
            for (int e = -1; e <= 1; e += 2) {
                const float se = float(e);
                const vec3 A = P(p.x, se * p.y, zp - .35f), B = P(q.x, se * q.y, zq - .35f), C = P(q.x, se * q.y, zq),
                           E = P(p.x, se * p.y, zp);
                const vec2 t = normalize(q - p);
                m.quad(A, B, C, E, D(-t.y, se * t.x), M_CONCRETE, rim, {p.x, 0}, {q.x, .5f});
                const vec3 in = D(t.y, -se * t.x) * .1f + vec3(0, .004f, 0);
                m.quad(E, C, C + in, E + in, {0, 1, 0}, M_CONCRETE, rim, {p.x, 0}, {q.x, .1f});  // painted edge
            }
        }
        for (int e = -1; e <= 1; e += 2) {  // blunt ends
            const vec2 p = e < 0 ? st.front() : st.back();
            const float z = ground(p.x, 0) + ISLE, se = float(e);
            m.quad(P(p.x, -se * p.y, z - .35f), P(p.x, se * p.y, z - .35f), P(p.x, se * p.y, z), P(p.x, -se * p.y, z),
                   D(se, 0), M_CONCRETE, rim, {0, 0}, {2 * p.y, .5f});
        }
    }

    // A front of a pump: white with a green sweep across its lower part.
    void sweep(float u, float side, float hu, float out, float z0, float z1) const {
        const int n = fine ? 12 : 5;
        const float e = side;
        auto top = [&](float t) { return lerp(z0 + (z1 - z0) * .12f, z1, std::pow(t, 1.7f)); };
        for (int k = 0; k < n; k++) {
            const float a = float(k) / float(n), b = float(k + 1) / float(n);
            const float ua = u + e * hu * (1 - 2 * a), ub = u + e * hu * (1 - 2 * b);
            for (int c = 0; c < 2; c++) {  // the sweep and a lighter line along it
                const float la = c ? top(a) : z0, lb = c ? top(b) : z0, ha = c ? std::min(z1, top(a) + .07f) : top(a),
                            hb = c ? std::min(z1, top(b) + .07f) : top(b);
                m.quad(P(ua, e * out, la), P(ub, e * out, lb), P(ub, e * out, hb), P(ua, e * out, ha), D(0, e), M_PLAIN,
                       c ? LEAF.scale(1.12f) : LEAF.scale(.8f), {0, 0}, {1, 1});
            }
        }
    }
    void hose(vec3 a, vec3 b, vec3 c, vec3 d) const {  // a curve from a to d
        const int n = fine ? 12 : 4;
        vec3 last = a;
        for (int k = 1; k <= n; k++) {
            const float t = float(k) / float(n), q = 1 - t;
            const vec3 p = a * (q * q * q) + b * (3 * q * q * t) + c * (3 * q * t * t) + d * (t * t * t);
            m.tube(last, p, .015f, .015f, fine ? 6 : 3, M_TRIM, HOSE);
            last = p;
        }
    }
    void big(float u) const {  // four hoses on either side, hanging from a frame
        const float hu = .56f, hv = .27f, z = ground(u, 0) + ISLE;
        box(u, 0, hu - .03f, hv - .03f, z - .05f, z + .1f, M_PLAIN, DARK);
        box(u, 0, hu, hv, z + .1f, z + 1.42f, M_STEEL, SHELL);
        box(u, 0, hu - .06f, hv - .09f, z + 1.42f, z + 2.2f, M_PLAIN, Color(30, 48, 44));
        for (int e = -1; e <= 1; e += 2)
            box(u + float(e) * (hu - .035f), 0, .035f, hv - .02f, z + 1.42f, z + 2.2f, M_STEEL, SHELL);
        box(u, 0, hu + .01f, hv + .01f, z + 2.2f, z + 2.33f, M_STEEL, SHELL, true);
        static const Color grade[] = {Color(40, 150, 84), Color(70, 120, 190), Color(216, 190, 40), Color(40, 42, 44)};
        for (int e = -1; e <= 1; e += 2) {
            const float se = float(e), o = hv + .004f;
            sweep(u, se, hu - .02f, o, z + .11f, z + .62f);
            auto plate = [&](float a, float b, float z0, float z1, float out, Mat t, Color c) {
                m.quad(P(u - se * a, se * out, z + z0), P(u - se * b, se * out, z + z0),
                       P(u - se * b, se * out, z + z1), P(u - se * a, se * out, z + z1), D(0, se), t, c, {0, 0},
                       {std::fabs(b - a), z1 - z0});
            };
            plate(-hu + .02f, hu - .02f, .66f, 1.02f, o, M_PLAIN, Color(206, 208, 206));  // where the nozzles hang
            plate(-.2f, .2f, 1.12f, 1.3f, o, M_PLAIN, Color(52, 60, 56));                 // the display
            if (!fine) continue;
            for (float a : {-.37f, .3f}) plate(a, a + .1f, 1.1f, 1.2f, o, M_PLAIN, Color(70, 72, 72));
            for (int k = 0; k < 5; k++)
                plate(-.17f, .17f, 1.135f + .032f * float(k), 1.15f + .032f * float(k), o + .002f, M_PLAIN,
                      Color(150, 190, 150));
            plate(-hu + .07f, hu - .07f, 1.6f, 1.95f, hv - .085f, M_PLAIN, GREEN.scale(.62f));
            for (int k = 0; k < 4; k++) {
                const float x = -.37f + .245f * float(k);
                plate(x - .07f, x + .07f, 1.03f, 1.075f, o + .003f, M_PLAIN, grade[k]);
                plate(x - .06f, x + .06f, .69f, 1.0f, o + .002f, M_PLAIN, Color(60, 62, 62));
                const vec3 grip = P(u - se * x, se * (hv + .07f), z + .84f),
                           top = P(u - se * x, se * (hv - .02f), z + 2.18f);
                m.tube(grip + vec3(0, .1f, 0), grip - vec3(0, .1f, 0), .024f, .03f, 7, M_TRIM, HOSE, true);
                m.tube(grip + vec3(0, .07f, 0), grip + vec3(0, .11f, 0) - D(0, se) * .06f, .014f, .012f, 6, M_ALLOY,
                       Color(180, 182, 182));
                const float lean = (k % 2 ? .1f : -.06f) * se;
                hose(top, P(u - se * x + lean * .3f, se * (hv + .16f), z + 1.2f),
                     P(u - se * x + lean, se * (hv + .34f), z - .42f), grip - vec3(0, .1f, 0));
            }
        }
        for (int e = -1; e <= 1; e += 2)  // the narrow sides
            m.quad(P(u + float(e) * (hu + .003f), float(-e) * (hv - .03f), z + .11f),
                   P(u + float(e) * (hu + .003f), float(e) * (hv - .03f), z + .11f),
                   P(u + float(e) * (hu + .003f), float(e) * (hv - .03f), z + .5f),
                   P(u + float(e) * (hu + .003f), float(-e) * (hv - .03f), z + .34f), D(float(e), 0), M_PLAIN,
                   LEAF.scale(.8f), {0, 0}, {1, 1});
    }
    void small(float u) const {  // one hose, for mopeds
        const float hu = .35f, hv = .22f, z = ground(u, 0) + ISLE;
        box(u, 0, hu - .02f, hv - .02f, z - .05f, z + .08f, M_PLAIN, DARK);
        box(u, 0, hu, hv, z + .08f, z + 1.06f, M_STEEL, SHELL);
        box(u, 0, hu + .012f, hv + .012f, z + 1.075f, z + 1.45f, M_STEEL, Color(230, 230, 224));
        for (int e = -1; e <= 1; e += 2) {
            const float se = float(e), o = hv + .004f;
            sweep(u, se, hu - .015f, o, z + .1f, z + .86f);
            m.quad(P(u + se * .11f, se * (hv + .016f), z + 1.13f), P(u - se * .11f, se * (hv + .016f), z + 1.13f),
                   P(u - se * .11f, se * (hv + .016f), z + 1.38f), P(u + se * .11f, se * (hv + .016f), z + 1.38f),
                   D(0, se), M_PLAIN, Color(26, 34, 34), {0, 0}, {1, 1});
        }
        const vec3 foot = P(u + hu + .05f, -.05f, z + 1.f);
        m.tube(foot, foot + vec3(0, 1.02f, 0), .022f, .018f, 7, M_TRIM, HOSE, true);
        if (fine)
            hose(foot + vec3(0, 1.f, 0), P(u + hu + .24f, -.1f, z + 1.7f), P(u + hu + .32f, -.12f, z - .2f),
                 P(u + hu + .07f, -.12f, z + .72f));
    }
    void kiosk() const {
        const float u0 = -.72f, u1 = .78f, v0 = -.85f, v1 = .78f, g = ground(0, 0) + ISLE, H = 2.15f,
                    uc = (u0 + u1) / 2, vc = (v0 + v1) / 2, hu = (u1 - u0) / 2, hv = (v1 - v0) / 2;
        box(uc, vc, hu, hv, g - .1f, g + H, M_STEEL, CREAM);
        box(uc, vc, hu + .035f, hv + .035f, g + H, g + H + .07f, M_STEEL, CREAM.scale(.94f), true);
        const Color frame = CREAM.scale(.86f), pane(30, 38, 40);
        const vec2 q[4] = {{u1, v0}, {u0, v0}, {u0, v1}, {u1, v1}};  // seen from outside each side runs left to right
        for (int k = 0; k < 4; k++) {
            const Wall wl(at(q[k].x, q[k].y), at(q[(k + 1) % 4].x, q[(k + 1) % 4].y));
            const float z = s.z + g, L = wl.L;
            auto glass = [&](float a, float b, float lo, float hi) {
                wl.slab(m, a, b, z + lo, z + hi, 0, .012f, M_STEEL, frame);
                wl.rect(m, a + .035f, b - .035f, z + lo + .035f, z + hi - .035f, .014f, M_GLASS, pane);
            };
            if (k == 2) {  // towards the houses: the way in
                glass(.06f, .62f, 1.0f, 2.02f);
                wl.rect(m, .66f, 1.18f, z + .03f, z + 2.02f, .006f, M_PLAIN, Color(18, 20, 22));
                glass(1.2f, L - .05f, .05f, 2.02f);
            } else {
                const int n = k == 0 ? 1 : 3;
                for (int i = 0; i < n; i++) {
                    const float a = .05f + (L - .1f) * float(i) / float(n),
                                b = .05f + (L - .1f) * float(i + 1) / float(n);
                    if (k == 0) glass(a, b, .98f, 1.42f), glass(a, b, 1.46f, 2.02f);
                    else glass(a + .01f, b - .01f, .98f, 2.02f);
                }
            }
            if (!fine) continue;
            for (float lo : {.08f, .52f})  // panels below the windows
                if (k != 2 || lo < .1f)
                    wl.slab(m, .06f, k == 2 ? .6f : L - .06f, z + lo, z + lo + .4f, 0, .008f, M_STEEL,
                            CREAM.scale(.97f));
            if (k == 0)
                for (vec2 p : {vec2(.12f, 1.06f), vec2(.4f, 1.1f), vec2(1.18f, 1.04f), vec2(.16f, 1.6f)})  // notices
                    wl.rect(m, p.x, p.x + .2f, z + p.y, z + p.y + .27f, .016f, M_PLAIN, Color(236, 234, 226));
        }
        // chest with bags of ice, bins, pots
        const float gi = ground(1.4f, 0) + ISLE;
        box(1.43f, -.42f, .33f, .3f, gi + .04f, gi + .86f, M_STEEL, Color(236, 240, 242));
        box(1.43f, -.42f, .345f, .315f, gi + .86f, gi + .93f, M_STEEL, Color(208, 216, 220));
        if (fine)
            m.quad(P(1.7f, -.724f, gi + .2f), P(1.16f, -.724f, gi + .2f), P(1.16f, -.724f, gi + .74f),
                   P(1.7f, -.724f, gi + .74f), D(0, -1), M_PLAIN, Color(168, 206, 226), {0, 0}, {1, 1});
        for (float u : {3.45f, -3.55f}) {
            const float gb = ground(u, 0) + ISLE;
            box(u, -.45f, .25f, .25f, gb, gb + .72f, M_STEEL, Color(74, 77, 80));
            box(u, -.45f, .25f, .25f, gb + .72f, gb + .9f, M_STEEL, Color(60, 62, 65));
            if (fine)
                for (int e = -1; e <= 1; e += 2)
                    m.quad(P(u + float(e) * .17f, -.45f + float(e) * .253f, gb + .74f),
                           P(u - float(e) * .17f, -.45f + float(e) * .253f, gb + .74f),
                           P(u - float(e) * .17f, -.45f + float(e) * .253f, gb + .86f),
                           P(u + float(e) * .17f, -.45f + float(e) * .253f, gb + .86f), D(0, float(e)), M_PLAIN,
                           Color(16, 17, 18), {0, 0}, {1, 1});
        }
        for (vec2 p : {vec2(-4.5f, -.52f), vec2(-5.95f, -.3f), vec2(.95f, -.7f), vec2(6.05f, -.2f)}) {
            const float gp = ground(p.x, p.y) + ISLE;
            s.turned(p.x, -p.y,
                     {{.085f, gp},
                      {.12f, gp + .2f},
                      {.135f, gp + .2f},
                      {.135f, gp + .24f},
                      {.1f, gp + .24f},
                      {.09f, gp + .2f}},
                     fine ? 14 : 7, M_PLAIN, Color(182, 88, 62));
        }
    }
    void pillars() const {  // what hangs on them
        for (int e = -1; e <= 1; e += 2) {
            const float a = e > 0 ? 2.97f : -4.09f, b = e > 0 ? 4.12f : -2.9f, g = ground((a + b) / 2, 0),
                        z0 = g + 2.72f, z1 = g + 3.17f, mid = (a + b) / 2, hu = (b - a) / 2;
            box(mid, 0, hu, .04f, z0, z1, M_STEEL, GREEN.scale(.82f), true);
            for (int f = -1; f <= 1; f += 2) {  // a yellow half with a curved edge
                const float se = float(f), o = se * .043f;
                const int n = fine ? 8 : 3;
                for (int k = 0; k < n; k++) {
                    const float t0 = float(k) / float(n), t1 = float(k + 1) / float(n);
                    auto x = [&](float t) { return mid - se * hu * (.08f + .5f * t * t); };
                    m.quad(P(mid + se * (hu - .02f), o, lerp(z0 + .02f, z1 - .02f, t0)),
                           P(x(t0), o, lerp(z0 + .02f, z1 - .02f, t0)), P(x(t1), o, lerp(z0 + .02f, z1 - .02f, t1)),
                           P(mid + se * (hu - .02f), o, lerp(z0 + .02f, z1 - .02f, t1)), D(0, se), M_PLAIN, LIME,
                           {0, 0}, {1, 1});
                }
            }
        }
        for (float u : {2.83f, -2.76f, -4.23f}) {  // fire extinguishers
            const float g = ground(u, 0) + ISLE;
            const vec3 c = P(u + (u > 0 ? -.23f : .23f), .02f, g + .72f);
            m.tube(c, c + vec3(0, .46f, 0), .075f, .075f, fine ? 14 : 7, M_STEEL, Color(196, 30, 28), true);
            m.tube(c + vec3(0, .46f, 0), c + vec3(0, .56f, 0), .03f, .025f, 6, M_TRIM, HOSE, true);
        }
        if (!fine) return;
        for (float u : {4.26f, -4.23f})
            for (int e = -1; e <= 1; e += 2) {  // sheets with the rules
                const float g = ground(u, 0) + ISLE, se = float(e), o = se * .143f;
                auto sheet = [&](float z0, float z1, Color c) {
                    m.quad(P(u + se * .1f, o, g + z0), P(u - se * .1f, o, g + z0), P(u - se * .1f, o, g + z1),
                           P(u + se * .1f, o, g + z1), D(0, se), M_PLAIN, c, {0, 0}, {1, 1});
                };
                sheet(1.18f, 1.36f, Color(90, 160, 214));
                sheet(1.37f, 1.86f, Color(236, 234, 230));
                sheet(1.95f, 2.2f, GREEN.scale(.9f));
                sheet(2.42f, 2.68f, Color(230, 196, 60));
                for (int k = 0; k < 6; k++)
                    m.quad(P(u + se * .085f, o * 1.01f, g + 1.4f + .075f * float(k)),
                           P(u - se * .085f, o * 1.01f, g + 1.4f + .075f * float(k)),
                           P(u - se * .085f, o * 1.01f, g + 1.44f + .075f * float(k)),
                           P(u + se * .085f, o * 1.01f, g + 1.44f + .075f * float(k)), D(0, se), M_PLAIN,
                           Color(206, 62, 56), {0, 0}, {1, 1});
            }
    }

    // ---- in the ground: a drain right below the edge of the roof, covers of the tanks
    void drain(vec2 a, vec2 b) const {
        const vec2 t = normalize(b - a), n = perpL(t);
        const float L = length(b - a);
        const int k = std::max(1, int(L / 1.5f));
        const Color bar(66, 66, 66), gap(20, 20, 20);
        for (int i = 0; i < k; i++) {
            const vec2 p = mix(a, b, float(i) / float(k)), q = mix(a, b, float(i + 1) / float(k));
            const float zp = ground(p.x, p.y) + .018f, zq = ground(q.x, q.y) + .018f;
            auto strip = [&](float s0, float s1, float up, Color c) {
                const vec2 A = p + n * s0, B = q + n * s0, C = q + n * s1, E = p + n * s1;
                m.quad(P(E.x, E.y, zp + up), P(C.x, C.y, zq + up), P(B.x, B.y, zq + up), P(A.x, A.y, zp + up),
                       {0, 1, 0}, M_METAL, c, {0, 0}, {L / float(k), s1 - s0});
            };
            strip(-.13f, .13f, 0, gap);
            for (float x : {-.13f, -.012f, .1f}) strip(x, x + .03f, .003f, bar);
        }
        if (fine)
            for (float x = .03f; x < L; x += .055f) {
                const vec2 c = a + t * x, h = t * .011f;
                const float z = ground(c.x, c.y) + .0205f;
                const vec2 A = c - n * .12f - h, B = c - n * .12f + h, C = c + n * .12f + h, E = c + n * .12f - h;
                m.quad(P(E.x, E.y, z), P(C.x, C.y, z), P(B.x, B.y, z), P(A.x, A.y, z), {0, 1, 0}, M_METAL, bar, {0, 0},
                       {.02f, .2f});
            }
    }
    void floor() const {
        const float w = -3.85f, e = 3.75f, n = 7.6f, a = 2.95f, b = -2.05f, out = 5.4f;
        const std::vector<vec2> line = {{b, out}, {b, e}, {-n, e}, {-n, w}, {n, w}, {n, e}, {a, e}, {a, out}};
        for (size_t i = 0; i + 1 < line.size(); i++) drain(line[i], line[i + 1]);
        for (int k = 0; k < 8; k++) {
            const float u = -1.5f + .53f * float(k), v = 5.1f, z = ground(u, v);
            const Color iron(92, 92, 90);
            if (k == 5) box(u, v, .2f, .28f, z - .05f, z + .03f, M_METAL, iron);
            else {
                m.tube(P(u, v, z - .05f), P(u, v, z + .035f), .235f, .235f, fine ? 20 : 8, M_METAL, iron.scale(.8f),
                       true);
                m.tube(P(u, v, z + .03f), P(u, v, z + .042f), .19f, .19f, fine ? 20 : 8, M_METAL, iron, true);
            }
        }
        for (vec2 p : {vec2(1.2f, -2.9f), vec2(-2.4f, 2.6f)}) {
            const float z = ground(p.x, p.y);
            m.tube(P(p.x, p.y, z - .02f), P(p.x, p.y, z + .021f), .33f, .33f, fine ? 24 : 10, M_METAL,
                   Color(96, 84, 74), true);
        }
    }
};

// ---------------------------------------------------------------- on the grass beside it
void priceSign(const Site& s) {
    const float w = .97f, H = 5.5f;
    const Ring q = cut(.14f, w, .05f);
    s.solid(q, -.15f, .95f, M_STEEL, SHELL, false);
    s.solid(q, .95f, 3.62f, M_STEEL, GREEN, false);
    s.solid(q, 3.62f, H, M_STEEL, SHELL);
    for (int e = -1; e <= 1; e += 2) {
        const Site f(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + (e < 0 ? 180.f : 0.f), s.z, s.fine);
        auto plate = [&](float y0, float y1, float z0, float z1, float x, Color c) {
            f.m.quad(f.P(x, y0, z0), f.P(x, y1, z0), f.P(x, y1, z1), f.P(x, y0, z1), f.D(1, 0), M_PLAIN, c, {0, 0},
                     {1, 1});
        };
        const float h = .84f;
        letters(f.m, "BP", f.P(.146f, -widthOf("BP") * h / 2, 4.12f), f.D(0, 1), {0, 1, 0}, h, GREEN);
        plate(-w + .08f, w - .08f, 3.24f, 3.54f, .143f, LIME);
        for (int k = 0; k < 4; k++) {  // prices, too far away to read
            const float z = 2.86f - .4f * float(k);
            plate(-w + .1f, -.1f, z + .12f, z + .17f, .143f, SHELL.scale(.9f));
            plate(-w + .1f, -.24f, z + .03f, z + .08f, .143f, SHELL.scale(.9f));
            plate(0, w - .1f, z, z + .27f, .144f, Color(18, 30, 26));
            if (f.fine)
                for (int i = 0; i < 4; i++) {
                    const float y = .1f + .19f * float(i);
                    plate(y, y + .03f, z + .05f, z + .22f, .147f, Color(120, 236, 150));
                    if (i) plate(y + .08f, y + .11f, z + .05f, z + .22f, .147f, Color(120, 236, 150));
                    for (float zz : {.05f, .125f, .195f})
                        if (i) plate(y, y + .11f, z + zz, z + zz + .025f, .147f, Color(120, 236, 150));
                }
        }
        plate(-w + .1f, w - .3f, 1.2f, 1.26f, .143f, SHELL.scale(.9f));
    }
}
// The slab with the prices at the southern gate of the town, dark blue with an orange edge, as high as three storeys.
void pricePillar(const Site& s) {
    const Color night(22, 34, 56), glow(236, 98, 38), pale(188, 196, 206), digit(255, 106, 48);
    const float w = .9f, H = 9.45f, d = .18f;
    s.box(0, 0, .5f, 1.1f, -.2f, .08f, M_CONCRETE, Color(168, 164, 156));
    s.box(0, .1f, d, w, .05f, H, M_STEEL, night, true, true);
    s.box(0, -w - .02f, d + .015f, .12f, .05f, H + .02f, M_STEEL, glow, true, true);
    if (!s.fine) return;
    for (int e = 0; e < 2; e++) {
        const float o = e ? -1.f : 1.f;
        auto plate = [&](float y0, float y1, float z0, float z1, float out, Color c) {
            const float x = o * (d + out);
            if (e) y0 = .2f - y0, y1 = .2f - y1, std::swap(y0, y1);  // reads the right way round on both faces
            const vec3 a = s.P(x, e ? y1 : y0, z0), b = s.P(x, e ? y0 : y1, z0), f = s.P(x, e ? y0 : y1, z1),
                       g = s.P(x, e ? y1 : y0, z1);
            s.m.quad(a, b, f, g, s.D(o, 0), M_PLAIN, c, {0, 0}, {1, 1});
        };
        for (int k = 0; k < 11; k++)
            plate(-w + .1f, w + .1f, .98f + .72f * float(k), 1.0f + .72f * float(k), .002f, night.scale(.5f));
        for (int k = 0; k < 8; k++) {  // prices: a short word and four figures, too small to read
            const float z = 1.16f + .72f * float(k);
            plate(-w + .22f, -.1f, z + .28f, z + .35f, .003f, pale);
            plate(-w + .22f, -.26f, z + .12f, z + .17f, .003f, pale.scale(.7f));
            plate(.06f, w + .02f, z + .04f, z + .42f, .003f, Color(8, 10, 16));
            for (int i = 0; i < 4; i++) {
                const float y = .12f + .17f * float(i);
                plate(y + .075f, y + .1f, z + .09f, z + .37f, .005f, digit);
                if (i) plate(y, y + .025f, z + (i & 1 ? .09f : .23f), z + .37f, .005f, digit);
                for (float zz : {.09f, .22f, .345f})
                    if (i) plate(y, y + .1f, z + zz, z + zz + .025f, .005f, digit);
            }
        }
        plate(-w + .1f, w + .1f, .2f, .92f, .003f, Color(36, 40, 48));
        plate(-w + .3f, w - .1f, 7.6f, 7.72f, .003f, pale);
    }
}
void banner(const Site& s, Color c) {  // a tall narrow flag on a pole
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, 6.3f), .045f, .035f, s.fine ? 10 : 5, M_STEEL, Color(168, 172, 176), true);
    s.bar(s.P(0, 0, 6.12f), s.P(0, 1.02f, 6.18f), .014f, .014f, 5, M_STEEL, Color(168, 172, 176));
    const int N = s.fine ? 14 : 4;
    auto at = [&](int i, int j) {  // it hangs in soft folds
        const float z = lerp(6.1f, 1.95f, float(i) / float(N)), y = .06f + .92f * float(j) / 3;
        return vec3(.05f * std::sin(z * 1.7f + y * 3.2f) * (y + .2f), y - .03f * std::sin(z * 1.1f), z);
    };
    for (int i = 0; i < N; i++)
        for (int j = 0; j < 3; j++) {
            const vec3 a = at(i + 1, j), b = at(i + 1, j + 1), e = at(i, j + 1), f = at(i, j);
            const vec3 A = s.P(a.x, a.y, a.z), B = s.P(b.x, b.y, b.z), E = s.P(e.x, e.y, e.z), F = s.P(f.x, f.y, f.z);
            const vec3 n = normalize(cross(B - A, F - A));
            s.m.quad(A, B, E, F, n, M_CLOTH, c, {0, 0}, {1, 1});
            s.m.quad(B, A, F, E, n * -1.f, M_CLOTH, c, {0, 0}, {1, 1});
        }
}
void doorCanopy(const Site& s, float w, float up) {  // a flat box over an entrance, in the wall's plane at x = 0
    s.box(.55f, 0, .56f, w / 2, up, up + .66f, M_STEEL, Color(126, 130, 134), true, true);
    if (s.fine) s.box(.55f, 0, .5f, w / 2 - .08f, up - .012f, up, M_PLAIN, Color(196, 198, 198), false, true);
}
void whiteParasol(const Site& s) {
    const Color cloth(236, 235, 230), pole(150, 152, 150);
    s.bar(s.P(0, 0, 0), s.P(0, 0, 2.75f), .03f, .03f, s.fine ? 9 : 5, M_STEEL, pole);
    s.box(0, 0, .3f, .3f, 0, .09f, M_CONCRETE, Color(120, 118, 114));
    const float r = 1.55f;
    const vec2 q[4] = {{r, -r}, {r, r}, {-r, r}, {-r, -r}};
    for (int k = 0; k < 4; k++) {
        const vec2 a = q[k], b = q[(k + 1) & 3];
        const vec3 A = s.P(a.x, a.y, 2.2f), B = s.P(b.x, b.y, 2.2f), T = s.P(0, 0, 2.86f);
        const vec3 n = normalize(cross(B - A, T - A));
        for (int e = 0; e < 2; e++) {
            const uint32_t i = s.m.vert(e ? B : A, e ? -n : n, M_CLOTH, 0, 0, cloth);
            s.m.vert(e ? A : B, e ? -n : n, M_CLOTH, 1, 0, cloth);
            s.m.vert(T, e ? -n : n, M_CLOTH, .5f, 1, cloth);
            s.m.tri(i, i + 1, i + 2);
        }
        const vec3 A2 = s.P(a.x, a.y, 2.02f), B2 = s.P(b.x, b.y, 2.02f), m = normalize(cross(B2 - A2, A - A2));
        s.m.quad(A2, B2, B, A, m, M_CLOTH, cloth.scale(.95f), {0, 0}, {1, .2f});
        s.m.quad(B2, A2, A, B, m * -1.f, M_CLOTH, cloth.scale(.9f), {0, 0}, {1, .2f});
    }
}
void gasCage(const Site& s) {  // bottles behind bars, a white board on the front
    const float hx = .3f, hy = .82f, H = .76f;
    s.box(0, 0, hx, hy, .06f, .1f, M_STEEL, CAGE);
    s.box(0, 0, hx + .02f, hy + .02f, H - .03f, H, M_STEEL, CAGE.scale(1.1f), true, true);
    for (float x : {-hx, hx})
        for (float y : {-hy, hy}) s.box(x, y, .02f, .02f, 0, H, M_STEEL, CAGE);
    for (int k = 0; k < 6; k++)
        for (float x : {-.13f, .14f}) {
            const float y = -.68f + .272f * float(k);
            s.turned(x, y, {{.11f, .1f}, {.12f, .16f}, {.12f, .46f}, {.09f, .55f}, {.05f, .58f}, {.05f, .66f}},
                     s.fine ? 12 : 6, M_STEEL, Color(36, 128, 120));
        }
    s.box(hx + .012f, 0, .006f, hy - .02f, .2f, .56f, M_STEEL, Color(28, 134, 122));
    s.box(hx + .02f, .38f, .004f, .38f, .22f, .54f, M_PLAIN, SHELL);
    if (!s.fine) return;
    for (int k = 0; k <= 16; k++) s.box(-hx, -hy + 2 * hy * float(k) / 16, .006f, .006f, .1f, H, M_STEEL, CAGE);
    for (int e = -1; e <= 1; e += 2)
        for (int k = 0; k <= 5; k++)
            s.box(-hx + 2 * hx * float(k) / 5, float(e) * hy, .006f, .006f, .1f, H, M_STEEL, CAGE);
}
void airColumn(const Site& s) {
    s.box(0, 0, .24f, .3f, -.1f, .05f, M_CONCRETE, Color(170, 168, 160));
    const Color c(158, 160, 158);
    s.solid(cut(.15f, .21f, .05f), .05f, 1.2f, M_STEEL, c, false);
    s.loft(cut(.15f, .21f, .05f), 1.2f, cut(.12f, .15f, .05f), 1.36f, M_STEEL, c, true);
    s.box(.152f, 0, .004f, .11f, .95f, 1.18f, M_PLAIN, Color(214, 216, 214));
    s.bar(s.P(.16f, .1f, .9f), s.P(.2f, .16f, .1f), .012f, .012f, 6, M_TRIM, HOSE);
    s.bar(s.P(.2f, .16f, .1f), s.P(.75f, -.5f, .02f), .012f, .012f, 6, M_TRIM, HOSE);
    s.box(-.05f, .95f, .24f, .27f, 0, 1.0f, M_STEEL, Color(184, 186, 184));
    s.box(-.05f, .95f, .26f, .29f, 1.0f, 1.05f, M_STEEL, Color(166, 168, 166));
}
void greenBoard(const Site& s, float w, float h) {
    const Color c(26, 132, 88);
    for (int e = -1; e <= 1; e += 2) s.box(0, float(e) * (w / 2 - .05f), .04f, .04f, -.2f, h, M_STEEL, c.scale(.8f));
    s.box(0, 0, .03f, w / 2, h * .24f, h, M_STEEL, c, true, true);
    s.box(0, 0, .12f, w / 2 + .05f, h, h + .05f, M_STEEL, c.scale(.8f), true, true);
    if (s.fine)
        for (float z : {.42f, .6f, .8f})
            s.box(.032f, 0, .004f, w / 2 - .03f, h * z, h * z + .012f, M_PLAIN, c.scale(.5f));
}
void clothesBank(const Site& s) {
    const Color c(66, 170, 70);
    s.box(0, 0, .55f, .62f, .04f, 1.9f, M_STEEL, c);
    s.loft(cut(.58f, .65f, .02f), 1.9f, cut(.42f, .5f, .02f), 2.02f, M_STEEL, c.scale(1.08f), true);
    s.box(.553f, 0, .006f, .42f, 1.28f, 1.74f, M_PLAIN, c.scale(.3f));
    s.box(.556f, 0, .008f, .02f, 1.28f, 1.74f, M_STEEL, c.scale(.8f));
    if (!s.fine) return;
    s.box(.553f, 0, .006f, .5f, .92f, .95f, M_STEEL, c.scale(.7f));
    s.box(.553f, 0, .003f, .14f, 1.0f, 1.2f, M_PLAIN, SHELL);
}
void lightPole(const Site& s) {  // with a framed board on it
    s.box(0, 0, .05f, .05f, -.2f, 4.9f, M_STEEL, Color(176, 178, 176));
    s.box(.05f, 0, .28f, .17f, 4.72f, 4.92f, M_STEEL, Color(150, 150, 146), true, true);
    s.box(.07f, 0, .04f, .66f, 1.95f, 3.85f, M_STEEL, CAGE, true, true);
    s.box(.112f, 0, .004f, .6f, 2.02f, 3.78f, M_PLAIN, Color(92, 86, 140));
}
void poles(const Site& s) {  // eight slim steel tubes in a ring
    for (int k = 0; k < 8; k++) {
        const float a = float(k) * PI / 4;
        const vec2 p(.42f * std::cos(a), .5f * std::sin(a));
        s.bar(s.P(p.x, p.y, -.2f), s.P(p.x, p.y, k % 3 ? 6.1f : 5.4f), .036f, .036f, s.fine ? 8 : 4, M_STEEL,
              Color(206, 208, 206), true);
        const float b = a + PI / 4;
        for (float z : {1.4f, 2.9f})
            s.bar(s.P(p.x, p.y, z), s.P(.42f * std::cos(b), .5f * std::sin(b), z), .014f, .014f, 5, M_STEEL,
                  Color(190, 192, 190));
    }
}
void framedBoard(const Site& s) {  // a board in a green frame on two legs
    for (int e = -1; e <= 1; e += 2) s.box(0, float(e) * .6f, .035f, .035f, -.2f, 2.1f, M_STEEL, CAGE.scale(.8f));
    s.box(0, 0, .035f, .64f, 2.02f, 2.12f, M_STEEL, CAGE.scale(.8f), true, true);
    s.box(0, 0, .035f, .6f, .38f, .46f, M_STEEL, CAGE.scale(.8f), true, true);
    s.box(0, 0, .02f, .57f, .46f, 2.02f, M_PLAIN, Color(44, 74, 62));
}
void bollard(const Site& s) {
    s.turned(0, 0, {{.05f, -.1f}, {.05f, .78f}, {.062f, .79f}, {.062f, .86f}, {.03f, .9f}, {.0f, .9f}}, s.fine ? 14 : 7,
             M_STEEL, Color(58, 60, 62));
}
void wasteContainer(const Site& s) {  // of 1100 litres, on wheels
    const Color c(44, 112, 62);
    s.loft(cut(.42f, .6f, .05f), .2f, cut(.52f, .68f, .06f), 1.12f, M_STEEL, c, false, true);
    s.loft(cut(.54f, .7f, .06f), 1.12f, cut(.54f, .7f, .06f), 1.2f, M_STEEL, c.scale(.85f), false, true);
    s.loft(cut(.54f, .7f, .06f), 1.2f, cut(.2f, .66f, .06f), 1.38f, M_STEEL, c.scale(1.1f), true);
    for (float x : {-.34f, .34f})
        for (float y : {-.5f, .5f})
            s.bar(s.P(x, y - .03f, .1f), s.P(x, y + .03f, .1f), .1f, .1f, 10, M_TRIM, HOSE, true);
    if (!s.fine) return;
    for (int k = -2; k <= 2; k++) s.box(.49f, float(k) * .26f, .03f, .02f, .35f, 1.08f, M_STEEL, c.scale(.9f));
    for (int e = -1; e <= 1; e += 2)
        s.bar(s.P(-.1f, float(e) * .7f, .95f), s.P(.1f, float(e) * .7f, .95f), .022f, .022f, 6, M_STEEL, c.scale(.7f),
              true);
}
void sunkenBins(
    const Site& s) {  // three containers under the ground: a plate in the lawn and the steel drums one feeds
    const Color steel(186, 190, 192), hole(24, 26, 28);
    s.box(0, 0, .95f, 2.35f, -.3f, .05f, M_CONCRETE, Color(170, 168, 162), true, true);
    for (int k = -1; k <= 1; k++) {
        const float y = float(k) * 1.55f;
        s.box(0, y, .72f, .7f, .05f, .062f, M_STEEL, Color(142, 146, 148), false, true);
        s.turned(0, y, {{.31f, .06f}, {.31f, .92f}, {.29f, 1.0f}, {.2f, 1.07f}, {.0f, 1.09f}}, s.fine ? 22 : 9, M_STEEL,
                 steel);
        if (!s.fine) continue;
        for (int e = 0; e < 6; e++) {  // the opening follows the drum
            const float a0 = -.62f + 1.24f * float(e) / 6, a1 = -.62f + 1.24f * float(e + 1) / 6, r = .314f;
            const float c0 = std::cos(a0) * r, s0 = std::sin(a0) * r, c1 = std::cos(a1) * r, s1 = std::sin(a1) * r;
            s.m.quad(s.P(c0, y + s0, .62f), s.P(c1, y + s1, .62f), s.P(c1, y + s1, .87f), s.P(c0, y + s0, .87f),
                     s.D(std::cos((a0 + a1) / 2), std::sin((a0 + a1) / 2)), M_PLAIN, hole, {0, 0}, {1, 1});
        }
        s.bar(s.P(.33f, y - .2f, .58f), s.P(.33f, y + .2f, .58f), .012f, .012f, 6, M_STEEL, steel.scale(.7f), true);
    }
}
void hospitalSign(const Site& s) {
    for (int e = -1; e <= 1; e += 2)
        s.bar(s.P(-.05f, float(e) * .7f, -.2f), s.P(-.05f, float(e) * .7f, 1.4f), .035f, .035f, 10, M_STEEL,
              Color(150, 152, 152), true);
    s.box(0, 0, .015f, .95f, .85f, 1.41f, M_STEEL, Color(236, 238, 238), true, true);
    s.box(.004f, 0, .015f, .925f, .872f, 1.388f, M_STEEL, Color(28, 72, 164));
    const float h = .2f, z = 1.05f;
    letters(s.m, "hospital", s.P(.021f, -.84f, z), s.D(0, 1), {0, 1, 0}, h, Color(240, 242, 242));
    s.box(.0205f, .5f, .001f, .17f, .95f, 1.31f, M_PLAIN, Color(240, 242, 242));
    s.box(.0225f, .5f, .001f, .15f, .97f, 1.29f, M_PLAIN, Color(28, 72, 164));
    letters(s.m, "H", s.P(.025f, .42f, z), s.D(0, 1), {0, 1, 0}, .2f, Color(240, 242, 242));
    const Color c(240, 242, 242);
    s.box(.0205f, .78f, .001f, .022f, .95f, 1.24f, M_PLAIN, c);
    for (int e = -1; e <= 1; e += 2)
        s.m.quad(s.P(.023f, .78f, 1.32f - .05f), s.P(.023f, .78f + float(e) * .1f, 1.2f - .03f),
                 s.P(.023f, .78f + float(e) * .1f, 1.2f + .02f), s.P(.023f, .78f, 1.32f), s.D(1, 0), M_PLAIN, c, {0, 0},
                 {1, 1});
}

}  // namespace

bool isStation(const Drawn& d) { return d.kind == "monument" && d.f->is("model", "filling station"); }

void meshStation(const World& w, const Drawn& d, Mesh& m, bool detail) {
    const Pumps p{w, Site(m, d.c, d.f->num("turn", 0), w.floorAt(d.c), detail), m, detail};
    p.roof();
    p.isle();
    p.big(5.3f);
    p.big(-5.2f);
    p.small(-1.8f);
    p.kiosk();
    p.pillars();
    p.floor();
}
// The lights under the roof, for the night: place and strength.
void stationLights(const World& w, const Drawn& d, std::vector<vec4>& out) {
    Mesh none;
    const Site s(none, d.c, d.f->num("turn", 0), w.floorAt(d.c), false);
    for (float u : {4.9f, 1.6f, -1.7f, -5.1f})
        for (float v : {-2.1f, 2.1f}) {
            const vec3 p = s.P(u, -v, LOW - .1f);
            out.push_back({p.x, p.y, p.z, 9.f});
        }
}

bool roadside(const Site& s, const std::string& model, const GeoFeature* f) {
    if (model == "price sign") priceSign(s);
    else if (model == "price pillar") pricePillar(s);
    else if (model == "banner") banner(s, Color(72, 66, 142));
    else if (model == "door canopy") doorCanopy(s, f ? f->num("width", 3) : 3, f ? f->num("height", 2.7f) : 2.7f);
    else if (model == "white parasol") whiteParasol(s);
    else if (model == "gas cage") gasCage(s);
    else if (model == "air column") airColumn(s);
    else if (model == "green board") greenBoard(s, f ? f->num("width", 2) : 2, f ? f->num("height", 2) : 2);
    else if (model == "clothes bank") clothesBank(s);
    else if (model == "light pole") lightPole(s);
    else if (model == "poles") poles(s);
    else if (model == "framed board") framedBoard(s);
    else if (model == "hospital sign") hospitalSign(s);
    else if (model == "bollard") bollard(s);
    else if (model == "waste container") wasteContainer(s);
    else if (model == "sunken bins") sunkenBins(s);
    else return false;
    return true;
}

}  // namespace vv
