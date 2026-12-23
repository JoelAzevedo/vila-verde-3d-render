#include "renderer.h"
#include "shaders.h"
#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace vv {

static const char* HEAD =
#ifdef __EMSCRIPTEN__
    "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler2DArray;\nprecision highp sampler2DArrayShadow;\n";
#else
    "#version 330 core\n";
#endif

// Compiling is only started here. Asking for the result makes the browser wait for it, so that is left for finish().
static GLuint compile(GLenum t, const std::string& s) {
    GLuint k = glCreateShader(t);
    const char* c = s.c_str();
    glShaderSource(k, 1, &c, nullptr);
    glCompileShader(k);
    return k;
}
void Program::start(const char* vs, const char* fs, const std::string& defs, bool com) {
    const std::string head = HEAD + ("#define TEXN " + std::to_string(TEX_LAYERS)) + "\n" + defs;
    part[0] = compile(GL_VERTEX_SHADER, head + vs);
    part[1] = compile(GL_FRAGMENT_SHADER, head + (com ? glsl::COMMON : "") + fs);
    id = glCreateProgram();
    glAttachShader(id, part[0]);
    glAttachShader(id, part[1]);
    glLinkProgram(id);
}
bool Program::done() const {
#ifdef __EMSCRIPTEN__
    static const bool parallel =
        emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), "KHR_parallel_shader_compile");
    if (parallel) {
        GLint v = 1;
        glGetProgramiv(id, 0x91B1, &v);  // COMPLETION_STATUS_KHR
        return v != 0;
    }
#endif
    return true;
}
bool Program::finish(std::string& err) {
    GLint ok;
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    char t[4096];
    if (!ok) {
        for (GLuint k : part) {
            t[0] = 0;
            glGetShaderInfoLog(k, sizeof t, nullptr, t);
            err += t;
        }
        t[0] = 0;
        glGetProgramInfoLog(id, sizeof t, nullptr, t);
        err += t;
    }
    for (GLuint k : part) glDeleteShader(k);
    cache.clear();
    return ok;
}
GLint Program::loc(const char* n) const {
    auto i = cache.find(n);
    if (i != cache.end()) return i->second;
    return cache[n] = glGetUniformLocation(id, n);
}

static void vertexLayout() {
    const GLsizei S = sizeof(Vertex);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, S, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_BYTE, GL_TRUE, S, (void*)12);
    glEnableVertexAttribArray(2);
    glVertexAttribIPointer(2, 1, GL_UNSIGNED_BYTE, S, (void*)15);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, S, (void*)16);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, S, (void*)24);
}
static GpuMesh makeMesh(const Mesh& m, bool inst = false) {
    GpuMesh g;
    if (m.empty()) return g;
    g.count = GLsizei(m.i.size());
    glGenVertexArrays(1, &g.vao);
    glBindVertexArray(g.vao);
    glGenBuffers(1, &g.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(m.v.size() * sizeof(Vertex)), m.v.data(), GL_STATIC_DRAW);
    vertexLayout();
    glGenBuffers(1, &g.ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(m.i.size() * 4), m.i.data(), GL_STATIC_DRAW);
    (void)inst;
    glBindVertexArray(0);
    return g;
}
static void freeMesh(GpuMesh& g) {
    if (g.vao) glDeleteVertexArrays(1, &g.vao);
    if (g.vbo) glDeleteBuffers(1, &g.vbo);
    if (g.ibo) glDeleteBuffers(1, &g.ibo);
    g = GpuMesh();
}
static void texParams(GLenum t, bool mip, bool repeat, bool aniso) {
    glTexParameteri(t, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(t, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(t, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(t, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    static float mx = -1;
    if (mx < 0) {
        mx = 0;
        GLint n;
        glGetIntegerv(GL_NUM_EXTENSIONS, &n);
        for (GLint i = 0; i < n; i++) {
            const char* e = (const char*)glGetStringi(GL_EXTENSIONS, GLuint(i));
            if (e && std::strstr(e, "texture_filter_anisotropic")) glGetFloatv(0x84FF, &mx);
        }
    }
    if (aniso && mx > 1) glTexParameterf(t, 0x84FE, std::min(8.f, mx));
}
static GLuint tex2D(GLenum ifmt, GLenum fmt, int n, const void* d, bool mip, bool repeat, bool nearest = false) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GLint(ifmt), n, n, 0, fmt, GL_UNSIGNED_BYTE, d);
    if (mip) glGenerateMipmap(GL_TEXTURE_2D);
    texParams(GL_TEXTURE_2D, mip, repeat, mip);
    if (nearest) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    return t;
}
static GLuint texArray(GLenum ifmt, int n, int layers) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D_ARRAY, t);
    int lv = 1;
    while ((n >> lv) > 0) lv++;
    for (int l = 0; l < lv; l++)
        glTexImage3D(GL_TEXTURE_2D_ARRAY, l, GLint(ifmt), std::max(1, n >> l), std::max(1, n >> l), layers, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, nullptr);
    return t;
}

