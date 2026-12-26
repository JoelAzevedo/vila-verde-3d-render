// Ground surface: heights from a satellite and from surveyors, graded around streets, pitches and streams; and the
// maps of the ground.
#pragma once
#include "mesh.h"
#include "osm.h"
#include "poly.h"

namespace vv {

struct Dem {  // ESRI ASCII grid in degrees
    int nc = 0, nr = 0;
    double x0 = 0, y0 = 0, cs = 0;
    std::vector<float> z;
    bool parse(const std::string& text);
    float sample(double lat, double lon) const;  // cubic B-spline
    bool holds(double lat, double lon) const {   // with a cell to spare on every side
        return lon > x0 + cs && lon < x0 + (nc - 2) * cs && lat > y0 + cs && lat < y0 + (nr - 2) * cs;
    }
};

// Regular grid of square cells, each split along its SW-NE diagonal. at() returns exactly the
// height of the rendered triangles, so anything draped with it lies on the ground without gaps.
// Out in the country four cells make one: there the points between lie on the lines and faces of the wider grid.
struct Terrain {
    static constexpr float CELL = 2.5f;
    static constexpr int TILE = 32, TILES = LIGHT ? 10 : 70,
                         N = TILE * TILES + 1;  // tiles of 80 m are either fine or wide
    static constexpr float HALF = CELL * (N - 1) / 2;
    static_assert(HALF > MODEL_RADIUS + 5 && TILES % 2 == 0);
    std::vector<float> h;
    std::vector<int8_t> nrm;                                                     // three for each point
    std::vector<uint8_t> wide = std::vector<uint8_t>(size_t(TILES) * TILES, 0);  // of a tile: its cells are 5 m
    float lo = 0, hi = 0;
    struct Deck {  // level ground held by walls, higher than the grid below it
        Ring r;
        vec2 c;
        float rad, z;
        bool pit = false;    // or lower than it: a stairwell let into the ground
        bool drawn = false;  // comes from data/traced.geojson
    };
    std::vector<Deck> decks;
    const Deck* deckAt(vec2 p) const;
    float& H(int i, int j) { return h[size_t(j) * N + size_t(i)]; }
    float H(int i, int j) const { return h[size_t(j) * N + size_t(i)]; }
    vec2 pos(int i, int j) const { return {i * CELL - HALF, j * CELL - HALF}; }
    bool isWide(int i, int j) const { return wide[size_t(j / TILE) * TILES + size_t(i / TILE)]; }  // of a cell
    // Calls f(point, height) for the points of the grid inside a box.
    template <class F>
    void each(vec2 from, vec2 to, F f) {
        const int i0 = std::max(0, int(std::ceil((from.x + HALF) / CELL))),
                  i1 = std::min(N - 1, int(std::floor((to.x + HALF) / CELL))),
                  j0 = std::max(0, int(std::ceil((from.y + HALF) / CELL))),
                  j1 = std::min(N - 1, int(std::floor((to.y + HALF) / CELL)));
        for (int j = j0; j <= j1; j++)
            for (int i = i0; i <= i1; i++) f(pos(i, j), H(i, j));
    }
    void widen(const std::function<bool(vec2)>& fine);  // makes every tile wide whose middle is not to stay fine
    void finish();                                      // normals and range
    float at(vec2 p) const;
    vec3 normal(vec2 p) const;
    void range(const Ring& r, float& mn, float& mx) const;  // lowest and highest ground along an outline

