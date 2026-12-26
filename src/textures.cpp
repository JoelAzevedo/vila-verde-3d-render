#include "textures.h"

#include <cstdio>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

namespace vv {

// File in data/textures, size of one repeat, depth of the relief (both in metres), gloss, and how much brighter
// spots shine more.
struct Scan {
    const char* file;
    float metres, depth, gloss, shine;
};
static const Scan SCANS[TEX_LAYERS] = {
    {"plaster", 4, .004f, .06f, 0},
    {"ashlar", 2.4f, .02f, .09f, .4f},
    {"granite", 1.2f, .002f, .14f, .5f},
    {"tile", 2.88f, .05f, .12f, .6f},
    {"asphalt", 4, .007f, .13f, .5f},
    {"sett", 2.4f, .02f, .2f, .6f},
    {"calcada", 1.6f, .011f, .2f, .7f},
    {"paver", 1.6f, .006f, .12f, .4f},
    {"metal", 1, .03f, .4f, .3f},
    {"azulejo", .6f, .002f, .62f, .1f},
    {"brick", 1.2f, .012f, .07f, .3f},
    {"wood", 1.2f, .008f, .2f, .4f},
    {"bark", 1, .045f, .04f, .4f},
    {"concrete", 3, .004f, .08f, .4f},
    {"meadow", 2.6f, .05f, .04f, .4f},
    {"forest", 4, .05f, .03f, .4f},
    {"soil", 2.4f, .12f, .03f, .3f},
    {"gravel", 2, .028f, .07f, .5f},
    {"crop", 2, .16f, .06f, .5f},
    {"hedge", 1.5f, .13f, .12f, .6f},
    {"rock", 9, .9f, .06f, .4f},
    {"turf", 2.2f, .03f, .05f, .4f},
    {"split", 2.4f, .06f, .06f, .5f},
    {"gtile", 1.2f, .003f, .56f, .1f},
    {"rubble", 3.2f, .04f, .07f, .4f},
    {"cubes", 1.44f, .01f, .17f, .5f},
    {"doll", 1, 0, .6f, 0},
    {"dollback", 1, 0, .6f, 0},
    {"lozenge", .6f, .002f, .62f, .1f},
    {"rosette", .6f, .002f, .5f, .1f},
    {"roughcast", 1.6f, .012f, .05f, .2f},
    {"blocks", 4, .035f, .07f, .4f},
};
static const char* const LEAVES[LEAF_LAYERS] = {"oak",  "plane", "pine",  "eucalypt", "olive", "cypress",
                                                "palm", "vine",  "shrub", "lime",     "ginkgo"};

float texMetres(int layer) { return SCANS[layer].metres; }
float texRelief(int layer) { return SCANS[layer].depth; }

static float ph(int x, int y, int p, int k) {
    x = ((x % p) + p) % p;
    y = ((y % p) + p) % p;
    return hash2(x, y, k);
}
static float pn(float x, float y, int p, int k) {  // value noise that repeats every p cells
    float fx = std::floor(x), fy = std::floor(y);
    int ix = int(fx), iy = int(fy);
    float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    return lerp(lerp(ph(ix, iy, p, k), ph(ix + 1, iy, p, k), u),
                lerp(ph(ix, iy + 1, p, k), ph(ix + 1, iy + 1, p, k), u), v);
}
static float pf(float u, float v, int p, int oct, int k) {
    float s = 0, a = .5f, n = 0;
    for (int i = 0; i < oct; i++) {
        s += a * pn(u * p, v * p, p, k + i);
        n += a;
        a *= .5f;
        p *= 2;
    }
    return s / n;
}
struct Cell {
    float d1, d2, id;
};
static Cell cells(float u, float v, int p, int k) {
    float x = u * p, y = v * p;
    int ix = int(std::floor(x)), iy = int(std::floor(y));
    Cell c{9, 9, 0};
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            float cx = ix + i + ph(ix + i, iy + j, p, k), cy = iy + j + ph(ix + i, iy + j, p, k + 1),
                  d = std::hypot(cx - x, cy - y);
            if (d < c.d1) {
                c.d2 = c.d1;
                c.d1 = d;
                c.id = ph(ix + i, iy + j, p, k + 2);
            } else c.d2 = std::min(c.d2, d);
        }
    return c;
}

// Reads data/textures/NAME.jpg into n x n pixels, bottom row first.
static std::vector<uint8_t> picture(const std::string& name, int n, int channels) {
    std::vector<uint8_t> out(size_t(n) * n * channels, 160);
    bool ok;
    const std::string d = readFile(findData("textures/" + name + ".jpg"), &ok);
    int w = 0, h = 0, k;
    stbi_uc* p = ok ? stbi_load_from_memory((const stbi_uc*)d.data(), int(d.size()), &w, &h, &k, channels) : nullptr;
    if (!p || w != h) {
        std::fprintf(stderr, "texture %s is missing\n", name.c_str());
        if (p) stbi_image_free(p);
        return out;
    }
    const int f = std::max(1, w / n), g = std::max(1, n / w);  // the pictures are a power of two
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++)
            for (int c = 0; c < channels; c++) {
                int s = 0;
                for (int b = 0; b < f; b++)
                    for (int a = 0; a < f; a++) {
                        int x = std::min(w - 1, i / g * f + a), y = std::min(h - 1, (n - 1 - j) / g * f + b);
                        s += p[(size_t(y) * w + size_t(x)) * channels + c];
                    }
                out[(size_t(j) * n + size_t(i)) * channels + c] = uint8_t(s / (f * f));
            }
    stbi_image_free(p);
    return out;
}

static float toLinear(float c) { return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }

