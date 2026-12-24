// Where the model ends, and the heights that surveyors measured inside.
#include <sstream>

#include "world.h"

namespace vv {

void World::readEdge() {
    edge.clear();
    for (auto& f : line)
        if (f.kind == "model" && f.shape == GeoFeature::Area)
            for (auto& q : f.rings[0]) edge.push_back(proj.toMap(q.second, q.first));
    if (edge.size() < 3) {
        edge.clear();
        for (int k = 0; k < 720; k++)
            edge.push_back(vec2(std::cos(float(k) * PI / 360), std::sin(float(k) * PI / 360)) * float(MODEL_RADIUS));
    }
    makeCCW(edge);
    std::fill(depth.d.begin(), depth.d.end(), int8_t(-126));
    Poly p;
    p.outer = edge;
    depth.fill(p, [](int8_t& c, int, int) { c = 126; });
    for (size_t i = 0; i < edge.size(); i++)
        depth.stroke(edge[i], edge[(i + 1) % edge.size()], 126, [](int8_t& c, float d, float, int, int) {
            const int m = std::min(std::abs(int(c)), int(std::lround(d)));
            c = int8_t(c > 0 ? m : -m);
        });
}

float World::land(vec2 p) const {
    if (length(p) < MODEL_RADIUS - 5) return ter.at(p);
    double lat, lon;
    proj.toGeo(p, lat, lon);
    return dem.sample(lat, lon) + shift;
}
bool World::meets(const Ring& r) const {
    for (vec2 p : r)
        if (in(p)) return true;
    return r.size() > 2 && std::any_of(edge.begin(), edge.end(), [&](vec2 p) { return inside(r, p); });
}

// The satellite sees the ground every 30 m and is some metres off; surveyors measured points about 12 m apart.
// Where such points are near, a small plane is laid through those round each spot of the grid.
void World::trustSurvey() {
    using Point = Height;
    std::vector<Point>& all = measured;
    all.clear();
    std::istringstream text(surveyed);
    for (std::string row; std::getline(text, row);) {
        double lon, lat, h;
        int scale;
        if (std::sscanf(row.c_str(), "%lf,%lf,%lf,%d", &lon, &lat, &h, &scale) == 4)
            all.push_back({proj.toMap(lat, lon), float(h), scale <= 1000});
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
    for (int j = 0; j < Terrain::N; j++)
        for (int i = 0; i < Terrain::N; i++) {
            const vec2 p = ter.pos(i, j);
            if (p.x < from.x - FAR || p.x > to.x + FAR || p.y < from.y - FAR || p.y > to.y + FAR) continue;
            float nearest = FAR;
            for (float r = BOX; nearest == FAR; r = std::min(FAR, r * 2)) {
                around(p, r, [&](const Point&, float d) { nearest = std::min(nearest, d); });
                if (r >= FAR) break;
            }
            if (nearest >= FAR) continue;
            // least squares for h = a + b x + c y: close points count most, and the plane is flatter the farther it is
            // from anything measured
            const float reach = 42 + 2 * nearest;
            double s = 0, sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0, sh = 0, sxh = 0, syh = 0;
            around(p, reach, [&](const Point& q, float d) {
                const vec2 o = q.p - p;
                const float t = d / reach;
                const double w = std::pow(1 - t * t, 2) / (d * d + 9) * (q.fine ? 1. : .35);
                s += w, sx += w * o.x, sy += w * o.y, sxx += w * o.x * o.x, syy += w * o.y * o.y, sxy += w * o.x * o.y;
                sh += w * q.h, sxh += w * o.x * q.h, syh += w * o.y * q.h;
            });
            const double mx = sx / s, my = sy / s, mh = sh / s, hold = s * (30 + 2. * nearest * nearest),
                         cxx = sxx - s * mx * mx + hold, cyy = syy - s * my * my + hold, cxy = sxy - s * mx * my,
                         cxh = sxh - s * mx * mh, cyh = syh - s * my * mh, det = cxx * cyy - cxy * cxy;
            const double b = (cxh * cyy - cyh * cxy) / det, c = (cyh * cxx - cxh * cxy) / det;
            ter.H(i, j) = lerp(ter.H(i, j), float(mh - b * mx - c * my), smoothst(FAR, 60, nearest));
        }
}

}  // namespace vv
