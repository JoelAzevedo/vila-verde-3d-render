#include "terrain.h"
#include <sstream>

namespace vv {

bool Dem::parse(const std::string& text) {
    std::istringstream s(text);
    std::string k;
    double nodata = 0;
    s >> k >> nc >> k >> nr >> k >> x0 >> k >> y0 >> k >> cs >> k >> nodata;
    if (!s || nc < 4 || nr < 4) return false;
    z.resize(size_t(nc) * size_t(nr));
    for (float& v : z) s >> v;
    return bool(s);
}
float Dem::sample(double lat, double lon) const {
    double x = (lon - x0) / cs, y = (y0 + (nr - 1) * cs - lat) / cs;
    int c = int(std::floor(x)), r = int(std::floor(y));
    float fx = float(x - c), fy = float(y - r);
    auto B = [](float t, float* w) {
        float u = 1 - t;
        w[0] = u * u * u / 6;
        w[1] = (3 * t * t * t - 6 * t * t + 4) / 6;
        w[2] = (-3 * t * t * t + 3 * t * t + 3 * t + 1) / 6;
        w[3] = t * t * t / 6;
    };
    float wx[4], wy[4];
    B(fx, wx);
    B(fy, wy);
    float s = 0;
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++)
            s += wx[i] * wy[j] *
                 z[size_t(clampv(r + j - 1, 0, nr - 1)) * size_t(nc) + size_t(clampv(c + i - 1, 0, nc - 1))];
    return s;
}

void Terrain::widen(const std::function<bool(vec2)>& fine) {
    for (int b = 0; b < TILES; b++)
        for (int a = 0; a < TILES; a++) {
            const int i0 = a * TILE, j0 = b * TILE;
            if (!(wide[size_t(b) * TILES + size_t(a)] = !fine(pos(i0 + TILE / 2, j0 + TILE / 2)))) continue;
            for (int j = j0; j < j0 + TILE; j += 2)
                for (int i = i0; i < i0 + TILE; i += 2) {
                    const float A = H(i, j), B = H(i + 2, j), C = H(i + 2, j + 2), D = H(i, j + 2);
                    H(i + 1, j) = (A + B) / 2, H(i, j + 1) = (A + D) / 2, H(i + 1, j + 1) = (A + C) / 2;
                    H(i + 2, j + 1) = (B + C) / 2, H(i + 1, j + 2) = (D + C) / 2;
                }
        }
}
void Terrain::finish() {
    nrm.resize(h.size() * 3);
    lo = 1e9f;
    hi = -1e9f;
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            const float l = H(std::max(0, i - 1), j), r = H(std::min(N - 1, i + 1), j), d = H(i, std::max(0, j - 1)),
                        u = H(i, std::min(N - 1, j + 1));
            const vec3 n = normalize({l - r, 2 * CELL, u - d});  // world z = -north
            int8_t* o = &nrm[(size_t(j) * N + size_t(i)) * 3];
            o[0] = snorm(n.x), o[1] = snorm(n.y), o[2] = snorm(n.z);
            if (length(pos(i, j)) < MODEL_RADIUS) {
                lo = std::min(lo, H(i, j));
                hi = std::max(hi, H(i, j));
            }
        }
}
float Terrain::at(vec2 p) const {
    float x = clampv((p.x + HALF) / CELL, 0.f, N - 1.001f), y = clampv((p.y + HALF) / CELL, 0.f, N - 1.001f);
    int i = int(x), j = int(y);
    float fx = x - i, fy = y - j;
    float a = H(i, j), c = H(i + 1, j + 1);
    if (fx >= fy) {
        float b = H(i + 1, j);
        return a + (b - a) * fx + (c - b) * fy;
    }
    float d = H(i, j + 1);
    return a + (d - a) * fy + (c - d) * fx;
}
vec3 Terrain::normal(vec2 p) const {
    float x = clampv((p.x + HALF) / CELL, 0.f, N - 1.001f), y = clampv((p.y + HALF) / CELL, 0.f, N - 1.001f);
    int i = int(x), j = int(y);
    float fx = x - i, fy = y - j;
    auto n = [&](int a, int b) {
        const int8_t* o = &nrm[(size_t(b) * N + size_t(a)) * 3];
        return vec3(o[0], o[1], o[2]);
    };
    return normalize(mix(mix(n(i, j), n(i + 1, j), fx), mix(n(i, j + 1), n(i + 1, j + 1), fx), fy));
}
void Terrain::range(const Ring& r, float& mn, float& mx) const {
    mn = 1e9f;
    mx = -1e9f;
    for (size_t i = 0; i < r.size(); i++) {
        vec2 a = r[i], b = r[(i + 1) % r.size()];
        int k = std::max(1, int(length(b - a) / 3));
        for (int s = 0; s < k; s++) {
            float z = at(mix(a, b, float(s) / k));
            mn = std::min(mn, z);
            mx = std::max(mx, z);
        }
    }
}

