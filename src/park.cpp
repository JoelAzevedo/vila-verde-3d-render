// What stands in the long park between the library and the hospital, Praca da Republica and Praca 5 de Outubro: the
// monument to the dead of the Great War, the tall cross, two fountains, standing stones, the playground, racks, cables
// and beds. Places come from data/traced.geojson (kinds "monument", "cable", "hedge", "shrubs", "lilies"); sizes were
// worked out from street-level pictures of 2024 and 2026 by the angle under which each part is seen, see docs/DATA.md.
#include "carve.h"
#include "facade.h"
#include "models.h"

namespace vv {
namespace {

const Color OLD(208, 190, 158), OLD_DK(178, 164, 138), GREY(186, 180, 168), BRONZE(74, 62, 48);

Ring fourfold(const std::vector<vec2>& side) {  // the outline of one side, turned to all four
    Ring o;
    for (int k = 0; k < 4; k++)
        for (vec2 p : side) {
            for (int i = 0; i < k; i++) p = perpL(p);
            o.push_back(p);
        }
    return o;
}
// The cross of the Order of Christ, seen from the front, standing out from the plane x.
void orderCross(const Site& s, float x, float y, float up, float R, Color c) {
    for (int k = 0; k < 4; k++) {
        auto q = [&](float a, float b) {  // along the arm, across it
            const vec2 p = k == 0 ? vec2(a, b) : k == 1 ? vec2(-b, a) : k == 2 ? vec2(-a, -b) : vec2(b, -a);
            return s.P(x + .018f, y + p.x, up + p.y);
        };
        const vec3 N = s.D(1, 0);
        const vec3 a = q(.1f * R, -.13f * R), b = q(R, -.42f * R), e = q(R, .42f * R), d = q(.1f * R, .13f * R);
        s.m.quad(a, b, e, d, N, M_STEEL, c, {0, 0}, {R, R});
        const vec3 back = N * -.018f;
        s.m.quad(b + back, e + back, e, b, M_STEEL, c);
        s.m.quad(a + back, b + back, b, a, M_STEEL, c);
        s.m.quad(e + back, d + back, d, e, M_STEEL, c);
    }
    s.box(x + .008f, y, .009f, .13f * R, up - .13f * R, up + .13f * R, M_STEEL, c);
}

// ---------------------------------------------------------------- the dead of the Great War, 1931, Ernesto Korrodi
void warMemorial(const Site& s) {
    const int n = s.fine ? 48 : 20;
    s.turned(0, 0, {{2.24f, -.4f}, {2.24f, .25f}, {2.21f, .28f}}, n, M_GRANITE, GREY);
    s.level(0, 0, 0, 2.21f, .28f, n, M_GRANITE, GREY);
    if (s.fine)
        for (int k = 0; k < 12; k++) {  // joints of the round step
            const float a = (float(k) + .3f) * PI / 6;
            const vec3 o = s.D(-std::sin(a), std::cos(a)) * .004f, i = s.P(std::cos(a), std::sin(a), .283f),
                       e = s.P(std::cos(a) * 2.24f, std::sin(a) * 2.24f, .283f), d(0, -.4f, 0);
            s.m.quad(i - o, e - o, e + o, i + o, {0, 1, 0}, M_PLAIN, JOINT, {0, 0}, {1, 1});
            const vec3 out = s.D(std::cos(a), std::sin(a)) * .003f;
            s.m.quad(e - o + out + d, e + o + out + d, e + o + out, e - o + out, M_PLAIN, JOINT);
        }
    const Ring low = cut(1, 1, .17f), mid = cut(.92f, .92f, .15f);
    s.solid(low, .2f, .64f, M_GRANITE, OLD.scale(.93f));
    if (s.fine)  // upright flutes all round the foot
        for (int k = 0; k < 4; k++) {
            const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, true);
            for (int i = 0; i < 7; i++) {
                const float y = -.83f + .2371f * (float(i) + .5f);
                t.box(1.012f, y, .016f, .1f, .28f, .615f, M_GRANITE, OLD.scale(i & 1 ? .97f : .9f), true);
            }
            const vec2 e(.915f, .915f);
            const Ring q = {{e.x - .06f, e.y + .06f},
                            {e.x + .06f, e.y - .06f},
                            {e.x + .075f, e.y - .045f},
                            {e.x - .045f, e.y + .075f}};
            Ring w = q;
            makeCCW(w);
            t.solid(w, .28f, .615f, M_GRANITE, OLD.scale(.92f));
        }
    s.solid(mid, .64f, .79f, M_GRANITE, OLD);
    s.loft(mid, .79f, Site::grown(mid, -.035f), .82f, M_GRANITE, OLD, true);
    // the body: on every side a wide panel between ribs that step back to the corner
    const Ring body = fourfold({{.70f, -.56f},
                                {.77f, -.56f},
                                {.77f, -.385f},
                                {.80f, -.385f},
                                {.80f, .385f},
                                {.77f, .385f},
                                {.77f, .56f},
                                {.70f, .56f},
                                {.70f, .70f}});
    s.solid(body, .82f, 2.70f, M_GRANITE, OLD);
    s.loft(body, 2.70f, scaled(body, .965f), 2.76f, M_GRANITE, OLD, true);
    for (float up : {1.38f, 1.92f, 2.36f}) s.joint(body, up);
    s.solid(cut(.66f, .66f, .12f), 2.74f, 3.08f, M_GRANITE, OLD);
    s.loft(cut(.66f, .66f, .12f), 3.08f, cut(.62f, .62f, .12f), 3.11f, M_GRANITE, OLD, true);
    for (int k = 0; k < 4; k++) {
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, s.fine);
        t.box(.792f, 0, .022f, .385f, .82f, 2.82f, M_GRANITE, OLD.scale(1.02f));  // the panel stands a little higher
        t.box(.7f, 0, .1f, .385f, 2.70f, 2.82f, M_GRANITE, OLD);
        for (float y : {-1.f, 1.f}) {
            t.box(.775f, y * .53f, .05f, .15f, 1.14f, 1.29f, M_GRANITE, OLD.scale(1.04f), true, true);  // belt
            t.box(.70f, y * .66f, .05f, .09f, 1.14f, 1.29f, M_GRANITE, OLD.scale(1.04f), true, true);
            if (!s.fine) continue;
            for (float q : {.47f, .635f})  // round fillets on the ribs
                t.bar(t.P(q < .5f ? .77f : .70f, y * q, .84f), t.P(q < .5f ? .77f : .70f, y * q, 2.68f), .034f, .034f,
                      8, M_GRANITE, OLD);
            t.box(.78f, y * .47f, .05f, .075f, .82f, .91f, M_GRANITE, OLD.scale(.95f));
        }
        if (!s.fine) continue;
        for (int i = 0; i < 7; i++)
            t.box(.818f, 0, .009f, .25f, 1.40f + .108f * float(i), 1.447f + .108f * float(i), M_GRANITE,
                  OLD.scale(1.06f), true, true);  // lines of writing
        t.box(.818f, 0, .008f, .19f, 1.0f, 1.035f, M_GRANITE, OLD.scale(1.06f), true, true);
        if (k != 2) orderCross(t, .814f, 0, 2.42f, .17f, BRONZE);
    }
    // the drum with its row of small arches, and the ribbed dome
    const int d = s.fine ? 96 : 20;
    auto arches = [&](float a, float up) {
        const float w = std::fabs(std::sin(a * 8));
        return up < 3.17f || up > 3.42f ? 1.f : 1 - .055f * smoothst(.25f, .6f, w) * (up > 3.39f ? .5f : 1.f);
    };
    s.turned(0, 0,
             {{.485f, 3.09f},
              {.485f, 3.16f},
              {.485f, 3.175f},
              {.485f, 3.385f},
              {.485f, 3.40f},
              {.485f, 3.425f},
              {.485f, 3.46f},
              {.455f, 3.47f}},
             d, M_GRANITE, OLD.scale(.97f), s.fine ? arches : std::function<float(float, float)>());
    auto ribs = [&](float a, float) { return 1 - .03f * std::pow(std::fabs(std::sin(a * 6)), .6f); };
    s.turned(0, 0,
             {{.455f, 3.47f},
              {.452f, 3.59f},
              {.43f, 3.71f},
              {.385f, 3.83f},
              {.32f, 3.927f},
              {.26f, 4.0f},
              {.2f, 4.058f},
              {.13f, 4.11f},
              {.07f, 4.145f},
              {.0f, 4.16f}},
             d, M_GRANITE, OLD_DK, s.fine ? ribs : std::function<float(float, float)>());
    // a tilted stone with writing in front of the western side
    const Site t(s.m, s.at(-1.62f, .95f), std::atan2(s.f.x, s.f.y) * 180 / PI + 180, s.z + .28f, s.fine);
    t.loft({{.2f, -.3f}, {.2f, .3f}, {-.2f, .3f}, {-.2f, -.3f}}, 0,
           {{.18f, -.29f}, {.18f, .29f}, {-.2f, .29f}, {-.2f, -.29f}}, .07f, M_GRANITE, GREY, false);
    t.m.quad(t.P(.18f, -.29f, .07f), t.P(.18f, .29f, .07f), t.P(-.2f, .29f, .27f), t.P(-.2f, -.29f, .27f), M_GRANITE,
             Color(196, 190, 176));
    t.m.quad(t.P(-.2f, .29f, .0f), t.P(-.2f, -.29f, .0f), t.P(-.2f, -.29f, .27f), t.P(-.2f, .29f, .27f), M_GRANITE,
             GREY);
    for (float y : {-.29f, .29f})
        t.m.quad(t.P(.18f, y, .07f), t.P(-.2f, y, 0), t.P(-.2f, y, .27f), t.P(.18f, y, .07f), M_GRANITE, GREY);
}

