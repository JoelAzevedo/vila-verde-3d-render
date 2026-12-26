#include "renderer.h"

#include <utility>
#include "facade.h"
#include "shaders.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace vv {

static constexpr int CUBE = 192;  // edge of the mirror picture

bool Renderer::init(std::string& err) {
    using namespace glsl;
    post.plain = q.spare > 0;
    sky.bare = q.spare > 1;
    pUi.start(UI_VS, UI_FS);  // the loading screen needs this one at once, the others follow
    if (!pUi.finish(err) || !gpuCheck(err)) return false;
    if (!text.init()) {
        err = "fonts not found in data/fonts";
        return false;
    }
    ui.font = &text;
    glGenVertexArrays(1, &vEmpty);
    glActiveTexture(GL_TEXTURE0);
    std::vector<uint8_t> n;
    makeNoise(256, n);
    TexSpec grainy = RGBA8;
    grainy.mips = grainy.repeat = true;
    tNoise = tex2D(grainy, 256, 256, n.data(), true);
    sky.share(tNoise);
    sky.configure(q.skyW, q.skyH, q.skySteps);
    uint8_t one[4] = {0, 0, 0, 0};
    tMini[0] = tex2D(RGBA8, 1, 1, one);
    TexSpec colour{GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true, true};
    tAlb = texLayers(GL_TEXTURE_2D_ARRAY, colour, q.tex, q.tex, TEX_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, true, true);
    tNrm = texLayers(GL_TEXTURE_2D_ARRAY, grainy, q.tex, q.tex, TEX_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, true, true);
    tLeaf = texLayers(GL_TEXTURE_2D_ARRAY, colour, q.tex, q.tex, LEAF_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    tLeafN = texLayers(GL_TEXTURE_2D_ARRAY, grainy, std::min(q.tex, 512), std::min(q.tex, 512), LEAF_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    // the shadow map is read in two ways: compared with a depth, and as plain depths
    TexSpec depth = LIGHT ? TexSpec{GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, false} : DEPTH;
    depth.linear = true;
    tShadow = texLayers(GL_TEXTURE_2D_ARRAY, depth, q.shadow, q.shadow, 5);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenSamplers(1, &plainRead);
    glSamplerParameteri(plainRead, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(plainRead, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(plainRead, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(plainRead, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(plainRead, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    glGenFramebuffers(1, &fShadow);
    if (q.probe) {
        glGenTextures(1, &tCube);
        glBindTexture(GL_TEXTURE_CUBE_MAP, tCube);
        for (int k = 0; k < 6; k++)
            glTexImage2D(GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + k), 0, GL_RGBA16F, CUBE, CUBE, 0, GL_RGBA,
                         GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        dCube = tex2D(DEPTH, CUBE, CUBE);
        glGenFramebuffers(1, &fCube);
        GLint old;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
        glBindFramebuffer(GL_FRAMEBUFFER, fCube);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, dCube, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    }
    glGenVertexArrays(1, &gUi.vao);
    glBindVertexArray(gUi.vao);
    glGenBuffers(1, &gUi.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gUi.vbo);
    const GLsizei S = sizeof(UiVertex);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, S, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, S, (void*)8);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, S, (void*)16);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, S, (void*)20);
    glBindVertexArray(0);
    return true;
}

bool Renderer::startPrograms() {
    using namespace glsl;
    if (progStart > 7) return false;
    const std::string C = COMMON,
                      S = post.plain ? "#define ONE\n#define PLAIN\n"
                          : q.soft   ? "#define SOFT\n"
                                     : "",
                      F = S + (q.relief ? "#define RELIEF\n" : ""), M = q.probe ? "#define PROBE\n" : "";
    auto go = [&](Program& p) {
        waiting.push_back(&p);
        started++;
    };
    switch (progStart++) {
        case 0:
            pObj.start(OBJ_VS, C + OBJ_FS, F + M);
            go(pObj);
            break;
        case 1:
            pObjI.start(OBJ_VS, C + OBJ_FS, F + M + "#define INST\n#define MOVES\n");
            go(pObjI);
            break;
        case 2:
            pTer.start(TER_VS, C + MEADOW + TER_FS, S);
            go(pTer);
            break;
        case 3:
            pGrass.start(std::string(MEADOW) + GRA_VS, C + GRA_FS, S + "#define MOVES\n");
            pBake.start(OBJ_VS, C + OBJ_FS, "#define BAKE\n#define ONE\n");
            go(pGrass);
            go(pBake);
            break;
        case 4:
            pImp.start(IMP_VS, C + IMP_FS, S);
            go(pImp);
            sky.start();
            for (Program* p : sky.programs()) go(*p);
            break;
        case 5:
            pSha.start(SHA_VS, SHA_FS);
            pShaI.start(SHA_VS, SHA_FS, "#define INST\n");
            pShaImp.start(IMP_VS, SHI_FS);
            pWire.start(WIRE_VS, WIRE_FS);
            pGlow.start(GLOW_VS, GLOW_FS);
            pGtxt.start(GTXT_VS, GTXT_FS);
            pSign.start(GTXT_VS, SIGN_FS);
            pPane.start(OBJ_VS, C + PANE_FS, M + "#define INST\n#define ONE\n");
            pRail.start(OBJ_VS, C + PANE_FS, M + "#define ONE\n");
            pFolk.start(FOLK_VS, C + FOLK_FS, F + M + "#define MOVES\n");
            pFolkDark.start(FOLK_VS, DARK_FS, "#define DARK\n");
            for (Program* p :
                 {&pSha, &pShaI, &pShaImp, &pWire, &pGlow, &pGtxt, &pSign, &pPane, &pRail, &pFolk, &pFolkDark})
                go(*p);
            break;
        case 6:
            post.start();
            for (Program* p : post.programs()) go(*p);
            surround.start();
            for (Program* p : surround.programs()) go(*p);
            break;
        case 7:
            if (!q.probe) break;
            pObjP.start(OBJ_VS, C + OBJ_FS, "#define ONE\n");
            pTerP.start(TER_VS, C + MEADOW + TER_FS, "#define ONE\n");
            pImpP.start(IMP_VS, C + IMP_FS, "#define ONE\n");
            for (Program* p : {&pObjP, &pTerP, &pImpP}) go(*p);
            break;
        default: return false;
    }
    return true;
}
int Renderer::finishPrograms(std::string& err) {
    if (waiting.empty()) return 0;
    Program* p = waiting.front();
    const auto now = std::chrono::steady_clock::now();
    if (asked != p) askedFrom = now;
    asked = p;
    if (!p->done() && now - askedFrom < std::chrono::seconds(20))
        return 1;  // a driver that never answers must not stop us
    waiting.erase(waiting.begin());
    return p->finish(err) ? 1 : -1;
}

bool Renderer::textureStep() {
    int k = texStep++;
    if (k % 6 == 0) settle();
    std::vector<uint8_t> a, b;
    glActiveTexture(GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (k < TEX_LAYERS) {
        makeTexture(k, q.tex, a, b, texAvg[k]);
        glBindTexture(GL_TEXTURE_2D_ARRAY, tAlb);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, q.tex, q.tex, 1, GL_RGBA, GL_UNSIGNED_BYTE, a.data());
        glBindTexture(GL_TEXTURE_2D_ARRAY, tNrm);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, q.tex, q.tex, 1, GL_RGBA, GL_UNSIGNED_BYTE, b.data());
        return true;
    }
    if (k < TEX_LAYERS + LEAF_LAYERS) {
        makeLeaf(k - TEX_LAYERS, q.tex, a);
        glBindTexture(GL_TEXTURE_2D_ARRAY, tLeaf);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k - TEX_LAYERS, q.tex, q.tex, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        a.data());
        const int n = std::min(q.tex, 512);
        makeLeafFaces(k - TEX_LAYERS, n, b);
        glBindTexture(GL_TEXTURE_2D_ARRAY, tLeafN);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k - TEX_LAYERS, n, n, 1, GL_RGBA, GL_UNSIGNED_BYTE, b.data());
        return true;
    }
    if (k == TEX_LAYERS + LEAF_LAYERS) {
        for (GLuint t : {tAlb, tNrm, tLeaf, tLeafN}) {
            glBindTexture(GL_TEXTURE_2D_ARRAY, t);
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        }
        for (int t = 0; t < I_COUNT; t++) {
            IT it = IT(t);
            if (isCar(it)) continue;
            for (int l = 0; l < (t < I_TREES ? 3 : 1); l++) {
                if (l == 0 && t < I_TREES && q.treeClose <= 0) continue;
                Mesh m = propMesh(it, l);
                if (l == (t < I_TREES ? 1 : 0)) {
                    float h = 0, r = 0;
                    for (auto& v : m.v) {
                        h = std::max(h, v.p.y);
                        r = std::max(r, std::hypot(v.p.x, v.p.z));
                    }
                    props[t].box = {std::max(h / 2, r) * 1.04f, h / 2};
                    props[t].tall = h;
                    props[t].wide = r;
                }
                props[t].lod[l] = makeMesh(m);
            }
        }
        return true;
    }
    if (const int t = k - TEX_LAYERS - LEAF_LAYERS - 1; t < CAR_TYPES) {
        Prop& o = props[I_CARS + t];
        for (int l = q.carClose > 0 ? 0 : 1; l < 4; l++) {
            const CarMesh m = carMesh(CarType(t), l);
            o.lod[l] = makeMesh(m.body);
            if (l == 0) o.glass = makeMesh(m.glass);
        }
        const CarFacts& f = carFacts(CarType(t));
        o.wide = f.length / 2;
        o.tall = 1.5f;
        return true;
    }
    if (k == TEX_LAYERS + LEAF_LAYERS + 1 + CAR_TYPES) {
        bakeImpostors();
        return true;
    }
    return sky.prepare();
}

// Picture units: every sampler keeps its number in all programs.
enum {
    T_ALB,
    T_NRM,
    T_LEAF,
    T_SHADOW,
    T_LEAFN,
    T_LAMPS,
    T_FAR,
    T_NOISE,
    T_AUX,
    T_GROUND,
    T_CLASS,
    T_IMPA,
    T_IMPN,
    T_FONT,
    T_MINI,
    T_HGT,
    T_SHADOWZ,
    T_ENV,
    T_CUBE,
    T_SEEN,
    T_BOUNCE,
    T_CLOUD,
    T_GNDH,
    T_TOWN,
    T_MOVES
};
void Renderer::bindTextures() const {
    bindTex(T_ALB, GL_TEXTURE_2D_ARRAY, tAlb);
    bindTex(T_NRM, GL_TEXTURE_2D_ARRAY, tNrm);
    bindTex(T_LEAF, GL_TEXTURE_2D_ARRAY, tLeaf);
    bindTex(T_LEAFN, GL_TEXTURE_2D_ARRAY, tLeafN);
    bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, tShadow);
    bindTex(T_NOISE, GL_TEXTURE_2D, tNoise);
    bindTex(T_LAMPS, GL_TEXTURE_2D, tLamps ? tLamps : tNoise);
    bindTex(T_FAR, GL_TEXTURE_2D_ARRAY, tFar ? tFar : tAlb);
    bindTex(T_AUX, GL_TEXTURE_2D_ARRAY, tAux ? tAux : tLeaf);
    bindTex(T_GROUND, GL_TEXTURE_2D_ARRAY, tGround ? tGround : tLeaf);
    bindTex(T_CLASS, GL_TEXTURE_2D_ARRAY, tClass ? tClass : tLeaf);
    bindTex(T_IMPA, GL_TEXTURE_2D_ARRAY, tImpA ? tImpA : tLeaf);
    bindTex(T_IMPN, GL_TEXTURE_2D_ARRAY, tImpN ? tImpN : tLeaf);
    bindTex(T_FONT, GL_TEXTURE_2D, text.atlas);
    bindTex(T_MINI, GL_TEXTURE_2D, tMini[tMini[1] ? ui.whole : 0]);
    bindTex(T_HGT, GL_TEXTURE_2D, tHgt ? tHgt : tNoise);
    bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, tShadow);
    glBindSampler(T_SHADOWZ, plainRead);
    bindTex(T_ENV, GL_TEXTURE_2D, sky.env ? sky.env : tNoise);
    bindTex(T_CUBE, GL_TEXTURE_CUBE_MAP, tCube);
    bindTex(T_SEEN, GL_TEXTURE_3D, surround.seen);
    bindTex(T_BOUNCE, GL_TEXTURE_2D_ARRAY, surround.bounce ? surround.bounce : tLeaf);
    bindTex(T_CLOUD, GL_TEXTURE_2D, sky.shadow ? sky.shadow : tNoise);
    bindTex(T_GNDH, GL_TEXTURE_2D_ARRAY, surround.ground ? surround.ground : tLeaf);
    bindTex(T_TOWN, GL_TEXTURE_2D, surround.town ? surround.town : tNoise);
    bindTex(T_MOVES, GL_TEXTURE_2D, tMoves ? tMoves : tNoise);
}
static void samplers(const Program& p) {
    static const std::pair<const char*, int> S[] = {
        {"uAlb", T_ALB},       {"uNrm", T_NRM},         {"uLeaf", T_LEAF},     {"uLeafN", T_LEAFN},
        {"uShadow", T_SHADOW}, {"uNoise", T_NOISE},     {"uNoiseV", T_NOISE},  {"uAux", T_AUX},
        {"uGround", T_GROUND}, {"uGroundV", T_GROUND},  {"uClass", T_CLASS},   {"uClassV", T_CLASS},
        {"uImpA", T_IMPA},     {"uImpN", T_IMPN},       {"uFont", T_FONT},     {"uMini", T_MINI},
        {"uHgt", T_HGT},       {"uShadowZ", T_SHADOWZ}, {"uEnv", T_ENV},       {"uProbe", T_CUBE},
        {"uSeen", T_SEEN},     {"uBounce", T_BOUNCE},   {"uCloudSh", T_CLOUD}, {"uGndH", T_GNDH},
        {"uTown", T_TOWN},     {"uMoves", T_MOVES},     {"uLamps", T_LAMPS},   {"uFar", T_FAR}};
    for (auto& s : S) p.set(s.first, s.second);
    float metres[TEX_LAYERS], relief[TEX_LAYERS];
    for (int k = 0; k < TEX_LAYERS; k++) {
        metres[k] = texMetres(k);
        relief[k] = texRelief(k);
    }
    glUniform1fv(p.loc("uTexM"), TEX_LAYERS, metres);
    glUniform1fv(p.loc("uRelief"), TEX_LAYERS, relief);
}