bool Renderer::init(std::string& err) {
    using namespace glsl;
    pUi.start(UI_VS, UI_FS, "", false);  // the loading screen needs this one at once, the others follow
    if (!pUi.finish(err)) return false;
    if (!text.init()) {
        err = "fonts not found in data/fonts";
        return false;
    }
    ui.font = &text;
    glGenVertexArrays(1, &vEmpty);
    std::vector<uint8_t> n;
    makeNoise(256, n);
    tNoise = tex2D(GL_RGBA8, GL_RGBA, 256, n.data(), true, true);
    uint8_t one[4] = {0, 0, 0, 0};
    tMini = tex2D(GL_RGBA8, GL_RGBA, 1, one, false, false);
    tAux = tex2D(GL_RGBA8, GL_RGBA, 1, one, false, false);
    tAlb = texArray(GL_SRGB8_ALPHA8, q.tex, TEX_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, true);
    tNrm = texArray(GL_RGBA8, q.tex, TEX_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, true, true);
    tLeaf = texArray(GL_SRGB8_ALPHA8, q.tex, LEAF_LAYERS);
    texParams(GL_TEXTURE_2D_ARRAY, true, false, true);
    glGenTextures(1, &tShadow);
    glBindTexture(GL_TEXTURE_2D_ARRAY, tShadow);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, q.shadow, q.shadow, 3, 0, GL_DEPTH_COMPONENT,
                 GL_UNSIGNED_INT, nullptr);
    texParams(GL_TEXTURE_2D_ARRAY, false, false, false);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &fShadow);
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
    const std::string A = q.msaa ? "" : "#define NOMSAA\n";
    switch (progStart++) {
        case 0: pObj.start(OBJ_VS, OBJ_FS, A, true); break;
        case 1: pObjI.start(OBJ_VS, OBJ_FS, A + "#define INST\n", true); break;
        case 2: pTer.start(TER_VS, TER_FS, "", true); break;
        case 3: pGrass.start(GRA_VS, GRA_FS, A, true); break;
        case 4: pBake.start(OBJ_VS, OBJ_FS, "#define BAKE\n", true); break;
        case 5: pImp.start(IMP_VS, IMP_FS, A, true); break;
        case 6: pSky.start(SKY_VS, SKY_FS, "", true); break;
        case 7:
            pSha.start(SHA_VS, SHA_FS, "", false);
            pShaI.start(SHA_VS, SHA_FS, "#define INST\n", false);
            pShaImp.start(IMP_VS, SHI_FS, "", false);
            break;
        case 8:
            pWire.start(WIRE_VS, WIRE_FS, "", true);
            pGlow.start(GLOW_VS, GLOW_FS, "", true);
            pGtxt.start(GTXT_VS, GTXT_FS, "", true);
            break;
        default: return false;
    }
    return true;
}
int Renderer::finishPrograms(std::string& err) {
    Program* const all[] = {&pSha, &pShaI, &pShaImp, &pSky,  &pWire, &pGlow, &pGtxt,
                            &pImp, &pTer,  &pGrass,  &pBake, &pObjI, &pObj};
    if (progDone == int(std::size(all))) return 0;
    Program& p = *all[progDone];
    if (!p.done()) return 1;
    progDone++;
    return p.finish(err) ? 1 : -1;
}

