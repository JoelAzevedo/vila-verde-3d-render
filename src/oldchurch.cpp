// The old church of Sao Paio, on its terrace among the vines south-east of the centre: a front of big irregular blocks
// under a gable of round tiles, a tower with one bell, a lower chancel and a sacristy. The front was read from street
// pictures of May 2024 taken from two places in the lane, the outline and the roofs from the aerial photo of 2025. The
// sides that no picture shows are left plain.
#include <functional>
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
const vec2 FRONT(398.5f, -682.9f);  // the middle of the front, at the foot
constexpr float HEADING = 255.6f, HALF = 3.1f, NAVE = 17.9f, END = 22.5f, NARROW = 2.4f, EAVE = 5.36f, LOW = 4.2f;
constexpr float TOWER = 3.8f, WIDE = 1.5f;  // the axis of the tower beside that of the church, half its width
const Color STONE(190, 181, 163), PALE(202, 194, 177), OLD(142, 135, 121), MORTAR(128, 120, 104), GREEN(24, 74, 56),
    TILE(184, 100, 72), RUST(58, 54, 50);

Ring arched(float y0, float y1, float z0, float spring, float rise,
            int n = 14) {  // against the clock from the lower left
    Ring q = {{y0, z0}, {y1, z0}};
    const float mid = (y0 + y1) / 2, r = (y1 - y0) / 2;
    for (int k = 0; k <= n; k++) {
        const float a = PI * float(k) / float(n);
        q.push_back({mid + r * std::cos(a), spring + rise * std::sin(a)});
    }
    return q;
}
Paths without(const Ring& a, const std::vector<Ring>& holes) {
    Paths h;
    for (Ring q : holes) {
        makeCCW(q);
        h.push_back(toPath(q));
    }
    return h.empty() ? Paths{toPath(a)} : subtract({toPath(a)}, h);
}
Ring block(float y0, float y1, float z0, float z1) { return {{y0, z0}, {y1, z0}, {y1, z1}, {y0, z1}}; }
// A wall that looks out of the frame s, its face at x = 0, y counted to the right.
void wall(const Site& s, const Ring& q, const std::vector<Ring>& holes, Rng& g, float deep = .3f, Color c = STONE) {
    static const std::vector<float> rows = {.28f, .82f,  1.22f, 1.74f, 2.45f, 2.96f, 3.42f,
                                            3.9f, 4.36f, 4.86f, 5.3f,  5.74f, 6.2f};
    masonry(s, without(q, holes), -deep, 0, rows, 1.05f, c, g, .34f, MORTAR, false);
}
// What frames an opening: a band of stone round it.
void frame(const Site& s, const Ring& in, float w, float x0, float x1, Color c, bool foot) {
    // the first two corners are the foot of the opening
    Ring q;
    const vec2 mid = centroid(in);
    const size_t n = in.size();
    for (size_t k = 1; k <= n; k++) q.push_back(in[k % n]);
    for (size_t k = n; k >= 1; k--) {
        vec2 p = in[k % n];
        p.x += (p.x > mid.x ? 1.f : -1.f) * w *
               std::min(1.f, std::fabs(p.x - mid.x) / std::max(.01f, std::fabs(in[1].x - mid.x)));
        if (k % n > 1)
            p.y += w * std::min(1.f, 1.25f - std::fabs(p.x - mid.x) / std::max(.01f, std::fabs(in[1].x - mid.x) + w));
        q.push_back(p);
    }
    if (foot) stoneSlab(s, block(in[0].x - w, in[1].x + w, in[0].y - w, in[0].y), x0, x1, c, .01f, false);
    stoneSlab(s, q, x0, x1, c, 0, false);
}
void tilesAlong(const Site& s, const std::vector<vec2>& line, float x0, float x1, float dz) {  // a verge of round tiles
    for (size_t k = 0; k + 1 < line.size(); k++) {
        const vec2 a = line[k], b = line[k + 1];
        const float L = length(b - a);
        const int n = std::max(1, int(L / .17f + .5f));
        for (int i = 0; i < n; i++) {
            const vec2 p = mix(a, b, (float(i) + .5f) / float(n));
            const Color c = TILE.scale(.8f + .34f * hash2(i, int(k), int(a.x * 9 + 70)));
            s.bar(s.P(x0, p.x, p.y + dz), s.P(x1, p.x, p.y + dz), .078f, .07f, 8, M_PLASTER, c, true);
        }
    }
}
void roof(const Site& s, float x0, float x1, float half, float eave, float over) {
    gableRoof(s.m, s.at((x0 + x1) / 2, 0), s.f, std::fabs(x1 - x0) / 2, half, 0, over, s.z + eave, .47f, TILE, PALE,
              STONE, M_GRANITE);
}
void pinnacle(const Site& s, float x, float y, float up, float size, Color c) {
    const float k = size;
    const std::vector<vec2> line = {{.2f, 0},     {.2f, .13f},  {.09f, .15f}, {.075f, .24f},
                                    {.17f, .33f}, {.18f, .37f}, {.1f, .66f},  {.012f, .98f}};
    for (size_t i = 0; i + 1 < line.size(); i++) {
        auto r = [&](float h) {
            return Ring{{x - h * k, y - h * k}, {x + h * k, y - h * k}, {x + h * k, y + h * k}, {x - h * k, y + h * k}};
        };
        s.loft(r(line[i].x), up + line[i].y * k, r(line[i + 1].x), up + line[i + 1].y * k, M_GRANITE, c,
               i + 2 == line.size());
    }
}

