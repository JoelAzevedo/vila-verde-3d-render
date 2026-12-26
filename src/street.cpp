// Small things that stand in the streets round the library and the courthouse: lanterns, signs, recycling containers,
// a booth, trees and hedges cut into shapes, the terrace of a cafe. Places come from data/traced.geojson; sizes were
// worked out from street-level pictures of 2024 and 2026. Names on signs are set in plain letters; nothing here is
// advertising.
#include <sstream>

#include "carve.h"
#include "facade.h"
#include "front.h"
#include "figures.h"
#include "text.h"

namespace vv {

// Letters of steel or stone on a plane: o is where the first one begins, `along` the way one reads.
float plainLetters(Mesh& m, const std::string& text, vec3 o, vec3 along, vec3 up, float h, Color c, float thick,
                   float gap) {
    static thread_local std::map<std::string, std::vector<Letter>> known;
    auto it = known.find(text);
    if (it == known.end()) it = known.emplace(text, letterShapes(text, "Inter-SemiBold-latin.ttf")).first;
    const vec3 N = normalize(cross(along, up));
    float more = 0;
    for (auto& l : it->second) {
        for (auto& p : l.shape) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            auto at = [&](vec2 a, float out) { return o + along * (a.x * h + more) + up * (a.y * h) + N * out; };
            for (int back = 0; back < (thick > 0 ? 2 : 1); back++) {
                const uint32_t f = uint32_t(m.v.size());
                for (vec2 a : v) m.vert(at(a, back ? -thick : 0.f), back ? -N : N, M_PLAIN, a.x, a.y, c);
                for (size_t i = 0; i + 2 < ix.size(); i += 3)
                    m.tri(f + ix[i], f + ix[back ? i + 2 : i + 1], f + ix[back ? i + 1 : i + 2]);
            }
            if (thick <= 0) continue;
            auto rim = [&](const Ring& r) {
                for (size_t i = 0; i < r.size(); i++) {
                    const vec3 a = at(r[i], 0), b = at(r[(i + 1) % r.size()], 0);
                    if (length(b - a) > 1e-5f) m.quad(a - N * thick, b - N * thick, b, a, M_PLAIN, c.scale(.8f));
                }
            };
            rim(p.outer);
            for (auto& q : p.holes) rim(q);
        }
        more += gap;
    }
    return it->second.empty() ? 0 : it->second.back().to * h + more;
}
// A ball of small flowers.
void flowerHead(Mesh& m, Rng& g, vec3 c, float r, Color col, bool detail) {
    const int n = detail ? 34 : 7;
    for (int k = 0; k < n; k++) {
        const float y = 1 - 1.55f * (float(k) + .5f) / float(n), a = float(k) * 2.4f, q = std::sqrt(1 - y * y);
        const vec3 e(q * std::cos(a), y, q * std::sin(a)), x = normalize(cross(e, vec3(.3f, 1, .2f))), z = cross(e, x);
        const float s = r * (detail ? .3f : .62f) * g.range(.85f, 1.15f), t = g.f() * 3;
        const vec3 u = (x * std::cos(t) + z * std::sin(t)) * s, v = (z * std::cos(t) - x * std::sin(t)) * s,
                   o = c + e * (r * g.range(.9f, 1.04f));
        m.quad(o - u * .55f - v, o + u - v * .55f, o + u * .55f + v, o - u + v * .55f, normalize(e + vec3(0, .35f, 0)),
               M_PLAIN, col.scale(g.range(.82f, 1.f)), {0, 0}, {1, 1});
    }
}
// Leaves cut into a block with rounded edges: half its size along x and y, from z0 to z1.
void clippedBlock(const Site& s, Rng& g, float cx, float cy, vec2 half, float z0, float z1, float hard, int tint,
                  Color core, float twigs) {
    const int A = s.fine ? 40 : 18, B = s.fine ? 12 : 7;
    const float e = 2 / hard;  // 1 is an ellipsoid, less makes it a box
    auto bend = [&](float v) { return (v < 0 ? -1.f : 1.f) * std::pow(std::fabs(v), e); };
    auto on = [&](float a, float b, float k) {
        const float c = std::pow(std::max(0.f, std::cos(b)), e);
        return s.P(cx + half.x * k * c * bend(std::cos(a)), cy + half.y * k * c * bend(std::sin(a)),
                   (z0 + z1) / 2 + (z1 - z0) / 2 * k * bend(std::sin(b)));
    };
    auto out = [&](float a, float b) {
        const vec3 p = on(a + .02f, b, 1) - on(a - .02f, b, 1), q = on(a, b + .02f, 1) - on(a, b - .02f, 1);
        vec3 n = cross(p, q);
        if (length(n) < 1e-9f) n = {0, b > 0 ? 1.f : -1.f, 0};
        n = normalize(n);
        return dot(n, on(a, b, 1) - on(a, b, .5f)) < 0 ? -n : n;
    };
    const uint32_t k0 = uint32_t(s.m.v.size());
    for (int j = 0; j <= B; j++)
        for (int i = 0; i <= A; i++) {
            const float a = 2 * PI * float(i) / float(A), b = PI * (float(j) / float(B) - .5f) * .998f;
            s.m.vert(on(a, b, .95f), out(a, b), M_HEDGE, a * (half.x + half.y) / 2, b * (z1 - z0) / 2, core);
        }
    const uint32_t w = uint32_t(A) + 1;
    const vec3 probe = cross(on(.1f, 0, 1) - on(0, 0, 1), on(0, .1f, 1) - on(0, 0, 1));
    const bool flip = dot(probe, on(0, 0, 1) - on(0, 0, .5f)) < 0;
    for (uint32_t j = 0; j < uint32_t(B); j++)
        for (uint32_t i = 0; i < uint32_t(A); i++) {
            const uint32_t q = k0 + j * w + i;
            if (flip) s.m.tri(q, q + w + 1, q + 1), s.m.tri(q, q + w, q + w + 1);
            else s.m.tri(q, q + 1, q + w + 1), s.m.tri(q, q + w + 1, q + w);
        }
    const float skin = 4 * (half.x + half.y) * (z1 - z0) + 8 * half.x * half.y;
    for (int n = int(skin * twigs * (s.fine ? 1.f : .12f)); n > 0; n--) {
        const float a = g.f() * 2 * PI, b = std::asin(g.range(-.98f, .98f));
        const vec3 p = on(a, b, g.range(.93f, 1.f));
        twig(s.m, g, p, out(a, b), (s.fine ? .15f : .3f) * g.range(.8f, 1.2f), tint,
             clampv(.72f + .24f * std::sin(b), .45f, 1.f));
    }
}

