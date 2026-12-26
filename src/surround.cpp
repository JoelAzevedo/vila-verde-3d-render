#include "surround.h"

#include "shaders_sky.h"

namespace vv {

void Surround::start() {
    pSeen.start(glsl::FULL_VS, glsl::SEEN_FS);
    pBounce.start(glsl::FULL_VS, glsl::BOUNCE_FS);
}

// Height maps and the colour of the ground of one sheet. `ground` comes back in cells twice as wide as the sheet's.
void Surround::maps(const World& w, int sheet, const float* tall, const float* wide, std::vector<float>& g) {
    constexpr int T = SHEET_N, G = T / 2;  // cells of the fine and of the coarse map
    const float HALF = SHEETS[sheet].half(), C = SHEETS[sheet].cell, D = 2 * C;
    std::vector<float> h(size_t(T) * T * 2);
    g.resize(size_t(G) * G);
    auto at = [&](int i, float cell) { return (float(i) + .5f) * cell - HALF; };
    auto level = [&](vec2 p) { return length(p) < MODEL_RADIUS + 20 ? w.ter.at(p) : w.land(p); };
    for (int j = 0; j < G; j++)
        for (int i = 0; i < G; i++) g[size_t(j) * G + size_t(i)] = level({at(i, D), at(j, D)});
    for (int j = 0; j < T; j++)
        for (int i = 0; i < T; i++) {
            float* p = &h[(size_t(j) * T + size_t(i)) * 2];
            p[0] = p[1] = level({at(i, C), at(j, C)});
        }
    Raster<float> roof(T, C, 0);
    for (auto& b : w.buildings) {
        const float z = b.eave() + (b.roof == RK::Flat ? .6f : std::min(2.f, b.rad * .22f));
        if (b.kind == BK::Canopy || b.kind == BK::Ruin) continue;
        Poly p;
        p.outer = b.fp;
        roof.fill(p, [&](float& c, int, int) { c = std::max(c, z); });
    }
    for (size_t k = 0; k < roof.d.size(); k++)
        if (roof.d[k] > 0) h[k * 2] = h[k * 2 + 1] = std::max(h[k * 2], roof.d[k]);
    for (int t = 0; t < I_TREES; t++)
        for (auto& c : w.chunks) {
            const Range& r = c.inst[size_t(t)];
            for (uint32_t k = r.first; k < r.first + r.count; k++) {
                const Inst& q = w.inst[k];
                const float R = wide[t] * q.s * .85f, z = q.p.y + tall[t] * q.s * .92f;
                const vec2 m = toMap(q.p);
                const auto cell = [&](float v) { return int(std::floor((v + HALF) / C)); };
                const int i0 = cell(m.x - R), i1 = cell(m.x + R), j0 = cell(m.y - R), j1 = cell(m.y + R);
                for (int j = std::max(0, j0); j <= std::min(T - 1, j1); j++)
                    for (int i = std::max(0, i0); i <= std::min(T - 1, i1); i++) {
                        const vec2 d = vec2(at(i, C), at(j, C)) - m;
                        const float e = dot(d, d) / (R * R + 1);
                        if (e < 1) {
                            float& o = h[(size_t(j) * T + size_t(i)) * 2 + 1];
                            o = std::max(o, z - e * tall[t] * q.s * .3f);
                        }
                    }
            }
        }
    // colour of the ground, a square root of it for the eight bits
    std::vector<uint8_t> c(size_t(G) * G * 4);
    auto linear = [](uint8_t v) { return std::pow(v / 255.f, 2.2f); };
    for (int j = 0; j < G; j++)
        for (int i = 0; i < G; i++) {
            vec3 s(0, 0, 0);
            float open = 0;
            for (int b = 0; b < 2; b++)
                for (int a = 0; a < 2; a++) {
                    const vec2 m(at(i * 2 + a, C), at(j * 2 + b, C));
                    const uint8_t o = w.occ.get(m);
                    if (o & OC_BUILD) continue;
                    vec3 k;
                    if (o & OC_ROAD) k = {.17f, .165f, .155f};
                    else if (o & (OC_WALK | OC_PATH)) k = {.33f, .31f, .28f};
                    else if (o & OC_AREA) k = {.27f, .26f, .23f};
                    else {
                        const uint8_t* q =
                            &w.grounds[size_t(sheet)].rgba[(size_t(j * 2 + b) * T + size_t(i * 2 + a)) * 4];
                        k = {linear(q[0]), linear(q[1]), linear(q[2])};
                    }
                    s += k;
                    open += 1;
                }
            uint8_t* p = &c[(size_t(j) * G + size_t(i)) * 4];
            const float f = open > 0 ? 1 / open : 0;
            p[0] = uint8_t(std::sqrt(clampv(s.x * f, 0.f, 1.f)) * 255);
            p[1] = uint8_t(std::sqrt(clampv(s.y * f, 0.f, 1.f)) * 255);
            p[2] = uint8_t(std::sqrt(clampv(s.z * f, 0.f, 1.f)) * 255);
            p[3] = uint8_t(open / 4 * 255);
        }

    glActiveTexture(GL_TEXTURE0);
    top[sheet] = tex2D({GL_RG16F, GL_RG, GL_FLOAT}, T, T, h.data());
    height[sheet] = tex2D({GL_R16F, GL_RED, GL_FLOAT}, G, G, g.data());
    albedo[sheet] = tex2D(RGBA8, G, G, c.data());
}

void Surround::build(const World& w, const float* tall, const float* wide, int size) {
    n = size;
    constexpr int G = SHEET_N / 2;
    std::vector<float> g;  // of the town in the end
    glActiveTexture(GL_TEXTURE0);
    ground = texLayers(GL_TEXTURE_2D_ARRAY, {GL_R16F, GL_RED, GL_FLOAT}, G, G, LAYERS);
    for (int k = LAYERS; k-- > 0;) {
        maps(w, k, tall, wide, g);
        glBindTexture(GL_TEXTURE_2D_ARRAY, ground);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, G, G, 1, GL_RED, GL_FLOAT, g.data());
    }
    GLint old, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGetIntegerv(GL_VIEWPORT, vp);
    {
        constexpr int F = LIGHT ? 512 : 2048;  // of the middle 1024 m
        Raster<float> f(F, 1024.f / F, 0);
        for (int j = 0; j < F; j++)
            for (int i = 0; i < F; i++) {  // between the points of the ground map
                const vec2 m = f.centre(i, j);
                const float x = clampv((m.x + TOWN_HALF) / 2 - .5f, 0.f, G - 1.01f),
                            y = clampv((m.y + TOWN_HALF) / 2 - .5f, 0.f, G - 1.01f), u = x - std::floor(x),
                            v = y - std::floor(y);
                const size_t a = size_t(std::floor(y)) * G + size_t(std::floor(x));
                f.at(i, j) = lerp(lerp(g[a], g[a + 1], u), lerp(g[a + G], g[a + G + 1], u), v);
            }
        for (auto& b : w.buildings) {
            if (b.kind == BK::Canopy || b.kind == BK::Ruin || std::fabs(b.c.x) > 540 || std::fabs(b.c.y) > 540)
                continue;
            Poly p;
            p.outer = b.fp;
            const float z = b.eave() + (b.roof == RK::Flat ? .6f : .3f);
            f.fill(p, [&](float& c, int, int) { c = std::max(c, z); });
        }
        town = tex2D({GL_R16F, GL_RED, GL_FLOAT}, F, F, f.d.data());
        glBindTexture(GL_TEXTURE_2D, town);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    seen = texLayers(GL_TEXTURE_3D, RGBA8, n, n, 8 * LAYERS);
    TexSpec m = HDR;
    m.mips = true;
    bounce = texLayers(GL_TEXTURE_2D_ARRAY, m, G / 2, G / 2, LAYERS);
    glGenFramebuffers(LAYERS, fBounce);
    for (int k = 0; k < LAYERS; k++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fBounce[k]);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, bounce, 0, k);
    }
    glGenVertexArrays(1, &vEmpty);
    glBindVertexArray(vEmpty);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    GLuint f;
    glGenFramebuffers(1, &f);
    glBindFramebuffer(GL_FRAMEBUFFER, f);
    pSeen.use();
    bindTex(0, GL_TEXTURE_3D, 0);
    pSeen.set("uTop", 1);
    pSeen.set("uGndH", 2);
    const GLenum bufs[4] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
    for (int sheet = 0; sheet < LAYERS; sheet++) {
        bindTex(1, GL_TEXTURE_2D, top[sheet]);
        bindTex(2, GL_TEXTURE_2D, height[sheet]);
        pSeen.set("uSpan", vec2(SHEETS[sheet].half() * 2, std::max(3.f, SHEETS[sheet].cell * 1.4f)));
        for (int half = 0; half < 2; half++) {
            float z[4];
            for (int k = 0; k < 4; k++) {
                z[k] = .5f + 33.5f * std::pow((half * 4 + k) / 7.f, 1.9f);
                glFramebufferTextureLayer(GL_FRAMEBUFFER, bufs[k], seen, 0, sheet * 8 + half * 4 + k);
            }
            glDrawBuffers(4, bufs);
            glViewport(0, 0, n, n);
            pSeen.set("uStorey", vec4{z[0], z[1], z[2], z[3]});
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glDeleteFramebuffers(1, &f);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glBindVertexArray(0);
    last = {0, 0, 0};
}

void Surround::light(vec3 sun, vec3 sunCol, vec3 skyE) {
    if (!seen || dot(sun, last) > .99999f) return;
    last = sun;
    GLint old, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGetIntegerv(GL_VIEWPORT, vp);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(vEmpty);
    glViewport(0, 0, SHEET_N / 4, SHEET_N / 4);
    pBounce.use();
    bindTex(4, GL_TEXTURE_3D, seen);
    pBounce.set("uTop", 1);
    pBounce.set("uGndH", 2);
    pBounce.set("uAlbedo", 3);
    pBounce.set("uVis", 4);
    pBounce.set("uSun", sun);
    pBounce.set("uSunCol", sunCol);
    pBounce.set("uSkyE", skyE);
    for (int k = 0; k < LAYERS; k++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fBounce[k]);
        bindTex(1, GL_TEXTURE_2D, top[k]);
        bindTex(2, GL_TEXTURE_2D, height[k]);
        bindTex(3, GL_TEXTURE_2D, albedo[k]);
        pBounce.set("uSpan", vec2(SHEETS[k].half() * 2, 0));
        pBounce.set("uSheet", float(k));
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    bindTex(0, GL_TEXTURE_2D_ARRAY, bounce);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

}  // namespace vv