void front(const Site& s, Rng& g) {
    const Ring gate = block(-.7f, .7f, -.02f, 2.45f), light = arched(-.49f, .43f, 4.24f, 5.3f, .13f);
    // the line under the gable: level at the ends, then a hollow curve up to the ridge
    const std::vector<vec2> half = {{3.42f, 5.38f}, {2.86f, 5.38f}, {2.42f, 5.43f}, {2.05f, 5.55f},
                                    {1.6f, 5.77f},  {1.05f, 6.09f}, {.5f, 6.4f},    {0, 6.65f}};
    Ring q = {{-HALF, -.4f}, {HALF, -.4f}};
    for (const vec2& p : half) q.push_back({std::min(p.x, HALF), p.y});
    for (size_t k = half.size() - 1; k-- > 0;) q.push_back({-std::min(half[k].x, HALF), half[k].y});
    q.erase(std::unique(q.begin(), q.end(), [](vec2 a, vec2 b) { return length(a - b) < .01f; }), q.end());
    std::vector<Ring> holes = {gate, light, block(-1.1f, 1.1f, 2.45f, 2.98f), block(-.86f, .78f, 3.7f, 4.24f), {}};
    Ring round = light;  // the frame of the window belongs to it
    for (vec2& p : round) p = {p.x < 0 ? p.x - .27f : p.x + .27f, p.y > 5 ? p.y + .27f : p.y};
    holes[4] = round;
    wall(s, q, holes, g);
    stoneSlab(s, block(-1.095f, 1.095f, 2.455f, 2.975f), -.3f, .004f, PALE.scale(.95f), .014f, false);  // the lintel
    stoneSlab(s, block(-.855f, .775f, 3.705f, 4.235f), -.3f, .012f, PALE.scale(.92f), .014f, false);
    // window: frame with a curved brow, deep reveal, a grid of iron
    frame(s, light, .26f, -.34f, .03f, PALE, false);
    {
        Ring brow;
        const Ring o = arched(-.86f, .8f, 5.42f, 5.5f, .3f, 12), i = arched(-.8f, .74f, 5.42f, 5.47f, .2f, 12);
        for (size_t k = 2; k < o.size(); k++) brow.push_back(o[k]);
        for (size_t k = i.size(); k-- > 2;) brow.push_back(i[k]);
        stoneSlab(s, brow, -.05f, .11f, PALE.scale(.96f), 0, false);
    }
    stoneSlab(s, light, -.32f, -.3f, Color(24, 30, 36), 0, false);
    const Color iron(24, 52, 46);
    for (int k = 0; k <= 5; k++) {
        const float y = lerp(-.47f, .41f, float(k) / 5);
        s.bar(s.P(-.16f, y, 4.24f),
              s.P(-.16f, y, 5.31f + .12f * std::sqrt(std::max(0.f, 1 - std::pow((y + .03f) / .46f, 2.f)))), .012f,
              .012f, 6, M_STEEL, iron);
    }
    for (int k = 0; k <= 5; k++)
        s.bar(s.P(-.16f, -.49f, 4.3f + .2f * float(k)), s.P(-.16f, .43f, 4.3f + .2f * float(k)), .012f, .012f, 6,
              M_STEEL, iron);
    // the door: two leaves with raised panels, the upper ones round
    s.box(-.2f, 0, .1f, .72f, -.3f, .03f, M_GRANITE, PALE.scale(.8f), true);
    for (float o : {-1.f, 1.f}) {
        s.box(-.17f, o * .35f, .03f, .345f, .03f, 2.45f, M_WOOD, GREEN, true);
        auto panel = [&](float z0, float z1, bool top) {
            Ring p = top ? Ring{{o * .09f, z0},        {o * .6f, z0},  {o * .6f, z1 - .16f},
                                {o * .45f, z1 - .05f}, {o * .27f, z1}, {o * .09f, z1}}
                         : Ring{{o * .09f, z0}, {o * .6f, z0}, {o * .6f, z1}, {o * .09f, z1}};
            makeCCW(p);
            const vec2 c = centroid(p);
            Ring in;
            for (vec2 e : p) in.push_back(c + (e - c) * .8f);
            // moulding, sunk field, raised middle
            for (size_t i = 0; i < p.size(); i++) {
                const vec2 a = p[i], b = p[(i + 1) % p.size()];
                s.bar(s.P(-.138f, a.x, a.y), s.P(-.138f, b.x, b.y), .014f, .014f, 5, M_WOOD, GREEN.scale(1.12f), true);
            }
            Ring lo, hi;
            (void)lo, (void)hi;
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(Poly{in, {}}, v, ix);
            const uint32_t k = uint32_t(s.m.v.size());
            for (vec2 e : v) s.m.vert(s.P(-.122f, e.x, e.y), s.D(1, 0), M_WOOD, e.x, e.y, GREEN.scale(1.06f));
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const bool turn = cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0;
                s.m.tri(k + ix[i], k + ix[i + (turn ? 2 : 1)], k + ix[i + (turn ? 1 : 2)]);
            }
            for (size_t i = 0; i < in.size(); i++) {
                const vec2 a = in[i], b = in[(i + 1) % in.size()], n = normalize(vec2(b.y - a.y, a.x - b.x));
                s.m.quad(s.P(-.14f, a.x + n.x * .03f, a.y + n.y * .03f), s.P(-.14f, b.x + n.x * .03f, b.y + n.y * .03f),
                         s.P(-.122f, b.x, b.y), s.P(-.122f, a.x, a.y), normalize(s.D(.8f, n.x * .6f, n.y * .6f)),
                         M_WOOD, GREEN, {0, 0}, {.4f, .05f});
            }
        };
        panel(.14f, .92f, false);
        panel(1.04f, 1.6f, false);
        panel(1.72f, 2.33f, true);
    }
    s.box(-.13f, 0, .018f, .02f, .03f, 2.45f, M_WOOD, GREEN.scale(.8f), true);
    s.turned(-.115f, .06f, {{.028f, 1.13f}, {.034f, 1.16f}, {.02f, 1.19f}, {0, 1.2f}}, 10, M_ALLOY,
             Color(200, 200, 196));
    // the cornice of the gable, tiles on its edge
    for (float o : {-1.f, 1.f})
        for (size_t k = 0; k + 1 < half.size(); k++) {
            vec2 a = half[k], b = half[k + 1];
            if (o > 0 && a.x > 2.5f) a.x = std::min(a.x, 2.9f), b.x = std::min(b.x, 2.9f);
            if (length(b - a) < .02f) continue;
            Ring p = {{o * a.x, a.y - .02f}, {o * b.x, b.y - .02f}, {o * b.x, b.y + .3f}, {o * a.x, a.y + .3f}};
            makeCCW(p);
            stoneSlab(s, p, -.35f, .16f, PALE.scale(.86f + .1f * hash2(int(k), int(o), 3)), .012f, false);
            Ring l = {{o * a.x, a.y - .02f}, {o * b.x, b.y - .02f}, {o * b.x, b.y + .1f}, {o * a.x, a.y + .1f}};
            makeCCW(l);
            stoneSlab(s, l, -.1f, .08f, PALE.scale(.8f), 0, false);
        }
    for (float o : {-1.f, 1.f}) {
        std::vector<vec2> l;
        for (vec2 p : half) l.push_back({o * (o > 0 ? std::min(p.x, 2.95f) : p.x + .12f), p.y});
        tilesAlong(s, l, -.5f, .3f, .34f);
    }
    // the cross on the ridge, the pinnacle at the corner
    s.box(-.12f, 0, .2f, .2f, 6.95f, 7.22f, M_GRANITE, OLD, true);
    s.box(-.12f, 0, .25f, .25f, 7.22f, 7.32f, M_GRANITE, OLD.scale(1.06f), true, true);
    s.box(-.12f, 0, .2f, .2f, 7.32f, 7.4f, M_GRANITE, OLD, true);
    s.box(-.12f, 0, .055f, .06f, 7.4f, 8.51f, M_GRANITE, OLD, true);
    s.box(-.12f, 0, .05f, .31f, 8.1f, 8.22f, M_GRANITE, OLD, true, true);
    pinnacle(s, -.15f, -2.8f, 5.78f, .92f, OLD);
    // a panel of grey steel tells visitors about the church
    s.box(.42f, 1.22f, .05f, .12f, 0, 1.12f, M_STEEL, Color(70, 74, 78), false);
    s.loft({{.3f, 1.08f}, {.54f, 1.08f}, {.54f, 1.36f}, {.3f, 1.36f}}, 1.12f,
           {{.24f, 1.08f}, {.46f, 1.08f}, {.46f, 1.36f}, {.24f, 1.36f}}, 1.42f, M_STEEL, Color(168, 172, 172), true,
           true);
}