bool Renderer::textureStep() {
    int k = texStep++;
    std::vector<uint8_t> a, b;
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
        return true;
    }
    if (k == TEX_LAYERS + LEAF_LAYERS) {
        for (GLuint t : {tAlb, tNrm, tLeaf}) {
            glBindTexture(GL_TEXTURE_2D_ARRAY, t);
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        }
        for (int t = 0; t < I_COUNT; t++) {
            IT it = IT(t);
            for (int l = 0; l < (t < I_TREES ? 2 : 1); l++) {
                Mesh m = propMesh(it, l);
                if (!l) {
                    float h = 0, r = 0;
                    for (auto& v : m.v) {
                        h = std::max(h, v.p.y);
                        r = std::max(r, std::hypot(v.p.x, v.p.z));
                    }
                    props[t].box = {std::max(h / 2, r) * 1.04f, h / 2};
                }
                props[t].lod[l] = makeMesh(m);
            }
        }
        return true;
    }
    if (k == TEX_LAYERS + LEAF_LAYERS + 1) {
        bakeImpostors();
        return true;
    }
    return false;
}

void Renderer::bindTextures() const {
    auto b = [](int u, GLenum t, GLuint id) {
        glActiveTexture(GLenum(GL_TEXTURE0 + u));
        glBindTexture(t, id);
    };
    b(0, GL_TEXTURE_2D_ARRAY, tAlb);
    b(1, GL_TEXTURE_2D_ARRAY, tNrm);
    b(2, GL_TEXTURE_2D_ARRAY, tLeaf);
    b(3, GL_TEXTURE_2D_ARRAY, tShadow);
    b(4, GL_TEXTURE_2D, tNoise);
    b(5, GL_TEXTURE_2D, tAux);
    b(6, GL_TEXTURE_2D, tGround ? tGround : tNoise);
    b(7, GL_TEXTURE_2D, tClass ? tClass : tNoise);
    b(8, GL_TEXTURE_2D_ARRAY, tImpA ? tImpA : tLeaf);
    b(9, GL_TEXTURE_2D_ARRAY, tImpN ? tImpN : tLeaf);
    b(10, GL_TEXTURE_2D, text.atlas);
    b(11, GL_TEXTURE_2D, tMini);
    b(12, GL_TEXTURE_2D, tHgt ? tHgt : tNoise);
}
static void samplers(const Program& p) {
    p.set("uAlb", 0);
    p.set("uNrm", 1);
    p.set("uLeaf", 2);
    p.set("uShadow", 3);
    p.set("uNoise", 4);
    p.set("uAux", 5);
    p.set("uGround", 6);
    p.set("uClass", 7);
    p.set("uImpA", 8);
    p.set("uImpN", 9);
    p.set("uFont", 10);
    p.set("uMini", 11);
    p.set("uHgt", 12);
    p.set("uClassV", 7);
    p.set("uGroundV", 6);
    float metres[TEX_LAYERS];
    for (int k = 0; k < TEX_LAYERS; k++) metres[k] = texMetres(k);
    glUniform1fv(p.loc("uTexM"), TEX_LAYERS, metres);
}

void Renderer::bakeImpostors() {
    const int F = 4, n = q.impostor;
    tImpA = texArray(GL_RGBA8, n, I_TREES * F);
    texParams(GL_TEXTURE_2D_ARRAY, true, false, false);
    tImpN = texArray(GL_RGBA8, n, I_TREES * F);
    texParams(GL_TEXTURE_2D_ARRAY, true, false, false);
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
    glActiveTexture(GL_TEXTURE8);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE9);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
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
            glBindVertexArray(props[t].lod[0].vao);
            glDrawElements(GL_TRIANGLES, props[t].lod[0].count, GL_UNSIGNED_INT, nullptr);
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

