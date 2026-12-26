#pragma once
#include <chrono>

#include "models.h"
#include "post.h"
#include "sky.h"
#include "sun.h"
#include "surround.h"
#include "text.h"
#include "walkers.h"

namespace vv {

struct Camera {
    vec3 eye{0, 120, 0};
    float yaw = 0, pitch = 0, fov = 62;
    vec3 dir() const { return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}; }
};  // yaw clockwise from north, radians
struct Env {
    int month = 6, day = 13;
    float hours = 10.6f;
    float clouds = .42f;
    bool streetNames = true, source = false, traffic = true;
    bool onFoot = false;  // the camera walks: people and cars take care of it
};
struct Quality {
    int shadow = 2048, tex = 1024, impostor = 256;
    float detail = 230;                                  // metres within which buildings are drawn with real windows
    float treeClose = 20, treeNear = 62, treeMid = 200;  // where simpler models of a tree take over
    float carClose = 18, carNear = 62, carMid = 130;     // and of a car
    float folkClose = 10, folkNear = 38, crowd = 1;      // and of a person; how many people there are
    bool grass = true, soft = true, relief = true, probe = true;
    int skyW = 3072, skyH = 640, skySteps = 64, seen = 1024;
    PostSettings post;
    int level = 1;  // 0 modest hardware, 1 usual, 2 fast graphics cards
    // What a phone that closed the page gets the next time: 1 a plain picture, straight from the scene to the screen;
    // 2 also without shadows, clouds, people and close-up trees.
    int spare = 0;
    static Quality ultra() {
        Quality q;
        q.level = 2;
        q.shadow = 3072;
        q.impostor = 384;
        q.detail = 340;
        q.treeClose = 38;
        q.treeNear = 125;
        q.treeMid = 340;
        q.carClose = 32;
        q.carNear = 120;
        q.carMid = 220;
        q.folkClose = 18;
        q.folkNear = 70;
        q.crowd = 1.25f;
        q.skyW = 4096;
        q.skyH = 832;
        q.skySteps = 80;
        q.post.aoSlices = 3;
        q.post.aoSteps = 6;
        q.post.beams = 20;
        q.post.touch = 14;
        return q;
    }
    static int suits(const std::string& gpu);  // the level for a graphics card, by the name that OpenGL gives
    static Quality of(int level) {             // below 0: how much is spared
        Quality q = level < 1 ? light() : level > 1 ? ultra() : Quality();
        q.spare = std::max(0, -level);
        if (q.spare > 1) {
            q.crowd = q.detail = q.treeNear = q.treeMid = 0;
            q.shadow = 64;
            q.skySteps = 6;
        }
        if (LIGHT) {  // phones close a page that takes too much memory
            q.tex = 256;
            q.detail = std::min(q.detail, 60.f);
            q.carClose = 0;
            q.seen = 256;
            q.shadow = std::min(q.shadow, 768);
            q.skyW = std::min(q.skyW, 1024);
        }
        return q;
    }
    static Quality light() {
        Quality q;
        q.level = 0;
        q.shadow = 1024;
        q.tex = 512;
        q.impostor = 128;
        q.detail = 140;
        q.treeClose = 0;
        q.treeNear = 28;
        q.treeMid = 110;
        q.carClose = 7;
        q.carNear = 34;
        q.carMid = 75;
        q.folkClose = 5;
        q.folkNear = 18;
        q.crowd = .6f;
        q.grass = q.soft = q.relief = q.probe = false;
        q.skyW = 1280;
        q.skyH = 256;
        q.skySteps = 36;
        q.seen = 512;
        q.post.aoSlices = 1;
        q.post.aoSteps = 4;
        q.post.beams = 0;
        q.post.touch = 5;
        return q;
    }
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
    size_t programsLeft() const { return waiting.size(); }
    float programsDone() const {
        return progStart > 7 ? 1 - float(waiting.size()) / float(std::max<size_t>(started, 1)) : 0;
    }
    bool textureStep();                // makes one texture per call, true while there is more to do
    void upload(World& w);             // moves the generated town to the GPU and frees the CPU copies
    bool uploadPart(World& w, int k);  // the same piece by piece, false after the last one
    // In a page the first pictures come in parts, with a few more of the graphics programs in each: a phone does not
    // stand all of them at once.
    int warm = 99;
    bool warming() const { return warm < 8; }
    // Parts of that, which can go ahead of the rest as soon as they are made.
    void takeSurfaces(World& w);
    void takeTown(World& w);
    // Close-up geometry is made ahead of whoever moves about: at once round the place where all begins, then piece by
    // piece by somebody who has time.
    size_t prepare(const World& w, vec3 eye);  // tells how many bytes that are
    Chore next(const World& w, vec3 eye);
    Chore nextWay(const World& w, vec3 eye) { return walkers.next(w, eye); }
    float sharp = 1;         // share of the resolution of the window that is drawn, less on slow machines
    float cardMs = 0;        // how long the graphics card works on a picture, 0 where it does not tell
    void watch(bool begin);  // stands round everything that is drawn for a picture
    // The same for each part of the work, only while somebody looks at the numbers.
    enum Part { P_SHADOWS, P_MIRROR, P_HOUSES, P_THINGS, P_GRASS, P_GROUND, P_SKY, P_AIR, P_FINISH, PARTS };
    bool perPart = false;
    float partMs[PARTS] = {};
    // `offline`: nothing moves between calls, everything is finished at once and the frames are averaged.
    void draw(const World& w, const Camera& c, const Env& e, int outW, int outH, float time, float dt, bool offline);
    // The same without a picture: only what drives and walks goes on.
    void pass(const World& w, const Camera& c, const Env& e, float time, float dt);
    bool patient = false;  // no picture before all close-up detail that it shows is made
    void flushUi(int W, int H);
    void restart() {  // the next picture has nothing in common with the last one
        post.forget();
        anew = true;
    }
    vec2 around(vec2 p, float r) const;  // moves somebody on foot out of the way of cars and people
    mat4 viewProj;
    SunInfo sun;
    People people;

private:
    bool anew = false;  // the whole sky is due in one frame, instead of row by row
    Program pObj{"walls"}, pObjI{"trees and things"}, pTer{"land"}, pImp{"far trees"}, pSha{"shadows of walls"},
        pShaI{"shadows of things"}, pShaImp{"shadows of trees"}, pWire{"wires"}, pGlow{"lamps"}, pGtxt{"street names"},
        pUi{"letters"}, pBake{"tree pictures"}, pGrass{"grass"}, pSign{"signs"}, pObjP{"mirrored walls"},
        pTerP{"mirrored land"}, pImpP{"mirrored trees"}, pPane{"car windows"}, pRail{"glass"}, pFolk{"walkers"},
        pFolkDark{"shadows of walkers"};
    std::vector<Program*> waiting;
    size_t started = 0;              // programs in all
    const Program* asked = nullptr;  // the one that was asked last whether it is ready, and since when
    std::chrono::steady_clock::time_point askedFrom;
    GLuint tAlb = 0, tNrm = 0, tLeaf = 0, tLeafN = 0, tLamps = 0, tFar = 0, tNoise = 0, tAux = 0, tGround = 0,
           tClass = 0, tMini[2] = {}, tImpA = 0, tImpN = 0, tShadow = 0, tHgt = 0, tCube = 0, fShadow = 0, fCube = 0,
           dCube = 0, vEmpty = 0, plainRead = 0;
    int texStep = 0, progStart = 0;
    vec3 texAvg[TEX_LAYERS];
    GpuMesh gTer, gSurf, gStat, gWater, gWire, gText, gSign, gUi;
    GLsizei boards = 0;  // corners of gSign that belong to names on boards, which come first
    GLuint bInst = 0, bPick = 0, bTile = 0;
    std::vector<std::vector<uint8_t>>
        turf[SHEET_COUNT];  // where grass grows on each sheet, in squares of 1, 2, 4 and 8 cells
    struct Prop {
        GpuMesh lod[4], glass;  // glass: windows of the closest model of a car
        vec2 box;
        float tall = 0, wide = 0;
    };
    Prop props[I_COUNT];
    std::unordered_map<int, GpuMesh> detail;  // close-up geometry that is drawn now
    std::unordered_map<int, GpuMesh> made;  // all that is on the card: what lies behind the viewer may be needed again
    size_t madeBytes = 0;
    std::vector<uint8_t> ordered;  // somebody is making it
    Tray<std::pair<int, Mesh>> tray;
    void keep(int chunk, Mesh& m);
    std::vector<std::pair<float, int>> around(const World& w, vec3 eye, float reach) const;  // nearest first
    GLuint bFar = 0;  // the trees of every chunk again, for those that are drawn as pictures
    std::vector<Range> farTrees;
    Traffic traffic;
    GLuint bMove = 0;
    Range moved[CAR_TYPES][4],
        shade[CAR_TYPES];  // of bMove: cars in the picture at each level, and those that throw shadows
    Walkers walkers;
    GLuint bFolk = 0, tMoves = 0;
    GpuMesh folk[FIGURES][3];
    Range shown[2][FIGURES][3];  // of bFolk: for the picture, and for the shadows
    uint64_t frame = 0;
    GLuint clocks[4][PARTS] = {};
    uint32_t waits[4] = {0, 0, 0, 0};  // the parts of each picture whose time is not known yet
    int clock = 0, canTell = -1, running = -1;
    std::vector<float> lately;  // the last times of the whole picture
    void placeThings(const World& w);
    void placePeople();
    void writeNames(World& w);
    void layGround(World& w);
    void farCountry(World& w);
    void part(Part p);  // what is drawn from here on belongs to it