void makeTexture(int m, int n, std::vector<uint8_t>& al, std::vector<uint8_t>& nr, vec3& mean) {
    const Scan& t = SCANS[m];
    const std::vector<uint8_t> col = picture(std::string(t.file) + "_c", n, 3),
                               hgt = picture(std::string(t.file) + "_h", n, 1);
    const size_t N = size_t(n) * n;
    al.resize(N * 4);
    nr.resize(N * 4);
    float lin[256];
    for (int i = 0; i < 256; i++) lin[i] = toLinear(i / 255.f);
    // The hollows are darker: compare each point with the average height around it.
    const int R = 8, w = n / R;
    std::vector<float> low(size_t(w) * w), tmp(low.size());
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++)
            low[size_t(j / R) * w + size_t(i / R)] += hgt[size_t(j) * n + size_t(i)] / float(R * R);
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < w; j++)
            for (int i = 0; i < w; i++) {
                float s = 0;
                for (int b = -1; b <= 1; b++)
                    for (int a = -1; a <= 1; a++) s += low[size_t((j + b + w) % w) * w + size_t((i + a + w) % w)];
                tmp[size_t(j) * w + size_t(i)] = s / 9;
            }
        low.swap(tmp);
    }
    double r = 0, g = 0, b = 0;
    for (size_t q = 0; q < N; q++) {
        r += lin[col[q * 3]];
        g += lin[col[q * 3 + 1]];
        b += lin[col[q * 3 + 2]];
    }
    mean = {float(r / double(N)), float(g / double(N)), float(b / double(N))};
    const float grey = dot(mean, {.2126f, .7152f, .0722f}), slope = t.depth / 255.f / (2 * t.metres / n),
                hollow = t.depth / 255.f / (t.metres * R / n) * .9f;
    auto H = [&](int i, int j) { return float(hgt[size_t((j + n) % n) * n + size_t((i + n) % n)]); };
    auto B = [](float x) { return uint8_t(clampv(x, 0.f, 1.f) * 255 + .5f); };
    for (int j = 0; j < n; j++) {
        const float y = (j + .5f) / R - .5f, fy = y - std::floor(y);
        const int j0 = (int(std::floor(y)) + w) % w, j1 = (j0 + 1) % w;
        for (int i = 0; i < n; i++) {
            const size_t q = size_t(j) * n + size_t(i);
            const float x = (i + .5f) / R - .5f, fx = x - std::floor(x);
            const int i0 = (int(std::floor(x)) + w) % w, i1 = (i0 + 1) % w;
            const float around = lerp(lerp(low[size_t(j0) * w + size_t(i0)], low[size_t(j0) * w + size_t(i1)], fx),
                                      lerp(low[size_t(j1) * w + size_t(i0)], low[size_t(j1) * w + size_t(i1)], fx), fy);
            const vec3 v = normalize({(H(i - 1, j) - H(i + 1, j)) * slope, (H(i, j - 1) - H(i, j + 1)) * slope, 1});
            const float ao = clampv(1 - std::max(0.f, around - H(i, j)) * hollow, .35f, 1.f),
                        l = .2126f * lin[col[q * 3]] + .7152f * lin[col[q * 3 + 1]] + .0722f * lin[col[q * 3 + 2]];
            for (int c = 0; c < 3; c++) al[q * 4 + size_t(c)] = col[q * 3 + size_t(c)];
            al[q * 4 + 3] = hgt[q];
            nr[q * 4] = B(v.x * .5f + .5f);
            nr[q * 4 + 1] = B(v.y * .5f + .5f);
            nr[q * 4 + 2] = B(ao);
            nr[q * 4 + 3] = B(t.gloss * (1 + t.shine * (clampv(l / grey, 0.f, 2.f) - 1)));
        }
    }
}

void makeLeaf(int layer, int n, std::vector<uint8_t>& out) {
    const std::string name = std::string("leaf_") + LEAVES[layer];
    const std::vector<uint8_t> c = picture(name + "_c", n, 3), a = picture(name + "_a", n, 1);
    out.resize(a.size() * 4);
    for (size_t q = 0; q < a.size(); q++) {
        for (size_t k = 0; k < 3; k++) out[q * 4 + k] = c[q * 3 + k];
        out[q * 4 + 3] = a[q];
    }
}

void makeLeafFaces(int layer, int n, std::vector<uint8_t>& out) {
    const std::vector<uint8_t> f = picture(std::string("leaf_") + LEAVES[layer] + "_n", n, 3);
    out.resize(f.size() / 3 * 4);
    for (size_t q = 0; q < f.size() / 3; q++) {
        for (size_t k = 0; k < 3; k++) out[q * 4 + k] = f[q * 3 + k];
        out[q * 4 + 3] = 255;
    }
}

void makeNoise(int n, std::vector<uint8_t>& o) {
    o.resize(size_t(n) * n * 4);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            float u = (i + .5f) / n, v = (j + .5f) / n;
            Cell c = cells(u, v, 16, 71);
            uint8_t* p = &o[(size_t(j) * n + size_t(i)) * 4];
            p[0] = uint8_t(clampv(pf(u, v, 4, 6, 1), 0.f, 1.f) * 255);
            p[1] = uint8_t(clampv(pf(u, v, 8, 5, 31), 0.f, 1.f) * 255);
            const Cell e = cells(u, v, 9, 171);
            p[2] = uint8_t(clampv((e.d2 - e.d1) * 1.6f, 0.f, 1.f) * 255);  // zero on the borders of cells: cracks
            p[3] = uint8_t(clampv(c.d1, 0.f, 1.f) * 255);
        }
}

}  // namespace vv