void Renderer::bakeImpostors() {
    const int F = 4, n = q.impostor;
    TexSpec s = RGBA8;
    s.mips = true;
    glActiveTexture(GL_TEXTURE0);
    tImpA = texLayers(GL_TEXTURE_2D_ARRAY, s, n, n, I_TREES * F);
    tImpN = texLayers(GL_TEXTURE_2D_ARRAY, s, n, n, I_TREES * F);
    GLint old;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    GLuint fb, rb;
    glGenFramebuffers(1, &fb);
    glGenRenderbuffers(1, &rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, n, n);
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
    const GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    pBake.use();
    bindTextures();
    bindTex(T_IMPA, GL_TEXTURE_2D_ARRAY, 0);  // they are being drawn
    bindTex(T_IMPN, GL_TEXTURE_2D_ARRAY, 0);
    samplers(pBake);
    pBake.set("uMode", 0);
    for (int t = 0; t < I_TREES; t++)
        for (int f = 0; f < F; f++) {
            for (int k = 0; k < 2; k++)
                glFramebufferTextureLayer(GL_FRAMEBUFFER, bufs[k], k ? tImpN : tImpA, 0, t * F + f);
            glDrawBuffers(2, bufs);
            glViewport(0, 0, n, n);
            const float c0[4] = {.2f, .26f, .12f, 0}, c1[4] = {.5f, .8f, .8f, 0}, d = 1;
            glClearBufferfv(GL_COLOR, 0, c0);
            glClearBufferfv(GL_COLOR, 1, c1);
            glClearBufferfv(GL_DEPTH, 0, &d);
            float el = f * PI / 6, r = props[t].box.x;
            vec3 C(0, props[t].box.y, 0), V(0, std::sin(el), std::cos(el)), R(1, 0, 0), U = cross(V, R);
            mat4 m;
            std::memset(m.m, 0, sizeof m.m);
            vec3 rows[3] = {R / r, U / r, V * (-1 / (4 * r))};
            for (int i = 0; i < 3; i++) {
                m.at(i, 0) = rows[i].x;
                m.at(i, 1) = rows[i].y;
                m.at(i, 2) = rows[i].z;
                m.at(i, 3) = -dot(rows[i], C);
            }
            m.at(3, 3) = 1;
            float b3[9] = {R.x, U.x, V.x, R.y, U.y, V.y, R.z, U.z, V.z};
            glUniformMatrix3fv(pBake.loc("uBake"), 1, GL_FALSE, b3);
            pBake.set("uVP", m);
            pBake.set("uEye", C + V * 100.f);
            glBindVertexArray(props[t].lod[1].vao);
            glDrawElements(GL_TRIANGLES, props[t].lod[1].count, GL_UNSIGNED_INT, nullptr);
        }
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glDeleteFramebuffers(1, &fb);
    glDeleteRenderbuffers(1, &rb);
    for (GLuint t : {tImpA, tImpN}) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, t);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    }
}

static vec3 lampHead(int t) { return t == I_LAMP ? vec3(1.78f, 8.2f, 0) : vec3(.42f, 5.62f, 0); }
// Every spot asks for its four nearest street lamps.
void Renderer::placeLamps(const World& w) {
    constexpr int W = 512, LIST = 16;
    constexpr float reach = 30;
    std::vector<vec4> at;
    for (int t : {I_LAMP, I_LAMP2})
        for (auto& c : w.chunks)
            for (uint32_t i = c.inst[size_t(t)].first; i < c.inst[size_t(t)].first + c.inst[size_t(t)].count; i++) {
                const Inst& o = w.inst[i];
                const vec3 h = lampHead(t) * o.s;
                at.push_back({o.p.x + std::cos(o.yaw) * h.x, o.p.y + h.y - .1f, o.p.z - std::sin(o.yaw) * h.x,
                              t == I_LAMP ? 15.f : 7.5f});
            }
    for (auto& d : w.drawn)
        if (isStation(d)) stationLights(w, d, at);
        else if (d.f && (d.f->is("model", "saucer lamp") || d.f->is("model", "mast lamp"))) {
            const bool mast = d.f->is("model", "mast lamp");
            const float t = d.f->num("turn", 0) * PI / 180;
            const vec2 p = d.c + vec2(std::sin(t), std::cos(t)) * (mast ? 0.f : .42f);
            const vec3 q = toWorld(p, w.floorAt(p) + (mast ? d.f->num("height", 9.5f) - .3f : 4.4f));
            at.push_back({q.x, q.y, q.z, mast ? 22.f : 8.f});
        }
    elevationLights(w, at);
    if (at.size() > size_t(W * LIST)) at.resize(size_t(W * LIST));
    std::vector<vec4> d(size_t(W) * (2 * W + LIST), vec4{-1, -1, -1, -1});
    std::copy(at.begin(), at.end(), d.begin());
    for (int sheet : {SHEET_TOWN, SHEET_WIDE}) {
        const float half = SHEETS[sheet].half(), cell = 2 * half / W;
        std::vector<vec4> away(size_t(W) * W, vec4{1e9f, 1e9f, 1e9f, 1e9f});
        for (size_t n = 0; n < at.size(); n++) {
            const vec2 p = toMap({at[n].x, at[n].y, at[n].z});
            const int i0 = int((p.x - reach + half) / cell), i1 = int((p.x + reach + half) / cell),
                      j0 = int((p.y - reach + half) / cell), j1 = int((p.y + reach + half) / cell);
            for (int j = std::max(0, j0); j <= std::min(W - 1, j1); j++)
                for (int i = std::max(0, i0); i <= std::min(W - 1, i1); i++) {
                    float far = length(vec2((float(i) + .5f) * cell, (float(j) + .5f) * cell) - vec2(half, half) - p);
                    if (far > reach + cell) continue;
                    float *f = &away[size_t(j) * W + size_t(i)].x,
                          *k = &d[size_t(j + LIST + W * sheet) * W + size_t(i)].x, who = float(n);
                    for (int s = 0; s < 4; s++)
                        if (far < f[s]) std::swap(far, f[s]), std::swap(who, k[s]);
                }
        }
    }
    tLamps = tex2D({GL_RGBA32F, GL_RGBA, GL_FLOAT, false}, W, 2 * W + LIST, d.data());
}

