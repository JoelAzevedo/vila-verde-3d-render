// A walk that is written down: where it goes, how fast, and where the eyes look on the way. For films.
#pragma once
#include "core.h"

namespace vv {

class Route {
public:
    struct Moment {
        vec2 p;
        float speed = 0, yaw = 0, pitch = 0, fov = 62;  // metres a second; radians; degrees from top to bottom
    };
    bool read(const std::string& text, std::string& err);
    float seconds() const { return pace.empty() ? 0 : pace.back().t; }
    float metres() const { return along.empty() ? 0 : along.back(); }
    // `height` tells how high the ground is above the sea.
    Moment at(float t, const std::function<float(vec2)>& height) const;
    float step = 1;          // how many seconds pass in the town during a second of the film
    float shutter = .5f;     // how long it is open, as a share of the time between two pictures
    vec2 part = {-1, 1e9f};  // only this part of it is drawn, from one second to another

private:
    struct Key {
        float t, v;
    };
    struct Look {
        float t;
        bool place = false;  // looks at something, else in a direction
        vec2 at;
        float up = 0, yaw = 0, pitch = 0, fov = 62;
    };
    std::vector<vec2> line;    // the way, a point every few centimetres
    std::vector<float> along;  // and how far each of them is from the start
    std::vector<Key> pace;
    std::vector<Look> looks;
    float gone(float t) const;  // metres since the start
    vec2 point(float s) const;
};

}  // namespace vv
