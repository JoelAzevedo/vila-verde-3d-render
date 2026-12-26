#include "planes.h"

namespace vv {

static vec2 dirAt(float a) { return {std::cos(a), std::sin(a)}; }

void plate(Mesh& m, const Plane& q, Ring outline, std::vector<Ring> holes, float t0, float t1, Mat mt, Color c,
           float scale, bool both, bool rim) {
    makeCCW(outline);
    for (auto& h : holes) {
        makeCCW(h);
        std::reverse(h.begin(), h.end());
    }
    Polys pieces = {Poly{outline, holes}};
    bool across = false;  // an opening that reaches the edge of the sheet is a notch in it
    for (auto& h : holes)
        for (vec2 p : h) across |= !inside(outline, p) || distToRing(outline, p) < .002f;
    if (across) {
        Paths cut;
        for (auto& h : holes) cut.push_back(toPath(backwards(h)));
        pieces = toPolys(subtract({toPath(outline)}, unite(cut)));
    }
    for (const Poly& piece : pieces) {
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(piece, v, ix);
        for (int e = 0; e < (both ? 2 : 1); e++) {
            const uint32_t k = uint32_t(m.v.size());
            for (vec2 p : v) m.vert(q.P(p, e ? t0 : t1), e ? -q.t : q.t, mt, p.x * scale, p.y * scale, c);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const vec2 a = v[ix[i]], b = v[ix[i + 1]], g = v[ix[i + 2]];
                const bool turn = (cross(b - a, g - a) < 0) != (e == 1);
                m.tri(k + ix[i], k + ix[i + (turn ? 2 : 1)], k + ix[i + (turn ? 1 : 2)]);
            }
        }
    }
    if (t1 - t0 < 1e-4f) return;
    auto edge = [&](const Ring& r) { sweep(m, q, r, true, {{0, t0}, {0, t1}}, mt, c, scale); };
    if (rim) edge(outline);
    for (auto& h : holes) edge(h);
}

void sweep(Mesh& m, const Plane& q, const Ring& line, bool closed, const std::vector<vec2>& pro, Mat mt, Color c,
           float scale) {
    const size_t n = line.size(), legs = closed ? n : n - 1;
    if (n < 2 || pro.size() < 2) return;
    std::vector<vec2> d(legs), mitre(n);
    for (size_t i = 0; i < legs; i++) d[i] = normalize(line[(i + 1) % n] - line[i]);
    std::vector<char> soft(n, 0);  // a corner that belongs to a curve
    for (size_t i = 0; i < n; i++) {
        const bool before = closed || i > 0, after = closed || i + 1 < n;
        const vec2 a = d[before ? (i + legs - 1) % legs : i], b = d[after ? i % legs : i - 1];
        const vec2 na = perpR(a), nb = perpR(b);
        mitre[i] = (na + nb) / std::max(1 + dot(na, nb), .25f);
        soft[i] = before && after && dot(a, b) > .87f;
    }
    float u = 0;
    for (size_t i = 0; i < legs; i++) {
        const size_t j = (i + 1) % n;
        const vec2 a = soft[i] ? normalize(d[(i + legs - 1) % legs] + d[i]) : d[i],
                   b = soft[j] ? normalize(d[i] + d[(i + 1) % legs]) : d[i];
        const float l = length(line[j] - line[i]);
        float v = pro[0].y;
        for (size_t k = 0; k + 1 < pro.size(); k++) {
            const vec2 p = pro[k], e = pro[k + 1] - p;
            const float w = length(e);
            if (w < 1e-4f) continue;
            const vec3 na = normalize(q.D(perpR(a) * e.y, -e.x)), nb = normalize(q.D(perpR(b) * e.y, -e.x));
            const uint32_t f = m.vert(q.P(line[i] + mitre[i] * p.x, p.y), na, mt, u * scale, v * scale, c);
            m.vert(q.P(line[j] + mitre[j] * p.x, p.y), nb, mt, (u + l) * scale, v * scale, c);
            m.vert(q.P(line[j] + mitre[j] * (p.x + e.x), p.y + e.y), nb, mt, (u + l) * scale, (v + w) * scale, c);
            m.vert(q.P(line[i] + mitre[i] * (p.x + e.x), p.y + e.y), na, mt, u * scale, (v + w) * scale, c);
            m.tri(f, f + 1, f + 2);
            m.tri(f, f + 2, f + 3);
            v += w;
        }
        u += l;
    }
}