void Renderer::takeSurfaces(World& w) {
    if (!gSurf.vao) gSurf = makeMesh(w.surf);
}
void Renderer::takeTown(World& w) {
    takeSurfaces(w);
    if (gTer.vao) return;
    glGenVertexArrays(1, &gTer.vao);
    glBindVertexArray(gTer.vao);
    glGenBuffers(1, &gTer.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gTer.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.tv.size() * sizeof(TerrainVertex)), w.tv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 16, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, 16, (void*)12);
    glGenBuffers(1, &gTer.ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gTer.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(w.ti.size() * 4), w.ti.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
    w.tv = {};
    w.ti = {};
    gStat = makeMesh(w.stat);
    gWater = makeMesh(w.water);
}
void Renderer::upload(World& w) {
    for (int k = 0; uploadPart(w, k); k++) {}
}
bool Renderer::uploadPart(World& w, int k) {
    settle();
    switch (k) {
        case 0: takeTown(w); return true;
        case 1: placeThings(w); return true;
        case 2: placePeople(); return true;
        case 3: writeNames(w); return true;
        case 4: layGround(w); return true;
        case 5: {
            float tall[I_COUNT], wide[I_COUNT];
            for (int t = 0; t < I_COUNT; t++) tall[t] = props[t].tall, wide[t] = props[t].wide;
            surround.build(w, tall, wide, q.seen);
            return true;
        }
        default:
            placeLamps(w);
            farCountry(w);
            settle();
            return false;
    }
}
void Renderer::placeThings(const World& w) {
    glGenBuffers(1, &bInst);
    glBindBuffer(GL_ARRAY_BUFFER, bInst);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.inst.size() * sizeof(Inst)), w.inst.data(), GL_STATIC_DRAW);
    std::vector<Inst> trees;
    for (auto& c : w.chunks) {
        const uint32_t from = uint32_t(trees.size());
        for (int t = 0; t < I_SHRUB; t++)
            for (uint32_t i = c.inst[size_t(t)].first, e = i + c.inst[size_t(t)].count; i < e; i++) {
                trees.push_back(w.inst[i]);
                trees.back().a = 0;
                trees.back().b = float(t);
            }
        farTrees.push_back({from, uint32_t(trees.size()) - from});
    }
    glGenBuffers(1, &bFar);
    glBindBuffer(GL_ARRAY_BUFFER, bFar);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(trees.size() * sizeof(Inst)), trees.data(), GL_STATIC_DRAW);
    for (GLuint* b : {&bMove, &bPick, &bTile}) glGenBuffers(1, b);
    traffic.build(w);
    walkers.build(w, people);
    glGenBuffers(1, &bFolk);
}
void Renderer::placePeople() {
    glActiveTexture(GL_TEXTURE0);
    tMoves = tex2D({GLenum(LIGHT ? GL_RGBA16F : GL_RGBA32F), GL_RGBA, GL_FLOAT, false}, PEOPLE_BONES * 3,
                   PEOPLE_BODIES * MOVES, people.moves.data());
    for (size_t f = 0; f < people.figures.size(); f++)
        for (int l = 0; l < 3; l++) {
            GpuMesh& g = folk[f][l];
            const auto& v = people.figures[f].v[l];
            const auto& i = people.figures[f].i[l];
            glGenVertexArrays(1, &g.vao);
            glBindVertexArray(g.vao);
            glGenBuffers(1, &g.vbo);
            glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
            glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(SkinVertex)), v.data(), GL_STATIC_DRAW);
            const GLsizei V = sizeof(SkinVertex);
            for (GLuint a = 0; a < 5; a++) glEnableVertexAttribArray(a);
            glVertexAttribPointer(0, 3, GL_SHORT, GL_TRUE, V, (void*)0);
            glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, V, (void*)8);
            glVertexAttribPointer(2, 2, GL_UNSIGNED_BYTE, GL_FALSE, V, (void*)6);
            glVertexAttribIPointer(3, 4, GL_UNSIGNED_BYTE, V, (void*)12);
            glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, V, (void*)16);
            glGenBuffers(1, &g.ibo);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(i.size() * 2), i.data(), GL_STATIC_DRAW);
            g.count = GLsizei(i.size());
        }
    glBindVertexArray(0);
    people.moves = {};
    for (auto& f : people.figures)
        for (int l = 0; l < 3; l++) f.v[l] = {}, f.i[l] = {};
}
void Renderer::writeNames(World& w) {
    glGenVertexArrays(1, &gWire.vao);
    glBindVertexArray(gWire.vao);
    glGenBuffers(1, &gWire.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gWire.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.wires.size() * 12), w.wires.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, (void*)0);
    gWire.count = GLsizei(w.wires.size());
    w.wires = {};
    // street names lie flat on the road
    struct T {
        vec3 p;
        float u, v;
    };
    std::vector<T> tv;
    for (auto& s : w.streetLabels) {
        float W = text.width(s.text, s.size);
        vec2 n = perpL(s.dir);
        text.glyphs(s.text, 0, [&](const Glyph& g, float pen) {
            if (g.w <= 0) return;
            auto P = [&](float x, float y) {
                vec2 m = s.p + s.dir * (x * s.size - W / 2) + n * (-y * s.size - s.size * .34f);
                return toWorld(m, w.ter.at(m) + .22f);
            };
            T q[4] = {{P(pen + g.x, g.y + g.h), g.u0, g.v1},
                      {P(pen + g.x + g.w, g.y + g.h), g.u1, g.v1},
                      {P(pen + g.x + g.w, g.y), g.u1, g.v0},
                      {P(pen + g.x, g.y), g.u0, g.v0}};
            for (int i : {0, 1, 2, 0, 2, 3}) tv.push_back(q[i]);
        });
    }
    auto letters = [](GpuMesh& g, const std::vector<T>& v) {
        glGenVertexArrays(1, &g.vao);
        glBindVertexArray(g.vao);
        glGenBuffers(1, &g.vbo);
        glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(T)), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(T), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(T), (void*)12);
        g.count = GLsizei(v.size());
        glBindVertexArray(0);
    };
    letters(gText, tv);
    tv.clear();
    for (bool board : {true, false}) {  // names of shops stand upright on their fronts
        for (auto& s : w.signs) {
            if (s.board != board) continue;
            const float one = std::max(.1f, text.width(s.text, 1)), size = std::min(s.height * .78f, s.width / one),
                        W = one * size;
            text.glyphs(s.text, 0, [&](const Glyph& g, float pen) {
                if (g.w <= 0) return;
                auto P = [&](float x, float y) {
                    return s.p + s.along * (x * size - W / 2) + vec3(0, -y * size - size * .34f, 0);
                };
                const T q[4] = {{P(pen + g.x, g.y + g.h), g.u0, g.v1},
                                {P(pen + g.x + g.w, g.y + g.h), g.u1, g.v1},
                                {P(pen + g.x + g.w, g.y), g.u1, g.v0},
                                {P(pen + g.x, g.y), g.u0, g.v0}};
                for (int i : {0, 1, 2, 0, 2, 3}) tv.push_back(q[i]);
            });
        }
        if (board) boards = GLsizei(tv.size());
    }
    letters(gSign, tv);
}
void Renderer::layGround(World& w) {
    glActiveTexture(GL_TEXTURE0);
    const int N = SHEET_N;
    tGround = texLayers(GL_TEXTURE_2D_ARRAY, {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true}, N, N, 2);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    tClass = texLayers(GL_TEXTURE_2D_ARRAY, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false}, N, N, 2);
    tAux = texLayers(GL_TEXTURE_2D_ARRAY, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false}, N, N, 2);
    auto layer = [&](GLuint t, int k, const std::vector<uint8_t>& d) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, t);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, std::min(k, SHEET_WIDE), SHEETS[k].n, SHEETS[k].n, 1, GL_RGBA,
                        GL_UNSIGNED_BYTE, d.data());
    };
    for (int sheet = 0; sheet < SHEET_COUNT; sheet++) {  // the small ones go into a corner of the wide one
        const int N = SHEETS[sheet].n;
        const World::Ground& gr = w.grounds[size_t(sheet)];
        layer(tGround, sheet, gr.rgba);
        layer(tClass, sheet, gr.kind);
        std::vector<uint8_t> aux(size_t(N) * N * 4, 0);
        Raster<uint8_t> prov(N, gr.use.cell, 0, gr.use.mid);
        for (auto& b : w.buildings) {
            Poly p;
            for (auto& r : toPolys(inflate({toPath(b.fp)}, 1.6f, true)))
                prov.fill(r, [&](uint8_t& c, int, int) { c = std::max<uint8_t>(c, b.seen || b.landmark ? 255 : 128); });
        }
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++) {
                const size_t k = size_t(j) * N + size_t(i);
                if (!prov.d[k]) continue;
                aux[k * 4 + 1] = uint8_t(clampv(w.ter.at(prov.centre(i, j)) / 2, 0.f, 255.f));
                aux[k * 4 + 2] = prov.d[k];
            }
        layer(tAux, sheet, aux);
        // where blades can grow, a cell wider than the shader needs it, and the same in larger squares
        std::vector<uint8_t> can(size_t(N) * N, 0), a(size_t(N) * N, 0);
        static const bool GREEN[] = {true,  true, true, true, false, true,  false,
                                     false, true, true, true, true,  false, true};
        for (size_t k = 0; k < can.size(); k++) {
            const uint8_t* g = &gr.kind[k * 4];
            can[k] = g[0] < std::size(GREEN) && GREEN[g[0]] && g[2] < 235 && g[3] < 235;
        }
        for (int j = 1; j + 1 < N; j++)
            for (int i = 1; i + 1 < N; i++) {
                const size_t k = size_t(j) * N + size_t(i);
                a[k] = can[k] | can[k - 1] | can[k + 1] | can[k - size_t(N)] | can[k + size_t(N)];
            }
        auto& levels = turf[sheet];
        levels = {a};
        for (int n = N / 2; levels.size() < 4; n /= 2) {
            std::vector<uint8_t> b(size_t(n) * size_t(n));
            const std::vector<uint8_t>& f = levels.back();
            for (int j = 0; j < n; j++)
                for (int i = 0; i < n; i++) {
                    const size_t k = size_t(j) * 2 * size_t(n) * 2 + size_t(i) * 2;
                    b[size_t(j) * size_t(n) + size_t(i)] =
                        f[k] | f[k + 1] | f[k + size_t(n) * 2] | f[k + size_t(n) * 2 + 1];
                }
            levels.push_back(std::move(b));
        }
    }
    glBindTexture(GL_TEXTURE_2D_ARRAY, tGround);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    tHgt = tex2D({GL_RG8, GL_RG, GL_UNSIGNED_BYTE, false}, Terrain::N, Terrain::N, w.heights.data());
    glDeleteTextures(1, &tMini[0]);
    TexSpec small = RGBA8;
    small.mips = true;
    for (size_t k = 0; k < 2; k++) tMini[k] = tex2D(small, w.minis[k].n, w.minis[k].n, w.minis[k].rgba.data(), true);
}
void Renderer::farCountry(World& w) {
    constexpr int F = World::FAR_N;
    tFar = texLayers(GL_TEXTURE_2D_ARRAY, {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, true, true}, F, F, 2);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, false, true);
    for (int k = 0; k < 2; k++)
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, F, F, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        w.farRGBA[size_t(k)].data());
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    w.farRGBA = {};
    w.grounds.clear();
    for (auto& m : w.minis) m.rgba = {};
    w.heights = {};
}

