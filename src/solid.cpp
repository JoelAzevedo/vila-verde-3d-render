#include "solid.h"

#include "models.h"

#include <utility>

namespace vv {

// Whatever rises less than the first over the floor can be stepped on, under the second one ducks through.
constexpr float LOW = .4f, HIGH = 1.78f, STEP = .37f;
constexpr float BED = .12f;     // but nobody walks over plants
constexpr float LOWISH = 1.1f;  // of benches and the like: what one may stand on

int Solid::cell(float v) { return int(std::floor((v - CH0) / CELL)); }
vec2 Solid::middle(int i, int j) { return vec2(float(i) + .5f, float(j) + .5f) * CELL + vec2(CH0, CH0); }

const Solid::Ward* Solid::ward(int i, int j) const {
    const size_t k = size_t(j / N) * NCH + size_t(i / N);
    if (!wards[k]) prepare(middle(i, j), 0);
    return wards[k].get();
}
bool Solid::at(vec2 p) const {
    const int i = cell(p.x), j = cell(p.y);
    if (i < 0 || j < 0 || i >= SIDE || j >= SIDE) return true;
    const size_t k = size_t(j % N) * N + size_t(i % N);
    return ward(i, j)->bits[k / 64] >> (k % 64) & 1;
}
float Solid::roof(vec2 p) const {
    const int i = cell(p.x), j = cell(p.y);
    if (wards.empty() || i < 0 || j < 0 || i >= SIDE || j >= SIDE) return -1e9f;
    const auto& w = wards[size_t(j / N) * NCH + size_t(i / N)];
    if (w) return w->tops.empty() ? -1e9f : w->tops[size_t(j % N / 5) * ROOF + size_t(i % N / 5)];
    // nobody has been near yet, and whoever flies over is in a hurry: the plain shape of a roof does
    const Building* b = world->buildingAt(p, 0);
    return b ? b->eave() + (b->roof == RK::Flat ? 1.2f : std::min(7.f, b->rad * b->pitch)) : -1e9f;
}
float Solid::stair(vec2 p) const {
    const int i = cell(p.x), j = cell(p.y);
    if (wards.empty() || i < 0 || j < 0 || i >= SIDE || j >= SIDE) return -1e9f;
    const auto& w = wards[size_t(j / N) * NCH + size_t(i / N)];
    if (!w || w->stairs.empty() || !w->blocks[size_t(j % N / 20) * (N / 20) + size_t(i % N / 20)]) return -1e9f;
    const uint32_t k = uint32_t(j) * uint32_t(SIDE) + uint32_t(i);
    const auto t =
        std::lower_bound(w->stairs.begin(), w->stairs.end(), k, [](const Tread& a, uint32_t b) { return a.k < b; });
    return t != w->stairs.end() && t->k == k ? t->y : -1e9f;
}
const Outline& Solid::lines(vec2 p) const {
    return ward(clampv(cell(p.x), 0, SIDE - 1), clampv(cell(p.y), 0, SIDE - 1))->lines;
}

// Works out one square. What stands a little outside of it counts as well: it may reach in, or belong to a stair.
struct Solid::Maker {
    Maker(const Solid& s, int ward)
        : w(*s.world),
          kinds(s.kinds),
          i0(ward % NCH * N),
          j0(ward / NCH * N),
          from(CH0 + float(ward % NCH) * CH, CH0 + float(ward / NCH) * CH),
          to(from + vec2(CH, CH)) {}
    const World& w;
    const std::vector<Kind>& kinds;
    std::unique_ptr<Ward> o = std::make_unique<Ward>();
    const int i0, j0;     // its first cell
    const vec2 from, to;  // its corners
    std::vector<Tread> stairs;
    Mesh m;     // what stands there, in plain shapes
    int k = 0;  // the next part of the work
    bool part();
    bool holds(vec2 p, float more) const {
        return p.x > from.x - more && p.x < to.x + more && p.y > from.y - more && p.y < to.y + more;
    }
    void set(vec2 p) {
        const int i = cell(p.x) - i0, j = cell(p.y) - j0;
        if (i < 0 || j < 0 || i >= N || j >= N) return;
        const size_t k = size_t(j) * N + size_t(i);
        o->bits[k / 64] |= uint64_t(1) << (k % 64);
    }
    float stair(vec2 p) const {
        if (stairs.empty()) return -1e9f;
        const uint32_t k = uint32_t(cell(p.y)) * uint32_t(SIDE) + uint32_t(cell(p.x));
        const auto t =
            std::lower_bound(stairs.begin(), stairs.end(), k, [](const Tread& a, uint32_t b) { return a.k < b; });
        return t != stairs.end() && t->k == k ? t->y : -1e9f;
    }
    float floor(vec2 p) const { return std::max(w.floorAt(p), stair(p)); }
    void climb(const Mesh& m);
    void lay(const Mesh& m);
    void houses();
    void things();
};

// Stairs: of all level faces outside the houses, those one can get to from the ground, never more than a step at a
// time.
void Solid::Maker::climb(const Mesh& m) {
    std::vector<Tread> all;
    constexpr int RIM = int(8 / CELL);
    const std::pair<int, int> first_(std::max(0, i0 - RIM), std::max(0, j0 - RIM)),
        last_(std::min(SIDE, i0 + N + RIM) - 1, std::min(SIDE, j0 + N + RIM) - 1);
    for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
        const vec3 v[3] = {m.v[m.i[t]].p, m.v[m.i[t + 1]].p, m.v[m.i[t + 2]].p};
        const vec3 n = cross(v[1] - v[0], v[2] - v[0]);
        const float size = length(n);
        const int mat = int(m.v[m.i[t]].mat);
        if (size < .004f || std::fabs(n.y) < size * .85f || mat == M_HEDGE || mat == M_LEAF) continue;
        const vec2 q[3] = {toMap(v[0]), toMap(v[1]), toMap(v[2])}, mid = (q[0] + q[1] + q[2]) / 3;
        const float lo = std::min({v[0].y, v[1].y, v[2].y}), hi = std::max({v[0].y, v[1].y, v[2].y}),
                    g = std::min(w.ter.at(mid), w.floorAt(mid));
        if (lo > g + 9 || hi < g - 2 || !w.in(mid, -5)) continue;
        const float a2 = cross(q[1] - q[0], q[2] - q[0]);
        const int a0 = cell(std::min({q[0].x, q[1].x, q[2].x})), a1 = cell(std::max({q[0].x, q[1].x, q[2].x})),
                  b0 = cell(std::min({q[0].y, q[1].y, q[2].y})), b1 = cell(std::max({q[0].y, q[1].y, q[2].y}));
        for (int j = std::max(b0, first_.second); j <= std::min(b1, last_.second); j++)
            for (int i = std::max(a0, first_.first); i <= std::min(a1, last_.first); i++) {
                const vec2 p = middle(i, j);
                const float b1 = cross(p - q[0], q[2] - q[0]) / a2, b2 = cross(q[1] - q[0], p - q[0]) / a2;
                if (std::min({b1, b2, 1 - b1 - b2}) < -.02f || (w.occ.get(p) & OC_BUILD)) continue;
                all.push_back({uint32_t(j) * uint32_t(SIDE) + uint32_t(i),
                               v[0].y + (v[1].y - v[0].y) * b1 + (v[2].y - v[0].y) * b2});
            }
    }
    std::sort(all.begin(), all.end(),
              [](const Tread& a, const Tread& b) { return a.k != b.k ? a.k < b.k : a.y < b.y; });
    std::vector<uint32_t> first;  // where the faces of a cell begin
    for (size_t k = 0; k < all.size(); k++)
        if (!k || all[k].k != all[k - 1].k) first.push_back(uint32_t(k));
    first.push_back(uint32_t(all.size()));
    const size_t cells = first.size() - 1;
    std::vector<float> best(cells, -1e9f);
    std::vector<uint32_t> open;
    auto rise = [&](size_t c, float from) {  // the highest face of a cell within a step of this height
        float y = best[c];
        for (uint32_t k = first[c]; k < first[c + 1] && all[k].y <= from + STEP; k++) y = std::max(y, all[k].y);
        if (y <= best[c] + .005f) return;
        best[c] = y;
        open.push_back(uint32_t(c));
    };
    for (size_t c = 0; c < cells; c++) {
        const uint32_t k = all[first[c]].k;
        rise(c, w.floorAt(middle(int(k % SIDE), int(k / SIDE))));
    }
    auto find = [&](uint32_t k) {
        const auto t =
            std::lower_bound(first.begin(), first.end() - 1, k, [&](uint32_t a, uint32_t b) { return all[a].k < b; });
        return t != first.end() - 1 && all[*t].k == k ? size_t(t - first.begin()) : cells;
    };
    while (!open.empty()) {
        const size_t c = open.back();
        open.pop_back();
        const uint32_t k = all[first[c]].k;
        for (uint32_t n : {k + 1, k - 1, k + uint32_t(SIDE), k - uint32_t(SIDE)})
            if (const size_t o = find(n); o < cells) rise(o, best[c]);
    }
    for (size_t c = 0; c < cells; c++) {
        const uint32_t k = all[first[c]].k;
        const int i = int(k % SIDE), j = int(k / SIDE);
        if (best[c] >= w.floorAt(middle(i, j)) + .03f) stairs.push_back({k, best[c]});
    }
    for (const Tread& t : stairs) {
        const int i = int(t.k % SIDE) - i0, j = int(t.k / SIDE) - j0;
        if (i < 0 || j < 0 || i >= N || j >= N) continue;
        if (o->blocks.empty()) o->blocks.assign(size_t(N / 20) * (N / 20), 0);
        o->stairs.push_back(t);
        o->blocks[size_t(j / 20) * (N / 20) + size_t(i / 20)] = 1;
    }
}

