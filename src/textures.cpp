#include "textures.h"

namespace vv {

const float TEX_METRES[TEX_LAYERS] = {4,    2.4f, 1.2f, 2,    4, 1.92f, 1.6f, 1.6f, 1,    .6f, 1.2f,
                                      1.2f, 1,    3,    2.6f, 4, 2.4f,  2,    2,    1.5f, 9,   2.2f};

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

struct Px {
    vec3 c;
    float h = 0, gloss = .1f;
};
static vec3 grey(float g) { return {g, g, g}; }
static vec3 speckle(float u, float v, float base, int k) {  // granite: quartz, feldspar and mica grains
    float a = pn(u * 256, v * 256, 256, k), b = pn(u * 140, v * 140, 140, k + 3);
    float g = base + .11f * (a - .5f) + .09f * (b - .5f);
    vec3 c(g * 1.01f, g * .985f, g * .95f);
    if (a > .85f) c = c * .78f;
    else if (b > .82f) c = c * 1.07f;
    return c;
}

static Px sample(int m, float u, float v) {
    Px o;
    const float S = TEX_METRES[m];
    switch (m) {
        case M_PLASTER: {
            float a = pf(u, v, 4, 5, 1), b = pf(u, v, 40, 3, 11), st = pf(u * 1.f, v * .12f + .3f, 24, 3, 17);
            o.c = grey(.875f + .07f * (a - .5f) + .03f * (b - .5f) - .024f * smoothst(.6f, .88f, st));
            o.h = .35f * b + .1f * a;
            o.gloss = .06f;
            break;
        }
        case M_ASHLAR: {  // squared granite courses, 30 cm high
            float y = v * 8;
            int r = int(y);
            float fy = y - r, off = ph(r, 1, 8, 2) * .8f, x = (u + off / 4) * 4;
            int c = int(std::floor(x));
            float fx = x - c, w = .5f + .22f * (ph(c, r, 97, 5) - .5f);
            (void)w;
            float ex = std::min(fx, 1 - fx) * .6f, ey = std::min(fy, 1 - fy) * .3f, e = std::min(ex, ey),
                  j = smoothst(.004f, .016f, e);
            int cc = ((c % 4) + 4) % 4;
            float tone = .9f + .1f * ph(cc, r, 8, 7);
            vec3 s = speckle(u, v, .8f, 40) * tone;
            if (ph(cc, r, 8, 9) > .7f) s = s * vec3(1.03f, .99f, .93f);
            o.c = mix(grey(.55f), s, j);
            o.h = j * .8f + .2f * pf(u, v, 60, 2, 21) * j;
            o.gloss = .1f;
            break;
        }
        case M_GRANITE:
            o.c = speckle(u, v, .84f, 60) * (.95f + .1f * pf(u, v, 5, 3, 63));
            o.h = .25f * pn(u * 120, v * 120, 120, 65);
            o.gloss = .16f;
            break;
        case M_TILE: {  // interlocking clay tiles: 25 cm wide, 40 cm exposed
            float x = u * 8, y = v * 5;
            int c = int(x), r = int(y);
            float fx = x - c, fy = y - r, id = ph(c, r, 40, 3);
            float roll = fx < .62f ? std::sin(fx / .62f * PI) : .22f * std::sin((fx - .62f) / .38f * PI),
                  lip = smoothst(0, .07f, fy);
            float tone = .76f + .34f * id + .1f * (pf(u, v, 30, 3, 5) - .5f),
                  moss = smoothst(.62f, .84f, pf(u, v, 6, 4, 33)) * .34f;
            vec3 b(tone * 1.02f, tone * .97f, tone * .93f);
            b = mix(b, vec3(.52f, .55f, .47f), moss);
            float gap = smoothst(0, .05f, std::min(fx, 1 - fx));
            o.c = b * (.58f + .42f * std::min(lip, .5f + .5f * gap)) * (.82f + .18f * roll);
            o.h = roll * .9f + (1 - fy) * .55f;
            o.gloss = .12f;
            break;
        }
        case M_ASPHALT: {
            float a = pn(u * 256, v * 256, 256, 1), b = pf(u, v, 5, 5, 3), c = pf(u, v, 64, 2, 7);
            Cell k = cells(u + .06f * (pf(u, v, 8, 3, 90) - .5f), v + .06f * (pf(u, v, 8, 3, 95) - .5f), 3, 77);
            float crack = 1 - smoothst(.0f, .012f, k.d2 - k.d1);
            crack *= smoothst(.52f, .62f, pf(u, v, 3, 2, 99));
            float g = .325f + .09f * (a - .5f) + .1f * (b - .5f) + .05f * (c - .5f) - .1f * crack;
            if (a > .9f) g += .07f;
            o.c = vec3(g, g * .995f, g * 1.01f);
            o.h = .5f * a - .4f * crack;
            o.gloss = .14f;
            break;
        }
        case M_SETT: {
            float x = u * 16, y = v * 16;
            x += .1f * (pn(u * 16, v * 16, 16, 3) - .5f);
            y += .1f * (pn(u * 16, v * 16, 16, 4) - .5f);
            int r = int(std::floor(y));
            x += (r & 1) ? .5f : 0;
            int c = int(std::floor(x));
            float fx = x - c, fy = y - r, e = std::min(std::min(fx, 1 - fx), std::min(fy, 1 - fy)),
                  j = smoothst(.03f, .14f, e);
            vec3 s = speckle(u, v, .62f + .2f * ph(c, r, 16, 8), 80);
            o.c = mix(vec3(.33f, .31f, .27f), s, j);
            o.h = j * (.8f + .3f * ph(c, r, 16, 9));
            o.gloss = .16f;
            break;
        }
        case M_CALCADA: {
            float x = u * 24, y = v * 24;
            x += .3f * (pn(x, y, 24, 3) - .5f);
            y += .3f * (pn(x + 7, y, 24, 4) - .5f);
            int c = int(std::floor(x)), r = int(std::floor(y));
            float fx = x - c, fy = y - r, e = std::min(std::min(fx, 1 - fx), std::min(fy, 1 - fy)),
                  j = smoothst(.02f, .15f, e), t = .8f + .16f * ph(c, r, 24, 8);
            o.c = mix(vec3(.56f, .53f, .47f), vec3(t, t * .985f, t * .95f), j);
            o.h = j * (.7f + .3f * ph(c, r, 24, 9));
            o.gloss = .2f;
            break;
        }
        case M_PAVER: {
            float x = u * 4, y = v * 4;
            int c = int(x), r = int(y);
            float fx = x - c, fy = y - r, e = std::min(std::min(fx, 1 - fx), std::min(fy, 1 - fy)),
                  j = smoothst(.008f, .028f, e),
                  t = .79f + .05f * ph(c, r, 4, 8) + .08f * (pf(u, v, 40, 3, 6) - .5f) +
                      .05f * (pf(u, v, 3, 4, 16) - .5f);
            o.c = mix(grey(.42f), vec3(t, t * .985f, t * .96f), j);
            o.h = j;
            o.gloss = .1f;
            break;
        }
        case M_METAL: {
            float y = v * 8, fy = y - std::floor(y), g = smoothst(0, .06f, fy) * smoothst(1, .94f, fy),
                  a = .9f + .05f * (pf(u, v, 6, 3, 5) - .5f);
            o.c = grey(a * (.66f + .34f * g));
            o.h = g * .7f + .15f * std::sin(fy * PI);
            o.gloss = .42f;
            break;
        }
        case M_AZULEJO: {  // own geometric tile: quartered rosettes around a diamond
            float x = u * 4, y = v * 4;
            int c = int(x), r = int(y);
            float fx = x - c, fy = y - r, e = std::min(std::min(fx, 1 - fx), std::min(fy, 1 - fy)),
                  j = smoothst(.006f, .022f, e);
            float qx = std::fabs(fx - .5f), qy = std::fabs(fy - .5f), dc = std::hypot(.5f - qx, .5f - qy), dm = qx + qy;
            float ring = smoothst(.022f, .0f, std::fabs(dc - .36f)) + smoothst(.02f, .0f, std::fabs(dc - .22f)),
                  dia = smoothst(.02f, 0, std::fabs(dm - .2f)) + smoothst(.1f, .085f, dm);
            float petals =
                smoothst(.0f, .035f, .055f - std::fabs(qx - qy)) * smoothst(.24f, .27f, dm) * smoothst(.5f, .46f, dm);
            float ink = clampv(ring + dia + petals, 0.f, 1.f);
            vec3 w(.97f, .97f, .95f), b(.36f, .5f, .74f);
            o.c = mix(grey(.7f), mix(w, b, ink * .82f), j) * (.96f + .06f * ph(c, r, 4, 3));
            o.h = j;
            o.gloss = .62f;
            break;
        }
        case M_BRICK: {
            float y = v * 16;
            int r = int(y);
            float fy = y - r, x = u * 5 + (r & 1) * .5f;
            int c = int(std::floor(x));
            float fx = x - c, e = std::min(std::min(fx, 1 - fx) * .24f, std::min(fy, 1 - fy) * .075f),
                  j = smoothst(.003f, .009f, e), t = .78f + .3f * ph(c % 5, r, 16, 3);
            o.c = mix(grey(.72f), vec3(t, t * .95f, t * .92f), j);
            o.h = j;
            o.gloss = .08f;
            break;
        }
        case M_WOOD: {
            float x = u * 8;
            int c = int(x);
            float fx = x - c, j = smoothst(.0f, .05f, std::min(fx, 1 - fx)),
                  g = pf(u * .5f + ph(c, 0, 8, 4), v * .1f, 40, 3, 6);
            float t = .7f + .3f * g + .12f * ph(c, 1, 8, 2);
            o.c = grey(t * (.5f + .5f * j));
            o.h = j;
            o.gloss = .2f;
            break;
        }
        case M_BARK: {
            float r = pf(u, v * .28f, 16, 4, 3), k = pf(u, v, 24, 3, 8);
            float g = .45f + .5f * r + .1f * (k - .5f);
            o.c = vec3(g, g * .93f, g * .86f);
            o.h = r * 1.2f;
            o.gloss = .05f;
            break;
        }
        case M_CONCRETE: {
            float a = pf(u, v, 3, 5, 1), b = pn(u * 200, v * 200, 200, 7), st = pf(u, v * .15f, 20, 3, 9);
            float g = .82f + .12f * (a - .5f) + .05f * (b - .5f) - .08f * smoothst(.6f, .85f, st);
            o.c = vec3(g, g * .99f, g * .965f);
            o.h = .3f * b + .2f * a;
            o.gloss = .09f;
            break;
        }
        case M_GRASS:
        case M_TURF: {
            float a = pf(u, v, 60, 3, 1), b = pf(u, v, 9, 4, 5), c = pn(u * 230, v * 90, 230, 9);
            float g = .46f + .3f * a + .24f * (b - .5f) + .2f * (c - .5f);
            o.c = mix(vec3(g * .92f, g, g * .66f), vec3(g * 1.12f, g * 1.02f, g * .7f),
                      smoothst(.45f, .75f, b) * (m == M_TURF ? .25f : .8f));
            o.h = a + .6f * c;
            o.gloss = .05f;
            break;
        }
        case M_FOREST: {
            Cell k = cells(u, v, 46, 3);
            float b = pf(u, v, 7, 4, 5);
            float g = .38f + .36f * k.id * (1 - k.d1 * .7f) + .2f * (b - .5f);
            o.c = mix(vec3(g * 1.1f, g * .84f, g * .56f), vec3(g * .74f, g * .92f, g * .5f), smoothst(.42f, .62f, b));
            o.h = 1 - k.d1;
            o.gloss = .04f;
            break;
        }
        case M_SOIL: {
            float f = std::sin(v * 2 * PI * 4), a = pf(u, v, 30, 4, 3), b = pf(u, v, 5, 3, 8);
            float g = .5f + .13f * f + .3f * (a - .5f) + .14f * (b - .5f);
            o.c = vec3(g * 1.08f, g * .88f, g * .7f);
            o.h = .5f * f + a;
            o.gloss = .04f;
            break;
        }
        case M_GRAVEL: {
            Cell k = cells(u, v, 40, 3);
            float b = pf(u, v, 6, 4, 5), g = .58f + .26f * (k.id - .4f) + .16f * (b - .5f);
            g *= .72f + .28f * smoothst(.02f, .22f, k.d2 - k.d1);
            o.c = vec3(g * 1.05f, g * .98f, g * .87f);
            o.h = smoothst(.0f, .3f, k.d2 - k.d1) * (.6f + .4f * k.id);
            o.gloss = .06f;
            break;
        }
        case M_CROP: {
            float f = std::fabs(std::sin(v * PI * 3)), a = pf(u, v, 34, 3, 3), g = .34f + .34f * f * (.6f + .7f * a);
            g = .4f + .2f * f * (.6f + .7f * a);
            o.c = mix(vec3(g * 1.06f, g * .92f, g * .74f), vec3(g * .93f, g * 1.06f, g * .62f),
                      smoothst(.25f, .6f, f * (.7f + .6f * a)));
            o.h = f * a;
            o.gloss = .05f;
            break;
        }
        case M_HEDGE: {
            Cell k = cells(u, v, 34, 3), q = cells(u + .37f, v + .11f, 20, 13);
            float g = .28f + .5f * k.id * (1 - k.d1) + .2f * (q.id - .5f);
            g *= .5f + .5f * smoothst(.03f, .3f, k.d2 - k.d1);
            o.c = vec3(g * .82f, g, g * .56f);
            o.h = 1 - k.d1;
            o.gloss = .12f;
            break;
        }
        case M_ROCK: {
            float a = pf(u, v, 5, 6, 3), b = pf(u, v, 40, 3, 9);
            Cell k = cells(u, v, 7, 5);
            float cr = 1 - smoothst(.0f, .035f, k.d2 - k.d1),
                  g = .62f + .3f * (a - .5f) + .14f * (b - .5f) + .1f * (k.id - .5f) - .25f * cr;
            o.c = vec3(g, g * .97f, g * .92f);
            o.h = a + .4f * b - cr;
            o.gloss = .07f;
            break;
        }
        default: o.c = grey(.8f);
    }
    (void)S;
    return o;
}

static float toLinear(float c) { return c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f); }
void makeTexture(int m, int n, std::vector<uint8_t>& al, std::vector<uint8_t>& nr, vec3& mean) {
    std::vector<Px> p(size_t(n) * n);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) p[size_t(j) * n + size_t(i)] = sample(m, (i + .5f) / n, (j + .5f) / n);
    al.resize(p.size() * 4);
    nr.resize(p.size() * 4);
    double r = 0, g = 0, b = 0;
    static const float bump[TEX_LAYERS] = {.5f, 1.6f, .5f, 2.4f, .8f, 2.f, 1.6f, 1.2f, 1.6f, .8f,  1.4f,
                                           1.f, 2.4f, .6f, 1.6f, 2.f, 2.f, 1.8f, 1.8f, 2.4f, 2.4f, 1.f};
    const float k = bump[m] * n / 512.f;
    auto H = [&](int i, int j) { return p[size_t((j + n) % n) * n + size_t((i + n) % n)].h; };
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            size_t q = size_t(j) * n + size_t(i);
            vec3 c = p[q].c;
            vec3 N = normalize({(H(i - 1, j) - H(i + 1, j)) * k, (H(i, j - 1) - H(i, j + 1)) * k, 1});
            float avg = (H(i - 3, j) + H(i + 3, j) + H(i, j - 3) + H(i, j + 3)) / 4,
                  ao = clampv(1 - (avg - p[q].h) * .55f, .45f, 1.f);
            auto B = [](float x) { return uint8_t(clampv(x, 0.f, 1.f) * 255 + .5f); };
            al[q * 4] = B(c.x);
            al[q * 4 + 1] = B(c.y);
            al[q * 4 + 2] = B(c.z);
            al[q * 4 + 3] = B(p[q].h);
            nr[q * 4] = B(N.x * .5f + .5f);
            nr[q * 4 + 1] = B(N.y * .5f + .5f);
            nr[q * 4 + 2] = B(ao);
            nr[q * 4 + 3] = B(p[q].gloss);
            r += toLinear(c.x);
            g += toLinear(c.y);
            b += toLinear(c.z);
        }
    double s = double(n) * n;
    mean = {float(r / s), float(g / s), float(b / s)};
}