// ---------------------------------------------------------------- the tall cross in Praca 5 de Outubro
void tallCross(const Site& s) {
    const Color dark = GREY.scale(.86f), shield(176, 128, 108);
    for (int k = 0; k < 3; k++) {
        const float h = 2.22f - .37f * float(k), lo = k ? .19f * float(k) - .02f : -.35f, up = .19f * float(k + 1);
        s.box(0, 0, h, h, lo, up - .02f, M_GRANITE, dark, false);
        s.loft({{-h, -h}, {h, -h}, {h, h}, {-h, h}}, up - .02f,
               {{-h + .02f, -h + .02f}, {h - .02f, -h + .02f}, {h - .02f, h - .02f}, {-h + .02f, h - .02f}}, up,
               M_GRANITE, GREY, true);
    }
    const Ring block = cut(.65f, .65f, .2f);
    s.solid(block, .57f, 1.17f, M_GRANITE, GREY);
    s.loft(block, 1.17f, Site::grown(block, -.03f), 1.19f, M_GRANITE, GREY, true);
    if (s.fine)
        for (int k = 0; k < 4; k++) {
            const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, true);
            for (float y : {-.3f, 0.f, .3f})
                t.box(.655f, y, .012f, .115f, .6f, 1.13f, M_GRANITE, GREY.scale(.95f), true, true);
        }
    // a foot that sweeps up into the shaft; four ribs with volutes at its corners
    auto plan = [&](float core, float rib, float w) {  // square core with a rib on every side
        const float e = std::min(w, core - .02f);
        return fourfold({{core, -core * .72f},
                         {core, -e},
                         {rib, -e * .86f},
                         {rib, e * .86f},
                         {core, e},
                         {core, core * .72f},
                         {core * .72f, core}});
    };
    const float foot[][3] = {
        {1.19f, .5f, .6f}, {1.30f, .43f, .55f}, {1.46f, .36f, .46f}, {1.64f, .32f, .4f}, {1.84f, .31f, .385f}};
    for (int k = 0; k < 4; k++)
        s.loft(plan(foot[k][1], foot[k][2], .17f), foot[k][0], plan(foot[k + 1][1], foot[k + 1][2], .15f),
               foot[k + 1][0], M_GRANITE, GREY.scale(.97f));
    if (s.fine)
        for (int k = 0; k < 4; k++) {
            const float a = PI / 4 + float(k) * PI / 2, x = std::cos(a), y = std::sin(a);
            s.bar(s.P(x * .56f - y * .07f, y * .56f + x * .07f, 1.26f),
                  s.P(x * .56f + y * .07f, y * .56f - x * .07f, 1.26f), .075f, .075f, 12, M_GRANITE, GREY.scale(.93f),
                  true);
            s.bar(s.P(x * .56f + y * .07f, y * .56f - x * .07f, 1.26f),
                  s.P(x * .56f - y * .07f, y * .56f + x * .07f, 1.26f), .075f, .075f, 12, M_GRANITE, GREY.scale(.93f),
                  true);
        }
    const Ring band = plan(.335f, .415f, .17f), shaft = plan(.31f, .385f, .15f), high = plan(.29f, .36f, .14f);
    s.solid(band, 1.82f, 2.1f, M_GRANITE, GREY.scale(1.02f), true, true);
    s.loft(shaft, 2.1f, high, 5.07f, M_GRANITE, GREY);
    if (s.fine)
        for (int k = 1; k < 8; k++) {
            const float t = float(k) / 8, up = lerp(2.1f, 5.07f, t);
            Ring q;
            for (size_t i = 0; i < shaft.size(); i++) q.push_back(mix(shaft[i], high[i], t));
            s.joint(q, up, .012f);
        }
    // shields on the four ribs under a cap of small pinnacles, a plain cross on top
    s.solid(plan(.31f, .37f, .15f), 5.07f, 5.46f, M_GRANITE, GREY, true);
    for (int k = 0; k < 4; k++) {
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, s.fine);
        const float x = .455f;
        const std::vector<vec2> o = {{-.15f, 5.46f}, {-.15f, 5.24f}, {-.1f, 5.13f}, {0, 5.07f},
                                     {.1f, 5.13f},   {.15f, 5.24f},  {.15f, 5.46f}};
        const uint32_t v = t.m.vert(t.P(x, 0, 5.3f), t.D(1, 0), M_GRANITE, 0, 0, shield);
        for (vec2 p : o) t.m.vert(t.P(x, p.x, p.y), t.D(1, 0), M_GRANITE, p.x, p.y, shield);
        for (uint32_t i = 0; i < uint32_t(o.size()); i++) t.m.tri(v, v + 1 + i, v + 1 + (i + 1) % uint32_t(o.size()));
        for (size_t i = 0; i < o.size(); i++) {
            const vec2 a = o[i], b = o[(i + 1) % o.size()];
            t.m.quad(t.P(x - .12f, a.x, a.y), t.P(x - .12f, b.x, b.y), t.P(x, b.x, b.y), t.P(x, a.x, a.y), M_GRANITE,
                     shield.scale(.9f));
        }
        if (s.fine) t.box(x + .004f, 0, .008f, .06f, 5.2f, 5.38f, M_GRANITE, shield.scale(1.1f), true, true);
        // volutes that lean against the cap
        t.loft({{.2f, -.075f}, {.36f, -.06f}, {.36f, .06f}, {.2f, .075f}}, 5.46f,
               {{.12f, -.06f}, {.27f, -.04f}, {.27f, .04f}, {.12f, .06f}}, 5.8f, M_GRANITE, GREY.scale(.92f));
        t.loft({{.12f, -.06f}, {.27f, -.04f}, {.27f, .04f}, {.12f, .06f}}, 5.8f,
               {{.05f, -.03f}, {.13f, -.02f}, {.13f, .02f}, {.05f, .03f}}, 6.02f, M_GRANITE, GREY.scale(.92f), true);
        const vec3 p = t.P(.25f, .25f, 5.46f);
        t.m.tube(p, p + vec3(0, .22f, 0), .055f, .045f, 6, M_GRANITE, GREY.scale(.9f));
        t.m.tube(p + vec3(0, .22f, 0), p + vec3(0, .42f, 0), .06f, .004f, 6, M_GRANITE, GREY.scale(.9f));
    }
    s.loft(cut(.24f, .24f, .08f), 5.46f, cut(.1f, .1f, .04f), 6.12f, M_GRANITE, GREY, true);
    s.loft(cut(.075f, .075f, .025f), 6.1f, cut(.055f, .055f, .018f), 7.2f, M_GRANITE, GREY, true);
    s.bar(s.P(0, -.31f, 6.94f), s.P(0, .31f, 6.94f), .05f, .05f, 8, M_GRANITE, GREY, true);
    s.bar(s.P(0, .31f, 6.94f), s.P(0, -.31f, 6.94f), .05f, .05f, 8, M_GRANITE, GREY, true);
    for (vec2 e : {vec2(-.31f, 6.94f), vec2(.31f, 6.94f), vec2(0, 7.22f)})
        s.bar(s.P(-.045f, e.x, e.y), s.P(.045f, e.x, e.y), .062f, .062f, 8, M_GRANITE, GREY, true);
    // bowls with flowers at its foot
    Rng g(515);
    const int leaves = s.fine ? 70 : 0;
    bush(s.m, g, s.P(-.36f, -.42f, 1.19f), .17f, .2f, 4, leaves, .1f);
    bush(s.m, g, s.P(-.36f, .42f, 1.19f), .16f, .2f, 5, leaves, .1f);
}