void Renderer::upload(World& w) {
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
    gSurf = makeMesh(w.surf);
    gStat = makeMesh(w.stat);
    gWater = makeMesh(w.water);
    glGenBuffers(1, &bInst);
    glBindBuffer(GL_ARRAY_BUFFER, bInst);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.inst.size() * sizeof(Inst)), w.inst.data(), GL_STATIC_DRAW);
    glGenVertexArrays(1, &gWire.vao);
    glBindVertexArray(gWire.vao);
    glGenBuffers(1, &gWire.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gWire.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(w.wires.size() * 12), w.wires.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, (void*)0);
    gWire.count = GLsizei(w.wires.size());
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
    glGenVertexArrays(1, &gText.vao);
    glBindVertexArray(gText.vao);
    glGenBuffers(1, &gText.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, gText.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(tv.size() * sizeof(T)), tv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(T), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(T), (void*)12);
    gText.count = GLsizei(tv.size());
    glBindVertexArray(0);
    const int N = World::GROUND_N;
    tGround = tex2D(GL_SRGB8_ALPHA8, GL_RGBA, N, w.groundRGBA.data(), true, false);
    tClass = tex2D(GL_RG8, GL_RG, N, w.groundClass.data(), false, false, true);
    std::vector<uint8_t> aux(size_t(N) * N * 4, 0);
    Raster<uint8_t> prov(N, 2.f, 0);
    for (auto& b : w.buildings) {
        Poly p;
        for (auto& r : toPolys(inflate({toPath(b.fp)}, 1.6f, true)))
            prov.fill(r, [&](uint8_t& c, int, int) { c = std::max<uint8_t>(c, b.real ? 255 : 128); });
    }
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            size_t k = size_t(j) * N + size_t(i);
            aux[k * 4] = w.lampMap[k];
            aux[k * 4 + 1] = uint8_t(clampv(w.ter.at({(i + .5f) * 2 - 2048, (j + .5f) * 2 - 2048}), 0.f, 255.f));
            aux[k * 4 + 2] = prov.d[k];
        }
    glDeleteTextures(1, &tAux);
    tAux = tex2D(GL_RGBA8, GL_RGBA, N, aux.data(), false, false);
    tHgt = tex2D(GL_RG8, GL_RG, Terrain::N, w.heights.data(), false, false, true);
    glDeleteTextures(1, &tMini);
    tMini = tex2D(GL_RGBA8, GL_RGBA, World::MINI_N, w.miniRGBA.data(), true, false);
    w.tv = {};
    w.ti = {};
    w.surf = Mesh();
    w.stat = Mesh();
    w.water = Mesh();
    w.inst = {};
    w.wires = {};
    w.groundRGBA = {};
    w.groundClass = {};
    w.lampMap = {};
    w.miniRGBA = {};
    w.heights = {};
}