void tower(const Site& s, Rng& g) {
    const vec2 mid = s.at(-WIDE - .02f, TOWER);
    const Color low = STONE.scale(.94f), high = STONE.scale(.82f);
    const Site t(s.m, mid, HEADING, s.z, true);
    static const std::vector<float> rows = {7.0f, 7.5f, 8.02f, 8.5f, 9.02f, 9.5f};
    for (int k = 0; k < 4; k++) {  // west, north, east, south
        const float h = HEADING + 90.f * float(k);
        const Site f(s.m, mid + vec2(std::sin(h * PI / 180), std::cos(h * PI / 180)) * WIDE, h, s.z, true);
        wall(f, block(-WIDE, WIDE, k == 1 ? 5 : -.4f, 6.3f), {}, g, .3f, low);
        // the belfry: an arch on every side, slim piers at the corners
        const Ring gap = arched(-.45f, .45f, 6.6f, 8.36f, .47f);
        const Site b(s.m, mid + vec2(std::sin(h * PI / 180), std::cos(h * PI / 180)) * (WIDE - .04f), h, s.z, true);
        Ring room = gap;
        for (vec2& p : room) p = {p.x * 1.36f, p.y > 8 ? p.y + .16f : p.y};
        masonry(b, without(block(-WIDE + .04f, WIDE - .04f, 6.5f, 9.6f), {room}), -.42f, 0, rows, .8f, high, g, .2f,
                MORTAR.scale(.9f), true);
        frame(b, gap, .165f, -.42f, .045f, PALE.scale(.8f), false);
        for (float o : {-1.f, 1.f})
            stoneSlab(b, block(o > 0 ? .97f : -WIDE + .02f, o > 0 ? WIDE - .02f : -.97f, 6.58f, 9.56f), -.1f, .05f,
                      high.scale(.95f), .012f, false);
    }
    // corner piers of the lower part with foot and capital: on the south-west and south-east corners
    for (float x : {WIDE - .45f, -WIDE + .45f}) {
        const float y = WIDE - .45f;
        t.box(x, y, .5f, .5f, .66f, 5.4f, M_GRANITE, low.scale(1.02f), false);
        for (float up = 1.1f; up < 5.3f; up += .52f)
            t.box(x, y, .503f, .503f, up, up + .012f, M_PLAIN, MORTAR.scale(.8f), false);
        t.box(x, y, .62f, .62f, -.4f, .46f, M_GRANITE, low.scale(.86f), true);
        t.loft(Site::grown({{x - .6f, y - .6f}, {x + .6f, y - .6f}, {x + .6f, y + .6f}, {x - .6f, y + .6f}}, 0), .46f,
               {{x - .51f, y - .51f}, {x + .51f, y - .51f}, {x + .51f, y + .51f}, {x - .51f, y + .51f}}, .66f,
               M_GRANITE, low.scale(.9f));
        const float z[] = {5.4f, 5.5f, 5.62f, 5.78f, 5.94f}, e[] = {.55f, .6f, .68f, .74f};
        for (int k = 0; k < 4; k++)
            t.box(x, y, e[k], e[k], z[k], z[k + 1], M_GRANITE, low.scale(k & 1 ? .9f : 1), true, true);
        t.box(x, y, .53f, .53f, 5.94f, 6.32f, M_GRANITE, low, false);
    }
    t.box(0, 0, WIDE + .1f, WIDE + .1f, -.4f, .3f, M_GRANITE, low.scale(.84f), true);
    // an oval in a raised rim, left empty, beside the pier
    {
        const float cy = -.1f, cz = 2.77f;
        Ring rim;
        for (int k = 0; k < 28; k++) {
            const float a = 2 * PI * float(k) / 28;
            rim.push_back({cy + .54f * std::copysign(std::pow(std::fabs(std::cos(a)), .8f), std::cos(a)),
                           cz + .33f * std::copysign(std::pow(std::fabs(std::sin(a)), .8f), std::sin(a))});
        }
        const Site f(s.m, mid + t.f * WIDE, HEADING, s.z, true);
        for (size_t k = 0; k < rim.size(); k++)
            f.bar(f.P(.01f, rim[k].x, rim[k].y), f.P(.01f, rim[(k + 1) % rim.size()].x, rim[(k + 1) % rim.size()].y),
                  .035f, .035f, 7, M_GRANITE, low.scale(.86f), true);
        stoneSlab(f, rim, -.02f, .012f, low.scale(.9f), 0, false);
    }
    const float lo[] = {6.26f, 6.36f, 6.46f, 6.58f}, out[] = {.12f, .2f, .3f};
    for (int k = 0; k < 3; k++)
        t.box(0, 0, WIDE + out[k], WIDE + out[k], lo[k], lo[k + 1], M_GRANITE, low.scale(k == 2 ? .82f : .92f), true,
              true);
    t.box(0, 0, WIDE - .3f, WIDE - .3f, 6.5f, 6.62f, M_GRANITE, OLD, true);
    t.box(0, 0, WIDE - .3f, WIDE - .3f, 9.4f, 9.5f, M_GRANITE, OLD.scale(.8f), true, true);
    const float hi[] = {9.54f, 9.64f, 9.76f, 9.9f}, wide[] = {.06f, .16f, .28f};
    for (int k = 0; k < 3; k++)
        t.box(0, 0, WIDE + wide[k], WIDE + wide[k], hi[k], hi[k + 1], M_GRANITE, high.scale(k == 2 ? .82f : .92f), true,
              true);
    for (int k = 0; k < 4; k++) {  // spouts like small cannons at the corners
        const vec2 d = vec2(k & 1 ? 1.f : -1.f, k & 2 ? 1.f : -1.f) * .7071f, a = d * 2.35f, b = d * 2.8f;
        t.bar(t.P(a.x, a.y, 9.84f), t.P(b.x, b.y, 9.84f), .115f, .09f, 9, M_GRANITE, OLD.scale(.9f), true);
        t.bar(t.P(d.x * 2.7f, d.y * 2.7f, 9.84f), t.P(b.x, b.y, 9.84f), .108f, .108f, 9, M_GRANITE, OLD.scale(.86f),
              true);
        pinnacle(t, k & 1 ? 1.38f : -1.38f, k & 2 ? 1.38f : -1.38f, 9.9f, .74f, OLD);
    }
    // the stone pyramid in courses, a small cap, an iron cross with a weathercock
    const float base = 1.2f, foot = 9.9f, top = 12.5f;
    for (int k = 0; k < 6; k++) {
        const float a = float(k) / 6, b = float(k + 1) / 6, ra = lerp(base, .09f, a), rb = lerp(base, .09f, b);
        auto r = [](float h) { return Ring{{-h, -h}, {h, -h}, {h, h}, {-h, h}}; };
        t.loft(r(ra), lerp(foot, top, a), r(rb), lerp(foot, top, b) - .012f, M_GRANITE,
               PALE.scale(.74f + .1f * hash2(k, 4, 9)), k == 5);
        if (k)
            t.solid(r(ra - .006f), lerp(foot, top, a) - .014f, lerp(foot, top, a) + .002f, M_PLAIN, MORTAR.scale(.86f),
                    false);
    }
    t.turned(0, 0, {{.13f, 12.46f}, {.14f, 12.52f}, {.07f, 12.62f}, {.05f, 12.72f}, {0, 12.74f}}, 12, M_GRANITE,
             OLD.scale(.7f));
    t.bar(t.P(0, 0, 12.7f), t.P(0, 0, 13.77f), .016f, .012f, 6, M_STEEL, RUST, true);
    t.bar(t.P(0, -.19f, 13.52f), t.P(0, .19f, 13.52f), .012f, .012f, 6, M_STEEL, RUST, true);
    stoneSlab(t,
              {{-.04f, 13.05f},
               {.16f, 13.0f},
               {.3f, 13.12f},
               {.24f, 13.22f},
               {.1f, 13.14f},
               {-.02f, 13.16f},
               {-.09f, 13.26f},
               {-.16f, 13.2f},
               {-.1f, 13.12f}},
              -.006f, .006f, RUST);
    // the bell under its yoke of painted wood
    const float x = .72f;
    t.turned(x, 0,
             {{.305f, 6.98f},
              {.31f, 7.02f},
              {.27f, 7.1f},
              {.215f, 7.24f},
              {.19f, 7.42f},
              {.165f, 7.52f},
              {.06f, 7.57f},
              {0, 7.58f}},
             26, M_ALLOY, Color(92, 86, 74));
    t.bar(t.P(x, 0, 7.05f), t.P(x, 0, 6.9f), .035f, .05f, 8, M_STEEL, RUST, true);
    const Color wood(20, 92, 84);
    const vec2 yoke[] = {{7.58f, .43f}, {7.74f, .4f}, {7.76f, .31f}, {7.96f, .28f}, {7.98f, .2f}, {8.16f, .17f}};
    for (int k = 0; k < 6; k += 2)
        t.box(x, 0, .09f, yoke[k].y, yoke[k].x, yoke[k + 1].x + .02f, M_WOOD, wood, true, true);
    t.bar(t.P(x, -.62f, 7.68f), t.P(x, .62f, 7.68f), .03f, .03f, 8, M_STEEL, RUST);
    for (float y : {-.16f, .16f}) t.bar(t.P(x - .1f, y, 7.5f), t.P(x - .1f, y, 8.1f), .014f, .014f, 5, M_STEEL, RUST);
}

