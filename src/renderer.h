#pragma once
#include "models.h"
#include "sun.h"
#include "text.h"

namespace vv {

struct Camera {
    vec3 eye{0, 120, 0};
    float yaw = 0, pitch = 0, fov = 62;
    vec3 dir() const { return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}; }
};  // yaw clockwise from north, radians
struct Env {
    int month = 6, day = 13;
    float hours = 10.6f;
    float clouds = .55f;
    bool streetNames = true, source = false;
};
struct Quality {
    int shadow = 2048, tex = 1024, impostor = 256;
    float detail = 230;
    float treeNear = 62, treeMid = 210;
    bool msaa = true;
    int grass = 220;
    static Quality light() {
        Quality q;
        q.shadow = 1024;
        q.tex = 512;
        q.impostor = 128;
        q.detail = 140;
        q.treeNear = 32;
        q.treeMid = 120;
        q.grass = 0;
        return q;
    }
};

class Program {
public:
    GLuint id = 0;
    void start(const char* vs, const char* fs, const std::string& defs, bool common);  // compiles in the background
    bool done() const;                                                                 // finish() will not have to wait
    bool finish(std::string& err);
    void use() const { glUseProgram(id); }
    GLint loc(const char* n) const;
    void set(const char* n, int v) const { glUniform1i(loc(n), v); }
    void set(const char* n, float v) const { glUniform1f(loc(n), v); }
    void set(const char* n, vec2 v) const { glUniform2f(loc(n), v.x, v.y); }
    void set(const char* n, vec3 v) const { glUniform3f(loc(n), v.x, v.y, v.z); }
    void set(const char* n, const mat4& m) const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, m.m); }

private:
    GLuint part[2] = {0, 0};
    mutable std::unordered_map<std::string, GLint> cache;
};
struct GpuMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLsizei count = 0;
    uint64_t used = 0;
};

class Renderer {
public:
    Quality q;
    Text text;
    Ui ui;
    int drawn = 0;
    size_t trisDrawn = 0;
    bool init(std::string& err);
    // Shaders compile in the background while the town is generated.
    bool startPrograms();                  // hands over a few per call, true while there are more
    int finishPrograms(std::string& err);  // 1 while some still compile, 0 when all are ready, -1 on an error
    bool textureStep();                    // makes one texture per call, true while there is more to do
    void upload(World& w);                 // moves the generated town to the GPU and frees the CPU copies
    void draw(const World& w, const Camera& c, const Env& e, int W, int H, float time, bool finishDetail);
    void flushUi(int W, int H);
    mat4 viewProj;
    SunInfo sun;
    Light light;

private:
    Program pObj, pObjI, pTer, pImp, pSha, pShaI, pShaImp, pSky, pWire, pGlow, pGtxt, pUi, pBake, pGrass;
    GLuint tAlb = 0, tNrm = 0, tLeaf = 0, tNoise = 0, tAux = 0, tGround = 0, tClass = 0, tMini = 0, tImpA = 0,
           tImpN = 0, tShadow = 0, tHgt = 0, fShadow = 0, vEmpty = 0;
    int texStep = 0, progStart = 0, progDone = 0;
    vec3 texAvg[TEX_LAYERS];
    GpuMesh gTer, gSurf, gStat, gWater, gWire, gText, gUi;
    GLuint bInst = 0;
    struct Prop {
        GpuMesh lod[2];
        vec2 box;
    };
    Prop props[I_COUNT];
    std::unordered_map<int, GpuMesh> detail;
    uint64_t frame = 0;
    mat4 shM[3];
    vec3 shSplit, shTexel;
    void common(const Program& p, const Camera& c, const Env& e, float time) const;
    void bindTextures() const;
    void bakeImpostors();
    struct Planes {
        vec4 p[6];
        bool sees(vec3 lo, vec3 hi, bool skipNear = false) const;
    };
    static Planes planesOf(const mat4& m);
    void instances(const World& w, const Program& p, const std::vector<int>& vis, vec3 eye, bool shadow, float maxDist);
    void impostors(const World& w, const Program& p, const std::vector<int>& vis, vec3 eye, float from);
    void shadows(const World& w, const Camera& c, float aspect, float ground);
    void updateDetail(const World& w, vec3 eye, float ground, bool all);
};

}  // namespace vv