// ---------------------------------------------------------------- the granite fountain with its trough
void fountain(const Site& s) {
    const Color st = OLD.scale(.98f), wet = OLD.scale(.8f), bronze(96, 118, 104);
    const Ring hex = {{.5f, -.55f}, {.5f, .55f}, {0, .8f}, {-.5f, .55f}, {-.5f, -.55f}, {0, -.8f}};
    s.solid(Site::grown(hex, .32f), -.3f, .05f, M_GRANITE, GREY);
    s.solid(Site::grown(hex, .03f), .05f, .82f, M_GRANITE, wet, false);
    s.loft(Site::grown(hex, .07f), .8f, Site::grown(hex, .07f), .92f, M_GRANITE, st, true, true);
    s.solid(Site::grown(hex, -.06f), .9f, 2.9f, M_GRANITE, wet, false);
    static const float BANDS[][2] = {{.95f, 1.19f},  {1.27f, 1.49f}, {1.60f, 1.82f},
                                     {1.92f, 2.15f}, {2.26f, 2.48f}, {2.57f, 2.82f}};
    for (auto& b : BANDS) {  // courses that stand out, with deep joints between them
        const Ring q = Site::grown(hex, -.012f);
        s.loft(q, b[0], hex, b[0] + .02f, M_GRANITE, st, false, true);
        s.solid(hex, b[0] + .02f, b[1] - .02f, M_GRANITE, st.scale(b[0] < 1 ? .92f : 1.f), false);
        s.loft(hex, b[1] - .02f, q, b[1], M_GRANITE, st, true);
        if (s.fine)
            for (float y : {b[0] > 1.7f ? .16f : -.2f})
                s.box(.501f, y, .002f, .005f, b[0] + .01f, b[1] - .01f, M_PLAIN, JOINT);
    }
    {  // a carved panel on the side towards the playground
        const Wall w(s.at(.5f, .55f), s.at(0, .8f));
        w.slab(s.m, .04f, w.L - .04f, s.z + 1.5f, s.z + 2.86f, -.05f, .022f, M_GRANITE, st);
        if (s.fine) {
            w.slab(s.m, .075f, w.L - .075f, s.z + 1.56f, s.z + 2.8f, .022f, .03f, M_GRANITE, st.scale(.8f));
            for (float u : {.12f, w.L - .12f})
                w.slab(s.m, u - .02f, u + .02f, s.z + 1.6f, s.z + 2.76f, .03f, .05f, M_GRANITE, st);
            for (int k = 0; k < 5; k++) {
                const float up = s.z + 1.74f + .22f * float(k);
                disc(s.m, w, w.L / 2, up, .075f, .095f, .046f, M_GRANITE, st, 12);
                disc(s.m, w, w.L / 2, up, .035f, .05f, .054f, M_GRANITE, st.scale(.78f), 10);
            }
        }
    }
    // cornice, a roof that sweeps up, the urn with a pine cone
    static const vec2 CORNICE[] = {{-.03f, 2.86f}, {.03f, 2.9f},  {.05f, 2.96f}, {.13f, 3.03f},
                                   {.21f, 3.1f},   {.23f, 3.13f}, {.23f, 3.19f}, {.2f, 3.21f}};
    for (int k = 0; k + 1 < 8; k++)
        s.loft(Site::grown(hex, CORNICE[k].x), CORNICE[k].y, Site::grown(hex, CORNICE[k + 1].x), CORNICE[k + 1].y,
               M_GRANITE, st.scale(k > 4 ? .86f : 1.f));
    static const vec2 ROOF[] = {{1.27f, 3.21f}, {1.0f, 3.24f}, {.78f, 3.3f}, {.62f, 3.38f}, {.52f, 3.46f}};
    for (int k = 0; k + 1 < 5; k++)
        s.loft(scaled(hex, ROOF[k].x), ROOF[k].y, scaled(hex, ROOF[k + 1].x), ROOF[k + 1].y, M_GRANITE, OLD_DK, k == 3);
    s.box(0, 0, .3f, .34f, 3.44f, 3.55f, M_GRANITE, OLD_DK);
    const int n = s.fine ? 32 : 10;
    s.turned(0, 0,
             {{.24f, 3.55f},
              {.24f, 3.6f},
              {.2f, 3.63f},
              {.13f, 3.7f},
              {.095f, 3.79f},
              {.09f, 3.87f},
              {.125f, 3.89f},
              {.12f, 3.92f},
              {.17f, 3.98f},
              {.2f, 4.07f},
              {.205f, 4.15f},
              {.17f, 4.17f}},
             n, M_GRANITE, OLD_DK,
             s.fine ? std::function<float(float, float)>([](float a, float up) {
                 return up > 3.93f && up < 4.16f ? 1 - .07f * std::fabs(std::sin(a * 5)) : 1.f;
             })
                    : std::function<float(float, float)>());
    s.turned(0, 0,
             {{.15f, 4.16f}, {.168f, 4.22f}, {.16f, 4.29f}, {.13f, 4.37f}, {.08f, 4.44f}, {.03f, 4.48f}, {0, 4.5f}}, n,
             M_GRANITE, OLD_DK,
             s.fine ? std::function<float(float, float)>([](float a, float up) {
                 return 1 - .06f * std::fabs(std::sin(a * 4 + up * 34)) - .05f * std::fabs(std::sin(a * 4 - up * 34));
             })
                    : std::function<float(float, float)>());
    // the front: a tap over a half-round bowl
    s.turned(.49f, 0,
             {{.03f, .9f},
              {.13f, .94f},
              {.24f, 1.02f},
              {.31f, 1.13f},
              {.325f, 1.17f},
              {.3f, 1.19f},
              {.265f, 1.17f},
              {.2f, 1.08f},
              {.0f, 1.03f}},
             s.fine ? 20 : 8, M_GRANITE, wet, {}, -PI / 2, PI / 2);
    s.bar(s.P(.48f, 0, 1.72f), s.P(.6f, 0, 1.7f), .022f, .018f, 8, M_STEEL, bronze);
    s.bar(s.P(.6f, 0, 1.71f), s.P(.61f, 0, 1.64f), .018f, .015f, 8, M_STEEL, bronze, true);
    s.bar(s.P(.55f, 0, 1.72f), s.P(.55f, 0, 1.77f), .01f, .01f, 6, M_STEEL, bronze);
    s.box(.555f, 0, .008f, .035f, 1.765f, 1.78f, M_STEEL, bronze);
    // the trough on its left, filled by a spout from that side
    const float x = .38f, y = -1.86f, a = 1.3f, b = .9f, w = .17f;
    auto frame = [&](float hx, float hy) {
        Ring q = cut(hx, hy, .05f);
        for (vec2& p : q) p = p + vec2(x, y);
        return q;
    };
    auto grow = [&](float d) { return frame(a + d, b + d); };
    s.solid(grow(.05f), -.3f, .1f, M_GRANITE, wet);
    s.loft(grow(0), .1f, grow(.035f), .34f, M_GRANITE, st.scale(.9f));
    s.loft(grow(.035f), .34f, grow(-.01f), .68f, M_GRANITE, st.scale(.96f));
    s.loft(grow(-.01f), .66f, grow(.055f), .7f, M_GRANITE, st);
    s.loft(grow(.055f), .7f, grow(.055f), .77f, M_GRANITE, st);
    s.loft(grow(.055f), .77f, grow(.02f), .81f, M_GRANITE, st);
    const Ring out = grow(.02f), in = frame(a - w, b - w), deep = frame(a - w - .06f, b - w - .06f);
    for (size_t i = 0; i < out.size(); i++) {  // the rim from above, the inside down to the water
        const size_t j = (i + 1) % out.size();
        s.m.quad(s.P(out[i].x, out[i].y, .81f), s.P(out[j].x, out[j].y, .81f), s.P(in[j].x, in[j].y, .81f),
                 s.P(in[i].x, in[i].y, .81f), {0, 1, 0}, M_GRANITE, st, {0, 0}, {length(out[j] - out[i]), w});
        s.m.quad(s.P(in[j].x, in[j].y, .81f), s.P(in[i].x, in[i].y, .81f), s.P(deep[i].x, deep[i].y, .4f),
                 s.P(deep[j].x, deep[j].y, .4f), M_GRANITE, wet.scale(.8f));
    }
    s.loft(deep, .5f, deep, .56f, M_SOLAR, Color(34, 42, 36), true);
    s.bar(s.P(.22f, -.66f, 1.28f), s.P(.28f, -.98f, 1.26f), .025f, .02f, 8, M_STEEL, bronze);
    // two worn stones lie before it
    Rng g(77);
    for (vec2 p : {vec2(1.05f, .1f), vec2(.98f, .72f)}) {
        const Site t(s.m, s.at(p.x, p.y), g.range(0, 180), s.z, s.fine);
        t.turned(0, 0, {{.33f, -.05f}, {.34f, .06f}, {.28f, .13f}, {.12f, .17f}, {0, .17f}}, 9, M_GRANITE,
                 st.scale(.9f), [](float q, float) { return 1 + .16f * std::sin(q * 2 + 1) + .08f * std::sin(q * 3); });
    }
}

