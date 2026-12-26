#include "film.h"

#include <sstream>

namespace vv {

// One word at the start of each line, the rest are numbers; # begins a remark.
//   way    east north  east north ...          through these places, metres from the library
//   pace   seconds speed  seconds speed ...     metres a second
//   look   seconds heading pitch view           degrees; the view from top to bottom
//   lookat seconds east north height view       at a place, `height` metres above the ground there
//   time   1.1                                  the town moves that much faster than the film
//   shutter 0.5                                 share of the time between two pictures in which movement leaves a trace
//   part   seconds seconds                      draws only the pictures from here to there
bool Route::read(const std::string& text, std::string& err) {
    std::istringstream in(text);
    std::string row;
    std::vector<vec2> places;
    while (std::getline(in, row)) {
        if (const size_t n = row.find('#'); n != std::string::npos) row.resize(n);
        std::istringstream s(row);
        std::string word;
        if (!(s >> word)) continue;
        std::vector<float> q;
        for (float v; s >> v;) q.push_back(v);
        if (word == "way")
            for (size_t k = 0; k + 1 < q.size(); k += 2) places.push_back({q[k], q[k + 1]});
        else if (word == "pace")
            for (size_t k = 0; k + 1 < q.size(); k += 2) pace.push_back({q[k], q[k + 1]});
        else if (word == "look" && q.size() == 4)
            looks.push_back({q[0], false, {}, 0, q[1] * PI / 180, q[2] * PI / 180, q[3]});
        else if (word == "lookat" && q.size() == 5) looks.push_back({q[0], true, {q[1], q[2]}, q[3], 0, 0, q[4]});
        else if (word == "time" && q.size() == 1) step = q[0];
        else if (word == "shutter" && q.size() == 1) shutter = q[0];
        else if (word == "part" && q.size() == 2) part = {q[0], q[1]};
        else {
            err = "cannot read this line of the route: " + row;
            return false;
        }
    }
    if (places.size() < 2 || pace.size() < 2 || looks.empty()) {
        err = "a route needs a way, a pace and at least one look";
        return false;
    }
    // round the corners: a curve through all places whose bends follow the distances between them
    for (size_t i = 0; i + 1 < places.size(); i++) {
        const vec2 b = places[i], c = places[i + 1], a = i ? places[i - 1] : b * 2 - c,
                   d = i + 2 < places.size() ? places[i + 2] : c * 2 - b;
        const float u = std::sqrt(std::max(length(b - a), .01f)), v = std::sqrt(std::max(length(c - b), .01f)),
                    w = std::sqrt(std::max(length(d - c), .01f));
        const vec2 m = ((b - a) / u - (c - a) / (u + v) + (c - b) / v) * v,
                   n = ((c - b) / v - (d - b) / (v + w) + (d - c) / w) * v;
        const int steps = std::max(2, int(length(c - b) / .05f));
        for (int k = i ? 1 : 0; k <= steps; k++) {
            const float t = float(k) / float(steps), t2 = t * t, t3 = t2 * t;
            line.push_back(b * (2 * t3 - 3 * t2 + 1) + m * (t3 - 2 * t2 + t) + c * (3 * t2 - 2 * t3) + n * (t3 - t2));
        }
    }
    along.push_back(0);
    for (size_t k = 1; k < line.size(); k++) along.push_back(along.back() + length(line[k] - line[k - 1]));
    return true;
}

float Route::gone(float t) const {
    float s = 0;
    for (size_t k = 0; k + 1 < pace.size() && t > pace[k].t; k++) {
        const float T = pace[k + 1].t - pace[k].t, u = clampv((t - pace[k].t) / T, 0.f, 1.f), a = pace[k].v,
                    b = pace[k + 1].v;
        s += T * (a * u + (b - a) * (u * u * u - u * u * u * u / 2));  // the speed changes softly
    }
    return s;
}
vec2 Route::point(float s) const {
    const size_t k = size_t(std::upper_bound(along.begin(), along.end(), s) - along.begin());
    if (!k) return line.front();
    if (k >= along.size()) return line.back();
    return mix(line[k - 1], line[k], (s - along[k - 1]) / std::max(along[k] - along[k - 1], 1e-6f));
}

Route::Moment Route::at(float t, const std::function<float(vec2)>& height) const {
    Moment o;
    const float s = gone(t);
    o.p = point(s);
    o.speed = (gone(t + .02f) - gone(t - .02f)) / .04f;
    // Every look as an angle from here, then a soft curve from one to the next that never swings past them.
    const vec3 eye = toWorld(o.p, height(o.p) + 1.7f);
    std::vector<std::array<float, 4>> k;  // seconds, heading, pitch, view
    for (const Look& l : looks) {
        float yaw = l.yaw, pitch = l.pitch;
        if (l.place) {
            const vec3 d = toWorld(l.at, height(l.at) + l.up) - eye;
            yaw = std::atan2(d.x, -d.z);
            pitch = std::atan2(d.y, std::hypot(d.x, d.z));
        }
        if (!k.empty()) yaw = k.back()[1] + std::remainder(yaw - k.back()[1], 2 * PI);  // the short way round
        k.push_back({l.t, yaw, pitch, l.fov});
    }
    auto curve = [&](size_t c) {
        if (t <= k.front()[0]) return k.front()[c];
        if (t >= k.back()[0]) return k.back()[c];
        size_t i = 0;
        while (t > k[i + 1][0]) i++;
        auto slope = [&](size_t j) {  // of the curve at a look: none where it turns back
            if (!j || j + 1 == k.size()) return 0.f;
            const float h0 = k[j][0] - k[j - 1][0], h1 = k[j + 1][0] - k[j][0], d0 = (k[j][c] - k[j - 1][c]) / h0,
                        d1 = (k[j + 1][c] - k[j][c]) / h1;
            if (d0 * d1 <= 0) return 0.f;
            const float w0 = 2 * h1 + h0, w1 = h1 + 2 * h0;
            return (w0 + w1) / (w0 / d0 + w1 / d1);
        };
        const float h = k[i + 1][0] - k[i][0], u = (t - k[i][0]) / h, u2 = u * u, u3 = u2 * u;
        return k[i][c] * (2 * u3 - 3 * u2 + 1) + slope(i) * h * (u3 - 2 * u2 + u) + k[i + 1][c] * (3 * u2 - 2 * u3) +
               slope(i + 1) * h * (u3 - u2);
    };
    o.yaw = curve(1);
    o.pitch = curve(2);
    o.fov = curve(3);
    return o;
}

}  // namespace vv
