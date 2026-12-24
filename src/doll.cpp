// The doll of the playground by the avenue. A heart that stands on its point is her skirt; children climb about in it
// and leave by two closed slides and a small open one. She is sculpted and painted by tools/make_figures.py: the place,
// the size and the subject are those of the real one, the drawing is our own.
#include "carve.h"
#include "facade.h"
#include "figures.h"

namespace vv {
namespace {
const Color RED(190, 32, 32), PALE(204, 152, 128), ZINC(156, 160, 162);

// Everything here is measured from the middle of her foot: x to her left, y up, z to her front.
struct Doll {
    const Site& s;
    vec3 P(vec3 p) const { return s.P(p.z, p.x, p.y); }
    vec3 D(vec3 d) const { return s.D(d.z, d.x, d.y); }
};

std::vector<vec3> bend(const std::vector<vec3>& p, float step) {  // a smooth line through some points, evenly divided
    std::vector<vec3> fine, o;
    for (size_t i = 0; i + 1 < p.size(); i++) {
        const vec3 a = p[i ? i - 1 : 0], b = p[i], c = p[i + 1], d = p[std::min(i + 2, p.size() - 1)];
        for (int k = 0; k < 40; k++) {
            const float t = float(k) / 40;
            fine.push_back(
                (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) *
                .5f);
        }
    }
    fine.push_back(p.back());
    float whole = 0, walked = 0;
    for (size_t i = 1; i < fine.size(); i++) whole += length(fine[i] - fine[i - 1]);
    const int n = std::max(2, int(std::lround(whole / step)));
    o.push_back(fine[0]);
    for (size_t i = 1; i < fine.size(); i++) {
        const float l = length(fine[i] - fine[i - 1]);
        while (int(o.size()) < n && walked + l >= whole * float(o.size()) / float(n))
            o.push_back(mix(fine[i - 1], fine[i], (whole * float(o.size()) / float(n) - walked) / std::max(l, 1e-6f)));
        walked += l;
    }
    o.push_back(p.back());
    return o;
}

struct Pipe {
    std::vector<vec3> way;
    float r = .42f;        // to the outside
    float open = 1.3f;     // metres of open chute at its end
    float section = .98f;  // from one pair of flanges to the next
    bool closed = true;    // the rest of it has a roof
    float faded = 2;       // so many sections have been bleached by the sun
};

void pipe(const Doll& d, const Pipe& q) {
    const bool fine = d.s.fine;
    Mesh& m = d.s.m;
    const std::vector<vec3> p = bend(q.way, fine ? .11f : .42f);
    const int N = int(p.size()), S = fine ? 28 : 10;
    std::vector<vec3> side, up, dir;
    std::vector<float> at(1, 0.f);
    for (int i = 0; i < N; i++) {
        const vec3 t = normalize(p[size_t(std::min(i + 1, N - 1))] - p[size_t(std::max(i - 1, 0))]);
        const vec3 x = normalize(cross(t, vec3(0, 1, 0)));
        dir.push_back(t);
        side.push_back(x);
        up.push_back(cross(x, t));
        if (i) at.push_back(at.back() + length(p[size_t(i)] - p[size_t(i - 1)]));
    }
    const float L = at.back();
    // half of the angle that the skin takes up, from the bottom: all round, or a chute
    auto reach = [&](float l) {
        const float low = 1.75f;
        if (!q.closed) return low;
        return lerp(float(PI), low, smoothst(L - q.open - .45f, L - q.open + .1f, l));
    };
    auto across = [&](int i, float a) { return side[size_t(i)] * std::sin(a) - up[size_t(i)] * std::cos(a); };
    auto tint = [&](float l, vec3 n, float dark) {
        const float sun = smoothst(-.1f, .85f, n.y) * smoothst(q.faded, q.faded - .5f, l / q.section);
        return mix(RED.scale(dark), PALE.scale(dark), sun).withA(uint8_t(lerp(168.f, 96.f, sun)));
    };
    for (int skin = 0; skin < 2; skin++) {
        const float r = skin ? q.r - .03f : q.r, sign = skin ? -1.f : 1.f;
        const uint32_t k = uint32_t(m.v.size());
        for (int i = 0; i < N; i++)
            for (int j = 0; j <= S; j++) {
                const float a = reach(at[size_t(i)]) * (2 * float(j) / float(S) - 1);
                const vec3 e = across(i, a);
                m.vert(d.P(p[size_t(i)] + e * r), d.D(e * sign), M_TRIM, a * r, at[size_t(i)],
                       tint(at[size_t(i)], e * sign, skin ? .82f : 1.f));
            }
        for (int i = 0; i + 1 < N; i++)
            for (int j = 0; j < S; j++) {
                const uint32_t w = uint32_t(S + 1), a = k + uint32_t(i) * w + uint32_t(j);
                m.tri(a, a + 1, a + 1 + w);
                m.tri(a, a + 1 + w, a + w);
            }
    }
    // the rolled rim of the chute, and the lips at both ends
    auto rim = [&](vec3 a, vec3 b, float r) {
        m.tube(d.P(a), d.P(b), r, r, fine ? 7 : 4, M_TRIM, RED.withA(168), true);
    };
    for (int i = 0; i + 1 < N; i++) {
        const float a = reach(at[size_t(i)]), b = reach(at[size_t(i + 1)]);
        if (b > PI - .02f) continue;
        for (float e : {-1.f, 1.f})
            rim(p[size_t(i)] + across(i, a * e) * (q.r - .012f),
                p[size_t(i + 1)] + across(i + 1, b * e) * (q.r - .012f), .026f);
    }
    const float last = reach(L);
    for (int j = 0; j < S; j++) {
        const float a = last * (2 * float(j) / float(S) - 1), b = last * (2 * float(j + 1) / float(S) - 1);
        rim(p.back() + across(N - 1, a) * (q.r - .012f), p.back() + across(N - 1, b) * (q.r - .012f), .026f);
    }
    if (!q.closed) return;
    // the sections are bolted together at flanges
    for (float l = .3f; l < L - q.open - .5f; l += q.section) {
        int i = 0;
        while (i + 2 < N && at[size_t(i + 1)] < l) i++;
        const float t = (l - at[size_t(i)]) / std::max(at[size_t(i + 1)] - at[size_t(i)], 1e-5f);
        const vec3 c = mix(p[size_t(i)], p[size_t(i + 1)], t), z = dir[size_t(i)];
        const float R = q.r + .048f;
        const uint32_t k = uint32_t(m.v.size());
        const float line[8][3] = {{q.r - .005f, -.03f, 0}, {R, -.03f, 0}, {R, -.004f, 1}, {q.r + .02f, -.004f, 2},
                                  {q.r + .02f, .004f, 2},  {R, .004f, 1}, {R, .03f, 0},   {q.r - .005f, .03f, 0}};
        if (!fine) {
            m.tube(d.P(c - z * .03f), d.P(c + z * .03f), R, R, S, M_TRIM, RED.scale(.92f).withA(150));
            continue;
        }
        for (int s = 0; s < 7; s++)  // every face with corners of its own, so that the edges stay sharp
            for (int j = 0; j <= S; j++) {
                const vec3 e = across(i, 2 * PI * float(j) / float(S));
                const vec3 a = e * line[s][0] + z * line[s][1], b = e * line[s + 1][0] + z * line[s + 1][1];
                const vec2 f(line[s + 1][0] - line[s][0], line[s + 1][1] - line[s][1]);
                const vec3 n = normalize(e * f.y - z * f.x);
                const Color col = s == 3 ? Color(60, 14, 14, 40) : tint(l, n, .96f);
                m.vert(d.P(c + a), d.D(n), M_TRIM, float(j) * .1f, line[s][1], col);
                m.vert(d.P(c + b), d.D(n), M_TRIM, float(j) * .1f, line[s + 1][1], col);
            }
        for (uint32_t s = 0; s < 7; s++)
            for (uint32_t j = 0; j < uint32_t(S); j++) {
                const uint32_t a = k + (s * uint32_t(S + 1) + j) * 2;
                m.tri(a, a + 1, a + 3);
                m.tri(a, a + 3, a + 2);
            }
        for (int b = 0; b < 12; b++) {
            const vec3 e = across(i, 2 * PI * (float(b) + .5f) / 12);
            m.tube(d.P(c + e * (q.r + .024f) - z * .046f), d.P(c + e * (q.r + .024f) + z * .046f), .0095f, .0095f, 6,
                   M_STEEL, ZINC, true);
        }
    }
}

// A post under a pipe: it ends in a shoe that is bolted to the flange.
void post(const Doll& d, vec3 foot, float top, float r) {
    Mesh& m = d.s.m;
    const int n = d.s.fine ? 14 : 6;
    m.tube(d.P({foot.x, -.15f, foot.z}), d.P({foot.x, top, foot.z}), r, r, n, M_STEEL, ZINC);
    if (!d.s.fine) return;
    m.tube(d.P({foot.x, .002f, foot.z}), d.P({foot.x, .016f, foot.z}), r + .07f, r + .07f, 20, M_STEEL, ZINC, true);
    m.tube(d.P({foot.x, top - .1f, foot.z}), d.P({foot.x, top + .03f, foot.z}), r + .012f, r + .012f, n, M_STEEL,
           ZINC.scale(.85f), true);
}

// A floor inside the heart, as wide as it is there.
void deck(const Doll& d, float y, float half, float deep, float x0 = -9, float x1 = 9) {
    Mesh& m = d.s.m;
    const int n = d.s.fine ? 40 : 14;
    const Color wood(112, 96, 80);
    for (int side = 0; side < 2; side++) {
        const float h = side ? y - .05f : y;
        const uint32_t k = m.vert(d.P({0, h, 0}), {0, side ? -1.f : 1.f, 0}, M_WOOD, 0, 0, wood);
        for (int j = 0; j <= n; j++) {
            const float a = 2 * PI * float(j) / float(n);
            const vec3 p(clampv(half * std::cos(a), x0, x1), h, deep * std::sin(a));
            m.vert(d.P(p), {0, side ? -1.f : 1.f, 0}, M_WOOD, p.x, p.z, wood);
        }
        for (int j = 0; j < n; j++) m.tri(k, k + 1 + uint32_t(j), k + 2 + uint32_t(j));
    }
}
}  // namespace

void dollSlide(const Site& s) {
    const Doll d{s};
    const Color white(255, 255, 255);
    for (const char* part : {"doll", "dancer", "dollhead", "dollhair", "dollribbon"})
        meshFigure(s.m, part, s.fine, M_DOLL, white, [&](vec3 p) { return d.P(p); }, [&](vec3 n) { return d.D(n); });
    deck(d, .42f, .74f, .66f);
    deck(d, 1.98f, 1.82f, 1.1f, -9, 1.0f);
    deck(d, 3.0f, 2.2f, 1.12f, -.55f, 9);

    Pipe west;
    west.way = {{-.62f, 2.52f, .55f},  {-1.01f, 2.47f, 1.42f}, {-2.18f, 2.22f, 2.06f},
                {-3.55f, 1.4f, 2.73f}, {-4.42f, .74f, 3.42f},  {-4.84f, .52f, 3.98f}};
    pipe(d, west);
    Pipe east;
    east.way = {{1.5f, 3.53f, -.35f},   {1.86f, 3.5f, -1.06f}, {2.72f, 3.36f, -2.05f}, {3.45f, 2.95f, -2.2f},
                {4.12f, 2.38f, -1.52f}, {4.62f, 1.86f, -.86f}, {5.62f, 1.2f, -.86f},   {6.72f, .68f, -1.56f},
                {7.3f, .54f, -2.1f},    {7.62f, .52f, -2.5f}};
    pipe(d, east);
    Pipe small;
    small.way = {{-.8f, .8f, 0}, {-1.25f, .74f, 0}, {-1.75f, .5f, 0}, {-2.2f, .33f, 0}, {-2.5f, .31f, 0}};
    small.r = .33f;
    small.closed = false;
    pipe(d, small);

    post(d, {3.5f, 0, -2.18f}, 2.46f, .057f);
    post(d, {6.45f, 0, -1.38f}, .4f, .057f);
    post(d, {-3.36f, 0, 2.64f}, 1.09f, .057f);
}

}  // namespace vv