namespace {

const Color IRON_BLACK(32, 34, 35), POLE(120, 124, 126), PLATE(238, 240, 240), SIGN_BLUE(30, 84, 176);

Rng seeded(const Site& s) { return Rng(mix64(uint64_t(int64_t(s.c.x * 10)) << 20 ^ uint64_t(int64_t(s.c.y * 10)))); }
// A flat plate that looks along x: its outline is given in y (to the right) and height.
void plate(const Site& s, float x, const Ring& r, float thick, Mat mt, Color c) {
    const vec2 mid = centroid(r);
    for (int back = 0; back < 2; back++) {
        const float o = back ? x - thick : x;
        const vec3 N = s.D(back ? -1.f : 1.f, 0);
        const uint32_t k = s.m.vert(s.P(o, mid.x, mid.y), N, mt, mid.x, mid.y, back ? POLE.scale(1.2f) : c);
        for (vec2 p : r) s.m.vert(s.P(o, p.x, p.y), N, mt, p.x, p.y, back ? POLE.scale(1.2f) : c);
        const uint32_t n = uint32_t(r.size());
        for (uint32_t i = 0; i < n; i++) {
            const uint32_t a = k + 1 + i, b = k + 1 + (i + 1) % n;
            if (back) s.m.tri(k, a, b);
            else s.m.tri(k, b, a);
        }
    }
    for (size_t i = 0; i < r.size(); i++) {
        const vec2 a = r[i], b = r[(i + 1) % r.size()];
        s.m.quad(s.P(x - thick, b.x, b.y), s.P(x - thick, a.x, a.y), s.P(x, a.x, a.y), s.P(x, b.x, b.y), mt,
                 POLE.scale(1.2f));
    }
}
Ring oblong(float y, float z, float hy, float hz, float r) {  // with rounded corners
    Ring o;
    for (int k = 0; k < 4; k++)
        for (int i = 0; i <= 3; i++) {
            const float a = PI / 2 * (float(k) + float(i) / 3);
            const vec2 c(k == 0 || k == 3 ? hy - r : r - hy, k < 2 ? hz - r : r - hz);
            o.push_back(vec2(y, z) + c + vec2(std::cos(a), std::sin(a)) * r);
        }
    return o;
}
Ring regular(float y, float z, float r, int n, float turn = 0) {
    Ring o;
    for (int k = 0; k < n; k++) {
        const float a = turn + 2 * PI * float(k) / float(n);
        o.push_back({y + r * std::cos(a), z + r * std::sin(a)});
    }
    return o;
}
void pole(const Site& s, float h, float r = .03f, Color c = POLE) {
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, h), r, r, s.fine ? 10 : 5, M_STEEL, c, true);
}
void squareLantern(const Site& s) {  // four thin rods on a block of stone, a glazed lantern on top
    s.box(0, 0, .26f, .26f, -.2f, .4f, M_CONCRETE, Color(158, 152, 132));
    const float b = .4f;
    for (int k = 0; k < 4; k++) {
        const float a = PI / 4 + float(k) * PI / 2, c = std::cos(a), n = std::sin(a);
        s.bar(s.P(.1f * c, .1f * n, b + .32f), s.P(.085f * c, .085f * n, b + 3.1f), .014f, .013f, 6, M_STEEL,
              IRON_BLACK);
        s.bar(s.P(.085f * c, .085f * n, b + 3.1f), s.P(.13f * c, .13f * n, b + 3.32f), .013f, .013f, 6, M_STEEL,
              IRON_BLACK);
        vec3 last = s.P(.1f * c, .1f * n, b + .32f);  // each rod ends in a curl
        for (int i = 1; i <= (s.fine ? 9 : 4); i++) {
            const float t = float(i) / (s.fine ? 9.f : 4.f), w = PI * 1.35f * t, R = .15f * (1 - .45f * t);
            const vec3 p = s.P((.1f + .15f - R * std::cos(w)) * c, (.1f + .15f - R * std::cos(w)) * n,
                               b + .32f - .16f * std::sin(w * .75f) - .1f * t);
            s.bar(last, p, .014f, .013f, 6, M_STEEL, IRON_BLACK);
            last = p;
        }
    }
    for (float up : {b + .3f, b + .62f, b + 1.55f, b + 3.05f})
        s.turned(0, 0, {{.095f, up}, {.115f, up + .015f}, {.115f, up + .04f}, {.095f, up + .055f}}, 12, M_STEEL,
                 IRON_BLACK);
    const float z = b + 3.34f;
    s.box(0, 0, .13f, .13f, z - .05f, z, M_STEEL, IRON_BLACK, true, true);
    for (int k = 0; k < 4; k++) {
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, s.fine);
        const vec3 a = t.P(.12f, -.12f, z), c = t.P(.12f, .12f, z), d = t.P(.2f, .2f, z + .5f),
                   e = t.P(.2f, -.2f, z + .5f);
        t.m.quad(a, c, d, e, M_LAMP, Color(236, 234, 220));
        t.bar(a, e, .012f, .012f, 5, M_STEEL, IRON_BLACK);
        t.bar(e, d, .015f, .015f, 5, M_STEEL, IRON_BLACK);
        const vec3 f = t.P(.245f, -.245f, z + .5f), h = t.P(.245f, .245f, z + .5f), i = t.P(.1f, .1f, z + .68f),
                   j = t.P(.1f, -.1f, z + .68f);
        t.m.quad(f, h, i, j, M_STEEL, IRON_BLACK);
        t.m.quad(h, f, t.P(.2f, -.2f, z + .49f), t.P(.2f, .2f, z + .49f), M_STEEL, IRON_BLACK);
        t.m.quad(t.P(.1f, -.1f, z + .68f), t.P(.1f, .1f, z + .68f), t.P(.08f, .08f, z + .76f),
                 t.P(.08f, -.08f, z + .76f), M_STEEL, IRON_BLACK);
    }
    s.turned(
        0, 0,
        {{.11f, z + .76f}, {.06f, z + .82f}, {.03f, z + .86f}, {.045f, z + .91f}, {.02f, z + .96f}, {0, z + 1.02f}}, 12,
        M_STEEL, IRON_BLACK);
}
void busSign(const Site& s) {  // where a bus stops: a blue plate with a white field and a bus on it
    pole(s, 2.75f);
    const Color white(236, 238, 238), ink(24, 30, 40);
    plate(s, .04f, oblong(0, 2.42f, .26f, .32f, .03f), .012f, M_STEEL, SIGN_BLUE);
    auto patch = [&](float y0, float y1, float z0, float z1, float x, Color c) {
        s.m.quad(s.P(x, y0, z0), s.P(x, y1, z0), s.P(x, y1, z1), s.P(x, y0, z1), s.D(1, 0), M_PLAIN, c, {0, 0}, {1, 1});
    };
    patch(-.2f, .2f, 2.24f, 2.64f, .044f, white);
    patch(-.14f, .14f, 2.34f, 2.52f, .046f, ink);
    for (int k = 0; k < 3; k++)
        patch(-.12f + .083f * float(k), -.12f + .083f * float(k) + .068f, 2.43f, 2.5f, .048f, white);
    for (float y : {-.085f, .085f}) patch(y - .025f, y + .025f, 2.31f, 2.35f, .048f, ink);
}
void parkingSign(const Site& s, const std::string& text) {
    if (!text.empty()) {  // for some only: who may stop here stands in small letters under the P
        s.bar(s.P(0, 0, -.2f), s.P(0, 0, 2.3f), .03f, .03f, s.fine ? 12 : 6, M_STEEL, Color(44, 92, 78), true);
        plate(s, .04f, oblong(0, 2.02f, .32f, .33f, .02f), .012f, M_STEEL, PLATE);
        plate(s, .053f, oblong(0, 2.02f, .305f, .315f, .02f), .002f, M_PLAIN, SIGN_BLUE);
        plainLetters(s.m, "P", s.P(.057f, -.17f, 1.92f), s.D(0, 1), {0, 1, 0}, .34f, Color(206, 212, 168));
        if (!s.fine) return;
        std::istringstream rows(text);
        std::string row;
        for (float z = 1.84f; std::getline(rows, row, '|'); z -= .1f)
            plainLetters(s.m, row, s.P(.057f, -.11f, z), s.D(0, 1), {0, 1, 0}, .062f, PLATE);
        return;
    }
    pole(s, 2.72f);
    plate(s, .04f, oblong(0, 2.36f, .32f, .35f, .03f), .012f, M_STEEL, SIGN_BLUE);
    plainLetters(s.m, "P", s.P(.043f, -.16f, 2.13f), s.D(0, 1), {0, 1, 0}, .46f, PLATE);
    plate(s, .04f, oblong(0, 1.83f, .2f, .14f, .02f), .01f, M_STEEL, PLATE.scale(.96f));
    if (s.fine)
        for (int k = 0; k < 3; k++)
            s.box(.043f, 0, .001f, .13f - .03f * float(k & 1), 1.88f - .065f * float(k), 1.9f - .065f * float(k),
                  M_PLAIN, Color(70, 74, 78));
}
void zoneSign(const Site& s, bool ends) {  // where parking has to be paid for begins or ends
    const Color ink(34, 36, 40);
    pole(s, 2.95f, .032f);
    plate(s, .04f, oblong(0, 2.42f, .3f, .45f, .02f), .012f, M_STEEL, PLATE);
    if (!s.fine) return;
    Mesh none;
    const float w = plainLetters(none, "zona", {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, .15f, ink);
    plainLetters(s.m, "zona", s.P(.053f, -w / 2, 2.69f), s.D(0, 1), {0, 1, 0}, .15f, ink);
    plate(s, .052f, oblong(0, 2.38f, .19f, .19f, .01f), .002f, M_PLAIN, ends ? Color(150, 156, 162) : SIGN_BLUE);
    plainLetters(s.m, "P", s.P(.056f, -.09f, 2.26f), s.D(0, 1), {0, 1, 0}, .25f, PLATE);
    if (ends)
        for (int k = -2; k <= 2; k++) {
            const float q = .03f * float(k);
            plate(s, .057f, {{-.29f + q, 1.99f}, {-.278f + q, 1.99f}, {.29f + q, 2.85f}, {.278f + q, 2.85f}}, .001f,
                  M_PLAIN, ink);
        }
    else {
        s.box(.053f, 0, .001f, .22f, 2.07f, 2.09f, M_PLAIN, ink);
        s.box(.053f, 0, .001f, .17f, 2.02f, 2.04f, M_PLAIN, ink);
    }
}
void nameBoard(const Site& s, const std::string& name) {  // the name of a street on a post of bright steel
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, 2.62f), .052f, .052f, s.fine ? 14 : 7, M_ALLOY, Color(190, 192, 190), true);
    s.turned(0, 0, {{.075f, 0}, {.075f, .34f}, {.055f, .36f}}, 14, M_STEEL, Color(66, 68, 68));
    s.box(0, 0, .07f, .07f, 2.18f, 2.6f, M_STEEL, Color(70, 74, 74));
    const Color c(22, 104, 66);
    const float L = .98f, z = 2.4f, r = .16f;  // it is square at the post and round at its far end
    for (float turn : {0.f, 180.f}) {
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + turn, s.z, s.fine);
        const float way = turn > 0 ? -1.f : 1.f;
        Ring q = {{way * .06f, z + r}, {way * .06f, z - r}};
        for (int k = 0; k <= 10; k++) {
            const float a = -PI / 2 + PI * float(k) / 10;
            q.push_back({way * (L - r + r * std::cos(a)), z + r * std::sin(a)});
        }
        if (way > 0) std::reverse(q.begin(), q.end());
        plate(t, .012f, q, .012f, M_PLAIN, c);
        if (!s.fine) continue;
        std::vector<std::string> rows = {name};  // long names stand in two rows
        if (const size_t cut = name.find('|'); cut != std::string::npos)
            rows = {name.substr(0, cut), name.substr(cut + 1)};
        const float h = rows.size() > 1 ? .085f : .1f;
        for (size_t k = 0; k < rows.size(); k++) {
            Mesh none;
            const float w = plainLetters(none, rows[k], {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, PLATE), mid = way * .52f,
                        up = rows.size() > 1 ? (k ? -.115f : .025f) : -.035f;
            plainLetters(t.m, rows[k], t.P(.0145f, mid - w / 2, z + up), t.D(0, 1), {0, 1, 0}, h, PLATE);
        }
    }
}
void triangleSign(const Site& s) {  // ahead lies a hump in the street
    pole(s, 2.95f, .03f, Color(74, 96, 84));
    const float z = 2.42f;
    plate(s, .04f, regular(0, z, .52f, 3, PI / 2), .012f, M_STEEL, Color(196, 34, 36));
    plate(s, .046f, regular(0, z, .36f, 3, PI / 2), .004f, M_PLAIN, PLATE);
    Ring hump = {{-.17f, z - .11f}, {.17f, z - .11f}};
    for (int k = 0; k <= 8; k++) {
        const float t = float(k) / 8;
        hump.push_back({.17f - .34f * t, z - .085f + .1f * std::pow(std::sin(PI * t), 2.f)});
    }
    plate(s, .05f, hump, .002f, M_PLAIN, Color(22, 22, 24));
}
void stopSign(const Site& s, bool alone) {  // mostly with a second, round one below
    pole(s, 2.95f, .036f);
    plate(s, .045f, regular(0, 2.6f, .36f, 8, PI / 8), .012f, M_STEEL, PLATE);
    plate(s, .05f, regular(0, 2.6f, .335f, 8, PI / 8), .003f, M_PLAIN, Color(188, 30, 34));
    if (s.fine) plainLetters(s.m, "STOP", s.P(.054f, -.265f, 2.5f), s.D(0, 1), {0, 1, 0}, .2f, PLATE);
    if (alone) return;
    plate(s, .045f, regular(0, 1.9f, .3f, 24), .012f, M_STEEL, SIGN_BLUE);
    if (s.fine) {
        s.box(.049f, -.02f, .002f, .028f, 1.74f, 1.98f, M_PLAIN, PLATE);
        plate(s, .05f, {{.17f, 1.93f}, {.02f, 2.06f}, {.02f, 1.8f}}, .002f, M_PLAIN, PLATE);
    }
}
void drumBin(const Site& s) {  // a litter bin: a drum of painted steel that hangs between two posts
    const Color c(74, 92, 108), dark(24, 26, 28);
    for (float y : {-.31f, .31f}) s.bar(s.P(0, y, -.2f), s.P(0, y, .78f), .022f, .022f, 6, M_STEEL, c.scale(.8f), true);
    s.turned(0, 0,
             {{0, .2f}, {.22f, .2f}, {.265f, .8f}, {.28f, .81f}, {.28f, .85f}, {.25f, .85f}, {.24f, .5f}, {0, .5f}},
             s.fine ? 20 : 9, M_STEEL, c);
    s.box(0, 0, .16f, .16f, .5f, .52f, M_PLAIN, dark);
}
void wasteDrum(const Site& s) {  // feeds a container under the ground: a steel drum with a lid that slants to its front
    const Color steel(172, 176, 176), brown(74, 48, 38);
    s.box(-.05f, 0, .62f, .95f, -.2f, .19f, M_CONCRETE, Color(178, 172, 160), true, true);
    const int n = s.fine ? 24 : 10;
    const float r = .3f, foot = .19f;
    auto at = [&](float a, float z, float k = 1) { return s.P(std::cos(a) * r * k, std::sin(a) * r * k, z); };
    auto top = [&](float a) { return foot + .88f - .07f * std::cos(a); };
    for (int i = 0; i < n; i++) {
        const float a = 2 * PI * float(i) / float(n), b = 2 * PI * float(i + 1) / float(n), mid = (a + b) / 2;
        const bool door = std::fabs(std::remainder(mid - .9f, 2 * PI)) < .3f;
        s.m.quad(at(a, foot), at(b, foot), at(b, top(b)), at(a, top(a)), s.D(std::cos(mid), std::sin(mid)),
                 door ? M_PLAIN : M_STEEL, door ? brown : steel, {0, 0}, {.1f, .9f});
        s.m.quad(at(a, top(a) - .02f, 1.06f), at(b, top(b) - .02f, 1.06f), at(b, top(b) + .03f, 1.06f),
                 at(a, top(a) + .03f, 1.06f), s.D(std::cos(mid), std::sin(mid)), M_STEEL, steel.scale(1.08f), {0, 0},
                 {.1f, .05f});
        s.m.quad(at(a, top(a) + .03f, 1.06f), at(b, top(b) + .03f, 1.06f), s.P(0, 0, foot + .92f),
                 s.P(0, 0, foot + .92f), {0, 1, 0}, M_STEEL, steel.scale(1.12f), {0, 0}, {.1f, .1f});
    }
}
void arrowSign(const Site& s, const std::string& text) {  // a blue board that points to the left
    pole(s, 2.42f, .032f);
    auto arrow = [](float in) {
        return Ring{{-.76f + in * 1.4f, 2.18f},
                    {-.55f + in * .4f, 2.39f - in},
                    {.64f - in, 2.39f - in},
                    {.64f - in, 1.97f + in},
                    {-.55f + in * .4f, 1.97f + in}};
    };
    plate(s, .036f, arrow(0), .012f, M_STEEL, PLATE);
    plate(s, .049f, arrow(.025f), .003f, M_PLAIN, SIGN_BLUE);
    if (!s.fine) return;
    plate(s, .052f, {{-.64f, 2.18f}, {-.5f, 2.32f}, {-.43f, 2.32f}, {-.57f, 2.18f}, {-.43f, 2.04f}, {-.5f, 2.04f}},
          .002f, M_PLAIN, PLATE);
    if (!text.empty()) plainLetters(s.m, text, s.P(.054f, -.34f, 2.1f), s.D(0, 1), {0, 1, 0}, .2f, PLATE);
}
void noTurn(const Site& s) {
    pole(s, 2.9f, .03f);
    plate(s, .042f, regular(0, 2.5f, .34f, 28), .012f, M_STEEL, Color(196, 34, 36));
    plate(s, .047f, regular(0, 2.5f, .265f, 28), .003f, M_PLAIN, PLATE);
    const Color ink(22, 22, 24);
    s.box(.05f, -.07f, .002f, .026f, 2.34f, 2.58f, M_PLAIN, ink);
    s.box(.05f, .0f, .002f, .075f, 2.53f, 2.58f, M_PLAIN, ink);
    plate(s, .052f, {{.17f, 2.555f}, {.06f, 2.64f}, {.06f, 2.47f}}, .002f, M_PLAIN, ink);
    const float r = .27f, w = .025f, q = std::sqrt(.5f);
    plate(s, .054f,
          {{r * q + w * q, 2.5f + r * q - w * q},
           {r * q - w * q, 2.5f + r * q + w * q},
           {-r * q - w * q, 2.5f - r * q + w * q},
           {-r * q + w * q, 2.5f - r * q - w * q}},
          .002f, M_PLAIN, Color(196, 34, 36));
}
void greenBoards(const Site& s) {  // two boards that point the way
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, 2.75f), .055f, .05f, s.fine ? 14 : 7, M_STEEL, Color(150, 148, 138), true);
    s.turned(0, 0, {{.075f, 0}, {.075f, .3f}, {.055f, .32f}}, 14, M_STEEL, Color(66, 68, 68));
    const Color c(30, 104, 70);
    for (int k = 0; k < 2; k++) {
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + (k ? 62.f : 0.f), s.z, s.fine);
        const float z = k ? 2.25f : 2.6f;
        Ring r = oblong(.42f, z, .5f, .135f, .06f);
        plate(t, .045f, r, .03f, M_STEEL, c);
        if (!s.fine) continue;
        for (int i = 0; i < 2; i++)
            t.box(.047f, .5f, .001f, .28f - .06f * float(i), z + .03f - .075f * float(i), z + .055f - .075f * float(i),
                  M_PLAIN, Color(214, 220, 214));
        plate(t, .047f, {{.06f, z}, {.14f, z + .06f}, {.14f, z - .06f}}, .001f, M_PLAIN, Color(214, 220, 214));
    }
}
void booth(const Site& s) {  // closed, with a tent of a roof
    const Color c(72, 74, 78), top(132, 134, 134);
    const float h = 1.08f;
    s.box(0, 0, h + .02f, h + .02f, -.1f, .34f, M_CLOTH, Color(26, 27, 29));
    s.box(0, 0, h, h, .34f, 2.32f, M_STEEL, c);
    for (float a : {-h, h})
        for (float b : {-h, h}) s.box(a, b, .035f, .035f, 0, 2.36f, M_STEEL, c.scale(.6f));
    if (s.fine)
        for (int k = 0; k < 4; k++) {
            const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, true);
            t.box(h + .004f, 0, .004f, h - .08f, .95f, 2.2f, M_STEEL, c.scale(1.22f));
            t.box(h + .01f, 0, .004f, .012f, .4f, 2.26f, M_PLAIN, c.scale(.5f));
            t.box(h + .012f, 0, .01f, h - .05f, .9f, .94f, M_STEEL, c.scale(.7f));
        }
    const Ring e = cut(h + .1f, h + .1f, .06f), i = cut(.34f, .34f, .05f);
    s.solid(e, 2.3f, 2.38f, M_STEEL, Color(150, 44, 40), true, true);
    Ring last = e;
    float z = 2.38f;
    for (int k = 1; k <= 4; k++) {  // the cloth sags towards the cap
        const float t = float(k) / 4, q = std::pow(t, 1.6f);
        Ring r;
        for (size_t j = 0; j < e.size(); j++) r.push_back(mix(e[j], i[j], t));
        s.loft(last, z, r, 2.38f + .36f * q, M_CLOTH, top, k == 4);
        last = r;
        z = 2.38f + .36f * q;
    }
    s.solid(i, z, z + .07f, M_CLOTH, top.scale(1.1f));
}
void recycling(const Site& s, Color ring) {  // a white container with two round mouths on either long side
    const Color c(222, 222, 214);
    s.box(0, 0, .6f, .62f, -.05f, .09f, M_CONCRETE, c.scale(.9f));
    s.loft(cut(.56f, .58f, .06f), .09f, cut(.46f, .57f, .07f), 1.0f, M_CONCRETE, c, false);
    const int n = s.fine ? 14 : 7;
    for (int e = -1; e <= 1; e += 2) {  // two barrel vaults side by side
        const float y0 = float(e) * .285f;
        for (int k = 0; k < n; k++) {
            const float a = PI * float(k) / float(n), b = PI * float(k + 1) / float(n);
            auto p = [&](float x, float t) { return s.P(x, y0 + .285f * std::cos(t), 1.0f + .5f * std::sin(t)); };
            s.m.quad(p(.42f, a), p(.42f, b), p(-.42f, b), p(-.42f, a), M_CONCRETE, c);
            for (int f = -1; f <= 1; f += 2) {
                const float x = float(f) * .42f;
                const vec3 o = s.P(x, y0, 1.0f);
                const vec3 q = p(x, f > 0 ? b : a), r = p(x, f > 0 ? a : b);
                const uint32_t i = s.m.vert(o, s.D(float(f), 0), M_CONCRETE, 0, 0, c);
                s.m.vert(q, s.D(float(f), 0), M_CONCRETE, 0, 0, c);
                s.m.vert(r, s.D(float(f), 0), M_CONCRETE, 0, 0, c);
                s.m.tri(i, i + 1, i + 2);
            }
        }
        for (int f = -1; f <= 1; f += 2) {
            const Site t(s.m, s.at(float(f) * .425f, y0), std::atan2(s.f.x, s.f.y) * 180 / PI + (f > 0 ? 0.f : 180.f),
                         s.z, s.fine);
            const vec3 o = t.P(0, 0, 1.17f), N = t.D(1, 0);
            s.m.tube(o, o + N * .05f, .2f, .2f, s.fine ? 24 : 10, M_STEEL, ring, true);
            s.m.tube(o + N * .051f, o + N * .054f, .12f, .12f, s.fine ? 20 : 8, M_PLAIN, Color(20, 21, 22), true);
        }
    }
    for (int e = -1; e <= 1; e += 2) {
        const float y = float(e) * .575f;
        s.box(0, y, .15f, .012f, 1.02f, 1.24f, M_PLAIN, Color(40, 26, 24));
        if (s.fine)
            for (int k = -1; k <= 1; k += 2)
                s.bar(s.P(float(k) * .15f, y, .95f), s.P(0, y + float(e) * .006f, .3f), .016f, .016f, 5, M_CONCRETE,
                      c.scale(.8f));
    }
    s.bar(s.P(-.06f, 0, 1.48f), s.P(0, 0, 1.62f), .012f, .012f, 6, M_STEEL, Color(90, 80, 70));
    s.bar(s.P(.06f, 0, 1.48f), s.P(0, 0, 1.62f), .012f, .012f, 6, M_STEEL, Color(90, 80, 70));
}
void pickets(const Site& s, vec2 a, vec2 b, float h, Color c) {
    const float L = length(b - a);
    const vec2 d = (b - a) / L;
    const float heading = std::atan2((s.f * d.x + s.r * d.y).x, (s.f * d.x + s.r * d.y).y) * 180 / PI;
    const Site t(s.m, s.at(a.x, a.y), heading, s.z, s.fine);
    for (float z : {h * .28f, h * .74f})
        t.box(L / 2, -.012f, L / 2, .015f, z, z + .07f, M_WOOD, c.scale(.8f), true, true);
    const float step = s.fine ? .115f : .23f;
    for (float x = .05f; x < L; x += step) {
        const float w = step * .38f;
        t.solid({{x - w, .004f}, {x + w, .004f}, {x + w, .022f}, {x - w, .022f}}, .05f, h - .06f, M_WOOD, c, false);
        const vec3 p = t.P(x - w, .013f, h - .06f), q = t.P(x + w, .013f, h - .06f), r = t.P(x, .013f, h);
        const uint32_t k = t.m.vert(p, t.D(0, 1), M_WOOD, 0, 0, c);
        t.m.vert(q, t.D(0, 1), M_WOOD, 1, 0, c);
        t.m.vert(r, t.D(0, 1), M_WOOD, 0, 1, c);
        t.m.tri(k, k + 1, k + 2);
        t.m.tri(k, k + 2, k + 1);
    }
}
void tableWithChairs(const Site& s, float x, float y, float turn) {
    const Color alu(188, 190, 192);
    const Site t(s.m, s.at(x, y), std::atan2(s.f.x, s.f.y) * 180 / PI + turn, s.z, s.fine);
    t.bar(t.P(0, 0, .02f), t.P(0, 0, .7f), .03f, .03f, 8, M_ALLOY, alu);
    t.turned(0, 0, {{.24f, 0}, {.22f, .025f}, {.03f, .04f}}, 14, M_ALLOY, alu);
    t.turned(0, 0, {{.0f, .7f}, {.34f, .7f}, {.35f, .715f}, {.34f, .73f}, {0, .73f}}, s.fine ? 24 : 10, M_ALLOY, alu);
    for (int k = 0; k < 3; k++) {
        const float a = 25 + float(k) * 118;
        const vec2 p(std::cos(a * PI / 180) * .68f, std::sin(a * PI / 180) * .68f);
        const vec2 at = t.at(p.x, p.y), to = normalize(t.c - at);
        const Site c(s.m, at, std::atan2(to.x, to.y) * 180 / PI, s.z, s.fine);
        for (float u : {-.2f, .2f})
            for (float v : {-.2f, .2f})
                c.bar(c.P(u, v, 0), c.P(u * .9f, v * .95f, .44f), .012f, .012f, 5, M_ALLOY, alu);
        c.box(0, 0, .21f, .21f, .43f, .455f, M_ALLOY, alu.scale(.94f), true, true);
        for (float v : {-.2f, .2f})
            c.bar(c.P(-.19f, v, .44f), c.P(-.25f, v * .96f, .84f), .012f, .012f, 5, M_ALLOY, alu);
        for (float z : {.6f, .7f, .8f})
            c.box(-.2f - (z - .44f) * .13f, 0, .006f, .195f, z - .03f, z + .03f, M_ALLOY, alu);
    }
}
void cafeTerrace(const Site& s) {  // x across it, y along it; a light roof on posts behind a fence of pickets
    const float hx = 1.45f, hy = 2.75f, H = 2.55f;
    const Color wood(122, 78, 48), roof(196, 200, 202);
    s.box(0, 0, hx, hy, -.1f, .1f, M_WOOD, wood.scale(.9f));
    for (float x : {-hx + .06f, hx - .06f})
        for (float y : {-hy + .06f, 0.f, hy - .06f}) s.box(x, y, .05f, .05f, .1f, H, M_WOOD, wood);
    for (float x : {-hx + .06f, hx - .06f}) s.box(x, 0, .04f, hy, H - .16f, H, M_WOOD, wood, true, true);
    s.box(0, 0, hx + .1f, hy + .1f, H, H + .05f, M_STEEL, roof, true, true);
    s.box(0, 0, hx + .12f, hy + .12f, H - .05f, H, M_WOOD, wood.scale(.85f), false, false);
    pickets(s, {hx, -hy}, {hx, hy}, 1.12f, wood.scale(1.15f));
    pickets(s, {-hx, hy}, {-hx, -hy}, 1.12f, wood.scale(1.15f));
    pickets(s, {hx, hy}, {-hx, hy}, 1.12f, wood.scale(1.15f));
    pickets(s, {-hx, -hy}, {-hx + 1.1f, -hy}, 1.12f, wood.scale(1.15f));
    if (s.fine)
        for (float y : {-1.5f, .2f, 1.8f})
            tableWithChairs(Site(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI, s.z + .1f, true), 0, y, 40 * y);
}
void timberPlanter(const Site& s) {
    Rng g = seeded(s);
    const Color wood(134, 78, 44);
    for (float x : {-.62f, .62f}) s.box(x, 0, .03f, 1.7f, 0, .52f, M_WOOD, wood);
    for (float y : {-1.7f, 1.7f}) s.box(0, y, .65f, .03f, 0, .52f, M_WOOD, wood);
    s.box(0, 0, .6f, 1.68f, .3f, .44f, M_SOIL, Color(150, 126, 100));
    for (float x : {-.55f, .55f})
        for (float y : {-1.6f, 1.6f}) s.box(x, y, .045f, .045f, .5f, 1.72f, M_WOOD, wood.scale(.7f));
    for (float x : {-.55f, .55f}) s.box(x, 0, .035f, 1.75f, 1.7f, 1.8f, M_WOOD, wood.scale(.7f), true, true);
    for (int k = -3; k <= 3; k++)
        s.box(0, float(k) * .5f, .7f, .025f, 1.8f, 1.86f, M_WOOD, wood.scale(.75f), true, true);
    for (int k = 0; k < 5; k++)
        bush(s.m, g, s.P(g.range(-.2f, .2f), -1.3f + .65f * float(k), .4f), .36f, g.range(.6f, .95f), 15,
             s.fine ? 150 : 20, s.fine ? .22f : .45f);
}
void umbrellaTree(const Site& s) {
    Rng g = seeded(s);
    const Color bark(128, 112, 96);
    s.bar(s.P(0, 0, -.3f), s.P(.05f, .02f, 1.05f), .15f, .12f, 10, M_BARK, bark);
    for (int k = 0; k < 6; k++) {
        const float a = float(k) * PI / 3 + g.f() * .5f;
        s.bar(s.P(.05f, .02f, .95f), s.P(.75f * std::cos(a), 1.7f * std::sin(a), 1.75f), .08f, .035f, 6, M_BARK, bark);
    }
    clippedBlock(s, g, 0, 0, {1.25f, 2.45f}, 1.28f, 2.95f, 3.4f, 6, Color(74, 96, 60), 62);
}
void leafDrum(const Site& s) {  // as high as two men, cut round and flat
    Rng g = seeded(s);
    const Color core(196, 208, 112);
    s.turned(0, 0, {{1.28f, 0}, {1.34f, .5f}, {1.35f, 2.1f}, {1.26f, 2.38f}, {1.05f, 2.5f}, {0, 2.54f}},
             s.fine ? 36 : 16, M_HEDGE, core,
             [&](float a, float z) { return 1 + .02f * std::sin(a * 7 + z * 3) + .015f * std::sin(a * 13); });
    for (int n = s.fine ? 1500 : 150; n > 0; n--) {
        const float a = g.f() * 2 * PI, z = g.range(.05f, 2.9f);
        const bool top = z > 2.45f;
        const float r = top ? std::sqrt(g.f()) * 1.2f : 1.36f - (z > 2.1f ? (z - 2.1f) * .5f : 0.f);
        twig(s.m, g, s.P(r * std::cos(a), r * std::sin(a), top ? 2.52f : z),
             top ? vec3(0, 1, 0) : normalize(s.D(std::cos(a), std::sin(a), .15f)),
             (s.fine ? .13f : .3f) * g.range(.8f, 1.2f), 1, clampv(.6f + .16f * z, .5f, 1.f));
    }
}
void flowerBench(const Site& s) {  // a box of geraniums between two seats on legs of iron
    Rng g = seeded(s);
    const Color stone(206, 200, 186), iron(38, 40, 40), wood(120, 84, 56);
    s.box(0, 0, .34f, .62f, .12f, .56f, M_GRANITE, stone, true, true);
    s.box(0, 0, .22f, .4f, 0, .12f, M_GRANITE, stone.scale(.8f));
    s.box(0, 0, .28f, .56f, .5f, .565f, M_SOIL, Color(110, 90, 72));
    for (int k = 0; k < 7; k++) {
        const vec3 p = s.P(g.range(-.16f, .16f), -.45f + .15f * float(k), .52f);
        bush(s.m, g, p, .17f, g.range(.24f, .34f), 15, s.fine ? 60 : 12, s.fine ? .12f : .22f);
        for (int i = 0; i < 2; i++)
            flowerHead(s.m, g, p + vec3(g.range(-.1f, .1f), g.range(.26f, .36f), g.range(-.1f, .1f)), .055f,
                       Color(212, 40, 36), s.fine);
    }
    for (int e = -1; e <= 1; e += 2) {
        const float y = float(e) * 1.18f;
        for (int k = -1; k <= 1; k++) s.box(float(k) * .13f, y, .055f, .52f, .42f, .455f, M_WOOD, wood, true, true);
        for (float w : {-.38f, .38f}) {
            vec3 last = s.P(-.22f, y + w, 0);
            for (int i = 1; i <= 10; i++) {
                const float t = float(i) / 10;
                const vec3 p = s.P(-.22f + .44f * t, y + w, .4f * std::sin(PI * t) + .02f);
                s.bar(last, p, .016f, .016f, 6, M_STEEL, iron);
                last = p;
            }
            s.bar(s.P(-.18f, y + w, .41f), s.P(.18f, y + w, .41f), .014f, .014f, 6, M_STEEL, iron);
        }
    }
}
void twoStones(const Site& s) {  // blocks of white stone; one has the rim of an ear cut into it, in our own shape
    const Color c(228, 226, 218);
    const Site a(s.m, s.at(0, -.55f), std::atan2(s.f.x, s.f.y) * 180 / PI + 8, s.z, s.fine),
        b(s.m, s.at(.12f, .75f), std::atan2(s.f.x, s.f.y) * 180 / PI - 14, s.z, s.fine);
    a.loft(cut(.34f, .46f, .04f), -.1f, cut(.31f, .43f, .05f), 1.15f, M_GRANITE, c, true);
    b.loft(cut(.36f, .4f, .05f), -.1f, cut(.33f, .37f, .06f), .72f, M_GRANITE, c.scale(.97f), true);
    vec3 last = a.P(.34f, .1f, .3f);
    for (int k = 1; k <= (s.fine ? 22 : 9); k++) {
        const float t = float(k) / (s.fine ? 22.f : 9.f), w = lerp(-1.9f, 3.9f, t), r = .27f * (1 - .45f * t);
        const vec3 p =
            a.P(.335f - .02f * std::fabs(t - .5f), .02f + r * std::cos(w) * .74f, .62f + r * std::sin(w) * 1.15f);
        if (k > 1) a.bar(last, p, .042f, .042f, 8, M_GRANITE, c);
        last = p;
    }
}
// Professor Machado Vilela, whose name the library carries, in the dress of a doctor of Coimbra. The figure is our own
// (tools/make_figures.py): the real one gave the place, the height, the dress and what is written on the stone.
void gownedMan(const Site& s) {
    const Color c(236, 233, 224), bronze(116, 95, 66);
    s.solid(cut(.98f, .98f, .015f), -.25f, .14f, M_GRANITE, c.scale(.86f));
    s.solid(cut(.8f, .8f, .015f), .14f, .3f, M_GRANITE, c.scale(.93f));
    s.solid(cut(.61f, .61f, .012f), .3f, 1.98f, M_GRANITE, c);
    s.solid(cut(.49f, .49f, .012f), 1.98f, 2.19f, M_GRANITE, c.scale(1.02f));
    s.solid(cut(.4f, .47f, .01f), 2.19f, 2.27f, M_PLAIN, bronze.scale(.5f));
    if (s.fine) {
        const struct {
            const char* text;
            float up, size;
        } line[] = {{"PROFESSOR DOUTOR", 1.62f, .062f},
                    {"\u00c1LVARO DA COSTA", 1.47f, .078f},
                    {"MACHADO VILELA", 1.32f, .078f},
                    {"1871  1956", 1.17f, .062f}};
        for (auto& l : line) {
            Mesh none;
            const vec3 along = s.D(0, 1);
            const float wide = plainLetters(none, l.text, {}, along, {0, 1, 0}, l.size, c, 0, .012f);
            plainLetters(s.m, l.text, s.P(.622f, -wide / 2, l.up), along, {0, 1, 0}, l.size, bronze.scale(.62f), .012f,
                         .012f);
        }
    }
    const float k = 2.25f / 1.74f;
    meshFigure(
        s.m, "professor", s.fine, M_BRONZE, bronze, [&](vec3 p) { return s.P(p.z * k, -p.x * k, 2.26f + p.y * k); },
        [&](vec3 n) { return s.D(n.z, -n.x, n.y); });
}
// The volunteer fireman of the avenue, helmet on his head and axe over his shoulder, on a rough block of granite. A
// figure of our own again: place, size, dress and the first line on the stone are those of the real one.
void fireman(const Site& s) {
    const Color stone(178, 172, 160), bronze(98, 84, 64);
    const Ring foot = {{-.62f, -1.32f}, {.6f, -1.34f}, {.64f, .52f}, {.1f, .58f}, {-.6f, .55f}};
    const Ring head = {{-.55f, -1.25f}, {.54f, -1.28f}, {.57f, .45f}, {.06f, .5f}, {-.54f, .48f}};
    s.loft(foot, -.2f, foot, .12f, M_GRANITE, stone.scale(.92f));
    s.loft(foot, .12f, head, .66f, M_GRANITE, stone);
    Ring top = head;
    for (auto& p : top) p = p * .975f;
    s.loft(head, .66f, top, .71f, M_GRANITE, stone.scale(1.03f), true);
    if (s.fine)
        plainLetters(s.m, "AO BOMBEIRO VOLUNT\u00c1RIO", s.P(.605f, -1.18f, .5f), s.D(0, 1),
                     normalize(s.D(-.12f, 0, 1)), .075f, stone.scale(.55f), .004f, .008f);
    const float k = 1.86f / 1.74f;
    meshFigure(
        s.m, "fireman", s.fine, M_BRONZE, bronze, [&](vec3 p) { return s.P(p.z * k, p.x * k, .71f + p.y * k); },
        [&](vec3 n) { return s.D(n.z, n.x, n.y); });
}
void advertBoard(const Site& s) {  // an empty frame on a foot
    s.box(0, 0, .14f, .3f, -.1f, .32f, M_STEEL, Color(58, 60, 62));
    s.box(0, 0, .09f, .68f, .32f, 2.2f, M_STEEL, Color(70, 73, 75), true, true);
    for (int e = -1; e <= 1; e += 2) s.box(float(e) * .091f, 0, .003f, .6f, .42f, 2.1f, M_PLAIN, Color(206, 212, 210));
}
void ticketMachine(const Site& s) {
    const Color body(168, 173, 176), dark(48, 52, 56);
    s.box(0, 0, .2f, .23f, -.1f, .08f, M_CONCRETE, Color(150, 148, 142));
    s.box(0, 0, .17f, .2f, .08f, 1.5f, M_ALLOY, body);
    s.box(.02f, 0, .2f, .225f, 1.5f, 1.68f, M_ALLOY, body.scale(.92f), true, true);  // a wider head
    s.box(-.02f, 0, .12f, .17f, 1.68f, 1.71f, M_PLAIN, Color(28, 34, 52), true, true);
    s.box(.173f, 0, .003f, .17f, .62f, 1.42f, M_PLAIN, Color(196, 200, 202));
    if (s.fine) {
        s.box(.222f, 0, .002f, .19f, 1.53f, 1.65f, M_PLAIN, SIGN_BLUE);
        s.box(.178f, -.03f, .002f, .09f, 1.24f, 1.36f, M_PLAIN, Color(92, 108, 96));
        s.box(.178f, 0, .002f, .15f, 1.4f, 1.415f, M_PLAIN, SIGN_BLUE);
        for (int k = 0; k < 9; k++)
            s.box(.18f, -.075f + .045f * float(k % 3), .004f, .015f, 1.1f - .045f * float(k / 3),
                  1.13f - .045f * float(k / 3), M_PLAIN, dark);
        s.box(.18f, .1f, .004f, .025f, 1.02f, 1.18f, M_PLAIN, dark);
        s.box(.18f, .08f, .012f, .055f, .7f, .82f, M_PLAIN, dark.scale(.6f));
        s.box(.177f, -.08f, .001f, .06f, .68f, .92f, M_PLAIN, Color(236, 238, 236));
    }
    const Site t(s.m, s.at(-.1f, .55f), std::atan2(s.f.x, s.f.y) * 180 / PI, s.z, s.fine);
    pole(t, 2.6f);
    plate(t, .04f, oblong(0, 2.35f, .24f, .22f, .02f), .012f, M_STEEL, SIGN_BLUE);
    plainLetters(t.m, "P", t.P(.043f, -.11f, 2.2f), t.D(0, 1), {0, 1, 0}, .28f, PLATE);
}
void steelDrum(const Site& s, float big) {  // a waste bin sunk into the ground; the large ones stand on a dark lid
    if (big > 1.1f) {
        s.box(0, 0, .95f, .95f, -.1f, .15f, M_CONCRETE, Color(168, 166, 160));
        s.box(0, 0, .9f, .9f, .15f, .162f, M_METAL, Color(66, 68, 72));
    } else s.box(0, 0, .6f, .6f, -.1f, .06f, M_CONCRETE, Color(176, 172, 164));
    const float r = .33f * big, z = big > 1.1f ? .15f : 0, tall = big > 1.1f ? 1.16f : 1;
    s.turned(0, 0,
             {{r, z + .06f},
              {r, z + .92f * tall},
              {r + .02f, z + .94f * tall},
              {r + .02f, z + 1.0f * tall},
              {r * .6f, z + 1.06f * tall},
              {0, z + 1.07f * tall}},
             s.fine ? 28 : 12, M_STEEL, Color(170, 174, 176));
    s.box(r, 0, .02f, .16f, z + .66f, z + .84f, M_PLAIN, Color(30, 31, 33));
}