// Keeps the part of a convex polygon where A*x + B*y + C >= 0.
static int clipHalf(const vec2* in, int n, vec2* out, float A, float B, float C) {
    int m = 0;
    for (int k = 0; k < n; k++) {
        vec2 p = in[k], q = in[(k + 1) % n];
        float dp = A * p.x + B * p.y + C, dq = A * q.x + B * q.y + C;
        if (dp >= 0) out[m++] = p;
        if ((dp > 0 && dq < 0) || (dp < 0 && dq > 0)) out[m++] = p + (q - p) * (dp / (dp - dq));
    }
    return m;
}
static bool tiny(const vec2* p, int n) {
    float a = 0;
    for (int k = 1; k + 1 < n; k++) a += cross(p[k] - p[0], p[k + 1] - p[0]);
    return std::fabs(a) < 2e-5f;
}

// The part of a convex polygon in the band from lo to hi, across x or across y.
static int clipBand(const vec2* in, int n, vec2* out, bool y, float lo, float hi) {
    vec2 t[24];
    n = y ? clipHalf(in, n, t, 0, 1, -lo) : clipHalf(in, n, t, 1, 0, -lo);
    if (n < 3) return 0;
    n = y ? clipHalf(t, n, out, 0, -1, hi) : clipHalf(t, n, out, -1, 0, hi);
    return n < 3 ? 0 : n;
}
void Terrain::split(vec2 a, vec2 b, vec2 c, const Emit& emit) const {
    const vec2 t[3] = {a, b, c};
    vec2 row[24], q[24], half[24], cell[24], w[24];
    auto halves = [&](const vec2* p, int n, float x, float y) {  // either side of the diagonal
        int e = clipHalf(p, n, w, 1, -1, y - x);
        if (e >= 3 && !tiny(w, e)) emit(w, e);
        e = clipHalf(p, n, w, -1, 1, x - y);
        if (e >= 3 && !tiny(w, e)) emit(w, e);
    };
    constexpr float TWO = 2 * CELL;
    auto span = [](const vec2* p, int n, bool y, int& from, int& to) {
        float lo = 1e9f, hi = -1e9f;
        for (int k = 0; k < n; k++) {
            const float v = y ? p[k].y : p[k].x;
            lo = std::min(lo, v), hi = std::max(hi, v);
        }
        from = std::max(0, int(std::floor((lo + HALF) / TWO)));
        to = std::min((N - 1) / 2 - 1, int(std::floor((hi + HALF) / TWO)));
    };
    int j0, j1, i0, i1;
    span(t, 3, true, j0, j1);
    for (int j = j0; j <= j1; j++) {
        const float y = float(j) * TWO - HALF;
        const int n = clipBand(t, 3, row, true, y, y + TWO);
        if (!n) continue;
        span(row, n, false, i0, i1);
        for (int i = i0; i <= i1; i++) {
            const float x = float(i) * TWO - HALF;
            const int m = clipBand(row, n, q, false, x, x + TWO);
            if (!m) continue;
            if (isWide(2 * i, 2 * j)) {
                halves(q, m, x, y);
                continue;
            }
            for (int v = 0; v < 2; v++) {
                const float y0 = y + float(v) * CELL;
                const int h2 = clipBand(q, m, half, true, y0, y0 + CELL);
                if (!h2) continue;
                for (int u = 0; u < 2; u++) {
                    const float x0 = x + float(u) * CELL;
                    if (const int c2 = clipBand(half, h2, cell, false, x0, x0 + CELL)) halves(cell, c2, x0, y0);
                }
            }
        }
    }
}
void Terrain::splitLine(vec2 a, vec2 b, std::vector<float>& t) const {
    t.clear();
    t.push_back(0);
    vec2 A = (a + vec2(HALF, HALF)) / CELL, B = (b + vec2(HALF, HALF)) / CELL;
    auto cuts = [&](float p, float q) {
        if (std::fabs(q - p) < 1e-6f) return;
        for (int k = int(std::ceil(std::min(p, q))); k <= int(std::floor(std::max(p, q))); k++) {
            float s = (k - p) / (q - p);
            if (s > 1e-4f && s < 1 - 1e-4f) t.push_back(s);
        }
    };
    cuts(A.x, B.x);
    cuts(A.y, B.y);
    cuts(A.x - A.y, B.x - B.y);
    std::sort(t.begin(), t.end());
    t.push_back(1);
}
const Terrain::Deck* Terrain::deckAt(vec2 p) const {
    for (auto& d : decks)
        if (length(p - d.c) < d.rad && inside(d.r, p)) return &d;
    return nullptr;
}
void Terrain::drape(const Poly& p, Mesh& m, Mat mat, Color c, float lift) const {
    vec2 lo, hi;
    if (!decks.empty()) bounds(p.outer, lo, hi);
    Paths rest;
    bool cut = false;
    for (auto& d : decks) {
        if (lo.x > d.c.x + d.rad || hi.x < d.c.x - d.rad || lo.y > d.c.y + d.rad || hi.y < d.c.y - d.rad) continue;
        const Paths all = cut ? rest : toPaths(p), ring{toPath(d.r)};
        const Polys on = toPolys(intersect(all, ring));
        if (on.empty()) continue;
        for (auto& q : on) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(q, v, ix);
            const uint32_t f = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(toWorld(a, d.z + lift), {0, 1, 0}, mat, a.x, a.y, c);
            for (uint32_t k : ix) m.i.push_back(f + k);
        }
        rest = subtract(all, ring);
        cut = true;
    }
    if (!cut) return drapeGrid(p, m, mat, c, lift);
    for (auto& q : toPolys(rest)) drapeGrid(q, m, mat, c, lift);
}
void Terrain::drapeGrid(const Poly& p, Mesh& m, Mat mat, Color c, float lift) const {
    std::unordered_map<uint64_t, uint32_t> seen;
    std::vector<uint32_t> idx;
    Ring v;
    auto vert = [&](vec2 q) {
        uint64_t key =
            uint64_t(uint32_t(std::lround(q.x * 200) + (1 << 20))) << 32 | uint32_t(std::lround(q.y * 200) + (1 << 20));
        auto it = seen.find(key);
        if (it != seen.end()) return it->second;
        return seen[key] = m.vert(toWorld(q, at(q) + lift), normal(q), mat, q.x, q.y, c);
    };
    auto fan = [&](const vec2* q, int n) {
        uint32_t f = vert(q[0]), b = vert(q[1]);
        for (int s = 2; s < n; s++) {
            uint32_t d = vert(q[s]);
            if (f != b && b != d && f != d) m.tri(f, b, d);
            b = d;
        }
    };
    auto cutUp = [&](const Poly& q) {
        triangulate(q, v, idx);
        for (size_t k = 0; k + 2 < idx.size(); k += 3) split(v[idx[k]], v[idx[k + 1]], v[idx[k + 2]], fan);
    };
    vec2 lo, hi;
    bounds(p.outer, lo, hi);
    if (p.holes.empty() && p.outer.size() <= 6 && hi.x - lo.x < 12 && hi.y - lo.y < 12) {
        cutUp(p);
        return;
    }
    // Larger shapes are cut into grid cells first: far fewer slivers than triangulating the whole outline.
    auto lay = [&](const Paths& cell, float x, float y, float size) {
        if (cell.empty()) return;
        if (cell.size() > 1) {
            for (auto& q : toPolys(cell)) cutUp(q);
            return;
        }
        Poly q;
        for (auto& t : cell[0]) q.outer.push_back({float(t.x / 1000.), float(t.y / 1000.)});
        const float a = signedArea(q.outer);
        if (a < 1e-4f) return;
        if (a < size * size - 1e-3f) return cutUp(q);
        const vec2 A(x, y), B(x + size, y), C(x + size, y + size), D(x, y + size), t0[3] = {A, B, C}, t1[3] = {A, C, D};
        fan(t0, 3);
        fan(t1, 3);
    };
    constexpr float TWO = 2 * CELL;
    const Paths all = toPaths(p);
    const int last = (N - 1) / 2 - 1, j0 = std::max(0, int(std::floor((lo.y + HALF) / TWO))),
              j1 = std::min(last, int(std::floor((hi.y + HALF) / TWO))),
              i0 = std::max(0, int(std::floor((lo.x + HALF) / TWO))),
              i1 = std::min(last, int(std::floor((hi.x + HALF) / TWO)));
    for (int j = j0; j <= j1; j++) {
        const float y = float(j) * TWO - HALF;
        const Paths row = clipRect(all, {lo.x - 1, y}, {hi.x + 1, y + TWO});
        if (row.empty()) continue;
        for (int i = i0; i <= i1; i++) {
            const float x = float(i) * TWO - HALF;
            const Paths cell = clipRect(row, {x, y}, {x + TWO, y + TWO});
            if (cell.empty()) continue;
            if (isWide(2 * i, 2 * j)) lay(cell, x, y, TWO);
            else
                for (int k = 0; k < 4; k++) {
                    const vec2 o(x + float(k & 1) * CELL, y + float(k >> 1) * CELL);
                    lay(clipRect(cell, o, o + vec2(CELL, CELL)), o.x, o.y, CELL);
                }
        }
    }
}
void Terrain::drapeEdge(const Ring& r, Mesh& m, Mat mat, Color c, float z0, float z1) const {
    std::vector<float> t;
    float run = 0;
    for (size_t k = 0; k < r.size(); k++) {
        vec2 a = r[k], b = r[(k + 1) % r.size()];
        float L = length(b - a);
        if (L < 1e-3f) continue;
        vec2 n = perpR((b - a) / L);
        splitLine(a, b, t);
        for (size_t s = 0; s + 1 < t.size(); s++) {
            vec2 p = mix(a, b, t[s]), q = mix(a, b, t[s + 1]);
            float hp = at(p), hq = at(q);
            m.quad(toWorld(p, hp + z0), toWorld(q, hq + z0), toWorld(q, hq + z1), toWorld(p, hp + z1), {n.x, 0, -n.y},
                   mat, c, {run + L * t[s], z0}, {run + L * t[s + 1], z1});
        }
        run += L;
    }
}

}  // namespace vv
