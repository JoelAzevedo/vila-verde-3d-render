// Stones laid one by one: used by the old gateway, the old church and the granite manor.
#include "carve.h"

namespace vv {

// Pieces cut along a line drawn on the front: y to the right, z up; they reach from x0 at the back to x1.
void stoneSlab(const Site& s, Ring q, float x0, float x1, Color c, float soft, bool back) {
    makeCCW(q);
    const size_t n = q.size();
    Ring face = q;
    if (soft > 0) {  // the edges of a block that has stood in the rain for centuries
        const Paths in = inflate({toPath(q)}, -soft, true);
        const Polys p = toPolys(in);
        if (p.size() == 1 && p[0].holes.empty() && p[0].outer.size() == n) {
            // start with the corner that belongs to the first one of the outline
            size_t k = 0;
            for (size_t i = 1; i < n; i++)
                if (length(p[0].outer[i] - q[0]) < length(p[0].outer[k] - q[0])) k = i;
            for (size_t i = 0; i < n; i++) face[i] = p[0].outer[(i + k) % n];
        } else soft = 0;
    }
    Ring v;
    std::vector<uint32_t> idx;
    triangulate(Poly{face, {}}, v, idx);
    for (int e = 0; e < (back ? 2 : 1); e++) {
        const float x = e ? x0 : x1, d = e ? -1.f : 1.f;
        const uint32_t k = uint32_t(s.m.v.size());
        for (vec2 p : v) s.m.vert(s.P(x, p.x, p.y), s.D(d, 0), M_GRANITE, p.x * d, p.y, c);
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            const vec2 a = v[idx[i]], b = v[idx[i + 1]], g = v[idx[i + 2]];
            const bool turn = (cross(b - a, g - a) < 0) != (e == 1);
            s.m.tri(k + idx[i], k + idx[i + (turn ? 2 : 1)], k + idx[i + (turn ? 1 : 2)]);
        }
    }
    float u = 0;
    for (size_t i = 0; i < n; i++) {
        const size_t j = (i + 1) % n;
        const vec2 a = q[i], b = q[j], g = face[i], h = face[j];
        const float l = length(b - a);
        if (l < 1e-4f) continue;
        const vec2 o((b.y - a.y) / l, -(b.x - a.x) / l);  // outwards
        const vec3 N = s.D(0, o.x, o.y);
        const float f0 = back ? x0 + soft : x0, f1 = x1 - soft;
        s.m.quad(s.P(f1, a.x, a.y), s.P(f0, a.x, a.y), s.P(f0, b.x, b.y), s.P(f1, b.x, b.y), N, M_GRANITE, c, {0, u},
                 {x1 - x0, u + l});
        if (soft > 0)
            for (int e = 0; e < (back ? 2 : 1); e++) {
                const float xe = e ? x0 : x1, xf = e ? f0 : f1;
                const vec3 M = normalize(N + s.D(e ? -1.f : 1.f, 0));
                const vec3 A = s.P(xf, a.x, a.y), B = s.P(xf, b.x, b.y), G = s.P(xe, g.x, g.y), H = s.P(xe, h.x, h.y);
                if (e) s.m.quad(B, A, G, H, M, M_GRANITE, c.scale(.94f), {u, 0}, {u + l, .02f});
                else s.m.quad(A, B, H, G, M, M_GRANITE, c.scale(.94f), {u, 0}, {u + l, .02f});
            }
        u += l;
    }
}
// Blocks in courses that fill an outline; a dark core shows in the joints. With `odd` more than nothing some blocks are
// two thin ones instead, as in walls built of what was at hand.
void masonry(const Site& s, const Paths& whole, float x0, float x1, const std::vector<float>& courses, float block,
             Color c, Rng& g, float odd, Color core, bool back) {
    const float t = .022f;
    vec2 lo(1e9f, 1e9f), hi(-1e9f, -1e9f);
    for (const Poly& p : toPolys(inflate(whole, -t, true))) {  // the core, with its openings
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        for (int e = 0; e < (back ? 2 : 1); e++) {
            const uint32_t k = uint32_t(s.m.v.size());
            for (vec2 q : v)
                s.m.vert(s.P(e ? x0 + t : x1 - t, q.x, q.y), s.D(e ? -1.f : 1.f, 0), M_GRANITE, q.x, q.y, core);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const vec2 a = v[ix[i]], b = v[ix[i + 1]], d = v[ix[i + 2]];
                const bool turn = (cross(b - a, d - a) < 0) != (e == 1);
                s.m.tri(k + ix[i], k + ix[i + (turn ? 2 : 1)], k + ix[i + (turn ? 1 : 2)]);
            }
        }
        auto rim = [&](const Ring& r) {
            for (size_t i = 0; i < r.size(); i++) {
                const vec2 a = r[i], b = r[(i + 1) % r.size()];
                const float l = length(b - a);
                if (l > 1e-4f)
                    s.m.quad(s.P(x1 - t, a.x, a.y), s.P(x0 + t, a.x, a.y), s.P(x0 + t, b.x, b.y), s.P(x1 - t, b.x, b.y),
                             s.D(0, (b.y - a.y) / l, -(b.x - a.x) / l), M_GRANITE, core, {0, 0}, {x1 - x0, l});
            }
        };
        rim(p.outer);
        for (const Ring& h : p.holes) rim(h);
    }
    for (const Poly& p : toPolys(whole))
        for (vec2 q : p.outer)
            lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}, hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)};
    auto lay = [&](float y0, float y1, float z0, float z1) {
        const Color tone = c.scale(g.range(.84f, 1.08f) * (z0 < .4f ? .92f : 1.f));
        const Color own =
            odd > 0 ? mix(tone, Color(int(tone.r * 1.02f), int(tone.g * .97f), int(tone.b * .91f)), g.f()) : tone;
        const float a = x0 + g.range(0, .012f), b = x1 - g.range(0, odd > 0 ? .02f : .012f);
        const Ring cell = {{y0, z0}, {y1, z0}, {y1, z1}, {y0, z1}};
        for (const Poly& p : toPolys(inflate(intersect(whole, {toPath(cell)}), odd > 0 ? -.008f : -.005f, true)))
            if (areaOf(p.outer) > .004f) stoneSlab(s, simplify(p.outer, .002f), a, b, own, s.fine ? .014f : 0, back);
    };
    float z = lo.y - .3f;
    for (size_t i = 0; z < hi.y; i++) {
        const float next = i < courses.size() ? courses[i] : z + .5f;
        float y = lo.x - block * g.range(.1f, .6f);
        while (y < hi.x) {
            float e = y + block * g.range(.8f, 1.25f);
            if (odd > 0 && g.f() < .3f) e = y + block * g.range(.45f, .7f);
            if (hi.x - e < block * .3f) e = hi.x + 1;
            if (odd > 0 && g.f() < odd && next - z > .3f) {
                const float mid = lerp(z, next, g.range(.36f, .64f));
                lay(y, e, z, mid), lay(y, e, mid, next);
            } else lay(y, e, z, next);
            y = e;
        }
        z = next;
    }
}