// Marks the places where a triangle comes into the way.
void Solid::Maker::lay(const Mesh& m) {
    for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
        const vec3 v[3] = {m.v[m.i[t]].p, m.v[m.i[t + 1]].p, m.v[m.i[t + 2]].p};
        const vec2 q[3] = {toMap(v[0]), toMap(v[1]), toMap(v[2])};
        const float lo = std::min({v[0].y, v[1].y, v[2].y}), hi = std::max({v[0].y, v[1].y, v[2].y});
        const vec2 mid = (q[0] + q[1] + q[2]) / 3;
        const float wide = std::max({length(q[0] - q[1]), length(q[1] - q[2]), length(q[2] - q[0])});
        const vec3 n = cross(v[1] - v[0], v[2] - v[0]);
        const float size = length(n), flat = size > 1e-9f ? std::fabs(n.y) / size : 0;
        const float a2 = cross(q[1] - q[0], q[2] - q[0]);
        const int mat = int(m.v[m.i[t]].mat);
        if (mat == M_LEAF || !holds(mid, wide + 3)) continue;
        const float low = mat == M_HEDGE ? BED : LOW;
        if (flat > .2f) {
            vec2 from(std::min({q[0].x, q[1].x, q[2].x}), std::min({q[0].y, q[1].y, q[2].y})),
                to(std::max({q[0].x, q[1].x, q[2].x}), std::max({q[0].y, q[1].y, q[2].y}));
            const vec2 c0 = this->from;
            for (int j = std::max(0, int(std::floor(from.y - c0.y)));
                 j <= std::min(ROOF - 1, int(std::floor(to.y - c0.y))); j++)
                for (int i = std::max(0, int(std::floor(from.x - c0.x)));
                     i <= std::min(ROOF - 1, int(std::floor(to.x - c0.x))); i++) {
                    const vec2 p = c0 + vec2(float(i) + .5f, float(j) + .5f);
                    const float b1 = cross(p - q[0], q[2] - q[0]) / a2, b2 = cross(q[1] - q[0], p - q[0]) / a2;
                    if (std::min({b1, b2, 1 - b1 - b2}) < -.6f / std::max(wide, .6f)) continue;
                    if (o->tops.empty()) o->tops.assign(size_t(ROOF) * ROOF, -1e9f);
                    float& c = o->tops[size_t(j) * ROOF + size_t(i)];
                    c = std::max(c, clampv(v[0].y + (v[1].y - v[0].y) * b1 + (v[2].y - v[0].y) * b2, lo, hi));
                }
        }
        const float g = floor(mid), slack = wide * .25f;
        const bool upright = flat < .35f || std::fabs(a2) < 1e-4f;
        // beside a wall the ground may lie higher on one side than on the other
        const vec2 over = upright ? normalize(vec2(n.x, -n.z)) * .18f : vec2(0, 0);
        float under = g, upper = g;
        if (upright && std::fabs(lo - g) < 12)
            for (const float f : {floor(mid + over), floor(mid - over)}) {
                under = std::min(under, f);
                upper = std::max(upper, f);
            }
        const bool coarse = lo <= g + HIGH + slack && hi >= g + low - slack;
        if (!coarse && (lo > upper + HIGH + slack || hi < under + low - slack)) continue;
        if (upright) {  // a wall: walk along it
            vec2 d = q[1] - q[0];
            for (vec2 e : {q[2] - q[1], q[0] - q[2]})
                if (length(e) > length(d)) d = e;
            const bool plant = mat == M_HEDGE;
            if (length(d) < 1e-4f) {
                if (lo < g + HIGH && hi > g + low) set(q[0]);
                if (lo < upper + HIGH && hi > under + low) o->lines.mark(q[0], hi, plant ? Outline::WALL : hi - under);
                continue;
            }
            d = normalize(d);
            float s[3], from = 1e9f, to = -1e9f;
            for (int k = 0; k < 3; k++) {
                s[k] = dot(q[k] - q[0], d);
                from = std::min(from, s[k]);
                to = std::max(to, s[k]);
            }
            const int steps = std::max(1, int(std::ceil((to - from) / .13f)));
            float ground = g;
            vec2 wasA, wasB;
            bool on = false;  // the step before was in the way too
            for (int k = 0; k <= steps; k++) {
                const bool before = std::exchange(on, false);
                const float x = lerp(from, to, float(k) / float(steps));
                vec3 c[2];
                int found = 0;
                for (int e = 0; e < 3 && found < 2; e++) {  // where the upright line through x cuts the triangle
                    const int f = (e + 1) % 3;
                    if ((s[e] - x) * (s[f] - x) > 0 || std::fabs(s[f] - s[e]) < 1e-6f) continue;
                    const vec3 p = mix(v[e], v[f], clampv((x - s[e]) / (s[f] - s[e]), 0.f, 1.f));
                    if (found && std::fabs(p.y - c[0].y) < 1e-4f && steps > 1) continue;
                    c[found++] = p;
                }
                if (!found) continue;
                if (found < 2) c[1] = c[0];
                if (k % 8 == 0 || upper - under > .03f || g > w.floorAt(mid) + .03f) {
                    const vec2 p = toMap(mix(c[0], c[1], .5f));
                    const float f = floor(p + over), e = floor(p - over);
                    ground = floor(p);
                    under = std::min({ground, f, e});
                    upper = std::max({ground, f, e});
                }
                if (c[0].y > c[1].y) std::swap(c[0], c[1]);
                const float h = std::max(c[1].y - c[0].y, 1e-4f);
                auto level = [&](float y) { return toMap(mix(c[0], c[1], clampv((y - c[0].y) / h, 0.f, 1.f))); };
                if (coarse && c[0].y <= ground + HIGH && c[1].y >= ground + low) {
                    const vec2 a = level(ground + low), b = level(ground + HIGH);
                    const int r = std::max(1, int(length(b - a) / .13f) + 1);
                    for (int z = 0; z <= r; z++) set(mix(a, b, float(z) / float(r)));
                }
                if (c[0].y > upper + HIGH || c[1].y < under + low) continue;
                const vec2 a = level(under + low), b = level(upper + HIGH);
                const float top = c[1].y, up = plant ? Outline::WALL : top - under;
                const bool leans = length(b - a) > .04f;
                if (leans) o->lines.mark(a, b, top, up);
                if (before) o->lines.mark(wasA, a, top, up);
                else if (!leans) o->lines.mark(a, top, up);
                if (before && (leans || length(wasB - wasA) > .04f)) o->lines.mark(wasB, b, top, up);
                wasA = a, wasB = b, on = true;
            }
        } else {  // a table, the top of a wall: everything under it
            const float x0 = std::min({q[0].x, q[1].x, q[2].x}), x1 = std::max({q[0].x, q[1].x, q[2].x}),
                        y0 = std::min({q[0].y, q[1].y, q[2].y}), y1 = std::max({q[0].y, q[1].y, q[2].y});
            bool any = false;  // most faces are pavements and roofs: a look at a few places tells
            const int few = clampv(int(wide / 1.2f) + 1, 1, 60);
            for (int i = 0; i <= few && !any; i++)
                for (int j = 0; j <= few - i && !any; j++) {
                    const vec3 p =
                        v[0] + (v[1] - v[0]) * (float(i) / float(few)) + (v[2] - v[0]) * (float(j) / float(few));
                    const float h = p.y - floor(toMap(p));
                    any = h > low - .3f && h < HIGH + .3f;
                }
            if (!any) continue;
            for (float y = y0; y <= y1 + .13f; y += .13f)
                for (float x = x0; x <= x1 + .13f; x += .13f) {
                    float ground = 1e9f;
                    for (int k = 0; k < 5; k++) {  // the place, and for the outline four round it
                        const float u = k ? (k & 1 ? .0325f : -.0325f) : 0, z = k ? (k & 2 ? .0325f : -.0325f) : 0;
                        const vec2 p(std::min(x + u, x1), std::min(y + z, y1));
                        const float b1 = cross(p - q[0], q[2] - q[0]) / a2, b2 = cross(q[1] - q[0], p - q[0]) / a2;
                        if (std::min({b1, b2, 1 - b1 - b2}) < -.001f) continue;
                        if (ground > 1e8f) ground = floor(p);
                        const float h = v[0].y + (v[1].y - v[0].y) * b1 + (v[2].y - v[0].y) * b2 - ground;
                        if (h <= low || h >= HIGH) continue;
                        if (!k) set(p);
                        o->lines.mark(p, ground + h, mat == M_HEDGE ? Outline::WALL : h);
                    }
                }
        }
    }
}

