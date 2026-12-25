// The cars of the town: everyday types without a make, worked out from a few curves each.
#pragma once
#include "mesh.h"

namespace vv {

enum CarType {
    CAR_CITY,      // very small, three doors
    CAR_SMALL,     // small hatchback, five doors
    CAR_COMPACT,   // the size above
    CAR_NINETIES,  // small and angular, with black bumpers
    CAR_SALOON,
    CAR_ESTATE,
    CAR_SUV,
    CAR_FAMILY,  // tall, half car and half van
    CAR_VAN,
    CAR_PICKUP,
    CAR_COACH,
    CAR_TYPES
};

struct CarMesh {
    Mesh body, glass;  // glass is see-through and is drawn last; only the closest model has any
};
// lod 0 for close by, 1 from some 30 m, 2 far away, 3 when it is only a few dots high. x points forward, y up, z to the
// right, the ground is at y = 0.
CarMesh carMesh(CarType type, int lod);

struct CarFacts {
    float length, width;
    float front, rear, radius;  // axles and wheels, for the wheels to turn
    vec3 head, tail;            // lamps on the right-hand side
    vec3 seat;                  // the hips of whoever drives
};
const CarFacts& carFacts(CarType type);

struct CarChoice {
    CarType type;
    float tint;  // which of the sixteen colours of the shader
};
CarChoice anyCar(Rng& g, bool parked);

// The ground a parked car covers.
struct Berth {
    vec2 c, u;   // its middle, and where it points
    float l, w;  // half of its length and width
    vec2 in(vec2 p) const { return {dot(p - c, u), cross(u, p - c)}; }
    bool meets(const Berth& o, float room) const;      // closer than `room` to another one
    bool crosses(vec2 a, vec2 b, float room) const;    // ... or to a line
    bool stands(const std::vector<vec2>& ring) const;  // on a piece of ground, wholly or in part
};
Berth berthOf(CarType type, vec2 p, float yaw);

}  // namespace vv