Renderer::Planes Renderer::planesOf(const mat4& m) {
    Planes o;
    for (int i = 0; i < 6; i++) {
        int r = i / 2;
        float s = i & 1 ? -1.f : 1.f;
        o.p[i] = {m.at(3, 0) + s * m.at(r, 0), m.at(3, 1) + s * m.at(r, 1), m.at(3, 2) + s * m.at(r, 2),
                  m.at(3, 3) + s * m.at(r, 3)};
    }
    return o;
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
static vec3 cLo(const Chunk& c) { return {c.lo.x, c.zlo, -c.hi.y}; }
static vec3 cHi(const Chunk& c) { return {c.hi.x, c.zhi, -c.lo.y}; }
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

void Renderer::common(const Program& p, const Camera& c, const Env& e, float time) const {
    p.use();
    samplers(p);
    p.set("uVP", viewProj);
    p.set("uEye", c.eye);
    p.set("uEyeV", c.eye);
    p.set("uSun", sun.dir);
    p.set("uSunCol", light.sun);
    p.set("uZen", light.zenith);
    p.set("uHor", light.horizon);
    p.set("uAmbSky", light.ambSky);
    p.set("uAmbGnd", light.ambGround);
    p.set("uTime", time);
    p.set("uTimeV", time);
    p.set("uNight", light.night);
    p.set("uExposure", light.exposure);
    p.set("uCloud", e.clouds);
    p.set("uMode", e.source ? 1 : 0);
    p.set("uFog", 1.f / lerp(7500.f, 26000.f, smoothst(60, 1200, c.eye.y - 80)));
    glUniformMatrix4fv(p.loc("uShM"), 3, GL_FALSE, shM[0].m);
    p.set("uShSplit", shSplit);
    p.set("uShTexel", shTexel);
    glUniform3fv(p.loc("uTexAvg"), TEX_LAYERS, &texAvg[0].x);
}
static void instPointers(GLuint buf, uint32_t first) {
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    for (GLuint a = 5; a <= 6; a++) {
        glEnableVertexAttribArray(a);
        glVertexAttribPointer(a, 4, GL_FLOAT, GL_FALSE, sizeof(Inst),
                              (void*)(size_t(first) * sizeof(Inst) + (a - 5) * 16));
        glVertexAttribDivisor(a, 1);
    }
}

void Renderer::instances(const World& w, const Program& p, const std::vector<int>& vis, vec3 eye, bool shadow,
                         float maxDist) {
    for (int t = 0; t < I_COUNT; t++)
        for (int l = 0; l < 2; l++) {
            const GpuMesh& g = props[t].lod[l];
            if (!g.vao) continue;
            bool tree = t < I_TREES;
            float a = tree && l ? q.treeNear : 0, b = tree ? (l ? q.treeMid : q.treeNear) : propRange(IT(t));
            if (t == I_SHRUB && l) b = propRange(I_SHRUB);
            if (shadow && (t == I_BENCH || t == I_TOMB)) continue;
            if (!tree) b = std::min(b, shadow ? 420.f : maxDist);
            if (b <= a) continue;
            Runs r;
            for (int c : vis) {
                const Chunk& k = w.chunks[size_t(c)];
                if (!k.inst[size_t(t)].count || distBox(eye, k) > b * 1.09f || farBox(eye, k) < a * .9f) continue;
                r.add(k.inst[size_t(t)]);
            }
            if (r.r.empty()) continue;
            p.set("uLod", vec2(a, b));
            p.set("uKind", t == I_CAR || t == I_VAN ? 1 : t == I_VINE || t == I_HEDGE ? 2 : tree ? 3 : 0);
            p.set("uSway", tree && !l && !shadow ? 1.f : 0.f);
            glBindVertexArray(g.vao);
            for (auto& x : r.r) {
                instPointers(bInst, x.first);
                glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, GLsizei(x.count));
                drawn++;
                trisDrawn += size_t(g.count) / 3 * x.count;
            }
        }
}
void Renderer::impostors(const World& w, const Program& p, const std::vector<int>& vis, vec3 eye, float from) {
    glBindVertexArray(vEmpty);
    for (int t = 0; t < I_SHRUB; t++) {
        Runs r;
        for (int c : vis) {
            const Chunk& k = w.chunks[size_t(c)];
            if (k.inst[size_t(t)].count && farBox(eye, k) > from * .9f) r.add(k.inst[size_t(t)]);
        }
        p.set("uLod", vec2(from, 1e6f));
        p.set("uBox", props[t].box);
        p.set("uLayer", float(t * 4));
        for (auto& x : r.r) {
            instPointers(bInst, x.first);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(x.count));
            drawn++;
            trisDrawn += 2 * x.count;
        }
    }
}

void Renderer::updateDetail(const World& w, vec3 eye, float ground, bool all) {
    float R = q.detail;
    if (eye.y - ground > R) R = 0;
    std::vector<std::pair<float, int>> want;
    if (R > 0)
        for (size_t c = 0; c < w.chunks.size(); c++)
            if (w.chunks[c].used && (!w.chunks[c].buildings.empty())) {
                float d = distBox(eye, w.chunks[c]);
                if (d < R) want.push_back({d, int(c)});
            }
    std::sort(want.begin(), want.end());
    int budget = all ? 1 << 20 : 2;
    Mesh m;
    for (auto& k : want) {
        auto i = detail.find(k.second);
        if (i != detail.end()) {
            i->second.used = frame;
            continue;
        }
        if (budget-- <= 0) break;
        w.buildDetail(k.second, m);
        GpuMesh g = makeMesh(m);
        g.used = frame;
        detail[k.second] = g;
    }
    for (auto i = detail.begin(); i != detail.end();) {
        if (i->second.used + 90 < frame) {
            freeMesh(i->second);
            i = detail.erase(i);
        } else ++i;
    }
}

