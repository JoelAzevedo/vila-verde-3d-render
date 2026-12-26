// What stands in the way: walls, fences, trees, posts, parked cars. Everything that reaches somewhere between the shins
// and the head of a person is laid out on a fine grid, taken from the very shapes that are drawn. The model is far too
// large to do that everywhere: each square of 128 m is worked out when somebody comes near.
#pragma once
#include "crew.h"
#include "mesh.h"
#include "outline.h"

namespace vv {

class World;

class Solid {
public:
    void open(const World& w);                // a new model: nothing of it is worked out yet
    void prepare(vec2 p, float reach) const;  // works out all squares within `reach` of a place
    Chore next(vec2 p, float reach) const;    // the nearest that is missing there, for somebody who has time
    bool collect() const;                     // takes in what they have finished
    bool ready(vec2 p, float reach) const;    // nothing is missing there
    bool at(vec2 p) const;
    bool room(vec2 p, float r) const;  // for a round body
    // From a towards b; where something is in the way the body slides along it.
    vec2 slide(vec2 a, vec2 b, float r) const;
    vec2 nearest(vec2 p, float r, float within) const;  // the closest place with room; p itself if there is none
    float roof(vec2 p) const;                           // height of what is built there, -1e9 where nothing is
    float stair(vec2 p) const;           // height of a stair or a low slab above the ground there, else -1e9
    const Outline& lines(vec2 p) const;  // the same obstacles for whoever looks through the camera, see onfoot.h

private:
    static constexpr float CELL = .2f;
    static constexpr int NCH_ = LIGHT ? 8 : 44;                 // as NCH in world.h
    static constexpr int N = 640, SIDE = NCH_ * N, ROOF = 128;  // cells along a square of 128 m
    struct Tread {
        uint32_t k;  // number of the cell
        float y;
    };
    struct Ward {  // one square
        std::vector<uint64_t> bits = std::vector<uint64_t>(size_t(N) * N / 64, 0);
        std::vector<float> tops;      // a value for every metre
        std::vector<Tread> stairs;    // by number
        std::vector<uint8_t> blocks;  // 1 where any are, for squares of 4 m
        Outline lines;                // a few metres farther than the square
    };
    struct Kind {  // the places that something covers which is repeated all over the model
        std::vector<vec2> spots;
        std::vector<Ring> shape;                      // of what is too high to jump on
        std::vector<std::pair<vec2, float>> surface;  // of all else: places and their height
    };
    struct Maker;
    const World* world = nullptr;
    mutable std::vector<std::unique_ptr<Ward>> wards;
    mutable std::vector<uint8_t> asked;  // somebody is at it
    mutable Tray<std::pair<int, std::unique_ptr<Ward>>> tray;
    std::vector<Kind> kinds;
    std::vector<int> missing(vec2 p, float reach) const;  // the nearest first
    static constexpr float LEDGE = .46f;                  // nobody climbs or falls farther than this in one step
    const Ward* ward(int i, int j) const;                 // that holds a cell; made now if it has to be
    bool clear(vec2& q, float r) const;
    uint32_t row(int i, int j, int n) const;
    static int cell(float v);
    static vec2 middle(int i, int j);  // of a cell
};

}  // namespace vv
