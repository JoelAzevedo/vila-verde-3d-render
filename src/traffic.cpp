#include "traffic.h"

namespace vv {

void Traffic::build(const World& w) {
    out.assign(w.rv.size(), {});
    span.assign(w.rv.size(), 0);
    patches.assign(w.chunks.size(), {});
    near.clear();
    // parked cars: the lanes lead past them
    constexpr float G = 16;
    constexpr int GN = int(2 * MODEL_RADIUS / G) + 1;
    std::vector<std::vector<Berth>> still(size_t(GN) * GN);
    auto cell = [&](float v) { return clampv(int((v + MODEL_RADIUS) / G), 0, GN - 1); };
    for (int t = 0; t < CAR_TYPES; t++)
        for (auto& c : w.chunks)
            for (uint32_t i = c.inst[size_t(I_CARS + t)].first, k = 0; k < c.inst[size_t(I_CARS + t)].count; k++) {
                const Berth b = berthOf(CarType(t), toMap(w.inst[i + k].p), w.inst[i + k].yaw);
                still[size_t(cell(b.c.y)) * GN + size_t(cell(b.c.x))].push_back(b);
            }
    auto free = [&](vec2 a, vec2 b, float side) {
        const vec2 d = normalize(b - a), m = (a + b) / 2;
        const Berth lane{m + perpR(d) * side, d, length(b - a) / 2 + .4f, 1.f};
        const float R = lane.l + 8;
        for (int j = cell(m.y - R); j <= cell(m.y + R); j++)
            for (int i = cell(m.x - R); i <= cell(m.x + R); i++)
                for (auto& s : still[size_t(j) * GN + size_t(i)])
                    if (length(s.c - m) < R && lane.meets(s, 0)) return false;
        return true;
    };
    constexpr float SHUT = 99;
    for (size_t r = 0; r < w.roads.size(); r++) {
        const Road& o = w.roads[r];
        if (o.cls > RC::Living || o.surf == Surf::Dirt || o.hw < 1.9f) continue;
        const float limit = o.roundabout             ? 6.5f
                            : o.cls <= RC::Secondary ? 13.f
                            : o.cls == RC::Tertiary  ? 12.f
                            : o.cls == RC::Living    ? 5.f
                            : o.surf == Surf::Sett   ? 6.5f
                                                     : 8.5f;
        const size_t n = o.v.size() - 1;
        for (size_t i = 0; i <= n; i++)
            if (w.rv[size_t(o.v[i])].deg > 2) span[size_t(o.v[i])] = std::max(span[size_t(o.v[i])], o.w[i]);
        const int ways = o.oneway ? 1 : 2;
        std::vector<float> lane[2], moved[2];
        auto end = [&](size_t i, int way) { return w.rv[size_t(o.v[i + size_t(way)])].p; };
        for (int way = 0; way < ways; way++) {
            lane[way].assign(n, SHUT), moved[way].assign(n, 0);
            for (size_t i = 0; i < n; i++) {
                const vec2 a = end(i, way), b = end(i, 1 - way);
                if (!w.in(a, 4) || !w.in(b, 4) || length(b - a) < .05f) continue;
                const float half = std::min(o.w[i], o.w[i + 1]),
                            side = o.oneway ? std::min(.4f, half * .15f) : std::min(half * .5f, 1.75f),
                            most = std::max(side, half - 1.f), least = std::min(side, 1.f - half);
                for (int k = 0; k < 40 && lane[way][i] == SHUT; k++)  // the free one nearest to where it belongs
                    for (float s : {side - .1f * float(k), side + .1f * float(k)})
                        if (s <= most && s >= least && lane[way][i] == SHUT && free(a, b, s))
                            lane[way][i] = s, moved[way][i] = std::fabs(s - side);
            }
            const std::vector<float> was = lane[way], far = moved[way];
            for (size_t i = 0; i < n; i++)  // whoever has to move aside does so in good time
                for (size_t q : {i ? i - 1 : i, i + 1 < n ? i + 1 : i})
                    if (far[q] > moved[way][i] && was[q] != SHUT && was[i] != SHUT &&
                        free(end(i, way), end(i, 1 - way), was[q]))
                        lane[way][i] = was[q], moved[way][i] = far[q];
        }
        // From one junction to the next a way is open or not. Where two cars could not pass each other, the way that
        // has more in it is not used.
        for (size_t i = 0; i < n;) {
            size_t e = i + 1;
            while (e < n && w.rv[size_t(o.v[e])].deg <= 2) e++;
            bool shut[2] = {false, o.oneway}, tight = false;
            float sum[2] = {0, 0};
            for (size_t k = i; k < e; k++) {
                for (int way = 0; way < ways; way++) shut[way] |= lane[way][k] == SHUT, sum[way] += moved[way][k];
                tight |= ways > 1 && lane[0][k] + lane[1][k] < 2.05f;
            }
            if (tight && !shut[0] && !shut[1]) shut[sum[0] > sum[1] ? 0 : 1] = true;
            for (size_t k = i; k < e; k++)
                for (int way = 0; way < ways; way++) {
                    if (shut[way]) continue;
                    const int a = o.v[k + size_t(way)], b = o.v[k + size_t(1 - way)];
                    out[size_t(a)].push_back({b, int(r), lane[way][k], limit});
                    Patch& here = patches[size_t(w.chunkOf(w.rv[size_t(a)].p))];
                    if (way == 0 || shut[0]) here.pieces++;
                    for (int q = o.cls <= RC::Tertiary ? 3 : 1; q > 0; q--) here.starts.push_back(a);
                }
            i = e;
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
            if (ahead < -.45f || (c.type == CAR_COACH && w.roads[size_t(l.road)].hw < 2.9f)) continue;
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
    const CarChoice pick = anyCar(g, false);
    c.type = pick.type;
    c.tint = pick.tint;
    if (g.chance(.02f)) {
        c.type = CAR_COACH;
        c.tint = .03f;
    }
    for (int t = 0; t < 40; t++) {
        int x = g.irange(0, near.back().first - 1);
        size_t k = 0;
        while (near[k].first <= x) k++;
        const int a = near[k].second->starts[size_t(x - (k ? near[k - 1].first : 0))];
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
        c.who = g.f();
        return c.on = true;
    }
    return c.on = false;
}

// Whether p has got past the corner b of the way a b c.
static bool past(vec2 p, vec2 a, vec2 b, vec2 c) { return dot(p - b, normalize(b - a) + normalize(c - b)) > 0; }

// The ground it will need next, a place for every stride of its way: it is driven ahead of time as in drive().
void Traffic::foresee(const World& w, Car& c) const {
    c.path.clear();
    c.gates.clear();
    if (!c.on) return;
    const CarFacts& f = carFacts(c.type);
    std::vector<vec2> q(c.way.size());
    for (size_t k = 0; k < q.size(); k++) q[k] = corner(w, c, k);
    constexpr int PARTS = 3;
    constexpr float s = STRIDE / PARTS;
    const float reach = 2.3f + .34f * c.v, bend = s / std::min(f.length, 7.f) * 1.05f;
    const float cb = std::cos(bend), sb = std::sin(bend), tb = sb / cb;  // it turns no further than this
    vec2 at = c.p, d = c.d;
    size_t k = 1;
    for (int n = 0, most = 3 + int((8 + f.length / 2 + 2.6f * c.v) / STRIDE); n < most * PARTS; n++) {
        if (n % PARTS == 0) c.path.push_back({at, d, f.length / 2, f.width / 2});
        for (; k + 1 < q.size() && past(at, q[k - 1], q[k], q[k + 1]); k++)
            if (const float r = span[size_t(c.way[k])]; r > 0)
                c.gates.push_back({float(n) * s - r - 1.2f - f.length / 2, float(n) * s + r + .5f + f.length / 2});
        vec2 to = at;
        float left = reach;
        for (size_t e = k; e < q.size() && left > 0; e++) {
            const float l = length(q[e] - to);
            to = l > left ? mix(to, q[e], left / l) : q[e];
            left -= l;
        }
        to = to - at;
        const float x = dot(d, to), y = cross(d, to);
        d = std::fabs(y) < x * tb ? normalize(to)
            : y > 0               ? vec2(d.x * cb - d.y * sb, d.x * sb + d.y * cb)
                                  : vec2(d.x * cb + d.y * sb, d.y * cb - d.x * sb);
        at += d * s;
    }
}

// Where the ways of two cars cross, one of them goes first, and that stays so until they are past each other. The other
// one waits before the junction, not in it.
void Traffic::agree(const World& w, size_t a, size_t b) {
    Car* c[2] = {&all[a], &all[b]};
    const size_t n[2] = {c[0]->path.size(), c[1]->path.size()};
    if (!c[0]->on || !c[1]->on || length(c[0]->p - c[1]->p) > float(n[0] + n[1]) * STRIDE + 6) return;
    size_t at[2] = {n[0], n[1]};  // the first place of each that is in the way of the other
    for (size_t i = 0; i < n[0]; i++)
        for (size_t j = 0; j < n[1]; j++) {
            if (i >= at[0] && j >= at[1]) break;
            const Berth &p = c[0]->path[i], &q = c[1]->path[j];
            const float room = dot(p.u, q.u) < -.92f ? .05f : .3f;  // they may pass each other closely
            if (length(p.c - q.c) < p.l + q.l + room && p.meets(q, room))
                at[0] = std::min(at[0], i), at[1] = std::min(at[1], j);
        }
    if (at[0] == n[0]) return;
    float go[2], line[2];  // metres to that place, and to where it would wait for the other
    bool in[2], can[2];    // it is in the junction already; it can still stop
    for (int k = 0; k < 2; k++) {
        const float hold = c[k]->v * c[k]->v / 10;
        line[k] = go[k] = (float(at[k]) - 1) * STRIDE - .3f;
        in[k] = false;
        for (auto& g : c[k]->gates) {
            if (go[k] < g.line || go[k] > g.leave) continue;
            if (g.line > -.6f && g.line >= hold - .6f) line[k] = std::min(line[k], std::max(g.line, 0.f));
            in[k] |= g.line <= -.6f;
        }
        can[k] = go[k] >= hold;
    }
    // One behind the other: the one that has the other in front of it follows. When they stand close together each is
    // in the way of the other, and it goes by who has whom in front.
    const vec2 r = normalize(c[1]->p - c[0]->p + vec2(1e-4f, 0));
    const float front[2] = {dot(r, c[0]->d), -dot(r, c[1]->d)};
    for (int k = 0; k < 2; k++) {
        const bool close = at[0] == 0 && at[1] == 0;
        if (at[1 - k] > 0 || (close ? front[k] < front[1 - k] : at[k] == 0) ||
            dot(c[k]->path[at[k]].u, c[1 - k]->d) < .6f)
            continue;
        if (std::fabs(cross(c[k]->d, c[1 - k]->p - c[k]->p)) > 1.7f)
            c[k]->most = std::min(c[k]->most, std::max(0.f, (go[k] + .3f) / GAP));
        if (c[1 - k]->v < 1.5f && line[k] < go[k]) c[k]->stop = std::min(c[k]->stop, line[k]);
        c[k]->behind |= c[1 - k]->v < .3f && go[k] < 5;
        return;
    }
    const std::pair<size_t, size_t> key(a, b);
    auto t = turns.find(key);
    if (t == turns.end()) {
        float when[2], turn[2];
        int by[2];
        for (int k = 0; k < 2; k++) {
            const Road& o = w.roads[size_t(c[k]->via[0].road)];
            by[k] = o.roundabout ? -1 : int(o.cls);  // the roundabout, then the more important street
            when[k] = go[k] / std::max(c[k]->v, 2.f);
            turn[k] = dot(c[k]->d, c[k]->path.back().u);
        }
        bool second;
        if (can[0] != can[1]) second = can[0];
        else if (in[0] != in[1]) second = in[1];
        else if (std::fabs(when[0] - when[1]) > 2.5f || !can[0]) second = when[1] < when[0];
        else if (by[0] != by[1]) second = by[1] < by[0];
        else if (std::fabs(turn[0] - turn[1]) > .3f) second = turn[1] > turn[0];  // straight on before a bend
        else second = when[1] < when[0];
        t = turns.insert({key, {second ? b : a, true}}).first;
    }
    Turn& u = t->second;
    u.now = true;
    int late = u.first == a ? 1 : 0;
    // Whoever is in the way already drives on. Of those that stand, the one that has waited longest goes first: in that
    // order nobody waits for ever.
    auto sooner = [&](const Car& p, const Car& q) {
        return std::make_tuple(p.queued, -p.wait, p.who) < std::make_tuple(q.queued, -q.wait, q.who);
    };
    if (at[0] == 0 || at[1] == 0) late = at[1] > 0 ? 1 : at[0] > 0 ? 0 : front[0] > front[1] ? 0 : 1;
    else if (c[0]->v < .3f && c[1]->v < .3f) late = sooner(*c[1], *c[0]) ? 0 : 1;
    u.first = late ? a : b;
    c[late]->stop = std::min(c[late]->stop, line[late]);
}

void Traffic::settle(const World& w) {
    for (auto& t : turns) t.second.now = false;
    for (auto& c : all) c.stop = c.most = 1e6f, c.queued = c.behind, c.behind = false;
    for (size_t a = 0; a < all.size(); a++)
        for (size_t b = a + 1; b < all.size(); b++) agree(w, a, b);
    for (auto t = turns.begin(); t != turns.end();) t = t->second.now ? std::next(t) : turns.erase(t);
}

void Traffic::drive(const World& w, Car& c, float dt, const std::vector<OnFoot>& people) {
    // drop the corners that lie behind
    while (c.way.size() > 2 && past(c.p, corner(w, c, 0), corner(w, c, 1), corner(w, c, 2))) {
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
    const vec2 to = normalize(ahead(2.3f + .34f * c.v) - c.p), far = normalize(ahead(9 + c.v) - c.p);
    float want = c.via[0].limit;
    for (size_t k = 1; k < std::min<size_t>(3, c.via.size()); k++) want = std::min(want, c.via[k].limit + 2.5f * k);
    want *= lerp(1.f, .36f, smoothst(.96f, .45f, dot(c.d, far)));
    for (auto& o : all) {  // keep a distance
        if (&o == &c || !o.on) continue;
        const vec2 r = o.p - c.p;
        const float a = dot(r, c.d), gap = a - (carFacts(o.type).length + carFacts(c.type).length) / 2 - 1.5f;
        if (a <= 0 || gap > 2 + GAP * c.v || std::fabs(cross(c.d, r)) > 1.7f || dot(o.d, c.d) < .1f) continue;
        want = std::min(want, std::max(0.f, gap / GAP));
    }
    want = std::min({want, c.most, std::sqrt(8 * std::max(0.f, c.stop))});  // as settle() has it
    for (auto& q : people) {                                                // and let people cross
        const vec2 r = q.p - c.p;
        const float a = dot(r, c.d) - carFacts(c.type).length / 2;
        if (a < -.5f || a > 6 + c.v * c.v / 5 || std::fabs(cross(c.d, r)) > carFacts(c.type).width / 2 + q.wide)
            continue;
        want = std::min(want, std::max(0.f, (a - 2.4f) * .9f));
    }
    c.v += clampv(want - c.v, -7.f * dt, 1.9f * dt);
    c.wait = c.v < .3f ? c.wait + dt : 0;
    // steer: a car cannot turn on the spot
    const float turn = std::atan2(cross(c.d, to), dot(c.d, to)),
                most = c.v / std::min(carFacts(c.type).length, 7.f) * 1.05f * dt, y = clampv(turn, -most, most);
    c.d = normalize(vec2(c.d.x * std::cos(y) - c.d.y * std::sin(y), c.d.x * std::sin(y) + c.d.y * std::cos(y)));
    c.spin = c.spin * std::exp(-dt / 7) + y;
    if (std::fabs(c.spin) > 4 && c.way.size() > 3) {  // it drives round a corner that it cannot reach: on to the next
        c.way.erase(c.way.begin());
        c.via.erase(c.via.begin());
        c.spin = 0;
    }
    c.p += c.d * (c.v * dt);
    c.stop -= c.v * dt;
    c.roll = std::fmod(c.roll + c.v * dt / carFacts(c.type).radius, 2 * PI);
    if (!w.in(c.p, 3)) c.on = false;
}

void Traffic::step(const World& w, vec3 eye, float height, float hours, float dt, bool still,
                   const std::vector<OnFoot>& people) {
    for (auto& k : cars) k.clear();
    bodies.clear();
    const vec2 at = toMap(eye);
    const float reach = clampv(520 + height * 4, 520.f, 1900.f),
                busy = lerp(.22f, 1.f, smoothst(5.5f, 8.f, hours) * smoothst(24.f, 20.5f, hours));
    near.clear();
    int starts = 0, pieces = 0;
    for (size_t k = 0; k < patches.size(); k++)
        if (!patches[k].starts.empty() && length((w.chunks[k].lo + w.chunks[k].hi) / 2 - at) < reach + CH * .3f) {
            near.push_back({starts += int(patches[k].starts.size()), &patches[k]});
            pieces += patches[k].pieces;
        }
    if (near.empty()) {
        all.clear();
        return;
    }
    const float room = float(pieces) * 8 / 95;  // no more than one car on every 95 m of street
    const size_t n = size_t(std::min(room, lerp(90.f, 210.f, smoothst(520, 1900, reach))) * busy);
    const bool first = !begun || still;
    begun = true;
    if (first) {
        g = Rng(uint64_t(2025 + int(at.x) * 31 + int(at.y)));
        all.assign(n, {});
        turns.clear();
        for (auto& c : all) place(w, c, at, 10, reach);
        for (int k = 0; k < 60; k++) {
            for (auto& c : all) foresee(w, c);
            settle(w);
            for (auto& c : all)
                if (c.on) drive(w, c, .05f, people);
        }
    }
    all.resize(n);
    if (!still) {
        for (auto& c : all) foresee(w, c);
        settle(w);
        for (auto& c : all) {
            const float l = length(c.p - at);
            if (l > reach * 1.25f || (c.wait > 15 && l > 90 + height)) c.on = false;  // the second: stuck somewhere
            if (!c.on) place(w, c, at, reach * .55f, reach);
            for (float t = std::min(dt, .1f); t > 0 && c.on; t -= .034f) drive(w, c, std::min(t, .034f), people);
        }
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