// ---------------------------------------------------------------- the cast-iron fountain
void ironFountain(const Site& s) {
    const Color iron(40, 60, 50), stone(188, 164, 140);
    const int n = s.fine ? 36 : 14;
    s.turned(0, 0, {{1.55f, -.35f}, {1.55f, .15f}, {1.52f, .17f}}, n, M_GRANITE, stone);
    s.level(0, 0, .9f, 1.52f, .17f, n, M_GRANITE, stone);
    s.turned(0, 0, {{1.02f, .16f}, {1.04f, .33f}, {1.01f, .35f}}, n, M_GRANITE, stone.scale(.95f));
    s.level(0, 0, .2f, 1.01f, .35f, n, M_GRANITE, stone);
    s.turned(0, 0, {{.33f, .35f},   {.33f, .42f},   {.27f, .46f},   {.26f, .56f},   {.2f, .62f},   {.17f, .72f},
                    {.155f, .8f},   {.15f, 1.38f},  {.17f, 1.42f},  {.2f, 1.45f},   {.2f, 1.5f},   {.16f, 1.54f},
                    {.155f, 1.72f}, {.19f, 1.78f},  {.215f, 1.82f}, {.215f, 1.86f}, {.15f, 1.92f}, {.09f, 1.98f},
                    {.05f, 2.02f},  {.075f, 2.07f}, {.06f, 2.13f},  {0, 2.17f}},
             n, M_STEEL, iron,
             s.fine ? std::function<float(float, float)>([](float a, float up) {
                 return up > .75f && up < 1.4f ? 1 - .06f * std::pow(std::fabs(std::sin(a * 6)), .5f) : 1.f;
             })
                    : std::function<float(float, float)>());
    for (int k = 0; k < 2; k++) {  // a lion's mouth with a spout on two sides, small bowls under them
        const float d = k ? -1.f : 1.f;
        s.turned(d * .16f, 0, {{0, 1.18f}, {.055f, 1.2f}, {.07f, 1.26f}, {.055f, 1.32f}, {0, 1.34f}}, 10, M_STEEL,
                 iron);
        s.bar(s.P(d * .2f, 0, 1.25f), s.P(d * .3f, 0, 1.21f), .016f, .013f, 6, M_STEEL, Color(150, 124, 70));
        s.turned(d * .34f, 0, {{.03f, .68f}, {.1f, .7f}, {.18f, .78f}, {.2f, .84f}, {.17f, .84f}, {.0f, .78f}},
                 s.fine ? 18 : 8, M_STEEL, iron);
        s.bar(s.P(d * .34f, 0, .7f), s.P(d * .3f, 0, .36f), .035f, .05f, 8, M_STEEL, iron);
    }
}

// ---------------------------------------------------------------- stones
void stelae(const Site& s) {  // two slim slabs that lean the same way
    const Color c(168, 150, 124);
    const float lean = std::tan(12.f * PI / 180);
    for (int k = 0; k < 2; k++) {
        const float y = k ? .23f : -.23f, h = k ? 2.18f : 2.24f, dx = .06f, dy = .14f;
        const Ring lo = {{-dx, y - dy}, {dx, y - dy}, {dx, y + dy}, {-dx, y + dy}};
        Ring a = lo, b = lo;
        for (vec2& p : a) p.x -= lean * .3f;
        for (vec2& p : b) p.x += lean * h;
        s.loft(a, -.3f, b, h, M_GRANITE, c.scale(k ? .95f : 1.f), true);
    }
}
void slantedStone(const Site& s) {  // a beam of granite with one end on a block
    const float L = 3, h = .24f, w = .25f, rise = .42f;
    s.box(0, .75f, .3f, .3f, -.2f, .32f, M_GRANITE, GREY.scale(.95f));
    const vec3 a = s.P(0, -L / 2, .1f), b = s.P(0, L / 2, .1f + rise), side = s.D(1, 0) * w;
    const vec3 up = normalize(cross(b - a, side)) * -h;
    const vec3 lift = up.y < 0 ? -up : up;
    const Color c = GREY;
    s.m.quad(a - side + lift, a + side + lift, b + side + lift, b - side + lift, normalize(lift), M_GRANITE, c, {0, 0},
             {2 * w, L});
    s.m.quad(a + side, b + side, b + side + lift, a + side + lift, s.D(1, 0), M_GRANITE, c.scale(.93f), {0, 0}, {L, h});
    s.m.quad(b - side, a - side, a - side + lift, b - side + lift, s.D(-1, 0), M_GRANITE, c.scale(.93f), {0, 0},
             {L, h});
    s.m.quad(a - side, a + side, a + side + lift, a - side + lift, s.D(0, -1), M_GRANITE, c.scale(.9f), {0, 0},
             {2 * w, h});
    s.m.quad(b + side, b - side, b - side + lift, b + side + lift, s.D(0, 1), M_GRANITE, c.scale(.9f), {0, 0},
             {2 * w, h});
    s.m.quad(a + side, a - side, b - side, b + side, normalize(-lift), M_GRANITE, c.scale(.8f), {0, 0}, {2 * w, L});
}

