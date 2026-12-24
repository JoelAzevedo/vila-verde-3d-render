// Cars that drive through the town. They keep to the right, follow the streets of the map, take turns at random at the
// junctions and slow down for bends and for one another. Only the surroundings of the camera are populated.
#pragma once
#include <array>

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
        CarType type = CAR_SMALL;
        bool on = false;
        Was was;
    };
    std::vector<std::vector<Link>> out;
    std::vector<int> starts;
    int pieces = 0;  // stretches of street of about 8 m
    std::vector<Car> all;
    Rng g{2025};
    vec2 corner(const World& w, const Car& c, size_t k) const;
    bool extend(const World& w, Car& c);
    bool place(const World& w, Car& c, vec2 eye, float nearest, float farthest);
    void drive(const World& w, Car& c, float dt, const std::vector<OnFoot>& people);
};

}  // namespace vv