void Solid::Maker::houses() {
    Paths walls;
    std::vector<const Building*> here;
    for (auto& b : w.buildings)
        if (b.kind != BK::Canopy && b.kind != BK::Ruin && holds(b.c, b.rad + 4)) {
            here.push_back(&b);
            walls.push_back(toPath(b.fp));
        }
    walls = unite(walls);
    // along the fronts one glides past sills and door frames
    for (auto& p : toPolys(inflate(walls, .2f, true))) o->lines.cover(p);
    for (auto& p : toPolys(inflate(walls, .13f, true))) {
        o->lines.ring(p.outer);
        for (auto& h : p.holes) o->lines.ring(h);
    }
    // nobody is to be inside a house
    for (const Building* b : here) {
        vec2 lo, hi;
        bounds(b->fp, lo, hi);
        std::vector<float> x;
        for (float y = lo.y; y < hi.y; y += CELL) {
            x.clear();
            for (size_t i = 0, j = b->fp.size() - 1; i < b->fp.size(); j = i++)
                if ((b->fp[i].y > y) != (b->fp[j].y > y))
                    x.push_back(b->fp[i].x + (b->fp[j].x - b->fp[i].x) * (y - b->fp[i].y) / (b->fp[j].y - b->fp[i].y));
            std::sort(x.begin(), x.end());
            for (size_t k = 0; k + 1 < x.size(); k += 2)
                for (float u = x[k]; u <= x[k + 1]; u += CELL) set({u, y});
        }
    }
}

