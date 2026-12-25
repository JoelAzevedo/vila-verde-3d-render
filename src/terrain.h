// Ground surface: NASA SRTM heights, de-noised, then graded around streets, pitches and streams.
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
    void smooth(float sigmaCells);
    float sample(double lat, double lon) const;  // cubic B-spline
};

// Regular grid of square cells, each split along its SW-NE diagonal. at() returns exactly the
// height of the rendered triangles, so anything draped with it lies on the ground without gaps.
struct Terrain {
    static constexpr float CELL = 2.5f * REACH;
    static constexpr int N = 813;
    static constexpr float HALF = CELL * (N - 1) / 2;
    std::vector<float> h;
    std::vector<vec3> nrm;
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
    void fromDem(const Dem& d, const Projection& p);
    void finish();  // normals and range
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

// Square raster centred on the origin, used for ground colours, occupancy tests and the minimap.
template <class T>
struct Raster {
    int n;
    float cell, half;
    std::vector<T> d;
    Raster(int N, float c, T init = T()) : n(N), cell(c), half(N * c / 2), d(size_t(N) * size_t(N), init) {}
    bool in(int i, int j) const { return i >= 0 && j >= 0 && i < n && j < n; }
    T& at(int i, int j) { return d[size_t(j) * size_t(n) + size_t(i)]; }
    const T& at(int i, int j) const { return d[size_t(j) * size_t(n) + size_t(i)]; }
    int ix(float v) const { return int(std::floor((v + half) / cell)); }
    vec2 centre(int i, int j) const { return {(i + .5f) * cell - half, (j + .5f) * cell - half}; }
    T get(vec2 p, T def = T()) const {
        int i = ix(p.x), j = ix(p.y);
        return in(i, j) ? at(i, j) : def;
    }
    template <class F>
    void fill(const Poly& p, F f) {  // even-odd scanline at pixel centres
        vec2 lo, hi;
        bounds(p.outer, lo, hi);
        std::vector<float> xs;
        for (int j = std::max(0, ix(lo.y)); j <= std::min(n - 1, ix(hi.y)); j++) {
            float y = (j + .5f) * cell - half;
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
                for (int i = std::max(0, int(std::ceil((xs[k] + half) / cell - .5f))),
                         e = std::min(n - 1, int(std::floor((xs[k + 1] + half) / cell - .5f)));
                     i <= e; i++)
                    f(at(i, j), i, j);
        }
    }
    template <class F>
    void stroke(vec2 a, vec2 b, float r, F f) {  // f(pixel, distance, t, i, j) within r of the segment
        for (int j = std::max(0, ix(std::min(a.y, b.y) - r)); j <= std::min(n - 1, ix(std::max(a.y, b.y) + r)); j++)
            for (int i = std::max(0, ix(std::min(a.x, b.x) - r)); i <= std::min(n - 1, ix(std::max(a.x, b.x) + r));
                 i++) {
                float t, q = distToSegment(centre(i, j), a, b, &t);
                if (q <= r) f(at(i, j), q, t, i, j);
            }
    }
};

}  // namespace vv
