#include "air.h"

namespace vv {

static constexpr float RG = 6360, RT = 6460,
                       SOLAR = 15.5f;  // ground and top of the air; strength of the sun outside it
static const vec3 RAY(5.802e-3f, 13.558e-3f, 33.1e-3f), OZONE(.65e-3f, 1.881e-3f, .085e-3f);
static constexpr float MIE_S = 3.996e-3f * 2.2f, MIE_A = .444e-3f * 2.2f, MIE_G = .78f;  // light summer haze

static vec3 vexp(vec3 v) { return {std::exp(v.x), std::exp(v.y), std::exp(v.z)}; }
struct Medium {
    vec3 ray, ext;
    float mie;
};
static Medium medium(float h) {
    const float r = std::exp(-h / 8), m = std::exp(-h / 1.2f), o = std::max(0.f, 1 - std::fabs(h - 25) / 15);
    Medium q;
    q.ray = RAY * r;
    q.mie = MIE_S * m;
    q.ext = q.ray + vec3((MIE_S + MIE_A) * m) + OZONE * o;
    return q;
}
// distance along a ray to a sphere around the centre of the Earth, or -1
static float toSphere(float r, float mu, float R, bool far) {
    const float d = r * r * (mu * mu - 1) + R * R;
    if (d < 0) return -1;
    const float s = std::sqrt(d), t = -r * mu + (far ? s : -s);
    return t;
}

vec3 Air::transmittance(float h, float mu) const {
    const float x = (.5f + .5f * (mu < 0 ? -1.f : 1.f) * std::sqrt(std::fabs(mu))) * (TW - 1),
                y = std::sqrt(clampv(h / (RT - RG), 0.f, 1.f)) * (TH - 1);
    const int i = std::min(TW - 2, int(x)), j = std::min(TH - 2, int(y));
    const float u = x - i, v = y - j;
    auto T = [&](int a, int b) { return through[size_t(b) * TW + size_t(a)]; };
    return mix(mix(T(i, j), T(i + 1, j), u), mix(T(i, j + 1), T(i + 1, j + 1), u), v);
}
vec3 Air::multiple(float h, float mu) const {
    const float x = clampv(.5f + .5f * mu, 0.f, 1.f) * (MW - 1), y = clampv(h / (RT - RG), 0.f, 1.f) * (MW - 1);
    const int i = std::min(MW - 2, int(x)), j = std::min(MW - 2, int(y));
    const float u = x - i, v = y - j;
    auto T = [&](int a, int b) { return many[size_t(b) * MW + size_t(a)]; };
    return mix(mix(T(i, j), T(i + 1, j), u), mix(T(i, j + 1), T(i + 1, j + 1), u), v);
}

// Light arriving from one direction. With `single` the phase functions are even in all directions and fms collects how
// much of an even glow would come back: the two sums behind the table of repeated scattering.
vec3 Air::march(float h, vec3 dir, vec3 sd, int steps, bool single, vec3* fms) const {
    const float r = RG + h, mu = dir.y, ground = toSphere(r, mu, RG, false);
    const bool hits = ground > 0;
    const float far = hits ? ground : toSphere(r, mu, RT, true);
    const float c = dot(dir, sd), g = MIE_G, pr = single ? 1 / (4 * PI) : 3 / (16 * PI) * (1 + c * c),
                pm = single ? 1 / (4 * PI)
                            : 3 / (8 * PI) * (1 - g * g) * (1 + c * c) /
                                  ((2 + g * g) * std::pow(std::max(1e-4f, 1 + g * g - 2 * g * c), 1.5f));
    vec3 L(0, 0, 0), T(1, 1, 1);
    float t0 = 0;
    for (int k = 0; k < steps; k++) {
        const float q = float(k + 1) / steps, t1 = far * q * q, dt = t1 - t0, t = t0 + dt * .5f;
        t0 = t1;
        const vec3 p(dir.x * t, r + dir.y * t, dir.z * t);
        const float rr = length(p), hh = std::max(0.f, rr - RG), ms = dot(p, sd) / rr;
        const Medium m = medium(hh);
        const vec3 st = transmittance(hh, ms), step = vexp(m.ext * -dt), scat = m.ray + vec3(m.mie);
        vec3 S = (m.ray * pr + vec3(m.mie * pm)) * st;
        if (!single) S += scat * multiple(hh, ms);
        const vec3 e = m.ext;
        auto part = [&](vec3 s) {
            return vec3(T.x * s.x * (1 - step.x) / e.x, T.y * s.y * (1 - step.y) / e.y, T.z * s.z * (1 - step.z) / e.z);
        };
        L += part(S);
        if (fms) *fms += part(scat);
        T = T * step;
    }
    if (hits) {  // sunlit ground under the haze
        const vec3 p(dir.x * far, r + dir.y * far, dir.z * far);
        const float ms = dot(p, sd) / length(p);
        L += T * transmittance(0, ms) * (std::max(0.f, ms) * .3f / PI);
    }
    return L;
}

void Air::init() {
    through.resize(size_t(TW) * TH);
    for (int j = 0; j < TH; j++)
        for (int i = 0; i < TW; i++) {
            const float x = float(i) / (TW - 1) * 2 - 1, mu = x * std::fabs(x), y = float(j) / (TH - 1),
                        h = y * y * (RT - RG), r = RG + h;
            const float far = toSphere(r, mu, RT, true), g = toSphere(r, mu, RG, false);
            vec3 o(0, 0, 0);
            const int K = 60;
            for (int k = 0; k < K; k++) {
                const float t = far * (k + .5f) / K, rr = std::sqrt(r * r + t * t + 2 * r * t * mu);
                o += medium(std::max(0.f, rr - RG)).ext * (far / K);
            }
            // the Earth hides the sun, over about its own width
            const float low = -std::sqrt(std::max(0.f, 1 - RG * RG / (r * r)));
            const float lit = g > 0 ? smoothst(low - .009f, low + .002f, mu) : 1.f;
            through[size_t(j) * TW + size_t(i)] = vexp(o * -1.f) * lit;
        }
    many.assign(size_t(MW) * MW, {});
    for (int j = 0; j < MW; j++)
        for (int i = 0; i < MW; i++) {
            const float mu = float(i) / (MW - 1) * 2 - 1, h = float(j) / (MW - 1) * (RT - RG) + .01f;
            const vec3 sd(std::sqrt(std::max(0.f, 1 - mu * mu)), mu, 0);
            vec3 L(0, 0, 0), f(0, 0, 0);
            const int N = 48;
            for (int k = 0; k < N; k++) {
                const float z = 1 - 2 * (k + .5f) / N, a = k * 2.399963f, q = std::sqrt(1 - z * z);
                L += march(h, {q * std::cos(a), z, q * std::sin(a)}, sd, 16, true, &f) / float(N);
            }
            f = f / float(N);
            many[size_t(j) * MW + size_t(i)] = {L.x / (1 - f.x), L.y / (1 - f.y), L.z / (1 - f.z)};
        }
}

vec3 Air::look(vec3 d, vec3 sd) const {
    const vec2 a = normalize(vec2(d.x, d.z)), b = normalize(vec2(sd.x, sd.z));
    const float phi = std::acos(clampv(dot(a, b), -1.f, 1.f)) / PI, el = std::asin(clampv(d.y, -1.f, 1.f)) / (PI / 2);
    const float x = std::sqrt(phi) * (W - 1),
                y = (.5f + .5f * (el < 0 ? -1.f : 1.f) * std::sqrt(std::fabs(el))) * (H - 1);
    const int i = std::min(W - 2, int(x)), j = std::min(H - 2, int(y));
    const float u = x - i, v = y - j;
    auto T = [&](int p, int q) {
        const float* s = &sky[(size_t(q) * W + size_t(p)) * 4];
        return vec3(s[0], s[1], s[2]);
    };
    return mix(mix(T(i, j), T(i + 1, j), u), mix(T(i, j + 1), T(i + 1, j + 1), u), v);
}

void Air::update(vec3 sd, float clouds, float night) {
    if (through.empty()) init();
    sky.resize(size_t(W) * H * 4);
    const vec3 flat = vec3(sd.x, 0, sd.z), fwd = length(flat) > 1e-4f ? normalize(flat) : vec3(1, 0, 0),
               side = cross(fwd, {0, 1, 0});
    const vec3 dark(.0021f, .0034f, .0088f),
        town(.0105f, .0082f, .0062f);  // night sky, and the glow of the lamps on it
    for (int j = 0; j < H; j++) {
        const float y = float(j) / (H - 1) * 2 - 1, el = y * std::fabs(y) * PI / 2;
        for (int i = 0; i < W; i++) {
            const float x = float(i) / (W - 1), az = x * x * PI;
            const vec3 d = (fwd * std::cos(az) + side * std::sin(az)) * std::cos(el) + vec3(0, std::sin(el), 0);
            vec3 L = march(.12f, d, sd, 26, false, nullptr) *
                     (SOLAR * 1.7f);  // more than physics: eyes and cameras lift the sky and the shade
            L += (dark + town * std::exp(-std::max(0.f, el) * 5.f)) * night;
            float* s = &sky[(size_t(j) * W + size_t(i)) * 4];
            s[0] = L.x;
            s[1] = L.y;
            s[2] = L.z;
            s[3] = 1;
        }
    }
    sun = transmittance(.12f, sd.y) * (SOLAR / PI) * vec3(1.04f, 1, .93f);
    // the sky as a light: sum over directions, clouds as a brighter, greyer part of it
    for (vec3& c : sh) c = {0, 0, 0};
    mean = {0, 0, 0};
    const int N = 600;
    float weight = 0;
    vec3 open(0, 0, 0);
    for (int k = 0; k < N; k++) {
        const float z = (k + .5f) / N, a = k * 2.399963f, q = std::sqrt(1 - z * z);
        open += look({q * std::cos(a), z, q * std::sin(a)}, sd) / float(N);
    }
    const vec3 cloud = open * .75f + sun * (.16f * smoothst(-.05f, .25f, sd.y));
    for (int k = 0; k < N; k++) {
        const float z = (k + .5f) / N, a = k * 2.399963f, q = std::sqrt(1 - z * z);
        const vec3 d(q * std::cos(a), z, q * std::sin(a));
        const vec3 L = mix(look(d, sd), cloud, clouds * .62f * smoothst(.02f, .3f, d.y)), w = L * (2 * PI / N);
        const float b[9] = {.282095f,
                            .488603f * d.y,
                            .488603f * d.z,
                            .488603f * d.x,
                            1.092548f * d.x * d.y,
                            1.092548f * d.y * d.z,
                            .315392f * (3 * d.z * d.z - 1),
                            1.092548f * d.x * d.z,
                            .546274f * (d.x * d.x - d.y * d.y)};
        for (int i = 0; i < 9; i++) sh[i] += w * b[i];
        mean += L / float(N);
        weight += d.y;
    }
    // folded with the cosine law and with the constants of the basis, ready for the shader
    const float A[3] = {1, 2.f / 3, .25f};
    const float Y[9] = {.282095f, .488603f, .488603f, .488603f, 1.092548f, 1.092548f, .315392f, 1.092548f, .546274f};
    for (int i = 0; i < 9; i++) {
        const vec3 c = sh[i] * (Y[i] * A[i == 0 ? 0 : i < 4 ? 1 : 2]);
        // a camera that is set for the sun and the shade alike shows the shade less blue than it is
        sh[i] = mix(c, vec3(1.03f, 1, .95f) * dot(c, {.2126f, .7152f, .0722f}), .36f);
    }
    auto E = [&](vec3 n) {
        vec3 e = sh[0] + sh[1] * n.y + sh[2] * n.z + sh[3] * n.x + sh[4] * (n.x * n.y) + sh[5] * (n.y * n.z) +
                 sh[6] * (3 * n.z * n.z - 1) + sh[7] * (n.x * n.z) + sh[8] * (n.x * n.x - n.y * n.y);
        return e;
    };
    skyE = E({0, 1, 0});
    horizon = {0, 0, 0};
    for (int k = 0; k < 16; k++) {
        const float a = (k + .5f) / 16 * 2 * PI;
        horizon += look(normalize({std::cos(a), .05f, std::sin(a)}), sd) / 16.f;
    }
    // exposure for a scene of average brightness, half adapted to the dark
    const vec3 lum(.2126f, .7152f, .0722f);
    const float light = .24f * (dot(sun, lum) * std::max(0.f, sd.y) * .75f + dot(skyE, lum)) + .012f * night;
    exposure = .4f / std::pow(std::max(light, 1e-4f), .8f) * std::pow(.75f, -.2f);
}

}  // namespace vv