void Solid::Maker::things() {
    for (auto& k : w.chunks) {
        if (k.lo.x > to.x + 12 || k.hi.x < from.x - 12 || k.lo.y > to.y + 12 || k.hi.y < from.y - 12) continue;
        for (int t = 0; t < I_COUNT; t++) {
            const Kind& f = kinds[size_t(t)];
            if (f.spots.empty()) continue;
            for (uint32_t i = k.inst[size_t(t)].first, e = i + k.inst[size_t(t)].count; i < e; i++) {
                const Inst& q = w.inst[i];
                if (!holds(toMap(q.p), 12)) continue;
                const float s = isCar(IT(t)) ? 1 : q.s, c = std::cos(q.yaw), n = std::sin(q.yaw);
                auto put = [&](vec2 p) {
                    return toMap({q.p.x + (c * p.x + n * p.y) * s, 0, q.p.z + (c * p.y - n * p.x) * s});
                };
                for (vec2 p : f.spots) set(put(p));
                for (auto& [p, y] : f.surface) o->lines.mark(put(p), q.p.y + y * s, y > LOWISH ? Outline::WALL : y * s);
                for (Ring r : f.shape) {
                    for (vec2& p : r) p = put(p);
                    o->lines.ring(r);
                }
            }
        }
    }
}