void stones(Mesh& m, const Plane& q, const Ring& outline, const std::vector<Ring>& holes, float t, Color c,
            float course, float block, bool joints) {
    vec2 lo, hi;
    bounds(outline, lo, hi);
    const Paths all = subtract({toPath(outline)}, [&] {
        Paths p;
        for (auto& h : holes) {
            Ring r = h;
            makeCCW(r);
            p.push_back(toPath(r));
        }
        return unite(p);
    }());
    const bool plain =
        holes.empty() && outline.size() == 4 && std::fabs(areaOf(outline) - (hi.x - lo.x) * (hi.y - lo.y)) < 1e-3f;
    // the same stones wherever the program is started
    const vec3 at = q.P({0, 0}, 0);
    const uint64_t seed =
        mix64(uint64_t(int64_t(std::lround(at.x * 20))) * 7349 + uint64_t(int64_t(std::lround(at.z * 20))) * 104729 +
              uint64_t(int64_t(std::lround(q.t.x * 9 + q.t.z * 90))));
    auto lay = [&](float x0, float x1, float y0, float y1, float out, Color k) {
        if (x1 - x0 < .003f || y1 - y0 < .003f) return;
        if (plain) {
            m.quad(q.P({x0, y0}, out), q.P({x1, y0}, out), q.P({x1, y1}, out), q.P({x0, y1}, out), q.t, M_GRANITE, k,
                   {x0, y0}, {x1, y1});
            return;
        }
        for (const Poly& p : toPolys(clipRect(all, {x0, y0}, {x1, y1}))) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const uint32_t f = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(q.P(a, out), q.t, M_GRANITE, a.x, a.y, k);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const bool turn = cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0;
                m.tri(f + ix[i], f + ix[i + (turn ? 2 : 1)], f + ix[i + (turn ? 1 : 2)]);
            }
        }
    };
    for (int row = int(std::floor(lo.y / course)); float(row) * course < hi.y - .01f; row++) {
        const float y0 = std::max(lo.y, float(row) * course), y1 = std::min(hi.y, float(row + 1) * course);
        Rng g(mix64(seed + uint64_t(int64_t(row)) * 911));
        // the joints of one course do not lie over those of the next
        float x = lo.x - block * (row & 1 ? .5f : 0) - block * .3f * g.f();
        if (hi.x - lo.x < block * 1.3f) x = row & 1 ? lo.x : lo.x - block * (.35f + .3f * g.f());
        while (x < hi.x) {
            const float w = hi.x - lo.x < block * 1.3f && (row & 1) ? hi.x - lo.x : block * (.8f + .5f * g.f());
            const float x0 = std::max(lo.x, x), x1 = std::min(hi.x, x + w);
            const float tone = .9f + .17f * g.f(), warm = g.f() * g.f() * (g.f() < .3f ? 1.f : .35f);
            const Color k =
                Color(uint8_t(c.r), uint8_t(float(c.g) * (1 - .035f * warm)), uint8_t(float(c.b) * (1 - .17f * warm)))
                    .scale(tone);
            lay(x0, x1, y0, y1, t, k);
            if (joints) {
                const Color dark = c.scale(.66f);
                if (x0 > lo.x) lay(x0 - .005f, x0 + .005f, y0, y1, t + .0015f, dark);
                if (y0 > lo.y) lay(x0, x1, y0 - .005f, y0 + .005f, t + .0015f, dark);
            }
            x += w;
        }
    }
}

Ring Arch::over(int n) const {
    Ring r = {{c - half, foot}};
    const float top = std::acos(clampv((radius - half) / radius, -1.f, 1.f));
    for (int k = 0; k <= n; k++) {
        const float a = top * float(k) / float(n);
        r.push_back({c - half + radius - radius * std::cos(a), spring + radius * std::sin(a)});
    }
    for (int k = n - 1; k >= 0; k--) {
        const float a = top * float(k) / float(n);
        r.push_back({c + half - radius + radius * std::cos(a), spring + radius * std::sin(a)});
    }
    r.push_back({c + half, foot});
    return r;
}
Ring Arch::ring(int n) const { return backwards(over(n)); }
Ring circle(vec2 c, float r, int n) {
    Ring o;
    for (int k = 0; k < n; k++) o.push_back(c + dirAt(2 * PI * float(k) / float(n)) * r);
    return o;
}
Ring rounded(vec2 c, float r) {
    Ring o;
    for (int k = 0; k < 12; k++) o.push_back(c + dirAt(PI * float(k) / 6) * (k % 3 ? r * .72f : r));
    return o;
}
Ring foiled(vec2 c, float r, int leaves) {
    // each leaf is a circle that touches its neighbours and the big circle
    const float s = std::sin(PI / float(leaves)), a = r * s / (1 + s), d = r - a, open = PI / 2 + PI / float(leaves);
    Ring o;
    for (int k = 0; k < leaves; k++) {
        const float t = 2 * PI * float(k) / float(leaves) + PI / 2;
        for (int j = -4; j <= 4; j++) o.push_back(c + dirAt(t) * d + dirAt(t + open * float(j) / 4.6f) * a);
    }
    return o;
}
Ring rect(float x0, float x1, float y0, float y1) { return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; }

}  // namespace vv
