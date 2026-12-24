// The sculpture in the roundabout beside the secondary school: tall blades of rusted steel that remember the sweetheart
// handkerchiefs. Its place, height, material and subject are those of the real one, a work of 2005 by a living artist;
// the design is our own: six blades turn round a common axis, each holds up a handkerchief by one corner, and each
// handkerchief is pierced by a figure of its own.
#include <functional>
#include "carve.h"
#include "facade.h"

namespace vv {
namespace {
using Holes = std::vector<Ring>;
Ring ringOf(vec2 c, int n, const std::function<float(float)>& r) {
    Ring q;
    for (int k = 0; k < n; k++) {
        const float a = 2 * PI * float(k) / float(n), l = r(a);
        q.push_back(c + vec2(std::cos(a), std::sin(a)) * l);
    }
    return q;
}
Ring mirrored(const std::vector<vec2>& half) {  // the right half of a figure, from the foot to the top
    Ring q(half.begin(), half.end());
    for (size_t k = half.size(); k-- > 0;)
        if (half[k].x > .001f) q.push_back({-half[k].x, half[k].y});
    return q;
}
Holes figure(int k) {  // about .7 m high, round the origin
    Holes h;
    if (k == 0) {  // a flower with five petals and two leaves
        h.push_back(ringOf({0, .1f}, 60, [](float a) {
            return .1f + .17f * std::pow(std::fabs(std::cos(2.5f * (a - PI / 2))), .7f);
        }));
        h.push_back({{-.012f, -.36f}, {.012f, -.36f}, {.018f, -.2f}, {-.018f, -.2f}});
        for (float o : {-1.f, 1.f})
            h.push_back({{o * .04f, -.33f}, {o * .13f, -.3f}, {o * .23f, -.2f}, {o * .13f, -.21f}});
    } else if (k == 1) {  // a bird that lifts off
        h.push_back({{-.34f, .02f},
                     {-.24f, .09f},
                     {-.13f, .08f},
                     {-.05f, .02f},
                     {-.08f, .2f},
                     {-.02f, .36f},
                     {.07f, .22f},
                     {.12f, .05f},
                     {.24f, .0f},
                     {.36f, .08f},
                     {.31f, -.04f},
                     {.36f, -.14f},
                     {.2f, -.12f},
                     {.06f, -.19f},
                     {-.1f, -.17f},
                     {-.21f, -.06f}});
    } else if (k == 2) {  // a heart with a smaller one of steel inside
        std::vector<vec2> o = {{0, -.34f},   {.13f, -.2f}, {.26f, -.04f}, {.31f, .1f},
                               {.27f, .23f}, {.16f, .29f}, {.06f, .25f},  {0, .15f}};
        Ring big = mirrored(o);
        h.push_back(big);
    } else if (k == 3) {  // a key
        const Paths bow = subtract({toPath(ringOf({0, .2f}, 26, [](float) { return .17f; }))},
                                   {toPath(ringOf({0, .2f}, 20, [](float) { return .075f; }))});
        const Paths rest = {toPath(Ring{{-.03f, -.36f}, {.03f, -.36f}, {.03f, .06f}, {-.03f, .06f}}),
                            toPath(Ring{{0, -.34f}, {.15f, -.34f}, {.15f, -.27f}, {0, -.27f}}),
                            toPath(Ring{{0, -.22f}, {.12f, -.22f}, {.12f, -.15f}, {0, -.15f}})};
        // the middle of the ring hangs by a bridge, or it would fall out
        const Paths bridge = {toPath(Ring{{-.012f, .24f}, {.012f, .24f}, {.012f, .4f}, {-.012f, .4f}})};
        for (const Poly& p : toPolys(subtract(unite(bow, rest), bridge))) h.push_back(p.outer);
    } else {  // a carnation: a fan with a toothed edge on a stalk
        Ring q = {{-.03f, -.08f}, {.03f, -.08f}};
        for (int i = 0; i <= 12; i++) {
            const float a = PI * (.17f + .66f * float(i) / 12), r = i & 1 ? .33f : .27f;
            q.push_back({r * std::cos(a), -.03f + r * std::sin(a)});
        }
        h.push_back(q);
        h.push_back({{-.012f, -.36f}, {.012f, -.36f}, {.014f, -.12f}, {-.014f, -.12f}});
        for (float o : {-1.f, 1.f})
            h.push_back({{o * .035f, -.32f}, {o * .2f, -.17f}, {o * .19f, -.13f}, {o * .035f, -.25f}});
    }
    for (Ring& r : h) makeCCW(r);
    return h;
}
}  // namespace

void steelBlades(const Site& s) {
    static const float TALL[] = {12.8f, 9.2f, 11.6f, 8.4f, 12.1f, 10.2f};
    const Color rust(150, 84, 56);
    for (int k = 0; k < 6; k++) {
        const float H = TALL[k], from = 2 * PI * float(k) / 6, turn = 1.25f - .05f * H, out = 2.0f + .09f * H;
        auto axis = [&](float t) {
            const float a = from + turn * std::pow(std::max(t, 0.f), 1.5f),
                        r = 1.15f - .5f * std::sin(PI * std::max(t, 0.f)) + out * std::pow(std::max(t, 0.f), 2.6f);
            return s.P(r * std::cos(a), r * std::sin(a), H * t);
        };
        // length along the line, so that nothing is stretched
        constexpr int N = 64;
        float along[N + 1] = {0};
        for (int i = 1; i <= N; i++) along[i] = along[i - 1] + length(axis(float(i) / N) - axis(float(i - 1) / N));
        const float L = along[N];
        auto frame = [&](float v, vec3& p, vec3& w, vec3& n) {
            int i = 0;
            while (i < N - 1 && along[i + 1] < v) i++;
            const float t = (float(i) + clampv((v - along[i]) / (along[i + 1] - along[i]), -1.f, 1.f)) / N;
            p = axis(t);
            const vec3 up = normalize(axis(std::min(1.f, t + .01f)) - axis(std::max(0.f, t - .01f)));
            const float a = from + turn * std::pow(std::max(t, 0.f), 1.5f) + PI / 2 + .55f * t;
            w = s.D(std::cos(a), std::sin(a));
            w = normalize(w - up * dot(w, up));
            n = normalize(cross(w, up));
        };
        // the plate laid flat: a blade that narrows, a handkerchief on its corner at the end
        const float mid = L - .94f, neck = L - 1.55f;
        Ring blade = {{-.68f, -.1f}, {.68f, -.1f}, {.34f, neck}, {-.34f, neck}},
             cloth = {{0, mid - 1.f}, {.94f, mid}, {0, mid + .94f}, {-.94f, mid}};
        Paths holes;
        for (Ring q : figure(k % 5)) {
            for (vec2& p : q) p = vec2(p.x, p.y) * 1.24f + vec2(0, mid);
            holes.push_back(toPath(q));
        }
        const Paths flat = subtract(unite({toPath(blade)}, {toPath(cloth)}), holes);
        const float step = s.fine ? .3f : 1.1f, thick = .024f;
        auto put = [&](vec2 q, float side, vec3& p, vec3& n) {
            vec3 w;
            frame(q.y, p, w, n);
            p += w * q.x + n * (thick * side);
        };
        for (float v = -.1f; v < L; v += step) {
            const float e = std::min(L, v + step);
            for (const Poly& part : toPolys(intersect(flat, {toPath(Ring{{-2, v}, {2, v}, {2, e}, {-2, e}})}))) {
                Ring r;
                std::vector<uint32_t> ix;
                triangulate(part, r, ix);
                for (int f = 0; f < 2; f++) {
                    const uint32_t b = uint32_t(s.m.v.size());
                    for (vec2 q : r) {
                        vec3 p, n;
                        put(q, f ? -1.f : 1.f, p, n);
                        const float tone = .84f + .2f * vnoise(q.x * .8f + float(k) * 9, q.y * .35f, 5) -
                                           (q.y < 1 ? .12f * (1 - q.y) : 0);
                        s.m.vert(p, f ? -n : n, M_CONCRETE, q.x, q.y, rust.scale(tone));
                    }
                    for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                        const vec3 A = s.m.v[b + ix[i]].p, B = s.m.v[b + ix[i + 1]].p, C = s.m.v[b + ix[i + 2]].p;
                        vec3 p, n;
                        put(r[ix[i]], 1, p, n);
                        const bool turnRound = dot(cross(B - A, C - A), f ? -n : n) < 0;
                        s.m.tri(b + ix[i], b + ix[i + (turnRound ? 2 : 1)], b + ix[i + (turnRound ? 1 : 2)]);
                    }
                }
                auto rim = [&](const Ring& q) {
                    for (size_t i = 0; i < q.size(); i++) {
                        const vec2 a = q[i], b = q[(i + 1) % q.size()];
                        if (std::fabs(a.y - b.y) < 1e-3f && (std::fabs(a.y - v) < 2e-3f || std::fabs(a.y - e) < 2e-3f))
                            continue;  // where two slices meet
                        vec3 A, B, C, D, n, w;
                        put(a, 1, A, n), put(b, 1, B, n), put(b, -1, C, n), put(a, -1, D, n);
                        w = cross(B - A, D - A);
                        if (length(w) < 1e-9f) continue;
                        s.m.quad(A, D, C, B, normalize(-w), M_CONCRETE, rust.scale(.8f), {0, 0},
                                 {thick * 2, length(b - a)});
                    }
                };
                rim(part.outer);
                for (auto& h : part.holes) rim(h);
            }
        }
        // the plate it is bolted to
        vec3 p, w, n;
        frame(0, p, w, n);
        const vec2 c = toMap(p);
        const vec2 d = normalize(vec2(w.x, -w.z));
        const Site b(s.m, c, std::atan2(-d.y, d.x) * 180 / PI, s.z, s.fine);
        b.box(0, 0, .2f, .8f, -.05f, .03f, M_CONCRETE, rust.scale(.7f), true);
        if (s.fine)
            for (float y : {-.7f, -.24f, .24f, .7f})
                for (float x : {-.14f, .14f})
                    b.turned(x, y, {{.028f, .03f}, {.028f, .055f}, {0, .057f}}, 6, M_STEEL, Color(96, 84, 74));
    }
}
}  // namespace vv
