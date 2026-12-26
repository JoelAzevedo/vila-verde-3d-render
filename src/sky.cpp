#include "sky.h"

#include "shaders_sky.h"

namespace vv {

static constexpr int VN = 64;  // edge of the noise volume
static constexpr int ENV_W = 512, ENV_H = 256, SHADE_N = 384;

// Noise that repeats at the borders of the volume.
static float rnd3(int x, int y, int z, int p, int k) {
    x = ((x % p) + p) % p, y = ((y % p) + p) % p, z = ((z % p) + p) % p;
    return (mix64(uint64_t(x) | uint64_t(y) << 10 | uint64_t(z) << 20 | uint64_t(k) << 40) >> 40) * (1.f / 16777216.f);
}
static float grad3(vec3 q, int p, int k) {
    const int x = int(std::floor(q.x)), y = int(std::floor(q.y)), z = int(std::floor(q.z));
    const vec3 f(q.x - x, q.y - y, q.z - z);
    auto w = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    float r[8];
    for (int i = 0; i < 8; i++) {
        const int a = i & 1, b = i >> 1 & 1, c = i >> 2;
        const float h = rnd3(x + a, y + b, z + c, p, k) * 2 * PI, u = rnd3(x + a, y + b, z + c, p, k + 1) * 2 - 1,
                    s = std::sqrt(1 - u * u);
        r[i] = s * std::cos(h) * (f.x - a) + s * std::sin(h) * (f.y - b) + u * (f.z - c);
    }
    const float X = w(f.x), Y = w(f.y), Z = w(f.z);
    return lerp(lerp(lerp(r[0], r[1], X), lerp(r[2], r[3], X), Y), lerp(lerp(r[4], r[5], X), lerp(r[6], r[7], X), Y),
                Z);
}
static float cells3(vec3 q, int p, int k) {  // 1 at the middle of a cell, 0 far from all of them
    const int x = int(std::floor(q.x)), y = int(std::floor(q.y)), z = int(std::floor(q.z));
    float d = 9;
    for (int c = -1; c <= 1; c++)
        for (int b = -1; b <= 1; b++)
            for (int a = -1; a <= 1; a++) {
                const vec3 o(x + a + rnd3(x + a, y + b, z + c, p, k) - q.x,
                             y + b + rnd3(x + a, y + b, z + c, p, k + 1) - q.y,
                             z + c + rnd3(x + a, y + b, z + c, p, k + 2) - q.z);
                d = std::min(d, dot(o, o));
            }
    return clampv(1 - std::sqrt(d), 0.f, 1.f);
}

void Sky::start() {
    using namespace glsl;
    const std::string L = SKY_LIB, C = CLOUD_LIB, P = PANO_LIB;
    if (!bare) pCloud.start(FULL_VS, L + C + CLOUD_FS), pShade.start(FULL_VS, L + C + CSHADOW_FS);
    pEnv.start(FULL_VS, L + P + ENV_FS);
    pSky.start(FULL_VS, L + P + SKY_FS);
}

bool Sky::prepare() {
    if (made >= VN) return false;
    if (voxels.empty()) voxels.resize(size_t(VN) * VN * VN * 4);
    if (bare) made = VN;
    for (int end = std::min(VN, made + 4); made < end; made++)
        for (int j = 0; j < VN; j++)
            for (int i = 0; i < VN; i++) {
                const vec3 q = vec3(i + .5f, j + .5f, made + .5f) / float(VN);
                float per = 0, a = .55f;
                for (int o = 0, p = 4; o < 4; o++, p *= 2, a *= .5f) per += a * grad3(q * float(p), p, 11 + o * 3);
                per = clampv(.5f + per * .9f, 0.f, 1.f);
                float w[4];
                for (int o = 0, p = 4; o < 4; o++, p *= 2) w[o] = cells3(q * float(p), p, 51 + o * 5);
                const float f0 = w[0] * .625f + w[1] * .25f + w[2] * .125f,
                            f1 = w[1] * .625f + w[2] * .25f + w[3] * .125f, f2 = w[2] * .75f + w[3] * .25f;
                // billows: rounded cells where the soft noise is high
                const float pw0 = clampv(per * (1 - f0) + f0, 0.f, 1.f);
                uint8_t* v = &voxels[(size_t(made) * VN * VN + size_t(j) * VN + size_t(i)) * 4];
                v[0] = uint8_t(pw0 * 255);
                v[1] = uint8_t(f0 * 255);
                v[2] = uint8_t(f1 * 255);
                v[3] = uint8_t(f2 * 255);
            }
    if (made < VN) return true;
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &vol);
    glBindTexture(GL_TEXTURE_3D, vol);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, VN, VN, VN, 0, GL_RGBA, GL_UNSIGNED_BYTE, voxels.data());
    texParams(GL_TEXTURE_3D, true, false, true);
    voxels = {};
    GLint old;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    TexSpec wide = HDR;
    wide.repeat = true;
    for (int k = 0; k < 3; k++) {
        pano[k] = tex2D(wide, pw, ph);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        fPano[k] = frameFor(pano[k]);
    }
    wide.mips = true;
    env = tex2D(wide, ENV_W, ENV_H);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    fEnv = frameFor(env);
    shadow = tex2D(RGBA8, SHADE_N, SHADE_N);
    fShade = frameFor(shadow);
    glGenVertexArrays(1, &vEmpty);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    return false;
}