Renderer::Planes Renderer::planesOf(const mat4& m) {
    Planes o;
    for (int i = 0; i < 6; i++) {
        int r = i / 2;
        float s = i & 1 ? -1.f : 1.f;
        o.p[i] = {m.at(3, 0) + s * m.at(r, 0), m.at(3, 1) + s * m.at(r, 1), m.at(3, 2) + s * m.at(r, 2),
                  m.at(3, 3) + s * m.at(r, 3)};
        o.len[i] = length(vec3(o.p[i].x, o.p[i].y, o.p[i].z));
    }
    return o;
}
bool Renderer::Planes::holds(vec3 c, float r, bool skipNear) const {
    for (int i = 0; i < 6; i++)
        if (!(skipNear && i == 4) && p[i].x * c.x + p[i].y * c.y + p[i].z * c.z + p[i].w < -r * len[i]) return false;
    return true;
}
bool Renderer::Planes::sees(vec3 lo, vec3 hi, bool skipNear) const {
    for (int i = 0; i < 6; i++) {
        if (skipNear && i == 4) continue;
        const vec4& q = p[i];
        if (q.x * (q.x > 0 ? hi.x : lo.x) + q.y * (q.y > 0 ? hi.y : lo.y) + q.z * (q.z > 0 ? hi.z : lo.z) + q.w < 0)
            return false;
    }
    return true;
}
static vec3 cLo(const Chunk& c) { return {c.from.x, c.zlo, -c.to.y}; }
static vec3 cHi(const Chunk& c) { return {c.to.x, c.zhi, -c.from.y}; }
static float distBox(vec3 e, const Chunk& c) {
    vec3 a = cLo(c), b = cHi(c),
         d(std::max(0.f, std::max(a.x - e.x, e.x - b.x)), std::max(0.f, std::max(a.y - e.y, e.y - b.y)),
           std::max(0.f, std::max(a.z - e.z, e.z - b.z)));
    return length(d);
}
static float farBox(vec3 e, const Chunk& c) {
    vec3 a = cLo(c), b = cHi(c),
         d(std::max(std::fabs(a.x - e.x), std::fabs(b.x - e.x)), std::max(std::fabs(a.y - e.y), std::fabs(b.y - e.y)),
           std::max(std::fabs(a.z - e.z), std::fabs(b.z - e.z)));
    return length(d);
}

struct Runs {
    std::vector<Range> r;
    void add(Range x) {
        if (!x.count) return;
        if (!r.empty() && r.back().first + r.back().count == x.first) r.back().count += x.count;
        else r.push_back(x);
    }
    size_t draw() const {
        size_t n = 0;
        for (auto& x : r) {
            glDrawElements(GL_TRIANGLES, GLsizei(x.count), GL_UNSIGNED_INT, (void*)(size_t(x.first) * 4));
            n += x.count / 3;
        }
        return n;
    }
};

void Renderer::common(const Program& p, const mat4& vp, vec3 eye, const Env& e, float time, float number) const {
    p.use();
    samplers(p);
    p.set("uVP", vp);
    p.set("uEye", eye);
    p.set("uEyeV", eye);
    p.set("uSun", light.dir);
    p.set("uSunCol", light.colour);
    glUniform3fv(p.loc("uSH"), 9, &sky.air.sh[0].x);
    // sunlit and shaded walls around, seen where the sky is hidden
    p.set("uWallE", vec3(.42f, .39f, .34f) *
                        (light.colour * (.2f * std::sqrt(std::max(0.f, 1 - light.dir.y * light.dir.y)) + .05f) +
                         sky.air.skyE * .45f));
    p.set("uTime", time);
    p.set("uTimeV", time);
    p.set("uWas", was);
    p.set("uTimeWas", timeWas);
    p.set("uNight", night);
    p.set("uFrame", number);
    p.set("uMode", e.source ? 1 : 0);
    p.set("uProbeOn", q.probe && cubeDone >= 6 ? 1.f : 0.f);
    p.set("uProbeC", cubeEye);
    glUniformMatrix4fv(p.loc("uShM"), 5, GL_FALSE, shM[0].m);
    p.set("uMove", moving);
    p.set("uBeams", int(beamAt.size()));
    if (!beamAt.empty()) {
        glUniform4fv(p.loc("uBeamP"), GLsizei(beamAt.size()), &beamAt[0].x);
        glUniform4fv(p.loc("uBeamD"), GLsizei(beamTo.size()), &beamTo[0].x);
    }
    p.set("uShTexel", vec4{shTexel[0], shTexel[1], shTexel[2], shTexel[3]});
    if (post.plain) p.set("uHaze", vec4{q.post.haze, q.post.hazeBase, q.post.hazeThick, q.post.hazeGlow});
    glUniform3fv(p.loc("uTexAvg"), TEX_LAYERS, &texAvg[0].x);
}
static_assert(sizeof(Mover) == 48 && sizeof(Shown) == 48 && sizeof(Inst) == 32);
static void instPointers(GLuint buf, uint32_t first, size_t each = sizeof(Inst)) {
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    for (GLuint a = 5; a <= (each > sizeof(Inst) ? 7 : 6); a++) {
        glEnableVertexAttribArray(a);
        glVertexAttribPointer(a, 4, GL_FLOAT, GL_FALSE, GLsizei(each), (void*)(size_t(first) * each + (a - 5) * 16));
        glVertexAttribDivisor(a, 1);
    }
    if (each == sizeof(Inst)) {
        glDisableVertexAttribArray(7);
        glVertexAttrib4f(7, 0, 0, 0, 1e9f);  // it does not move
    }
}

static void turn(const Program& p, CarType t) {  // the axles, for the wheels
    const CarFacts& f = carFacts(t);
    p.set("uAxle", vec3(f.front, f.rear, f.radius));
}
void Renderer::pick(const World& w, const std::vector<int>& vis, const Planes& pl, vec3 eye, For use, float far) {
    static std::vector<Inst> by[I_COUNT][4], pictures;
    for (auto& t : by)
        for (auto& l : t) l.clear();
    pictures.clear();
    static Runs far_;
    far_.r.clear();
    const bool dark = use == For::Shadow, mirror = use == For::Mirror;
    struct Kind {
        float reach, up, cut[4];  // size, height of the middle, where each level ends
        bool tree, car;
    };
    Kind kind[I_COUNT];
    for (int t = 0; t < I_COUNT; t++) {
        Kind& k = kind[t];
        k.tree = t < I_TREES;
        k.car = isCar(IT(t));
        k.reach = std::hypot(props[t].tall / 2, props[t].wide) * 1.08f + .3f;
        k.up = props[t].tall / 2;
        const float end = std::min(propRange(IT(t)), dark ? 420.f : 1e9f);
        k.cut[3] = 0;
        if (t == I_SHRUB) k.cut[0] = q.treeClose, k.cut[1] = q.treeNear, k.cut[2] = end;
        else if (k.tree) k.cut[0] = std::min(far, q.treeClose), k.cut[1] = std::min(far, q.treeNear), k.cut[2] = far;
        else if (k.car) k.cut[0] = dark ? 0 : q.carClose, k.cut[1] = q.carNear, k.cut[2] = q.carMid, k.cut[3] = end;
        else k.cut[0] = k.cut[1] = k.cut[2] = end;
        if ((mirror || (dark && (t == I_BENCH || t == I_TOMB || far <= 0))) && t >= I_SHRUB) k.cut[2] = k.cut[3] = 0;
    }
    for (int c : vis) {
        const Chunk& ch = w.chunks[size_t(c)];
        const float nearest = distBox(eye, ch);
        const bool away = nearest * .92f > far;  // nothing but pictures of its trees
        if (away) far_.add(farTrees[size_t(c)]);
        for (int t = away ? I_SHRUB : 0; t < I_COUNT; t++) {
            const Range& r = ch.inst[size_t(t)];
            const Kind& k = kind[t];
            if (!r.count || (t >= I_SHRUB && nearest * .92f > std::max(k.cut[2], k.cut[3]))) continue;
            for (uint32_t i = r.first; i < r.first + r.count; i++) {
                const Inst& o = w.inst[i];
                const float s = k.car ? 1.f : o.s, h = o.p.x * .37f + o.p.z * .71f;
                // neighbours do not change their level at the same step
                const float d = length(o.p - eye) * (.92f + .16f * (h - std::floor(h)));
                int l = d < k.cut[0] ? 0 : d < k.cut[1] ? 1 : d < k.cut[2] ? 2 : 3;
                if (l == 3 && t >= I_SHRUB && d > k.cut[3]) continue;
                if (!k.tree && !k.car) l = 0;
                if (!pl.holds(o.p + vec3(0, k.up * s, 0), k.reach * s, dark)) continue;
                std::vector<Inst>& to_ = l == 3 && t < I_SHRUB ? pictures : by[t][l];
                to_.push_back(o);
                if (k.tree) to_.back().a = 0, to_.back().b = float(t);
                // where the next model of a tree takes over both are drawn for a few metres, each a part of the dots
                if (!k.tree || use != For::Picture || l > 2) continue;
                const float to = k.cut[l], part = (d / to - .88f) / .12f;
                if (part < .02f) continue;
                by[t][l].back().a = std::min(part, .98f);
                if (l == 2 && t >= I_SHRUB) continue;
                std::vector<Inst>& on = l == 2 ? pictures : by[t][l + 1];
                on.push_back(o);
                on.back().a = -std::min(part, .98f);
                on.back().b = float(t);
            }
        }
    }
    static std::vector<Inst> all;
    all.clear();
    if (!dark) {  // the near ones first: they hide others, which then cost nothing
        auto sort = [&](std::vector<Inst>& v) {
            std::sort(v.begin(), v.end(),
                      [&](const Inst& a, const Inst& b) { return length(a.p - eye) < length(b.p - eye); });
        };
        for (int t = 0; t < I_TREES; t++)
            for (auto& v : by[t]) sort(v);
        sort(pictures);
    }
    auto put = [&](const std::vector<Inst>& v) {
        const Range r{uint32_t(all.size()), uint32_t(v.size())};
        all.insert(all.end(), v.begin(), v.end());
        return r;
    };
    for (int t = 0; t < I_COUNT; t++) {
        for (int l = 0; l < 4; l++) picked.lod[t][l] = put(by[t][l]);
    }
    picked.near = put(pictures);
    picked.far = far_.r;
    if (all.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, bPick);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(all.size() * sizeof(Inst)), all.data(), GL_STREAM_DRAW);
}
void Renderer::instances(const Program& p, bool shadow) {
    p.set("uLod", vec2(0, 1e9f));
    for (int t = 0; t < I_COUNT; t++)
        for (int l = 0; l < 4; l++) {
            const GpuMesh& g = props[t].lod[l];
            const Range& x = picked.lod[t][l];
            if (!g.vao || !x.count) continue;
            const bool tree = t < I_TREES, car = isCar(IT(t));
            if (car) turn(p, CarType(t - I_CARS));
            p.set("uKind", car ? 1 : t == I_VINE || t == I_HEDGE ? 2 : tree ? 3 : 0);
            p.set("uSway", tree && l < 2 && !shadow ? 1.f : 0.f);
            glBindVertexArray(g.vao);
            instPointers(bPick, x.first);
            glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, GLsizei(x.count));
            drawn++;
            trisDrawn += size_t(g.count) / 3 * x.count;
        }
}
void Renderer::impostors(const Program& p) {
    p.set("uLod", vec2(0, 1e9f));
    vec2 box[I_SHRUB];
    for (int t = 0; t < I_SHRUB; t++) box[t] = props[t].box;
    glUniform2fv(p.loc("uBox"), I_SHRUB, &box[0].x);
    glBindVertexArray(vEmpty);
    auto draw = [&](GLuint from, const Range& x) {
        if (!x.count) return;
        instPointers(from, x.first);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(x.count));
        drawn++;
        trisDrawn += 2 * x.count;
    };
    draw(bPick, picked.near);
    for (const Range& x : picked.far) draw(bFar, x);
}
// Grass round the camera, in squares of eight by eight plants: only those that lie in the picture and on a lawn.
void Renderer::lawn(const World& w, const Camera& c, const Planes& pl, const View& v, float height) {
    // many fine blades around the feet, fewer and wider ones farther out
    struct Field {
        int blades;
        vec4 field;
    };
    static const Field usual[] = {{12, {.145f, 0, 10.4f, .003f}}, {6, {.45f, 9.f, 50.f, .0075f}}},
                       best[] = {{14, {.115f, 0, 11.2f, .0026f}},
                                 {7, {.38f, 10.f, 53.f, .0065f}},
                                 {4, {.95f, 50.f, 122.f, .02f}}};
    const vec3 look = c.dir();
    const vec2 ahead = normalize(vec2(look.x, -look.z) + vec2(1e-5f, 0)), here = toMap(c.eye);
    pGrass.set("uLook", vec4{ahead.x, ahead.y, look.y < -.8f ? 1e3f : 1.f + height * 1.2f, v.pixel});
    glBindVertexArray(vEmpty);
    std::vector<vec2> tiles;
    for (int k = 0; k < (q.level > 1 ? 3 : 2); k++) {
        const Field& g = q.level > 1 ? best[k] : usual[k];
        const float T = g.field.x * 8, half = T / 2 * 1.42f;
        const int R = int(std::ceil(g.field.z / T)), i0 = int(std::floor(here.x / T)), j0 = int(std::floor(here.y / T));
        auto grows = [&](vec2 a, vec2 b) {
            const int sheet = sheetAt(a) == sheetAt(b) ? sheetAt(a) : SHEET_WIDE;
            const float half = SHEETS[sheet].half();
            size_t level = 0;
            while (level < 3 && SHEETS[sheet].cell * float(1 << level) < T * .7f) level++;
            const float cell = SHEETS[sheet].cell * float(1 << level);
            a = a - SHEETS[sheet].mid, b = b - SHEETS[sheet].mid;
            const int N = SHEETS[sheet].n >> level, x0 = std::max(0, int((a.x + half) / cell)),
                      x1 = std::min(N - 1, int((b.x + half) / cell)), y0 = std::max(0, int((a.y + half) / cell)),
                      y1 = std::min(N - 1, int((b.y + half) / cell));
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++)
                    if (turf[sheet][level][size_t(y) * size_t(N) + size_t(x)]) return true;
            return false;
        };
        tiles.clear();
        for (int j = -R; j <= R; j++)
            for (int i = -R; i <= R; i++) {
                const vec2 a(float(i0 + i) * T, float(j0 + j) * T), mid = a + vec2(T / 2, T / 2);
                const float d = length(mid - here);
                if (d - half > g.field.z || d + half < g.field.y ||
                    !grows(a - vec2(.3f, .3f), a + vec2(T + .3f, T + .3f)))
                    continue;
                if (!pl.holds(toWorld(mid, w.ter.at(mid) + .6f), half + 1.4f)) continue;
                tiles.push_back({float((i0 + i) * 8), float((j0 + j) * 8)});
            }
        if (tiles.empty()) continue;
        glBindBuffer(GL_ARRAY_BUFFER, bTile);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(tiles.size() * sizeof(vec2)), tiles.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 2, GL_FLOAT, GL_FALSE, sizeof(vec2), nullptr);
        glVertexAttribDivisor(5, 1);
        pGrass.set("uBlades", g.blades);
        pGrass.set("uField", g.field);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 64 * g.blades * 15, GLsizei(tiles.size()));
        drawn++;
        trisDrawn += tiles.size() * size_t(64 * g.blades * 5);
    }
}

