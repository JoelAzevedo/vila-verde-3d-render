// Where the model ends, and how high the ground lies: measured by satellites, and by surveyors in the town.
#include <sstream>

#include "world.h"

namespace vv {

bool World::meets(const Ring& r) {
    for (size_t i = 0; i < r.size(); i++)
        if (distToSegment({0, 0}, r[i], r[(i + 1) % r.size()]) < MODEL_RADIUS) return true;
    return r.size() > 2 && inside(r, {0, 0});
}

float World::land(vec2 p) const { return length(p) < MODEL_RADIUS - 5 ? ter.at(p) : seenFromSpace(p); }
float World::seenFromSpace(vec2 p) const {
    double lat, lon;
    proj.toGeo(p, lat, lon);
    for (const Dem& d : relief)
        if (d.holds(lat, lon)) return d.sample(lat, lon) + shift;
    return relief.back().sample(lat, lon) + shift;
}
// Every second point is looked up, the others lie between: the satellites measured the ground much more coarsely.
void World::readRelief() {
    constexpr int N = Terrain::N;
    ter.h.assign(size_t(N) * N, 0);
    for (int j = 0; j < N; j += 2)
        for (int i = 0; i < N; i += 2) ter.H(i, j) = seenFromSpace(ter.pos(i, j));
    for (int j = 0; j < N; j++)
        for (int i = j & 1 ? 0 : 1; i < N; i += j & 1 ? 1 : 2) {
            const int u = i & 1, v = j & 1;  // along the lines and the diagonal of the wider grid, as in Terrain::widen
            ter.H(i, j) = (ter.H(i - u, j - v) + ter.H(i + u, j + v)) / 2;
        }
}

// The satellites saw the ground every 25 m and are some metres off; surveyors measured points about 12 m apart.
// Where such points are near, a small plane is laid through those round each spot of the grid.
void World::trustSurvey() {
    using Point = Height;
    std::vector<Point>& all = measured;
    all.clear();
    std::vector<Point> late,
        close;  // judged on street pictures; those of the second list move only the metres round them
    std::istringstream text(surveyed);
    for (std::string row; std::getline(text, row);) {
        double lon, lat, h;
        int scale;
        if (std::sscanf(row.c_str(), "%lf,%lf,%lf,%d", &lon, &lat, &h, &scale) == 4)
            (scale == 5001   ? late
             : scale == 5002 ? close
                             : all)
                .push_back({proj.toMap(lat, lon), float(h), scale <= 1000, scale / 10 == 500});
    }
    if (all.empty()) return;
    // how far the satellite is off on the whole, so that both meet without a step
    float off = 0;
    for (auto& q : all) off += (q.h - ter.at(q.p)) / float(all.size());
    for (float& h : ter.h) h += off;
    shift = off;
    constexpr float BOX = 40, FAR = 150;  // beyond FAR metres from every point the satellite is all there is
    std::map<std::pair<int, int>, std::vector<const Point*>> boxes;
    auto box = [](float v) { return int(std::floor(v / BOX)); };
    vec2 from = all[0].p, to = from;
    for (auto& q : all) {
        boxes[{box(q.p.x), box(q.p.y)}].push_back(&q);
        from = {std::min(from.x, q.p.x), std::min(from.y, q.p.y)};
        to = {std::max(to.x, q.p.x), std::max(to.y, q.p.y)};
    }
    // calls f for every point less than r away
    auto around = [&](vec2 p, float r, auto&& f) {
        for (int j = box(p.y - r); j <= box(p.y + r); j++)
            for (int i = box(p.x - r); i <= box(p.x + r); i++) {
                auto here = boxes.find({i, j});
                if (here == boxes.end()) continue;
                for (const Point* q : here->second)
                    if (const float d = length(q->p - p); d < r) f(*q, d);
            }
    };
    ter.each(from - vec2(FAR, FAR), to + vec2(FAR, FAR), [&](vec2 p, float& ground) {
        float nearest = FAR;
        for (float r = BOX; nearest == FAR; r = std::min(FAR, r * 2)) {
            around(p, r, [&](const Point&, float d) { nearest = std::min(nearest, d); });
            if (r >= FAR) break;
        }
        if (nearest >= FAR) return;
        // least squares for h = a + b x + c y: close points count most, and the plane is flatter the farther it is
        // from anything measured
        const float reach = 42 + 2 * nearest;
        double s = 0, sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0, sh = 0, sxh = 0, syh = 0;
        around(p, reach, [&](const Point& q, float d) {
            const vec2 o = q.p - p;
            const float t = d / reach;
            double w = std::pow(1 - t * t, 2) / (d * d + 9) * (q.fine ? 1. : .35);
            if (q.close) w += .9 * std::exp(-d * d / 7.);
            s += w, sx += w * o.x, sy += w * o.y, sxx += w * o.x * o.x, syy += w * o.y * o.y, sxy += w * o.x * o.y;
            sh += w * q.h, sxh += w * o.x * q.h, syh += w * o.y * q.h;
        });
        const double mx = sx / s, my = sy / s, mh = sh / s, hold = s * (30 + 2. * nearest * nearest),
                     cxx = sxx - s * mx * mx + hold, cyy = syy - s * my * my + hold, cxy = sxy - s * mx * my,
                     cxh = sxh - s * mx * mh, cyh = syh - s * my * mh, det = cxx * cyy - cxy * cxy;
        const double b = (cxh * cyy - cyh * cxy) / det, c = (cyh * cxx - cxh * cxy) / det;
        ground = lerp(ground, float(mh - b * mx - c * my), smoothst(FAR, 60, nearest));
    });
    // Pictures show some places higher or lower than all this makes them. Such a place is moved as a whole, and what
    // lies more than fifteen metres away stays as it is; or, where a pavement climbs to the doors beside a street that
    // does not, only what lies within four.
    auto move = [&](const std::vector<Point>& at, float wide, float hold, float reach) {
        if (at.empty()) return;
        std::vector<float> miss(at.size());
        vec2 lo = at[0].p, hi = lo;
        for (size_t k = 0; k < at.size(); k++) {
            const vec2 q = at[k].p;
            miss[k] = at[k].h - ter.at(q);
            lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}, hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)};
        }
        ter.each(lo - vec2(reach, reach), hi + vec2(reach, reach), [&](vec2 p, float& ground) {
            float s = hold, sum = 0;
            for (size_t k = 0; k < at.size(); k++) {
                const vec2 o = at[k].p - p;
                const float d2 = dot(o, o), w = d2 < reach * reach ? std::exp(-d2 / wide) : 0.f;
                s += w, sum += w * miss[k];
            }
            ground += sum / s;
        });
    };
    move(late, 40, .08f, 20);
    for (int k = 0; k < 2; k++) move(close, 3.2f, .03f, 6);
    all.insert(all.end(), late.begin(), late.end());
}

}  // namespace vv
