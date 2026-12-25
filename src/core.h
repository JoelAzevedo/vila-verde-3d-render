// Small maths, colour and random helpers shared by every module.
//
// Two coordinate systems are used throughout, both in real metres:
//   map space   vec2 (east, north)          origin = centroid of the library footprint
//   world space vec3 (east, up, -north)     right-handed, y = metres above sea level
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace vv {

constexpr float PI = 3.14159265358979f;

// How much is built. 1: the centre of the town, inside the line of data/centre.geojson. 2: the whole circle of 2 km
// round the library that the files in data/ describe; take data/centre.geojson away as well, or draw a wider line.
constexpr int REACH = 1;
constexpr double MODEL_RADIUS = 1000. * REACH;  // metres; from the line out to here there is only bare relief
constexpr float MAP_HALF = 1024.f * REACH;      // the maps of the ground go this far from the library, in cells of
constexpr float MAP_CELL = 1.f * REACH;         // this size: 2048 x 2048 of them

template <class T>
inline T clampv(T v, T a, T b) {
    return v < a ? a : (v > b ? b : v);
}
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothst(float e0, float e1, float x) {
    float t = clampv((x - e0) / (e1 - e0), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}

struct vec2 {
    float x = 0, y = 0;
    vec2() = default;
    vec2(float a, float b) : x(a), y(b) {}
    vec2 operator+(vec2 o) const { return {x + o.x, y + o.y}; }
    vec2 operator-(vec2 o) const { return {x - o.x, y - o.y}; }
    vec2 operator*(float s) const { return {x * s, y * s}; }
    vec2 operator/(float s) const { return {x / s, y / s}; }
    vec2 operator-() const { return {-x, -y}; }
    vec2& operator+=(vec2 o) {
        x += o.x;
        y += o.y;
        return *this;
    }
};
inline float dot(vec2 a, vec2 b) { return a.x * b.x + a.y * b.y; }
inline float cross(vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; }
inline float length(vec2 a) { return std::sqrt(dot(a, a)); }
inline vec2 normalize(vec2 a) {
    float l = length(a);
    return l > 1e-9f ? a / l : vec2(1, 0);
}
inline vec2 perpL(vec2 a) { return {-a.y, a.x}; }  // left-hand normal
inline vec2 perpR(vec2 a) { return {a.y, -a.x}; }  // right-hand normal
inline vec2 mix(vec2 a, vec2 b, float t) { return a + (b - a) * t; }

struct vec3 {
    float x = 0, y = 0, z = 0;
    vec3() = default;
    vec3(float a, float b, float c) : x(a), y(b), z(c) {}
    explicit vec3(float s) : x(s), y(s), z(s) {}
    vec3 operator+(vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    vec3 operator-(vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    vec3 operator*(vec3 o) const { return {x * o.x, y * o.y, z * o.z}; }
    vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    vec3 operator-() const { return {-x, -y, -z}; }
    vec3& operator+=(vec3 o) {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }
};
inline float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline vec3 cross(vec3 a, vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(vec3 a) { return std::sqrt(dot(a, a)); }
inline vec3 normalize(vec3 a) {
    float l = length(a);
    return l > 1e-12f ? a / l : vec3(0, 1, 0);
}
inline vec3 mix(vec3 a, vec3 b, float t) { return a + (b - a) * t; }
inline vec3 toWorld(vec2 m, float h) { return {m.x, h, -m.y}; }
inline vec2 toMap(vec3 w) { return {w.x, -w.z}; }

struct vec4 {
    float x = 0, y = 0, z = 0, w = 0;
};

struct Was {  // where something that moves was in the picture before
    vec3 p;
    float yaw = 1e9f;                // this much: it stood where it stands now
    void next(Was now, Was& last) {  // `now` becomes the past of the next picture
        *this = length(last.p - now.p) < 3 ? last : Was();
        last = now;
    }
};

struct mat4 {  // column-major, like OpenGL
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float& at(int r, int c) { return m[c * 4 + r]; }
    float at(int r, int c) const { return m[c * 4 + r]; }
    mat4 operator*(const mat4& b) const {
        mat4 o;
        for (int c = 0; c < 4; c++)
            for (int r = 0; r < 4; r++) {
                float s = 0;
                for (int k = 0; k < 4; k++) s += at(r, k) * b.at(k, c);
                o.at(r, c) = s;
            }
        return o;
    }
    vec4 mul(vec3 p, float w = 1) const {
        return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12] * w, m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13] * w,
                m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14] * w, m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15] * w};
    }
};
inline mat4 perspective(float fovy, float aspect, float zn, float zf) {
    float f = 1 / std::tan(fovy / 2);
    mat4 o;
    std::memset(o.m, 0, sizeof o.m);
    o.m[0] = f / aspect;
    o.m[5] = f;
    o.m[10] = (zf + zn) / (zn - zf);
    o.m[11] = -1;
    o.m[14] = 2 * zf * zn / (zn - zf);
    return o;
}
inline mat4 ortho(float l, float r, float b, float t, float n, float f) {
    mat4 o;
    o.m[0] = 2 / (r - l);
    o.m[5] = 2 / (t - b);
    o.m[10] = -2 / (f - n);
    o.m[12] = -(r + l) / (r - l);
    o.m[13] = -(t + b) / (t - b);
    o.m[14] = -(f + n) / (f - n);
    return o;
}
inline mat4 lookDir(vec3 eye, vec3 fwd, vec3 upHint) {
    vec3 f = normalize(fwd), s = normalize(cross(f, upHint)), u = cross(s, f);
    mat4 o;
    o.m[0] = s.x;
    o.m[4] = s.y;
    o.m[8] = s.z;
    o.m[1] = u.x;
    o.m[5] = u.y;
    o.m[9] = u.z;
    o.m[2] = -f.x;
    o.m[6] = -f.y;
    o.m[10] = -f.z;
    o.m[12] = -dot(s, eye);
    o.m[13] = -dot(u, eye);
    o.m[14] = dot(f, eye);
    return o;
}
inline mat4 inverse(const mat4& a) {
    const float* m = a.m;
    mat4 r;
    float* v = r.m;
    v[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] +
           m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    v[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] -
           m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    v[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] +
           m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    v[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] -
            m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    v[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] -
           m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    v[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] +
           m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    v[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] -
           m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    v[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] +
            m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    v[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] -
           m[13] * m[3] * m[6];
    v[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] -
           m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    v[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] +
            m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    v[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] -
            m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    v[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] +
           m[9] * m[3] * m[6];
    v[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] -
           m[8] * m[3] * m[6];
    v[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] +
            m[8] * m[3] * m[5];
    v[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] -
            m[8] * m[2] * m[5];
    float d = m[0] * v[0] + m[1] * v[4] + m[2] * v[8] + m[3] * v[12];
    d = d ? 1 / d : 0;
    for (float& x : r.m) x *= d;
    return r;
}

