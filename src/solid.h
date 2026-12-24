// What stands in the way: walls, fences, trees, posts, parked cars. Everything that reaches somewhere between the shins
// and the head of a person is laid out on a fine grid, taken from the very shapes that are drawn.
#pragma once
#include "mesh.h"
#include "outline.h"

namespace vv {

class World;

class Solid {
public:
    void build(const World& w);
    bool at(vec2 p) const;
    bool room(vec2 p, float r) const;  // for a round body
    // From a towards b; where something is in the way the body slides along it.
    vec2 slide(vec2 a, vec2 b, float r) const;
    vec2 nearest(vec2 p, float r, float within) const;  // the closest place with room; p itself if there is none
    float roof(vec2 p) const;                           // height of what is built there, -1e9 where nothing is
    float stair(vec2 p) const;  // height of a stair or a low slab above the ground there, else -1e9
    Outline lines;              // the same obstacles for whoever looks through the camera, see onfoot.h

private:
    static constexpr float CELL = .2f;
    static constexpr int N = 640, SIDE = 32 * N, ROOF = 128;  // cells along a square of 128 m
    std::vector<std::vector<uint64_t>> bits;
    std::vector<std::vector<float>> tops;  // a value for every metre
    struct Tread {
        uint32_t k;  // number of the cell
        float y;
    };
    std::vector<Tread> stairs;    // by number
    std::vector<uint8_t> blocks;  // 1 where any are, for squares of 4 m
    const World* world = nullptr;
    static constexpr float LEDGE = .46f;  // nobody climbs or falls farther than this in one step
    float floor(const World& w, vec2 p) const;
    void climb(const World& w, const Mesh& m);
    bool clear(vec2& q, float r) const;
    void set(vec2 p);
    uint32_t row(int i, int j, int n) const;
    void lay(const World& w, const Mesh& m, bool roofs);
    static int cell(float v);
};

}  // namespace vv