void Renderer::shadows(const World& w, const Camera& c, float aspect, float ground) {
    float h = std::max(2.f, c.eye.y - ground), far = clampv(620 + h * 3.2f, 700.f, 5600.f),
          s0 = std::max(34.f, h * 1.45f), s1 = s0 + (far - s0) * .24f;
    if (s0 > far * .8f) {
        s0 = far * .55f;
        s1 = far * .75f;
    }
    float sp[4] = {.1f, s0, s1, far};
    shSplit = {s0, s1, far};
    vec3 L = sun.dir, F = c.dir(), R = normalize(cross(F, {0, 1, 0})), U = cross(R, F);
    float ty = std::tan(c.fov * PI / 360), tx = ty * aspect;
    GLint old, vp[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGetIntegerv(GL_VIEWPORT, vp);
    if (light.sun.x < .01f) {
        for (auto& m : shM) m = mat4();
        shTexel = {.1f, .1f, .1f};
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fShadow);
    glViewport(0, 0, q.shadow, q.shadow);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.6f, 3);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    float* tex = &shTexel.x;
    for (int k = 0; k < 3; k++) {
        vec3 q8[8];
        vec3 mid(0);
        for (int i = 0; i < 8; i++) {
            float d = i < 4 ? sp[k] : sp[k + 1];
            q8[i] = c.eye + F * d + R * (tx * d * (i & 1 ? 1 : -1)) + U * (ty * d * (i & 2 ? 1 : -1));
            mid += q8[i] / 8;
        }
        float rad = 0;
        for (auto& p : q8) rad = std::max(rad, length(p - mid));
        if (rad > 1500) {
            vec3 o(0, w.ter.lo + 60, 0);
            if (rad > 2080) {
                rad = 2080;
                mid = o;
            }
        }
        rad = std::ceil(rad * 4) / 4;
        vec3 up = std::fabs(L.y) > .98f ? vec3(0, 0, -1) : vec3(0, 1, 0);
        mat4 V = lookDir({0, 0, 0}, -L, up);
        vec4 m = V.mul(mid);
        float t = 2 * rad / q.shadow;
        m.x = std::floor(m.x / t) * t;
        m.y = std::floor(m.y / t) * t;
        float ext = rad + 420;
        mat4 P = ortho(m.x - rad, m.x + rad, m.y - rad, m.y + rad, -m.z - ext, -m.z + rad + 60);
        shM[k] = P * V;
        tex[k] = t;
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tShadow, 0, k);
        glClear(GL_DEPTH_BUFFER_BIT);
        Planes pl = planesOf(shM[k]);
        std::vector<int> vis;
        for (size_t i = 0; i < w.chunks.size(); i++)
            if (w.chunks[i].used && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i]), true)) vis.push_back(int(i));
        pSha.use();
        samplers(pSha);
        pSha.set("uVP", shM[k]);
        Runs st;
        for (int i : vis) {
            const Chunk& b = w.chunks[size_t(i)];
            st.add(b.always);
            if (k == 2 || !detail.count(i)) st.add(b.far);
        }
        glBindVertexArray(gStat.vao);
        trisDrawn += st.draw();
        if (k < 2)
            for (int i : vis) {
                auto d = detail.find(i);
                if (d != detail.end()) {
                    glBindVertexArray(d->second.vao);
                    glDrawElements(GL_TRIANGLES, d->second.count, GL_UNSIGNED_INT, nullptr);
                }
            }
        if (k < 2) {
            pShaI.use();
            samplers(pShaI);
            pShaI.set("uVP", shM[k]);
            pShaI.set("uEyeV", c.eye);
            instances(w, pShaI, vis, c.eye, true, 420);
        }
        pShaImp.use();
        samplers(pShaImp);
        pShaImp.set("uVP", shM[k]);
        pShaImp.set("uEyeV", c.eye);
        pShaImp.set("uCamF", -L);
        pShaImp.set("uOrtho", 1);
        impostors(w, pShaImp, vis, c.eye, k < 2 ? q.treeMid : 0);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(old));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
}

