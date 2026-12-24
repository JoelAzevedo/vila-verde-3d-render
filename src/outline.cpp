#include "outline.h"

namespace vv {

namespace {
struct Corner {
    int x, y;
    bool higher;  // along the way on from here stands something of a higher class
};
// Goes once round something solid that is kept on the left, from the lower edge of the cell i, j to the right, and
// hands over every edge of a cell: where it begins, and its direction in quarter turns.
template <class Solid, class Visit>
void walkRound(int i, int j, Solid solid, Visit visit) {
    static const int DX[] = {1, 0, -1, 0}, DY[] = {0, 1, 0, -1};
    // the cells ahead of a corner, to the left and to the right of the direction
    static const int LX[] = {0, -1, -1, 0}, LY[] = {0, 0, -1, -1}, RX[] = {0, 0, -1, -1}, RY[] = {-1, 0, 0, -1};
    int x = i, y = j, d = 0;
    do {
        visit(x, y, d);
        x += DX[d];
        y += DY[d];
        if (solid(x + RX[d], y + RY[d])) d = (d + 3) & 3;
        else if (!solid(x + LX[d], y + LY[d])) d = (d + 1) & 3;
    } while (x != i || y != j || d != 0);
}
// Leaves out the corners that lie within `tol` of the straight line between those that stay.
void straighten(const std::vector<vec2>& p, size_t a, size_t b, float tol, std::vector<uint8_t>& keep) {
    std::vector<std::pair<size_t, size_t>> todo = {{a, b}};
    while (!todo.empty()) {
        const auto [s, e] = todo.back();
        todo.pop_back();
        float most = tol;
        size_t at = 0;
        for (size_t k = s + 1; k < e; k++)
            if (const float d = distToSegment(p[k], p[s], p[e]); d > most) most = d, at = k;
        if (!at) continue;
        keep[at] = 1;
        todo.push_back({s, at});
        todo.push_back({at, e});
    }
}
std::vector<vec2> straight(const std::vector<vec2>& p, bool closed, float tol) {
    std::vector<vec2> q = p;
    if (closed) {  // cut open where two corners lie far apart
        size_t s = 0;
        for (size_t k = 1; k < q.size(); k++)
            if (q[k].x + q[k].y < q[s].x + q[s].y) s = k;
        std::rotate(q.begin(), q.begin() + std::ptrdiff_t(s), q.end());
        q.push_back(q[0]);
    }
    std::vector<uint8_t> keep(q.size(), 0);
    keep.front() = keep.back() = 1;
    if (closed) {
        size_t far = 0;
        for (size_t k = 1; k + 1 < q.size(); k++)
            if (length(q[k] - q[0]) > length(q[far] - q[0])) far = k;
        keep[far] = 1;
        straighten(q, 0, far, tol, keep);
        straighten(q, far, q.size() - 1, tol, keep);
    } else straighten(q, 0, q.size() - 1, tol, keep);
    std::vector<vec2> out;
    for (size_t k = 0; k < q.size(); k++)
        if (keep[k]) out.push_back(q[k]);
    return out;
}
}  // namespace

void Outline::open(vec2 from_, vec2 to, float level_) {
    lo = from_;
    level = level_;
    bw = int((to.x - lo.x) / (CELL * B)) + 1;
    bh = int((to.y - lo.y) / (CELL * B)) + 1;
    at.assign(size_t(bw) * size_t(bh), -1);
    blocks.clear();
    lines.clear();
    lows.clear();
}
uint16_t Outline::value(float top, float up) const {
    if (up > TALL) return HIGH;
    return uint16_t((up < 1.25f ? LOW : WAIST) | clampv(int((top - level) * 50 + .5f), 0, int(HEIGHT)));
}
void Outline::raise(int i, int j, uint16_t v) {
    if (i < 0 || j < 0 || i >= bw * B || j >= bh * B) return;
    int& b = at[size_t(j / B) * size_t(bw) + size_t(i / B)];
    if (b < 0) {
        b = int(blocks.size());
        blocks.emplace_back();
        blocks.back().fill(0);
    }
    uint16_t& o = blocks[size_t(b)][size_t(j % B) * B + size_t(i % B)];
    o = std::max(o, v);
}
void Outline::mark(vec2 p, float top, float up) { raise(cell(p.x, lo.x), cell(p.y, lo.y), value(top, up)); }
void Outline::mark(vec2 a, vec2 b, float top, float up) {
    const uint16_t v = value(top, up);
    const int n = std::max(1, int(length(b - a) / (CELL * .5f)) + 1);
    int li = -1, lj = -1;
    for (int k = 0; k <= n; k++) {
        const vec2 p = mix(a, b, float(k) / float(n));
        const int i = cell(p.x, lo.x), j = cell(p.y, lo.y);
        if (i != li || j != lj) raise(i, j, v);
        li = i, lj = j;
    }
}
void Outline::cover(const Poly& p) {
    vec2 a, b;
    bounds(p.outer, a, b);
    std::vector<float> x;
    for (int j = cell(a.y, lo.y); j <= cell(b.y, lo.y); j++) {
        const float y = lo.y + (float(j) + .5f) * CELL;
        x.clear();
        auto cut = [&](const Ring& r) {
            for (size_t i = 0, k = r.size() - 1; i < r.size(); k = i++)
                if ((r[i].y > y) != (r[k].y > y))
                    x.push_back(r[i].x + (r[k].x - r[i].x) * (y - r[i].y) / (r[k].y - r[i].y));
        };
        cut(p.outer);
        for (auto& h : p.holes) cut(h);
        std::sort(x.begin(), x.end());
        for (size_t k = 0; k + 1 < x.size(); k += 2)
            for (int i = cell(x[k], lo.x); i <= cell(x[k + 1], lo.x); i++) raise(i, j, COVERED);
    }
}
void Outline::ring(const Ring& r) {
    for (size_t k = 0; k < r.size(); k++) lines.push_back({r[k], r[(k + 1) % r.size()], WALL, WALL});
}
void Outline::add(const std::vector<vec2>& p, bool closed, float tol, const std::function<float(vec2)>* top) {
    const std::vector<vec2> q = straight(p, closed, tol);
    std::vector<float> y(q.size(), WALL);
    if (top)
        for (size_t k = 0; k < q.size(); k++) y[k] = (*top)(q[k]);
    for (size_t k = 0; k + 1 < q.size(); k++) lines.push_back({q[k], q[k + 1], y[k], y[k + 1]});
}

std::vector<Ring> Outline::round(const std::vector<vec2>& spots, float cell) {
    std::vector<Ring> out;
    if (spots.empty()) return out;
    vec2 a = spots[0], b = a;
    for (vec2 p : spots) a = {std::min(a.x, p.x), std::min(a.y, p.y)}, b = {std::max(b.x, p.x), std::max(b.y, p.y)};
    a = a - vec2(cell, cell) * 1.5f;
    const int w = int((b.x - a.x) / cell) + 3, h = int((b.y - a.y) / cell) + 3;
    std::vector<uint8_t> on(size_t(w) * size_t(h), 0), seen(on);
    for (vec2 p : spots) on[size_t((p.y - a.y) / cell) * size_t(w) + size_t((p.x - a.x) / cell)] = 1;
    auto solid = [&](int i, int j) { return i >= 0 && j >= 0 && i < w && j < h && on[size_t(j * w + i)]; };
    for (int j = 1; j < h; j++)
        for (int i = 0; i < w; i++) {
            if (!solid(i, j) || solid(i, j - 1) || seen[size_t(j * w + i)]) continue;
            std::vector<vec2> p;
            int last = -1;
            walkRound(i, j, solid, [&](int x, int y, int d) {
                if (d == 0) seen[size_t(y * w + x)] = 1;
                if (d != last) p.push_back({a.x + float(x) * cell, a.y + float(y) * cell});
                last = d;
            });
            float area = 0;
            for (size_t k = 0; k < p.size(); k++) area += cross(p[k], p[(k + 1) % p.size()]);
            if (area < 0) continue;  // a hole
            Ring r = straight(p, true, cell * 1.5f);
            r.pop_back();
            out.push_back(r);
        }
    return out;
}

// Nobody gets through a gap of 60 cm: everything grows by three cells and shrinks again. A railing becomes one piece.
void Outline::closeGaps(Bits& s) const {
    Bits t(s.size());
    for (const uint32_t flip : {0u, ~0u}) {  // to shrink something is to grow what is around it
        for (int bj = 0; bj < bh; bj++)
            for (int bi = 0; bi < bw; bi++) {
                const int b = block(bi, bj), l = block(bi - 1, bj), r = block(bi + 1, bj);
                if (b < 0) continue;
                for (size_t y = 0; y < B; y++) {
                    const uint32_t w = s[size_t(b)][y] ^ flip, L = (l < 0 ? 0 : s[size_t(l)][y]) ^ flip,
                                   R = (r < 0 ? 0 : s[size_t(r)][y]) ^ flip;
                    t[size_t(b)][y] = w | w << 1 | w << 2 | w << 3 | w >> 1 | w >> 2 | w >> 3 | L >> 31 | L >> 30 |
                                      L >> 29 | R << 31 | R << 30 | R << 29;
                }
            }
        for (int bj = 0; bj < bh; bj++)
            for (int bi = 0; bi < bw; bi++) {
                const int b = block(bi, bj), d = block(bi, bj - 1), u = block(bi, bj + 1);
                if (b < 0) continue;
                for (int y = 0; y < B; y++) {
                    uint32_t w = 0;
                    for (int v = y - 3; v <= y + 3; v++) {
                        const int o = v < 0 ? d : v >= B ? u : b;
                        w |= o < 0 ? flip : t[size_t(o)][size_t((v + B) % B)];
                    }
                    s[size_t(b)][size_t(y)] = w ^ flip;
                }
            }
    }
}

void Outline::close() {
    const float TOL = CELL * 1.6f;
    {  // what grows has to find a place in the blocks round it
        std::vector<uint8_t> had(at.size());
        for (size_t n = 0; n < at.size(); n++) had[n] = at[n] >= 0;
        for (int bj = 0; bj < bh; bj++)
            for (int bi = 0; bi < bw; bi++) {
                bool near = false;
                for (int v = std::max(0, bj - 1); v <= std::min(bh - 1, bj + 1); v++)
                    for (int u = std::max(0, bi - 1); u <= std::min(bw - 1, bi + 1); u++)
                        near |= had[size_t(v) * size_t(bw) + size_t(u)] != 0;
                int& b = at[size_t(bj) * size_t(bw) + size_t(bi)];
                if (!near || b >= 0) continue;
                b = int(blocks.size());
                blocks.emplace_back();
                blocks.back().fill(0);
            }
    }
    auto top = [&](int i, int j, uint16_t least) {  // the highest thing within two cells that has a top
        uint16_t most = 0;
        for (int v = -2; v <= 2; v++)
            for (int u = -2; u <= 2; u++)
                if (const uint16_t c = code(i + u, j + v); c >= least && c < HIGH) most = std::max(most, c);
        return level + float(most & HEIGHT) * .02f;
    };
    auto place = [&](const Corner& c) { return lo + vec2(float(c.x) * CELL, float(c.y) * CELL); };
    std::vector<Corner> way;
    std::vector<vec2> p;
    Bits above(blocks.size()), any(blocks.size()), seen(blocks.size());
    for (auto& b : above) b.fill(0);
    // round everything high, then round what reaches at least to the waist, then round all of it
    for (const uint16_t least : {uint16_t(HIGH), uint16_t(WAIST), uint16_t(LOW)}) {
        for (size_t b = 0; b < blocks.size(); b++)
            for (size_t y = 0; y < B; y++) {
                uint32_t w = 0;
                for (size_t x = 0; x < B; x++) {
                    const uint16_t c = blocks[b][y * B + x];
                    w |= uint32_t(c >= least && c != COVERED) << x;
                }
                any[b][y] = w;
            }
        closeGaps(any);
        if (least < HIGH) {  // the lowest stones of a high wall may stand out a little: nothing to stand on
            Bits beside = above;
            eachBlock([&](int bi, int bj, size_t b) {
                for (int y = 0; y < B; y++)
                    for (uint32_t w = any[b][size_t(y)] & ~above[b][size_t(y)]; w; w &= w - 1) {
                        const int x = __builtin_ctz(w), i = bi * B + x, j = bj * B + y;
                        bool found = false;
                        for (int v = -1; v < 2; v++)
                            for (int u = -1; u < 2; u++) found |= on(above, i + u, j + v);
                        if (found) beside[b][size_t(y)] |= 1u << x;
                    }
            });
            above = beside;
            for (size_t b = 0; b < any.size(); b++)
                for (size_t y = 0; y < B; y++) any[b][y] |= above[b][y];
        }
        const std::function<float(vec2)> height = [&](vec2 q) { return top(cell(q.x, lo.x), cell(q.y, lo.y), least); };
        for (auto& b : seen) b.fill(0);
        auto solid = [&](int i, int j) { return on(any, i, j); };
        eachBlock([&](int bi, int bj, size_t b) {
            for (int k = 0; k < B * B; k++) {
                const int i = bi * B + k % B, j = bj * B + k / B;
                if (!(any[b][size_t(k / B)] >> (k % B) & 1) || solid(i, j - 1) || seen[b][size_t(k / B)] >> (k % B) & 1)
                    continue;
                way.clear();
                int last = -1;
                walkRound(i, j, solid, [&](int x, int y, int d) {
                    static const int SX[] = {0, -1, -1, 0}, SY[] = {0, 0, -1, -1};  // the cell on the left
                    const bool h = on(above, x + SX[d], y + SY[d]);
                    if (d == 0) seen[size_t(block(x / B, y / B))][size_t(y % B)] |= 1u << (x % B);
                    if (d != last || h != way.back().higher) way.push_back({x, y, h});
                    last = d;
                });
                p.clear();
                size_t s = 0;  // where a stretch begins that has its lines already
                while (s < way.size() && !way[s].higher) s++;
                if (s == way.size()) {
                    for (auto& c : way) p.push_back(place(c));
                    add(p, true, TOL, least < HIGH ? &height : nullptr);
                    continue;
                }
                for (size_t n = 1; n <= way.size(); n++) {
                    const Corner& c = way[(s + n) % way.size()];
                    if (!c.higher || !p.empty()) p.push_back(place(c));
                    if (!c.higher || p.empty()) continue;
                    add(p, false, TOL, &height);
                    p.clear();
                }
            }
        });
        if (least < HIGH)
            eachBlock([&](int bi, int bj, size_t b) {
                for (int y = 0; y < B; y++)
                    for (uint32_t w = any[b][size_t(y)] & ~above[b][size_t(y)]; w; w &= w - 1) {
                        const int x = __builtin_ctz(w), i = bi * B + x, j = bj * B + y;
                        const uint16_t c = blocks[b][size_t(y) * B + size_t(x)];
                        lows.push_back({uint32_t(j) * uint32_t(bw * B) + uint32_t(i),
                                        c >= least && c < HIGH ? level + float(c & HEIGHT) * .02f : top(i, j, least)});
                    }
            });
        above = any;
    }
    std::sort(lows.begin(), lows.end(), [](const Low& a, const Low& b) { return a.k < b.k; });
    anyLow.assign(at.size(), 0);
    for (auto& l : lows) {
        const uint32_t i = l.k % uint32_t(bw * B), j = l.k / uint32_t(bw * B);
        anyLow[size_t(j / B) * size_t(bw) + size_t(i / B)] = 1;
    }
    std::vector<Block>().swap(blocks);
    std::vector<int>().swap(at);
    sort();
}

void Outline::sort() {
    sw = int(float(bw * B) * CELL / SQUARE) + 1;
    sh = int(float(bh * B) * CELL / SQUARE) + 1;
    from.assign(size_t(sw) * size_t(sh) + 1, 0);
    auto each = [&](auto f) {
        const float half = SQUARE * .7072f + REACH;
        for (size_t k = 0; k < lines.size(); k++) {
            const Line& l = lines[k];
            const int i0 = int(std::floor((std::min(l.a.x, l.b.x) - REACH - lo.x) / SQUARE)),
                      i1 = int(std::floor((std::max(l.a.x, l.b.x) + REACH - lo.x) / SQUARE)),
                      j0 = int(std::floor((std::min(l.a.y, l.b.y) - REACH - lo.y) / SQUARE)),
                      j1 = int(std::floor((std::max(l.a.y, l.b.y) + REACH - lo.y) / SQUARE));
            for (int j = std::max(0, j0); j <= std::min(sh - 1, j1); j++)
                for (int i = std::max(0, i0); i <= std::min(sw - 1, i1); i++) {
                    const vec2 mid = lo + vec2((float(i) + .5f) * SQUARE, (float(j) + .5f) * SQUARE);
                    if (distToSegment(mid, l.a, l.b) < half) f(size_t(j) * size_t(sw) + size_t(i), uint32_t(k));
                }
        }
    };
    each([&](size_t s, uint32_t) { from[s + 1]++; });
    for (size_t k = 1; k < from.size(); k++) from[k] += from[k - 1];
    which.resize(from.back());
    std::vector<uint32_t> next(from.begin(), from.end() - 1);
    each([&](size_t s, uint32_t k) { which[next[s]++] = k; });
}

bool Outline::clear(vec2& p, float r, float over, std::vector<vec2>* pushed) const {
    float deep = 0;
    for (int turn = 0; turn < 12; turn++) {
        const int i = int(std::floor((p.x - lo.x) / SQUARE)), j = int(std::floor((p.y - lo.y) / SQUARE));
        if (i < 0 || j < 0 || i >= sw || j >= sh) return true;
        const size_t s = size_t(j) * size_t(sw) + size_t(i);
        deep = 0;
        vec2 out;
        for (uint32_t k = from[s]; k < from[s + 1]; k++) {
            const Line& l = lines[which[k]];
            float t;
            const float d = distToSegment(p, l.a, l.b, &t);
            if (d >= r || r - d <= deep) continue;
            if (l.ya < WALL && lerp(l.ya, l.yb, t) <= over) continue;
            deep = r - d;
            out = d > 1e-5f ? (p - mix(l.a, l.b, t)) / d : perpR(normalize(l.b - l.a));
        }
        if (deep < 1e-4f) return true;
        p += out * (deep + 5e-5f);
        if (pushed) pushed->push_back(out);
    }
    return deep < .01f;
}

bool Outline::room(vec2 p, float r, float over) const {
    const int i = int(std::floor((p.x - lo.x) / SQUARE)), j = int(std::floor((p.y - lo.y) / SQUARE));
    if (i < 0 || j < 0 || i >= sw || j >= sh) return true;
    const size_t s = size_t(j) * size_t(sw) + size_t(i);
    for (uint32_t k = from[s]; k < from[s + 1]; k++) {
        const Line& l = lines[which[k]];
        float t;
        if (distToSegment(p, l.a, l.b, &t) < r && (l.ya == WALL || lerp(l.ya, l.yb, t) > over)) return false;
    }
    return true;
}

float Outline::top(vec2 p, float r, float most) const {
    const int W = bw * B, i0 = cell(p.x - r, lo.x), i1 = cell(p.x + r, lo.x), j0 = cell(p.y - r, lo.y),
              j1 = cell(p.y + r, lo.y);
    float best = -WALL;
    if (i0 < 0 || j0 < 0 || i1 >= W || j1 >= bh * B || lows.empty()) return best;
    bool any = false;
    for (int j = j0 / B; j <= j1 / B; j++)
        for (int i = i0 / B; i <= i1 / B; i++) any |= anyLow[size_t(j) * size_t(bw) + size_t(i)] != 0;
    if (!any) return best;
    for (int j = j0; j <= j1; j++) {
        const uint32_t row = uint32_t(j) * uint32_t(W);
        for (auto l = std::lower_bound(lows.begin(), lows.end(), row + uint32_t(i0),
                                       [](const Low& a, uint32_t k) { return a.k < k; });
             l != lows.end() && l->k <= row + uint32_t(i1); ++l) {
            const vec2 c = lo + vec2((float(l->k - row) + .5f) * CELL, (float(j) + .5f) * CELL);
            if (l->y <= most && l->y > best && length(c - p) < r) best = l->y;
        }
    }
    return best;
}

}  // namespace vv
