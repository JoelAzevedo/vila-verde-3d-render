// Thin wrappers over OpenGL: shader programs, textures and off-screen pictures.
#pragma once
#include "gl.h"
#include "mesh.h"

namespace vv {

class Program {
public:
    GLuint id = 0;
    std::string name;
    explicit Program(const char* n) : name(n) {}
    // Compiles in the background. `defs` are #define lines that select a variant of the same source.
    void start(const std::string& vs, const std::string& fs, const std::string& defs = "");
    bool done() const;  // finish() will not have to wait
    bool finish(std::string& err);
    void use() const {
        if (!used) first();
        glUseProgram(id);
    }
    GLint loc(const char* n) const;
    void set(const char* n, int v) const { glUniform1i(loc(n), v); }
    void set(const char* n, float v) const { glUniform1f(loc(n), v); }
    void set(const char* n, vec2 v) const { glUniform2f(loc(n), v.x, v.y); }
    void set(const char* n, vec3 v) const { glUniform3f(loc(n), v.x, v.y, v.z); }
    void set(const char* n, vec4 v) const { glUniform4f(loc(n), v.x, v.y, v.z, v.w); }
    void set(const char* n, const mat4& m) const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, m.m); }

private:
    mutable bool used = false;
    void first() const;
    GLuint part[2] = {0, 0};
    mutable std::unordered_map<std::string, GLint> cache;
};

struct GpuMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei count = 0, glass = 0;  // corners; those of the glass stand behind the others
    uint64_t used = 0;
    size_t bytes = 0;
};
GpuMesh makeMesh(const Mesh& m);
GpuMesh makeMesh(MeshList& m);  // empties the list on the way
void freeMesh(GpuMesh& g);

struct TexSpec {
    GLenum internal, format, type;
    bool linear = true, mips = false, repeat = false;
};
constexpr TexSpec HDR{GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT}, RGBA8{GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE},
    MOVED{GL_RG16F, GL_RG, GL_HALF_FLOAT, false}, GREY8{GL_R8, GL_RED, GL_UNSIGNED_BYTE},
    DEPTH{GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, false};
void texParams(GLenum target, bool linear, bool mips, bool repeat, bool aniso = false);
GLuint tex2D(const TexSpec& s, int w, int h, const void* data = nullptr, bool aniso = false);
GLuint texLayers(GLenum target, const TexSpec& s, int w, int h, int layers);  // 2D array or 3D
void bindTex(int unit, GLenum target, GLuint id);

// A picture to draw into: up to three colour textures and a depth texture. Allocated again when the size changes.
struct Target {
    GLuint fb = 0, tex[3] = {0, 0, 0}, depth = 0;
    int w = 0, h = 0;
    bool size(int W, int H, const TexSpec& a, const TexSpec* b = nullptr, GLuint depthTex = 0, bool ownDepth = false,
              const TexSpec* c = nullptr);
    void bind() const {
        glBindFramebuffer(GL_FRAMEBUFFER, fb);
        glViewport(0, 0, w, h);
    }
    void free();
};
GLuint frameFor(GLuint tex, int level = 0);  // framebuffer object around one level of a 2D texture
bool gpuCheck(std::string& err);             // floating-point pictures are needed
// Tells the page around the program what begins now. It writes it down, to know where a phone has closed it; see
// web/index.html. The light edition also names every graphics program when it is used for the first time.
void note(const char* what);
// A browser hands shapes and pictures on to another process, and until that has taken them they are in the memory
// twice. In the light edition this waits for it.
void settle();

}  // namespace vv