void body(const Site& s, Rng& g) {
    auto side = [&](float turn, vec2 corner) { return Site(s.m, s.at(corner.x, corner.y), HEADING + turn, s.z, true); };
    auto crown = [&](const Site& f, float y0, float y1, float up) {
        stoneSlab(f, block(y0, y1, up - .3f, up - .16f), -.1f, .08f, PALE.scale(.86f), 0, false);
        stoneSlab(f, block(y0, y1, up - .16f, up), -.1f, .17f, PALE.scale(.92f), .01f, false);
    };
    const Site north = side(90, {0, -HALF}), south = side(-90, {0, HALF}), back = side(180, {-NAVE, 0}),
               end = side(180, {-END, 0});
    wall(north, block(-NAVE, 0, -.4f, EAVE), {}, g);
    crown(north, -NAVE, .1f, EAVE + .06f);
    wall(south, block(3.0f, NAVE, -.4f, EAVE), {}, g);
    crown(south, 3.0f, NAVE, EAVE + .06f);
    {  // the gable over the chancel, covered with tiles
        Ring q = {{-HALF, -.4f}, {HALF, -.4f}, {HALF, EAVE + .2f}, {0, EAVE + .2f + HALF * .47f}, {-HALF, EAVE + .2f}};
        wall(back, q, {}, g);
        for (float o : {-1.f, 1.f})
            tilesAlong(back, {{o * (HALF + .2f), EAVE + .16f}, {0, EAVE + .24f + HALF * .47f}}, -1.6f, .16f, .1f);
    }
    // chancel
    const Site cn = side(90, {-NAVE, -NARROW}), cs = side(-90, {-NAVE, NARROW});
    wall(cn, block(-(END - NAVE), 0, -.4f, LOW), {}, g);
    crown(cn, -(END - NAVE), 0, LOW + .05f);
    wall(cs, block(0, END - NAVE, 2.4f, LOW), {}, g);
    wall(end, {{-NARROW, -.4f}, {NARROW, -.4f}, {NARROW, LOW}, {0, LOW + NARROW * .47f}, {-NARROW, LOW}}, {}, g);
    roof(s, -.4f, -NAVE + .1f, HALF, EAVE + .06f, .36f);
    roof(s, -NAVE, -END - .2f, NARROW, LOW + .05f, .3f);
    // sacristy: a lean-to on the south side with a green door towards the gate
    const float x0 = -14.4f, x1 = -21.1f, y1 = 5.05f, tall = 3.75f, less = 2.72f;
    const Site sw = side(0, {x0, 0}), ss = side(-90, {x0, y1}), se = side(180, {x1, 0});
    wall(sw, {{HALF, -.4f}, {y1, -.4f}, {y1, less}, {HALF, tall}}, {block(3.72f, 4.56f, -.02f, 2.02f)}, g);
    sw.box(-.14f, 4.14f, .03f, .43f, 0, 2.02f, M_WOOD, GREEN, true);
    for (float up : {.16f, 1.1f})
        sw.box(-.105f, 4.14f, .008f, .3f, up, up + .76f, M_WOOD, GREEN.scale(1.1f), true, true);
    wall(ss, block(0, x0 - x1, -.4f, less), {}, g);
    wall(se, {{-y1, -.4f}, {-NARROW, -.4f}, {-NARROW, tall + .3f}, {-y1, less}}, {}, g);
    {  // its roof goes on where that of the chancel ends
        const float over = .3f, k = (tall - less) / (y1 - HALF), in = 2.3f;
        auto P = [&](float x, float y, float up) { return s.P(x, y, up + tall - (y - HALF) * k); };
        const float a = x0 + .25f, b = x1 - .2f;
        const vec3 A = P(b, y1 + over, .16f), B = P(a, y1 + over, .16f), C = P(a, in, .16f), D = P(b, in, .16f);
        vec3 n = normalize(cross(B - A, D - A));
        if (n.y < 0) n = -n;
        s.m.quad(A, B, C, D, n, M_TILE, TILE, {0, 0}, {std::fabs(b - a), length(D - A)});
        const vec3 dn(0, -.14f, 0);
        s.m.quad(B + dn, A + dn, D + dn, C + dn, -n, M_PLASTER, PALE.scale(.7f), {0, 0}, {2, 2});
        s.m.quad(A + dn, B + dn, B, A, s.D(0, 1), M_PLASTER, TILE.scale(.8f), {0, 0}, {std::fabs(b - a), .14f});
        s.m.quad(B + dn, C + dn, C, B, s.D(1, 0), M_PLASTER, TILE.scale(.8f), {0, 0}, {3, .14f});
        s.m.quad(D + dn, A + dn, A, D, s.D(-1, 0), M_PLASTER, TILE.scale(.8f), {0, 0}, {3, .14f});
        eaveTiles(s.m, P(b, y1 + over, .06f), P(a, y1 + over, .06f), s.D(0, 1), TILE, .22f);
    }
    auto drip = [&](float xa, float xb, float y, float up) {  // round tiles along the eaves
        const float o = y < 0 ? -1.f : 1.f;
        const vec3 a = s.P(o < 0 ? xa : xb, y, up), b = s.P(o < 0 ? xb : xa, y, up);
        eaveTiles(s.m, a, b, s.D(0, o), TILE, .22f);
    };
    drip(-.4f, -NAVE + .1f, -HALF - .36f, EAVE - .06f);
    drip(-3.3f, -NAVE + .1f, HALF + .36f, EAVE - .06f);
    drip(-NAVE, -END - .2f, -NARROW - .3f, LOW - .05f);
}
}  // namespace

void meshOldChurch(const World& w, const Building&, Mesh& m) {
    const Site s(m, FRONT, HEADING, w.ter.at(FRONT) + .02f, true);
    Rng g(1957);
    front(s, g);
    tower(s, g);
    body(s, g);
}
}  // namespace vv
