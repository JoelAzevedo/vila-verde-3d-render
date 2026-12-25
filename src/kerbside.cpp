// What stands between the houses of Praca da Republica and its streets: the decks and awnings of two pastry shops,
// yuccas, the sign at the mouth of a one-way street, an old granite post under the planes. Sizes were worked out from
// street pictures of May 2024 and June 2022. Signs carry no names.
#include "carve.h"
#include "facade.h"
#include "front.h"
#include "text.h"

namespace vv {
namespace {

const Color IRON(38, 40, 42), POLE(120, 124, 126), CHAIR(232, 233, 230);

// Stiff leaves like swords round a short trunk.
void yucca(const Site& s, float x, float y, float up, float r) {
    Rng g(mix64(uint64_t(int64_t(s.at(x, y).x * 50)) << 20 ^ uint64_t(int64_t(s.at(x, y).y * 50))));
    const vec3 foot = s.P(x, y, up), head = s.P(x, y, up + r * .5f);
    s.bar(foot, head, .045f, .04f, s.fine ? 8 : 4, M_BARK, Color(150, 132, 108));
    const int n = s.fine ? 74 : 20;
    for (int k = 0; k < n; k++) {
        const float t = (float(k) + .5f) / float(n), q = float(k) * 2.4f + g.range(-.2f, .2f),
                    rise = lerp(1.35f, -.35f, t) + g.range(-.12f, .12f), l = r * g.range(.85f, 1.12f),
                    wd = (s.fine ? .02f : .04f) * g.range(.85f, 1.15f);
        const vec3 dir(std::cos(q) * std::cos(rise), std::sin(rise), std::sin(q) * std::cos(rise)),
            side = normalize(vec3(-std::sin(q), 0, std::cos(q))) * wd, up_ = normalize(cross(side, dir));
        const vec3 a = head + dir * .03f + vec3(0, .12f * (1 - t), 0), b = a + dir * (l * .5f),
                   c = a + dir * l - vec3(0, l * .1f * (1 - std::fabs(std::sin(rise))), 0);
        const Color green = mix(Color(74, 100, 52), Color(126, 142, 74), g.f());
        const vec3 N = up_.y < 0 ? -up_ : up_;
        s.m.quad(a - side * .7f, a + side * .7f, b + side, b - side, N, M_PLAIN, green.scale(.8f), {0, 0}, {1, 1});
        s.m.quad(b - side, b + side, c + side * .08f, c - side * .08f, N, M_PLAIN, green, {0, 0}, {1, 1});
    }
}
// A tapering trough of grey concrete with a yucca in it.
void trough(const Site& s, float x, float y, float up, float half, float h, float r) {
    const Color c(158, 156, 150);
    auto square = [&](float q) { return Ring{{x - q, y - q}, {x + q, y - q}, {x + q, y + q}, {x - q, y + q}}; };
    s.loft(square(half * .82f), up, square(half), up + h, M_CONCRETE, c);
    s.loft(square(half), up + h, square(half - .035f), up + h, M_CONCRETE, c);
    s.loft(square(half - .035f), up + h, square(half - .04f), up + h - .06f, M_CONCRETE, c.scale(.8f));
    s.box(x, y, half - .04f, half - .04f, up + h - .08f, up + h - .06f, M_SOIL, Color(150, 128, 104));
    yucca(s, x, y, up + h - .06f, r);
}
// A square table and chairs of white plastic with round backs.
void whiteSet(const Site& s, float x, float y, float up, float turn, int seats, Color top = CHAIR,
              Color chair = CHAIR) {
    const Site t(s.m, s.at(x, y), std::atan2(s.f.x, s.f.y) * 180 / PI + turn, s.z + up, s.fine);
    t.box(0, 0, .36f, .36f, .705f, .73f, M_PLAIN, top, true, true);
    for (float u : {-.3f, .3f})
        for (float v : {-.3f, .3f})
            t.bar(t.P(u * 1.05f, v * 1.05f, 0), t.P(u, v, .71f), .017f, .02f, 5, M_PLAIN, chair);
    for (int k = 0; k < seats; k++) {
        const float a = float(k) * PI / 2 + .12f * float(k % 3);
        const vec2 p(std::cos(a) * .66f, std::sin(a) * .66f);
        const vec2 at = t.at(p.x, p.y), to = normalize(t.c - at);
        const Site c(s.m, at, std::atan2(to.x, to.y) * 180 / PI, t.z, s.fine);
        for (float u : {-.2f, .19f})
            for (float v : {-.21f, .21f})
                c.bar(c.P(u * 1.08f, v * 1.08f, 0), c.P(u, v, .43f), .014f, .018f, 5, M_PLAIN, chair);
        c.box(0, 0, .22f, .22f, .425f, .445f, M_PLAIN, chair, true, true);
        const int n = s.fine ? 9 : 4;  // the back and both arms are one bent sheet
        for (int i = 0; i < n; i++) {
            const float b0 = PI / 2 + PI * float(i) / float(n), b1 = PI / 2 + PI * float(i + 1) / float(n);
            auto on = [&](float b) { return vec2(.24f * std::cos(b), .25f * std::sin(b)); };
            auto top = [&](float b) { return .64f + .17f * std::max(0.f, -std::cos(b)); };
            const vec2 p0 = on(b0), p1 = on(b1);
            const float lo = .52f;
            for (int back = 0; back < 2; back++) {
                const vec2 u = back ? p1 : p0, v = back ? p0 : p1;
                const float zu = top(back ? b1 : b0), zv = top(back ? b0 : b1);
                s.m.quad(c.P(u.x, u.y, lo), c.P(v.x, v.y, lo), c.P(v.x, v.y, zv), c.P(u.x, u.y, zu), M_PLAIN, chair);
            }
        }
        if (s.fine)
            for (int i = 1; i < 4; i++) {
                const float b = PI / 2 + PI * float(i) / 4;
                c.bar(c.P(.215f * std::cos(b), .22f * std::sin(b), .44f),
                      c.P(.24f * std::cos(b), .25f * std::sin(b), .54f), .012f, .012f, 4, M_PLAIN, chair);
            }
    }
}
// The deck lies on the parking strip, as high as the pavement behind it: posts and slack ropes towards the lane, an
// awning on slim posts over its inner half. x runs to the lane.
void ropeTerrace(const Site& s, float along, float depth) {
    const float L = along / 2, D = depth / 2, up = .13f, H = 1.02f;
    const Color wood(84, 66, 52);
    s.box(0, 0, D - .02f, L - .02f, -.12f, up - .024f, M_WOOD, wood.scale(.6f));
    const float plank = s.fine ? .145f : .58f;
    for (float x = -D; x < D - .01f; x += plank)
        s.box(x + plank / 2 - .004f, 0, plank / 2 - .004f, L, up - .024f, up, M_WOOD,
              wood.scale(.94f + .1f * hash2(int(x * 100), 3, 7)));
    // posts along the lane and at both ends
    std::vector<vec2> p = {{-D + .5f, L - .05f}, {D - .06f, L - .05f}};
    const int n = std::max(2, int(along / 1.15f + .5f));
    for (int k = 1; k <= n; k++) p.push_back({D - .06f, lerp(L - .05f, -L + .05f, float(k) / float(n))});
    p.push_back({-D + .5f, -L + .05f});
    for (size_t k = 0; k < p.size(); k++) {
        s.box(p[k].x, p[k].y, .032f, .032f, up, up + H, M_STEEL, IRON, true);
        if (!k) continue;
        for (float z : {.93f, .52f}) {  // two ropes
            const int m = s.fine ? 8 : 3;
            const vec3 a = s.P(p[k - 1].x, p[k - 1].y, up + z), b = s.P(p[k].x, p[k].y, up + z);
            const float sag = .07f * length(p[k] - p[k - 1]);
            auto at = [&](int i) {
                const float t = float(i) / float(m);
                return mix(a, b, t) - vec3(0, sag * 4 * t * (1 - t), 0);
            };
            for (int i = 0; i < m; i++) s.bar(at(i), at(i + 1), .011f, .011f, 5, M_PLAIN, Color(120, 134, 150));
        }
    }
    // the awning
    const float cx = -D - .5f, hx = 1.2f, hy = L + .1f, z = 2.42f;
    const Color cloth(150, 140, 130), frame(74, 66, 60);
    for (float x : {cx - hx + .08f, cx + hx - .08f})
        for (float y : {-hy + .1f, hy - .1f}) s.box(x, y, .035f, .035f, .02f, z, M_STEEL, frame, false);
    for (float x : {-1.f, 1.f}) s.box(cx + x * hx, 0, .04f, hy + .04f, z, z + .13f, M_STEEL, frame, true, true);
    for (float y : {-1.f, 1.f}) s.box(cx, y * hy, hx, .04f, z, z + .13f, M_STEEL, frame, true, true);
    s.box(cx, 0, hx - .03f, hy - .03f, z + .08f, z + .1f, M_PLAIN, cloth, true, true);
    const int m = s.fine ? 24 : 8;  // its edge hangs down in soft folds
    for (int k = 0; k < m; k++) {
        const float y0 = lerp(-hy, hy, float(k) / float(m)), y1 = lerp(-hy, hy, float(k + 1) / float(m));
        auto drop = [&](float y) { return z - .17f - .03f * std::sin(y * 7); };
        for (int back = 0; back < 2; back++) {
            const float u = back ? y1 : y0, v = back ? y0 : y1, x = cx + hx + .045f;
            s.m.quad(s.P(x, u, drop(u)), s.P(x, v, drop(v)), s.P(x, v, z + .06f), s.P(x, u, z + .06f), M_PLAIN,
                     cloth.scale(1.12f));
        }
    }
    trough(s, D - .45f, L - .42f, up, .27f, .56f, .62f);
    trough(s, D - .4f, -L + .4f, up, .25f, .5f, .55f);
    whiteSet(s, -.1f, -.95f, up, 8, 4);
    whiteSet(s, -.35f, .75f, up, -14, 3);
    whiteSet(s, -D - .95f, .1f, .0f, 4, 3);
}
void noEntry(const Site& s) {
    s.bar(s.P(0, 0, -.2f), s.P(0, 0, 2.75f), .03f, .03f, s.fine ? 10 : 5, M_STEEL, POLE, true);
    const int n = s.fine ? 32 : 14;
    auto face = [&](float x, float r, float z, Color c, bool back) {
        const uint32_t k = s.m.vert(s.P(x, 0, z), s.D(back ? -1.f : 1.f, 0), M_STEEL, 0, 0, c);
        for (int i = 0; i <= n; i++) {
            const float a = 2 * PI * float(i) / float(n);
            s.m.vert(s.P(x, r * std::cos(a), z + r * std::sin(a)), s.D(back ? -1.f : 1.f, 0), M_STEEL, 0, 0, c);
        }
        for (uint32_t i = 1; i <= uint32_t(n); i++) back ? s.m.tri(k, k + i + 1, k + i) : s.m.tri(k, k + i, k + i + 1);
    };
    const float z = 2.42f, r = .3f;
    face(.05f, r, z, Color(236, 238, 238), false);
    face(.052f, r - .018f, z, Color(190, 28, 34), false);
    face(.036f, r, z, POLE.scale(1.2f), true);
    s.m.quad(s.P(.055f, -.22f, z - .05f), s.P(.055f, .22f, z - .05f), s.P(.055f, .22f, z + .05f),
             s.P(.055f, -.22f, z + .05f), s.D(1, 0), M_STEEL, Color(240, 242, 242), {0, 0}, {1, 1});
}
// The awning of a pastry shop that runs round its corner on a frame of steel. `ring` gives its outline in metres to the
// east and to the north of its place, side by side; `house` counts the sides that stand against the walls, `posts`
// those on legs, `sheets` those closed with clear plastic between the legs, and before them stands a railing of planks.
void cornerAwning(const Site& s, const GeoFeature* f) {
    if (!f) return;
    std::vector<vec2> q, o;
    for (auto& w : words(f->get("ring"), ' '))
        if (const auto v = words(w, ','); v.size() > 1)
            q.push_back({std::strtof(v[1].c_str(), nullptr), -std::strtof(v[0].c_str(), nullptr)});
    const size_t n = q.size();
    if (n < 3) return;
    const float z = f->num("top", 2.72f), drop = f->num("drop", .34f);
    const Color frame(72, 74, 76), cloth(233, 232, 226);
    Color ink(188, 52, 48);
    isColour(f->get("ink"), ink);
    auto has = [&](const char* k, size_t i) {
        for (auto& w : words(f->get(k), ','))
            if (!w.empty() && size_t(std::atoi(w.c_str())) == i) return true;
        return false;
    };
    Poly p;
    p.outer = q;
    const bool ccw = signedArea(q) > 0;
    makeCCW(p.outer);
    Ring v;
    std::vector<uint32_t> ix;
    triangulate(p, v, ix);
    for (int side = 0; side < 2; side++) {  // the cloth from above and from below
        const uint32_t k = uint32_t(s.m.v.size());
        const vec3 N(0, side ? -1.f : 1.f, 0);
        for (vec2 a : v)
            s.m.vert(s.P(a.x, a.y, z + (side ? .02f : .06f)), N, M_CLOTH, a.x, a.y, side ? cloth.scale(.86f) : cloth);
        for (size_t i = 0; i + 2 < ix.size(); i += 3) {
            const bool turn = (cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0) != (side == 1);
            s.m.tri(k + ix[i], k + ix[turn ? i + 2 : i + 1], k + ix[turn ? i + 1 : i + 2]);
        }
    }
    const float post = f->num("step", 2.4f);
    for (size_t i = 0; i < n; i++) {
        const vec2 a = q[i], b = q[(i + 1) % n], d = normalize(b - a), out = ccw ? perpR(d) : perpL(d);
        const float L = length(b - a);
        s.bar(s.P(a.x, a.y, z), s.P(b.x, b.y, z), .035f, .035f, 6, M_STEEL, frame);
        if (has("house", i)) continue;
        // the edge hangs down, a little wavy
        const int k = s.fine ? std::max(2, int(L / .28f)) : 1;
        for (int j = 0; j < k; j++) {
            const vec2 u = a + (b - a) * (float(j) / float(k)) + out * .04f,
                       w = a + (b - a) * (float(j + 1) / float(k)) + out * .04f;
            const float hu = z - drop - .025f * std::sin(float(j) * 1.9f),
                        hw = z - drop - .025f * std::sin(float(j + 1) * 1.9f);
            for (int back = 0; back < 2; back++) {
                const vec2 e = back ? w : u, g = back ? u : w;
                const float he = back ? hw : hu, hg = back ? hu : hw;
                s.m.quad(s.P(e.x, e.y, he), s.P(g.x, g.y, hg), s.P(g.x, g.y, z + .06f), s.P(e.x, e.y, z + .06f),
                         M_CLOTH, back ? cloth.scale(.85f) : cloth);
            }
        }
        for (auto& t : words(f->get("words"), '|')) {
            const size_t c = t.find(':');
            if (!s.fine || c == std::string::npos || size_t(std::atoi(t.c_str())) != i) continue;
            const std::string say = t.substr(c + 1);
            Mesh none;
            const float h = f->num("size", .17f),
                        wide = plainLetters(none, say, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, ink);
            const vec2 from = ccw ? a : b, along = ccw ? d : d * -1.f,
                       at = from + along * ((L - wide) / 2) + out * .05f;
            plainLetters(s.m, say, s.P(at.x, at.y, z - drop * .5f - h / 2 + .02f), s.D(along.x, along.y), {0, 1, 0}, h,
                         ink, .004f, 0);
        }
        if (!has("posts", i)) continue;
        const int m = std::max(1, int(L / post + .5f));
        for (int j = 0; j <= m; j++) {
            const vec2 c = a + (b - a) * (float(j) / float(m));
            s.box(c.x, c.y, .045f, .045f, -.1f, z, M_STEEL, frame, false);
        }
        if (!has("sheets", i)) continue;
        for (int back = 0; back < 2; back++) {
            const vec2 e = back ? b : a, g = back ? a : b;
            const vec3 N = s.D(out.x * (back ? -1.f : 1.f), out.y * (back ? -1.f : 1.f));
            s.m.quad(s.P(e.x, e.y, .14f), s.P(g.x, g.y, .14f), s.P(g.x, g.y, .86f), s.P(e.x, e.y, .86f), M_CLOTH,
                     Color(44, 45, 47));
            s.m.quad(s.P(e.x, e.y, .9f), s.P(g.x, g.y, .9f), s.P(g.x, g.y, z - .3f), s.P(e.x, e.y, z - .3f), N, M_RAIL,
                     Color(176, 182, 178, 46), {0, 0}, {L, z - 1.2f});
        }
        s.bar(s.P(a.x, a.y, .88f), s.P(b.x, b.y, .88f), .022f, .022f, 5, M_PLAIN, Color(214, 214, 210));
        const Color wood(122, 76, 52);
        const int r = std::max(1, int(L / 1.5f + .5f));
        for (int j = 0; j <= r; j++) {
            const vec2 c = a + (b - a) * (float(j) / float(r)) + out * .2f;
            s.box(c.x, c.y, .045f, .045f, -.1f, 1, M_WOOD, wood, true);
        }
        for (float h : {.28f, .58f, .88f})
            for (int back = 0; back < 2; back++) {
                const vec2 e = (back ? b : a) + out * (back ? .16f : .24f),
                           g = (back ? a : b) + out * (back ? .16f : .24f);
                s.m.quad(s.P(e.x, e.y, h), s.P(g.x, g.y, h), s.P(g.x, g.y, h + .1f), s.P(e.x, e.y, h + .1f), M_WOOD,
                         wood);
                if (!back)
                    s.m.quad(s.P(a.x + out.x * .24f, a.y + out.y * .24f, h + .1f),
                             s.P(b.x + out.x * .24f, b.y + out.y * .24f, h + .1f),
                             s.P(b.x + out.x * .16f, b.y + out.y * .16f, h + .1f),
                             s.P(a.x + out.x * .16f, a.y + out.y * .16f, h + .1f), M_WOOD, wood.scale(1.1f));
            }
    }
    Color top(172, 62, 52);
    isColour(f->get("tables_colour"), top);
    for (auto& w : words(f->get("tables"), ' '))
        if (const auto t = words(w, ','); t.size() > 3)
            whiteSet(s, std::strtof(t[1].c_str(), nullptr), -std::strtof(t[0].c_str(), nullptr), 0,
                     std::strtof(t[2].c_str(), nullptr), std::atoi(t[3].c_str()), top);
}
// Tables with chairs on the pavement: `tables="x,y,turn,seats ..."`, x along the wall, y towards the street.
void tableSets(const Site& s, const GeoFeature* f) {
    if (!f) return;
    Color top(232, 232, 228), chair = CHAIR;
    isColour(f->get("tables_colour"), top), isColour(f->get("chairs_colour"), chair);
    for (auto& w : words(f->get("tables"), ' '))
        if (const auto t = words(w, ','); t.size() > 3)
            whiteSet(s, std::strtof(t[1].c_str(), nullptr), -std::strtof(t[0].c_str(), nullptr), 0,
                     std::strtof(t[2].c_str(), nullptr), std::atoi(t[3].c_str()), top, chair);
}
// A round post of granite with a square slab on it, as high as a man's chest.
void stonePost(const Site& s, float h) {
    const Color c(196, 184, 166);
    s.box(0, 0, .25f, .25f, -.25f, .1f, M_GRANITE, c.scale(.94f));
    s.turned(0, 0, {{.215f, .1f}, {.21f, .2f}, {.195f, h - .16f}, {.2f, h - .12f}}, s.fine ? 24 : 10, M_GRANITE, c);
    s.box(0, 0, .24f, .24f, h - .12f, h, M_GRANITE, c.scale(1.04f), true, true);
}

}  // namespace

bool kerbside(const Site& s, const std::string& model, const GeoFeature* f) {
    auto num = [&](const char* key, float usual) { return f ? f->num(key, usual) : usual; };
    if (model == "rope terrace") ropeTerrace(s, num("length", 4.7f), num("depth", 2.1f));
    else if (model == "corner awning") cornerAwning(s, f);
    else if (model == "tables") tableSets(s, f);
    else if (model == "no entry") noEntry(s);
    else if (model == "stone post") stonePost(s, num("height", 1.5f));
    else if (model == "yucca") trough(s, 0, 0, 0, num("width", .5f) / 2, num("height", .5f), num("size", .55f));
    else if (model == "timber post")
        s.box(0, 0, .075f, .075f, -.2f, num("height", 1.05f), M_WOOD, Color(142, 120, 96), true);
    else return false;
    return true;
}

}  // namespace vv