    Post post;
    Sky sky;
    Surround surround;
    Sunlight light;
    float night = 0;
    std::vector<vec4> beamAt, beamTo;  // head lamps of the cars nearby: place and strength, direction
    mat4 was;                          // the view of the picture before, and its time
    float timeWas = 0;
    // Shadows in four squares around the camera, each about four times as wide as the one before. They are kept and
    // only drawn again when the camera has moved a part of their width, or the sun has moved.
    struct Square {
        float radius = 0;
        vec3 centre, sun;
        uint64_t stamp = 0;
    };
    Square squares[4];
    mat4 shM[5];       // the last one belongs to the cars that drive around, drawn anew for every frame
    float moving = 0;  // 1 while that one is in use
    float shTexel[4] = {1, 1, 1, 1};
    // Mirror picture of the surroundings, one side of a cube per frame.
    int cubeSide = 0, cubeDone = 0;
    vec3 cubeEye, cubeSun;

    void common(const Program& p, const mat4& vp, vec3 eye, const Env& e, float time, float number) const;
    void bindTextures() const;
    void bakeImpostors();
    void placeLamps(const World& w);
    struct Planes {
        vec4 p[6];
        float len[6];
        bool sees(vec3 lo, vec3 hi, bool skipNear = false) const;
        bool holds(vec3 c, float r, bool skipNear = false) const;  // a ball that reaches into the picture
    };
    static Planes planesOf(const mat4& m);
    // The standing things that a picture needs, sorted one by one by how closely they are looked at. What is out of
    // sight is left out, so that the graphics card does not work through leaves that nobody sees.
    struct Picked {
        Range lod[I_COUNT][4];   // the last one: the simplest cars
        Range near;              // pictures of trees, one by one
        std::vector<Range> far;  // and of all trees of a place, in bFar
    } picked;
    enum class For { Picture, Shadow, Mirror };
    void pick(const World& w, const std::vector<int>& vis, const Planes& pl, vec3 eye, For use, float far);
    void instances(const Program& p, bool shadow);
    void impostors(const Program& p);
    void lawn(const World& w, const Camera& c, const Planes& pl, const View& v, float height);
    void shadows(const World& w, const Camera& c, float ground, bool all);
    void drivers(const World& w, const Camera& c, const Env& e, float ground, float height, float time, float dt,
                 bool still);
    void crowd(const Camera& c, vec3 shadowAt, float shadowReach);
    void person(const Program& p, bool shadow);
    void movers(const Program& p, bool shadow);
    void panes(const World& w, const Camera& c, const Env& e, const View& v, float time);
    void mirror(const World& w, const Camera& c, const Env& e, float time, bool all);
    void updateDetail(const World& w, vec3 eye, float ground, bool all);
    void solid(const World& w, const Camera& c, const Env& e, const View& v, float time, float height, float number);
    void veils(const World& w, const Camera& c, const Env& e, const View& v, int H, float time, float height);
};

}  // namespace vv