bool Solid::Maker::part() {
    const vec2 mid = (from + to) / 2;
    const bool any = length(mid) < MODEL_RADIUS + 100;
    switch (k++) {
        case 0: {
            float level = 1e9f;  // no ground lies lower
            for (float y = from.y; y <= to.y; y += 8)
                for (float x = from.x; x <= to.x; x += 8) level = std::min(level, w.ter.at({x, y}));
            o->lines.open(from - vec2(3, 3), to + vec2(3, 3), level - 8);
            if (any) w.rough(from - vec2(8, 8), to + vec2(8, 8), m);
            return true;
        }
        case 1:
            if (any) houses();
            return true;
        case 2:
            if (any) climb(m);
            return true;
        case 3:
            if (any) lay(m);
            return true;
        default:
            if (any) things();
            if (length(mid) > MODEL_RADIUS - 100)  // the end of the model is a wall as well
                for (auto& p : toPolys(circlePath(MODEL_RADIUS - .6, 720))) o->lines.ring(p.outer);
            o->lines.close();
            return false;
    }
}

void Solid::open(const World& w) {
    static_assert(NCH_ == NCH && ROOF * 5 == N);
    world = &w;
    wards.clear();
    wards.resize(size_t(NCH) * NCH);
    asked.assign(wards.size(), 0);
    // what is repeated all over the model: the places its shape covers, once for every kind
    kinds.assign(I_COUNT, {});
    for (int t = 0; t < I_COUNT; t++) {
        auto& [spots, shape, surface] = kinds[size_t(t)];
        if (isCar(IT(t))) {
            const CarFacts& f = carFacts(CarType(t - I_CARS));
            const float a = f.length / 2 - .08f, b = f.width / 2 - .04f;
            for (float x = -a; x < a + .1f; x += .17f)
                for (float z = -b; z < b + .1f; z += .17f) {
                    const float u = std::max(0.f, std::fabs(x) - a + .35f), v = std::max(0.f, std::fabs(z) - b + .35f);
                    if (u * u + v * v < .13f) spots.push_back({std::min(x, a), std::min(z, b)});
                }
            Ring r;
            for (int k = 0; k < 16; k++) {  // a box with round corners
                const float at = (float(k) + .5f) * PI / 8, R = .4f;
                r.push_back({std::copysign(f.length / 2 - R, std::cos(at)) + R * std::cos(at),
                             std::copysign(f.width / 2 - R, std::sin(at)) + R * std::sin(at)});
            }
            shape.push_back(r);
        } else if (t == I_SHRUB) {
            Ring r;
            for (int k = 0; k < 6; k++) spots.push_back({.22f * std::cos(k * 1.047f), .22f * std::sin(k * 1.047f)});
            for (int k = 0; k < 12; k++) r.push_back({.25f * std::cos(k * .5236f), .25f * std::sin(k * .5236f)});
            spots.push_back({0, 0});
            shape.push_back(r);
        } else {
            Mesh m = propMesh(IT(t), 1);
            if (t < I_TREES) {  // of a tree only the wood
                std::vector<uint32_t> k;
                for (size_t i = 0; i + 2 < m.i.size(); i += 3)
                    if (m.v[m.i[i]].mat == M_BARK) k.insert(k.end(), {m.i[i], m.i[i + 1], m.i[i + 2]});
                m.i = k;
            }
            std::map<std::pair<int, int>, bool> had;
            std::map<std::pair<int, int>, float> fine;  // cells of 4 cm and the top of what is there
            const float F = .04f;
            bool low = false;
            for (size_t i = 0; i + 2 < m.i.size(); i += 3) {
                const vec3 a = m.v[m.i[i]].p, b = m.v[m.i[i + 1]].p, c = m.v[m.i[i + 2]].p;
                if (std::min({a.y, b.y, c.y}) > HIGH || std::max({a.y, b.y, c.y}) < LOW) continue;
                const int n = 1 + int(std::max({length(a - b), length(b - c), length(c - a)}) / F);
                for (int u = 0; u <= n; u++)
                    for (int v = 0; v <= n - u; v++) {
                        const vec3 p = a + (b - a) * (float(u) / float(n)) + (c - a) * (float(v) / float(n));
                        if (p.y < LOW || p.y > HIGH) continue;
                        float& top = fine[{int(std::floor(p.x / F)), int(std::floor(p.z / F))}];
                        top = std::max(top, p.y);
                        if (had.emplace(std::make_pair(int(std::floor(p.x / .12f)), int(std::floor(p.z / .12f))), true)
                                .second)
                            spots.push_back({p.x, p.z});
                    }
            }
            std::vector<vec2> all;
            for (auto& [k, y] : fine) {
                const vec2 p((float(k.first) + .5f) * F, (float(k.second) + .5f) * F);
                all.push_back(p);
                surface.push_back({p, y});
                low |= y < LOWISH;
            }
            if (t < I_TREES || !low) {
                surface.clear();
                shape = Outline::round(all, F);
            }
        }
    }
}

