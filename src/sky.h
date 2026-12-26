// The sky on the graphics card: volumetric clouds, what surfaces mirror, cloud shadows and the background.
#pragma once
#include "air.h"
#include "gpu.h"

namespace vv {

class Sky {
public:
    Air air;
    vec3 sunDir;
    float clouds = 0, night = 0;
    GLuint env = 0, shadow = 0;  // light map (with smaller versions) and cloud shadows

    void configure(int panoWidth, int panoHeight, int steps) { pw = panoWidth, ph = panoHeight, marches = steps; }
    void share(GLuint noiseTexture) { noise = noiseTexture; }
    bool bare = false;  // no clouds at all, for phones that cannot stand them
    void start();       // begins to compile
    std::vector<Program*> programs() {
        if (bare) return {&pEnv, &pSky};
        return {&pCloud, &pEnv, &pShade, &pSky};
    }
    bool prepare();  // makes the noise in slices, true while there is more to do
    void update(vec3 sun, float cloudiness, float nightness, float time, bool atOnce);
    void draw(const mat4& inverseViewProjection) const;  // background, into the bound picture

private:
    Program pCloud{"clouds"}, pEnv{"light of the sky"}, pShade{"shadows of clouds"}, pSky{"sky"};
    GLuint vol = 0, lut = 0, noise = 0, pano[3] = {0, 0, 0}, fPano[3] = {0, 0, 0}, fEnv = 0, fShade = 0, vEmpty = 0;
    int pw = 3072, ph = 640, marches = 64, slice = 0, cycle = 96, made = 0;
    int was = 0, now = 1, next = 2;  // panoramas: the one that fades out, the one that fades in, the one being drawn
    bool settled = false;            // nothing to fade between
    vec3 lutSun, cloudSun;
    float lutClouds = -1, cloudClouds = -1, time = 0;
    std::vector<uint8_t> voxels;
    void uniforms(const Program& p) const;
    void refresh(int from, int to);  // rows of the panorama that is being drawn
    void turn();                     // it is finished: show it
};

}  // namespace vv
