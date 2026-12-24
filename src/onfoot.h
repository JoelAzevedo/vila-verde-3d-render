// Walking as in a first-person game: the mouse looks, the keys push, and a body with a little inertia does the rest. It
// runs, jumps and ducks, glides along whatever is in the way, takes steps and kerbs like a ramp and falls over edges.
#pragma once
#include "world.h"

namespace vv {

class OnFoot {
public:
    static constexpr float R = .27f, EYES = 1.7f;                   // half its width; height of the eyes, metres
    static constexpr float WALK = 4, RUN = 7, DUCKED = 1.8f;        // metres a second
    static constexpr float LEAP = 4.4f, GRAVITY = 15, STEP = .42f;  // up when it jumps; the highest step it climbs
    struct Wish {                                                   // what the keys ask for
        vec2 go;                                                    // to the right and ahead, at most 1 long
        float yaw = 0;
        bool run = false, duck = false, jump = false;  // the last one: pressed just now
    };
    using Others = std::function<vec2(vec2, float)>;  // moves a round body out of the way of cars and people

    void stand(const World& w, vec2 at);            // on the ground there
    void fall(const World& w, vec2 at, vec3 eyes);  // the same from where the eyes are now
    void step(const World& w, const Wish& k, float dt, const Others& others);
    vec3 eyes() const;
    float speed() const { return length(v); }
    bool running() const { return fast; }

    vec2 p, v;           // place and speed
    float feet = 0;      // metres above the sea
    bool ground = true;  // stands on something
    bool sway = true;    // the head moves with the steps

private:
    float rise = 0, air = 0, asked = 0;  // speed upwards; seconds without ground; since the jump key: may still jump
    float yaw = 0, duck = 0;
    bool fast = false;
    float lag = 0;                                     // the eyes follow steps a little later than the feet,
    vec2 aside;                                        // and a push aside
    float dip = 0, dipping = 0, swing = 0, phase = 0;  // of the head: after a jump, and with every step
    std::vector<vec2> pushed;
    float veer = 0;     // past which side of a post or a corner it goes: -1, 1; else 0
    vec2 course{0, 1};  // where it went before something stopped it
    float under(const World& w, vec2 q) const;
    void tick(const World& w, const Wish& k, float h, const Others& others);
};

}  // namespace vv
