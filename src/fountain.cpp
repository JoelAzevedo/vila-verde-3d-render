// The fountain in the roundabout of Avenida do Autarca: six posts of cast metal, each .8 m higher than the one before
// it, and a cloth of woven steel bands that falls from their tops into a round basin. Place, size and idea are those of
// the real one; how the bands are woven and what the posts look like close by is our own.
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
const Color METAL(106, 88, 68), STEEL(96, 104, 116), RUST(112, 84, 68), STONE(204, 190, 170), PIPE(120, 126, 130);
const int POSTS = 6;
const float TOP[POSTS] = {4.86f, 4.05f, 3.25f, 2.45f, 1.68f, .98f}, STEP = 1.53f, FIRST = -3.95f, WIDE = .36f,
            WATER = .82f;

// The cloth: a runs along the row of posts from the highest one, 0 to 1, b down from their tops into the water, 0 to 1.
vec3 cloth(float a, float b) {
    const float y = lerp(FIRST - .42f, FIRST + 5 * STEP + .42f, a), up = lerp(5.05f, .98f, a),
                foot = lerp(.95f, 3.65f, smoothst(-.05f, .5f, a)) - .95f * smoothst(.55f, 1.05f, a);
    const float fall = 1 - std::pow(1 - b, 1.7f), out = std::pow(b, 1.9f);
    const float x = WIDE + .05f + (foot - WIDE) * out;
    return {x, y + .35f * b * (a - .4f), lerp(up, WATER + .05f, fall) + .05f * std::sin(b * 9 + a * 5) * b};
}

void bands(const Site& s) {
    const float LA = 8.5f, LB = 5.4f, gap = .74f,
                half = .235f;  // metres along and down; from band to band; half a band
    const int cut = s.fine ? 5 : 2;
    Mesh& m = s.m;
    for (int way = 0; way < 2; way++) {
        const float sg = way ? -1.f : 1.f;
        for (int i = -8; i < 20; i++) {
            const float c = (float(i) + .5f) * gap * 1.41421f;  // a - sg * b = c, in metres
            const int n = int(LB / (gap * .70711f)) * cut;
            uint32_t last = 0;
            bool open = false;
            for (int k = 0; k <= n; k++) {
                const float b = LB * float(k) / float(n), a = (way ? c + LA * .0f - b : c + b - LB * .5f);
                const float mid = a / LA;
                const float over = std::cos(PI * (float(k) / float(cut) + float(i) + float(way))) * .075f;
                const bool in = mid > -.045f && mid < 1.045f;
                if (!in) {
                    open = false;
                    continue;
                }
                uint32_t row = uint32_t(m.v.size());
                for (int e = -1; e <= 1; e++) {
                    const float d = float(e) * half;  // across the band, square to its way
                    const float aa = clampv((a + d * .70711f) / LA, -.03f, 1.03f),
                                bb = clampv((b - sg * d * .70711f) / LB, 0.f, 1.f);
                    const vec3 p = cloth(aa, bb), q = cloth(aa + .01f, bb),
                               r = cloth(aa, bb + (bb > .98f ? -.01f : .01f));
                    vec3 nn = normalize(cross(q - p, (r - p) * (bb > .98f ? -1.f : 1.f)));
                    if (nn.x < 0) nn = -nn;
                    // each band is bent like a shallow gutter
                    const vec3 at = p + nn * (over + (e ? -.012f : .012f));
                    const float t = float(k) / float(cut) * PI, slope = -std::sin(t + PI * float(i + way)) * .3f;
                    const vec3 along =
                        normalize(cloth(clampv((a + .05f * sg) / LA, 0.f, 1.f), std::min(bb + .01f, 1.f)) - p);
                    const vec3 N = normalize(nn - along * slope + (q - p) * (float(e) * 1.2f));
                    const float rust =
                        clampv(hash2(i * 3 + way, k / cut, 91) * 1.5f - .72f + .35f * (1 - bb), 0.f, 1.f);
                    m.vert(s.P(at.x, at.y, at.z), s.D(N.x, N.y, N.z), M_STEEL, a + float(way) * 9, b,
                           mix(STEEL.scale(.85f + .3f * hash2(i, k / cut, 17)), RUST, rust * .6f));
                }
                if (open)
                    for (uint32_t e = 0; e < 2; e++) {
                        m.tri(last + e, last + e + 1, row + e + 1);
                        m.tri(last + e, row + e + 1, row + e);
                    }
                last = row;
                open = true;
            }
        }
    }
}

