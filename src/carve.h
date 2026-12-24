// Carved stone, cast iron and the like: bodies lofted between outlines or turned on a lathe, in the frame of the thing
// they belong to. Used by park.cpp and chapel.cpp.
#pragma once
#include "mesh.h"
#include "poly.h"

namespace vv {

const Color JOINT(92, 84, 70);  // what sits between two stones

// Something that stands on the ground, in a frame of its own: x runs to its front, y to the right of whoever looks at
// that front, heights count from the ground.
struct Site {
    Mesh& m;
    vec2 c, f, r;
    float z;
    bool fine;
    Site(Mesh& mesh, vec2 centre, float heading, float ground, bool detail)
        : m(mesh),
          c(centre),
          f(std::sin(heading * PI / 180), std::cos(heading * PI / 180)),
          r(perpL(f)),
          z(ground),
          fine(detail) {}
    vec2 at(float x, float y) const { return c + f * x + r * y; }
    vec3 P(float x, float y, float up) const { return toWorld(at(x, y), z + up); }
    vec3 D(float x, float y, float up = 0) const {
        const vec2 d = f * x + r * y;
        return {d.x, up, -d.y};
    }
    // A body between two outlines of equally many corners.
    void loft(const Ring& lo, float z0, const Ring& hi, float z1, Mat mt, Color col, bool top = false,
              bool under = false) const {
        const size_t n = lo.size();
        float u = 0;
        for (size_t i = 0; i < n; i++) {
            const vec2 a = lo[i], b = lo[(i + 1) % n], e = hi[(i + 1) % n], d = hi[i];
            const float l = std::max(length(b - a), length(e - d));
            if (l < 1e-4f) continue;
            const vec3 A = P(a.x, a.y, z0), B = P(b.x, b.y, z0), E = P(e.x, e.y, z1), F = P(d.x, d.y, z1);
            vec3 N = cross(B - A, F - A);
            if (length(N) < 1e-7f) N = cross(E - F, F - A);
            m.quad(A, B, E, F, normalize(N), mt, col, {u, z0}, {u + l, z1});
            u += l;
        }
        for (int s = 0; s < 2; s++) {
            if (!(s ? under : top)) continue;
            const Ring& q = s ? lo : hi;
            const vec2 mid = centroid(q);
            const vec3 N(0, s ? -1.f : 1.f, 0);
            const uint32_t k = m.vert(P(mid.x, mid.y, s ? z0 : z1), N, mt, mid.x, mid.y, col);
            for (vec2 p : q) m.vert(P(p.x, p.y, s ? z0 : z1), N, mt, p.x, p.y, col);
            for (uint32_t i = 0; i < n; i++)
                m.tri(k, k + 1 + (s ? (i + 1) % uint32_t(n) : i), k + 1 + (s ? i : (i + 1) % uint32_t(n)));
        }
    }
    void solid(const Ring& q, float z0, float z1, Mat mt, Color col, bool top = true, bool under = false) const {
        loft(q, z0, q, z1, mt, col, top, under);
    }
    void box(float x, float y, float hx, float hy, float z0, float z1, Mat mt, Color col, bool top = true,
             bool under = false) const {
        solid({{x - hx, y - hy}, {x + hx, y - hy}, {x + hx, y + hy}, {x - hx, y + hy}}, z0, z1, mt, col, top, under);
    }
    // Turned on a lathe: radius and height from the foot to the top; ripple changes the radius along the way round.
    void turned(float x, float y, const std::vector<vec2>& line, int n, Mat mt, Color col,
                const std::function<float(float, float)>& ripple = {}, float from = 0, float to = 2 * PI) const {
        const int h = int(line.size());
        auto point = [&](int i, int j) {
            const float a = lerp(from, to, float(j) / float(n));
            const vec2 p = line[size_t(i)];
            const float q = p.x * (ripple ? ripple(a, p.y) : 1.f);
            return P(x + q * std::cos(a), y + q * std::sin(a), p.y);
        };
        const uint32_t k = uint32_t(m.v.size());
        float v = 0;
        for (int i = 0; i < h; i++) {
            if (i) v += length(line[size_t(i)] - line[size_t(i - 1)]);
            for (int j = 0; j <= n; j++) {
                const vec3 up = point(std::min(i + 1, h - 1), j) - point(std::max(i - 1, 0), j);
                const float a = lerp(from, to, float(j) / float(n));
                vec3 round = ripple ? point(i, j + 1) - point(i, j - 1) : D(-std::sin(a), std::cos(a));
                if (length(round) < 1e-5f) round = D(-std::sin(a), std::cos(a));
                vec3 N = cross(round, up);
                if (length(N) < 1e-7f) N = {0, 1, 0};
                m.vert(point(i, j), normalize(N), mt, a * std::max(line[size_t(i)].x, .1f), v, col);
            }
        }
        const uint32_t w = uint32_t(n) + 1;
        for (uint32_t i = 0; i + 1 < uint32_t(h); i++)
            for (uint32_t j = 0; j < uint32_t(n); j++) {
                const uint32_t q = k + i * w + j;
                m.tri(q, q + 1, q + w + 1);
                m.tri(q, q + w + 1, q + w);
            }
    }
    // A level ring or disc.
    void level(float x, float y, float r0, float r1, float up, int n, Mat mt, Color col) const {
        const uint32_t k = uint32_t(m.v.size());
        for (int j = 0; j <= n; j++) {
            const float a = 2 * PI * float(j) / float(n), cs = std::cos(a), sn = std::sin(a);
            for (float r : {r0, r1}) m.vert(P(x + r * cs, y + r * sn, up), {0, 1, 0}, mt, x + r * cs, y + r * sn, col);
        }
        for (uint32_t j = 0; j < uint32_t(n); j++) {
            const uint32_t q = k + 2 * j;
            m.tri(q, q + 1, q + 3);
            m.tri(q, q + 3, q + 2);
        }
    }
    void bar(vec3 a, vec3 b, float ra, float rb, int n, Mat mt, Color col, bool cap = false) const {
        m.tube(a, b, ra, rb, n, mt, col, cap);
    }
    // A joint between two courses: a dark line round the outline.
    void joint(const Ring& q, float up, float wide = .008f) const {
        if (fine) solid(grown(q, .0025f), up - wide / 2, up + wide / 2, M_PLAIN, JOINT, false);
    }
    static Ring grown(const Ring& q, float d) {  // pushed outwards, for outlines round the origin
        Ring o = q;
        const size_t n = q.size();
        for (size_t i = 0; i < n; i++) {
            const vec2 a = normalize(q[i] - q[(i + n - 1) % n]), b = normalize(q[(i + 1) % n] - q[i]);
            const vec2 na = perpR(a), nb = perpR(b);
            const float s = 1 + dot(na, nb);
            o[i] = q[i] + (s > .2f ? (na + nb) * (d / s) : na * d);
        }
        return o;
    }
};
// stonework.cpp: pieces cut along a line drawn on the front, y to the right and z up; they reach from x0 at the back to
// x1. `soft` rounds the edges of a block that has stood in the rain for centuries.
void stoneSlab(const Site& s, Ring q, float x0, float x1, Color c, float soft = 0, bool back = true);
void masonry(const Site& s, const Paths& whole, float x0, float x1, const std::vector<float>& courses, float block,
             Color c, Rng& g, float odd = 0, Color core = Color(74, 68, 58), bool back = true);
void rubble(const Site& s, const Paths& whole, float x1, float high, float neat, Color c, Color earth, Rng& g);
inline Ring scaled(const Ring& q, float s) {
    Ring o;
    for (vec2 p : q) o.push_back(p * s);
    return o;
}
inline Ring cut(float hx, float hy, float c) {  // rectangle with its corners cut off
    return {{hx, -hy + c}, {hx, hy - c},   {hx - c, hy},   {-hx + c, hy},
            {-hx, hy - c}, {-hx, -hy + c}, {-hx + c, -hy}, {hx - c, -hy}};
}

}  // namespace vv