// A wayside shrine for the souls in purgatory: a granite niche under a curved gable, a painted panel behind bars. The
// panel is a plain cross over flames, not the picture that hangs there.
void shrine(const Site& s) {
    const Color st = OLD.scale(.96f), dk = OLD.scale(.84f), iron(38, 40, 42);
    s.box(-.1f, 0, .48f, .88f, -.5f, .16f, M_GRANITE, dk);
    for (float y : {-1.f, 1.f}) {
        s.box(-.1f, y * .56f, .36f, .21f, .14f, 1.62f, M_GRANITE, st);
        s.box(.27f, y * .56f, .02f, .13f, .3f, 1.5f, M_GRANITE, st.scale(1.04f));
        s.box(-.08f, y * .57f, .42f, .27f, 1.62f, 1.7f, M_GRANITE, st, true, true);
        s.box(-.06f, y * .58f, .47f, .31f, 1.7f, 1.8f, M_GRANITE, dk, true, true);
    }
    s.box(-.4f, 0, .06f, .4f, .14f, 1.9f, M_GRANITE, dk);
    const Wall q(s.at(.26f, -.78f), s.at(.26f, .78f));
    // the stone over the arch and the gable that swings up to a knob
    static const vec2 TOP[] = {{0, 1.8f},     {.12f, 1.83f}, {.26f, 1.98f}, {.42f, 2.04f},
                               {.56f, 2.14f}, {.68f, 2.3f},  {.78f, 2.36f}};
    const int K = 12;
    const float r = .36f, zs = 1.52f;
    for (int side = 0; side < 2; side++) {
        auto U = [&](float u) { return side ? q.L - u : u; };
        auto top = [&](float u) {
            for (int k = 0; k + 1 < 7; k++)
                if (u <= TOP[k + 1].x) return lerp(TOP[k].y, TOP[k + 1].y, (u - TOP[k].x) / (TOP[k + 1].x - TOP[k].x));
            return TOP[6].y;
        };
        for (int k = 0; k < K; k++) {
            const float u0 = .78f * float(k) / K, u1 = .78f * float(k + 1) / K;
            auto low = [&](float u) {
                return std::fabs(u - .78f) < r ? zs + std::sqrt(r * r - (u - .78f) * (u - .78f)) : 1.8f;
            };
            const float a = std::min(U(u0), U(u1)), b = std::max(U(u0), U(u1)), ta = top(side ? u1 : u0),
                        tb = top(side ? u0 : u1), la = std::min(low(side ? u1 : u0), ta),
                        lb = std::min(low(side ? u0 : u1), tb);
            for (float o : {0.f, -.62f}) {
                const vec3 A = q.P(a, s.z + la, o), B = q.P(b, s.z + lb, o), C = q.P(b, s.z + tb, o),
                           D = q.P(a, s.z + ta, o);
                if (o == 0) s.m.quad(A, B, C, D, q.N(), M_GRANITE, st, {a, la}, {b, tb});
                else s.m.quad(B, A, D, C, -q.N(), M_GRANITE, dk, {a, la}, {b, tb});
            }
            s.m.quad(q.P(a, s.z + ta + .07f, .07f), q.P(b, s.z + tb + .07f, .07f), q.P(b, s.z + tb + .07f, -.68f),
                     q.P(a, s.z + ta + .07f, -.68f), M_GRANITE, dk);
            s.m.quad(q.P(a, s.z + ta - .01f, .07f), q.P(b, s.z + tb - .01f, .07f), q.P(b, s.z + tb + .07f, .07f),
                     q.P(a, s.z + ta + .07f, .07f), q.N(), M_GRANITE, dk, {a, 0}, {b, .08f});
            s.m.quad(q.P(b, s.z + lb, 0), q.P(a, s.z + la, 0), q.P(a, s.z + la, -.62f), q.P(b, s.z + lb, -.62f),
                     M_GRANITE, dk.scale(.8f));
        }
    }
    s.turned(-.05f, 0, {{.13f, 2.42f}, {.15f, 2.48f}, {.09f, 2.52f}, {.13f, 2.6f}, {.12f, 2.68f}, {.0f, 2.74f}}, 12,
             M_GRANITE, dk);
    // the panel, its flames, flowers and candles
    const Wall p(s.at(-.33f, -.36f), s.at(-.33f, .36f));
    p.rect(s.m, 0, p.L, s.z + .16f, s.z + 1.9f, 0, M_PLAIN, Color(120, 150, 186));
    p.rect(s.m, .33f, .39f, s.z + .7f, s.z + 1.62f, .004f, M_PLAIN, Color(92, 62, 40));
    p.rect(s.m, .18f, .54f, s.z + 1.3f, s.z + 1.36f, .004f, M_PLAIN, Color(92, 62, 40));
    for (int k = 0; k < 9; k++) {
        const float u = .04f + .08f * float(k), h = .22f + .12f * float((k * 5) % 3);
        const uint32_t f = s.m.vert(p.P(u - .05f, s.z + .5f, .006f), p.N(), M_PLAIN, 0, 0, Color(196, 74, 34));
        s.m.vert(p.P(u + .05f, s.z + .5f, .006f), p.N(), M_PLAIN, 0, 0, Color(196, 74, 34));
        s.m.vert(p.P(u, s.z + .5f + h, .006f), p.N(), M_PLAIN, 0, 0, Color(236, 178, 70));
        s.m.tri(f, f + 1, f + 2);
    }
    if (!s.fine) return;
    Rng g(1709);
    bush(s.m, g, s.P(-.12f, -.12f, .16f), .15f, .34f, 5, 60, .09f);
    bush(s.m, g, s.P(-.12f, .16f, .16f), .14f, .3f, 4, 60, .09f);
    for (float y : {-.27f, -.02f, .29f}) {
        s.bar(s.P(.12f, y, .16f), s.P(.12f, y, .34f), .035f, .035f, 8, M_PLAIN, Color(200, 40, 36));
        s.bar(s.P(.12f, y, .34f), s.P(.12f, y, .37f), .037f, .037f, 8, M_STEEL, Color(200, 170, 90), true);
    }
    for (int k = 0; k <= 6; k++) {
        const float y = -.33f + .11f * float(k), up = zs + std::sqrt(std::max(0.f, r * r - y * y));
        s.bar(s.P(.2f, y, .16f), s.P(.2f, y, up), .007f, .007f, 4, M_STEEL, iron);
    }
    for (float up : {.45f, .95f, 1.45f}) s.bar(s.P(.2f, -.35f, up), s.P(.2f, .35f, up), .007f, .007f, 4, M_STEEL, iron);
}
// Four rods of green iron that carry a glazed lantern.
void rodLantern(const Site& s) {
    const Color green(44, 92, 70);
    for (int k = 0; k < 4; k++) {
        const float a = PI / 4 + float(k) * PI / 2, c = std::cos(a), n = std::sin(a);
        s.bar(s.P(.34f * c, .34f * n, 0), s.P(.2f * c, .2f * n, .16f), .035f, .025f, 8, M_STEEL, green);
        s.bar(s.P(.2f * c, .2f * n, .16f), s.P(.1f * c, .1f * n, .5f), .025f, .02f, 8, M_STEEL, green);
        s.bar(s.P(.1f * c, .1f * n, .5f), s.P(.1f * c, .1f * n, 3.55f), .02f, .018f, 8, M_STEEL, green);
        s.bar(s.P(.1f * c, .1f * n, 3.55f), s.P(.2f * c, .2f * n, 3.8f), .018f, .016f, 8, M_STEEL, green);
    }
    for (float up : {.5f, 1.4f, 1.55f, 2.45f, 3.4f})
        s.turned(0, 0, {{.12f, up}, {.135f, up + .02f}, {.135f, up + .05f}, {.12f, up + .07f}}, 14, M_STEEL, green);
    for (int k = 0; k < 4; k++) {
        const Site t(s.m, s.c, std::atan2(s.f.x, s.f.y) * 180 / PI + 90 * float(k), s.z, s.fine);
        const vec3 a = t.P(.17f, -.17f, 3.82f), b = t.P(.17f, .17f, 3.82f), c = t.P(.27f, .27f, 4.42f),
                   d = t.P(.27f, -.27f, 4.42f), top = t.P(0, 0, 4.72f);
        t.m.quad(a, b, c, d, M_LAMP, Color(238, 236, 222));
        t.bar(a, d, .014f, .014f, 5, M_STEEL, green);
        t.bar(a, b, .016f, .016f, 5, M_STEEL, green);
        t.bar(d, c, .02f, .02f, 5, M_STEEL, green);
        const vec3 e = t.P(.3f, -.3f, 4.44f), f = t.P(.3f, .3f, 4.44f);
        const uint32_t k0 = t.m.vert(e, t.D(1, 0, 1.1f), M_STEEL, 0, 0, green);
        t.m.vert(f, t.D(1, 0, 1.1f), M_STEEL, 0, 0, green);
        t.m.vert(top, t.D(1, 0, 1.1f), M_STEEL, 0, 0, green);
        t.m.tri(k0, k0 + 1, k0 + 2);
    }
    s.turned(0, 0, {{.1f, 4.68f}, {.12f, 4.74f}, {.07f, 4.8f}, {.05f, 4.86f}, {.07f, 4.92f}, {0, 5.0f}}, 12, M_STEEL,
             green);
}
void postBox(const Site& s) {
    const Color red(196, 30, 34);
    s.turned(
        0, 0,
        {{.26f, 0}, {.26f, .12f}, {.235f, .14f}, {.235f, 1.28f}, {.27f, 1.3f}, {.27f, 1.38f}, {.2f, 1.46f}, {0, 1.5f}},
        24, M_TRIM, red.withA(170));
    s.box(.232f, 0, .008f, .11f, 1.12f, 1.16f, M_PLAIN, Color(20, 20, 22));
    s.box(.232f, 0, .008f, .13f, .62f, .92f, M_PLAIN, Color(236, 234, 226));
}