void Renderer::draw(const World& w, const Camera& c, const Env& e, int W, int H, float time, bool finishDetail) {
    frame++;
    drawn = 0;
    trisDrawn = 0;
    double la, lo;
    w.proj.toGeo({0, 0}, la, lo);
    sun = sunAt(e.month, e.day, e.hours, la, lo);
    light = lightFor(sun.elevation);
    float ground = w.ter.at(toMap(c.eye)), h = std::max(.5f, c.eye.y - ground), asp = float(W) / float(H);
    if (length(toMap(c.eye)) > 2000) h = std::max(h, length(toMap(c.eye)) - 1990);
    updateDetail(w, c.eye, ground, finishDetail);
    mat4 V = lookDir(c.eye, c.dir(), {0, 1, 0}),
         P = perspective(c.fov * PI / 180, asp, clampv(h * .07f, .12f, 12.f), 11000);
    viewProj = P * V;
    bindTextures();
    shadows(w, c, asp, ground);
    bindTextures();
    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClearColor(light.horizon.x, light.horizon.y, light.horizon.z, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    Planes pl = planesOf(viewProj);
    std::vector<int> vis;
    for (size_t i = 0; i < w.chunks.size(); i++)
        if (w.chunks[i].used && pl.sees(cLo(w.chunks[i]), cHi(w.chunks[i]))) vis.push_back(int(i));
    std::vector<int> nearFirst = vis;
    std::sort(nearFirst.begin(), nearFirst.end(),
              [&](int a, int b) { return distBox(c.eye, w.chunks[size_t(a)]) < distBox(c.eye, w.chunks[size_t(b)]); });
    // buildings first: they hide most of the ground behind them
    if (q.msaa) glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    common(pObj, c, e, time);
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
    common(pObjI, c, e, time);
    instances(w, pObjI, vis, c.eye, false, 1e9f);
    common(pImp, c, e, time);
    pImp.set("uOrtho", 0);
    impostors(w, pImp, vis, c.eye, q.treeMid);
    if (h < 14 && q.grass > 0) {
        common(pGrass, c, e, time);
        pGrass.set("uSide", q.grass);
        pGrass.set("uStep", .34f);
        glBindVertexArray(vEmpty);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 18, q.grass * q.grass);
        trisDrawn += size_t(q.grass) * size_t(q.grass) * 6;
    }
    if (q.msaa) glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2, 4);
    common(pTer, c, e, time);
    Runs te;
    for (int i : vis) te.add(w.chunks[size_t(i)].terrain);
    glBindVertexArray(gTer.vao);
    trisDrawn += te.draw();
    common(pObj, c, e, time);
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
    common(pSky, c, e, time);
    pSky.set("uInv", inverse(viewProj));
    glBindVertexArray(vEmpty);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE);
    common(pWire, c, e, time);
    pWire.set("uPix", 2 * std::tan(c.fov * PI / 360) / H);
    glBindVertexArray(gWire.vao);
    glDrawArrays(GL_LINES, 0, gWire.count);
    if (e.streetNames) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-4, -12);
        common(pGtxt, c, e, time);
        pGtxt.set("uFade", smoothst(14, 40, h));
        glBindVertexArray(gText.vao);
        if (h > 14) glDrawArrays(GL_TRIANGLES, 0, gText.count);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    if (light.night > .05f) {
        glBlendFunc(GL_ONE, GL_ONE);
        common(pGlow, c, e, time);
        glBindVertexArray(vEmpty);
        for (int t : {I_LAMP, I_LAMP2}) {
            pGlow.set("uHead", t == I_LAMP ? vec3(1.78f, 8.2f, 0) : vec3(0, 3.85f, 0));
            pGlow.set("uSize", t == I_LAMP ? 1.5f : 1.1f);
            Runs r;
            for (int i : vis) r.add(w.chunks[size_t(i)].inst[size_t(t)]);
            for (auto& x : r.r) {
                instPointers(bInst, x.first);
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(x.count));
            }
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

void Renderer::flushUi(int W, int H) {
    if (ui.v.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE);
    pUi.use();
    bindTextures();
    pUi.set("uFont", 10);
    pUi.set("uMini", 11);
    pUi.set("uRes", vec2(float(W), float(H)));
    glBindVertexArray(gUi.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gUi.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(ui.v.size() * sizeof(UiVertex)), ui.v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(ui.v.size()));
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    ui.v.clear();
}

}  // namespace vv