// 8-bit sRGB colour. Alpha carries a per-material parameter, not transparency.
struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;
    Color() = default;
    Color(int R, int G, int B, int A = 255)
        : r(uint8_t(clampv(R, 0, 255))),
          g(uint8_t(clampv(G, 0, 255))),
          b(uint8_t(clampv(B, 0, 255))),
          a(uint8_t(clampv(A, 0, 255))) {}
    static Color hex(uint32_t h) { return {int(h >> 16 & 255), int(h >> 8 & 255), int(h & 255)}; }
    Color scale(float s) const { return {int(r * s), int(g * s), int(b * s), a}; }
    Color withA(int A) const { return {r, g, b, A}; }
};
inline Color mix(Color a, Color b, float t) {
    return {int(lerp(a.r, b.r, t)), int(lerp(a.g, b.g, t)), int(lerp(a.b, b.b, t)), int(lerp(a.a, b.a, t))};
}

// Deterministic random numbers: the same map always builds the same town.
inline uint64_t mix64(uint64_t z) {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(mix64(seed)) {}
    uint32_t u32() {
        s += 0x9E3779B97F4A7C15ull;
        return uint32_t(mix64(s) >> 32);
    }
    float f() { return (u32() >> 8) * (1.f / 16777216.f); }
    float range(float a, float b) { return a + (b - a) * f(); }
    int irange(int a, int b) { return a + int(u32() % uint32_t(b - a + 1)); }  // inclusive
    bool chance(float p) { return f() < p; }
    template <class T>
    const T& pick(const std::vector<T>& v) {
        return v[u32() % v.size()];
    }
};
inline float hash2(int x, int y, int k = 0) {
    return (mix64((uint64_t(uint32_t(x)) << 32 | uint32_t(y)) ^ (uint64_t(k) * 0xA24BAED4963EE407ull)) >> 40) *
           (1.f / 16777216.f);
}
inline float vnoise(float x, float y, int k = 0) {  // value noise, 0..1
    float fx = std::floor(x), fy = std::floor(y);
    int ix = int(fx), iy = int(fy);
    float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    return lerp(lerp(hash2(ix, iy, k), hash2(ix + 1, iy, k), u),
                lerp(hash2(ix, iy + 1, k), hash2(ix + 1, iy + 1, k), u), v);
}
inline float fbm(float x, float y, int oct = 4, int k = 0) {
    float s = 0, a = .5f, n = 0;
    for (int i = 0; i < oct; i++) {
        s += a * vnoise(x, y, k + i);
        n += a;
        x = x * 2.03f + 17.1f;
        y = y * 2.03f + 9.7f;
        a *= .5f;
    }
    return s / n;
}

std::string readFile(const std::string& path, bool* ok = nullptr);
std::string findData(const std::string& name);  // locate a file of data/ from any working directory
void logf(const char* fmt, ...);
bool packedFile(const std::string& name, std::string* out);  // a file of data/ inside the program itself, if it has any
void useConsole();                       // on Windows: text goes to the prompt the program came from
void complain(const std::string& text);  // something went wrong: tells the person, not only the console
void rest(double seconds);               // lets the processor sleep, to less than a thousandth of a second

}  // namespace vv
