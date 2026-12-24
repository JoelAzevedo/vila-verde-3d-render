#include "traffic.h"

namespace vv {

void Traffic::build(const World& w) {
    out.assign(w.rv.size(), {});
    starts.clear();
    pieces = 0;
    for (size_t r = 0; r < w.roads.size(); r++) {
        const Road& o = w.roads[r];
        if (o.cls > RC::Living || o.surf == Surf::Dirt || o.hw < 1.9f) continue;
        const float limit = o.roundabout             ? 6.5f
                            : o.cls <= RC::Secondary ? 13.f
                            : o.cls == RC::Tertiary  ? 12.f
                            : o.cls == RC::Living    ? 5.f
                            : o.surf == Surf::Sett   ? 6.5f
                                                     : 8.5f;
        for (size_t i = 0; i + 1 < o.v.size(); i++) {
            const int a = o.v[i], b = o.v[i + 1];
            if (!w.in(w.rv[size_t(a)].p, 4) || !w.in(w.rv[size_t(b)].p, 4)) continue;
            const float half = std::min(o.w[i], o.w[i + 1]),
                        side = o.oneway ? std::min(.4f, half * .15f) : std::min(half * .5f, 1.75f);
            out[size_t(a)].push_back({b, int(r), side, limit});
            if (!o.oneway) out[size_t(b)].push_back({a, int(r), side, limit});
            pieces++;
            for (int k = o.cls <= RC::Tertiary ? 3 : 1; k > 0; k--) starts.push_back(a);
        }
    }
}

// Where the lane of a car passes a corner of its way.
vec2 Traffic::corner(const World& w, const Car& c, size_t k) const {
    const vec2 q = w.rv[size_t(c.way[k])].p;
    const vec2 in = k ? normalize(q - w.rv[size_t(c.way[k - 1])].p) : vec2(0, 0),
               on = k + 1 < c.way.size() ? normalize(w.rv[size_t(c.way[k + 1])].p - q) : in;
    const vec2 a = k ? in : on, n = normalize(perpR(a) + perpR(on) + perpR(a) * 1e-3f);
    const float side = k < c.via.size() ? (k ? std::min(c.via[k].side, c.via[k - 1].side) : c.via[k].side)
                                        : c.via[c.via.size() - 1].side;
    return q + n * (side / std::max(.55f, dot(n, perpR(a))));
}

bool Traffic::extend(const World& w, Car& c) {
    while (c.way.size() < 9) {
        const int at = c.way.back(), from = c.way.size() > 1 ? c.way[c.way.size() - 2] : -1;
        const vec2 p = w.rv[size_t(at)].p, d = from >= 0 ? normalize(p - w.rv[size_t(from)].p) : c.d;
        float total = 0;
        std::vector<std::pair<float, Link>> pick;
        for (const Link& l : out[size_t(at)]) {
            if (l.to == from) continue;
            const float ahead = dot(d, normalize(w.rv[size_t(l.to)].p - p));
            if (ahead < -.45f) continue;
            // mostly straight on, sooner into a wide street than into a narrow one
            const float x = (.35f + 1.3f * smoothst(-.2f, .95f, ahead)) * l.limit;
            pick.push_back({x, l});
            total += x;
        }
        if (pick.empty()) return c.way.size() > 3;
        float r = g.f() * total;
        size_t k = 0;
        while (k + 1 < pick.size() && (r -= pick[k].first) > 0) k++;
        c.way.push_back(pick[k].second.to);
        c.via.push_back(pick[k].second);
    }
    return true;
}

bool Traffic::place(const World& w, Car& c, vec2 eye, float nearest, float farthest) {
    for (int t = 0; t < 40; t++) {
        const int a = starts[size_t(g.irange(0, int(starts.size()) - 1))];
        const float l = length(w.rv[size_t(a)].p - eye);
        if (l < nearest || l > farthest || out[size_t(a)].empty()) continue;
        c.way = {a};
        c.via.clear();
        const Link first = out[size_t(a)][size_t(g.irange(0, int(out[size_t(a)].size()) - 1))];
        c.way.push_back(first.to);
        c.via.push_back(first);
        if (!extend(w, c)) continue;
        const vec2 q0 = corner(w, c, 0), q1 = corner(w, c, 1);
        c.d = normalize(q1 - q0);
        c.p = mix(q0, q1, g.f());
        bool free = true;
        for (auto& o : all) free &= &o == &c || !o.on || length(o.p - c.p) > 14;
        if (!free) continue;
        c.v = first.limit * .8f;
        c.wait = 0;
        const CarChoice pick = anyCar(g, false);
        c.type = pick.type;
        c.tint = pick.tint;
        c.who = g.f();
        if (g.chance(.02f)) {
            c.type = CAR_COACH;
            c.tint = .03f;
        }
        return c.on = true;
    }
    return c.on = false;
}

void Traffic::drive(const World& w, Car& c, float dt, const std::vector<OnFoot>& people) {
    // drop the corners that lie behind
    while (c.way.size() > 2 && dot(c.p - corner(w, c, 1), corner(w, c, 1) - corner(w, c, 0)) > 0) {
        c.way.erase(c.way.begin());
        c.via.erase(c.via.begin());
    }
    if (!extend(w, c)) {
        c.on = false;
        return;
    }
    auto ahead = [&](float s) {  // the point of the lane that lies so far in front of the car
        vec2 from = c.p;
        for (size_t k = 1; k < c.way.size(); k++) {
            const vec2 q = corner(w, c, k);
            const float l = length(q - from);
            if (l >= s) return mix(from, q, s / l);
            s -= l;
            from = q;
        }
        return from;
    };
    const vec2 to = normalize(ahead(3.4f + .42f * c.v) - c.p), far = normalize(ahead(9 + c.v) - c.p);
    float want = c.via[0].limit;
    for (size_t k = 1; k < std::min<size_t>(3, c.via.size()); k++) want = std::min(want, c.via[k].limit + 2.5f * k);
    want *= lerp(1.f, .36f, smoothst(.96f, .45f, dot(c.d, far)));
    for (auto& o : all) {  // keep a distance
        if (&o == &c || !o.on) continue;
        const vec2 r = o.p - c.p;
        const float a = dot(r, c.d), gap = a - (carFacts(o.type).length + carFacts(c.type).length) / 2 - 1.3f;
        if (a <= 0 || a > 8 + 2 * c.v || std::fabs(cross(c.d, r)) > 1.7f || dot(o.d, c.d) < .1f) continue;
        want = std::min(want, std::max(0.f, o.v * .9f + gap * .55f));
    }
    for (auto& q : people) {  // and let people cross
        const vec2 r = q.p - c.p;
        const float a = dot(r, c.d) - carFacts(c.type).length / 2;
        if (a < -.5f || a > 6 + c.v * c.v / 5 || std::fabs(cross(c.d, r)) > carFacts(c.type).width / 2 + q.wide)
            continue;
        want = std::min(want, std::max(0.f, (a - 2.4f) * .9f));
    }
    c.v += clampv(want - c.v, -6.f * dt, 1.9f * dt);
    c.wait = c.v < .3f ? c.wait + dt : 0;
    // steer: a car cannot turn on the spot
    const float turn = std::atan2(cross(c.d, to), dot(c.d, to)),
                most = std::max(c.v, .5f) / std::min(carFacts(c.type).length, 7.f) * 1.05f * dt,
                y = clampv(turn, -most, most);
    c.d = normalize(vec2(c.d.x * std::cos(y) - c.d.y * std::sin(y), c.d.x * std::sin(y) + c.d.y * std::cos(y)));
    c.spin = c.spin * std::exp(-dt / 7) + y;
    if (std::fabs(c.spin) > 4 && c.way.size() > 3) {  // it drives round a corner that it cannot reach: on to the next
        c.way.erase(c.way.begin());
        c.via.erase(c.via.begin());
        c.spin = 0;
    }
    c.p += c.d * (c.v * dt);
    c.roll = std::fmod(c.roll + c.v * dt / carFacts(c.type).radius, 2 * PI);
    if (!w.in(c.p, 3)) c.on = false;
}

void Traffic::step(const World& w, vec3 eye, float height, float hours, float dt, bool still,
                   const std::vector<OnFoot>& people) {
    for (auto& k : cars) k.clear();
    bodies.clear();
    if (starts.empty()) return;
    const vec2 at = toMap(eye);
    const float reach = clampv(520 + height * 4, 520.f, 1900.f),
                busy = lerp(.22f, 1.f, smoothst(5.5f, 8.f, hours) * smoothst(24.f, 20.5f, hours));
    const float room = float(pieces) * 8 / 95;  // no more than one car on every 95 m of street
    const size_t n = size_t(std::min(room, lerp(90.f, 210.f, smoothst(520, 1900, reach))) * busy);
    const bool first = all.empty() || still;
    if (first) {
        g = Rng(uint64_t(2025 + int(at.x) * 31 + int(at.y)));
        all.assign(n, {});
        for (auto& c : all) place(w, c, at, 10, reach);
        for (int k = 0; k < 60; k++)
            for (auto& c : all)
                if (c.on) drive(w, c, .05f, people);
    }
    all.resize(n);
    if (!still)
        for (auto& c : all) {
            const float l = length(c.p - at);
            if (l > reach * 1.25f || (c.wait > 15 && l > 90 + height)) c.on = false;  // the second: stuck somewhere
            if (!c.on) place(w, c, at, reach * .55f, reach);
            for (float t = std::min(dt, .1f); t > 0 && c.on; t -= .034f) drive(w, c, std::min(t, .034f), people);
        }
    for (auto& c : all) {
        if (!c.on) continue;
        float z = w.ter.at(c.p);
        if (w.roads[size_t(c.via[0].road)].bridge) {
            const RoadVert &a = w.rv[size_t(c.way[0])], &b = w.rv[size_t(c.way[1])];
            const float l = length(b.p - a.p);
            z = std::max(z, lerp(a.h, b.h, l > 0 ? clampv(length(c.p - a.p) / l, 0.f, 1.f) : 0.f));
        }
        const vec3 m = w.ter.normal(c.p);
        bodies.push_back({c.p, c.d, c.v, carFacts(c.type).length / 2, carFacts(c.type).width / 2, c.type,
                          int(cars[c.type].size()), c.who});
        Mover o;
        static_cast<Inst&>(o) = {toWorld(c.p, z + .012f), 1 + c.roll, std::atan2(c.d.y, c.d.x), c.tint, m.x, m.z};
        o.was.next({o.p, o.yaw}, c.was);
        cars[c.type].push_back(o);
    }
}

}  // namespace vv