static GpuMesh withGlass(Mesh& m) {
    const uint32_t clear = m.glassLast();
    GpuMesh g = makeMesh(m);
    g.count -= GLsizei(clear);
    g.glass = GLsizei(clear);
    return g;
}

std::vector<std::pair<float, int>> Renderer::around(const World& w, vec3 eye, float reach) const {
    std::vector<std::pair<float, int>> out;
    for (size_t c = 0; c < w.chunks.size(); c++) {
        const Chunk& k = w.chunks[c];
        if (!k.used || (k.buildings.empty() && k.lots.empty() && k.fences.empty())) continue;
        if (const float d = distBox(eye, k); d < reach) out.push_back({d, int(c)});
    }
    std::sort(out.begin(), out.end());
    return out;
}
void Renderer::keep(int chunk, Mesh& m) {
    GpuMesh& g = made[chunk];
    if (g.vao) return;
    g = withGlass(m);
    g.used = frame;
    g.bytes = m.v.size() * sizeof(Vertex) + m.i.size() * 4;
    madeBytes += g.bytes;
}
size_t Renderer::prepare(const World& w, vec3 eye) {
    ordered.resize(w.chunks.size(), 0);
    const auto want = around(w, eye, q.detail + (q.level < 1 ? 0.f : 90.f));
    std::vector<Mesh> m(want.size());
    parallel(int(want.size()), [&](int k) {
        for (size_t part = 0; w.detailPart(want[size_t(k)].second, part, m[size_t(k)]); part++) {}
    });
    for (size_t k = 0; k < want.size(); k++) {
        ordered[size_t(want[k].second)] = 1;
        keep(want[k].second, m[k]);
        m[k] = {};
    }
    return madeBytes;
}
Chore Renderer::next(const World& w, vec3 eye) {
    // as far ahead as somebody gets while a few of them are made
    for (auto& [d, c] : around(w, eye, q.detail + (q.level < 1 ? 60.f : 260.f))) {
        if (std::exchange(ordered[size_t(c)], 1)) continue;
        return [this, &w, c = c, part = size_t(0), m = std::make_shared<Mesh>()]() mutable {
            if (w.detailPart(c, part++, *m)) return true;
            tray.put({c, std::move(*m)});
            return false;
        };
    }
    return nullptr;
}

void Renderer::updateDetail(const World& w, vec3 eye, float ground, bool all) {
    const float R = eye.y - ground > q.detail ? 0 : q.detail;
    if (all) prepare(w, eye);
    std::pair<int, Mesh> t;
    for (size_t sent = madeBytes; madeBytes - sent < (6u << 20) && tray.take(t);) keep(t.first, t.second);
    auto changed = [&](float away) {  // the shadows of that place are due again, in the squares that reach so far
        for (int k = 0; k < 3; k++)
            if (away < squares[k].radius * 2 + 80) squares[k].stamp = 0;
    };
    for (auto& [d, c] : around(w, eye, R)) {
        const auto g = made.find(c);
        if (g == made.end()) continue;
        g->second.used = frame;
        if (detail.insert({c, g->second}).second) changed(d);
        else detail[c].used = frame;
    }
    for (auto i = detail.begin(); i != detail.end();) {
        if (i->second.used + 90 < frame) {
            changed(distBox(eye, w.chunks[size_t(i->first)]));
            i = detail.erase(i);
        } else ++i;
    }
    // what has not been looked at for the longest time makes room
    const size_t room = LIGHT ? 32u << 20 : q.level > 1 ? 640u << 20 : q.level ? 384u << 20 : 96u << 20;
    while (madeBytes > room) {
        auto old = made.end();
        for (auto i = made.begin(); i != made.end(); ++i)
            if (!detail.count(i->first) && (old == made.end() || i->second.used < old->second.used)) old = i;
        if (old == made.end()) break;
        madeBytes -= old->second.bytes;
        ordered[size_t(old->first)] = 0;
        freeMesh(old->second);
        made.erase(old);
    }
}