// An old wall of stones of every size, packed with splinters: rough courses that wander up and down, between two big
// stones often a stack of small ones, flat pieces where a stone is too low. `high` is the usual height of a course,
// `neat` how well the stones fit: 0 for field stones, 1 for hewn blocks. The faces lie about x1.
void rubble(const Site& s, const Paths& whole, float x1, float high, float neat, Color c, Color earth, Rng& g) {
    vec2 lo(1e9f, 1e9f), hi(-1e9f, -1e9f);
    const float deep = .034f;
    for (const Poly& p : toPolys(whole)) {
        for (vec2 q : p.outer)
            lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}, hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)};
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        const uint32_t k = uint32_t(s.m.v.size());
        for (vec2 q : v) s.m.vert(s.P(x1 - deep, q.x, q.y), s.D(1, 0), M_GRANITE, q.x, q.y, earth);
        for (size_t i = 0; i + 2 < ix.size(); i += 3) {
            const bool turn = cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0;
            s.m.tri(k + ix[i], k + ix[i + (turn ? 2 : 1)], k + ix[i + (turn ? 1 : 2)]);
        }
    }
    const float wander = .05f * (1 - .7f * neat);
    auto warp = [&](vec2 p) {
        return vec2(p.x + wander * .5f * std::sin(p.y * 2.3f + p.x * .7f),
                    p.y + wander * (std::sin(p.x * 1.7f + p.y * .9f) + .7f * std::sin(p.x * 3.9f - p.y * 1.3f + 2)));
    };
    auto stone = [&](float y0, float y1, float z0, float z1, bool small) {
        const float w = y1 - y0, h = z1 - z0, less = std::min(w, h);
        if (less < .025f) return;
        const float gap = (small ? .005f : .006f) * (1 - .4f * neat), cutTo = lerp(small ? .32f : .2f, .09f, neat);
        Ring q;
        const vec2 at[4] = {{y0 + gap, z0 + gap}, {y1 - gap, z0 + gap}, {y1 - gap, z1 - gap}, {y0 + gap, z1 - gap}};
        for (int k = 0; k < 4; k++) {  // corners knocked off, sides not quite straight
            const vec2 a = at[k], in = normalize(at[(k + 3) & 3] - a), out = normalize(at[(k + 1) & 3] - a);
            const float r = less * g.range(.05f, cutTo), wob = less * .07f * (1 - .6f * neat);
            q.push_back(a + in * r + out * (g.f() * wob));
            q.push_back(a + out * (r * g.range(.6f, 1.3f)) + in * (g.f() * wob));
        }
        Color t = c.scale(lerp(g.range(.84f, 1.08f), g.range(.92f, 1.05f), neat));
        const float kind = g.f();
        if (kind < .05f) t = Color(int(t.r * 1.f), int(t.g * .92f), int(t.b * .8f));  // rust in the stone
        else if (kind < .35f) t = Color(int(t.r * .96f), int(t.g * .975f), int(t.b * .99f));
        else if (kind < .55f) t = Color(int(t.r * 1.02f), int(t.g * 1.f), int(t.b * .94f));
        const float face = x1 + g.range(-.014f, small ? .004f : .016f) * (1.2f - .8f * neat);
        for (vec2& p : q) p = warp(p);
        for (const Poly& p : toPolys(intersect(whole, {toPath(q)}))) {
            const Ring o = simplify(p.outer, .003f);
            const size_t n = o.size();
            if (n < 3 || areaOf(o) < .0008f) continue;
            const float round = std::min(small ? .009f : .016f - .007f * neat, less * .16f);
            const vec2 mid = centroid(o);
            Ring f = Site::grown(o, -round);
            for (size_t i = 0; i < n; i++)  // a cut stone may be narrower than its rounding
                if (length(f[i] - o[i]) > round * 3) f[i] = mix(o[i], mid, .2f);
            // the face swells a little: the normals lean outwards
            auto point = [&](vec2 e) {
                const vec2 d = (e - mid) / std::max(.05f, length(e - mid));
                return s.m.vert(s.P(face, e.x, e.y), normalize(s.D(1, d.x * .3f, d.y * .3f)), M_GRANITE, e.x, e.y, t);
            };
            bool bulging = true;
            for (size_t i = 0; i < n; i++)
                bulging = bulging && cross(f[(i + 1) % n] - f[i], f[(i + 2) % n] - f[(i + 1) % n]) > -1e-5f;
            if (bulging) {
                const uint32_t k = s.m.vert(s.P(face, mid.x, mid.y), s.D(1, 0), M_GRANITE, mid.x, mid.y, t);
                for (vec2 e : f) point(e);
                for (uint32_t i = 0; i < n; i++) s.m.tri(k, k + 1 + i, k + 1 + (i + 1) % uint32_t(n));
            } else {  // cut to fit round a frame
                Ring v;
                std::vector<uint32_t> ix;
                triangulate({f, {}}, v, ix);
                const uint32_t k = uint32_t(s.m.v.size());
                for (vec2 e : v) point(e);
                for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                    const bool turn = cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0;
                    s.m.tri(k + ix[i], k + ix[i + (turn ? 2 : 1)], k + ix[i + (turn ? 1 : 2)]);
                }
            }
            const Color side = t.scale(.8f);
            for (size_t i = 0; i < n; i++) {
                const size_t j = (i + 1) % n;
                const vec3 A = s.P(x1 - deep, o[i].x, o[i].y), B = s.P(x1 - deep, o[j].x, o[j].y),
                           C = s.P(face, f[j].x, f[j].y), D = s.P(face, f[i].x, f[i].y);
                const vec3 N = cross(B - A, D - A);
                if (length(N) > 1e-7f) s.m.quad(A, B, C, D, normalize(N), M_GRANITE, side, {0, 0}, {.1f, .03f});
            }
        }
    };
    auto splinters = [&](float y0, float y1, float z0, float z1) {  // flat pieces side by side
        for (float y = y0; y < y1 - .02f;) {
            float e = y + g.range(.1f, .34f);
            if (y1 - e < .08f) e = y1;
            stone(y, e, z0, z1, true);
            y = e;
        }
    };
    for (float z = lo.y - g.range(.05f, .25f); z < hi.y;) {
        const float h = high * lerp(g.range(.55f, 1.35f), g.range(.86f, 1.12f), neat), top = z + h;
        for (float y = lo.x - g.range(.05f, .5f); y < hi.x;) {
            const float w = std::max(.16f, h * lerp(g.range(.8f, 2.9f), g.range(1.4f, 3.1f), neat)), e = y + w;
            const float own = g.f() < lerp(.45f, .72f, neat) ? 1.f : g.range(.68f, .86f);
            if (own < 1 && g.f() < .5f) {
                stone(y, e, z, z + h * own, false);
                splinters(y, e, z + h * own, top);
            } else if (own < 1) {
                stone(y, e, top - h * own, top, false);
                splinters(y, e, z, top - h * own);
            } else stone(y, e, z, top, false);
            y = e;
            if (g.f() < lerp(.62f, .34f, neat)) {  // a stack of small ones
                const float t = g.range(.06f, lerp(.17f, .1f, neat));
                for (float up = z; up < top - .02f;) {
                    float next = up + g.range(.05f, .16f);
                    if (top - next < .05f) next = top;
                    stone(y, y + t, up, next, true);
                    up = next;
                }
                y += t;
            }
        }
        z = top;
    }
}

}  // namespace vv
