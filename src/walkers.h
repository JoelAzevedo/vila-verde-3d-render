// People in the streets. They walk along pavements and garden paths from one place to the next, alone, in twos or with
// a child, cross at the crossings and look out for cars, keep out of each other's way and stop at shop windows. Others
// stand and talk, or sit on the benches and outside the cafés. Only the surroundings of the camera are populated.
#pragma once
#include "people.h"
#include "traffic.h"
#include "ways.h"

namespace vv {

class Walkers {
public:
    struct Round {  // somebody, seen from above
        vec2 p;
        float r;
    };
    struct Scene {
        vec3 eye;
        float height, hours, time, dt;  // of the camera above the ground; seconds
        int month;
        float share;          // of the usual number of people
        const vec2* visitor;  // whoever looks at all this, when on foot
        bool still;           // a picture: everybody takes their place at once and nobody moves
    };
    void build(const World& w, const People& people);
    Chore next(const World& w, vec3 eye) { return ways.next(toMap(eye), reachOf(eye.y - w.land(toMap(eye))) + 40); }
    static float reachOf(float height) { return clampv(150 + height * 1.5f, 150.f, 330.f); }  // how far they are seen
    void step(const World& w, const Scene& s, const std::vector<Traffic::Body>& cars);
    std::array<std::vector<Shown>, FIGURES> shown;
    std::vector<Round> here;                // everybody around the camera
    size_t self = SIZE_MAX;                 // which one of these is the visitor
    std::vector<Traffic::OnFoot> crossing;  // those that cars have to look out for

private:
    struct Goal {
        vec2 p, face;  // where to look when there is something to see, else (0, 0)
        float weight;
    };
    struct Stay {  // a place to stand and talk, or a seat
        vec2 p;
        float z, yaw;
        int group, number, of;  // which one of how many in the group
        bool sits, cafe;
    };
    struct One {
        int figure = 0, lead = -1;  // whom they walk with
        float seed = 0, pace = 1.3f, stride = 1.4f, side = 0;
        vec2 p, d{0, 1}, face;
        float v = 0, z = 0, phase = 0, stand = 0, pause = 0, stuck = 0, wait = 0;
        std::vector<vec2> way;
        size_t next = 0;
        bool on = false;
        Was was;
    };
    const People* figures = nullptr;
    Ways ways;
    struct Patch {  // a square of 128 m, looked at when somebody comes near
        std::vector<Goal> goals;
        std::vector<Stay> stays;
        float weight = 0;  // of all goals
    };
    std::vector<std::unique_ptr<Patch>> patches;
    std::vector<std::vector<int>> shops;  // the signs of every square
    std::vector<int> near;                // the squares round the camera that have been looked at
    void survey(const World& w, int square);
    float settle(const World& w, vec2 at, float reach, bool all);  // tells how much there is to walk to
    std::vector<One> all;
    bool begun = false;
    void notice(const World& w, const Scene& s);  // tells the cars about the visitor
    vec2 last, going;                             // where the visitor was, and how fast they walk
    bool met = false;
    Rng g{1931};
    int figure(int month, bool child, bool sits);
    void dress(One& o, int month, bool child);
    Goal* goal(vec2 from, float nearest, float farthest, vec2 ahead);
    bool onward(One& o);  // to the next place
    bool place(const World& w, size_t k, const Scene& s, float nearest, float farthest);
    struct Quest {  // a way that is being looked for, a little with every picture
        int who = -1;
        One as;  // somebody new, who appears when there is a way
        bool fresh = false;
        Goal* to = nullptr;
    } quest;
    bool lost(Goal& g) const;  // hard to get to: seldom worth another try
    bool ask(size_t who, const One& o, bool fresh);
    void answer(const World& w);
    void walk(const World& w, size_t k, float dt, const std::vector<Traffic::Body>& cars);
    void follow(const World& w, size_t k, float dt);
    void residents(const Scene& s, float reach, float busy);
};

}  // namespace vv
