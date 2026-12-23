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
}  // namespace vv