std::vector<int> Solid::missing(vec2 p, float reach) const {
    std::vector<std::pair<float, int>> due;
    const int i0 = std::max(0, cell(p.x - reach) / N), i1 = std::min(NCH - 1, cell(p.x + reach) / N),
              j0 = std::max(0, cell(p.y - reach) / N), j1 = std::min(NCH - 1, cell(p.y + reach) / N);
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            if (wards[size_t(j) * NCH + size_t(i)]) continue;
            const vec2 lo(CH0 + float(i) * CH, CH0 + float(j) * CH),
                d(std::max({0.f, lo.x - p.x, p.x - lo.x - CH}), std::max({0.f, lo.y - p.y, p.y - lo.y - CH}));
            if (length(d) <= reach) due.push_back({length(d), j * NCH + i});
        }
    std::sort(due.begin(), due.end());
    std::vector<int> out;
    for (auto& d : due) out.push_back(d.second);
    return out;
}
void Solid::prepare(vec2 p, float reach) const {
    const std::vector<int> due = missing(p, reach);
    parallel(int(due.size()), [&](int k) {
        Maker m(*this, due[size_t(k)]);
        while (m.part()) {}
        wards[size_t(due[size_t(k)])] = std::move(m.o);
    });
}
Chore Solid::next(vec2 p, float reach) const {
    for (int k : missing(p, reach)) {
        if (asked[size_t(k)]) continue;
        asked[size_t(k)] = 1;
        return [this, k, m = std::make_shared<Maker>(*this, k)] {
            if (m->part()) return true;
            tray.put({k, std::move(m->o)});
            return false;
        };
    }
    return nullptr;
}
bool Solid::collect() const {
    std::pair<int, std::unique_ptr<Ward>> t;
    bool some = false;
    while (tray.take(t)) {
        auto& w = wards[size_t(t.first)];
        if (!w) w = std::move(t.second);  // else somebody could not wait for it
        some = true;
    }
    return some;
}
bool Solid::ready(vec2 p, float reach) const { return missing(p, reach).empty(); }

