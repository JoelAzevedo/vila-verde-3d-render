#include "sun.h"
namespace vv {
static int dow(int y, int m, int d) {
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y--;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}
static int lastSunday(int y, int m) { return 31 - dow(y, m, 31); }
SunInfo sunAt(int mo, int d, float clock, double lat, double lon, int y) {
    SunInfo s;
    int a = lastSunday(y, 3), b = lastSunday(y, 10);
    s.summerTime = (mo > 3 && mo < 10) || (mo == 3 && d >= a) || (mo == 10 && d < b);
    double ut = clock - (s.summerTime ? 1 : 0);
    static const int cum[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    const double R = 3.14159265358979 / 180;
    double n = cum[mo - 1] + d, g = 2 * 3.14159265358979 / 365 * (n - 1 + (ut - 12) / 24);
    double eqt = 229.18 * (.000075 + .001868 * std::cos(g) - .032077 * std::sin(g) - .014615 * std::cos(2 * g) -
                           .040849 * std::sin(2 * g)),
           dec = .006918 - .399912 * std::cos(g) + .070257 * std::sin(g) - .006758 * std::cos(2 * g) +
                 .000907 * std::sin(2 * g) - .002697 * std::cos(3 * g) + .00148 * std::sin(3 * g);
    double ha = ((ut * 60 + eqt + 4 * lon) / 4 - 180) * R, la = lat * R,
           el = std::asin(std::sin(la) * std::sin(dec) + std::cos(la) * std::cos(dec) * std::cos(ha)),
           E = -std::cos(dec) * std::sin(ha),
           N = std::sin(dec) * std::cos(la) - std::cos(dec) * std::sin(la) * std::cos(ha);
    double deg = el / R, ref = deg > -1 ? .0167 / std::tan((deg + 10.3 / (deg + 5.11)) * R) * 1. : 0;
    el += ref * R;
    s.elevation = float(el / R);
    double az = std::atan2(E, N);
    s.azimuth = float(az / R);
    if (s.azimuth < 0) s.azimuth += 360;
    s.dir = {float(std::cos(el) * std::sin(az)), float(std::sin(el)), float(-std::cos(el) * std::cos(az))};
    return s;
}
void riseSet(int mo, int d, double lat, double lon, float& r, float& s) {
    r = 6;
    s = 18;
    float prev = sunAt(mo, d, 0, lat, lon).elevation;
    for (int k = 1; k <= 24 * 12; k++) {
        float h = k / 12.f, e = sunAt(mo, d, h, lat, lon).elevation;
        if (prev < -.83f && e >= -.83f) r = h;
        if (prev >= -.83f && e < -.83f) s = h;
        prev = e;
    }
}
Light lightFor(float e) {
    struct K {
        float e;
        vec3 z, h, s;
        float x;
    };
    static const K k[] = {{-18, {.0022f, .0034f, .009f}, {.006f, .008f, .016f}, {0, 0, 0}, 2.3f},
                          {-9, {.007f, .014f, .042f}, {.05f, .044f, .07f}, {0, 0, 0}, 1.9f},
                          {-4, {.035f, .07f, .17f}, {.36f, .19f, .16f}, {0, 0, 0}, 1.35f},
                          {0, {.085f, .16f, .34f}, {.78f, .4f, .22f}, {.7f, .24f, .07f}, 1.08f},
                          {4, {.11f, .22f, .46f}, {.86f, .54f, .33f}, {2.1f, 1.02f, .42f}, .95f},
                          {12, {.125f, .27f, .58f}, {.8f, .7f, .58f}, {3.3f, 2.2f, 1.3f}, .86f},
                          {25, {.12f, .285f, .64f}, {.62f, .72f, .82f}, {3.8f, 3.05f, 2.25f}, .8f},
                          {50, {.1f, .27f, .66f}, {.5f, .66f, .84f}, {4.f, 3.5f, 2.95f}, .76f},
                          {90, {.09f, .25f, .64f}, {.46f, .63f, .84f}, {4.05f, 3.6f, 3.1f}, .75f}};
    int i = 0;
    const int N = int(sizeof k / sizeof *k);
    while (i + 2 < N && e > k[i + 1].e) i++;
    float t = clampv((e - k[i].e) / (k[i + 1].e - k[i].e), 0.f, 1.f);
    Light l;
    l.zenith = mix(k[i].z, k[i + 1].z, t);
    l.horizon = mix(k[i].h, k[i + 1].h, t);
    l.sun = mix(k[i].s, k[i + 1].s, t);
    l.exposure = lerp(k[i].x, k[i + 1].x, t);
    l.ambSky = (l.zenith * 1.05f + l.horizon * .55f) * 1.02f;
    float g = dot(l.ambSky, vec3(.3f, .5f, .2f));
    l.ambSky = mix(l.ambSky, vec3(g, g, g) * vec3(1.02f, 1, .98f), .32f) * 1.26f;
    float up = std::sin(std::max(0.f, e) * PI / 180);
    l.ambGround = (l.horizon * .16f + l.sun * (up * .115f)) * vec3(1, .93f, .78f) + l.zenith * .12f;
    l.night = 1 - smoothst(-5.5f, 1.5f, e);
    float b = lerp(1.1f, 1.75f, smoothst(-6, 14, e));
    l.zenith = l.zenith * b;
    l.horizon = l.horizon * b;
    return l;
}
}  // namespace vv
