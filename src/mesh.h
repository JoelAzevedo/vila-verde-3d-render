// Vertex format, material list and a small mesh builder.
#pragma once
#include "core.h"

namespace vv {

// Materials below MAT_TEXTURED are layers of the texture array (textures.cpp);
// the rest are drawn by special cases in the surface shader (shaders.h).
enum Mat : uint8_t {
    M_PLASTER,
    M_ASHLAR,
    M_GRANITE,
    M_TILE,
    M_ASPHALT,
    M_SETT,  // granite setts; like M_CUBES laid at an angle: alpha 0..254 is 0..180 degrees
    M_CALCADA,
    M_PAVER,
    M_METAL,
    M_AZULEJO,
    M_BRICK,
    M_WOOD,
    M_BARK,
    M_CONCRETE,
    M_GRASS,
    M_FOREST,
    M_SOIL,
    M_GRAVEL,
    M_CROP,
    M_HEDGE,
    M_ROCK,
    M_TURF,
    M_SPLIT,     // split-faced granite blocks
    M_GTILE,     // glazed wall tiles, 20 x 12 cm
    M_RUBBLE,    // old granite walls of blocks of every size
    M_CUBES,     // granite cubes of the pavements
    M_DOLL,      // paint of the doll in the playground: her front and everything small;
    M_DOLLBACK,  // her back. Alpha tells how open to the sky each point is, see figures.h
    M_LOZENGE,   // blue and white wall tiles with a pattern of lozenges
    M_ROSETTE,   // grey-blue and brown ones with stars
    M_CAST,      // rough-cast: render with lumps the size of a hazelnut
    M_BLOCKS,    // old fronts: big squared granite blocks in uneven courses
    MAT_TEXTURED,
    M_PLAIN = 32,
    M_GLASS,
    M_SHOP,
    M_FACADE,
    M_DOOR,
    M_RAIL,
    M_WATER,
    M_LAMP,
    M_CAR,
    M_SOLAR,
    M_POOL,
    M_STAINED,
    M_LEAF,
    M_FENCE,
    M_CURTAIN,  // tinted band windows; alpha is the distance between mullions in 1/50 m
    M_SLATS,    // blinds, louvres, roller shutters; alpha is the height of one slat in 4 mm
    M_STEEL,    // painted or zinc-coated steel: pipes, handrails
    M_CLOTH,    // awnings
    M_PAINT,    // road markings
    M_SQUARES,  // white square tiles with dark joints
    M_SLABS,    // facing of smooth stone slabs, 1 x .5 m
    // of cars and people; these keep the direction they face in the texture coordinates, alpha is the gloss
    M_TRIM,      // plastic, rubber, cloth, lamps
    M_ALLOY,     // bright metal
    M_CARGLASS,  // see-through, drawn last; alpha: how much light it swallows
    M_TYRE,      // these two turn with the wheel
    M_RIM,
    // of figures; alpha tells how open to the sky each point is, see figures.h
    M_BRONZE,
    M_CARVED,
    M_DOTTED,    // tiles again: cream with a blue lozenge each
    M_STANDING,  // glazed tiles set on end, 10 x 20 cm, every second row of them half a tile higher
    M_SLIM       // slim ones, 7 x 20 cm, in straight rows
};

struct Vertex {  // 28 bytes
    vec3 p;
    int8_t nx, ny, nz;
    uint8_t mat;
    float u, v;
    Color c;
};
inline int8_t snorm(float f) { return int8_t(std::lround(clampv(f, -1.f, 1.f) * 127)); }

struct Mesh {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;
    void clear() {
        v.clear();
        i.clear();
    }
    bool empty() const { return i.empty(); }
    uint32_t vert(vec3 p, vec3 n, Mat m, float u, float w, Color c) {
        v.push_back({p, snorm(n.x), snorm(n.y), snorm(n.z), uint8_t(m), u, w, c});
        return uint32_t(v.size() - 1);
    }
    void tri(uint32_t a, uint32_t b, uint32_t c) {
        i.push_back(a);
        i.push_back(b);
        i.push_back(c);
    }
    // a b c d = bottom-left, bottom-right, top-right, top-left as seen from outside
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, vec3 n, Mat m, Color col, vec2 uv0, vec2 uv1) {
        uint32_t k = vert(a, n, m, uv0.x, uv0.y, col);
        vert(b, n, m, uv1.x, uv0.y, col);
        vert(c, n, m, uv1.x, uv1.y, col);
        vert(d, n, m, uv0.x, uv1.y, col);
        tri(k, k + 1, k + 2);
        tri(k, k + 2, k + 3);
    }
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, Mat m, Color col) {  // normal and metric uv derived
        vec3 n = normalize(cross(b - a, d - a));
        quad(a, b, c, d, n, m, col, {0, 0}, {length(b - a), length(d - a)});
    }
    // Box from a bottom centre, a horizontal half-axis u (map space, unit), half sizes and height.
    void box(vec2 c, vec2 u, float hu, float hv, float z0, float z1, Mat m, Color col, bool top = true,
             bool bottom = false) {
        vec2 w = perpL(u);
        vec2 q[4] = {c - u * hu - w * hv, c + u * hu - w * hv, c + u * hu + w * hv, c - u * hu + w * hv};
        for (int k = 0; k < 4; k++) {
            vec2 a = q[k], b = q[(k + 1) & 3], n = perpR(normalize(b - a));
            float L = length(b - a);
            quad(toWorld(a, z0), toWorld(b, z0), toWorld(b, z1), toWorld(a, z1), {n.x, 0, -n.y}, m, col, {0, z0},
                 {L, z1});
        }
        if (top)
            quad(toWorld(q[0], z1), toWorld(q[1], z1), toWorld(q[2], z1), toWorld(q[3], z1), {0, 1, 0}, m, col, {0, 0},
                 {2 * hu, 2 * hv});
        if (bottom)
            quad(toWorld(q[3], z0), toWorld(q[2], z0), toWorld(q[1], z0), toWorld(q[0], z0), {0, -1, 0}, m, col, {0, 0},
                 {2 * hu, 2 * hv});
    }
    void tube(vec3 a, vec3 b, float ra, float rb, int sides, Mat m, Color col, bool cap = false) {
        vec3 d = b - a;
        float L = length(d);
        if (L < 1e-5f) return;
        d = d / L;
        vec3 s = normalize(std::fabs(d.y) < .95f ? cross(d, {0, 1, 0}) : cross(d, {1, 0, 0})), t = cross(s, d);
        uint32_t k = uint32_t(v.size());
        for (int j = 0; j <= sides; j++) {
            float w = 2 * PI * j / sides;
            vec3 n = s * std::cos(w) + t * std::sin(w);
            float U = w * ra;
            vert(a + n * ra, n, m, U, 0, col);
            vert(b + n * rb, n, m, U, L, col);
        }
        for (int j = 0; j < sides; j++) {
            uint32_t q = k + uint32_t(j) * 2;
            tri(q, q + 2, q + 3);
            tri(q, q + 3, q + 1);
        }
        if (cap) {
            uint32_t c = vert(b, d, m, 0, 0, col), f = uint32_t(v.size());
            for (int j = 0; j <= sides; j++) {
                float w = 2 * PI * j / sides;
                vec3 n = s * std::cos(w) + t * std::sin(w);
                vert(b + n * rb, d, m, n.x * rb, n.z * rb, col);
            }
            for (int j = 0; j < sides; j++) tri(c, f + uint32_t(j), f + uint32_t(j) + 1);
        }
    }
    // Puts what one can see through behind everything else: balustrades of glass. Tells how many corners that is.
    uint32_t glassLast() {
        std::vector<uint32_t> clear, rest;
        for (size_t k = 0; k + 2 < i.size(); k += 3) {
            const Vertex& a = v[i[k]];
            auto& to = a.mat == M_RAIL && a.c.a < 100 ? clear : rest;
            to.insert(to.end(), {i[k], i[k + 1], i[k + 2]});
        }
        if (!clear.empty()) {
            rest.insert(rest.end(), clear.begin(), clear.end());
            i.swap(rest);
        }
        return uint32_t(clear.size());
    }
    void append(const Mesh& o) {
        uint32_t b = uint32_t(v.size());
        v.insert(v.end(), o.v.begin(), o.v.end());
        if (const size_t n = i.size() + o.i.size(); n > i.capacity()) i.reserve(std::max(n, i.capacity() * 2));
        for (uint32_t k : o.i) i.push_back(k + b);
    }
};