// A row of cells as bits, the first one lowest.
uint32_t Solid::row(int i, int j, int n) const {
    if (i < 0 || j < 0 || i + n > SIDE || j >= SIDE) return ~0u;
    uint32_t out = 0;
    for (int got = 0; got < n;) {
        const int x = (i + got) % N, take = std::min({n - got, N - x, 64 - x % 64});
        const uint64_t v = ward(i + got, j)->bits[(size_t(j % N) * N + size_t(x)) / 64] >> (x % 64);
        out |= uint32_t(v & ((uint64_t(1) << take) - 1)) << got;
        got += take;
    }
    return out;
}

bool Solid::room(vec2 p, float r) const {
    const int k = int(std::ceil(r / CELL)), ci = cell(p.x), cj = cell(p.y);
    for (int j = cj - k; j <= cj + k; j++) {
        uint32_t m = row(ci - k, j, 2 * k + 1);
        for (int i = ci - k; m; i++, m >>= 1) {
            if (!(m & 1)) continue;
            const vec2 lo(float(i) * CELL + CH0, float(j) * CELL + CH0);
            const vec2 q(clampv(p.x, lo.x, lo.x + CELL), clampv(p.y, lo.y, lo.y + CELL));
            if (length(q - p) < r) return false;
        }
    }
    return true;
}