void post(const Site& s, int k) {
    const float y = FIRST + STEP * float(k), top = TOP[k];
    const Color c = METAL.scale(.94f + .05f * float(k % 3)).withA(225);
    s.box(0, y, WIDE - .03f, WIDE - .03f, .4f, top - .06f, M_BRONZE, c, false);
    const float head = std::min(.78f, (top - WATER) * .5f);  // a square block on top, ribs under it
    s.box(0, y, WIDE, WIDE, top - head, top, M_BRONZE, c, true, true);
    if (!s.fine || top - head < WATER + .25f) return;
    for (int side = 0; side < 4; side++) {
        const vec2 n = side == 0   ? vec2(1, 0)
                       : side == 1 ? vec2(0, 1)
                       : side == 2 ? vec2(-1, 0)
                                   : vec2(0, -1),
                   t = perpL(n);
        auto lath = [&](float u, float hu, float z0, float z1, float out) {
            const vec2 q = n * (out - .02f) + t * u;
            const float hx = std::fabs(n.x) * .02f + std::fabs(t.x) * hu,
                        hy = std::fabs(n.y) * .02f + std::fabs(t.y) * hu;
            s.box(q.x, y + q.y, hx, hy, z0, z1, M_BRONZE, c.scale(1.05f).withA(235), true, true);
        };
        for (float u : {-.2f, -.067f, .067f, .2f}) lath(u, .036f, .6f, top - head - .1f, WIDE + .004f);
        for (float u : {-.27f, .27f}) lath(u, .03f, top - head + .06f, top - .06f, WIDE + .022f);
        for (float z : {top - head + .06f, top - .12f}) lath(0, .3f, z, z + .06f, WIDE + .022f);
        if (top - head > 1.9f) lath(0, .33f, top - head - .1f, top - head - .04f, WIDE + .012f);
    }
}
}  // namespace

void wovenFountain(const Site& s) {
    Mesh& m = s.m;
    const int n = s.fine ? 72 : 28;
    // the bed: from the kerb it rises to the basin, planted in patches
    const Color kerb(150, 148, 142), soil(112, 86, 62);
    s.turned(0, 0, {{9.55f, -.1f}, {9.55f, .24f}, {9.52f, .27f}, {9.3f, .27f}, {9.3f, .2f}}, n, M_GRANITE, kerb);
    s.turned(0, 0, {{9.3f, .26f}, {8.9f, .42f}, {5.75f, .66f}, {5.6f, .56f}}, n, M_SOIL, soil);
    s.turned(0, 0, {{5.75f, .6f}, {4.7f, .62f}}, n, M_GRAVEL, Color(214, 206, 192));
    Rng g(77);
    const int tint[] = {15, 6, 15, 3, 15, 6, 0, 15, 3, 6, 15, 1};
    auto kind = [&](float a, float r) {  // patches with wavy borders
        const float q = a / (2 * PI) * 12 + 1.1f * std::sin(r * 1.7f + a * 3) + .6f * std::sin(a * 7);
        return tint[((int(std::floor(q)) % 12) + 12) % 12];
    };
    const int count = s.fine ? 5200 : 900;
    for (int k = 0; k < count; k++) {
        const float a = g.f() * 2 * PI, r = std::sqrt(lerp(5.72f * 5.72f, 9.22f * 9.22f, g.f()));
        const float up = r > 8.9f ? lerp(.3f, .44f, (9.3f - r) / .4f) : lerp(.44f, .68f, (8.9f - r) / 3.15f);
        const float h = .2f * g.range(.5f, 1.25f);
        twig(m, g, s.P(r * std::cos(a), r * std::sin(a), up + h),
             normalize(vec3(g.range(-.35f, .35f), 1, g.range(-.35f, .35f))), s.fine ? g.range(.3f, .46f) : .8f,
             kind(a, r), g.range(.6f, 1.f));
    }
    // the basin, a ring of smooth stone
    s.turned(0, 0,
             {{4.95f, .5f},
              {4.95f, .84f},
              {4.92f, .92f},
              {4.84f, .97f},
              {4.7f, .985f},
              {4.58f, .97f},
              {4.52f, .92f},
              {4.5f, .5f}},
             n, M_GRANITE, STONE);
    const uint32_t k = m.vert(s.P(0, 0, WATER), {0, 1, 0}, M_WATER, 0, 0, Color(70, 82, 74));
    for (int j = 0; j <= n; j++) {
        const float a = 2 * PI * float(j) / float(n), x = 4.51f * std::cos(a), y = 4.51f * std::sin(a);
        m.vert(s.P(x, y, WATER), {0, 1, 0}, M_WATER, x, y, Color(70, 82, 74));
    }
    for (uint32_t j = 0; j < uint32_t(n); j++) m.tri(k, k + 1 + j, k + 2 + j);
    for (int j = 0; j < POSTS; j++) post(s, j);
    bands(s);
    for (int j = 0; j < 18; j++) {  // the jets: thin pipes that stand in the water
        const float a = 2 * PI * (float(j) + .3f) / 18, r = j % 3 ? 3.85f : 2.9f;
        const vec2 p(r * std::cos(a), r * std::sin(a));
        if (std::fabs(p.x) < .6f) continue;
        s.bar(s.P(p.x, p.y, .5f), s.P(p.x, p.y, 1.34f), .014f, .014f, s.fine ? 7 : 4, M_STEEL, PIPE, true);
    }
}

}  // namespace vv
