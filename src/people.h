// The figures of the people in the streets and how they move, read from data/people.bin. tools/people makes that file.
#pragma once
#include "core.h"

namespace vv {

constexpr int FIGURES = 16, PEOPLE_BODIES = 8, PEOPLE_BONES = 23;
// Pictures of every movement. All but the last run in a circle; sitting ones have the seat 46 cm above the ground.
constexpr int MOVE_WALK = 0, WALK_N = 24, MOVE_STAND = 24, MOVE_TALK = 40, MOVE_SIT = 56, MOVE_CHAT = 72, IDLE_N = 16,
              MOVE_DRIVE = 88, MOVES = 89;

struct SkinVertex {  // 20 bytes
    int16_t p[3];    // 32767 stands for 2 m
    uint8_t region, shade;
    int8_t n[3], none;
    uint8_t bone[4], weight[4];
};
struct Figure {
    int body = 0;
    std::vector<SkinVertex> v[3];  // from close by, from some distance, from far away
    std::vector<uint16_t> i[3];
};
struct People {
    float height[PEOPLE_BODIES] = {}, stride[PEOPLE_BODIES] = {};  // metres; the second is covered in two steps
    std::vector<Figure> figures;
    std::vector<float> moves;  // by body and picture: a 3 x 4 matrix for every bone
    bool load(std::string& err);
};

// One of them as the graphics card gets it: feet, direction (0 looks south, turning to the east), two pictures of
// movements and how far to go from the first to the second, and a number that all colours follow from.
struct Shown {
    vec3 p;
    float yaw = 0, a = 0, b = 0, mix = 0, seed = 0;
    Was was;
};
inline float sizeOf(float seed) {  // nobody is quite as tall as the next one
    const float t = seed * 57.31f;
    return .96f + .075f * (t - std::floor(t));
}

}  // namespace vv
