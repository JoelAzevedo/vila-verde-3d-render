// Walls with openings: shared by the generic building generator and the hand-modelled landmarks.
#pragma once
#include "world.h"

namespace vv {

enum class OK : uint8_t { Window, French, Door, Garage, Shop, Blind, Arch, Louvre, Stained, Void };
struct Open {
    float u0, u1, z0, z1;
    OK kind = OK::Window;
    bool arch = false;
    float shut = 0;
    uint32_t h = 0;
};
struct Trim {  // how openings are dressed
    Mat mat = M_GRANITE;
    Color col{190, 184, 174};
    float w = 0;
    float out = .03f;
    bool sill = true;
    float depth = .15f;
    Color reveal{235, 232, 225};
    Color frame{240, 240, 238};
    Color shutter{225, 225, 220};
    Color door{96, 62, 40};
    int glass = 0;
};
// Wall surface between z0 and z1 with rectangular (or round-headed) holes cut out of it.
void pierce(Mesh& m, const Wall& w, float z0, float z1, const std::vector<Open>& o, Mat mat, Color c);
// Fills a hole: reveals, glass or door leaf, stone frame and sill.
void dress(Mesh& m, const Wall& w, const Open& o, const Trim& t);
void balcony(Mesh& m, const Wall& w, float u0, float u1, float z, float depth, int style, Color slab, Color rail);
void railing(Mesh& m, vec3 a, vec3 b, float h, Color c);
void stripWall(const World& w, Mesh& m, vec2 a, vec2 b, float h, float thick, Mat mat, Color c, float below = .35f,
               bool cap = true);
void pediment(Mesh& m, const Wall& w, float u0, float u1, float z, float rise, float out, Mat mat, Color c, Color face);
void cross3(Mesh& m, vec2 p, vec2 along, float z, float h, Color c);

}  // namespace vv