void phoneBox(const Site& s) {  // corners of aluminium, panes of glass, a flat roof; open at the back
    const Color alu(182, 186, 188), band(58, 132, 178), glass(156, 184, 190);
    const float r = .515f, top = 2.42f;
    s.box(0, 0, r, r, -.1f, .05f, M_CONCRETE, Color(168, 166, 160));
    for (float x : {-r + .05f, r - .05f})
        for (float y : {-r + .05f, r - .05f}) s.box(x, y, .05f, .05f, .05f, top - .02f, M_ALLOY, alu);
    s.box(0, 0, r + .01f, r + .01f, top - .05f, top, M_ALLOY, alu, true, true);
    const vec2 dir[4] = {{1, 0}, {0, 1}, {0, -1}, {-1, 0}};
    for (int k = 0; k < 4; k++) {
        const vec2 n = dir[k], t = perpL(n);
        auto bar = [&](float lo, float hi, float thick, Mat mt, Color c) {
            const vec2 c0 = n * (r - .03f);
            s.box(c0.x, c0.y, n.x != 0 ? thick : r - .1f, n.x != 0 ? r - .1f : thick, lo, hi, mt, c);
        };
        bar(2.17f, top - .05f, .024f, M_PLAIN, k == 0 || k == 3 ? band : Color(198, 202, 204));
        if (k == 3) continue;
        bar(.05f, .22f, .02f, M_ALLOY, alu);
        bar(1.16f, 1.33f, .022f, M_ALLOY, alu);
        for (vec2 z : {vec2(.22f, 1.16f), vec2(1.33f, 2.17f)}) {
            const vec2 a = n * (r - .03f) - t * (r - .1f), b = n * (r - .03f) + t * (r - .1f);
            s.m.quad(s.P(a.x, a.y, z.x), s.P(b.x, b.y, z.x), s.P(b.x, b.y, z.y), s.P(a.x, a.y, z.y), s.D(n.x, n.y),
                     M_RAIL, glass.withA(60), {0, 0}, {2 * r - .2f, z.y - z.x});
        }
    }
    s.box(.33f, 0, .07f, .15f, .98f, 1.66f, M_PLAIN, Color(46, 50, 56));  // the telephone hangs on the front
    s.box(.27f, 0, .012f, .11f, 1.34f, 1.56f, M_PLAIN, Color(120, 128, 134));
    if (s.fine) s.bar(s.P(.24f, -.09f, 1.18f), s.P(.24f, -.09f, 1.42f), .024f, .024f, 8, M_PLAIN, Color(24, 25, 27));
    s.box(.28f, 0, .18f, .24f, .9f, .93f, M_ALLOY, alu);
}

// ---------------------------------------------------------------- the playground
void swings(const Site& s) {  // black frame along y, two seats
    const Color black(40, 40, 42), seat(30, 30, 32);
    const float L = 3.2f, H = 2.5f;
    for (float y : {-L, 0.f, L})
        for (float x : {-1.05f, 1.05f}) s.bar(s.P(x, y, -.1f), s.P(0, y * .97f, H), .045f, .045f, 8, M_STEEL, black);
    s.bar(s.P(0, -L * .97f, H), s.P(0, L * .97f, H), .05f, .05f, 8, M_STEEL, black);
    for (int k = 0; k < 4; k++) {
        const float y = -2.35f + 1.5667f * float(k), q = k == 1 ? .18f : 0;
        for (float d : {-.22f, .22f})
            s.bar(s.P(0, y + d, H - .03f), s.P(q, y + d, .5f), .008f, .008f, 4, M_STEEL, Color(150, 152, 152));
        s.box(q, y, .09f, .24f, .46f, .5f, M_PLAIN, seat, true, true);
    }
}
void springer(const Site& s, Color c) {  // a small toy on a spring
    s.turned(0, 0, {{.12f, 0}, {.12f, .04f}, {.07f, .05f}}, 10, M_STEEL, Color(90, 92, 94));
    for (int k = 0; k < 22; k++) {
        const float a = float(k) * .9f, b = a + .9f, z0 = .05f + .012f * float(k);
        s.bar(s.P(.07f * std::cos(a), .07f * std::sin(a), z0), s.P(.07f * std::cos(b), .07f * std::sin(b), z0 + .012f),
              .012f, .012f, 4, M_STEEL, Color(60, 62, 64));
    }
    s.turned(0, 0, {{.05f, .32f}, {.3f, .36f}, {.36f, .43f}, {.3f, .5f}, {0, .52f}}, 16, M_PLAIN, c);
    s.bar(s.P(.12f, -.22f, .72f), s.P(.12f, .22f, .72f), .018f, .018f, 6, M_STEEL, Color(60, 62, 64));
    s.bar(s.P(.12f, 0, .48f), s.P(.12f, 0, .72f), .02f, .02f, 6, M_STEEL, Color(60, 62, 64));
}
void spinner(const Site& s) {
    s.turned(0, 0, {{.95f, .1f}, {.98f, .14f}, {.95f, .18f}}, s.fine ? 32 : 12, M_STEEL, Color(214, 176, 60));
    s.level(0, 0, 0, .95f, .18f, s.fine ? 32 : 12, M_STEEL, Color(214, 176, 60));
    s.bar(s.P(0, 0, 0), s.P(0, 0, .9f), .04f, .04f, 8, M_STEEL, Color(150, 152, 152));
    s.turned(0, 0, {{.24f, .84f}, {.27f, .87f}, {.24f, .9f}, {.0f, .9f}}, 14, M_STEEL, Color(200, 70, 56));
}

// ---------------------------------------------------------------- racks, boxes, cables
void bicycle(const Site& s, Color frame) {  // stands along x
    const Color tyre(28, 28, 30), alloy(172, 176, 178);
    const int n = s.fine ? 18 : 8;
    for (float x : {-.52f, .52f}) {
        for (int k = 0; k < n; k++) {
            const float a = 2 * PI * float(k) / float(n), b = 2 * PI * float(k + 1) / float(n);
            s.bar(s.P(x + .33f * std::cos(a), 0, .34f + .33f * std::sin(a)),
                  s.P(x + .33f * std::cos(b), 0, .34f + .33f * std::sin(b)), .02f, .02f, s.fine ? 5 : 3, M_PLAIN, tyre);
        }
        if (s.fine)
            for (int k = 0; k < 8; k++) {
                const float a = PI * float(k) / 8;
                s.bar(s.P(x + .31f * std::cos(a), .01f, .34f + .31f * std::sin(a)),
                      s.P(x - .31f * std::cos(a), -.01f, .34f - .31f * std::sin(a)), .003f, .003f, 3, M_STEEL, alloy);
            }
    }
    auto tube = [&](float x0, float z0, float x1, float z1, float r, Color c) {
        s.bar(s.P(x0, 0, z0), s.P(x1, 0, z1), r, r, s.fine ? 7 : 4, M_STEEL, c);
    };
    tube(-.52f, .34f, -.08f, .3f, .017f, frame);
    tube(-.08f, .3f, -.2f, .82f, .02f, frame);
    tube(-.52f, .34f, -.17f, .7f, .013f, frame);
    tube(-.08f, .3f, .38f, .72f, .03f, frame);
    tube(.52f, .34f, .36f, .98f, .02f, frame);
    s.box(-.21f, 0, .13f, .07f, .86f, .91f, M_PLAIN, tyre, true, true);
    s.bar(s.P(.34f, -.27f, 1.02f), s.P(.34f, .27f, 1.02f), .014f, .014f, 6, M_STEEL, alloy);
    s.box(.62f, 0, .13f, .16f, .78f, .98f, M_PLAIN, Color(56, 58, 60), true, true);
    s.turned(-.08f, 0, {{.09f, .29f}, {.09f, .31f}}, 8, M_STEEL, alloy);
}
void bikeRack(const Site& s, float length, int bikes) {  // a row of stands along y, bicycles pushed in along x
    const Color grey(120, 124, 126);
    s.box(0, 0, 1.2f, length / 2 + .3f, -.15f, .04f, M_CONCRETE, Color(222, 220, 212));
    for (int k = 0; k < bikes; k++) {
        const float y = -length / 2 + length * (float(k) + .5f) / float(bikes);
        s.box(.86f, y, .06f, .17f, .04f, .86f, M_STEEL, grey);
        if (k % 5 == 3) continue;  // some are out
        const Site b(s.m, s.at(.05f, y + .03f), std::atan2(s.f.x, s.f.y) * 180 / PI, s.z + .04f, s.fine);
        bicycle(b, k % 2 ? Color(230, 232, 230) : Color(104, 176, 72));
    }
}
void cabinet(const Site& s, float w, float h, Color c) {
    s.box(0, 0, .22f, w / 2 + .03f, -.1f, .08f, M_CONCRETE, Color(186, 184, 178));
    s.box(0, 0, .2f, w / 2, .08f, h, M_STEEL, c);
    s.box(0, 0, .225f, w / 2 + .025f, h, h + .04f, M_STEEL, c.scale(.94f));
    if (!s.fine) return;
    const int n = std::max(1, int(w / .7f + .5f));
    for (int k = 0; k <= n; k++)
        s.box(.201f, -w / 2 + w * float(k) / float(n), .003f, .006f, .12f, h - .04f, M_PLAIN, c.scale(.6f));
    for (int k = 0; k < n; k++)
        s.box(.205f, -w / 2 + w * (float(k) + .86f) / float(n), .012f, .012f, h * .52f, h * .62f, M_STEEL,
              c.scale(.5f));
}
void totem(const Site& s, Color c) {  // box with a rounded head and a dark screen on it
    s.box(0, 0, .3f, .42f, -.1f, .06f, M_CONCRETE, Color(150, 150, 146));
    s.box(0, 0, .27f, .4f, .06f, 1.86f, M_PLAIN, c);
    s.loft(cut(.27f, .4f, .03f), 1.86f, cut(.22f, .35f, .03f), 1.98f, M_PLAIN, c.scale(.5f), true);
}
void smartBench(const Site& s) {
    const Color c(52, 60, 74);
    s.loft(cut(.27f, .95f, .06f), 0, cut(.27f, .95f, .06f), .46f, M_STEEL, c);
    s.loft(cut(.27f, .95f, .06f), .46f, cut(.24f, .92f, .06f), .5f, M_SOLAR, Color(40, 46, 58), true);
}