void Renderer::shadows(const World& w, const Camera& c, float ground, bool all) {
    const vec3 L = light.dir, up = std::fabs(L.y) > .98f ? vec3(0, 0, -1) : vec3(0, 1, 0);
    if (light.colour.y < .0004f) return;
    const float h = std::max(2.f, c.eye.y - ground);
    float r = 27;
    while (r < h * 1.5f) r *= 1.6f;
    const mat4 V = lookDir({0, 0, 0}, -L, up);
    GLint old, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGetIntegerv(GL_VIEWPORT, vp);
    int budget = all ? 4 : 2;
    bool begun = false;
    for (int k = 0; k < 4; k++, r *= k == 3 ? 6.f : 3.9f) {
        const bool whole = r > 1100 || k == 3;
        const float rad = whole ? MODEL_RADIUS + 40 : r;
        vec3 mid = whole ? vec3(0, w.ter.lo + 60, 0) : vec3(c.eye.x, ground + std::min(h, 12.f) * .5f, c.eye.z);
        const float step = rad * .12f;
        vec4 m = V.mul(mid);
        if (!whole) {
            m.x = std::round(m.x / step) * step;
            m.y = std::round(m.y / step) * step;
            m.z = std::round(m.z / step) * step;
        }
        const vec3 at(m.x, m.y, m.z);
        Square& s = squares[k];
        // the widest one shows everything that throws a shadow, so it takes its time while the clock runs
        const bool fresh = s.radius == rad && length(s.centre - at) < .01f && s.stamp &&
                           dot(s.sun, L) > (k == 3 ? .999998f : .9999999f);
        if (fresh || (budget <= 0 && s.radius > 0)) continue;
        budget--;
        s.radius = rad;
        s.centre = at;
        s.stamp = 1;
        s.sun = L;
        if (!begun) {
            begun = true;
            glBindFramebuffer(GL_FRAMEBUFFER, fShadow);
            glViewport(0, 0, q.shadow, q.shadow);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(1.4f, 2);
            const GLenum none = GL_NONE;
            glDrawBuffers(1, &none);
            glReadBuffer(GL_NONE);
            bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, 0);
            bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, 0);
        }
        const float ext = rad + 420;
        shM[k] = ortho(m.x - rad, m.x + rad, m.y - rad, m.y + rad, -m.z - ext, -m.z + rad + 60) * V;
        shTexel[k] = 2 * rad / q.shadow;
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tShadow, 0, k);
        glClear(GL_DEPTH_BUFFER_BIT);
        Planes pl = planesOf(shM[k]);
        std::vector<int> vis;
        for (size_t i = 0; i < w.chunks.size(); i++)
            if (w.chunks[i].used && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i]), true)) vis.push_back(int(i));
        const bool close = !whole && rad < 160;
        pick(w, vis, pl, c.eye, For::Shadow, close ? q.treeMid : 0);
        pSha.use();
        samplers(pSha);
        pSha.set("uVP", shM[k]);
        Runs st;
        for (int i : vis) {
            const Chunk& b = w.chunks[size_t(i)];
            st.add(b.always);
            if (whole || !detail.count(i)) st.add(b.far);
        }
        glBindVertexArray(gStat.vao);
        trisDrawn += st.draw();
        if (!whole)
            for (int i : vis) {
                auto d = detail.find(i);
                if (d != detail.end()) {
                    glBindVertexArray(d->second.vao);
                    glDrawElements(GL_TRIANGLES, d->second.count, GL_UNSIGNED_INT, nullptr);
                }
            }
        if (close) {
            pShaI.use();
            samplers(pShaI);
            pShaI.set("uVP", shM[k]);
            pShaI.set("uEyeV", c.eye);
            instances(pShaI, true);
        }
        pShaImp.use();
        samplers(pShaImp);
        pShaImp.set("uVP", shM[k]);
        pShaImp.set("uEyeV", c.eye);
        pShaImp.set("uCamF", -L);
        pShaImp.set("uOrtho", 1);
        impostors(pShaImp);
    }
    if (!begun) return;
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, tShadow);
    bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, tShadow);
}

void Renderer::pass(const World& w, const Camera& c, const Env& e, float time, float dt) {
    const vec2 me = toMap(c.eye);
    const float height = std::max(.5f, c.eye.y - w.ter.at(me));
    traffic.step(w, c.eye, height, e.hours, dt, false, walkers.crossing);
    walkers.step(w, {c.eye, height, e.hours, time, dt, e.month, q.crowd, e.onFoot ? &me : nullptr, false},
                 traffic.bodies);
}

// Moves cars and people and draws what they shade.
void Renderer::drivers(const World& w, const Camera& c, const Env& e, float ground, float height, float time, float dt,
                       bool still) {
    moving = 0;
    beamAt.clear();
    beamTo.clear();
    for (auto& t : moved)
        for (auto& r : t) r = {};
    for (auto& r : shade) r = {};
    for (auto& a : shown)
        for (auto& f : a)
            for (auto& r : f) r = {};
    if (!e.traffic) return;
    traffic.step(w, c.eye, height, e.hours, dt, still, walkers.crossing);
    const vec2 me = toMap(c.eye);
    walkers.step(w, {c.eye, height, e.hours, time, dt, e.month, q.crowd, e.onFoot ? &me : nullptr, still},
                 traffic.bodies);
    const float rad = 38;
    const vec3 d = c.dir(), at(c.eye.x + d.x * 27, ground, c.eye.z + d.z * 27);
    const Planes pl = planesOf(viewProj);
    std::vector<Mover> v;
    bool near = false;
    for (int t = 0; t < CAR_TYPES; t++) {
        const float reach = std::hypot(props[I_CARS + t].wide, 1.8f) + .4f;
        for (int l = 0; l < 5; l++) {  // each level of the picture, then whatever throws a shadow there
            Range& r = l < 4 ? moved[t][l] : shade[t];
            r.first = uint32_t(v.size());
            for (auto& i : traffic.cars[t]) {
                const float away = length(i.p - c.eye);
                const int level = away < q.carClose ? 0 : away < q.carNear ? 1 : away < q.carMid ? 2 : 3;
                if (l < 4 ? level != l || !pl.holds(i.p + vec3(0, .8f, 0), reach + 1)
                          : std::fabs(i.p.x - at.x) > rad * 1.6f || std::fabs(i.p.z - at.z) > rad * 1.6f)
                    continue;
                v.push_back(i);
            }
            r.count = uint32_t(v.size()) - r.first;
            near |= l == 4 && r.count > 0;
        }
    }
    if (!v.empty()) {
        glBindBuffer(GL_ARRAY_BUFFER, bMove);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(Mover)), v.data(), GL_STREAM_DRAW);
    }
    if (night > .02f && q.level > 0) {  // the nearest cars light up the road ahead
        std::vector<std::pair<float, const Mover*>> lit;
        for (auto& t : traffic.cars)
            for (auto& i : t)
                if (const float away = length(i.p + vec3(std::cos(i.yaw), 0, -std::sin(i.yaw)) * 12.f - c.eye);
                    away < 140)
                    lit.push_back({away, &i});
        std::sort(lit.begin(), lit.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (size_t k = 0; k < std::min<size_t>(lit.size(), 6); k++) {
            const Mover& i = *lit[k].second;
            const vec3 d(std::cos(i.yaw), 0, -std::sin(i.yaw)), at_ = i.p + d * 2.1f + vec3(0, .66f, 0);
            beamAt.push_back({at_.x, at_.y, at_.z, 130.f});
            beamTo.push_back({d.x, -(i.a * d.x + i.b * d.z) - .012f, d.z, 0});
        }
    }
    // somebody sits at the wheel
    for (auto& b : traffic.bodies) {
        const Mover& i = traffic.cars[b.type][size_t(b.number)];
        if (length(i.p - c.eye) > q.carClose * 1.15f) continue;
        static const int WHO[] = {0, 3, 4, 7, 9, 10, 13, 3, 4, 7, 10, 6};
        const vec3 s = carFacts(b.type).seat;
        const float cs = std::cos(i.yaw), sn = std::sin(i.yaw), x = cs * s.x + sn * s.z, z = cs * s.z - sn * s.x;
        Shown o;
        o.p = i.p + vec3(x, s.y - (i.a * x + i.b * z), z);
        o.yaw = i.yaw + PI / 2;
        o.a = o.b = float(MOVE_DRIVE);
        o.seed = b.who;
        if (i.was.yaw < 1e8f) o.was = {o.p + i.was.p - i.p, i.was.yaw + PI / 2};
        walkers.shown[size_t(WHO[size_t(b.who * 11.99f)])].push_back(o);
    }
    const bool dark = q.soft && light.colour.y >= .0004f && height <= 45;
    crowd(c, at, dark ? rad * 1.5f : 0);
    if (!dark) return;
    for (auto& f : shown[1])
        for (auto& r : f) near |= r.count > 0;
    if (!near) return;
    const vec3 L = light.dir, up = std::fabs(L.y) > .98f ? vec3(0, 0, -1) : vec3(0, 1, 0);
    const mat4 V = lookDir({0, 0, 0}, -L, up);
    const vec4 m = V.mul(at);
    shM[4] = ortho(m.x - rad, m.x + rad, m.y - rad, m.y + rad, -m.z - 90, -m.z + 90) * V;
    GLint old, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGetIntegerv(GL_VIEWPORT, vp);
    glBindFramebuffer(GL_FRAMEBUFFER, fShadow);
    glViewport(0, 0, q.shadow, q.shadow);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, 0);
    bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, 0);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tShadow, 0, 4);
    glClear(GL_DEPTH_BUFFER_BIT);
    pShaI.use();
    samplers(pShaI);
    pShaI.set("uVP", shM[4]);
    pShaI.set("uEyeV", c.eye);
    movers(pShaI, true);
    pFolkDark.use();
    samplers(pFolkDark);
    pFolkDark.set("uVP", shM[4]);
    person(pFolkDark, true);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    bindTex(T_SHADOW, GL_TEXTURE_2D_ARRAY, tShadow);
    bindTex(T_SHADOWZ, GL_TEXTURE_2D_ARRAY, tShadow);
    moving = 1;
}
// Sorts the people by how closely they are looked at, and leaves out those nobody sees.
void Renderer::crowd(const Camera& c, vec3 shadowAt, float shadowReach) {
    const Planes pl = planesOf(viewProj);
    std::vector<Shown> all;
    for (int s = 0; s < 2; s++)
        for (size_t f = 0; f < size_t(FIGURES); f++) {
            std::vector<Shown> by[3];
            for (auto& o : walkers.shown[f]) {
                const float d = length(o.p + vec3(0, 1, 0) - c.eye);
                if (s ? std::max(std::fabs(o.p.x - shadowAt.x), std::fabs(o.p.z - shadowAt.z)) > shadowReach
                      : !pl.sees(o.p - vec3(.9f, .3f, .9f), o.p + vec3(.9f, 2.1f, .9f)))
                    continue;
                by[s ? (d < 22 ? 1 : 2) : d < q.folkClose ? 0 : d < q.folkNear ? 1 : 2].push_back(o);
            }
            for (int l = 0; l < 3; l++) {
                shown[s][f][l] = {uint32_t(all.size()), uint32_t(by[l].size())};
                all.insert(all.end(), by[l].begin(), by[l].end());
            }
        }
    if (all.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, bFolk);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(all.size() * sizeof(Shown)), all.data(), GL_STREAM_DRAW);
}
void Renderer::person(const Program& p, bool shadow) {
    static const float GREY[PEOPLE_BODIES] = {0, .25f, 1, 0, .1f, 1, 0, 0};
    for (size_t f = 0; f < people.figures.size(); f++) {
        const int b = people.figures[f].body;
        for (int l = 0; l < 3; l++) {
            const Range& r = shown[shadow][f][l];
            if (!r.count) continue;
            p.set("uBody", b);
            if (!shadow) {
                p.set("uFigure", int(f));
                p.set("uWho", vec2(people.height[b], GREY[b]));
            }
            const GpuMesh& g = folk[f][l];
            glBindVertexArray(g.vao);
            instPointers(bFolk, r.first, sizeof(Shown));
            glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_SHORT, nullptr, GLsizei(r.count));
            drawn++;
            trisDrawn += size_t(g.count) / 3 * r.count;
        }
    }
}
vec2 Renderer::around(vec2 p, float r) const {
    for (auto& c : traffic.bodies) {
        const vec2 q = p - c.p;
        const float a = dot(q, c.d), s = cross(c.d, q), x = std::fabs(a) - c.half, y = std::fabs(s) - c.wide;
        if (x > r || y > r) continue;
        const vec2 along = c.d * (a < 0 ? -1.f : 1.f), beside = perpL(c.d) * (s < 0 ? -1.f : 1.f);
        if (x > 0 && y > 0) {
            const float l = std::hypot(x, y);
            if (l < r) p += (along * x + beside * y) * ((r - l) / std::max(l, 1e-3f));
        } else if (x > y) p += along * (r - x);
        else p += beside * (r - y);
    }
    for (size_t i = 0; i < walkers.here.size(); i++) {
        const vec2 q = p - walkers.here[i].p;
        const float l = length(q), need = r + walkers.here[i].r;
        if (i != walkers.self && l < need) p += (l > 1e-3f ? q / l : vec2(1, 0)) * (need - l);
    }
    return p;
}
void Renderer::movers(const Program& p, bool shadow) {
    p.set("uKind", 1);
    p.set("uSway", 0.f);
    p.set("uLod", vec2(0, 1e9f));
    for (int t = 0; t < CAR_TYPES; t++) {
        turn(p, CarType(t));
        for (int l = shadow ? 1 : 0; l < (shadow ? 2 : 4); l++) {
            const GpuMesh& g = props[I_CARS + t].lod[l];
            const Range& r = shadow ? shade[t] : moved[t][l];
            if (!g.vao || !r.count) continue;
            glBindVertexArray(g.vao);
            instPointers(bMove, r.first, sizeof(Mover));
            glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, GLsizei(r.count));
            drawn++;
            trisDrawn += size_t(g.count) / 3 * r.count;
        }
    }
}
// The windows of the cars close by: what lies behind them has been drawn, they darken it and mirror the street.
void Renderer::panes(const World& w, const Camera& c, const Env& e, const View& v, float time) {
    glBlendFuncSeparate(GL_ONE, GL_SRC_ALPHA, GL_ZERO, GL_ONE);
    common(pRail, v.moved, c.eye, e, time, 0);  // balustrades of glass, on balconies and before terraces
    const Planes pl = planesOf(v.moved);
    Runs far;
    for (size_t i = 0; i < w.chunks.size(); i++) {
        const Chunk& k = w.chunks[i];
        if (!k.used || !pl.sees(cLo(k), cHi(k))) continue;
        far.add(k.glass);
        const auto d = detail.find(int(i));
        if (d == detail.end() || !d->second.glass) continue;
        glBindVertexArray(d->second.vao);
        glDrawElements(GL_TRIANGLES, d->second.glass, GL_UNSIGNED_INT, (void*)(size_t(d->second.count) * 4));
        drawn++;
    }
    glBindVertexArray(gStat.vao);
    trisDrawn += far.draw();
    if (q.carClose <= 0) return;
    common(pPane, v.moved, c.eye, e, time, 0);
    pPane.set("uKind", 1);
    pPane.set("uSway", 0.f);
    pPane.set("uLod", vec2(0, 1e9f));
    for (int t = 0; t < CAR_TYPES; t++) {
        const GpuMesh& g = props[I_CARS + t].glass;
        const Range &parked = picked.lod[I_CARS + t][0], &driven = moved[t][0];
        if (!g.vao || (!parked.count && !driven.count)) continue;
        glBindVertexArray(g.vao);
        auto draw = [&](GLuint from, const Range& x) {
            instPointers(from, x.first, from == bMove ? sizeof(Mover) : sizeof(Inst));
            glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, GLsizei(x.count));
            drawn++;
        };
        if (parked.count) draw(bPick, parked);
        if (driven.count) draw(bMove, driven);
    }
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
}