// Pushes a round body out of whatever it touches; false when it is wedged in.
bool Solid::clear(vec2& q, float r) const {
    const int k = int(std::ceil(r / CELL));
    for (int turn = 0; turn < 5; turn++) {
        float deep = 0;
        vec2 out(0, 0);
        const int ci = cell(q.x), cj = cell(q.y);
        for (int j = cj - k; j <= cj + k; j++) {
            uint32_t m = row(ci - k, j, 2 * k + 1);
            for (int i = ci - k; m; i++, m >>= 1) {
                if (!(m & 1)) continue;
                const vec2 lo(float(i) * CELL + CH0, float(j) * CELL + CH0);
                const vec2 c(clampv(q.x, lo.x, lo.x + CELL), clampv(q.y, lo.y, lo.y + CELL)), d = q - c;
                const float l = length(d);
                if (l >= r || r - l <= deep) continue;
                deep = r - l;
                out = l > 1e-4f ? d / l : normalize(q - lo - vec2(CELL / 2, CELL / 2));
            }
        }
        if (deep < .002f) return true;
        q += out * (deep + .001f);
    }
    return room(q, r - .02f);
}

vec2 Solid::slide(vec2 a, vec2 b, float r) const {
    const float all = length(b - a);
    if (all < 1e-6f) {  // somebody may have been pushed into a wall
        clear(a, r);
        return a;
    }
    const int n = std::max(1, int(std::ceil(all / .1f)));
    const vec2 step = (b - a) / float(n);
    vec2 p = a;
    float z = world->footAt(p);
    for (int s = 0; s < n; s++) {
        bool done = false;
        for (float turn : {0.f, .5f, -.5f, 1.f, -1.f, 1.45f, -1.45f}) {  // along a ledge that is too high or too deep
            const float c = std::cos(turn), t = std::sin(turn);
            vec2 q = p + vec2(step.x * c - step.y * t, step.x * t + step.y * c) * (turn == 0 ? 1.f : c);
            if (!clear(q, r)) continue;
            const float h = world->footAt(q);
            if (std::fabs(h - z) > LEDGE) continue;
            p = q;
            z = h;
            done = true;
            break;
        }
        if (!done) break;
    }
    return p;
}

vec2 Solid::nearest(vec2 p, float r, float within) const {
    if (room(p, r)) return p;
    for (float d = .25f; d < within; d += .25f)
        for (int k = 0, n = std::max(8, int(d * 12)); k < n; k++) {
            const float a = 2 * PI * float(k) / float(n);
            const vec2 q = p + vec2(std::cos(a), std::sin(a)) * d;
            if (room(q, r)) return q;
        }
    return p;
}

}  // namespace vv