    using Emit = std::function<void(const vec2*, int)>;
    void split(vec2 a, vec2 b, vec2 c, const Emit& emit) const;   // cut a triangle along the grid facets
    void splitLine(vec2 a, vec2 b, std::vector<float>& t) const;  // parameters where a segment crosses facets
    void drape(const Poly& p, Mesh& m, Mat mat, Color c, float lift = 0) const;          // lay a polygon on the ground
    void drapeGrid(const Poly& p, Mesh& m, Mat mat, Color c, float lift) const;          // the same without the decks
    void drapeEdge(const Ring& r, Mesh& m, Mat mat, Color c, float z0, float z1) const;  // vertical faces around it
};

// Square raster used for ground colours, occupancy tests and the small map.
template <class T>
struct Raster {
    int n;
    float cell, half;
    vec2 mid;
    std::vector<T> d;
    Raster(int N, float c, T init = T(), vec2 m = {})
        : n(N), cell(c), half(N * c / 2), mid(m), d(size_t(N) * size_t(N), init) {}
    bool in(int i, int j) const { return i >= 0 && j >= 0 && i < n && j < n; }
    T& at(int i, int j) { return d[size_t(j) * size_t(n) + size_t(i)]; }
    const T& at(int i, int j) const { return d[size_t(j) * size_t(n) + size_t(i)]; }
    int ix(float x) const { return int(std::floor((x - mid.x + half) / cell)); }
    int iy(float y) const { return int(std::floor((y - mid.y + half) / cell)); }
    vec2 centre(int i, int j) const { return {(i + .5f) * cell - half + mid.x, (j + .5f) * cell - half + mid.y}; }
    bool holds(vec2 p) const { return std::fabs(p.x - mid.x) < half && std::fabs(p.y - mid.y) < half; }
    size_t near(vec2 p) const {  // number of the cell at a point, or of the nearest one
        return size_t(clampv(iy(p.y), 0, n - 1)) * size_t(n) + size_t(clampv(ix(p.x), 0, n - 1));
    }
    T get(vec2 p, T def = T()) const {
        int i = ix(p.x), j = iy(p.y);
        return in(i, j) ? at(i, j) : def;
    }
    template <class F>
    void fill(const Poly& p, F f) {  // even-odd scanline at pixel centres
        vec2 lo, hi;
        bounds(p.outer, lo, hi);
        if (hi.x < mid.x - half || lo.x > mid.x + half) return;
        const float left = half - mid.x;
        std::vector<float> xs;
        for (int j = std::max(0, iy(lo.y)); j <= std::min(n - 1, iy(hi.y)); j++) {
            float y = (j + .5f) * cell - half + mid.y;
            xs.clear();
            auto scan = [&](const Ring& r) {
                for (size_t a = 0, b = r.size() - 1; a < r.size(); b = a++)
                    if ((r[a].y > y) != (r[b].y > y))
                        xs.push_back((r[b].x - r[a].x) * (y - r[a].y) / (r[b].y - r[a].y) + r[a].x);
            };
            scan(p.outer);
            for (auto& h : p.holes) scan(h);
            std::sort(xs.begin(), xs.end());
            for (size_t k = 0; k + 1 < xs.size(); k += 2)
                for (int i = std::max(0, int(std::ceil((xs[k] + left) / cell - .5f))),
                         e = std::min(n - 1, int(std::floor((xs[k + 1] + left) / cell - .5f)));
                     i <= e; i++)
                    f(at(i, j), i, j);
        }
    }
    template <class F>
    void stroke(vec2 a, vec2 b, float r, F f) {  // f(pixel, distance, t, i, j) within r of the segment
        for (int j = std::max(0, iy(std::min(a.y, b.y) - r)); j <= std::min(n - 1, iy(std::max(a.y, b.y) + r)); j++)
            for (int i = std::max(0, ix(std::min(a.x, b.x) - r)); i <= std::min(n - 1, ix(std::max(a.x, b.x) + r));
                 i++) {
                float t, q = distToSegment(centre(i, j), a, b, &t);
                if (q <= r) f(at(i, j), q, t, i, j);
            }
    }
};

// The maps of the ground come in sheets: the whole circle in wide cells, the town in cells of a metre, and small fine
// ones round places that are looked at closely. The finest one that holds a point counts.
struct Sheet {
    vec2 mid;
    float cell;
    int n;  // a multiple of 32
    constexpr float half() const { return float(n) * cell / 2; }
};
constexpr int SHEET_N = LIGHT ? 800 : 2048;
constexpr float TOWN_HALF = float(SHEET_N / 2), WIDE_CELL = LIGHT ? 1.05f : 2.75f, WIDE_HALF = SHEET_N * WIDE_CELL / 2;
// The sheet round the sanctuary of Alívio lies in the south-western corner of the wide one, which the circle leaves
// empty.
constexpr Sheet SHEETS[] = {
    {{0, 0}, 1, SHEET_N},
    {{0, 0}, WIDE_CELL, SHEET_N},
#ifndef VV_LIGHT
    {{170, -2549}, 1, 288},
#endif
};
constexpr int SHEET_TOWN = 0, SHEET_WIDE = 1, SHEET_COUNT = int(sizeof SHEETS / sizeof *SHEETS);
inline int sheetAt(vec2 p) {
    for (int k = SHEET_WIDE + 1; k < SHEET_COUNT; k++)
        if (const float h = SHEETS[k].half() - 2;
            std::fabs(p.x - SHEETS[k].mid.x) < h && std::fabs(p.y - SHEETS[k].mid.y) < h)
            return k;
    return std::fabs(p.x) < TOWN_HALF - 1 && std::fabs(p.y) < TOWN_HALF - 1 ? SHEET_TOWN : SHEET_WIDE;
}
template <class T>
struct Sheets {  // one kind of map on all of them, `finer` times as fine as the sheets themselves
    std::vector<Raster<T>> s;
    explicit Sheets(T init = T(), int finer = 1) {
        for (const Sheet& k : SHEETS) s.emplace_back(k.n * finer, k.cell / float(finer), init, k.mid);
    }
    Raster<T>& operator[](int k) { return s[size_t(k)]; }
    const Raster<T>& operator[](int k) const { return s[size_t(k)]; }
    T get(vec2 p, T def = T()) const { return s[size_t(sheetAt(p))].get(p, def); }
    template <class F>
    void fill(const Poly& p, F f) {
        for (auto& r : s) r.fill(p, [&](T& c, int, int) { f(c); });
    }
    template <class F>
    void stroke(vec2 a, vec2 b, float w, F f) {
        for (auto& r : s) r.stroke(a, b, w, [&](T& c, float, float, int, int) { f(c); });
    }
};

}  // namespace vv