void Sky::uniforms(const Program& p) const {
    p.use();
    bindTex(0, GL_TEXTURE_2D, lut);
    bindTex(1, GL_TEXTURE_2D, noise);
    bindTex(2, GL_TEXTURE_3D, vol);
    bindTex(3, GL_TEXTURE_2D, pano[was]);
    bindTex(4, GL_TEXTURE_2D, pano[now]);
    p.set("uSkyLut", 0);
    p.set("uNoise", 1);
    p.set("uVol", 2);
    p.set("uPanoA", 3);
    p.set("uPanoB", 4);
    p.set("uFade", settled ? 1.f : float(slice) / float(cycle));
    p.set("uSun", sunDir);
    p.set("uSunCol", air.sun);
    p.set("uSkyMean", air.mean);
    p.set("uGndCol", (air.sun * std::max(0.f, sunDir.y) + air.skyE) * vec3(.2f, .21f, .15f));
    p.set("uCloud", clouds);
    p.set("uNight", night);
    p.set("uTime", time);
    p.set("uWind", vec2(time * .0055f, time * .0021f));  // km
    p.set("uSteps", marches);
}

void Sky::refresh(int from, int to) {
    glBindFramebuffer(GL_FRAMEBUFFER, fPano[next]);
    glViewport(0, 0, pw, ph);
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, from, pw, to - from);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_SCISSOR_TEST);
}

void Sky::turn() {
    const int t = was;
    was = now;
    now = next;
    next = t;
    slice = 0;
}

void Sky::update(vec3 sd, float cloudiness, float nightness, float t, bool atOnce) {
    GLint old, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGetIntegerv(GL_VIEWPORT, vp);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(vEmpty);
    sunDir = sd;
    clouds = cloudiness;
    night = nightness;
    time = t;
    const bool first = lutClouds < 0;
    bool redraw = false;
    if (first || dot(sd, lutSun) < .999998f || cloudiness != lutClouds) {  // a tenth of a degree
        air.update(sd, cloudiness, nightness);
        lutSun = sd;
        lutClouds = cloudiness;
        glActiveTexture(GL_TEXTURE0);
        if (!lut) lut = tex2D({GL_RGBA16F, GL_RGBA, GL_FLOAT}, Air::W, Air::H);
        glBindTexture(GL_TEXTURE_2D, lut);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, Air::W, Air::H, GL_RGBA, GL_FLOAT, air.sky.data());
        redraw = true;
    }
    if (bare) {
        if (first) {
            const float through[4] = {0, 0, 0, 1}, sunny[4] = {1, 1, 1, 1};
            for (const GLuint f : {fPano[0], fPano[1], fPano[2], fShade}) {
                glBindFramebuffer(GL_FRAMEBUFFER, f);
                glClearBufferfv(GL_COLOR, 0, f == fShade ? sunny : through);
            }
        }
    } else if (first || atOnce) {
        uniforms(pCloud);
        refresh(0, ph);
        turn();
        settled = redraw = true;
        cloudSun = sd;
        cloudClouds = cloudiness;
    } else {
        // a few rows per frame; quicker when the light has just changed
        const bool stale = dot(sd, cloudSun) < .99996f || cloudiness != cloudClouds;
        if (stale && cycle != 8) {
            cycle = 8;
            slice = 0;
        }
        uniforms(pCloud);
        refresh(ph * slice / cycle, ph * (slice + 1) / cycle);
        if (++slice >= cycle) {
            turn();
            cloudSun = sd;
            cloudClouds = cloudiness;
            cycle = 96;
            settled = false;
            redraw = true;
        }
    }
    if (!bare) {
        uniforms(pShade);
        glBindFramebuffer(GL_FRAMEBUFFER, fShade);
        glViewport(0, 0, SHADE_N, SHADE_N);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    if (redraw) {
        uniforms(pEnv);
        glBindFramebuffer(GL_FRAMEBUFFER, fEnv);
        glViewport(0, 0, ENV_W, ENV_H);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        bindTex(0, GL_TEXTURE_2D, env);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

void Sky::draw(const mat4& inv) const {
    uniforms(pSky);
    pSky.set("uInv", inv);
    glBindVertexArray(vEmpty);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace vv