// Many meshes that the graphics card gets as one. They are never joined in memory, which would take up twice as much.
struct MeshList {
    std::vector<Mesh> parts;
    uint32_t vertices = 0, indices = 0;
    uint32_t add(Mesh& m) {  // takes the mesh; returns the place of its first index
        const uint32_t first = indices;
        if (!m.empty()) {
            for (uint32_t& k : m.i) k += vertices;
            vertices += uint32_t(m.v.size());
            indices += uint32_t(m.i.size());
            parts.push_back(std::move(m));
        }
        m = Mesh();
        return first;
    }
};

// Local frame of a vertical wall running a -> b with the building on its left.
struct Wall {
    vec2 a, d, n;
    float L = 0;
    Wall(vec2 A, vec2 B) : a(A), d(normalize(B - A)), n(perpR(normalize(B - A))), L(length(B - A)) {}
    vec2 at(float u, float out = 0) const { return a + d * u + n * out; }
    vec3 P(float u, float z, float out = 0) const { return toWorld(at(u, out), z); }
    vec3 N() const { return {n.x, 0, -n.y}; }
    vec3 D() const { return {d.x, 0, -d.y}; }
    void rect(Mesh& m, float u0, float u1, float z0, float z1, float out, Mat mat, Color c) const {
        if (u1 - u0 < .004f || z1 - z0 < .004f) return;
        m.quad(P(u0, z0, out), P(u1, z0, out), P(u1, z1, out), P(u0, z1, out), N(), mat, c, {u0, z0}, {u1, z1});
    }
    // Slab standing proud of the wall: front face plus the four thin sides.
    void slab(Mesh& m, float u0, float u1, float z0, float z1, float o0, float o1, Mat mat, Color c) const {
        if (u1 - u0 < .004f || z1 - z0 < .004f) return;
        rect(m, u0, u1, z0, z1, o1, mat, c);
        float t = o1 - o0;
        m.quad(P(u0, z0, o0), P(u0, z0, o1), P(u0, z1, o1), P(u0, z1, o0), -D(), mat, c, {0, z0}, {t, z1});
        m.quad(P(u1, z0, o1), P(u1, z0, o0), P(u1, z1, o0), P(u1, z1, o1), D(), mat, c, {0, z0}, {t, z1});
        m.quad(P(u0, z1, o1), P(u1, z1, o1), P(u1, z1, o0), P(u0, z1, o0), {0, 1, 0}, mat, c, {u0, 0}, {u1, t});
        m.quad(P(u0, z0, o0), P(u1, z0, o0), P(u1, z0, o1), P(u0, z0, o1), {0, -1, 0}, mat, c, {u0, 0}, {u1, t});
    }
};

}  // namespace vv
