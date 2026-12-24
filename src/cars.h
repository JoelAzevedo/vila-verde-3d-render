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

}  // namespace vv
