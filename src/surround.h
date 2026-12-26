// What stands around every point of the model, for soft light: how much sky houses, hills and trees leave open, and how
// much light the ground throws back. Computed on the graphics card from height maps of the generated town.
#pragma once
#include "gpu.h"
#include "world.h"

namespace vv {

class Surround {
public:
    // Each for the town and for the whole circle: 3D texture, ground height, reflected light (with smaller versions).
    GLuint seen = 0, ground = 0, bounce = 0;
    GLuint town = 0;  // height of houses and ground in the middle, half a metre a cell: for reflections

    void start();
    std::vector<Program*> programs() { return {&pSeen, &pBounce}; }
    // `size` is the edge of the maps in texels. tall and wide: height and radius of the tree models.
    void build(const World& w, const float* tall, const float* wide, int size);
    void light(vec3 sun, vec3 sunCol, vec3 skyE);  // new reflected light when the sun has moved

private:
    static constexpr int LAYERS = 2;
    Program pSeen{"what a spot sees"}, pBounce{"light of the ground"};
    GLuint top[LAYERS] = {}, height[LAYERS] = {}, albedo[LAYERS] = {}, fBounce[LAYERS] = {}, vEmpty = 0;
    int n = 1024;
    void maps(const World& w, int sheet, const float* tall, const float* wide, std::vector<float>& ground);
    vec3 last;
};

}  // namespace vv