// ---------------------------------------------------------------- before the secondary school, in car parks and
// squares
void flagpole(const Site& s, float h) {
    const Color c(226, 228, 228);
    s.turned(0, 0,
             {{.11f, -.05f},
              {.11f, .03f},
              {.06f, .05f},
              {.055f, 1.2f},
              {.032f, h},
              {.05f, h + .02f},
              {.05f, h + .07f},
              {0, h + .1f}},
             s.fine ? 14 : 6, M_STEEL, c);
    if (!s.fine) return;
    s.bar(s.P(.075f, 0, 1.3f), s.P(.05f, 0, h - .15f), .004f, .004f, 4, M_CLOTH, Color(236, 236, 232));
    s.box(.07f, 0, .012f, .05f, 1.24f, 1.32f, M_STEEL, Color(170, 172, 172), true, true);
}
void mastLamp(const Site& s, float h, int heads) {  // a mast with lamps in a ring round its top
    const Color c(176, 180, 182), dark(70, 74, 78);
    s.box(0, 0, .2f, .2f, -.1f, .04f, M_STEEL, c.scale(.9f), true);
    s.turned(0, 0, {{.13f, .04f}, {.12f, h * .3f}, {.09f, h * .7f}, {.06f, h}, {0, h + .02f}}, s.fine ? 10 : 6, M_STEEL,
             c);
    for (int k = 0; k < heads; k++) {
        const Site a(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 360.f * float(k) / float(heads), s.z, s.fine);
        a.bar(a.P(.03f, 0, h - .12f), a.P(.62f, 0, h + .02f), .03f, .025f, 6, M_STEEL, c, true);
        a.loft({{.5f, -.17f}, {1.06f, -.14f}, {1.06f, .14f}, {.5f, .17f}}, h - .02f,
               {{.55f, -.12f}, {1.f, -.1f}, {1.f, .1f}, {.55f, .12f}}, h + .1f, M_STEEL, dark, true, true);
        a.box(.8f, 0, .17f, .1f, h - .035f, h - .018f, M_LAMP, Color(255, 244, 226), true, true);
    }
}
void saucerLamp(const Site& s) {  // a flat disc of light hangs beside the top of a slim post
    const Color c(150, 154, 150), dark(112, 116, 114);
    const int n = s.fine ? 12 : 6;
    s.turned(0, 0, {{.12f, -.1f}, {.12f, .9f}, {.075f, 1.f}, {.06f, 4.95f}, {0, 4.98f}}, n, M_STEEL, c);
    s.bar(s.P(0, 0, 4.72f), s.P(.36f, 0, 4.66f), .03f, .026f, 7, M_STEEL, c, true);
    s.turned(.42f, 0,
             {{0, 4.52f}, {.2f, 4.525f}, {.285f, 4.56f}, {.3f, 4.6f}, {.24f, 4.66f}, {.09f, 4.72f}, {0, 4.74f}},
             s.fine ? 26 : 10, M_STEEL, dark);
    s.turned(.42f, 0, {{0, 4.51f}, {.2f, 4.516f}}, s.fine ? 24 : 10, M_LAMP, Color(255, 244, 226));
}
void twinLamp(const Site& s) {  // two flat discs of light on either side of a slim dark post
    const Color c(132, 136, 138);
    const int n = s.fine ? 12 : 6;
    s.turned(0, 0, {{.1f, -.1f}, {.1f, .7f}, {.06f, .78f}, {.045f, 4.78f}, {0, 4.8f}}, n, M_STEEL, c);
    for (float way : {-1.f, 1.f}) {
        s.bar(s.P(0, 0, 4.62f), s.P(0, way * .42f, 4.7f), .024f, .02f, 7, M_STEEL, c, true);
        s.turned(0, way * .62f, {{0, 4.62f}, {.22f, 4.625f}, {.26f, 4.65f}, {.24f, 4.7f}, {.06f, 4.74f}, {0, 4.75f}},
                 s.fine ? 24 : 10, M_STEEL, c);
        s.turned(0, way * .62f, {{0, 4.61f}, {.2f, 4.614f}}, s.fine ? 22 : 10, M_LAMP, Color(255, 246, 232));
    }
}
void crossingLight(const Site& s) {  // a square mast whose lamp lights a crossing, with the sign of the crossing on it
    const Color c(74, 78, 80);
    s.box(0, 0, .14f, .14f, -.1f, .03f, M_STEEL, c.scale(.8f), true, true);
    s.box(0, 0, .055f, .055f, .03f, 4.15f, M_STEEL, c, true);
    s.box(0, .62f, .05f, .62f, 4.03f, 4.12f, M_STEEL, c, true, true);
    s.box(0, 1.34f, .11f, .24f, 4.02f, 4.1f, M_STEEL, c, true, true);
    s.box(0, 1.34f, .09f, .2f, 4.012f, 4.02f, M_LAMP, Color(255, 248, 236), true, true);
    plate(s, .075f, oblong(0, 2.62f, .31f, .31f, .02f), .012f, M_PLAIN, SIGN_BLUE);
    plate(s, .079f, {{-.25f, 2.4f}, {.25f, 2.4f}, {0, 2.86f}}, .002f, M_PLAIN, PLATE);
    if (!s.fine) return;
    const Color ink(20, 22, 26);
    plate(s, .083f, regular(.0f, 2.69f, .028f, 12), .002f, M_PLAIN, ink);
    plate(s, .083f, {{-.03f, 2.54f}, {.03f, 2.54f}, {.034f, 2.65f}, {-.026f, 2.65f}}, .002f, M_PLAIN, ink);
    plate(s, .083f, {{-.07f, 2.44f}, {-.045f, 2.44f}, {.012f, 2.55f}, {-.026f, 2.55f}}, .002f, M_PLAIN, ink);
    plate(s, .083f, {{.05f, 2.44f}, {.076f, 2.44f}, {.03f, 2.55f}, {-.004f, 2.55f}}, .002f, M_PLAIN, ink);
    for (int k = -2; k <= 2; k++) s.box(.0835f, .075f * float(k), .001f, .018f, 2.408f, 2.428f, M_PLAIN, ink);
}
void waySigns(const Site& s) {  // boards that point the way to a hotel and other places
    const Color ink(26, 28, 32);
    pole(s, 3.25f, .036f);
    plate(s, .05f, {{-.66f, 2.92f}, {-.48f, 2.72f}, {.6f, 2.72f}, {.6f, 3.12f}, {-.48f, 3.12f}}, .012f, M_PLAIN, PLATE);
    plate(s, .05f, oblong(-.32f, 2.38f, .3f, .26f, .01f), .012f, M_PLAIN, Color(222, 104, 48));
    plate(s, .05f, oblong(.31f, 2.38f, .3f, .26f, .01f), .012f, M_PLAIN, SIGN_BLUE);
    plate(s, .05f, oblong(0, 1.98f, .62f, .12f, .01f), .012f, M_PLAIN, Color(196, 40, 36));
    if (!s.fine) return;
    plainLetters(s.m, "APPACDM", s.P(.054f, -.42f, 2.84f), s.D(0, 1), {0, 1, 0}, .19f, ink);
    plainLetters(s.m, "Hotel", s.P(.054f, -.56f, 2.33f), s.D(0, 1), {0, 1, 0}, .17f, PLATE);
    for (float y : {.17f, .45f}) plate(s, .053f, oblong(y, 2.38f, .12f, .16f, .005f), .002f, M_PLAIN, PLATE);
    s.box(.055f, .17f, .001f, .085f, 2.33f, 2.36f, M_PLAIN, ink);  // a bed, a fork and a knife
    s.box(.055f, .095f, .001f, .01f, 2.3f, 2.43f, M_PLAIN, ink);
    s.box(.055f, .245f, .001f, .01f, 2.3f, 2.36f, M_PLAIN, ink);
    s.box(.055f, .13f, .001f, .025f, 2.36f, 2.39f, M_PLAIN, ink);
    for (float y : {.42f, .48f}) s.box(.055f, y, .001f, .009f, 2.27f, 2.49f, M_PLAIN, ink);
    s.box(.055f, .42f, .001f, .024f, 2.41f, 2.45f, M_PLAIN, ink);
}
// The glazed room of a restaurant before its house: a dark frame, panes between the posts, a glass parapet on the roof.
void glassTerrace(const Site& s, float length, float depth) {
    const Color iron(46, 50, 52), glass(168, 190, 190, 46);
    const float L = length / 2, D = depth / 2, lo = 2.78f, hi = 3.3f;
    const int n = std::max(2, int(length / 2.1f + .5f));
    s.box(0, 0, D - .05f, L - .05f, 0, .05f, M_WOOD, Color(92, 78, 64), true);
    s.box(0, 0, D - .04f, L - .04f, hi - .22f, hi - .1f, M_STEEL, iron.scale(.8f), true, true);
    for (float o : {-1.f, 1.f}) {
        s.box(o * D, 0, .07f, L + .07f, lo, hi, M_STEEL, iron, true, true);
        s.box(0, o * L, D, .07f, lo, hi, M_STEEL, iron, true, true);
    }
    auto pane = [&](vec2 a, vec2 b, float z0, float z1, bool frame) {
        const vec2 d = normalize(b - a);
        for (float o : {1.f, -1.f})
            s.m.quad(s.P(o > 0 ? a.x : b.x, o > 0 ? a.y : b.y, z0), s.P(o > 0 ? b.x : a.x, o > 0 ? b.y : a.y, z0),
                     s.P(o > 0 ? b.x : a.x, o > 0 ? b.y : a.y, z1), s.P(o > 0 ? a.x : b.x, o > 0 ? a.y : b.y, z1),
                     s.D(d.y * o, -d.x * o), M_RAIL, glass, {0, 0}, {vv::length(b - a), z1 - z0});
        if (!frame) return;
        for (float z : {z0, z1}) s.bar(s.P(a.x, a.y, z), s.P(b.x, b.y, z), .03f, .03f, 6, M_STEEL, iron);
    };
    for (int k = 0; k <= n; k++) {
        const float y = lerp(-L, L, float(k) / float(n));
        s.box(D, y, .06f, .06f, 0, lo, M_STEEL, iron, false);
        if (k == 0 || k == n) s.box(-D, y, .06f, .06f, 0, lo, M_STEEL, iron, false);
        if (k == n) break;
        pane({D, y}, {D, lerp(-L, L, float(k + 1) / float(n))}, .06f, lo, true);
    }
    for (float o : {-1.f, 1.f})
        pane(o < 0 ? vec2(-D, -L) : vec2(D, L), o < 0 ? vec2(D, -L) : vec2(-D, L), .06f, lo, true);
    const float e = .12f;  // the parapet
    pane({D - e, -L + e}, {D - e, L - e}, hi, hi + .92f, false);
    pane({-D + e, -L + e}, {D - e, -L + e}, hi, hi + .92f, false);
    pane({D - e, L - e}, {-D + e, L - e}, hi, hi + .92f, false);
    for (int k = 0; k < n; k++) {
        const float y = lerp(-L, L, (float(k) + .5f) / float(n));
        meshTable(s, 0, y, 90);
        s.bar(s.P(.2f, y, hi - .2f), s.P(.2f, y, 2.32f), .006f, .006f, 4, M_STEEL, iron);
        s.turned(.2f, y, {{.17f, 2.08f}, {.2f, 2.14f}, {.06f, 2.32f}, {0, 2.34f}}, s.fine ? 12 : 6, M_STEEL, iron);
        s.turned(.2f, y, {{0, 2.1f}, {.05f, 2.12f}, {.05f, 2.17f}, {0, 2.2f}}, 8, M_LAMP, Color(255, 236, 200));
    }
}
void hoops(const Site& s, float length) {  // hoops for bicycles, side by side on two rails
    const Color c(184, 188, 190);
    const int n = std::max(2, int(length / .36f + .5f));
    for (float x : {-.42f, .42f})
        s.bar(s.P(x, -length / 2 - .1f, .04f), s.P(x, length / 2 + .1f, .04f), .022f, .022f, 6, M_STEEL, c, true);
    for (int k = 0; k < n; k++) {
        const float y = -length / 2 + length * float(k) / float(n - 1);
        const int m = s.fine ? 10 : 4;
        vec3 was = s.P(-.42f, y, .04f);
        for (int i = 0; i <= m; i++) {
            const float a = PI * (1 - float(i) / float(m));
            const vec3 p = s.P(.3f * std::cos(a) + .02f, y, .5f + .28f * std::sin(a));
            s.bar(was, p, .016f, .016f, 6, M_STEEL, c), was = p;
        }
        s.bar(was, s.P(.42f, y, .04f), .016f, .016f, 6, M_STEEL, c);
    }
}
// A straight stair outside a house: one climbs towards its front, up to a landing. Rails of steel where the notes ask.
void flight(const Site& s, const GeoFeature* f) {
    auto num = [&](const char* k, float v) { return f ? f->num(k, v) : v; };
    const float W = num("width", 1.4f) / 2, H = num("rise", 1), land = num("landing", 0), below = num("below", .3f),
                z0 = num("up", 0);  // where it begins above the ground
    const int n = std::max(1, int(H / .172f + .5f));
    const float h = H / float(n), t = num("going", .29f * float(n)) / float(n), end = t * float(n);
    Color c(206, 200, 188), iron(178, 182, 184);
    if (f) isColour(f->get("colour"), c), isColour(f->get("ink"), iron);
    const Mat mt = f && f->is("look", "granite") ? M_GRANITE : M_CONCRETE;
    for (int k = 0; k < n; k++) {
        s.box(t * (float(k) + .5f), 0, t / 2, W, -below, z0 + h * float(k + 1), mt, c, true);
        if (s.fine)
            s.box(t * float(k) + .02f, 0, .035f, W + .012f, z0 + h * float(k + 1) - .03f, z0 + h * float(k + 1) + .002f,
                  mt, c.scale(1.03f));
    }
    if (land > 0) s.box(end + land / 2, 0, land / 2, W, -below, z0 + H, mt, c, true);
    const std::string &rail = f ? f->get("rail") : std::string(), &wall = f ? f->get("wall") : std::string();
    for (float side : {1.f, -1.f}) {  // the left hand of whoever climbs, then the right
        const char* name = side > 0 ? "left" : "right";
        if (wall == "both" || wall == name) {  // solid, its top runs parallel to the steps
            const float y0 = side * W, y1 = side * (W + .2f), up = num("wallup", .88f);
            const Color q = c.scale(1.04f);
            auto top = [&](float x) { return z0 + std::min(H, h * (x / t + .5f)) + up; };
            const float X[3] = {-.1f, end, end + land};
            for (int k = 0; k < (land > 0 ? 2 : 1); k++) {
                const float a = X[k], b = X[k + 1], za = top(a), zb = top(b);
                for (float y : {y0, y1}) {
                    const vec3 no = s.D(0, y == y0 ? -side : side), A = s.P(a, y, -below), B = s.P(b, y, -below),
                               C = s.P(b, y, zb), E = s.P(a, y, za);
                    if (dot(cross(B - A, C - A), no) > 0) s.m.quad(A, B, C, E, no, M_CONCRETE, q, {a, -below}, {b, zb});
                    else s.m.quad(B, A, E, C, no, M_CONCRETE, q, {b, -below}, {a, za});
                }
                const vec3 A = s.P(a, y0, za), B = s.P(b, y0, zb), C = s.P(b, y1, zb), E = s.P(a, y1, za);
                if (cross(B - A, C - A).y > 0) s.m.quad(A, B, C, E, mt, c);
                else s.m.quad(B, A, E, C, mt, c);
            }
            s.box(-.11f, (y0 + y1) / 2, .012f, .1f, -below, top(-.1f), M_CONCRETE, q);
        }
        if (rail != "both" && rail != name) continue;
        const float y = side * (W - .05f);
        auto at = [&](float x) { return z0 + std::min(H, h * (std::floor(x / t) + 1)); };
        for (float up : {.9f, .48f}) {
            s.bar(s.P(.1f, y, z0 + h + up), s.P(end, y, z0 + H + up), .022f, .022f, 6, M_STEEL, iron);
            if (land > 0)
                s.bar(s.P(end, y, z0 + H + up), s.P(end + land, y, z0 + H + up), .022f, .022f, 6, M_STEEL, iron);
        }
        for (float x = .1f; x < end + land + .01f;
             x += std::max(.6f, (end + land - .1f) / std::ceil((end + land) / 1.25f)))
            s.bar(s.P(x, y, x < end ? at(x) - .05f : z0 + H - .05f),
                  s.P(x, y, z0 + (x < end ? lerp(h, H, x / end) : H) + .9f), .02f, .02f, 6, M_STEEL, iron);
    }
}
// Steps down to a basement under the pavement: walls, a kerb round the opening, and a railing on every side but the one
// where one goes in. The place of the model is the middle of the first edge, x runs down the steps, y to the left.
// `line` is the outline of the opening from the right end of that edge round to its left end; a "pit" of the same
// outline opens the ground.
void stairwell(const Site& s, const GeoFeature* f) {
    auto num = [&](const char* k, float v) { return f ? f->num(k, v) : v; };
    const float deep = num("depth", 2.7f), run = num("going", 4.2f), pave = num("up", .13f), kerb = pave + .09f;
    std::vector<vec2> line;
    for (auto& w : words(f ? f->get("line") : "0,-.7 5.6,-.7 5.6,.7 0,.7", ' '))
        if (vec2 p; std::sscanf(w.c_str(), "%f,%f", &p.x, &p.y) == 2) line.push_back(p);
    if (line.size() < 4) return;
    Color c(196, 190, 176), iron(126, 112, 96), top(140, 84, 62);
    if (f) isColour(f->get("colour"), c), isColour(f->get("ink"), iron), isColour(f->get("top"), top);
    const float lo = line.front().y, hi = line.back().y, mid = (lo + hi) / 2, half = (hi - lo) / 2;
    const int n = std::max(2, int(deep / .18f + .5f));
    const float rise = deep / float(n), t = run / float(n - 1);
    for (int k = 0; k + 1 < n; k++)
        s.box(t * (float(k) + .5f), mid, t / 2, half, pave - deep - .1f, pave - rise * float(k + 1), M_CONCRETE,
              c.scale(k & 1 ? .8f : .84f), true);
    float far = 0;
    for (vec2 p : line) far = std::max(far, p.x);
    s.box((run + far) / 2, mid, (far - run) / 2, half, pave - deep - .1f, pave - deep, M_CONCRETE, c.scale(.78f), true);
    auto face = [&](vec2 a, vec2 b, float za, float zb, vec2 out, Mat mt, Color q) {
        const vec3 no = s.D(out.x, out.y), A = s.P(a.x, a.y, za), B = s.P(b.x, b.y, za), C = s.P(b.x, b.y, zb),
                   E = s.P(a.x, a.y, zb);
        const float L = length(b - a);
        if (dot(cross(B - A, C - A), no) > 0) s.m.quad(A, B, C, E, no, mt, q, {0, za}, {L, zb});
        else s.m.quad(B, A, E, C, no, mt, q, {0, za}, {L, zb});
    };
    auto lid = [&](vec2 a, vec2 b, vec2 d, vec2 e, float z) {
        const vec3 A = s.P(a.x, a.y, z), B = s.P(b.x, b.y, z), C = s.P(d.x, d.y, z), E = s.P(e.x, e.y, z);
        if (cross(B - A, C - A).y > 0) s.m.quad(A, B, C, E, M_CONCRETE, c);
        else s.m.quad(B, A, E, C, M_CONCRETE, c);
    };
    const float W = .17f;
    std::vector<vec2> rim;  // the outer edge of the kerb
    for (size_t i = 0; i < line.size(); i++) {
        const vec2 a = i ? normalize(line[i] - line[i - 1]) : normalize(line[1] - line[0]),
                   b = i + 1 < line.size() ? normalize(line[i + 1] - line[i]) : a, x = perpR(a), y = perpR(b);
        rim.push_back(line[i] + (x + y) * (W / std::max(.25f, 1 + dot(x, y))));
    }
    const float H = num("height", .95f);
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const vec2 a = line[i], b = line[i + 1], out = perpR(normalize(b - a)), ra = mix(a, rim[i], .5f),
                   rb = mix(b, rim[i + 1], .5f);
        face(a, b, pave - deep - .1f, kerb, -out, M_CONCRETE, c.withA(190));
        face(rim[i], rim[i + 1], pave - .2f, kerb, out, M_CONCRETE, c);
        lid(a, b, rim[i + 1], rim[i], kerb);
        const vec3 A = s.P(ra.x, ra.y, kerb), B = s.P(rb.x, rb.y, kerb), up(0, 1, 0);
        const float L = length(rb - ra);
        if (!s.fine) {
            s.m.quad(A, B, B + up * H, A + up * H, s.D(out.x, out.y), M_RAIL, iron.withA(R_BARS), {0, 0}, {L, H});
            continue;
        }
        s.bar(A + up * H, B + up * H, .021f, .021f, 6, M_STEEL, top);
        for (float z : {H - .16f, .1f}) s.bar(A + up * z, B + up * z, .013f, .013f, 5, M_STEEL, iron);
        const int bars = std::max(1, int(L / .125f + .5f));
        for (int k = 0; k <= bars; k++) {
            const vec3 p = mix(A, B, float(k) / float(bars));
            const bool post = k % 12 == 0 || k == bars;
            s.bar(p, p + up * H, post ? .017f : .007f, post ? .017f : .007f, post ? 6 : 4, M_STEEL, iron);
        }
    }
    const float wall = hi - .004f;  // a hand rail along the left wall, two doors at its end
    s.bar(s.P(.15f, hi - .07f, pave + .82f), s.P(run, hi - .07f, pave - deep + .9f), .02f, .02f, 6, M_STEEL,
          Color(118, 120, 122));
    for (float x : {run + .55f, run + 1.6f})
        if (x + .45f < far) {
            s.box(x, wall, .5f, .02f, pave - deep, pave - deep + 2.12f, M_PLAIN, Color(92, 90, 86));
            s.box(x, wall - .02f, .43f, .02f, pave - deep, pave - deep + 2.05f, M_STEEL, Color(66, 70, 72));
        }
    if (const float sheet = num("banner", 0); sheet > 0) {  // a plain sheet tied to the railing
        const float y = hi + W / 2 - .03f;
        const vec3 A = s.P(.12f, y, kerb + .02f), B = s.P(sheet, y, kerb + .02f), up(0, H - .02f, 0);
        s.m.quad(A, B, B + up, A + up, s.D(0, -1), M_CLOTH, Color(240, 239, 236), {0, 0}, {sheet, H});
        s.m.quad(B, A, A + up, B + up, s.D(0, 1), M_CLOTH, Color(226, 225, 222), {0, 0}, {sheet, H});
    }
}
void steelBollard(const Site& s, float h) {
    s.turned(0, 0, {{.075f, -.1f}, {.075f, .02f}, {.052f, .03f}, {.052f, h - .02f}, {.045f, h}, {0, h}},
             s.fine ? 14 : 6, M_ALLOY, Color(190, 194, 196));
}
void plate(const Site& s, const GeoFeature* f) {  // an upright panel with a word on it
    const float w = f ? f->num("width", 1.4f) : 1.4f, h = f ? f->num("height", 1.8f) : 1.8f,
                up = f ? f->num("up", .5f) : .5f;
    Color c(110, 60, 48), ink(214, 208, 200);
    if (f) isColour(f->get("colour"), c), isColour(f->get("ink"), ink);
    const bool bare = f && f->is("colour", "none");  // letters fixed to a wall
    if (!bare) s.box(-.04f, 0, .04f, w / 2, up, up + h, M_CONCRETE, c, true, true);
    if (up > .1f && up < 1.5f && !bare) s.box(-.06f, 0, .05f, w / 2, -.2f, up, M_CONCRETE, Color(150, 150, 146), false);
    const std::string word = f ? f->get("text") : "";
    if (word.empty() || !s.fine) return;
    Mesh none;
    const float size = f->num("size", .32f),
                wide = plainLetters(none, word, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, size, WHITE);
    plainLetters(s.m, word, s.P(.004f, -wide / 2, up + h * f->num("at", .5f) - size / 2), s.D(0, 1), {0, 1, 0}, size,
                 ink, .012f, 0);
}

}  // namespace