// ---------------------------------------------------------------- beds
// Strap leaves in clumps, tall stalks with balls of flowers in summer: agapanthus and iris.
// A bed sown with flowers: feathery leaves and many small open blossoms, one colour running into the next.
void flowers(const World& w, const Drawn& d, Mesh& m, bool detail) {
    Rng g(mix64(uint64_t(int64_t(d.c.x * 10)) << 20 ^ uint64_t(int64_t(d.c.y * 10))));
    const float tall = d.f->num("height", .42f);
    const OBB o = orientedBox(d.r);
    const Color warm[3] = {{250, 172, 36}, {250, 196, 62}, {240, 138, 34}},
                cool[3] = {{150, 104, 190}, {178, 140, 208}, {112, 78, 160}};
    auto patch = [](vec2 p) {
        return std::sin(p.x * .9f + 1.3f * std::sin(p.y * .7f)) + .8f * std::sin(p.y * 1.3f + p.x * .4f);
    };
    const float area = 4 * o.hu * o.hv;
    for (int k = int(area * (detail ? 26 : 5)); k > 0; k--) {
        const vec2 p = o.c + o.u * g.range(-o.hu, o.hu) + o.v * g.range(-o.hv, o.hv);
        if (!inside(d.r, p)) continue;
        const float h = tall * g.range(.5f, 1.f);
        twig(m, g, toWorld(p, w.floorAt(p) + h * .55f), {0, 1, 0}, (detail ? .26f : .5f) * g.range(.8f, 1.2f),
             patch(p) < -.7f ? 3 : 15, g.range(.6f, 1.f));
    }
    for (int k = int(area * (detail ? 54 : 14)); k > 0; k--) {
        const vec2 p = o.c + o.u * g.range(-o.hu, o.hu) + o.v * g.range(-o.hv, o.hv);
        if (!inside(d.r, p)) continue;
        const float q = patch(p) + g.range(-.45f, .45f);
        if (q > -.1f && q < .15f && g.f() < .6f) continue;  // hardly any where two colours meet
        const Color c = (q < 0 ? cool : warm)[int(g.f() * 2.99f)].scale(g.range(.82f, 1.f));
        const vec3 at = toWorld(p, w.floorAt(p) + tall * g.range(.78f, 1.3f));
        const vec3 up = normalize(vec3(g.range(-.4f, .4f), 1, g.range(-.4f, .4f))),
                   x = normalize(cross(up, vec3(.3f, .1f, 1))), z = cross(x, up);
        const float r = (detail ? .042f : .08f) * g.range(.8f, 1.25f), t = g.f() * 3;
        const int F = detail ? 5 : 3;
        const uint32_t i = m.vert(at - up * (r * .35f), up, M_PLAIN, 0, 0, c.scale(.72f));
        for (int j = 0; j < F; j++) {
            const float a = t + 2 * PI * float(j) / float(F);
            m.vert(at + (x * std::cos(a) + z * std::sin(a)) * r, up, M_PLAIN, 0, 0, c);
        }
        for (int j = 0; j < F; j++) m.tri(i, i + 1 + uint32_t((j + 1) % F), i + 1 + uint32_t(j));
    }
}
void lilies(const World& w, const Drawn& d, Mesh& m, bool detail) {
    Rng g(mix64(uint64_t(int64_t(d.c.x * 10)) << 20 ^ uint64_t(int64_t(d.c.y * 10))));
    const float tall = d.f->num("height", .62f), many = d.f->num("bloom", .5f);
    const Color bloom = d.f->is("colour", "blue") ? Color(134, 140, 206) : Color(238, 240, 236);
    const OBB o = orientedBox(d.r);
    const float step = detail ? .42f : .85f, dense = d.f->num("dense", 1);
    if (dense > 1.3f)  // where they stand close, no soil is seen between them
        clippedField(m, g, d.r, tall * .3f, "green", [&](vec2 p) { return w.floorAt(p); }, 0);
    for (float a = -o.hu; a <= o.hu; a += step)
        for (float b = -o.hv; b <= o.hv; b += step) {
            const vec2 p = o.c + o.u * (a + g.range(-.15f, .15f)) + o.v * (b + g.range(-.15f, .15f));
            if (!inside(d.r, p)) continue;
            const vec3 at = toWorld(p, w.floorAt(p));
            const int n = int((detail ? 13 : 6) * dense);
            for (int k = 0; k < n; k++) {  // each leaf rises, bends over in an arc and ends in a point
                const float q = g.f() * 2 * PI, h = tall * g.range(.62f, 1.05f), out = h * g.range(.45f, .95f),
                            sag = g.range(1.1f, 2.1f), wd = (detail ? .019f : .05f) * g.range(.85f, 1.2f);
                const vec3 dir(std::cos(q), 0, std::sin(q)), side(-dir.z, 0, dir.x);
                const Color c = mix(Color(66, 92, 42), Color(118, 138, 62), g.f());
                const int K = detail ? 5 : 2;
                vec3 p0 = at + dir * .04f;
                float w0 = wd * .6f;
                for (int j = 1; j <= K; j++) {
                    const float t = float(j) / float(K), w1 = wd * (t < .6f ? .6f + .67f * t : 2.5f * (1 - t) + .05f);
                    const vec3 p1 = at + dir * (.04f + out * std::pow(t, 1.25f)) +
                                    vec3(0, h * ((1.2f + sag * .5f) * t - sag * .5f * t * t * (1 + .35f * t)), 0);
                    const vec3 along = normalize(p1 - p0);
                    vec3 n = normalize(cross(side, along));
                    if (n.y < 0) n = -n;
                    m.quad(p0 - side * w0, p0 + side * w0, p1 + side * w1, p1 - side * w1, n, M_PLAIN,
                           c.scale(.66f + .4f * t), {0, 0}, {1, 1});
                    p0 = p1, w0 = w1;
                }
            }
            if (g.f() > many) continue;
            const vec3 top = at + vec3(g.range(-.1f, .1f), tall * g.range(1.45f, 1.8f), g.range(-.1f, .1f));
            if (detail) m.tube(at, top, .008f, .006f, 3, M_PLAIN, Color(104, 124, 66));
            const int F = detail ? 22 : 5;
            for (int k = 0; k < F; k++) {
                const float y = 1 - 1.8f * (float(k) + .5f) / float(F), t = float(k) * 2.4f, r = std::sqrt(1 - y * y);
                const vec3 e(r * std::cos(t), y, r * std::sin(t)), x = normalize(cross(e, vec3(.2f, 1, .1f))),
                                                                   z = cross(e, x);
                const Color c = bloom.scale(g.range(.86f, 1.f));
                if (!detail) {
                    const vec3 o = top + e * .062f;
                    m.quad(o - x * .05f - z * .05f, o + x * .05f - z * .05f, o + x * .05f + z * .05f,
                           o - x * .05f + z * .05f, normalize(e + vec3(0, .5f, 0)), M_PLAIN, c, {0, 0}, {1, 1});
                    continue;
                }
                for (int j = 0; j < 4; j++) {  // the petals of one floret open outwards like a trumpet
                    const float a = float(j) * PI / 2 + t;
                    const vec3 o = x * std::cos(a) + z * std::sin(a), w0 = cross(e, o) * .009f, b0 = top + e * .022f,
                               b1 = top + e * .06f + o * .012f, b2 = top + e * .074f + o * .031f,
                               n = normalize(e - o * .6f + vec3(0, .3f, 0));
                    m.quad(b0 - w0 * .4f, b0 + w0 * .4f, b1 + w0, b1 - w0, n, M_PLAIN, c.scale(.86f), {0, 0}, {1, 1});
                    m.quad(b1 - w0, b1 + w0, b2 + w0 * .35f, b2 - w0 * .35f, n, M_PLAIN, c, {0, 0}, {1, 1});
                }
            }
        }
}
void shrubs(const World& w, const Drawn& d, Mesh& m, bool detail) {  // loose bushes that have grown into each other
    Rng g(mix64(uint64_t(int64_t(d.c.x * 10)) << 21 ^ uint64_t(int64_t(d.c.y * 10))));
    const float r = d.f->num("size", .7f), h = d.f->num("height", .9f);
    static const std::map<std::string, int> TINT = {{"red", 0},    {"gold", 1}, {"sage", 3},
                                                    {"green", 15}, {"dark", 6}, {"mixed", -1}};
    const auto t = TINT.find(d.f->get("plant"));
    const int tint = t == TINT.end() ? 15 : t->second;
    const std::string& bloom = d.f->get("bloom");
    auto one = [&](vec2 p) {
        const float q = g.range(.8f, 1.2f);
        const int c = tint >= 0 ? tint : int(std::array<int, 4>{0, 15, 1, 15}[size_t(g.f() * 3.99f)]);
        const float tall = h * g.range(.85f, 1.15f);
        const vec3 foot = toWorld(p, w.floorAt(p) - .05f);
        bush(m, g, foot, r * q, tall, c, int((detail ? 360.f : 40.f) * r * h / .63f), detail ? .21f : .42f);
        if (bloom.empty()) return;
        for (int k = 0; k < 13; k++) {  // hydrangeas: heads of flowers all over the upper half
            const float y = 1 - .92f * (float(k) + .5f) / 13, a = float(k) * 2.4f + q * 9, e = std::sqrt(1 - y * y);
            const Color col = bloom == "blue" ? mix(Color(122, 138, 206), Color(170, 160, 214), g.f())
                                              : mix(Color(236, 238, 226), Color(206, 220, 178), g.f() * g.f());
            flowerHead(m, g, foot + vec3(e * std::cos(a) * r * q, tall * (.5f + .5f * y), e * std::sin(a) * r * q),
                       g.range(.085f, .125f), col, detail);
        }
    };
    if (d.f->shape != GeoFeature::Area) {
        for (size_t i = 0; i + 1 < d.r.size(); i++) {
            const float L = length(d.r[i + 1] - d.r[i]);
            for (float s = r * .6f; s < L; s += r * 1.25f)
                one(mix(d.r[i], d.r[i + 1], s / L) + vec2(g.range(-.2f, .2f), g.range(-.2f, .2f)) * r);
        }
        return;
    }
    const OBB o = orientedBox(d.r);
    for (float a = -o.hu + r * .7f; a <= o.hu; a += r * 1.35f)
        for (float b = -o.hv + r * .7f; b <= o.hv; b += r * 1.35f) {
            const vec2 p = o.c + o.u * (a + g.range(-.25f, .25f) * r) + o.v * (b + g.range(-.25f, .25f) * r);
            if (inside(d.r, p)) one(p);
        }
}
void hedges(const World& w, const Drawn& d, Mesh& m, bool detail) {
    Rng g(mix64(uint64_t(int64_t(d.c.x * 10)) << 20 ^ uint64_t(int64_t(d.c.y * 10))));
    const float h = d.f->num("height", 1.4f), half = d.f->num("width", .7f) / 2;
    const std::string plant = d.f->get("plant").empty() ? "green" : d.f->get("plant");
    if (d.f->shape == GeoFeature::Area) {
        clippedField(
            m, g, d.r, d.f->num("height", .5f), plant, [&](vec2 p) { return w.floorAt(p); }, detail ? 70.f : 3.f);
        return;
    }
    for (size_t i = 0; i + 1 < d.r.size(); i++) {  // cut where a wall or a street is in the way
        const vec2 a = d.r[i], b = d.r[i + 1], e = normalize(b - a);
        const float L = length(b - a);
        float from = -1;
        for (float s = 0;; s += .5f) {
            const bool ok = s < L && !(w.occ.get(a + e * std::min(s + .25f, L)) & (OC_ROAD | OC_BUILD));
            if (ok && from < 0) from = s;
            if (!ok && from >= 0) {
                clippedHedge(
                    m, g, a + e * from, a + e * std::min(s, L), half, h, plant, [&](vec2 p) { return w.floorAt(p); },
                    detail ? d.f->num("twigs", 90) : 3.f);
                from = -1;
            }
            if (s >= L) break;
        }
    }
}
void cable(const World& w, const Drawn& d, Mesh& m, bool detail) {  // slim posts with a wire that sags between them
    const bool portal = d.f->num("sag", -1) >= 0;                   // over the N101: slim galvanised posts
    const Color c = portal ? Color(150, 152, 150) : Color(58, 60, 62);
    const float R = portal ? .036f : .045f;
    const float H = d.f->num("height", 6.5f);
    const std::string& posts = d.f->get("posts");
    for (size_t i = 0; i < d.r.size(); i++) {
        const vec2 p = d.r[i];
        const float z = w.floorAt(p);
        if (posts.empty() || (i < posts.size() && posts[i] == '1')) {
            m.tube(toWorld(p, z - .3f), toWorld(p, z + H), R, R * .8f, detail ? 8 : 5, M_STEEL, c, true);
            if (detail) m.tube(toWorld(p, z), toWorld(p, z + .02f), .11f, .11f, 10, M_STEEL, c, true);
        }
        if (i + 1 == d.r.size()) break;
        const vec2 q = d.r[i + 1];
        const vec3 a = toWorld(p, z + H - .05f), b = toWorld(q, w.floorAt(q) + H - .05f);
        const int n = detail ? 10 : 5;
        const float sag = d.f->num("sag", length(q - p) * .028f);
        auto at = [&](int k) {
            const float t = float(k) / float(n);
            return mix(a, b, t) - vec3(0, sag * 4 * t * (1 - t), 0);
        };
        for (int k = 0; k < n; k++) m.tube(at(k), at(k + 1), .011f, .011f, 3, M_PLAIN, Color(70, 72, 74));
    }
}

}  // namespace

