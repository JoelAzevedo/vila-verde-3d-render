#include "ways.h"

namespace vv {

constexpr float STEP = .5f, UNIT = 8;  // metres of a cell; one byte holds the effort in eighths
constexpr float SHOULDER = .24f;
constexpr int LEDGE = 21;  // 42 cm up or down from one cell to the next is too much

vec2 Ways::centre(int i, int j) {
    return vec2(float(i) + .5f, float(j) + .5f) * STEP - vec2(STEP, STEP) * float(T * SIDE / 2);
}
int Ways::ix(float v) { return int(std::floor(v / STEP)) + T * SIDE / 2; }

void Ways::build(const World& w) {
    static_assert(T * SIDE * STEP / 2 > MODEL_RADIUS);
    world = &w;
    squares.clear();
    squares.resize(size_t(SIDE) * SIDE);
    asked.assign(squares.size(), 0);
    cost.assign(size_t(W) * W, 0);
    guess.assign(size_t(W) * W, 0);
    from.assign(size_t(W) * W, 0);
    seen.assign(size_t(W) * W, 0);
    round = 0;
}

const Crossing* Ways::crossing(vec2 p, float margin) const {
    for (auto& c : world->crossings) {
        const vec2 r = p - c.p;
        if (std::fabs(dot(r, c.d)) < 1.9f + margin && std::fabs(cross(c.d, r)) < c.half + 1 + margin) return &c;
    }
    return nullptr;
}

void Ways::look(Square& q, int si, int sj, int from_, int to_) const {
    const World& w = *world;
    const vec2 lo = centre(si * T, sj * T), mid = lo + vec2(T, T) * (STEP / 2);
    std::vector<const Crossing*> zebra;
    for (auto& c : w.crossings)
        if (length(c.p - mid) < T * STEP * .75f + c.half + 3) zebra.push_back(&c);
    std::vector<const Area*> parking;
    for (auto& a : w.areas) {
        if (a.kind != AK::Parking) continue;
        vec2 p, q0;
        bounds(a.p.outer, p, q0);
        if (p.x < lo.x + T * STEP && q0.x > lo.x && p.y < lo.y + T * STEP && q0.y > lo.y) parking.push_back(&a);
    }
    for (int j = from_; j < to_; j++)
        for (int i = 0; i < T; i++) {
            const size_t at = size_t(j) * T + size_t(i);
            q.effort[at] = 0;
            q.height[at] = 0;
            const int ci = si * T + i, cj = sj * T + j;
            const vec2 p = centre(ci, cj);
            const uint8_t o = w.occ.get(p);
            const bool road = (o & OC_ROAD) != 0, hard = (o & (OC_ROAD | OC_WALK | OC_PATH)) != 0;
            if (!w.in(p, 3) || (o & OC_BUILD) || ((o & OC_WATER) && !hard)) continue;
            const bool wide = w.solid.room(p, .8f);
            if (!wide && !w.solid.room(p, SHOULDER)) continue;
            float e = 16;  // land that belongs to somebody
            if (o & OC_WALK) e = 1;
            else if (o & OC_PATH) e = 1.1f;
            else if (road) {
                e = 7;
                for (int k = 0; k < 8; k++) {  // along the edge of a lane without pavements
                    const uint8_t n = w.occ.get(p + vec2(std::cos(k * PI / 4), std::sin(k * PI / 4)) * 1.3f);
                    if (!(n & OC_ROAD)) e = 3;
                }
                for (auto* a : parking)
                    if (e > 2.2f && inside(a->p, p)) e = 2.2f;
                for (auto* c : zebra)
                    if (std::fabs(dot(p - c->p, c->d)) < 1.7f && std::fabs(cross(c->d, p - c->p)) < c->half + .8f)
                        e = 1.2f;
            } else if (o & OC_LOT) e = 28;
            else if (o & OC_AREA) e = 4;
            const float z = w.footAt(p), up = z - w.floorAt(p);
            if (up > .24f && up < .42f && !(o & (OC_WALK | OC_PATH))) e *= 5;  // a flower bed, not a stair
            e *= wide ? 1.f : w.solid.room(p, .5f) ? 1.2f : 1.6f;              // nobody likes to scrape along a wall
            q.effort[at] = uint8_t(clampv(e * UNIT, 1.f, 255.f));
            q.height[at] = int16_t(z * 50);
        }
}

bool Ways::known(int i, int j) const {
    return world->solid.ready(centre(i * T, j * T) + vec2(T, T) * (STEP / 2), T * STEP * .72f + 2);
}
Chore Ways::next(vec2 p, float reach) {
    if (++made > 5000) {  // whoever has come far leaves the old squares behind
        made = 0;
        for (size_t k = 0; k < squares.size(); k++)
            if (length(centre(int(k % SIDE) * T, int(k / SIDE) * T) - p) > 700 && squares[k])
                squares[k].reset(), asked[k] = 0;
    }
    const int si = ix(p.x) / T, sj = ix(p.y) / T, R = int(reach / (T * STEP)) + 1;
    for (int r = 0; r <= R; r++)
        for (int v = -r; v <= r; v++)
            for (int u = -r; u <= r; u += std::abs(v) == r || !r ? 1 : 2 * r) {
                const int i = si + u, j = sj + v, k = j * SIDE + i;
                if (i < 0 || j < 0 || i >= SIDE || j >= SIDE || squares[size_t(k)] || asked[size_t(k)] || !known(i, j))
                    continue;
                asked[size_t(k)] = 1;
                return [this, i, j, k, row = 0,
                        q = std::make_shared<std::unique_ptr<Square>>(std::make_unique<Square>())]() mutable {
                    look(**q, i, j, row, row + 16);
                    if ((row += 16) < T) return true;
                    tray.put({k, std::move(*q)});
                    return false;
                };
            }
    return nullptr;
}
void Ways::collect() {
    std::pair<int, std::unique_ptr<Square>> t;
    while (tray.take(t)) squares[size_t(t.first)] = std::move(t.second);
}

uint8_t Ways::cell(int i, int j, int* height) const {
    if (i < 0 || j < 0 || i >= SIDE * T || j >= SIDE * T) return 0;
    const size_t k = size_t(j / T) * SIDE + size_t(i / T);
    if (!squares[k]) {
        if (!atOnce) {
            beyond = true;
            return 0;
        }
        squares[k] = std::make_unique<Square>();
        look(*squares[k], i / T, j / T, 0, T);
    }
    const size_t at = size_t(j % T) * T + size_t(i % T);
    if (height) *height = squares[k]->height[at];
    return squares[k]->effort[at];
}
float Ways::effort(vec2 p) const { return float(cell(ix(p.x), ix(p.y))) / UNIT; }

float Ways::along(vec2 a, vec2 b) const {
    const float l = length(b - a);
    const int n = std::max(1, int(std::ceil(l / .3f)));
    float sum = 0;
    int last = 0;
    for (int k = 0; k <= n; k++) {
        const vec2 p = mix(a, b, float(k) / float(n));
        int z = 0;
        const uint8_t e = cell(ix(p.x), ix(p.y), &z);
        if (!e || (k && std::abs(z - last) > LEDGE)) return -1;
        last = z;
        sum += float(e) / UNIT;
    }
    return sum / float(n + 1) * l;
}

void Ways::put(int i, int j, float c, uint8_t way) {
    const size_t k = size_t(j) * W + size_t(i);
    if (seen[k] == round && cost[k] <= c) return;
    seen[k] = round;
    cost[k] = c;
    from[k] = way;
    const float u = float(std::abs(i - bi)), v = float(std::abs(j - bj));
    guess[k] = c + STEP * (std::max(u, v) + .4142f * std::min(u, v)) * 1.25f;
    open.push_back({guess[k], int(k)});
    std::push_heap(open.begin(), open.end(), std::greater<>());
}
static const int U[8] = {1, 1, 0, -1, -1, -1, 0, 1}, V[8] = {0, 1, 1, 1, 0, -1, -1, -1};

bool Ways::begin(vec2 a, vec2 b, uint32_t taste) {
    const vec2 mid = (a + b) / 2;
    oi = ix(mid.x) - W / 2;
    oj = ix(mid.y) - W / 2;
    auto spot = [&](vec2 p, int& i, int& j) {  // the closest cell where one can stand
        const int pi = ix(p.x), pj = ix(p.y);
        for (int r = 0; r < 4; r++)
            for (int v = -r; v <= r; v++)
                for (int u = -r; u <= r; u++)
                    if (std::max(std::abs(u), std::abs(v)) == r && cell(pi + u, pj + v)) {
                        i = pi + u - oi;
                        j = pj + v - oj;
                        return i > 0 && j > 0 && i < W - 1 && j < W - 1;
                    }
        return false;
    };
    int ai, aj;
    beyond = false;
    open.clear();
    if (!spot(a, ai, aj) || !spot(b, bi, bj)) return false;
    round++;
    liking = taste;
    left = 40000;
    put(ai, aj, 0, 8);
    return true;
}
int Ways::search(int cells) {
    while (!open.empty() && left-- > 0) {
        if (cells-- <= 0) return 0;
        std::pop_heap(open.begin(), open.end(), std::greater<>());
        const auto top = open.back();
        open.pop_back();
        const int i = top.second % W, j = top.second / W;
        const size_t k = size_t(top.second);
        if (top.first > guess[k] + 1e-4f) continue;
        if (i == bi && j == bj) return 1;
        int z = 0;
        const float here = float(cell(oi + i, oj + j, &z));
        for (int d = 0; d < 8; d++) {
            const int u = i + U[d], v = j + V[d];
            if (u < 1 || v < 1 || u >= W - 1 || v >= W - 1) continue;
            int up = 0;
            const uint8_t c = cell(oi + u, oj + v, &up);
            if (!c || std::abs(up - z) > LEDGE || ((d & 1) && (!cell(oi + i, oj + v) || !cell(oi + u, oj + j))))
                continue;
            const uint64_t h =
                mix64((uint64_t(uint32_t((oi + u) >> 4)) << 40) ^ (uint64_t(uint32_t((oj + v) >> 4)) << 16) ^ liking);
            const float like = 1 + .3f * float(h & 255) / 255;
            put(u, v, cost[k] + (here + float(c)) / (2 * UNIT) * STEP * (d & 1 ? 1.4142f : 1.f) * like, uint8_t(d));
        }
    }
    return -1;
}
bool Ways::find(vec2 a, vec2 b, uint32_t taste, std::vector<vec2>& out) {
    out.clear();
    if (!begin(a, b, taste) || search(1 << 30) < 1) return false;
    result(out);
    return true;
}
void Ways::result(std::vector<vec2>& out) const {
    out.clear();
    std::vector<vec2> all;
    for (int i = bi, j = bj;;) {
        all.push_back(centre(oi + i, oj + j));
        const uint8_t d = from[size_t(j) * W + size_t(i)];
        if (d > 7) break;
        i -= U[d];
        j -= V[d];
    }
    std::reverse(all.begin(), all.end());
    // straighten it out wherever that costs nothing
    std::vector<float> sum(all.size(), 0);
    for (size_t k = 1; k < all.size(); k++)
        sum[k] = sum[k - 1] + (effort(all[k]) + effort(all[k - 1])) / 2 * length(all[k] - all[k - 1]);
    size_t k = 0;
    out.push_back(all[0]);
    while (k + 1 < all.size()) {
        size_t good = k + 1;
        for (size_t reach = 48; reach > 1; reach = reach * 2 / 3) {
            const size_t t = std::min(all.size() - 1, k + reach);
            if (t <= good) break;
            const float e = along(all[k], all[t]);
            if (e >= 0 && e <= (sum[t] - sum[k]) * 1.02f + .2f) {
                good = t;
                break;
            }
        }
        k = good;
        out.push_back(all[k]);
    }
}

}  // namespace vv