bool streetThing(const Site& s, const std::string& model, const GeoFeature* f) {
    if (model == "square lantern") squareLantern(s);
    else if (model == "flagpole") flagpole(s, f ? f->num("height", 8) : 8);
    else if (model == "mast lamp") mastLamp(s, f ? f->num("height", 9.5f) : 9.5f, f ? int(f->num("heads", 5)) : 5);
    else if (model == "saucer lamp") saucerLamp(s);
    else if (model == "twin lamp") twinLamp(s);
    else if (model == "crossing light") crossingLight(s);
    else if (model == "way signs") waySigns(s);
    else if (model == "glass terrace") glassTerrace(s, f ? f->num("length", 8) : 8, f ? f->num("depth", 3.4f) : 3.4f);
    else if (model == "hoops") hoops(s, f ? f->num("length", 2.4f) : 2.4f);
    else if (model == "steel bollard") steelBollard(s, f ? f->num("height", .9f) : .9f);
    else if (model == "plate") plate(s, f);
    else if (model == "flight") flight(s, f);
    else if (model == "stairwell") stairwell(s, f);
    else if (model == "parking sign") parkingSign(s, f ? f->get("text") : "");
    else if (model == "zone sign") zoneSign(s, f && f->is("end", "1"));
    else if (model == "name board") nameBoard(s, f ? f->get("text") : "");
    else if (model == "bus sign") busSign(s);
    else if (model == "hump sign") triangleSign(s);
    else if (model == "stop sign") stopSign(s, f && f->is("alone", "1"));
    else if (model == "waste drum") wasteDrum(s);
    else if (model == "drum bin") drumBin(s);
    else if (model == "arrow sign") arrowSign(s, f ? f->get("text") : "");
    else if (model == "no turn") noTurn(s);
    else if (model == "green boards") greenBoards(s);
    else if (model == "booth") booth(s);
    else if (model == "recycling")
        recycling(s, f && f->is("colour", "yellow") ? Color(222, 170, 40)
                     : f && f->is("colour", "blue") ? Color(44, 96, 176)
                                                    : Color(52, 140, 74));
    else if (model == "cafe terrace") cafeTerrace(s);
    else if (model == "timber planter") timberPlanter(s);
    else if (model == "umbrella tree") umbrellaTree(s);
    else if (model == "leaf drum") leafDrum(s);
    else if (model == "two stones") twoStones(s);
    else if (model == "flower bench") flowerBench(s);
    else if (model == "gowned man") gownedMan(s);
    else if (model == "fireman") fireman(s);
    else if (model == "advert board") advertBoard(s);
    else if (model == "ticket machine") ticketMachine(s);
    else if (model == "steel drum") steelDrum(s, f ? f->num("size", 1) : 1);
    else return kerbside(s, model, f);
    return true;
}
// Level ground held up by walls, at a height above the sea that the notes give: the pavement before a row of shops on a
// slope, say.
void platform(const World& w, const Drawn& d, Mesh& m) {
    Ring r = d.r;
    makeCCW(r);
    float low = 1e9f;
    for (vec2 p : r) low = std::min(low, w.ter.at(p));
    const float top = d.f->num("top", low + .3f);
    Color c(206, 200, 188), side(196, 190, 178);
    isColour(d.f->get("tint"), c), isColour(d.f->get("edge"), side);
    const std::string& look = d.f->get("look");
    const Mat mt = look == "setts" ? M_SETT : look == "cubes" ? M_CUBES : look == "slabs" ? M_PAVER : M_CONCRETE;
    walls(m, r, low - .5f, top, d.f->is("edges", "granite") ? M_GRANITE : M_CONCRETE, side);
    Ring v;
    std::vector<uint32_t> ix;
    Poly q;
    q.outer = r;
    triangulate(q, v, ix);
    const uint32_t k = uint32_t(m.v.size());
    for (vec2 p : v) m.vert(toWorld(p, top), {0, 1, 0}, mt, p.x, p.y, c);
    for (uint32_t i : ix) m.i.push_back(k + i);
    const Color iron(178, 182, 184);
    for (auto& w : words(d.f->get("rail"), ' ')) {  // rails of steel tube along these edges
        const size_t i = size_t(std::atoi(w.c_str())) % r.size();
        const Wall e(r[i], r[(i + 1) % r.size()]);
        for (float up : {.9f, .48f})
            m.tube(e.P(.04f, top + up, -.05f), e.P(e.L - .04f, top + up, -.05f), .022f, .022f, 6, M_STEEL, iron);
        const int n = std::max(1, int(e.L / 1.3f + .5f));
        for (int q = 0; q <= n; q++) {
            const float u = lerp(.04f, e.L - .04f, float(q) / float(n));
            m.tube(e.P(u, top - .05f, -.05f), e.P(u, top + .9f, -.05f), .02f, .02f, 6, M_STEEL, iron);
        }
    }
}
// Tables for the terrace of the pavilion, see pavilion.cpp.
void meshTable(const Site& s, float x, float y, float turn) { tableWithChairs(s, x, y, turn); }

}  // namespace vv