void Renderer::mirror(const World& w, const Camera& c, const Env& e, float time, bool all) {
    const bool moved = length(c.eye - cubeEye) > .4f || dot(light.dir, cubeSun) < .99999f;
    if (!moved && cubeDone >= 12) return;
    if (moved && cubeDone >= 6) cubeDone = 6;  // the old picture stays in use while the new one is made
    if (all) cubeDone = 0;
    static const vec3 F[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}},
                      U[6] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
    GLint old, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGetIntegerv(GL_VIEWPORT, vp);
    for (int n = all ? 6 : 1; n > 0; n--) {
        const int k = cubeSide;
        cubeSide = (cubeSide + 1) % 6;
        if (k == 0 || all) {
            cubeEye = c.eye;
            cubeSun = light.dir;
        }
        const mat4 VP = perspective(PI / 2, 1, .4f, 6000) * lookDir(c.eye, F[k], U[k]);
        glBindFramebuffer(GL_FRAMEBUFFER, fCube);
        bindTex(T_CUBE, GL_TEXTURE_CUBE_MAP, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + k), tCube,
                               0);
        glViewport(0, 0, CUBE, CUBE);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const Planes pl = planesOf(VP);
        std::vector<int> vis;
        for (size_t i = 0; i < w.chunks.size(); i++)
            if (w.chunks[i].used && distBox(c.eye, w.chunks[i]) < 700 && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i])))
                vis.push_back(int(i));
        Runs st, te, su;
        for (int i : vis) {
            const Chunk& q0 = w.chunks[size_t(i)];
            st.add(q0.always);
            st.add(q0.far);
            te.add(q0.terrain);
            su.add(q0.surf);
        }
        te.add(w.horizon);
        common(pObjP, VP, c.eye, e, time, 0);
        glBindVertexArray(gStat.vao);
        trisDrawn += st.draw();
        glBindVertexArray(gSurf.vao);
        trisDrawn += su.draw();
        common(pImpP, VP, c.eye, e, time, 0);
        pImpP.set("uOrtho", 0);
        pick(w, vis, pl, c.eye, For::Mirror, 6);
        impostors(pImpP);
        common(pTerP, VP, c.eye, e, time, 0);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2, 4);
        glBindVertexArray(gTer.vao);
        trisDrawn += te.draw();
        glDisable(GL_POLYGON_OFFSET_FILL);
        sky.draw(inverse(VP));
        cubeDone++;
        bindTextures();
    }
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    bindTex(T_CUBE, GL_TEXTURE_CUBE_MAP, tCube);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
}

void Renderer::solid(const World& w, const Camera& c, const Env& e, const View& v, float time, float height,
                     float number) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    const float none[4] = {0, 0, 0, 1}, one = 1;
    for (int k = 0; k < 3; k++) glClearBufferfv(GL_COLOR, k, none);
    glClearBufferfv(GL_DEPTH, 0, &one);
    Planes pl = planesOf(viewProj);
    std::vector<int> vis;
    for (size_t i = 0; i < w.chunks.size(); i++)
        if (w.chunks[i].used && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i]))) vis.push_back(int(i));
    std::vector<int> nearFirst = vis;
    std::sort(nearFirst.begin(), nearFirst.end(),
              [&](int a, int b) { return distBox(c.eye, w.chunks[size_t(a)]) < distBox(c.eye, w.chunks[size_t(b)]); });
    // buildings first: they hide most of the ground behind them
    common(pObj, v.moved, c.eye, e, time, number);
    Runs st;
    for (int i : vis) {
        const Chunk& k = w.chunks[size_t(i)];
        st.add(k.always);
        if (!detail.count(i)) st.add(k.far);
    }
    for (int i : nearFirst) {
        auto d = detail.find(i);
        if (d != detail.end()) {
            glBindVertexArray(d->second.vao);
            glDrawElements(GL_TRIANGLES, d->second.count, GL_UNSIGNED_INT, nullptr);
            drawn++;
            trisDrawn += size_t(d->second.count) / 3;
        }
    }
    glBindVertexArray(gStat.vao);
    trisDrawn += st.draw();
    if (warm <= 3) return;
    part(P_THINGS);
    common(pObjI, v.moved, c.eye, e, time, number);
    pick(w, vis, pl, c.eye, For::Picture, q.treeMid);
    instances(pObjI, false);
    movers(pObjI, false);
    common(pFolk, v.moved, c.eye, e, time, number);
    person(pFolk, false);
    common(pImp, v.moved, c.eye, e, time, number);
    pImp.set("uOrtho", 0);
    impostors(pImp);
    if (warm <= 4) return;
    part(P_GRASS);
    if (height < 20 && q.grass) {
        common(pGrass, v.moved, c.eye, e, time, number);
        lawn(w, c, pl, v, height);
    }
    part(P_GROUND);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2, 4);
    common(pTer, v.moved, c.eye, e, time, number);
    Runs te;
    for (int i : vis) te.add(w.chunks[size_t(i)].terrain);
    te.add(w.horizon);
    glBindVertexArray(gTer.vao);
    trisDrawn += te.draw();
    common(pObj, v.moved, c.eye, e, time, number);
    Runs su, ov, wa;
    for (int i : vis) {
        su.add(w.chunks[size_t(i)].surf);
        ov.add(w.chunks[size_t(i)].over);
        wa.add(w.chunks[size_t(i)].water);
    }
    glBindVertexArray(gSurf.vao);
    glPolygonOffset(0, 0);
    trisDrawn += su.draw();
    glPolygonOffset(-1.5f, -3);
    trisDrawn += ov.draw();
    glPolygonOffset(0, 0);
    if (gWater.vao) {
        glBindVertexArray(gWater.vao);
        trisDrawn += wa.draw();
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    part(P_SKY);
    sky.draw(v.inverse);
    glBindVertexArray(0);
}