bool isStanding(const Drawn& d) {
    for (const char* k : {"monument", "cable", "shrubs", "lilies", "flowers", "hedge", "platform"})
        if (d.kind == k) return true;
    return false;
}

void placeModel(Mesh& m, const std::string& model, vec2 p, float turn, float z, bool detail, const GeoFeature* f) {
    const Site s(m, p, turn, z, detail);
    if (roadside(s, model, f) || streetThing(s, model, f) || alivioThing(s, model)) return;
    auto num = [&](const char* key, float usual) { return f ? f->num(key, usual) : usual; };
    if (model == "phone box") phoneBox(s);
    if (model == "war memorial") warMemorial(s);
    else if (model == "tall cross") tallCross(s);
    else if (model == "fountain") fountain(s);
    else if (model == "iron fountain") ironFountain(s);
    else if (model == "stelae") stelae(s);
    else if (model == "slanted stone") slantedStone(s);
    else if (model == "shrine") shrine(s);
    else if (model == "green lantern") rodLantern(s);
    else if (model == "post box") postBox(s);
    else if (model == "doll") dollSlide(s);
    else if (model == "woven fountain") wovenFountain(s);
    else if (model == "steel blades") steelBlades(s);
    else if (model == "old gateway") oldGateway(s);
    else if (model == "stone trough") stoneTrough(s);
    else if (model == "boulder") boulder(s, num("size", .5f));
    else if (model == "plank bench") plankBench(s, num("length", 2.6f) / 2);
    else if (model == "green shelter") greenShelter(s);
    else if (model == "swings") swings(s);
    else if (model == "springer") springer(s, f && f->is("colour", "red") ? Color(206, 70, 56) : Color(226, 184, 56));
    else if (model == "spinner") spinner(s);
    else if (model == "bikes") bikeRack(s, num("length", 5), int(num("count", 6)));
    else if (model == "cabinet") cabinet(s, num("width", 1), num("height", 1.1f), Color(176, 180, 178));
    else if (model == "totem") totem(s, Color(126, 168, 84));
    else if (model == "smart bench") smartBench(s);
}

void meshStanding(const World& w, const Drawn& d, Mesh& m, bool detail) {
    if (d.kind == "cable") return cable(w, d, m, detail);
    if (d.kind == "shrubs") return shrubs(w, d, m, detail);
    if (d.kind == "lilies") return lilies(w, d, m, detail);
    if (d.kind == "flowers") return flowers(w, d, m, detail);
    if (d.kind == "hedge") return hedges(w, d, m, detail);
    if (d.kind == "platform") return platform(w, d, m);
    if (isStation(d)) return meshStation(w, d, m, detail);
    placeModel(m, d.f->get("model"), d.c, d.f->num("turn", 0), d.f->num("level", w.floorAt(d.c)) + d.f->num("lift", 0),
               detail, d.f);
}

}  // namespace vv
