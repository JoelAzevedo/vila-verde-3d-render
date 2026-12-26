// Streets, paths and streams: classification, longitudinal profiles, grading of the ground, surfaces and markings.
#include <sstream>

#include "front.h"

namespace vv {

// Ground that was laid by hand: concrete, cubes, tiles, the asphalt of a yard.
static bool isFaced(const Drawn& d) {
    return (d.kind == "paved" || d.kind == "path") && !d.f->get("look").empty() && !d.f->is("surface", "band");
}

static const Color SETTS(206, 210, 214),  // tint of the granite streets
    CUBES(184, 180, 175);                 // and of the pavements of the town where nothing else is noted
static vec2 miter(const std::vector<vec2>& p, size_t i) {  // left normal at a polyline vertex, lengthened on bends
    vec2 a = i ? normalize(p[i] - p[i - 1]) : normalize(p[1] - p[0]),
         b = i + 1 < p.size() ? normalize(p[i + 1] - p[i]) : a;
    vec2 n = normalize(perpL(a) + perpL(b));
    return n * (1 / std::max(.5f, dot(n, perpL(a))));
}

// Buildings hugging a street narrow it there, rather than being cut by it.
void World::narrow(Road& r) const {
    const size_t n = r.v.size();
    std::vector<float> clear(n, 99.f);
    auto at = [&](size_t i) { return rv[size_t(r.v[i])].p; };
    vec2 lo = at(0), hi = lo;
    for (size_t i = 0; i < n; i++) {
        lo = {std::min(lo.x, at(i).x), std::min(lo.y, at(i).y)};
        hi = {std::max(hi.x, at(i).x), std::max(hi.y, at(i).y)};
    }
    const float reach = r.hw + 1.5f;
    for (auto& b : buildings) {
        const float R = b.rad + reach;
        if (b.c.x < lo.x - R || b.c.x > hi.x + R || b.c.y < lo.y - R || b.c.y > hi.y + R) continue;
        for (size_t i = 0; i < n; i++)
            for (int half = 0; half < (i + 1 < n ? 2 : 1); half++) {
                const vec2 p = half ? mix(at(i), at(i + 1), .5f) : at(i);
                if (length(p - b.c) > R) continue;
                const float d = inside(b.fp, p) ? 0.f : distToRing(b.fp, p);
                clear[i] = std::min(clear[i], d);
                if (half) clear[i + 1] = std::min(clear[i + 1], d);
            }
    }
    r.w.resize(n);
    for (size_t i = 0; i < n; i++) r.w[i] = std::min(r.hw, std::max(std::min(r.hw, 1.4f), clear[i] - .4f));
    if (r.closed) std::fill(r.w.begin(), r.w.end(), *std::min_element(r.w.begin(), r.w.end()));
    for (size_t i = 1; i < n; i++) r.w[i] = std::min(r.w[i], r.w[i - 1] + .11f * length(at(i) - at(i - 1)));
    for (size_t i = n - 1; i-- > 0;) r.w[i] = std::min(r.w[i], r.w[i + 1] + .11f * length(at(i) - at(i + 1)));
    for (float& q : r.w) q = std::round(q * 20) / 20;
}

void World::parseRoads() {
    static const std::map<std::string, RC> cls = {{"primary", RC::Primary},
                                                  {"primary_link", RC::Primary},
                                                  {"secondary", RC::Secondary},
                                                  {"secondary_link", RC::Secondary},
                                                  {"tertiary", RC::Tertiary},
                                                  {"tertiary_link", RC::Tertiary},
                                                  {"residential", RC::Residential},
                                                  {"unclassified", RC::Unclassified},
                                                  {"living_street", RC::Living},
                                                  {"service", RC::Service},
                                                  {"track", RC::Track},
                                                  {"cycleway", RC::Cycle},
                                                  {"footway", RC::Foot},
                                                  {"pedestrian", RC::Foot},
                                                  {"path", RC::Path},
                                                  {"steps", RC::Foot},
                                                  {"bridleway", RC::Path}};
    std::unordered_map<int64_t, int> vid;
    for (auto& w : osm.ways) {
        auto it = cls.find(w.tags.get("highway"));
        if (it == cls.end() || w.refs.size() < 2 || w.tags.is("area", "yes")) continue;
        if (w.tags.has("tunnel") || w.tags.is("footway", "crossing") || w.tags.is("cycleway", "crossing")) continue;
        Road r;
        r.id = w.id;
        r.cls = it->second;
        r.name = w.tags.get("name");
        r.ref = w.tags.get("ref");
        const Tags& t = w.tags;
        std::vector<vec2> p;
        std::vector<int64_t> ids;
        for (int64_t ref : w.refs) {
            auto n = osm.nodes.find(ref);
            if (n != osm.nodes.end()) {
                p.push_back(n->second.p);
                ids.push_back(ref);
            }
        }
        if (p.size() < 2 || std::none_of(p.begin(), p.end(), [&](vec2 q) { return in(q, -25); })) continue;
        r.oneway = t.is("oneway", "yes") || t.is("junction", "roundabout");
        r.bridge = t.is("bridge", "yes");
        r.roundabout = t.is("junction", "roundabout");
        r.closed = w.closed();
        r.lanes = int(t.num("lanes", 0));
        int in = 0;
        for (vec2 q : p) in += !town.outer.empty() && inside(town, q);
        r.urban = in * 2 >= int(p.size()) || distTo(p[p.size() / 2]) < 380;
        float full = 5;
        switch (r.cls) {
            case RC::Primary: full = r.oneway ? 4.6f : 7.4f; break;
            case RC::Secondary: full = r.oneway ? 4.4f : 6.6f; break;
            case RC::Tertiary: full = r.oneway ? 4.4f : 6.4f; break;
            case RC::Residential: full = r.urban ? (r.oneway ? 4.2f : 5.8f) : 4.3f; break;
            case RC::Unclassified: full = 4.6f; break;
            case RC::Living: full = 4.8f; break;
            case RC::Service:
                full = t.is("service", "driveway") ? 3.2f : t.is("service", "parking_aisle") ? 5.4f : 4.4f;
                break;
            case RC::Track: full = 2.8f; break;
            case RC::Cycle: full = 2.1f; break;
            case RC::Foot: full = 1.9f; break;
            case RC::Path: full = 1.3f; break;
        }
        if (r.roundabout) full = std::max(full, 6.f);
        if (r.lanes > 2) full = 3.3f * r.lanes;
        r.hw = clampv(t.num("width", full), 1.f, 16.f) / 2;
        const std::string& s = t.get("surface");
        if (s == "sett" || s == "cobblestone" || s == "unhewn_cobblestone") r.surf = Surf::Sett;
        else if (s == "paving_stones" || s == "bricks") r.surf = Surf::Paver;
        else if (s == "compacted" || s == "gravel" || s == "fine_gravel" || s == "dirt" || s == "ground" ||
                 s == "unpaved" || s == "earth" || s == "grass" || s == "sand")
            r.surf = Surf::Dirt;
        else if (!s.empty()) r.surf = Surf::Asphalt;
        else
            r.surf = r.cls == RC::Track || (r.cls >= RC::Foot && !r.urban) ? Surf::Dirt
                     : r.cls == RC::Foot || r.cls == RC::Path              ? Surf::Paver
                     : r.cls == RC::Living                                 ? Surf::Sett
                                                                           : Surf::Asphalt;
        for (int64_t id : {136141858, 1532331466, 135475072, 1545479973})  // untagged, seen in street pictures
            if (w.id == id) r.surf = Surf::Sett;
        bool noWalk = t.is("sidewalk", "no") || t.is("sidewalk", "none") || t.is("sidewalk:both", "no"),
             tagged = t.is("sidewalk", "both") || t.is("sidewalk", "right") || t.is("sidewalk", "left") ||
                      t.is("sidewalk:both", "yes") || t.is("sidewalk:right", "yes") || t.is("sidewalk:left", "yes");
        if (r.cls <= RC::Living && r.cls != RC::Unclassified && !noWalk && (r.urban || tagged))
            r.walk = r.cls == RC::Primary ? 2.2f : r.cls <= RC::Tertiary ? 2.0f : 1.6f;
        if (r.roundabout) r.walk = r.urban ? 2.f : 0;
        if (w.id == 133342393 || w.id == 133342394) r.hw = 2.f;  // the two sides of Avenida Abade de Priscos
        // resample to 8 m so the road can follow the ground, keeping shared map nodes shared
        for (size_t i = 0; i < p.size(); i++) {
            auto f = vid.find(ids[i]);
            int id;
            if (f == vid.end()) {
                id = int(rv.size());
                rv.push_back({p[i]});
                vid[ids[i]] = id;
            } else id = f->second;
            if (i) {
                float L = length(p[i] - p[i - 1]);
                int k = int(std::ceil(L / 8));
                for (int q = 1; q < k; q++) {
                    r.v.push_back(int(rv.size()));
                    rv.push_back({mix(p[i - 1], p[i], float(q) / k)});
                }
                r.len += L;
            }
            if (r.v.empty() || r.v.back() != id) r.v.push_back(id);
        }
        if (r.v.size() < 2) continue;
        bool gone = false;     // drawn by hand instead
        for (auto& d : drawn)  // measured on the aerial photo
            if (d.kind == "street" && std::atoll(d.f->get("way").c_str()) == w.id) {
                gone = d.f->is("drop", "1");
                r.hw = d.f->num("width", 2 * r.hw) / 2;
                r.walk = d.f->num("walk", r.walk);
                std::istringstream list(d.f->get("bays"));  // "left 5 212 327 right 2 0 400"; "left 5/33@2.6" slants
                std::string side, deep;
                for (Road::Bay b{}; list >> side >> deep >> b.from >> b.to;) {
                    b.side = side == "left" ? 1.f : -1.f;
                    b.depth = std::strtof(deep.c_str(), nullptr);
                    const size_t slash = deep.find('/');
                    b.lean = slash == std::string::npos
                                 ? 0
                                 : std::tan(std::strtof(deep.c_str() + slash + 1, nullptr) * PI / 180);
                    const size_t pitch = deep.find('@');
                    b.each = pitch == std::string::npos ? 0 : std::strtof(deep.c_str() + pitch + 1, nullptr);
                    r.bays.push_back(b);
                }
                r.across = d.f->is("laid", "across");
                r.solid = d.f->is("middle", "solid");
                r.posts = !d.f->is("posts", "0");
                if (d.f->is("surface", "setts")) r.surf = Surf::Sett;
                if (d.f->is("surface", "asphalt")) r.surf = Surf::Asphalt;
            }
        if (gone) continue;
        narrow(r);
        roads.push_back(std::move(r));
    }
    for (auto& r : roads) {
        for (size_t i = 0; i < r.v.size(); i++) {
            auto& q = rv[size_t(r.v[i])];
            if (drivable(r.cls)) {
                q.deg += (i ? 1 : 0) + (i + 1 < r.v.size() ? 1 : 0);
                q.maxHw = std::max(q.maxHw, r.w[i]);
            }
            if (r.bridge) q.bridge = true;
        }
        double L = 0;
        for (size_t i = 0; i + 1 < r.v.size(); i++)
            if (in(rv[size_t(r.v[i])].p)) L += length(rv[size_t(r.v[i])].p - rv[size_t(r.v[i + 1])].p) / 1000;
        (r.cls <= RC::Track ? stats.roadKm : stats.pathKm) += L;
    }
}

void World::parseStreams() {
    struct Raw {
        std::vector<int64_t> id;
        Stream s;
    };
    std::vector<Raw> raw;
    for (auto& w : osm.ways) {
        const std::string& k = w.tags.get("waterway");
        if (k.empty()) continue;
        Raw r;
        r.s.river = k == "river";
        r.s.width = r.s.river ? 32 : k == "drain" || k == "ditch" ? 1.4f : 1.9f;
        r.s.culvert = w.tags.has("tunnel");
        r.s.name = w.tags.get("name");
        bool near = false;
        for (int64_t ref : w.refs) {
            auto n = osm.nodes.find(ref);
            if (n == osm.nodes.end()) continue;
            r.s.p.push_back(n->second.p);
            r.id.push_back(ref);
            near |= in(n->second.p, -40);
        }
        if (near && r.s.p.size() > 1) raw.push_back(std::move(r));
    }
    // upstream first, so each stream starts no higher than the one feeding it
    std::sort(raw.begin(), raw.end(), [&](const Raw& a, const Raw& b) { return ter.at(a.s.p[0]) > ter.at(b.s.p[0]); });
    std::unordered_map<int64_t, float> level;
    for (auto& r : raw) {
        Stream s = r.s;
        s.p.clear();
        auto& q = r.s.p;
        for (size_t i = 0; i < q.size(); i++) {
            if (i) {
                int k = std::max(1, int(length(q[i] - q[i - 1]) / 5));
                for (int j = 1; j < k; j++) s.p.push_back(mix(q[i - 1], q[i], float(j) / k));
            }
            s.p.push_back(q[i]);
        }
        for (vec2 p : s.p) s.h.push_back(ter.at(p) - (s.river ? 1.6f : .9f));
        for (int it = 0; it < 30; it++)
            for (size_t i = 1; i + 1 < s.h.size(); i++) s.h[i] = (s.h[i - 1] + 2 * s.h[i] + s.h[i + 1]) / 4;
        auto up = level.find(r.id.front());
        if (up != level.end()) s.h[0] = std::min(s.h[0], up->second);
        for (size_t i = 1; i < s.h.size(); i++)  // water never climbs
            if (in(s.p[i - 1], -12)) s.h[i] = std::min(s.h[i], s.h[i - 1]);
        auto dn = level.find(r.id.back());
        if (dn == level.end()) level[r.id.back()] = s.h.back();
        else dn->second = std::min(dn->second, s.h.back());
        streams.push_back(std::move(s));
    }
}

void World::shapeTerrain() {
    const size_t NN = ter.h.size();
    // 1. level sports pitches, car parks and large roofs
    for (auto& a : areas)
        if (a.kind == AK::Pitch || a.kind == AK::Parking || a.kind == AK::Pool || a.kind == AK::Platform ||
            a.kind == AK::Tank) {
            if (!meets(a.p.outer)) continue;
            if (!measured.empty() && (a.kind == AK::Parking || a.kind == AK::Platform)) continue;  // slopes are known
            float s = 0;
            int n = 0;
            for (vec2 p : a.p.outer) {
                s += ter.at(p);
                n++;
            }
            float z = s / n;
            vec2 lo, hi;
            bounds(a.p.outer, lo, hi);
            float edge = a.kind == AK::Pitch && a.area > 3000 ? 14.f : 7.f;
            bool flat = a.kind == AK::Pitch || a.area < 1500;
            const vec2 rim(edge + 4, edge + 4);
            ter.each(lo - rim, hi + rim, [&](vec2 p, float& h) {
                float d = inside(a.p.outer, p) ? 0 : distToRing(a.p.outer, p), w = 1 - smoothst(3.6f, 3.6f + edge, d);
                if (w > 0) h = lerp(h, z, w * (flat ? 1.f : .75f));
            });
        }
    // 2. smooth every street along its length, as one connected network
    std::vector<std::vector<int>> nb(rv.size());
    for (auto& r : roads)
        for (size_t i = 0; i + 1 < r.v.size(); i++) {
            nb[size_t(r.v[i])].push_back(r.v[i + 1]);
            nb[size_t(r.v[i + 1])].push_back(r.v[i]);
        }
    for (auto& q : rv) q.h = q.h0 = ter.at(q.p);
    for (int it = 0; it < 60; it++)
        for (size_t i = 0; i < rv.size(); i++) {
            if (nb[i].empty()) continue;
            float s = 0;
            for (int k : nb[i]) s += rv[size_t(k)].h;
            rv[i].h = lerp(lerp(rv[i].h, s / float(nb[i].size()), .55f), rv[i].h0, measured.empty() ? .03f : .12f);
        }
    for (auto& r : roads)
        if (r.bridge) {  // decks run straight and clear the water
            float L = 0, s = 0;
            for (size_t i = 0; i + 1 < r.v.size(); i++) L += length(rv[size_t(r.v[i + 1])].p - rv[size_t(r.v[i])].p);
            float a = rv[size_t(r.v.front())].h, b = rv[size_t(r.v.back())].h;
            for (size_t i = 0; i < r.v.size(); i++) {
                if (i) s += length(rv[size_t(r.v[i])].p - rv[size_t(r.v[i - 1])].p);
                rv[size_t(r.v[i])].h = lerp(a, b, L > 0 ? s / L : 0);
            }
        }
    // 3. cut and fill the ground to those profiles
    std::vector<float> ws(NN, 0), hs(NN, 0), wm(NN, 0), keep(NN, 0), beyond(NN, 1e9f);
    for (auto& r : roads) {
        if (r.bridge) continue;
        bool minor = r.cls >= RC::Track;
        float half = r.hw + r.walk + (minor ? 1.6f : 2.9f), out = half + (minor                   ? 4.f
                                                                          : r.cls <= RC::Tertiary ? 12.f
                                                                                                  : 9.f);
        for (size_t i = 0; i + 1 < r.v.size(); i++) {
            const RoadVert &a = rv[size_t(r.v[i])], &b = rv[size_t(r.v[i + 1])];
            if (!in(a.p, -15) && !in(b.p, -15)) continue;
            float R = out;
            int i0 = std::max(0, int((std::min(a.p.x, b.p.x) - R + Terrain::HALF) / Terrain::CELL)),
                i1 = std::min(Terrain::N - 1, int((std::max(a.p.x, b.p.x) + R + Terrain::HALF) / Terrain::CELL) + 1);
            int j0 = std::max(0, int((std::min(a.p.y, b.p.y) - R + Terrain::HALF) / Terrain::CELL)),
                j1 = std::min(Terrain::N - 1, int((std::max(a.p.y, b.p.y) + R + Terrain::HALF) / Terrain::CELL) + 1);
            for (int j = j0; j <= j1; j++)
                for (int k = i0; k <= i1; k++) {
                    float t, d = distToSegment(ter.pos(k, j), a.p, b.p, &t);
                    if (d > R) continue;
                    size_t q = size_t(j) * Terrain::N + size_t(k);
                    float w = 1 - smoothst(half, out, d), g = w / (1 + d * d * .35f) * (minor ? .25f : 1.f);
                    ws[q] += g;
                    hs[q] += g * lerp(a.h, b.h, t);
                    wm[q] = std::max(wm[q], w);
                    beyond[q] = std::min(beyond[q], d - r.hw);
                    if (!minor && d < half + 1.5f) keep[q] = 1;
                }
        }
    }
    // beside the carriageway the ground keeps the heights judged there: pavements that rise to a house, banks, walls
    for (const Height& q : measured) {
        if (!q.close) continue;
        const float R = 7;
        const int i0 = std::max(0, int((q.p.x - R + Terrain::HALF) / Terrain::CELL)),
                  j0 = std::max(0, int((q.p.y - R + Terrain::HALF) / Terrain::CELL)),
                  n = int(2 * R / Terrain::CELL) + 2;
        for (int j = j0; j < std::min(Terrain::N, j0 + n); j++)
            for (int k = i0; k < std::min(Terrain::N, i0 + n); k++) {
                const size_t c = size_t(j) * Terrain::N + size_t(k);
                const float d = length(ter.pos(k, j) - q.p);
                wm[c] = std::min(wm[c], 1 - std::exp(-d * d / 14) * smoothst(.2f, 1.8f, beyond[c]));
            }
    }
    for (size_t q = 0; q < NN; q++)
        if (ws[q] > 0) ter.h[q] = lerp(ter.h[q], hs[q] / ws[q], wm[q]);
    raisePlaza();
    raiseTerrace();
    raiseYard();
    raiseCourt();
    raiseDrawn();
    raiseAlivio();
    // 4. stream beds, except where a street crosses on an embankment
    for (auto& s : streams) {
        if (s.culvert) continue;
        float in = s.river ? s.width / 2 : 3.7f, out = in + (s.river ? 13.f : 6.f), depth = s.river ? 1.8f : .55f;
        for (size_t i = 0; i + 1 < s.p.size(); i++) {
            vec2 a = s.p[i], b = s.p[i + 1];
            if (!this->in(a, -5) && !this->in(b, -5)) continue;
            int i0 = std::max(0, int((std::min(a.x, b.x) - out + Terrain::HALF) / Terrain::CELL)),
                i1 = std::min(Terrain::N - 1, int((std::max(a.x, b.x) + out + Terrain::HALF) / Terrain::CELL) + 1);
            int j0 = std::max(0, int((std::min(a.y, b.y) - out + Terrain::HALF) / Terrain::CELL)),
                j1 = std::min(Terrain::N - 1, int((std::max(a.y, b.y) + out + Terrain::HALF) / Terrain::CELL) + 1);
            for (int j = j0; j <= j1; j++)
                for (int k = i0; k <= i1; k++) {
                    float t, d = distToSegment(ter.pos(k, j), a, b, &t);
                    if (d > out) continue;
                    size_t q = size_t(j) * Terrain::N + size_t(k);
                    if (keep[q] > 0) continue;
                    float wl = lerp(s.h[i], s.h[i + 1], t);
                    float bed = d < in ? wl - depth * (1 - .75f * (d / in) * (d / in))
                                       : lerp(wl - depth * .25f, std::max(wl + .5f, ter.h[q]), smoothst(in, out, d));
                    if (d < in || bed < ter.h[q]) ter.h[q] = d < in ? std::min(ter.h[q], bed) : bed;
                }
        }
    }
    // the finer grid is for the town, where the ground was surveyed, and for places that were measured one by one
    ter.widen([](vec2 p) {
        if (LIGHT) return length(p) < 250;  // the squares and the main streets
        for (const Sheet& s : SHEETS)
            if (s.cell < 2 && std::fabs(p.x - s.mid.x) < s.half() + 40 && std::fabs(p.y - s.mid.y) < s.half() + 40)
                return true;
        return false;
    });
    ter.finish();
}

// ----------------------------------------------------------------
void World::perChunk(const Paths& p, const std::function<void(int, const Polys&)>& f) const {
    std::function<void(const Paths&, int, int, int, int)> rec = [&](const Paths& q, int i, int j, int n, int m) {
        if (q.empty()) return;
        if (n == 1 && m == 1) {
            const Polys r = toPolys(q);
            if (!r.empty()) f(j * NCH + i, r);
            return;
        }
        // the longer side in two
        const int h = n >= m ? n / 2 : 0, v = n >= m ? 0 : m / 2;
        auto part = [&](int a, int b, int w, int t) {
            constexpr float e = .015f;
            rec(clipRect(q, {CH0 + a * CH - e, CH0 + b * CH - e}, {CH0 + (a + w) * CH + e, CH0 + (b + t) * CH + e}), a,
                b, w, t);
        };
        part(i, j, h ? h : n, v ? v : m);
        part(i + h, j + v, n - h, m - v);
    };
    rec(p, 0, 0, NCH, NCH);
}
Paths World::paving(int which, vec2 lo, vec2 hi) const {
    Paths out;
    const vec2 rim(.1f, .1f);
    auto put = [&](const Paths& p) {
        const Paths q = clipRect(p, lo - rim, hi + rim);
        out.insert(out.end(), q.begin(), q.end());
    };
    if (which & STREETS) put(pCarriage), put(pSett);
    if (which & WALKS) put(pWalk);
    if (which & PARKING) put(pPark);
    if (which & HOUSES) put(pBuild);
    return out;
}
void World::drapeAll(const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift) const {
    perChunk(p, [&](int k, const Polys& v) {
        for (auto& q : v) ter.drape(q, out[size_t(k)], m, c, lift);
    });
}

// The area between two lines that run beside a street, a and b metres to its left.
static Clipper2Lib::Path64 beside(const std::vector<vec2>& l, float a, float b, float longer = 0) {
    Ring q;
    auto at = [&](size_t i, float o) {
        vec2 p = l[i] + miter(l, i) * o;
        if (longer != 0 && i == 0) p = p - normalize(l[1] - l[0]) * longer;
        if (longer != 0 && i + 1 == l.size()) p = p + normalize(l[i] - l[i - 1]) * longer;
        return p;
    };
    for (size_t i = 0; i < l.size(); i++) q.push_back(at(i, a));
    for (size_t i = l.size(); i--;) q.push_back(at(i, b));
    makeCCW(q);
    return toPath(q);
}
static int turned(float angle) {  // for the alpha of paving: 0..254 is half a turn
    float t = angle / PI;
    t -= std::floor(t);
    return std::min(254, int(t * 255));
}
// Pavements of granite cubes. Their colour changes from street to street: features of kind "cubes" note it.
void World::paveCubes(Paths p, float lift, std::vector<Mesh>& out) const {
    for (auto& d : drawn) {
        Color c;
        if (d.kind != "cubes" || !isColour(d.f->get("tint"), c)) continue;
        const Paths here = intersect(p, {toPath(d.r)});
        if (here.empty()) continue;
        pave(here, out, M_CUBES, c, lift, false);
        p = subtract(p, here);
    }
    pave(p, out, M_CUBES, CUBES, lift, false);
}
void World::pave(const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift, bool carriageway) const {
    perChunk(p, [&](int k, const Polys& v) {
        const vec2 lo(CH0 + float(k % NCH) * CH, CH0 + float(k / NCH) * CH), hi = lo + vec2(CH, CH);
        Paths rest = toPaths(v);
        Mesh& o = out[size_t(k)];
        float last = 0;
        for (auto& a : laneRuns) {
            if (rest.empty()) break;
            if (a.lo.x > hi.x || a.hi.x < lo.x || a.lo.y > hi.y || a.hi.y < lo.y) continue;
            const bool two = carriageway && !a.across;
            for (int side = 1; side >= (two ? -1 : 1); side -= 2) {
                const float reach = carriageway ? a.half + 1.6f : a.reach;
                const Paths z{beside(a.l, two ? 0 : -reach, two ? float(side) * reach : reach, .4f)};
                const Paths hit = intersect(rest, z);
                if (hit.empty()) continue;
                rest = subtract(rest, z);
                const float angle = a.angle + (!carriageway ? 0.f : a.across ? PI / 2 : float(side) * PI / 4);
                last = angle;
                for (auto& q : toPolys(hit)) ter.drape(q, o, m, c.withA(turned(angle)), lift);
            }
        }
        for (auto& q : toPolys(rest)) ter.drape(q, o, m, c.withA(turned(last)), lift);
    });
}

static int groupOf(const Road& r) {
    return r.cls == RC::Cycle        ? 10
           : r.cls >= RC::Foot       ? (r.surf == Surf::Dirt ? 12 : 11)
           : r.surf == Surf::Dirt    ? 3
           : r.surf == Surf::Asphalt ? 0
                                     : 1;
}

// The model in pieces that are worked out one after the other: the centre of the town as a whole, round it squares of
// about 256 m. Their borders run between the squares that are drawn, see CH.
std::vector<World::Tile> World::tiles() {
    constexpr float SIDE = 512;
    std::vector<float> X, Y;
    auto cut = [](std::vector<float>& at, float lo, float hi) {  // the sides of the first piece are among the borders
        for (float v = -2816; v < lo; v += SIDE) at.push_back(v);
        const int n = int(std::lround((hi - lo) / SIDE));
        for (int k = 0; k < n; k++) at.push_back(lo + CH * std::round((hi - lo) * float(k) / float(n) / CH));
        for (float v = hi; v < 2816; v += SIDE) at.push_back(v);
        at.push_back(2816);
    };
    static_assert(MODEL_RADIUS < 2816);
    std::vector<Tile> out = {{{-512, -640}, {384, 768}}};
    cut(X, out[0].lo.x, out[0].hi.x);
    cut(Y, out[0].lo.y, out[0].hi.y);
    for (size_t j = 0; j + 1 < Y.size(); j++)
        for (size_t i = 0; i + 1 < X.size(); i++) {
            const Tile t{{X[i], Y[j]}, {X[i + 1], Y[j + 1]}};
            const vec2 near(clampv(0.f, t.lo.x, t.hi.x), clampv(0.f, t.lo.y, t.hi.y));
            if (!out[0].holds((t.lo + t.hi) / 2) && length(near) < MODEL_RADIUS) out.push_back(t);
        }
    return out;
}

// The streets are laid tile by tile, in several goes, so that whoever waits sees that it goes on.
void World::surfaces(int go, int goes) {
    if (!go) beginSurfaces();
    const std::vector<Tile> all = tiles();
    const auto end = [&](int k) { return 1 + (all.size() - 1) * size_t(k) / size_t(goes - 1); };
    const size_t from = go ? end(go - 1) : 0, to = end(go);  // the town first, which takes as long as all the rest
    std::vector<Laid> laid(to - from);
    parallel(int(laid.size()), [&](int k) { surfaces(all[from + size_t(k)], laid[size_t(k)]); });
    auto give = [](Paths& to, const Paths& p) { to.insert(to.end(), p.begin(), p.end()); };
    for (Laid& l : laid) {
        for (size_t c = 0; c < chunks.size() && !l.surf.empty(); c++)
            for (auto [to, from] : {std::make_pair(&cSurf[c], &l.surf[c]), std::make_pair(&cOver[c], &l.over[c])})
                if (to->empty()) std::swap(*to, *from);
                else to->append(*from);
        raised.add(l.raised);
        give(pBed, l.bed), give(pCarriage, l.carriage), give(pSett, l.sett), give(pWalk, l.walk);
        give(pDirt, l.dirt), give(pFoot, l.foot), give(pCycle, l.cycle), give(pPark, l.park);
        give(pIsland, l.island), give(pBuild, l.build), give(pRide, l.ride);
        l = Laid();
    }
}

void World::beginSurfaces() {
    circle = circlePath(MODEL_RADIUS, 720);
    // Where a junction was traced from the aerial photo, the ground drawn there counts and not what the map leads to:
    // "redo" clears a place, "lane" and "pavement" fill it again.
    for (auto& d : drawn)
        if (d.kind == "redo") pRedo.push_back(toPath(d.r));
    pRedo = unite(pRedo);
    laneRuns.clear();
    for (auto& r : roads) {
        if (r.bridge || !drivable(r.cls) || (r.surf != Surf::Sett && r.walk <= 0)) continue;
        Ring l;
        for (int k : r.v) l.push_back(rv[size_t(k)].p);
        for (size_t i = 0; i + 1 < l.size();) {
            const float a = std::atan2(l[i + 1].y - l[i].y, l[i + 1].x - l[i].x);
            Lane q;
            q.l = {l[i]};
            size_t j = i + 1;
            for (; j < l.size(); j++) {
                const vec2 d = l[j] - l[j - 1];
                float t = std::atan2(d.y, d.x) - a;
                t -= 2 * PI * std::round(t / (2 * PI));
                if (std::fabs(t) > .11f) break;
                q.l.push_back(l[j]);
            }
            const vec2 d = q.l.back() - q.l[0];
            q.angle = std::atan2(d.y, d.x);
            q.half = r.hw;
            q.reach = r.hw + r.walk + 3.5f;
            for (auto& b : r.bays) q.reach = std::max(q.reach, r.hw + b.depth + r.walk + 3.5f);
            q.across = r.across || r.cls > RC::Residential;
            bounds(q.l, q.lo, q.hi);
            q.lo = q.lo - vec2(q.reach, q.reach);
            q.hi = q.hi + vec2(q.reach, q.reach);
            laneRuns.push_back(q);
            i = j - 1;
        }
    }
    std::stable_sort(laneRuns.begin(), laneRuns.end(), [](const Lane& a, const Lane& b) { return a.half > b.half; });
}

void World::surfaces(const Tile& tile, Laid& out) const {
    // Everything that comes near. What is collected has the names of the members that get it in the end.
    std::vector<Mesh>&cSurf = out.surf, &cOver = out.over;
    cSurf.resize(chunks.size());
    cOver.resize(chunks.size());
    constexpr float MARGIN = 28;
    std::vector<std::reference_wrapper<const Road>> roads;
    std::vector<std::reference_wrapper<const Drawn>> drawn;
    std::vector<std::reference_wrapper<const Area>> areas;
    for (auto& r : this->roads) {
        bool near = false;
        for (size_t i = 0; i + 1 < r.v.size() && !near; i++)
            near = tile.meets(rv[size_t(r.v[i])].p, rv[size_t(r.v[i + 1])].p, MARGIN + r.hw + r.walk);
        if (near) roads.push_back(r);
    }
    auto meets = [&](const Ring& r) {
        vec2 lo, hi;
        bounds(r, lo, hi);
        return tile.meets(lo, hi, MARGIN);
    };
    for (auto& d : this->drawn)
        if (meets(d.r)) drawn.push_back(d);
    for (auto& a : this->areas)
        if (meets(a.p.outer)) areas.push_back(a);
    const Paths circle =
        intersect(this->circle, {toPath({tile.lo, {tile.hi.x, tile.lo.y}, tile.hi, {tile.lo.x, tile.hi.y}})});
    const vec2 rim_(MARGIN, MARGIN);
    const Paths pRedo = clipRect(this->pRedo, tile.lo - rim_, tile.hi + rim_);
    Paths pIsland, pBed, pBuild, pPark;
    std::map<std::pair<int, int>, std::vector<Ring>> groups;  // (surface, half width in cm) -> centre lines
    std::map<int, Paths> wedges;                              // where the width changes
    auto line = [&](const Road& r) {
        Ring l;
        for (int k : r.v) l.push_back(rv[size_t(k)].p);
        return l;
    };
    const int WALK = 100;  // the surface number of pavements
    auto lay = [&](const Road& r, int g, float extra) {
        const Ring l = line(r);
        Ring run = {l[0]};
        for (size_t i = 0; i + 1 < l.size(); i++) {
            const float a = r.w[i] + extra, b = r.w[i + 1] + extra;
            if (!tile.meets(l[i], l[i + 1], MARGIN + a)) {
                if (run.size() > 1) groups[{g, int(std::lround(a * 100))}].push_back(run);
                run = {l[i + 1]};
                continue;
            }
            if (std::fabs(a - b) < .01f) {
                run.push_back(l[i + 1]);
                continue;
            }
            if (run.size() > 1) groups[{g, int(std::lround(a * 100))}].push_back(run);
            run = {l[i + 1]};
            const vec2 na = miter(l, i), nb = miter(l, i + 1);
            Ring q = {l[i] - na * a, l[i + 1] - nb * b, l[i + 1] + nb * b, l[i] + na * a};
            makeCCW(q);
            wedges[g].push_back(toPath(q));
            for (int k = 0; k < 2; k++) {
                Ring c;
                for (int j = 0; j < 14; j++)
                    c.push_back(l[i + size_t(k)] +
                                vec2(std::cos(j * PI / 7), std::sin(j * PI / 7)) * ((k ? b : a) * .995f));
                if (k ? i + 2 < l.size() : i > 0) wedges[g].push_back(toPath(c));
            }
        }
        if (run.size() > 1) groups[{g, int(std::lround((r.w.back() + extra) * 100))}].push_back(run);
    };
    Paths ringsInside, bays;
    for (const Road& r : roads) {
        if (r.bridge) continue;
        int g = groupOf(r);
        lay(r, g, 0);
        if (r.walk > 0) lay(r, WALK, r.walk);
        for (auto& b : r.bays) {
            Ring l;
            for (float s = b.from; s < b.to - .5f; s += 6) l.push_back(roadPoint(r, s));
            l.push_back(roadPoint(r, std::min(b.to, r.len)));
            if (l.size() < 2) continue;
            if (b.lean > 0) {  // both ends slant like the bays do
                Ring q, far;
                for (float s = b.from; s < b.to + 5.9f; s += 6) {
                    vec2 d;
                    const vec2 a = roadPoint(r, std::min(s, b.to), &d), n = perpL(d) * b.side;
                    q.push_back(a + n * (r.hw - .05f));
                    far.push_back(a + n * (r.hw + b.depth) + d * (b.lean * b.depth));
                }
                q.insert(q.end(), far.rbegin(), far.rend());
                makeCCW(q);
                bays.push_back(toPath(q));
            } else bays.push_back(beside(l, 0, b.side * (r.hw + b.depth)));
            if (r.walk > 0) wedges[WALK].push_back(beside(l, 0, b.side * (r.hw + b.depth + r.walk), r.walk));
        }
        if (r.roundabout && r.closed) {
            Ring l = line(r);
            l.pop_back();
            makeCCW(l);
            const bool own = std::any_of(drawn.begin(), drawn.end(),
                                         [&](const Drawn& d) { return d.kind == "island" && inside(l, d.c); });
            Paths isl = inflate({toPath(l)}, -r.hw);
            if (!own)
                for (auto& q : isl) pIsland.push_back(q);
            ringsInside.push_back(toPath(l));
        }
    }
    if (tile.holds({36, -119})) {  // planted strip between the two sides of Avenida Abade de Priscos
        vec2 a(12, -112), b(60, -126.4f), n = perpL(normalize(b - a)) * 1.25f;
        pIsland.push_back(toPath({a - n, b - n, b + n, a + n}));
    }
    std::map<std::pair<int, int>, std::pair<int, float>>
        ends;  // (surface, vertex) -> number of road ends there, narrowest half width
    for (const Road& r : roads)
        if (!r.bridge && !r.closed)
            for (int k = 0; k < 2; k++) {
                auto& e = ends[{groupOf(r), k ? r.v.back() : r.v.front()}];
                const float half = k ? r.w.back() : r.w.front();
                e.second = e.first++ ? std::min(e.second, half) : half;
            }
    auto collect = [&](int g) {
        Paths o;
        for (auto& [k, v] : groups)
            if (k.first == g) {
                Paths q = ribbon(v, k.second / 100.f, false);
                o.insert(o.end(), q.begin(), q.end());
            }
        o.insert(o.end(), wedges[g].begin(), wedges[g].end());
        for (auto& [k, e] : ends)
            if (k.first == g && e.first > 1) {
                Ring c;
                for (int i = 0; i < 20; i++)
                    c.push_back(rv[size_t(k.second)].p + vec2(std::cos(i * PI / 10), std::sin(i * PI / 10)) * e.second);
                o.push_back(toPath(c));
            }
        if (g < 2)
            for (auto& [id, n] : osm.nodes)
                if (tile.holds(n.p, MARGIN) && n.tags.is("highway", "turning_circle") && in(n.p, -9))
                    for (const Road& r : roads)
                        if (groupOf(r) == g && (length(rv[size_t(r.v.front())].p - n.p) < .1f ||
                                                length(rv[size_t(r.v.back())].p - n.p) < .1f)) {
                            Ring c;
                            for (int i = 0; i < 28; i++)
                                c.push_back(n.p + vec2(std::cos(i * PI / 14), std::sin(i * PI / 14)) * 6.2f);
                            o.push_back(toPath(c));
                            break;
                        }
        return unite(o);
    };
    Paths asphalt = collect(0), sett = collect(1), dirt = collect(3), foot = collect(11), trail = collect(12),
          cycle = collect(10);
    asphalt = inflate(inflate(asphalt, 2.4f), -2.4f);  // rounds the kerbs at junctions
    Paths laneA, laneS, side;
    for (const Drawn& d : drawn) {
        if (d.kind == "lane") (d.f->is("look", "asphalt") ? laneA : laneS).push_back(toPath(d.r));
        else if (d.kind == "pavement") side.push_back(toPath(d.r));
    }
    laneA = unite(laneA);
    laneS = unite(laneS);
    if (!pRedo.empty() || !laneA.empty()) asphalt = merge(subtract(asphalt, unite(pRedo, laneS)), laneA);
    Paths ring;  // the paved ring of a small roundabout, which lorries may cross
    for (const Drawn& d : drawn)
        if (d.kind == "island") (d.f->is("look", "setts") ? ring : pIsland).push_back(toPath(d.r));
    pIsland = unite(pIsland);
    ring = subtract(unite(ring), pIsland);
    asphalt = subtract(asphalt, pIsland);
    sett = subtract(merge(subtract(inflate(inflate(sett, 2.f), -2.f), pRedo), subtract(laneS, pIsland)), asphalt);
    Paths hard = merge(asphalt, sett);
    Paths park, stony, sandy, slabs, cinder, faced;  // car parks by surface, paved ground, running track
    std::vector<std::pair<Paths, Color>> ownSetts;   // car parks of setts in a colour of their own
    struct Strip {
        Paths p;
        const GeoFeature* f;
    };
    std::vector<Strip> strips;  // slabs and squares of cubes let into a car park
    for (const Area& a : areas)
        if ((a.kind == AK::Parking || a.kind == AK::Forecourt) && !(a.id > 0 && redrawn(a.c))) {
            Color own;
            if (a.surf == Surf::Sett && isColour(a.tags.get("tint"), own)) ownSetts.push_back({toPaths(a.p), own});
            for (auto& q : toPaths(a.p))
                (a.surf == Surf::Sett ? stony : a.surf == Surf::Dirt ? sandy : park).push_back(q);
        }
    Paths noway;  // where the footways of the map are not the ones on the ground
    for (const Drawn& d : drawn)
        if (d.kind == "noway") noway.push_back(toPath(d.r));
    for (auto& q : pRedo) noway.push_back(q);
    if (!noway.empty()) foot = subtract(foot, unite(noway)), trail = subtract(trail, unite(noway));
    if (!pRedo.empty()) cycle = subtract(cycle, pRedo);
    auto shape = [](const Drawn& d) {  // of paved ground: drawn round its edge, or along the middle of a path
        return d.f->shape == GeoFeature::Area ? Paths{toPath(d.r)} : ribbon({d.r}, d.f->num("width", 2.4f) / 2, false);
    };
    for (const Drawn& d : drawn) {
        const float w = d.f->num("width", 2.4f) / 2;
        if (isFaced(d))
            for (auto& q : shape(d)) faced.push_back(q);
        else if (d.kind == "paved") slabs.push_back(toPath(d.r));
        else if (d.kind == "sand") cinder.push_back(toPath(d.r));
        else if (d.kind == "road") park.push_back(toPath(d.r));
        else if (d.kind == "path" && d.f->is("surface", "band")) {
            strips.push_back({{}, d.f});
            float on = 0, off = 0;
            std::sscanf(d.f->get("dash").c_str(), "%f %f", &on, &off);
            if (on <= 0) strips.back().p = ribbon({d.r}, w);
            for (size_t i = 0; on > 0 && i + 1 < d.r.size(); i++) {  // one square after the other
                const vec2 e = normalize(d.r[i + 1] - d.r[i]), n = perpL(e) * w;
                for (float s = 0; s + on < length(d.r[i + 1] - d.r[i]) + .05f; s += on + off) {
                    const vec2 a = d.r[i] + e * s, b = a + e * on;
                    Ring q = {a - n, b - n, b + n, a + n};
                    makeCCW(q);
                    strips.back().p.push_back(toPath(q));
                }
            }
        } else if (d.kind == "path")
            for (auto& q : ribbon({d.r}, w)) foot.push_back(q);
        else if (d.kind == "track")
            for (auto& q : ribbon({d.r}, w)) trail.push_back(q);
    }
    for (auto& b : buildings)
        if (b.kind != BK::Canopy && b.kind != BK::Greenhouse && tile.holds(b.c, MARGIN + b.rad))
            pBuild.push_back(toPath(b.fp));
    pBuild = unite(pBuild);
    bays = subtract(subtract(subtract(subtract(unite(bays), pRedo), hard), pBuild), pIsland);
    hard = merge(hard, bays);
    pPark = subtract(subtract(subtract(unite(park), hard), pBuild), pIsland);
    hard = merge(hard, pPark);
    stony = subtract(subtract(unite(stony), hard), pBuild);
    sandy = subtract(subtract(subtract(unite(sandy), hard), stony), pBuild);
    hard = merge(hard, merge(stony, sandy));
    slabs = subtract(subtract(unite(slabs), hard), pBuild);
    faced = subtract(subtract(unite(faced), hard), pBuild);
    cinder = subtract(subtract(subtract(unite(cinder), hard), pBuild), slabs);
    if (!strips.empty()) {
        const Paths laidIn = subtract(merge(pPark, stony), asphalt);
        for (auto& s : strips) s.p = intersect(unite(s.p), laidIn);
    }
    foot = unite(foot);
    trail = unite(trail);
    Paths walk = collect(WALK);
    walk = subtract(inflate(inflate(walk, 1.2f), -1.2f), pRedo);
    if (!side.empty()) walk = unite(walk, side);
    walk = subtract(subtract(subtract(walk, hard), ringsInside), pBuild);
    const Paths whole = walk;
    walk = inflate(inflate(walk, -.3f), .3f);  // drop slivers
    {  // corners which that takes off beside a bay, and hairlines between two pieces of road or road and pavement
        const Paths all = merge(merge(merge(asphalt, sett), bays), walk);
        const Paths gaps = subtract(inflate(inflate(all, .06f), -.06f), all);
        const Paths off = intersect(subtract(whole, walk), inflate(bays, .4f));
        const Paths bits = subtract(subtract(subtract(merge(off, gaps), hard), walk), pBuild);
        sett = merge(sett, bits);
        hard = merge(hard, bits);
    }
    const Paths own = intersect(intersect(walk, {toPath(plaza)}), circle);  // paved like the square behind it
    walk = subtract(walk, own);
    Paths verge;
    for (const Drawn& d : drawn)
        if (d.kind == "verge") verge.push_back(toPath(d.r));
    verge = intersect(subtract(unite(verge), hard), circle);
    walk = subtract(walk, verge);
    Paths soilBed;  // small lawns and flower beds between the paving
    for (const Drawn& d : drawn)
        if (d.kind == "bed") (d.f->is("look", "soil") ? soilBed : pBed).push_back(toPath(d.r));
    soilBed = intersect(subtract(subtract(unite(soilBed), hard), pBuild), circle);
    pBed = subtract(intersect(subtract(subtract(unite(pBed), hard), pBuild), circle), soilBed);
    const Paths beds = merge(pBed, soilBed);
    walk = subtract(walk, beds);
    const Paths ride = intersect(subtract(cycle, hard), walk);  // cycle paths that cross a pavement lie as high as it
    cycle = subtract(subtract(cycle, hard), walk);
    foot = subtract(subtract(subtract(foot, hard), walk), cycle);
    dirt = subtract(subtract(dirt, hard), walk);
    trail = subtract(subtract(subtract(trail, hard), walk), dirt);
    auto cut = [&](Paths& p) { p = intersect(thin(p, .03f), circle); };
    cut(asphalt);
    cut(sett);
    cut(walk);
    cut(dirt);
    cut(foot);
    cut(trail);
    cut(cycle);
    cut(pPark);
    cut(stony);
    cut(bays);
    cut(sandy);
    for (Paths* p : {&slabs, &faced}) *p = subtract(subtract(subtract(*p, walk), foot), cycle);
    cut(slabs);
    cut(faced);
    cut(cinder);
    for (auto& s : strips) cut(s.p);
    cut(pIsland);
    drapeAll(asphalt, cSurf, M_ASPHALT, Color(255, 255, 255));
    pave(sett, cSurf, M_SETT, SETTS, 0, true);
    pave(bays, cSurf, M_SETT, SETTS.scale(.985f), 0, false);
    drapeAll(pPark, cSurf, M_ASPHALT, Color(238, 238, 242));
    for (auto& s : ownSetts) {
        pave(intersect(stony, s.first), cSurf, M_SETT, s.second, 0, false);
        stony = subtract(stony, s.first);
    }
    pave(stony, cSurf, M_SETT, SETTS.scale(.985f), 0, false);
    drapeAll(sandy, cSurf, M_GRAVEL, Color(240, 224, 200));
    drapeAll(slabs, cSurf, M_PAVER, Color(226, 220, 208), .01f);
    auto face = [&](const Paths& own, const Drawn& d, float lift) {  // concrete, tiles, setts, slabs, earth
        const std::string& look = d.f->get("look");
        Color c(214, 210, 200);
        const bool set = isColour(d.f->get("tint"), c);
        if (look == "cubes" && !set) paveCubes(own, lift, cSurf);
        else if (look == "cubes") pave(own, cSurf, M_CUBES, c, lift, false);
        else if (look == "setts") pave(own, cSurf, M_SETT, set ? c : SETTS, lift, false);
        else if (look == "asphalt") drapeAll(own, cSurf, M_ASPHALT, set ? c : Color(238, 238, 242), lift);
        else if (look == "gravel") drapeAll(own, cSurf, M_GRAVEL, set ? c : Color(240, 224, 200), lift);
        else if (look == "sand") drapeAll(own, cSurf, M_CONCRETE, set ? c : Color(236, 216, 188), lift);
        else if (look == "soil") drapeAll(own, cSurf, M_SOIL, set ? c : Color(206, 190, 164), lift);
        else if (look == "slabs") {  // granite slabs, their long sides at a compass heading: the shader reads the alpha
            const float turn = std::fmod(d.f->num("turn", 106.9f) - 106.9f + 270.f, 180.f) - 90.f;
            drapeAll(own, cSurf, M_GRANITE, (set ? c : SLABS).withA(200 + int(std::lround(turn / 3))), lift + .002f);
        } else drapeAll(own, cSurf, look == "tiles" ? M_PAVER : M_CONCRETE, c, lift);
    };
    // Where two of the areas that follow overlap, the first one counts.
    struct Taken {
        std::vector<std::pair<Clipper2Lib::Rect64, Paths>> parts;
        Paths free(Paths p) {
            if (p.empty()) return p;
            const auto box = GetBounds(p);
            for (auto& t : parts)
                if (t.first.Intersects(box)) p = subtract(p, t.second);
            if (!p.empty()) parts.push_back({box, p});
            return p;
        }
        Paths all() const {
            Paths o;
            for (auto& t : parts) o.insert(o.end(), t.second.begin(), t.second.end());
            return unite(o);
        }
    } laid, seen;
    for (const Drawn& d : drawn) {
        if (!isFaced(d)) continue;
        const Paths own = laid.free(intersect(unite(shape(d)), faced));
        if (own.empty()) continue;
        const bool up = d.f->is("raised", "1");
        if (up)
            for (auto& q : toPolys(own)) out.raised.push_back(q);
        face(own, d, up ? .13f : .012f);
    }
    slabs = merge(slabs, laid.all());
    drapeAll(dirt, cSurf, M_GRAVEL, Color(226, 206, 176));
    drapeAll(cinder, cSurf, M_GRAVEL, Color(214, 198, 172), .01f);
    for (auto& s : strips) {
        Color c(214, 208, 198);
        isColour(s.f->get("tint"), c);
        if (s.f->is("look", "cubes")) pave(s.p, cOver, M_CUBES, c, .012f, false);
        else drapeAll(s.p, cOver, M_PAVER, c, .012f);
    }
    drapeAll(foot, cSurf, M_PAVER, Color(232, 228, 220), .02f);
    drapeAll(trail, cSurf, M_GRAVEL, Color(214, 196, 166));
    drapeAll(cycle, cSurf, M_ASPHALT, Color(182, 184, 190), .01f);
    const float KERB = .13f;
    const Color kerb(205, 202, 196);
    const Paths town = circlePath(900, 90);  // granite cubes in the town, slabs outside it
    for (const Drawn& d : drawn) {
        if (d.kind != "pavement" || d.f->get("look").empty()) continue;
        if (const Paths here = seen.free(intersect({toPath(d.r)}, walk)); !here.empty()) face(here, d, KERB);
    }
    const Paths plain = subtract(walk, seen.all());  // pavements for which no other surface was seen
    paveCubes(intersect(plain, town), KERB, cSurf);
    drapeAll(subtract(plain, town), cSurf, M_PAVER, Color(222, 219, 212), KERB);
    if (!own.empty()) layDeck(deck(), own, cSurf, M_GRANITE, SLABS, KERB);
    drapeAll(intersect(ride, circle), cOver, M_ASPHALT, Color(182, 184, 190), KERB + .008f);
    // kerbstones: a strip of pale granite where the pavement meets the carriageway
    if (const Paths paved = merge(walk, own); !paved.empty())
        drapeAll(intersect(intersect(inflate(hard, .17f), paved), circle), cSurf, M_GRANITE, Color(214, 211, 203),
                 KERB + .008f);
    const Paths rim = verge.empty() ? verge : intersect(inflate(hard, .24f), verge);
    drapeAll(rim, cSurf, M_GRANITE, Color(214, 211, 203), KERB);
    drapeAll(pIsland, cSurf, M_GRASS, Color(142, 160, 104), .22f);
    pave(ring, cOver, M_SETT, SETTS, .05f, false);
    auto edges = [&](const Paths& p, float h, Color c) {
        for (auto& q : toPolys(p)) {
            auto one = [&](const Ring& r) {
                for (size_t i = 0; i < r.size(); i++) {
                    Ring e = {r[i], r[(i + 1) % r.size()]};
                    vec2 m = mix(e[0], e[1], .5f);
                    if (!in(m, .3f) || tile.cuts(e[0], e[1])) continue;  // where the model or this piece is cut off
                    std::vector<float> t;
                    ter.splitLine(e[0], e[1], t);
                    vec2 n = perpR(normalize(e[1] - e[0]));
                    for (size_t s = 0; s + 1 < t.size(); s++) {
                        vec2 a = mix(e[0], e[1], t[s]), b = mix(e[0], e[1], t[s + 1]);
                        // each piece belongs to the square it lies in, or a long kerb would go when its middle does
                        Mesh& o = cSurf[size_t(chunkOf(mix(a, b, .5f)))];
                        float ha = ter.at(a), hb = ter.at(b);
                        o.quad(toWorld(a, ha - .06f), toWorld(b, hb - .06f), toWorld(b, hb + h), toWorld(a, ha + h),
                               {n.x, 0, -n.y}, M_GRANITE, c, {0, 0}, {length(b - a), h});
                    }
                    const float L = length(e[1] - e[0]);
                    if (length(m) < (LIGHT ? 60 : 520) && L > .5f)  // the joints between the kerbstones
                        for (float u = .5f; u < L; u += 1.05f) {
                            const vec2 a = mix(e[0], e[1], u / L), d = normalize(e[1] - e[0]), in = -n;
                            const float z = ter.at(a) + h + .0105f;
                            const Color j(96, 92, 84);
                            Mesh& o = cSurf[size_t(chunkOf(a))];
                            o.quad(toWorld(a - d * .004f, z), toWorld(a + d * .004f, z),
                                   toWorld(a + d * .004f + in * .17f, z), toWorld(a - d * .004f + in * .17f, z),
                                   {0, 1, 0}, M_PLAIN, j, {0, 0}, {1, 1});
                            o.quad(toWorld(a - d * .004f + n * .003f, z - h - .02f),
                                   toWorld(a + d * .004f + n * .003f, z - h - .02f),
                                   toWorld(a + d * .004f + n * .003f, z), toWorld(a - d * .004f + n * .003f, z),
                                   {n.x, 0, -n.y}, M_PLAIN, j, {0, 0}, {1, 1});
                        }
                }
            };
            one(q.outer);
            for (auto& hle : q.holes) one(hle);
        }
    };
    edges(walk, KERB, kerb);
    edges(own, KERB, kerb);
    edges(rim, KERB, kerb);
    edges(pIsland, .22f, kerb);
    edges(ring, .05f, kerb);
    // Beds with kerbstones of their own, as wide as the notes say, round pale trodden earth or grass.
    Paths stones, trodden, turf;
    for (const Drawn& d : drawn) {
        const float rim = d.kind == "bed" ? d.f->num("rim", 0) : 0;
        if (rim <= 0) continue;
        const Paths own = intersect({toPath(d.r)}, beds), in = intersect(inflate(own, -rim), own);
        for (auto& q : subtract(own, in)) stones.push_back(q);
        for (auto& q : in) (d.f->is("look", "soil") ? trodden : turf).push_back(q);
    }
    const Paths wide = merge(merge(unite(stones), unite(trodden)), unite(turf));
    drapeAll(unite(trodden), cSurf, M_CONCRETE, Color(206, 182, 150), .115f);
    drapeAll(unite(turf), cSurf, M_GRASS, Color(150, 166, 108), .115f);
    drapeAll(unite(stones), cSurf, M_GRANITE, Color(208, 205, 198), .15f);
    if (!beds.empty()) {
        drapeAll(subtract(subtract(pBed, inflate(subtract(circle, pBed), .09f)), wide), cSurf, M_GRASS,
                 Color(150, 166, 108), .12f);
        drapeAll(subtract(subtract(soilBed, inflate(subtract(circle, soilBed), .09f)), wide), cSurf, M_SOIL,
                 Color(178, 172, 160), .12f);
        drapeAll(subtract(intersect(inflate(subtract(circle, beds), .09f), beds), wide), cSurf, M_CONCRETE,
                 Color(196, 193, 186), .15f);
        edges(beds, .15f, Color(190, 187, 180));
    }
    for (auto& d : ter.decks) {  // the side of a pavement that is held above the street
        if (!d.drawn || d.pit || !tile.holds(d.c)) continue;
        for (size_t i = 0; i < d.r.size(); i++) {
            const vec2 a = d.r[i], b = d.r[(i + 1) % d.r.size()], n = perpR(normalize(b - a));
            std::vector<float> t;
            ter.splitLine(a, b, t);
            for (size_t s = 0; s + 1 < t.size(); s++) {
                const vec2 p = mix(a, b, t[s]), q = mix(a, b, t[s + 1]);
                const float hi = d.z + .13f, lp = std::min(hi, ter.at(p + n * .1f) - .2f),
                            lq = std::min(hi, ter.at(q + n * .1f) - .2f);
                cSurf[size_t(chunkOf(mix(p, q, .5f)))].quad(toWorld(p, lp), toWorld(q, lq), toWorld(q, hi),
                                                            toWorld(p, hi), {n.x, 0, -n.y}, M_CONCRETE,
                                                            Color(186, 182, 172), {0, 0}, {length(q - p), hi - lp});
            }
        }
    }
    out.walk = merge(walk, own);
    for (auto& q : toPolys(out.walk)) out.raised.push_back(q);
    for (auto& q : toPolys(beds)) out.raised.push_back(q);
    out.bed = beds, out.carriage = asphalt, out.sett = sett, out.cycle = cycle, out.ride = ride;
    out.dirt = merge(dirt, trail), out.foot = merge(foot, merge(slabs, cinder));
    out.park = merge(pPark, merge(merge(stony, bays), sandy));
    out.island = pIsland, out.build = pBuild;
    // Flat granite slabs part the carriageway from the bays; rows of pale stones part bay from bay.
    const Paths bed = merge(merge(sett, asphalt), bays);
    Nearby bedAt(bed), baysAt(bays), stonyAt(stony), walkAt(walk);
    auto put = [&](const Ring& q, std::vector<Mesh>& to, Mat m, Color c, float lift, vec2 dir, float scale) {
        const vec2 mid = centroid(q);
        if (!in(mid, 2) || !tile.holds(mid)) return;
        for (auto& w : toPolys(intersect({toPath(q)}, bedAt.at(mid)))) {
            Mesh& o = to[size_t(chunkOf(mid))];
            const size_t from = o.v.size();
            ter.drape(w, o, m, c, lift);
            for (size_t i = from; i < o.v.size(); i++) {
                const vec2 k = toMap(o.v[i].p) - q[0];
                o.v[i].u = dot(k, dir) * scale;
                o.v[i].v = dot(k, perpL(dir)) * scale;
            }
        }
    };
    for (const Road& r : roads)
        for (auto& y : r.bays) {
            const float w = y.depth, side = y.side, end = std::min(y.to, r.len);
            for (float t = y.from; t < end - .5f; t += 1.05f) {
                vec2 d, e;
                const vec2 a = roadPoint(r, t, &d), b = roadPoint(r, std::min(t + 1.042f, end), &e),
                           na = perpL(d) * side, nb = perpL(e) * side;
                Ring q = {a + na * (r.hw - .16f), b + nb * (r.hw - .16f), b + nb * (r.hw + .16f),
                          a + na * (r.hw + .16f)};
                makeCCW(q);
                put(q, cOver, M_GRANITE,
                    Color(222, 219, 211).scale(.92f + .12f * hash2(int(t * 7), int(r.id & 1023), 1)), .004f, d, 1);
            }
            // Whole bays between one tree and the next; a line where one bay ends and another begins.
            const float room = end - y.from,
                        step = y.lean > 0 ? room / std::max(1.f, std::round(room / y.step())) : y.step();
            for (float t = y.from + (y.lean > 0 ? step : .3f); t < end - (y.lean > 0 ? .6f : 0.f); t += step) {
                vec2 d;
                const vec2 a = roadPoint(r, t, &d), n = perpL(d) * side, far = d * (y.lean * w),
                           half = d * (.055f * std::sqrt(1 + y.lean * y.lean));
                Ring q = {a + n * (r.hw + .18f) - half, a + n * (r.hw + .18f) + half,
                          a + n * (r.hw + w - .05f) + far + half, a + n * (r.hw + w - .05f) + far - half};
                makeCCW(q);
                put(q, cOver, M_CALCADA, Color(255, 253, 246), .004f, n, .48f);
            }
        }
    // Street trees stand in squares of bare earth with a granite rim.
    for (const Drawn& d : drawn) {
        if (d.kind != "tree" || length(d.c) > 900 || !tile.holds(d.c)) continue;
        const Paths at{toPath(rectRing(d.c, {1, 0}, .3f, .3f))};
        const bool inBay = !intersect(at, baysAt.at(d.c)).empty() || !intersect(at, stonyAt.at(d.c)).empty();
        if (!inBay && intersect(at, walkAt.at(d.c)).empty()) continue;
        vec2 u(1, 0);
        float s;
        if (const int i = nearestRoad(d.c, 24, &s); i >= 0) roadPoint(this->roads[size_t(i)], s, &u);
        const float R = inBay ? 1.f : .62f, z = inBay ? .1f : KERB;
        const Paths in{toPath(rectRing(d.c, u, R, R))},
            rimOf = subtract({toPath(rectRing(d.c, u, R + .16f, R + .16f))}, in);
        std::vector<Mesh>& o = cOver;
        for (auto& q : toPolys(in)) ter.drape(q, o[size_t(chunkOf(d.c))], M_SOIL, Color(214, 196, 168), z + .006f);
        for (auto& q : toPolys(rimOf))
            ter.drape(q, o[size_t(chunkOf(d.c))], M_GRANITE, Color(212, 209, 201), z + (inBay ? .04f : .008f));
        if (inBay) {
            const Ring b = rectRing(d.c, u, R + .16f, R + .16f);
            for (size_t i = 0; i < 4; i++) {
                const vec2 p0 = b[i], p1 = b[(i + 1) % 4], n = perpR(normalize(p1 - p0));
                o[size_t(chunkOf(d.c))].quad(toWorld(p0, ter.at(p0) - .05f), toWorld(p1, ter.at(p1) - .05f),
                                             toWorld(p1, ter.at(p1) + z + .04f), toWorld(p0, ter.at(p0) + z + .04f),
                                             {n.x, 0, -n.y}, M_GRANITE, Color(196, 193, 186), {0, 0},
                                             {length(p1 - p0), z});
            }
        }
    }
}

// Whether a place belongs to a junction that was traced from the aerial photo.
bool World::redrawn(vec2 p) const {
    for (auto& q : pRedo) {
        Ring r;
        for (auto& a : q) r.push_back({float(a.x / 1000.), float(a.y / 1000.)});
        if (inside(r, p)) return true;
    }
    return false;
}

void World::markings() {
    const Color white(238, 238, 232);
    std::vector<vec2> stops;
    std::vector<float> stopR;  // places where lines must break
    std::unordered_map<int64_t, std::vector<vec2>> grid;
    auto key = [](vec2 p) {
        return int64_t(uint64_t(int64_t(std::floor(p.x / 32))) << 32 ^ uint32_t(int(std::floor(p.y / 32))));
    };
    for (auto& q : rv)
        if (q.deg >= 3) {
            stops.push_back(q.p);
            stopR.push_back(q.maxHw + 3.5f);
        }
    std::vector<std::tuple<vec2, vec2, float>> zebra;
    std::unordered_map<int64_t, vec2> xing;
    for (auto& [id, n] : osm.nodes)
        if (n.tags.is("highway", "crossing") && !n.tags.is("crossing", "unmarked") &&
            !n.tags.is("crossing:markings", "no") && in(n.p, 3) && !redrawn(n.p))
            xing[id] = n.p;
    for (auto& w : osm.ways) {
        if (!w.tags.has("highway")) continue;
        for (auto& r : roads)
            if (r.id == w.id && drivable(r.cls)) {
                for (size_t i = 0; i < w.refs.size(); i++) {
                    auto it = xing.find(w.refs[i]);
                    if (it == xing.end()) continue;
                    auto P = [&](size_t k) { return osm.nodes[w.refs[k]].p; };
                    vec2 d = normalize(P(std::min(i + 1, w.refs.size() - 1)) - P(i ? i - 1 : 0));
                    size_t near = 0;
                    for (size_t q = 0; q < r.v.size(); q++)
                        if (length(rv[size_t(r.v[q])].p - it->second) < length(rv[size_t(r.v[near])].p - it->second))
                            near = q;
                    zebra.emplace_back(it->second, d, r.w[near]);
                    stops.push_back(it->second);
                    stopR.push_back(4.f);
                    xing.erase(it);
                }
                break;
            }
    }
    for (size_t i = 0; i < stops.size(); i++) grid[key(stops[i])].push_back({float(i), 0});
    auto blockedAt = [&](vec2 p) {
        for (int a = -1; a <= 1; a++)
            for (int b = -1; b <= 1; b++) {
                auto it = grid.find(key(p + vec2(a * 32.f, b * 32.f)));
                if (it != grid.end())
                    for (vec2 k : it->second)
                        if (length(stops[size_t(k.x)] - p) < stopR[size_t(k.x)]) return true;
            }
        return false;
    };
    auto paint = [&](Ring r, float lift = 0) {
        makeCCW(r);
        vec2 c = centroid(r);
        if (!in(c, 1)) return;
        Poly p;
        p.outer = std::move(r);
        ter.drape(p, cOver[size_t(chunkOf(c))], M_PAINT, white, lift);
    };
    auto up = [](const Drawn& d) {  // on a pavement or on the grass of an island, not on the street
        return d.f->is("up", "1") ? .13f : d.f->is("up", "2") ? .22f : 0.f;
    };
    for (auto& [c, d, hw] : zebra) {
        vec2 n = perpL(d);
        int k = std::max(3, int(2 * hw / .95f));
        for (int i = 0; i < k; i++) {
            float o = (i - (k - 1) / 2.f) * (2 * hw - .3f) / k;
            paint(rectRing(c + n * o, d, 1.9f, .24f));
        }
        // raised crossings by the town hall and the library have ramps in a chequered pattern
        for (vec2 p : {vec2(-11.7f, -116.9f), vec2(8, -106.5f), vec2(5.6f, -113.8f), vec2(20.7f, -9.9f)})
            if (length(p - c) < 2.5f)
                for (int s = -1; s <= 1; s += 2)
                    for (int j = 0; j < 3; j++)
                        for (int i = (j + (s > 0 ? 1 : 0)) & 1; i < int(2 * hw / .5f); i += 2)
                            paint(rectRing(
                                c + n * (-hw + .3f + .5f * float(i)) + d * (float(s) * (2.35f + .5f * float(j))), d,
                                .25f, .25f));
    }
    crossings.clear();
    for (auto& [c, d, hw] : zebra) crossings.push_back({c, d, hw});
    for (auto& q : drawn) {  // seen in pictures: a line over the street from kerb to kerb
        if (q.kind != "zebra" || q.r.size() < 2) continue;
        const vec2 a = q.r.front(), b = q.r.back(), n = normalize(b - a);
        vec2 d = perpL(n);
        if (!q.f->get("turn").empty()) {  // stripes that do not stand square to the way over the street
            const float t = q.f->num("turn", 0) * PI / 180;
            d = {std::sin(t), std::cos(t)};
        }
        const float L = length(b - a), half = q.f->num("length", 3.8f) / 2, step = q.f->num("step", .95f),
                    wide = q.f->num("stripe", .48f) / 2;
        const int k = std::max(2, int((L - .2f + step - 2 * wide) / step));
        const vec2 m = mix(a, b, .5f);
        for (int i = 0; i < k && !q.f->is("paint", "0"); i++) {
            const vec2 c = m + n * ((float(i) - float(k - 1) / 2) * step), w = perpL(d) * wide;
            paint({c - d * half - w, c + d * half - w, c + d * half + w, c - d * half + w});
        }
        if (q.f->is("chequered", "1"))
            for (int s = -1; s <= 1; s += 2)  // the ramps of a raised crossing
                for (int j = 0; j < 3; j++)
                    for (int i = (j + (s > 0 ? 1 : 0)) & 1; i < int(L / .5f); i += 2)
                        paint(rectRing(a + n * (.3f + .5f * float(i)) + d * (float(s) * (half + .45f + .5f * float(j))),
                                       d, .25f, .25f));
        crossings.push_back({m, d, L / 2});
    }
    stats.crossings = int(crossings.size());
    for (auto& d : drawn) {  // cubes of another colour let into a street
        if (d.kind != "inset") continue;
        Color c(214, 210, 200);
        isColour(d.f->get("tint"), c);
        const Paths own = intersect({toPath(d.r)}, circle);
        const float lift = up(d) + .012f;
        if (d.f->is("look", "white")) drapeAll(own, cOver, M_CALCADA, Color(255, 254, 248), lift);
        else if (d.f->is("look", "concrete")) drapeAll(own, cOver, M_CONCRETE, c, lift);
        else if (d.f->is("look", "slabs")) drapeAll(own, cOver, M_GRANITE, c, lift);
        else if (d.f->is("look", "asphalt")) drapeAll(own, cOver, M_ASPHALT, c, lift);
        else pave(own, cOver, M_CUBES, c, lift, false);
    }
    // on ground that was laid by hand (concrete, cubes, asphalt of a yard) paint lies a little higher
    std::vector<std::pair<vec2, vec2>> laid;
    std::vector<const Drawn*> yards_;
    for (auto& d : drawn)
        if (isFaced(d) || d.kind == "court") {
            vec2 lo, hi;
            bounds(d.r, lo, hi);
            laid.push_back({lo, hi}), yards_.push_back(&d);
        }
    auto over = [&](vec2 p) {
        for (size_t k = 0; k < laid.size(); k++)
            if (p.x > laid[k].first.x && p.x < laid[k].second.x && p.y > laid[k].first.y && p.y < laid[k].second.y &&
                inside(yards_[k]->r, p))
                return true;
        return false;
    };
    for (auto& d : drawn) {  // lines seen in pictures: "dash" gives the length of paint and of gap
        if (d.kind != "mark") continue;
        const float hw = d.f->num("width", .12f) / 2;
        float on = 1e9f, off = 0;
        std::sscanf(d.f->get("dash").c_str(), "%f %f", &on, &off);
        float left = on;
        bool wet = true;
        for (size_t i = 0; i + 1 < d.r.size(); i++) {
            const vec2 a = d.r[i], b = d.r[i + 1], u = normalize(b - a);
            for (float s = 0, L = length(b - a); s < L - .01f;) {
                const float e = std::min(L, s + std::min(left, 4.f));
                if (wet)
                    paint(rectRing(a + u * ((s + e) / 2), u, (e - s) / 2 + (on > 100 ? .02f : 0.f), hw),
                          up(d)                  ? .146f
                          : over(mix(a, b, .5f)) ? .014f
                                                 : 0.f);
                left -= e - s;
                if (left < .005f) wet = off > 0 ? !wet : true, left = wet ? on : off;
                s = e;
            }
        }
    }
    for (auto& r : roads) {
        if (r.bridge || r.roundabout || r.surf != Surf::Asphalt || r.cls > RC::Residential) continue;
        bool main = r.cls <= RC::Tertiary;
        if (!main && !(r.lanes >= 2 && r.urban)) continue;
        for (float s = 2; s + 3 < r.len; s += main ? 7.f : 9.f) {
            vec2 d;
            vec2 p = roadPoint(r, s + 1.5f, &d);
            if (r.oneway || blockedAt(p) || redrawn(p)) continue;
            paint(rectRing(p, d, r.solid ? 3.52f : 1.5f, .06f));
        }
        if (r.cls <= RC::Secondary && !r.oneway)
            for (int side = -1; side <= 1; side += 2)
                for (float s = 0; s < r.len - 4; s += 4) {
                    vec2 d0, d1;
                    float wa, wb;
                    vec2 a = roadPoint(r, s, &d0, nullptr, &wa), b = roadPoint(r, s + 4.02f, &d1, nullptr, &wb);
                    vec2 na = perpL(d0) * float(side), nb = perpL(d1) * float(side);
                    if (blockedAt(mix(a, b, .5f)) || redrawn(mix(a, b, .5f))) continue;
                    wa -= .28f;
                    wb -= .28f;
                    paint({a + na * (wa - .06f), b + nb * (wb - .06f), b + nb * (wb + .06f), a + na * (wa + .06f)});
                }
    }
    // cycle paths: white along both edges, a broken line in the middle
    {
        Paths lines;
        for (auto& r : roads) {
            if (r.cls != RC::Cycle || r.bridge) continue;
            for (float s = 0; s < r.len; s += 2) {
                vec2 d0, d1;
                float wa, wb;
                const vec2 a = roadPoint(r, s, &d0, nullptr, &wa),
                           b = roadPoint(r, std::min(r.len, s + 2.03f), &d1, nullptr, &wb);
                if (!in(a, 3)) continue;
                for (float side : {-1.f, 0.f, 1.f}) {
                    if (side == 0 && (r.hw < 1 || int(s / 2) % 3)) continue;
                    const vec2 na = perpL(d0), nb = perpL(d1);
                    const float o = side * (wa - .09f), e = side * (wb - .09f), t = .045f;
                    Ring q = {a + na * (o - t), b + nb * (e - t), b + nb * (e + t), a + na * (o + t)};
                    makeCCW(q);
                    lines.push_back(toPath(q));
                }
            }
        }
        lines = unite(lines);
        drapeAll(intersect(lines, pCycle), cOver, M_PAINT, white, .012f);
        drapeAll(intersect(lines, pRide), cOver, M_PAINT, white, .13f + .018f);
    }
    // iron covers in the carriageway, drains along the kerbs
    for (auto& r : roads) {
        if (r.cls > RC::Living || !r.urban || r.bridge || r.len < 24) continue;
        Rng g(mix64(uint64_t(r.id)) ^ 77);
        const Color iron(74, 74, 76), rim(52, 52, 54);
        auto put = [&](const Ring& q, Color c, float lift) {
            Poly p;
            p.outer = q;
            makeCCW(p.outer);
            ter.drape(p, cOver[size_t(chunkOf(q[0]))], M_METAL, c, lift);
        };
        for (float s = g.range(9, 22); s < r.len - 6; s += g.range(24, 42)) {
            vec2 d;
            const vec2 c = roadPoint(r, s, &d) + perpL(d) * g.range(-.25f, .25f) * r.hw;
            if (!in(c, 4) || !(occ.get(c) & OC_ROAD)) continue;
            for (int k = 0; k < 3; k++) {
                const float R = k == 0 ? .36f : k == 1 ? .31f : .1f;
                Ring q;
                for (int i = 0; i < 18; i++) q.push_back(c + vec2(std::cos(i * PI / 9), std::sin(i * PI / 9)) * R);
                put(q, k == 1 ? iron : rim, .006f + .002f * k);
            }
        }
        if (r.walk <= 0) continue;
        for (float s = g.range(5, 14); s < r.len - 5; s += g.range(17, 27))
            for (int side = -1; side <= 1; side += 2) {
                vec2 d;
                float half;
                const vec2 m = roadPoint(r, s, &d, nullptr, &half), n = perpL(d) * float(side),
                           c = m + n * (half - .2f);
                if (!in(c, 4) || !(occ.get(m + n * (half + .6f)) & OC_WALK)) continue;
                put(rectRing(c, d, .3f, .16f), rim, .006f);
                for (int k = -3; k <= 3; k++)
                    put(rectRing(c + d * (.075f * k), d, .018f, .14f), Color(112, 112, 114), .009f);
            }
    }
    // parking bays: rows of 2.5 x 5 m along the longer side of each car park
    for (auto& a : areas)
        if (a.kind == AK::Parking && a.area > 90 && !a.tags.is("bays", "0") && !(a.id > 0 && redrawn(a.c))) {
            OBB b = orientedBox(a.p.outer);
            Paths bay;
            bool strip = b.hv < 4;
            float row = strip ? b.hv * 2 : 16;
            for (float y = -b.hv; y < b.hv - 2; y += row)
                for (int half = 0; half < (strip ? 1 : 2); half++)
                    for (float x = -b.hu; x <= b.hu; x += strip && b.hv < 1.6f ? 5.5f : 2.5f) {
                        float cy = strip ? 0 : y + (half ? row - 2.5f : 2.5f);
                        vec2 c = b.c + b.u * x + b.v * cy;
                        float len = strip ? b.hv * .95f : 2.4f;
                        if (inside(a.p, c + b.v * len) && inside(a.p, c - b.v * len))
                            bay.push_back(toPath(rectRing(c, b.v, len, .05f)));
                    }
            bay = intersect(bay, pPark);
            perChunk(bay, [&](int k, const Polys& v) {
                for (auto& q : v) ter.drape(q, cOver[size_t(k)], M_PAINT, white);
            });
        }
}

void World::bridges() {
    spans.clear();
    for (auto& r : roads)
        if (r.bridge) {
            spans.push_back(int(&r - roads.data()));
            std::vector<vec2> p;
            std::vector<float> h;
            for (int k : r.v) {
                p.push_back(rv[size_t(k)].p);
                h.push_back(rv[size_t(k)].h);
            }
            if (!in(p[0], 4) || !in(p.back(), 4)) continue;
            vec2 d0 = normalize(p[0] - p[1]), d1 = normalize(p.back() - p[p.size() - 2]);
            p.insert(p.begin(), p[0] + d0 * 3);
            h.insert(h.begin(), ter.at(p[0]));
            p.push_back(p.back() + d1 * 3);
            h.push_back(ter.at(p.back()));
            Mesh& m = cAlways[size_t(chunkOf(p[p.size() / 2]))];
            float W = r.hw + (drivable(r.cls) ? 1.3f : .3f);
            bool big = r.len > 25;
            const Color stone(196, 188, 176);
            for (size_t i = 0; i + 1 < p.size(); i++) {
                vec2 na = miter(p, i), nb = miter(p, i + 1);
                auto Q = [&](size_t k, float o, float z) { return toWorld(p[k] + (k == i ? na : nb) * o, h[k] + z); };
                float L = length(p[i + 1] - p[i]);
                vec3 up(0, 1, 0);
                m.quad(Q(i, -r.hw, .03f), Q(i + 1, -r.hw, .03f), Q(i + 1, r.hw, .03f), Q(i, r.hw, .03f), up,
                       r.surf == Surf::Asphalt ? M_ASPHALT : M_SETT, Color(255, 255, 255), p[i],
                       p[i] + vec2(L, 2 * r.hw));
                for (int s = -1; s <= 1; s += 2) {
                    float a = r.hw * s, b = W * s, c = (W + .28f) * s;
                    m.quad(Q(i, a, .16f), Q(i + 1, a, .16f), Q(i + 1, b, .16f), Q(i, b, .16f), up, M_PAVER,
                           Color(222, 219, 212), {0, 0}, {L, 1.3f});
                    m.quad(Q(i, a, 0), Q(i + 1, a, 0), Q(i + 1, a, .16f), Q(i, a, .16f), M_CONCRETE, stone);
                    m.quad(Q(i, b, .1f), Q(i + 1, b, .1f), Q(i + 1, b, 1.05f), Q(i, b, 1.05f), M_ASHLAR, stone);
                    m.quad(Q(i, c, -.9f), Q(i + 1, c, -.9f), Q(i + 1, c, 1.05f), Q(i, c, 1.05f), M_ASHLAR, stone);
                    m.quad(Q(i, b, 1.05f), Q(i + 1, b, 1.05f), Q(i + 1, c, 1.05f), Q(i, c, 1.05f), up, M_GRANITE, stone,
                           {0, 0}, {L, .3f});
                }
                m.quad(Q(i, -W, -.9f), Q(i + 1, -W, -.9f), Q(i + 1, W, -.9f), Q(i, W, -.9f), {0, -1, 0}, M_CONCRETE,
                       stone, {0, 0}, {L, 2 * W});
            }
            if (big)
                for (float s = 14; s < r.len - 8; s += 15) {
                    vec2 d;
                    float z;
                    vec2 c = roadPoint(r, s, &d, &z);
                    m.box(c, perpL(d), W * .9f, .7f, ter.at(c) - 3, z - .85f, M_ASHLAR, stone, false);
                }
        }
}

void World::waterMesh() {
    for (auto& s : streams)
        if (!s.culvert && !s.river) {  // a brook lies on its bed, narrower than the ground mesh could carve it
            drapeAll(intersect(ribbon({s.p}, s.width * .45f), circle), cWater, M_WATER, Color(74, 84, 66, 120), .05f);
        } else if (!s.culvert) {
            float w = s.width / 2 + 3, run = 0;
            std::vector<vec2> n(s.p.size());
            for (size_t i = 0; i < s.p.size(); i++) n[i] = miter(s.p, i);
            for (size_t i = 0; i + 1 < s.p.size(); i++) {
                vec2 a = s.p[i], b = s.p[i + 1];
                float L = length(b - a);
                const int K = 6;
                Mesh& m = cWater[size_t(chunkOf(mix(a, b, .5f)))];
                for (int k = 0; k < K; k++) {
                    float o0 = lerp(-w, w, float(k) / K), o1 = lerp(-w, w, float(k + 1) / K);
                    vec2 q[4] = {a + n[i] * o0, b + n[i + 1] * o0, b + n[i + 1] * o1, a + n[i] * o1};
                    if (!in(q[0], 1) || !in(q[1], 1) || !in(q[2], 1) || !in(q[3], 1)) continue;
                    m.quad(toWorld(q[0], s.h[i]), toWorld(q[1], s.h[i + 1]), toWorld(q[2], s.h[i + 1]),
                           toWorld(q[3], s.h[i]), {0, 1, 0}, M_WATER, Color(70, 96, 84, 255), {run, o0}, {run + L, o1});
                }
                run += L;
            }
        }
    for (auto& a : areas)
        if (a.kind == AK::Water && a.area > 8) {
            float lo, hi;
            ter.range(a.p.outer, lo, hi);
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(a.p, v, ix);
            Mesh& m = cWater[size_t(chunkOf(a.c))];
            uint32_t f = uint32_t(m.v.size());
            for (vec2 p : v) m.vert(toWorld(p, hi + .25f), {0, 1, 0}, M_WATER, p.x, p.y, Color(70, 100, 86, 60));
            for (uint32_t k : ix) m.i.push_back(f + k);
            Mesh& e = cAlways[size_t(chunkOf(a.c))];
            Ring o;
            for (auto& q : inflate({toPath(a.p.outer)}, .35f, true))
                for (auto& pt : q) o.push_back({float(pt.x / 1000.), float(pt.y / 1000.)});
            if (o.size() > 2)
                for (size_t i = 0; i < o.size(); i++) {
                    Wall wl(o[i], o[(i + 1) % o.size()]);
                    wl.rect(e, 0, wl.L, lo - .4f, hi + .45f, 0, M_CONCRETE, Color(190, 186, 176));
                    wl.rect(e, 0, wl.L, hi, hi + .45f, -.3f, M_CONCRETE, Color(170, 168, 160));
                    e.quad(wl.P(0, hi + .45f), wl.P(wl.L, hi + .45f), wl.P(wl.L, hi + .45f, -.32f),
                           wl.P(0, hi + .45f, -.32f), {0, 1, 0}, M_CONCRETE, Color(196, 192, 182), {0, 0}, {wl.L, .3f});
                }
        }
}

vec2 World::roadPoint(const Road& r, float s, vec2* dir, float* h, float* half) const {
    float a = 0;
    for (size_t i = 0; i + 1 < r.v.size(); i++) {
        const RoadVert &p = rv[size_t(r.v[i])], &q = rv[size_t(r.v[i + 1])];
        float L = length(q.p - p.p);
        if (s <= a + L || i + 2 == r.v.size()) {
            float t = L > 0 ? clampv((s - a) / L, 0.f, 1.f) : 0;
            if (dir) *dir = normalize(q.p - p.p);
            if (h) *h = lerp(p.h, q.h, t);
            if (half) *half = lerp(r.w[i], r.w[i + 1], t);
            return mix(p.p, q.p, t);
        }
        a += L;
    }
    return rv[size_t(r.v[0])].p;
}
int World::nearestRoad(vec2 p, float maxDist, float* s, bool named) const {
    int best = -1;
    float bd = maxDist;
    for (size_t k = 0; k < roads.size(); k++) {
        auto& r = roads[k];
        if (!drivable(r.cls) || (named && r.name.empty()) || length(rv[size_t(r.v[0])].p - p) > r.len + maxDist)
            continue;
        float a = 0;
        for (size_t i = 0; i + 1 < r.v.size(); i++) {
            vec2 u = rv[size_t(r.v[i])].p, w = rv[size_t(r.v[i + 1])].p;
            float t, d = distToSegment(p, u, w, &t), L = length(w - u);
            if (d < bd) {
                bd = d;
                best = int(k);
                if (s) *s = a + t * L;
            }
            a += L;
        }
    }
    return best;
}
std::string World::streetAt(vec2 p) const {
    int k = nearestRoad(p, 45, nullptr, true);
    return k < 0 ? std::string() : roads[size_t(k)].name;
}
std::string World::parishAt(vec2 p) const {
    for (auto& f : parishes) {
        Ring r;
        for (auto& q : f.rings[0]) r.push_back(proj.toMap(q.second, q.first));
        if (inside(r, p)) return f.get("name");
    }
    return "Vila Verde";
}
float World::paveAt(vec2 p) const {
    const float f = floorAt(p);
    if (!raised.at(p)) return f;
    if (const Terrain::Deck* d = ter.deckAt(p)) return d->z + (d->drawn ? .13f : .03f);
    return f > ter.at(p) + .02f ? f : f + .13f;
}
float World::footAt(vec2 p) const {
    const float f = paveAt(p);
    return std::max({f > ter.at(p) + .02f ? f : f + .012f, solid.stair(p), spans.empty() ? f : groundAt(p)});
}
float World::groundAt(vec2 p) const {
    float g = floorAt(p);
    for (int k : spans) {
        const Road& r = roads[size_t(k)];
        for (size_t i = 0; i + 1 < r.v.size(); i++) {
            auto &u = rv[size_t(r.v[i])], &w = rv[size_t(r.v[i + 1])];
            float t, d = distToSegment(p, u.p, w.p, &t);
            if (d < r.hw + 1.3f) g = std::max(g, lerp(u.h, w.h, t) + .03f);
        }
    }
    return g;
}

}  // namespace vv
