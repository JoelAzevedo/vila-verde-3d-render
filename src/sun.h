// True sun position over Vila Verde for any date and clock time (NOAA solar equations).
#pragma once
#include "core.h"
namespace vv {
struct SunInfo {
    float elevation = 0, azimuth = 0;
    vec3 dir{0, 1, 0};
    bool summerTime = false;
};  // degrees; azimuth clockwise from north
SunInfo sunAt(int month, int day, float clockHours, double lat, double lon, int year = 2026);
void riseSet(int month, int day, double lat, double lon, float& rise, float& set);
struct Sunlight {  // direction towards the sun, and its light on a surface facing it, divided by pi
    vec3 dir, colour;
};
}  // namespace vv