// Foliage sprays: leaves are stamped back to front into a transparent tile.
void makeLeaf(int layer, int n, std::vector<uint8_t>& out) {
    const int SS = 2, N = n * SS;
    std::vector<vec4> px(size_t(N) * N);
    Rng g(uint64_t(9000 + layer));
    auto stamp = [&](vec2 c, float ang, float len, float wid, vec3 col,
                     int shape) {  // 0 oval, 1 lobed, 2 needle, 3 sickle
        vec2 d(std::cos(ang), std::sin(ang)), v = perpL(d);
        float R = len * .75f;
        int i0 = int((c.x - R) * N), i1 = int((c.x + R) * N), j0 = int((c.y - R) * N), j1 = int((c.y + R) * N);
        for (int j = std::max(0, j0); j <= std::min(N - 1, j1); j++)
            for (int i = std::max(0, i0); i <= std::min(N - 1, i1); i++) {
                vec2 p((i + .5f) / N - c.x, (j + .5f) / N - c.y);
                float x = dot(p, d) / len + .5f, y = dot(p, v) / wid;
                if (x < 0 || x > 1) continue;
                if (shape == 3) y += .5f * (x - .5f) * (x - .5f) * 4 - .3f;
                float w = shape == 2 ? .5f : .5f * std::sin(PI * std::pow(x, .8f));
                if (shape == 1) w *= .72f + .28f * std::fabs(std::sin(x * PI * 3.5f));
                if (std::fabs(y) > w) continue;
                float vein = shape == 2 ? 1 : .86f + .14f * smoothst(0, .07f, std::fabs(y)),
                      sh = .82f + .3f * (y / std::max(w, .01f)) * .5f + .12f * x;
                vec3 k = col * (vein * sh);
                px[size_t(j) * N + size_t(i)] = {k.x, k.y, k.z, 1};
            }
    };
    auto twig = [&](vec2 a, vec2 b, float w, vec3 c) {
        for (int k = 0; k <= 220; k++) {
            vec2 p = mix(a, b, k / 220.f);
            int r = std::max(1, int(w * N));
            for (int j = -r; j <= r; j++)
                for (int i = -r; i <= r; i++) {
                    int X = int(p.x * N) + i, Y = int(p.y * N) + j;
                    if (X >= 0 && Y >= 0 && X < N && Y < N && i * i + j * j <= r * r)
                        px[size_t(Y) * N + size_t(X)] = {c.x, c.y, c.z, 1};
                }
        }
    };
    vec3 base;
    int count = 0;
    float len = .1f, wid = .06f;
    int shape = 0;
    switch (layer) {
        case LF_OAK:
            base = {.26f, .33f, .13f};
            count = 1150;
            len = .058f;
            wid = .034f;
            shape = 1;
            break;
        case LF_PLANE:
            base = {.31f, .4f, .15f};
            count = 760;
            len = .078f;
            wid = .06f;
            shape = 1;
            break;
        case LF_PINE:
            base = {.21f, .28f, .15f};
            count = 2600;
            len = .13f;
            wid = .0042f;
            shape = 2;
            break;
        case LF_EUCALYPT:
            base = {.33f, .39f, .28f};
            count = 820;
            len = .125f;
            wid = .02f;
            shape = 3;
            break;
        case LF_OLIVE:
            base = {.35f, .4f, .24f};
            count = 1200;
            len = .062f;
            wid = .018f;
            break;
        case LF_CYPRESS:
            base = {.16f, .23f, .12f};
            count = 1900;
            len = .07f;
            wid = .012f;
            break;
        case LF_VINE:
            base = {.33f, .42f, .15f};
            count = 300;
            len = .13f;
            wid = .115f;
            shape = 1;
            break;
        case LF_SHRUB:
            base = {.24f, .35f, .15f};
            count = 1000;
            len = .058f;
            wid = .034f;
            break;
        default: break;
    }
    if (layer == LF_PALM) {
        for (int s = -1; s <= 1; s += 2)
            for (int k = 0; k < 64; k++) {
                float t = k / 63.f, l = .46f * std::sin(PI * std::min(1.f, .12f + t * .86f));
                vec2 o(.03f + t * .92f, .5f);
                float a = s * (1.12f - .55f * t);
                stamp(o + vec2(std::cos(a), std::sin(a)) * (l * .5f), a, l, .017f,
                      vec3(.29f, .38f, .16f) * g.range(.75f, 1.15f), 0);
            }
        twig({.0f, .5f}, {.97f, .5f}, .006f, {.5f, .54f, .28f});
    } else {
        bool vert = layer == LF_CYPRESS;
        for (int k = 0; k < 7; k++) {
            float a = g.f() * 2 * PI;
            twig({.5f, .5f}, {.5f + .36f * std::cos(a), .5f + .36f * std::sin(a)}, .004f, {.3f, .25f, .18f});
        }
        for (int k = 0; k < count; k++) {
            float t = float(k) / count, a = g.f() * 2 * PI, r = std::pow(g.f(), .62f) * .47f;
            r *= .8f + .2f * std::sin(a * 3 + layer) * std::cos(a * 7 + layer * 2);
            vec2 c(.5f + r * std::cos(a), .5f + r * std::sin(a));
            float dir = vert                   ? 1.57f + g.range(-.5f, .5f)
                        : layer == LF_EUCALYPT ? -1.57f + g.range(-.8f, .8f)
                        : layer == LF_PINE     ? std::atan2(c.y - .42f, c.x - .5f) + g.range(-.6f, .6f)
                                               : g.f() * 2 * PI;
            float lum = (.52f + .56f * t) * g.range(.82f, 1.18f);
            vec3 col = base * lum;
            if (g.chance(.12f)) col = mix(col, vec3(.6f, .58f, .26f) * lum, .5f);
            stamp(c, dir, len * g.range(.75f, 1.2f), wid * g.range(.8f, 1.2f), col, shape);
        }
    }
    out.resize(size_t(n) * n * 4);
    vec3 avg(0);
    float cnt = 0;
    for (auto& p : px)
        if (p.w > 0) {
            avg += vec3(p.x, p.y, p.z);
            cnt++;
        }
    avg = avg / std::max(1.f, cnt);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            vec3 c(0);
            float a = 0;
            for (int q = 0; q < SS * SS; q++) {
                auto& p = px[size_t(j * SS + q / SS) * N + size_t(i * SS + q % SS)];
                if (p.w > 0) {
                    c += vec3(p.x, p.y, p.z);
                    a++;
                }
            }
            vec3 k = a > 0 ? c / a : avg * .8f;
            uint8_t* o = &out[(size_t(j) * n + size_t(i)) * 4];
            o[0] = uint8_t(clampv(k.x, 0.f, 1.f) * 255);
            o[1] = uint8_t(clampv(k.y, 0.f, 1.f) * 255);
            o[2] = uint8_t(clampv(k.z, 0.f, 1.f) * 255);
            o[3] = uint8_t(a / (SS * SS) * 255);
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
            p[2] = uint8_t(hash2(i, j, 5) * 255);
            p[3] = uint8_t(clampv(c.d1, 0.f, 1.f) * 255);
        }
}

}  // namespace vv
