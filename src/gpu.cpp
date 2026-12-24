#include "gpu.h"

#include "terrain.h"
#include "textures.h"
#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace vv {

static const char* HEAD =
#ifdef __EMSCRIPTEN__
    "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler3D;\n"
    "precision highp samplerCube;\nprecision highp sampler2DArray;\nprecision highp sampler2DArrayShadow;\n";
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
void Program::start(const std::string& vs, const std::string& fs, const std::string& defs) {
    const auto size = [](const char* name, double v) {
        return "#define " + std::string(name) + " " + std::to_string(v) + "\n";
    };
    const std::string head = HEAD + ("#define TEXN " + std::to_string(TEX_LAYERS)) + "\n" + size("MAP_HALF", MAP_HALF) +
                             size("MAP_CELL", MAP_CELL) + size("TER_HALF", Terrain::HALF) +
                             size("TER_CELL", Terrain::CELL) + size("REACH_END", MODEL_RADIUS) + defs;
    part[0] = compile(GL_VERTEX_SHADER, head + vs);
    part[1] = compile(GL_FRAGMENT_SHADER, head + fs);
    id = glCreateProgram();
    glAttachShader(id, part[0]);
    glAttachShader(id, part[1]);
    glLinkProgram(id);
}
bool Program::done() const {
    static const bool parallel = [] {  // the driver compiles by itself and can be asked how far it is
#ifdef __EMSCRIPTEN__
        return bool(
            emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), "KHR_parallel_shader_compile"));
#else
        GLint n = 0;
        glGetIntegerv(GL_NUM_EXTENSIONS, &n);
        for (GLint i = 0; i < n; i++) {
            const char* name = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, GLuint(i)));
            if (name && std::strstr(name, "_parallel_shader_compile")) return true;
        }
        return false;
#endif
    }();
    GLint v = 1;
    if (parallel) glGetProgramiv(id, 0x91B1, &v);  // COMPLETION_STATUS
    return v != 0;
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

GpuMesh makeMesh(const Mesh& m) {
    GpuMesh g;
    if (m.empty()) return g;
    g.count = GLsizei(m.i.size());
    glGenVertexArrays(1, &g.vao);
    glBindVertexArray(g.vao);
    glGenBuffers(1, &g.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(m.v.size() * sizeof(Vertex)), m.v.data(), GL_STATIC_DRAW);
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
    glGenBuffers(1, &g.ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(m.i.size() * 4), m.i.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
    return g;
}
void freeMesh(GpuMesh& g) {
    if (g.vao) glDeleteVertexArrays(1, &g.vao);
    if (g.vbo) glDeleteBuffers(1, &g.vbo);
    if (g.ibo) glDeleteBuffers(1, &g.ibo);
    g = GpuMesh();
}

void texParams(GLenum t, bool linear, bool mips, bool repeat, bool aniso) {
    glTexParameteri(t, GL_TEXTURE_MIN_FILTER, mips ? GL_LINEAR_MIPMAP_LINEAR : linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(t, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    const GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(t, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(t, GL_TEXTURE_WRAP_T, wrap);
    if (t == GL_TEXTURE_3D) glTexParameteri(t, GL_TEXTURE_WRAP_R, wrap);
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
GLuint tex2D(const TexSpec& s, int w, int h, const void* data, bool aniso) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GLint(s.internal), w, h, 0, s.format, s.type, data);
    if (s.mips) glGenerateMipmap(GL_TEXTURE_2D);
    texParams(GL_TEXTURE_2D, s.linear, s.mips, s.repeat, aniso);
    return t;
}
GLuint texLayers(GLenum target, const TexSpec& s, int w, int h, int layers) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(target, t);
    int lv = 1;
    if (s.mips)
        while ((std::max(w, h) >> lv) > 0) lv++;
    for (int l = 0; l < lv; l++)
        glTexImage3D(target, l, GLint(s.internal), std::max(1, w >> l), std::max(1, h >> l),
                     target == GL_TEXTURE_3D ? std::max(1, layers >> l) : layers, 0, s.format, s.type, nullptr);
    texParams(target, s.linear, s.mips, s.repeat);
    return t;
}
void bindTex(int unit, GLenum target, GLuint id) {
    glActiveTexture(GLenum(GL_TEXTURE0 + unit));
    glBindTexture(target, id);
}

void Target::free() {
    for (GLuint& t : tex) {
        if (t) glDeleteTextures(1, &t);
        t = 0;
    }
    if (depth) glDeleteTextures(1, &depth);
    if (fb) glDeleteFramebuffers(1, &fb);
    depth = fb = 0;
    w = h = 0;
}
bool Target::size(int W, int H, const TexSpec& a, const TexSpec* b, GLuint depthTex, bool ownDepth, const TexSpec* c) {
    W = std::max(1, W);
    H = std::max(1, H);
    if (fb && W == w && H == h) return false;
    free();
    w = W;
    h = H;
    glActiveTexture(GL_TEXTURE0);
    glGenFramebuffers(1, &fb);
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    tex[0] = tex2D(a, W, H);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[0], 0);
    if (b) {
        tex[1] = tex2D(*b, W, H);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, tex[1], 0);
    }
    if (c) {
        tex[2] = tex2D(*c, W, H);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, tex[2], 0);
    }
    if (ownDepth) depthTex = depth = tex2D(DEPTH, W, H);
    if (depthTex) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTex, 0);
    const GLenum bufs[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
    glDrawBuffers(c ? 3 : b ? 2 : 1, bufs);
    return true;
}
GLuint frameFor(GLuint tex, int level) {
    GLuint f;
    glGenFramebuffers(1, &f);
    glBindFramebuffer(GL_FRAMEBUFFER, f);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, level);
    return f;
}
bool gpuCheck(std::string& err) {
#ifdef __EMSCRIPTEN__
    const auto c = emscripten_webgl_get_current_context();
    const bool full = emscripten_webgl_enable_extension(c, "EXT_color_buffer_float"),
               half = emscripten_webgl_enable_extension(c, "EXT_color_buffer_half_float");
    if (!full && !half) {
        err = "This graphics card cannot draw into floating-point pictures.";
        return false;
    }
#endif
    Target t;
    t.size(4, 4, HDR);
    const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    t.free();
    if (!ok) err = "This graphics card cannot draw into floating-point pictures.";
    return ok;
}

}  // namespace vv
