// The way from the drawn scene to the screen: corner shadows, haze and sunbeams, blending of frames, glow, tone curve.
#pragma once
#include "gpu.h"
#include "sun.h"

namespace vv {

struct View {  // what one frame looks from and at
    vec3 eye, dir;
    mat4 plain, moved, inverse;  // view-projection as it is, shifted by a part of a pixel, and the inverse of that
    mat4 turn;                   // view rotation
    float tanX = 1, tanY = 1, near = .1f, far = 40000;
    float pixel = .001f;  // width of a pixel at a distance of one metre
};
struct PostSettings {
    int aoSlices = 2, aoSteps = 5, beams = 14, touch = 9;
    float exposure = 1, glow = .085f, sharpness = .14f, adapt = .4f;
    float haze = 1.f / 9000, hazeBase = 40, hazeThick = 220, hazeGlow = .4f;
    float shutter = 0;  // for films: how long it is open, as a share of the time between two pictures
};

class Post {
public:
    Target scene;     // light, facing and shares, depth
    int blended = 0;  // frames that make up the present picture
    // Straight from the scene to the screen, for phones: without corner shadows, sunbeams, blending of frames and glow.
    bool plain = false;

    void start();
    std::vector<Program*> programs() {
        if (plain) return {&pFinal};
        return {&pCorners, &pSoften, &pAir, &pBlend, &pDown, &pUp, &pEye, &pFinal};
    }
    vec2 shift(int frame) const;  // where in the pixel this frame looks, -.5 .. .5
    void open(int w, int h);      // binds the scene for drawing
    // Adds corner shadows and air; leaves the result bound, with the scene's depth, for see-through things.
    void light(const View& v, const PostSettings& s, const Sunlight& sun, GLuint shadow, const mat4* shadowMat,
               GLuint env, float frame);
    // Blends with earlier frames and writes the picture into `out`. `exact`: nothing moves, average for as long as
    // wanted.
    void finish(const View& v, const PostSettings& s, GLuint out, int w, int h, float dt, bool exact, float night,
                float frame);
    void show(const PostSettings& s, GLuint out, int w, int h, float night) const;  // all of it in a plain picture
    void forget() { blended = 0; }

private:
    static constexpr int LEVELS = 7;
    Program pCorners{"corner shadows"}, pSoften{"soften"}, pAir{"air"}, pBlend{"blend"}, pTrace{"trace"},
        pDown{"glow down"}, pUp{"glow up"}, pEye{"eye"}, pFinal{"last touch"};
    Target corners, soft, lit, past[2], glow[LEVELS], eye[2];
    GLuint vEmpty = 0;
    int turn = 0, eyeTurn = 0;
    mat4 before;
    vec3 beforeEye, beforeDir;
    void pass(const Program& p, const Target& t) const;
};

}  // namespace vv