// Things one can see through: wires, the glow of lamps, names on the streets.
void Renderer::veils(const World& w, const Camera& c, const Env& e, const View& v, int H, float time, float height) {
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    panes(w, c, e, v, time);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    common(pWire, v.moved, c.eye, e, time, 0);
    pWire.set("uPix", 2 * v.tanY / H);
    pWire.set("uTint", sky.air.skyE * .035f);
    glBindVertexArray(gWire.vao);
    glDrawArrays(GL_LINES, 0, gWire.count);
    if (gSign.count) {
        common(pSign, v.moved, c.eye, e, time, 0);
        const vec3 lit = sky.air.skyE * .7f + light.colour * (.22f * smoothst(0, .3f, light.dir.y)) +
                         vec3(1, .9f, .75f) * (.1f * night);
        glBindVertexArray(gSign.vao);
        pSign.set("uTint", lit * vec3(.86f, .84f, .78f));
        glDrawArrays(GL_TRIANGLES, 0, boards);
        pSign.set("uTint", lit * vec3(.07f, .07f, .075f));
        glDrawArrays(GL_TRIANGLES, boards, gSign.count - boards);
    }
    if (e.streetNames && height > 14) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-4, -12);
        common(pGtxt, v.moved, c.eye, e, time, 0);
        pGtxt.set("uFade", smoothst(14, 40, height));
        pGtxt.set("uWhite", 2.6f / q.post.exposure);
        glBindVertexArray(gText.vao);
        glDrawArrays(GL_TRIANGLES, 0, gText.count);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    if (night > .05f) {
        const Planes pl = planesOf(viewProj);
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
        common(pGlow, v.moved, c.eye, e, time, 0);
        glBindVertexArray(vEmpty);
        for (int t : {I_LAMP, I_LAMP2}) {
            pGlow.set("uHead", lampHead(t));
            pGlow.set("uSize", t == I_LAMP ? 1.5f : 1.1f);
            pGlow.set("uBeam", 0.f);
            pGlow.set("uGlow", vec3(1, .68f, .36f));
            Runs r;
            for (auto& k : w.chunks)
                if (k.used && pl.sees(cLo(k), cHi(k))) r.add(k.inst[size_t(t)]);
            for (auto& x : r.r) {
                instPointers(bInst, x.first);
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(x.count));
            }
        }
        for (int t = 0; t < CAR_TYPES; t++)  // head and tail lamps of the cars on the road
            for (int k = 0; k < 4; k++) {
                const Range all{moved[t][0].first,
                                moved[t][0].count + moved[t][1].count + moved[t][2].count + moved[t][3].count};
                if (!all.count) break;
                const CarFacts& f = carFacts(CarType(t));
                const float side = k & 1 ? 1.f : -1.f;
                pGlow.set("uHead", k < 2 ? vec3(f.head.x + .04f, f.head.y, side * f.head.z)
                                         : vec3(f.tail.x - .04f, f.tail.y, side * f.tail.z));
                pGlow.set("uSize", k < 2 ? .85f : .42f);
                pGlow.set("uBeam", k < 2 ? 1.f : -1.f);
                pGlow.set("uGlow", k < 2 ? vec3(1.5f, 1.4f, 1.15f) : vec3(1.1f, .05f, .03f));
                instPointers(bMove, all.first, sizeof(Mover));
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(all.count));
            }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

int Quality::suits(const std::string& gpu) {
    auto has = [&](const char* s) { return gpu.find(s) != std::string::npos; };
    auto model = [&](const char* s) {  // the number after it: 6700 in "RX 6700 XT"
        const size_t p = gpu.find(s);
        return p == std::string::npos ? 0 : std::atoi(gpu.c_str() + p + std::strlen(s));
    };
    // graphics that are part of the processor
    const bool shared =
        (has("Intel") && !has("Arc(TM)")) || has("Radeon(TM) Graphics") || (has("Vega") && model("Vega ") < 48);
    if (has("llvmpipe") || has("softpipe") || has("SwiftShader") || has("GDI Generic") || has("Basic Render")) return 0;
    if (has("RTX") || has("Arc(TM) A") || has("Arc(TM) B") || model("RX ") >= 5000) return 2;
    const int gtx = model("GTX ");
    if (gtx >= 1660 || gtx == 1070 || gtx == 1080) return 2;
    if (has("Apple M")) return has("Pro") || has("Max") || has("Ultra") ? 2 : 1;
    return shared ? 0 : 1;
}

void Renderer::draw(const World& w, const Camera& c, const Env& e, int outW, int outH, float time, float dt,
                    bool offline) {
    const float share = offline ? 1.f : sharp;
    const int W = std::max(1, int(std::lround(float(outW) * share))),
              H = std::max(1, int(std::lround(float(outH) * share)));
    GLint out;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &out);
    if (warm < 99) {
        static const char* const PART[] = {"sky", "shadows", "houses", "things", "ground", "air", "finish"};
        if (++warm > 8) warm = 99;
        else if (warm < 8) note(("picture: " + std::string(PART[warm - 1])).c_str());
        else note("picture: whole");
    }
    frame++;
    drawn = 0;
    trisDrawn = 0;
    double la, lo;
    w.proj.toGeo({0, 0}, la, lo);
    sun = sunAt(e.month, e.day, e.hours, la, lo);
    night = 1 - smoothst(-5.5f, 1.5f, sun.elevation);
    const bool first = offline && post.blended == 0;  // a new offline picture: everything at once, then only blending
    if (!offline || first) {
        bindTex(0, GL_TEXTURE_2D, 0);
        sky.update(sun.dir, e.clouds, night, time, offline || anew);
        anew = false;
    }
    light.dir = sun.dir;
    light.colour = sky.air.sun;
    if (!offline || first) surround.light(light.dir, light.colour, sky.air.skyE);
    auto enough = [&](int k) {  // while the first pictures are put together
        if (warm > k) return false;
        glBindFramebuffer(GL_FRAMEBUFFER, GLuint(out));
        settle();
        return true;
    };
    if (enough(1)) return;
    // morning mist lies low, summer haze reaches higher
    const float mist = smoothst(15, 3, sun.elevation) * (e.hours < 13 ? 1.f : .4f);
    PostSettings& s = q.post;
    s.exposure = sky.air.exposure;
    s.haze = 1 / lerp(11000.f, 4500.f, mist);
    s.hazeThick = lerp(260.f, 70.f, mist);
    s.hazeBase = w.ter.lo + 14;

    float ground = w.ter.at(toMap(c.eye)), h = std::max(.5f, c.eye.y - ground), asp = float(W) / float(H);
    if (const float away = length(toMap(c.eye)) - float(MODEL_RADIUS); away > 0) h = std::max(h, away + 10);
    if (!offline || first) updateDetail(w, c.eye, ground, offline || patient);
    View v;
    v.eye = c.eye;
    v.dir = c.dir();
    v.near = clampv(h * .07f, .12f, 12.f);
    v.tanY = std::tan(c.fov * PI / 360);
    v.tanX = v.tanY * asp;
    v.pixel = 2 * v.tanY / float(H);
    v.turn = lookDir({0, 0, 0}, c.dir(), {0, 1, 0});
    const mat4 V = lookDir(c.eye, c.dir(), {0, 1, 0});
    mat4 P = perspective(c.fov * PI / 180, asp, v.near, v.far);
    viewProj = v.plain = P * V;
    if (offline || post.blended == 0) was = v.plain, timeWas = time;
    const int turn = offline ? post.blended : int(frame);
    const vec2 j = post.plain ? vec2(0, 0) : post.shift(turn);
    P.m[8] += j.x * 2 / W;
    P.m[9] += j.y * 2 / H;
    v.moved = P * V;
    v.inverse = inverse(v.moved);
    const float number = post.plain ? 0.f : float(turn % 64);

    bindTextures();
    if (!offline || first) {
        if (q.spare < 2) shadows(w, c, ground, offline);
        drivers(w, c, e, ground, h, time, dt, offline);
        part(P_MIRROR);
        if (q.probe && h < 90) mirror(w, c, e, time, offline);
        else cubeDone = 0;
    }
    if (enough(2)) return;
    part(P_HOUSES);
    post.open(W, H);
    bindTextures();
    solid(w, c, e, v, time, h, number);
    if (enough(5)) return;
    if (post.plain) {
        veils(w, c, e, v, H, time, h);
        if (!enough(6)) post.show(s, GLuint(out), outW, outH, night);
        was = v.plain;
        timeWas = time;
        return bindTextures();
    }
    part(P_AIR);
    post.light(v, s, light, tShadow, shM, sky.env, number);
    bindTextures();
    veils(w, c, e, v, H, time, h);
    if (enough(6)) return;
    part(P_FINISH);
    post.finish(v, s, GLuint(out), outW, outH, dt, offline, night, number);
    was = v.plain;
    timeWas = time;
    bindTextures();
}

// The answer of the graphics card comes a few pictures later.
static constexpr GLenum ELAPSED = 0x88BF;
void Renderer::part(Part p) {
    if (running < 0 || !perPart || waits[clock] & (1u << p)) return;
    glEndQuery(ELAPSED);
    glBeginQuery(ELAPSED, clocks[clock][p]);
    waits[clock] |= 1u << p;
    running = p;
}
void Renderer::watch(bool begin) {
    if (canTell < 0) {
#ifdef __EMSCRIPTEN__
        canTell = emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(),
                                                    "EXT_disjoint_timer_query_webgl2");
#else
        canTell = 1;
#endif
        if (canTell) glGenQueries(4 * PARTS, clocks[0]);
    }
    if (!canTell) return;
    if (!begin) {
        if (running >= 0) {
            glEndQuery(ELAPSED);
            clock = (clock + 1) & 3;
        }
        running = -1;
        return;
    }
    for (int k = 0; k < 4; k++) {
        if (!waits[k]) continue;
        bool all = true;
        for (int p = 0; p < PARTS && all; p++) {
            GLuint done = 1;
            if (waits[k] & (1u << p)) glGetQueryObjectuiv(clocks[k][p], GL_QUERY_RESULT_AVAILABLE, &done);
            all = done;
        }
        if (!all) continue;
        float sum = 0, each[PARTS] = {};
        for (int p = 0; p < PARTS; p++) {
            if (!(waits[k] & (1u << p))) continue;
            GLuint ns = 0;
            glGetQueryObjectuiv(clocks[k][p], GL_QUERY_RESULT, &ns);
            sum += each[p] = float(ns) * 1e-6f;
        }
        const bool parted = waits[k] & (waits[k] - 1);
        waits[k] = 0;
        GLint torn = 0;
#ifdef __EMSCRIPTEN__
        glGetIntegerv(0x8FBB, &torn);  // something else, like a sleeping computer, came in between
#endif
        if (torn || sum <= 0) continue;
        // the middle one of the last times: a program that is made ready in between does not count
        if (lately.size() > 24) lately.erase(lately.begin());
        lately.push_back(sum);
        std::vector<float> s = lately;
        std::nth_element(s.begin(), s.begin() + std::ptrdiff_t(s.size() / 2), s.end());
        cardMs = s[s.size() / 2];
        for (int p = 0; p < PARTS && parted; p++) partMs[p] = partMs[p] > 0 ? lerp(partMs[p], each[p], .08f) : each[p];
    }
    if (waits[clock]) return;
    glBeginQuery(ELAPSED, clocks[clock][0]);
    waits[clock] = 1;
    running = 0;
}

void Renderer::flushUi(int W, int H) {
    if (ui.v.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE);
    pUi.use();
    bindTextures();
    if (ui.shown) bindTex(T_MINI, GL_TEXTURE_2D, ui.shown);
    pUi.set("uFont", int(T_FONT));
    pUi.set("uMini", int(T_MINI));
    pUi.set("uRes", vec2(float(W), float(H)));
    glBindVertexArray(gUi.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gUi.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(ui.v.size() * sizeof(UiVertex)), ui.v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(ui.v.size()));
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    ui.v.clear();
    ui.shown = 0;
}

}  // namespace vv
