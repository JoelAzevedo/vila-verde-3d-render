// Cars that drive through the town. They keep to the right, follow the streets of the map, take turns at random at the
// junctions and slow down for bends and for one another. Only the surroundings of the camera are populated.
#pragma once
#include <array>
#include <map>

#include "world.h"

namespace vv {

class Traffic {
public:
    void build(const World& w);
    struct OnFoot {  // somebody on the road, or waiting beside a crossing: `wide` metres to each side count as in the
                     // way
        vec2 p;
        float wide;
    };
    struct Body {
        vec2 p, d;
        float v, half, wide;  // speed, half its length and width
        CarType type;
        int number;  // its place in `cars`
        float who;   // stays the same for as long as the car drives
    };
    // `still`: places the cars for a picture without moving time on.
    void step(const World& w, vec3 eye, float height, float hours, float dt, bool still,
              const std::vector<OnFoot>& people);
    std::array<std::vector<Mover>, CAR_TYPES> cars;
    std::vector<Body> bodies;

private:
    struct Link {
        int to, road;
        float side, limit;  // metres right of the middle of the street, metres per second
    };
    struct Car {
        std::vector<int> way;   // corners of the street graph still ahead; the first one lies behind
        std::vector<Link> via;  // via[k] leads from way[k] to way[k + 1]
        vec2 p, d;
        float v = 0, tint = 0, wait = 0, who = 0, spin = 0;  // the last: how far it has turned lately
        float roll = 0;                                      // of the wheels
        std::vector<Berth> path;                             // the ground it needs next
        struct Gate {
            float line, leave;  // metres to where it waits before a junction, and to where it has left it
        };
        std::vector<Gate> gates;
        float stop = 1e6f, most = 1e6f;  // it gives way: metres to go, metres per second
        CarType type = CAR_SMALL;
        bool on = false, behind = false, queued = false;  // stands behind another one, now and a moment ago
        Was was;
    };
    std::vector<std::vector<Link>> out;
    struct Patch {  // a square of 128 m
        std::vector<int> starts;
        int pieces = 0;  // stretches of street of about 8 m
    };
    std::vector<Patch> patches;
    std::vector<std::pair<int, const Patch*>> near;  // round the camera; the first: starts in this one and those before
    std::vector<float> span;                         // half the width of a junction, 0 where only one street goes on
    std::vector<Car> all;
    bool begun = false;
    struct Turn {
        size_t first;  // the car that goes first
        bool now;
    };
    std::map<std::pair<size_t, size_t>, Turn> turns;  // of two cars whose ways cross
    Rng g{2025};
    vec2 corner(const World& w, const Car& c, size_t k) const;
    bool extend(const World& w, Car& c);
    bool place(const World& w, Car& c, vec2 eye, float nearest, float farthest);
    void foresee(const World& w, Car& c) const;
    void settle(const World& w);
    void agree(const World& w, size_t a, size_t b);
    void drive(const World& w, Car& c, float dt, const std::vector<OnFoot>& people);
    static constexpr float STRIDE = 1.5f, GAP = 1.1f;  // metres; seconds that they keep behind one another
};

}  // namespace vv
