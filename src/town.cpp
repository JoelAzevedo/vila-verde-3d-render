// Reads areas and buildings from the map, then completes the town where the map has streets but no houses.
#include <set>

#include "facade.h"
#include "words.h"

namespace vv {

Ring World::wayRing(const OsmWay& w) const {
    Ring r;
    for (size_t i = 0; i + (w.closed() ? 1 : 0) < w.refs.size(); i++) {
        auto n = osm.nodes.find(w.refs[i]);
        if (n != osm.nodes.end()) r.push_back(n->second.p);
    }
    return r;
}

bool World::load(std::string& err) {
    bool ok;
    std::string p = findData("vila_verde.osm"),
                q[] = {findData("relief_near.asc"), findData("relief_mid.asc"), findData("relief_far.asc")};
    if (p.empty() || q[0].empty() || q[1].empty() || q[2].empty()) {
        err = "data files not found (run from the repository, or keep data/ next to the program)";
        return false;
    }
    if (!osm.parse(readFile(p, &ok)) || !ok) {
        err = "could not read " + p;
        return false;
    }
    for (size_t k = 0; k < relief.size(); k++)
        if (!relief[k].parse(readFile(q[k], &ok)) || !ok) {
            err = "could not read " + q[k];
            return false;
        }
    std::string o = findData("buildings.geojson");
    if (!o.empty()) {
        outlines = readFootprints(readFile(o, &ok));
        if (outlines.empty()) {
            err = "could not read any building from " + o;
            return false;
        }
    }
    o = findData("landuse.geojson");
    if (!o.empty()) landuse = readFeatures(readFile(o, &ok));
    o = findData("traced.geojson");
    if (!o.empty()) traced = readFeatures(readFile(o, &ok));
    o = findData("parishes.geojson");
    if (!o.empty()) parishes = readFeatures(readFile(o, &ok));
    o = findData("heights.csv");
    if (!o.empty()) surveyed = readFile(o, &ok);
    for (size_t k = 0; k < 2; k++)
        if (o = findData(k ? "cover_far.png" : "cover_near.png"); !o.empty()) farCover[k] = readFile(o, &ok);
    return true;
}

// Rings of a multipolygon relation: member ways joined end to end.
static std::vector<Ring> assemble(const OsmData& o, const OsmRelation& r, const char* role) {
    std::vector<std::vector<int64_t>> parts;
    for (auto& m : r.members)
        if (m.way && (m.role == role || (m.role.empty() && !std::strcmp(role, "outer")))) {
            auto it = o.wayIndex.find(m.ref);
            if (it != o.wayIndex.end()) parts.push_back(o.ways[it->second].refs);
        }
    std::vector<Ring> out;
    while (!parts.empty()) {
        auto cur = parts.back();
        parts.pop_back();
        for (bool go = true; go && cur.front() != cur.back();) {
            go = false;
            for (size_t i = 0; i < parts.size(); i++) {
                auto& p = parts[i];
                if (p.front() == cur.back()) cur.insert(cur.end(), p.begin() + 1, p.end());
                else if (p.back() == cur.back()) cur.insert(cur.end(), p.rbegin() + 1, p.rend());
                else continue;
                parts.erase(parts.begin() + long(i));
                go = true;
                break;
            }
        }
        Ring g;
        for (size_t i = 0; i + 1 < cur.size(); i++) {
            auto n = o.nodes.find(cur[i]);
            if (n != o.nodes.end()) g.push_back(n->second.p);
        }
        if (g.size() > 2) out.push_back(g);
    }
    return out;
}

void World::parseAreas() {
    auto kind = [](const Tags& t, float ar, AK& k) {
        const std::string &am = t.get("amenity"), &le = t.get("leisure"), &lu = t.get("landuse"),
                          &na = t.get("natural");
        if (t.has("building")) return false;
        if (t.is("area", "yes") && t.has("highway")) {
            k = t.is("highway", "pedestrian") ? AK::Square : AK::Forecourt;
            return true;
        }
        if (am == "parking") {
            if (t.is("parking", "underground") || t.num("layer", 0) < 0) return false;
            k = AK::Parking;
            return true;
        }
        if (le == "pitch") k = AK::Pitch;
        else if (le == "swimming_pool") k = ar > 2000 ? AK::PoolComplex : AK::Pool;
        else if (le == "garden") k = AK::Garden;
        else if (le == "park") k = AK::Park;
        else if (le == "playground") k = AK::Playground;
        else if (le == "stadium") k = AK::Stadium;
        else if (am == "school" || am == "kindergarten" || am == "college" || lu == "education") k = AK::School;
        else if (am == "hospital" || am == "fire_station" || am == "arts_centre" || am == "social_facility" ||
                 am == "clinic")
            k = AK::Civic;
        else if (lu == "grass") k = AK::Grass;
        else if (lu == "cemetery" || am == "grave_yard") k = AK::Cemetery;
        else if (lu == "retail" || lu == "commercial" || t.has("shop")) k = AK::Retail;
        else if (t.has("public_transport")) k = AK::Platform;
        else if (t.is("place", "square")) k = AK::Square;
        else if (na == "water") k = AK::Water;
        else if (na == "beach") k = AK::Beach;
        else if (lu == "forest" || na == "wood") k = AK::Wood;
        else if (na == "scrub") k = AK::Scrub;
        else if (lu == "meadow") k = AK::Meadow;
        else if (t.is("man_made", "storage_tank")) k = AK::Tank;
        else if (lu == "residential") k = AK::Town;
        else return false;
        return true;
    };
    for (auto& w : osm.ways) {
        if (!w.closed()) continue;
        Ring r = simplify(wayRing(w), .06f);
        if (r.size() < 3) continue;
        Area a;
        a.area = areaOf(r);
        if (!kind(w.tags, a.area, a.kind)) continue;
        makeCCW(r);
        a.c = centroid(r);
        if (!meets(r)) continue;
        a.p.outer = r;
        a.id = w.id;
        a.name = w.tags.get("name");
        a.tags = w.tags;
        if (a.kind == AK::Town && a.area > areaOf(town.outer.empty() ? Ring{{0, 0}, {1, 0}, {0, 1}} : town.outer))
            town = a.p;
        areas.push_back(a);
    }
    for (auto& rel : osm.relations) {
        Area a;
        if (!kind(rel.tags, 1e6f, a.kind)) continue;
        for (auto& o : assemble(osm, rel, "outer")) {
            if (!meets(o)) continue;
            a.p.outer = o;
            makeCCW(a.p.outer);
            a.p.holes.clear();
            for (auto& h : assemble(osm, rel, "inner"))
                if (inside(o, h[0])) {
                    if (signedArea(h) > 0) std::reverse(h.begin(), h.end());
                    a.p.holes.push_back(h);
                }
            a.id = rel.id;
            a.area = areaOf(o);
            a.c = centroid(o);
            a.tags = rel.tags;
            areas.push_back(a);
        }
    }
    drawnAreas();
}

void World::parseBuildings() {
    auto take = [&](int64_t id, const Tags& t, Ring r) {
        // building outlines on the map sit a little west of the 2025 aerial photo, measured on six landmarks
        if (id > 0)
            for (vec2& p : r) p.x += OUTLINE_DX;
        r = simplify(r, .12f);
        if (id == 159377839) r = courtOutline();
        if (id == 185016788 || id == 185016831) r = alivioOutline(id == 185016831);
        if (r.size() < 3) return;
        makeCCW(r);
        vec2 c = centroid(r);
        if (!in(c)) return;
        if (id == 347382653) return;  // front part of the town hall, drawn with it
        Building b;
        b.fp = r;
        b.id = id;
        b.seed = mix64(uint64_t(id));
        b.name = t.get("name");
        const float A = areaOf(r), dc = length(c);
        const std::string& k = t.get("building");
        const std::string& am = t.get("amenity");
        int lv = int(t.num("building:levels", 0));
        Rng rng(b.seed);
        b.levelH = 2.9f;
        bool shop = t.has("shop") || am == "fast_food" || am == "cafe" || am == "restaurant" || am == "car_wash";
        if (id == 347382497) b.landmark = LM_LIBRARY;
        else if (id == 159377826) b.landmark = LM_TOWNHALL;
        else if (id == 159377839) b.landmark = LM_COURT;
        else if (id == 347382578) b.landmark = LM_NEWCHURCH;
        else if (id == 347382701) b.landmark = LM_HALL;
        else if (id == 419451257) b.landmark = LM_OLDCHURCH;
        else if (id == 900361977) b.landmark = LM_BARBUDO;
        else if (id == 185016788) b.landmark = LM_ALIVIO;
        else if (id == 185016831) b.landmark = LM_ALIVIO_OLD;
        else if (k == "church" || k == "chapel" || am == "place_of_worship") b.landmark = A > 60 ? LM_RURALCHURCH : 0;
        if (b.landmark == LM_TOWNHALL || b.landmark == LM_COURT) {
            b.kind = BK::Public;
            b.levels = 2;
            b.levelH = 4.4f;
        } else if (b.landmark) {
            b.kind = BK::Church;
            b.levels = 2;
        } else if (k == "roof" || k == "carport") {
            b.kind = BK::Canopy;
            b.levels = 1;
            b.levelH = 5.1f;
            if (A > 60 && A < 700) b.flags |= BF_SHOPS;  // fuel stations
            b.roof = RK::Flat;
        } else if (k == "ruins") {
            b.kind = BK::Ruin;
            b.levels = 1;
            b.roof = RK::None;
        } else if (k == "transformer_tower" || (k == "service" && t.is("power", "substation"))) {
            b.kind = BK::Substation;
            b.levels = 1;
        } else if (k == "service" || A < 34) {
            b.kind = BK::Shed;
            b.levels = 1;
            b.levelH = 2.6f;
            b.roof = A < 34 ? RK::Gable : RK::Flat;
        } else if (k == "school") {
            b.kind = BK::School;
            b.levels = A > 700 ? 2 : A > 300 ? 2 : 1;
            b.levelH = 3.4f;
            b.roof = A > 600 ? RK::Flat : RK::Hip;
        } else if (k == "sports_hall" || t.is("leisure", "sports_hall")) {
            b.kind = BK::Hall;
            b.levels = 1;
            b.levelH = 8.2f;
        } else if (k == "hospital" || am == "hospital" || am == "clinic" || am == "police" || am == "bus_station" ||
                   t.has("government") || t.is("tourism", "museum")) {
            b.kind = BK::Public;
            b.levels = lv ? lv : am == "bus_station" ? 1 : k == "hospital" ? 3 : 2;
            b.levelH = 3.5f;
            b.roof = am == "bus_station" || am == "clinic" ? RK::Flat : RK::Hip;
        } else if (k == "retail" || t.is("shop", "supermarket") || (A > 1500 && !lv && k != "apartments") ||
                   (shop && A > 700 && am != "cafe")) {
            b.kind = BK::Market;
            b.levels = 1;
            b.levelH = lv > 1 ? 8.5f : A > 1200 ? 6.6f : 4.8f;
            b.roof = RK::Flat;
        } else if (t.is("tourism", "information") || am == "cafe") {
            b.kind = BK::Public;
            b.levels = 1;
            b.levelH = 3.6f;
            b.roof = RK::Flat;
        } else if (k == "apartments") {
            b.kind = BK::Apartment;
            b.levels = lv ? lv : dc < 650 ? 4 : 3;
            if (dc < 420) b.flags |= BF_SHOPS;
            b.roof = rng.chance(.55f) ? RK::Hip : RK::Flat;
        } else if (k == "commercial") {
            b.kind = BK::Apartment;
            b.levels = lv ? lv : 2;
            b.flags |= BF_SHOPS;
            b.roof = RK::Flat;
        } else if (k == "house" || A < 232) {
            b.kind = BK::House;
            b.levels = lv ? lv : A < 70 ? 1 : 2;
            b.roof = rng.chance(.6f) ? RK::Hip : RK::Gable;
            if (rng.chance(dc > 900 ? .3f : .1f)) b.flags |= BF_OLD;
        } else if (dc < 760 || lv > 2) {
            b.kind = BK::Apartment;
            b.levels = lv ? lv : A < 330 ? 3 : dc < 420 ? rng.irange(4, 5) : 4;
            if (dc < 480) b.flags |= BF_SHOPS;
            b.roof = rng.chance(.6f) ? RK::Hip : RK::Flat;
        } else if (A < 480) {
            b.kind = BK::House;
            b.levels = 2;
            b.roof = RK::Hip;
        } else {
            b.kind = BK::Industrial;
            b.levels = 1;
            b.levelH = 6.2f;
            b.roof = RK::Gable;
        }
        b.c = c;
        for (vec2 p : r) b.rad = std::max(b.rad, length(p - c));
        buildings.push_back(std::move(b));
    };
    for (auto& w : osm.ways)
        if (w.tags.has("building") && w.closed()) take(w.id, w.tags, wayRing(w));
    for (auto& r : osm.relations)
        if (r.tags.has("building"))
            for (auto& o : assemble(osm, r, "outer")) take(r.id, r.tags, o);
    for (auto& a : areas)
        if (a.id == 159377843) {
            Tags t;
            t.kv = {{"shop", "supermarket"},
                    {"name", "Shopping Vilaverdense"},
                    {"building", "retail"},
                    {"building:levels", "2"}};
            take(a.id, t, a.p.outer);
        }  // mapped as a shop outline only
    // Two landmarks without a usable outline on the map, placed and sized from aerial photographs.
    auto place = [&](int landmark, BK kind, int levels, const char* name, vec2 c, vec2 u, float hu, float hv) {
        Building b;
        b.kind = kind;
        b.landmark = landmark;
        b.real = false;
        b.levels = levels;
        b.levelH = 3.45f;
        b.name = name;
        b.id = -900000 - landmark;
        b.seed = mix64(uint64_t(landmark) * 7919);
        b.fp = rectRing(c, normalize(u), hu, hv);
        b.c = centroid(b.fp);
        b.rad = std::hypot(hu, hv);
        buildings.push_back(b);
    };
    place(LM_CHAPEL, BK::Church, 2, "Capela de Santo António", {44.5f, -3.6f}, {.724f, .69f}, 11.35f, 3.05f);
    place(LM_MANOR, BK::Public, 3, "", {31.2f, -29.8f}, {.287f, .958f}, 13.4f, 5.3f);
    buildings.back().fp = manorOutline();
    // downloaded outlines add what OpenStreetMap does not have
    const size_t mapped = buildings.size();
    int64_t serial = 0;
    for (auto& f : outlines) {
        // The outlines traced from aerial images sit about 3.5 m south-east of the map here. The shift was found by
        // sliding them until they overlapped the mapped streets least; all four quarters of the town agree on it.
        const vec2 shift = f.osm ? vec2() : vec2(-3, 1.7f);
        Ring r;
        for (auto& q : f.outline) r.push_back(proj.toMap(q.second, q.first) + shift);
        r = squareUp(r);
        vec2 c = centroid(r);
        serial--;
        if (!in(c)) continue;
        bool known = false;
        for (size_t i = 0; i < mapped && !known; i++) {
            const Building& b = buildings[i];
            known = length(b.c - c) < b.rad + 60 && (inside(b.fp, c) || inside(r, b.c));
        }
        if (known) continue;
        Tags t;
        int levels = f.floors > 0 ? f.floors : f.height > 0 ? std::max(1, int(std::lround(f.height / 3.1f))) : 0;
        t.kv = {{"building", f.use.empty() ? "yes" : f.use}, {"name", f.name}};
        if (levels) t.kv.push_back({"building:levels", std::to_string(std::min(levels, 12))});
        take(serial, t, r);
    }
    // terraces: small houses that touch a neighbour
    for (auto& b : buildings)
        if (b.kind == BK::House && areaOf(b.fp) < 150)
            for (auto& o : buildings)
                if (&o != &b && length(o.c - b.c) < 14 && (o.kind == BK::House || o.kind == BK::Row)) {
                    float d = 1e9f;
                    for (vec2 p : b.fp) d = std::min(d, distToRing(o.fp, p));
                    if (d < .35f) {
                        b.kind = BK::Row;
                        b.levels = 2;
                        b.roof = RK::Gable;
                        break;
                    }
                }
    drawnBuildings();
}

// ----------------------------------------------------------------
void World::mark(const Ring& r, uint8_t bit, float grow) {
    Poly p;
    if (grow != 0) {
        auto q = toPolys(inflate({toPath(r)}, grow, true));
        for (auto& k : q) occ.fill(k, [&](uint8_t& c) { c |= bit; });
    } else {
        p.outer = r;
        occ.fill(p, [&](uint8_t& c) { c |= bit; });
    }
}
bool World::freeRect(vec2 c, vec2 u, float hu, float hv, uint8_t mask) const {
    vec2 v = perpL(u);
    int A = std::max(1, int(std::ceil(hu))), B = std::max(1, int(std::ceil(hv)));
    for (int i = -A; i <= A; i++)
        for (int j = -B; j <= B; j++) {
            vec2 p = c + u * (hu * i / A) + v * (hv * j / B);
            if (!in(p, 2) || (occ.get(p, 255) & mask)) return false;
        }
    return true;
}

void World::occupancy() {
    auto put = [&](const Paths& p, uint8_t bit) {
        perChunk(p, [&](int, const Polys& v) {
            for (auto& q : v) occ.fill(q, [&](uint8_t& c) { c |= bit; });
        });
    };
    put(pCarriage, OC_ROAD);
    put(pSett, OC_ROAD);
    put(pPark, OC_ROAD);
    put(pIsland, OC_ROAD);
    put(pWalk, OC_WALK);
    put(pDirt, OC_PATH);
    put(pFoot, OC_PATH);
    put(pCycle, OC_PATH);
    for (auto& s : streams)
        if (!s.culvert)
            for (size_t i = 0; i + 1 < s.p.size(); i++)
                occ.stroke(s.p[i], s.p[i + 1], s.width / 2 + (s.river ? 9 : 5), [&](uint8_t& c) { c |= OC_WATER; });
    for (auto& a : areas) switch (a.kind) {
            case AK::Town:
            case AK::Wood:
            case AK::Scrub:
            case AK::Meadow:
            case AK::Retail: break;
            default: mark(a.p.outer, OC_AREA);
        }
    for (auto& a : areas)
        if (a.kind == AK::Retail && a.area < 9000) mark(a.p.outer, OC_AREA);
    for (auto& b : buildings) mark(b.fp, OC_BUILD, .4f);
    for (auto& b : buildings)
        if (b.landmark == LM_CHAPEL || b.landmark == LM_NEWCHURCH || b.landmark == LM_LIBRARY)
            mark(b.fp, OC_AREA, b.landmark == LM_NEWCHURCH ? 9.f : 8.f);
        else if (b.landmark) mark(b.fp, OC_AREA, 6.f);
    // the square in front of the town hall and the one north of the library
    mark(plaza, OC_AREA);
    square = {{-21.57f, 20.1f}, {-22.96f, 20.53f}, {-25.21f, 13.33f}, {-20.7f, 12},      {-19.2f, 15.5f},
              {-9.8f, 12.6f},   {-8.6f, 15.2f},    {15.6f, 7.9f},     {17.3f, 10.6f},    {18.9f, 12},
              {19.01f, 13.99f}, {23.71f, 28.55f},  {27.47f, 39.94f},  {31.16f, 51.78f},  {26.2f, 58.6f},
              {7.03f, 64.82f},  {-25.82f, 75.05f}, {-29.97f, 61.73f}, {-25.91f, 60.47f}, {-24.17f, 66.05f},
              {-8.75f, 61.25f}};
    mark(square, OC_AREA);
    for (auto& b : buildings) {
        Building c = b;
        finishBuilding(c);
        styleBuilding(c);
        b = c;
    }
}

// Real houses get a garden: the free ground between the street and a few metres behind the house, with a wall and gate.
void World::gardens() {
    const uint8_t TAKEN = OC_ROAD | OC_WALK | OC_BUILD | OC_LOT | OC_WATER | OC_AREA | OC_PATH;
    for (size_t i = 0; i < buildings.size(); i++) {
        const Building& b = buildings[i];
        if (b.landmark || !in(b.c, 4)) continue;
        const float A = areaOf(b.fp);
        const bool urban = !town.outer.empty() && inside(town, b.c);
        if ((b.kind == BK::Apartment || b.kind == BK::Market || b.kind == BK::Industrial) && A > 200) {
            // blocks and halls stand on paved ground
            for (auto& q : toPolys(inflate({toPath(b.fp)}, b.kind == BK::Apartment ? 3.2f : 5.5f))) {
                bool ok = true;
                for (vec2 p : q.outer) ok &= !(occ.get(p) & (OC_WATER | OC_LOT));
                if (ok) (b.kind == BK::Apartment ? pApron : pYard).push_back(toPath(q.outer));
            }
            continue;
        }
        if (urban && length(b.c) < 420 && (b.kind == BK::Row || (b.flags & BF_SHOPS)))
            for (auto& q : toPolys(inflate({toPath(b.fp)}, 2.6f))) pApron.push_back(toPath(q.outer));
        if (b.kind != BK::House || A < 62 || (b.flags & BF_SHOPS)) continue;
        float s;
        int k = nearestRoad(b.c, 40, &s);
        if (k < 0) continue;
        const Road& r = roads[size_t(k)];
        vec2 t, f = roadPoint(r, s, &t), n = perpL(t);
        if (dot(b.c - f, n) < 0) {
            n = -n;
            t = -t;
        }
        float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
        for (vec2 p : b.fp) {
            float u = dot(p - f, t), v = dot(p - f, n);
            u0 = std::min(u0, u);
            u1 = std::max(u1, u);
            v0 = std::min(v0, v);
            v1 = std::max(v1, v);
        }
        const float edge = r.hw + r.walk + .4f;
        if (v0 < edge + 1.3f || u1 - u0 > 34) continue;  // straight on the street
        auto clear = [&](float ua, float ub, float va, float vb) {
            for (float u = ua; u <= ub + .01f; u += std::max(.45f, (ub - ua) / std::ceil((ub - ua) / .9f + .01f)))
                for (float v = va; v <= vb + .01f; v += .9f)
                    if (occ.get(f + t * u + n * v, 255) & TAKEN) return false;
            return true;
        };
        if (!clear(u0, u1, edge + .3f, v0 - 1)) continue;
        Rng g(b.seed ^ 5);
        const float side = urban ? g.range(3, 6) : g.range(4, 9), deep = urban ? g.range(5, 12) : g.range(8, 20);
        float a = u0 - .7f, c = u1 + .7f, d = v1 + .8f;
        while (u0 - a < side && clear(a - .9f, a - .9f, edge + .3f, v1 + .8f)) a -= .8f;
        while (c - u1 < side && clear(c + .9f, c + .9f, edge + .3f, v1 + .8f)) c += .8f;
        while (d - v1 < deep && clear(a, c, d + .9f, d + .9f)) d += .8f;
        Lot l;
        l.building = int(i);
        l.seed = b.seed;
        l.urban = urban;
        l.t = t;
        l.n = n;
        l.o = f + t * ((a + c) / 2) + n * (edge - .2f);
        l.w = c - a;
        l.d = d - edge;
        vec2 gp, go;
        garagePosition(*this, b, gp, go);
        l.gate = clampv(dot(gp - l.o, t), -l.w / 2 + 2, l.w / 2 - 2);
        l.drive = dot(gp - l.o, n);
        l.r = {l.o - t * (l.w / 2), l.o + t * (l.w / 2), l.o + t * (l.w / 2) + n * l.d, l.o - t * (l.w / 2) + n * l.d};
        makeCCW(l.r);
        if (dot(go, n) < -.5f) {  // the door looks at the street: a drive leads to it
            vec2 p = l.o + t * l.gate - n * .4f, e = gp + go * .02f;
            Ring q = {p - t * 1.45f, p + t * 1.45f, e + t * 1.45f, e - t * 1.45f};
            makeCCW(q);
            pDrive.push_back(toPath(q));
        }
        mark(l.r, OC_LOT);
        lots.push_back(l);
    }
}

void World::infill() {
    for (auto& c : chunks) c.buildings.clear();
    const uint8_t BUILD_ON = OC_ROAD | OC_WALK | OC_BUILD | OC_LOT | OC_WATER | OC_AREA | OC_PATH;
    Rng rng(20260613);
    std::vector<vec2> hamlets;
    for (auto& [id, n] : osm.nodes)
        if (n.tags.is("place", "hamlet") || n.tags.is("place", "village") || n.tags.is("place", "locality") ||
            n.tags.is("place", "neighbourhood"))
            hamlets.push_back(n.p);
    auto put = [&](Building b) {
        if (isTraced(centroid(b.fp))) return -1;  // everything that stands there has been noted
        b.real = false;
        int k = addBuilding(std::move(b));
        mark(buildings[size_t(k)].fp, OC_BUILD, .4f);
        return k;
    };

    // 0. public sites whose grounds are mapped but not their building
    for (auto& a : areas)
        if (a.kind == AK::School || a.kind == AK::Civic) {
            if (isTraced(a.c) || std::any_of(buildings.begin(), buildings.end(),
                                             [&](const Building& b) { return inside(a.p.outer, b.c); }))
                continue;
            OBB o = orientedBox(a.p.outer);
            Building b;
            b.kind = a.kind == AK::School ? BK::School : BK::Public;
            b.levels = 2;
            b.levelH = 3.5f;
            b.name = a.name;
            b.seed = mix64(uint64_t(a.id));
            b.roof = RK::Flat;
            for (float s = .8f; s > .25f; s -= .06f) {
                float hu = std::min(o.hu * s, 26.f), hv = std::min(o.hv * s, 9.5f);
                Ring r = rectRing(o.c, o.u, hu, hv);
                bool ok = freeRect(o.c, o.u, hu, hv, OC_ROAD | OC_WALK | OC_BUILD | OC_WATER);
                for (vec2 p : r) ok &= inside(a.p.outer, p);
                if (ok) {
                    b.fp = r;
                    put(b);
                    break;
                }
            }
        }
    // paved yard with parking, or a walled garden, behind a street-front building
    auto yard = [&](int id, vec2 back, vec2 n, vec2 t, float w, Rng& g) {
        const Building& b = buildings[size_t(id)];
        bool flats = b.kind == BK::Apartment;
        float D = flats ? g.range(8, 12) : g.range(7, 13);
        for (; D > 4.5f; D -= 1.5f) {
            vec2 c = back + n * (D / 2 + .6f);
            if (!freeRect(c, t, w / 2 - .6f, D / 2, BUILD_ON)) continue;
            Ring r = rectRing(c, t, w / 2, D / 2);
            mark(r, OC_LOT);
            if (flats) {
                yards.push_back({r, c, t, n, w, D, true});
                pYard.push_back(toPath(r));
            } else yards.push_back({r, c, t, n, w, D, false});
            return;
        }
    };
    // 1. shops, cafes and offices on the map prove that a building stands there
    struct Poi {
        vec2 p;
        std::string name;
        int64_t id;
    };
    std::vector<Poi> poi;
    for (auto& entry : osm.nodes) {
        const int64_t id = entry.first;
        const OsmNode& n = entry.second;
        const Tags& t = n.tags;
        const std::string& am = t.get("amenity");
        static const char* yes[] = {"cafe",     "restaurant",     "bar",          "bank",
                                    "pharmacy", "driving_school", "veterinary",   "fast_food",
                                    "clinic",   "post_office",    "music_school", "kindergarten"};
        bool ok = t.has("shop") || t.has("office") || t.has("craft") || t.is("tourism", "hotel") ||
                  std::any_of(std::begin(yes), std::end(yes), [&](const char* s) { return am == s; });
        if (!ok || !in(n.p, 4)) continue;
        if (std::any_of(buildings.begin(), buildings.end(), [&](const Building& b) {
                return length(b.c - n.p) < b.rad + 4 && (inside(b.fp, n.p) || distToRing(b.fp, n.p) < 3.5f);
            }))
            continue;
        poi.push_back({n.p, t.get("name"), id});
    }
    std::sort(poi.begin(), poi.end(), [](const Poi& a, const Poi& b) { return a.id < b.id; });
    if (!outlines.empty()) {  // the real buildings are there: nothing to estimate, but shops get shop windows
        for (auto& q : poi)
            for (auto& b : buildings)
                if (!b.landmark && length(b.c - q.p) < b.rad + 6 && (inside(b.fp, q.p) || distToRing(b.fp, q.p) < 5) &&
                    (b.kind == BK::House || b.kind == BK::Row || b.kind == BK::Apartment))
                    b.flags |= BF_SHOPS;
        poi.clear();
        gardens();
    }
    for (auto& q : poi) {
        if (occ.get(q.p) & OC_BUILD) continue;
        float s;
        int k = nearestRoad(q.p, 48, &s);
        if (k < 0) continue;
        const Road& r = roads[size_t(k)];
        vec2 d, f = roadPoint(r, s, &d);
        float side = cross(d, q.p - f) > 0 ? 1.f : -1.f, dist = length(q.p - f), dc = length(q.p);
        vec2 n = perpL(d) * side;
        Rng g(mix64(uint64_t(q.id)));
        float edge = r.hw + r.walk + .35f;
        if (dist - edge > 13) edge = dist - 5;
        bool centre = dc < 620;
        float W = centre ? g.range(15, 22) : g.range(10, 14), D = centre ? g.range(12.5f, 15) : g.range(9.5f, 12);
        bool done = false;
        for (float sw : {1.f, .8f, .62f, .48f}) {
            for (float sd : {1.f, .82f}) {
                for (float o : {0.f, 2.5f, -2.5f, 5.f, -5.f, 7.5f, -7.5f}) {
                    float hw = W * sw / 2, hd = D * sd / 2;
                    if (std::fabs(o) > hw - .8f) continue;
                    vec2 c = f + d * o + n * (edge + hd);
                    if (!freeRect(c + n * .55f, d, hw - .2f, hd - .55f, BUILD_ON & ~OC_AREA) ||
                        !freeRect(c, d, hw * .6f, hd * .6f, OC_AREA))
                        continue;
                    Building b;
                    b.fp = rectRing(c, d, hw, hd);
                    b.seed = mix64(uint64_t(q.id) * 31);
                    b.kind = BK::Apartment;
                    b.levels = centre ? (dc < 420 ? g.irange(3, 5) : g.irange(3, 4)) : 2;
                    b.flags = BF_SHOPS;
                    b.roof = g.chance(.62f) ? RK::Hip : RK::Flat;
                    if (const int id = put(b); id >= 0) yard(id, c + n * hd, n, d, hw * 2, g);
                    done = true;
                    break;
                }
                if (done) break;
            }
            if (done) break;
        }
    }
    // 2. street fronts, walking along both sides of every street
    std::vector<size_t> order(roads.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return roads[a].cls != roads[b].cls ? roads[a].cls < roads[b].cls : roads[a].id < roads[b].id;
    });
    if (!outlines.empty()) order.clear();
    for (size_t ri : order) {
        const Road& r = roads[ri];
        if (r.cls > RC::Service || r.bridge || r.roundabout || r.len < 14) continue;
        if (r.cls == RC::Service && (!r.urban || r.len < 40)) continue;
        Rng g(mix64(uint64_t(r.id) * 77));
        for (int side = -1; side <= 1; side += 2)
            for (float s = g.range(3, 8); s < r.len - 4;) {
                vec2 d, q = roadPoint(r, s, &d);
                if (!in(q, 4)) {
                    s += 20;
                    continue;
                }
                const float dc = length(q);
                bool in = !town.outer.empty() && inside(town, q),
                     centre = in && (dc < 400 || (dc < 640 && r.cls <= RC::Tertiary)) && r.cls != RC::Service;
                float edge = r.hw + r.walk + .35f, near = 1e9f;
                for (vec2 h : hamlets) near = std::min(near, length(h - q));
                if (centre &&
                    g.chance(dc < 260 ? .82f : .55f)) {  // continuous street front, shops below and flats above
                    float W = g.chance(.62f) ? g.range(14, 23) : g.range(7.5f, 11),
                          D = W < 12 ? g.range(10, 13) : g.range(12, 15);
                    vec2 dm, m = roadPoint(r, s + W / 2, &dm), n = perpL(dm) * float(side),
                             c = m + n * (edge + .15f + D / 2);
                    if (s + W < r.len - 3 && freeRect(c + n * .55f, dm, W / 2 - .5f, D / 2 - .55f, BUILD_ON)) {
                        Building b;
                        b.fp = rectRing(c, dm, W / 2, D / 2);
                        b.seed = mix64(uint64_t(g.u32()) << 20 ^ uint64_t(r.id));
                        bool small = W < 12;
                        b.kind = small ? BK::Row : BK::Apartment;
                        b.levels = small ? g.irange(2, 3) : dc < 300 ? g.irange(3, 5) : g.irange(3, 4);
                        if (!small && (r.cls <= RC::Tertiary || dc < 330)) b.flags |= BF_SHOPS;
                        if (small && g.chance(.4f)) b.flags |= BF_OLD;
                        b.roof = small ? RK::Gable : g.chance(.6f) ? RK::Hip : RK::Flat;
                        if (const int id = put(b); id >= 0) yard(id, c + n * (D / 2), n, dm, W, g);
                        s += W + (g.chance(.25f) ? g.range(3, 7) : 0.f);
                    } else s += 3;
                    continue;
                }
                float dens = in ? (r.cls == RC::Service ? .4f : .88f)
                                : clampv(.06f + .95f * (fbm(q.x / 330 + 7, q.y / 330 + 3, 3, 5) - .33f) * 1.75f +
                                             .42f * smoothst(520, 120, near) + .2f * smoothst(1500, 700, dc) -
                                             (r.cls == RC::Primary ? .06f : 0.f),
                                         .03f, .82f);
                float w = g.range(9.2f, 14), dp = g.range(8.4f, 11.8f), gap = in ? g.range(4.5f, 9) : g.range(7, 22),
                      set = in ? g.range(3.4f, 6.5f) : g.range(3.5f, 11), F = w + gap;
                vec2 dm, m = roadPoint(r, s + F / 2, &dm), n = perpL(dm) * float(side),
                         c = m + n * (edge + set + dp / 2);
                if (s + F > r.len - 2) {
                    if (r.len - s < 13) break;
                    F = r.len - s - 2;
                    w = std::min(w, F - 3);
                    if (w < 8) break;
                }
                if (!g.chance(dens)) {
                    s += F * (in ? 1.f : g.range(.8f, 1.7f));
                    continue;
                }
                Ring h = rectRing(c, dm, w / 2, dp / 2);
                float lo, hi;
                ter.range(h, lo, hi);
                if (hi - lo > 3.6f || !freeRect(c, dm, w / 2 + 1.4f, dp / 2 + 1.4f, BUILD_ON) ||
                    !freeRect(m + n * (edge + set / 2 + .3f), dm, w / 2, set / 2 - .3f, BUILD_ON)) {
                    s += 4;
                    continue;
                }
                Building b;
                b.fp = h;
                b.seed = mix64(uint64_t(g.u32()) << 21 ^ uint64_t(r.id));
                b.kind = BK::House;
                float k = g.f();
                b.levels = in ? (k < .08f ? 1 : k < .9f ? 2 : 3) : (k < .24f ? 1 : k < .95f ? 2 : 3);
                if (g.chance(in ? .1f : .24f)) {
                    b.flags |= BF_OLD;
                    b.levels = std::min(b.levels, 2);
                }
                b.roof = g.chance(b.flags & BF_OLD ? .25f : .62f) ? RK::Hip : RK::Gable;
                bool barn = !in && g.chance(.035f);
                if (barn) {
                    b.kind = BK::Industrial;
                    b.levels = 1;
                    b.levelH = 5.4f;
                    b.roof = RK::Gable;
                    b.flags = 0;
                }
                int id = put(b);
                if (id < 0) {
                    s += F;
                    continue;
                }
                if ((buildings[size_t(id)].flags & BF_MODERN) && g.chance(.55f)) buildings[size_t(id)].roof = RK::Flat;
                // the plot: as deep as is free behind the house
                Lot l;
                l.building = id;
                l.seed = b.seed;
                l.urban = in;
                l.t = dm;
                l.n = n;
                l.o = m + n * (edge - .25f);
                l.w = F - .5f;
                float want = set + dp + (in ? g.range(6, 15) : g.range(9, 26));
                l.d = set + dp + 1.5f;
                for (float D = l.d; D <= want; D += 2) {
                    bool ok = true;
                    for (float x = -.5f; x <= .5f && ok; x += .25f)
                        ok = this->in(l.o, 4) &&
                             !(occ.get(l.o + dm * (l.w * x) + n * (D + .8f), 255) & (BUILD_ON & ~OC_BUILD));
                    if (!ok) break;
                    l.d = D;
                }
                vec2 gp, go;
                garagePosition(*this, buildings[size_t(id)], gp, go);
                l.gate = clampv(dot(gp - l.o, dm), -l.w / 2 + 2, l.w / 2 - 2);
                l.drive = dot(gp - l.o, n);
                l.r = {l.o - dm * (l.w / 2), l.o + dm * (l.w / 2), l.o + dm * (l.w / 2) + n * l.d,
                       l.o - dm * (l.w / 2) + n * l.d};
                makeCCW(l.r);
                if (!barn) {
                    vec2 a = l.o + dm * l.gate - n * .4f, e = gp + go * .02f;
                    pDrive.push_back(toPath([&] {
                        Ring q2 = {a - dm * 1.45f, a + dm * 1.45f, e + dm * 1.45f, e - dm * 1.45f};
                        makeCCW(q2);
                        return q2;
                    }()));
                    lots.push_back(l);
                }
                mark(l.r, OC_LOT);
                if (g.chance(in ? .22f : .38f) && l.d > set + dp + 7) {
                    float aw = g.range(3.5f, 6), ad = g.range(3, 5);
                    vec2 ac =
                        l.o + dm * ((g.chance(.5f) ? -1.f : 1.f) * (l.w / 2 - aw / 2 - .8f)) + n * (l.d - ad / 2 - .9f);
                    if (freeRect(ac, dm, aw / 2 + .3f, ad / 2 + .3f,
                                 OC_ROAD | OC_WALK | OC_BUILD | OC_WATER | OC_AREA | OC_PATH)) {
                        Building e;
                        e.fp = rectRing(ac, dm, aw / 2, ad / 2);
                        e.kind = BK::Shed;
                        e.levels = 1;
                        e.levelH = 2.5f;
                        e.roof = RK::Gable;
                        e.seed = b.seed ^ 99;
                        put(e);
                    }
                }
                s += F;
            }
    }
    for (size_t i = 0; i < buildings.size(); i++) chunks[size_t(buildings[i].chunk)].buildings.push_back(int(i));
    for (size_t i = 0; i < lots.size(); i++)
        chunks[size_t(chunkOf(lots[i].o + lots[i].n * (lots[i].d / 2)))].lots.push_back(int(i));
    for (size_t i = 0; i < drawn.size(); i++)
        if (drawn[i].kind == "fence" || isClipped(drawn[i]) || isStanding(drawn[i]))
            chunks[size_t(chunkOf(drawn[i].c))].fences.push_back(int(i));
    // mapped houses get a short path or drive from the street to the door
    for (auto& b : buildings)
        if (b.real && (b.kind == BK::House || b.kind == BK::Row || b.kind == BK::Apartment) &&
            !b.notes.count("drive")) {
            vec2 p, o;
            bool gar = garagePosition(*this, b, p, o);
            float L = 0;
            for (float d = 1; d < 17; d += .5f)
                if (occ.get(p + o * d) & (OC_ROAD | OC_WALK)) {
                    L = d;
                    break;
                }
            if (L < 1.2f) continue;
            vec2 t = perpL(o);
            float w = gar ? 1.45f : .75f;
            Ring q = {p - t * w, p + t * w, p + t * w + o * (L + .4f), p - t * w + o * (L + .4f)};
            makeCCW(q);
            pDrive.push_back(toPath(q));
        }
    {  // in the centre the ground between shops or flats and the street is paved up to the pavement
        Paths fronts;
        for (auto& b : buildings)
            if (length(b.c) < 450 && !b.landmark &&
                (b.kind == BK::Apartment || b.kind == BK::Row || (b.flags & BF_SHOPS)))
                fronts.push_back(toPath(b.fp));
        const Paths street = unite(paving(STREETS | WALKS, {-500, -500}, {500, 500}));
        for (auto& q : intersect(inflate(unite(fronts), 9), inflate(street, 7))) pApron.push_back(q);
    }
    for (auto& b : buildings)
        if (!b.real && b.kind == BK::House) pBuild.push_back(toPath(b.fp));
    const Paths green = gardensDrawn();
    const Paths inner = circlePath(900, 90);
    Paths drives;
    for (const Tile& t : tiles()) {
        const Paths here = intersect(circle, {toPath({t.lo, {t.hi.x, t.lo.y}, t.hi, {t.lo.x, t.hi.y}})});
        auto part = [&](const Paths& p) { return intersect(clipRect(p, t.lo, t.hi), here); };
        const Paths yards = part(pYard), aprons = part(pApron), ways = part(pDrive);
        if (yards.empty() && aprons.empty() && ways.empty()) continue;
        const Paths street = paving(STREETS | WALKS, t.lo, t.hi), taken = paving(PARKING, t.lo, t.hi),
                    beds = clipRect(pBed, t.lo, t.hi);
        const Paths yd = subtract(subtract(subtract(yards, street), taken), beds);
        drapeAll(yd, cSurf, M_ASPHALT, Color(250, 248, 246), .01f);
        const Paths ap = subtract(subtract(subtract(subtract(aprons, street), yd), taken), green);
        // in the town the pavement goes on to the walls of the houses
        const Paths near_ = intersect(ap, inner);
        raised.add(toPolys(near_));
        paveCubes(near_, .125f, cSurf);
        drapeAll(subtract(ap, inner), cSurf, M_CALCADA, Color(214, 200, 180), .01f);
        const Paths dr = subtract(subtract(subtract(ways, street), taken), beds);
        drapeAll(dr, cSurf, M_PAVER, Color(206, 198, 186), .015f);
        drives.insert(drives.end(), dr.begin(), dr.end());
    }
    pDrive = drives;
}

// What is drawn as a garden: no pavement goes over it.
Paths World::gardensDrawn() const {
    static const std::set<std::string> SOFT = {"lawn",  "garden", "meadow", "dry",      "soil",    "crop",
                                               "scrub", "gravel", "dirt",   "vineyard", "orchard", "litter"};
    Paths out = pBed;
    for (auto& d : drawn)
        if (SOFT.count(d.kind) || (d.kind == "paved" && !d.f->get("look").empty())) out.push_back(toPath(d.r));
    return unite(out);
}

// The building at a point, or within a distance of it; canopies are walked under and do not count.
const Building* World::buildingAt(vec2 p, float within) const {
    int ci = chunkOf(p) % NCH, cj = chunkOf(p) / NCH;
    for (int dj = -1; dj <= 1; dj++)
        for (int di = -1; di <= 1; di++) {
            int i = ci + di, j = cj + dj;
            if (i < 0 || j < 0 || i >= NCH || j >= NCH) continue;
            for (int k : chunks[size_t(j * NCH + i)].buildings) {
                auto& b = buildings[size_t(k)];
                if (b.kind == BK::Canopy || length(b.c - p) > b.rad + within) continue;
                if (inside(b.fp, p) || distToRing(b.fp, p) < within) return &b;
            }
        }
    return nullptr;
}

bool World::sees(vec3 from, vec3 to) const {
    vec2 a = toMap(from), b = toMap(to);
    const int n = int(length(b - a) / 2.5f);
    for (int i = 1; i < n; i++) {
        float t = float(i) / float(n);
        vec2 p = mix(a, b, t);
        if (!(occ.get(p) & OC_BUILD)) continue;
        const Building* q = buildingAt(p, 0);
        if (q && lerp(from.y, to.y, t) < q->eave() && !inside(q->fp, b)) return false;
    }
    return true;
}

static void meshDrawn(const World& w, const Drawn& d, Mesh& m, bool detail) {
    (isStanding(d) ? meshStanding : isClipped(d) ? meshClipped : meshFence)(w, d, m, detail);
}
void World::buildFar() {
    for (auto& b : buildings) (b.seen || b.landmark ? stats.seen : stats.aerial)++;
    parallel(int(chunks.size()), [&](int n) {
        const size_t c = size_t(n);
        for (int k : chunks[c].buildings) {
            const Building& b = buildings[size_t(k)];
            if (b.landmark) meshLandmark(*this, b, cAlways[c]);
            else meshBuilding(*this, b, cFar[c], false);
        }
        for (int k : chunks[c].lots) meshLot(*this, lots[size_t(k)], cFar[c], false);
        for (int k : chunks[c].fences) meshDrawn(*this, drawn[size_t(k)], cFar[c], false);
    });
    for (auto& y : yards)
        if (!y.paved) {
            Mesh& m = cAlways[size_t(chunkOf(y.c))];
            vec2 a = y.c - y.t * (y.w / 2) - y.n * (y.d / 2), b = y.c - y.t * (y.w / 2) + y.n * (y.d / 2),
                 c = y.c + y.t * (y.w / 2) + y.n * (y.d / 2), d = y.c + y.t * (y.w / 2) - y.n * (y.d / 2);
            Color k(226, 222, 212);
            stripWall(*this, m, a, b, 1.5f, .18f, M_PLASTER, k);
            stripWall(*this, m, b, c, 1.5f, .18f, M_PLASTER, k);
            stripWall(*this, m, c, d, 1.5f, .18f, M_PLASTER, k);
        }
}
bool World::detailPart(int c, size_t part, Mesh& out) const {
    const Chunk& k = chunks[size_t(c)];
    const size_t a = k.buildings.size(), b = a + k.lots.size(), n = b + k.fences.size();
    if (part >= n) return false;
    auto make = [&](Mesh& m, bool fine) {
        if (part < a) meshBuilding(*this, buildings[size_t(k.buildings[part])], m, fine);
        else if (part < b) meshLot(*this, lots[size_t(k.lots[part - a])], m, fine);
        else meshDrawn(*this, drawn[size_t(k.fences[part - b])], m, fine);
    };
    if (!LIGHT) return make(out, true), true;
    Mesh m;  // what takes too much memory for a phone is drawn there as it looks from afar
    make(m, true);
    if (m.v.size() > 16000) m = {}, make(m, false);
    out.append(m);
    return true;
}

void World::rough(vec2 lo, vec2 hi, Mesh& out) const {
    auto meets = [&](vec2 a, vec2 b) { return a.x < hi.x && b.x > lo.x && a.y < hi.y && b.y > lo.y; };
    auto near = [&](const Ring& r, float more) {
        vec2 a, b;
        bounds(r, a, b);
        return meets(a - vec2(more, more), b + vec2(more, more));
    };
    for (size_t c = 0; c < chunks.size(); c++) {
        const Chunk& k = chunks[c];
        if (!k.used || !meets(k.from, k.to)) continue;
        for (int n : k.buildings)
            if (const Building& b = buildings[size_t(n)]; !b.landmark && near(b.fp, 3))
                meshBuilding(*this, b, out, false);
        for (int n : k.lots)
            if (near(lots[size_t(n)].r, 2)) meshLot(*this, lots[size_t(n)], out, false);
        for (int n : k.fences)
            if (near(drawn[size_t(n)].r, 15)) meshDrawn(*this, drawn[size_t(n)], out, false);
        out.append(kept[c]);
    }
}

std::vector<World::Step> World::steps() {
    constexpr int GOES = 4;
    auto paving = [this](int k) {
        return Step{tr("Paving streets", "A pavimentar as ruas"), k ? .27f : .8f, [this, k] { surfaces(k, GOES); }};
    };
    return {
        {tr("Reading the map", "A ler o mapa"), .1f,
         [this] {
             chunks.resize(NCH * NCH);
             cSurf.resize(NCH * NCH);
             cOver.resize(NCH * NCH);
             cAlways.resize(NCH * NCH);
             cFar.resize(NCH * NCH);
             cWater.resize(NCH * NCH);
             for (int j = 0; j < NCH; j++)
                 for (int i = 0; i < NCH; i++) {
                     auto& c = chunks[size_t(j * NCH + i)];
                     c.lo = {CH0 + i * CH, CH0 + j * CH};
                     c.hi = c.lo + vec2(CH, CH);
                 }
             parseAreas();
             parseBuildings();
             parseRoads();
         }},
        {tr("Shaping the ground", "A moldar o terreno"), .46f,
         [this] {
             readRelief();
             trustSurvey();
             parseStreams();
             shapeTerrain();
         }},
        paving(0),
        paving(1),
        paving(2),
        paving(3),
        {tr("Painting markings", "A pintar as marcas rodoviárias"), .22f,
         [this] {
             markings();
             bridges();
             waterMesh();
         }},
        {tr("Placing buildings", "A colocar os edifícios"), .49f,
         [this] {
             occupancy();
             infill();
         }},
        {tr("Colouring fields", "A colorir os campos"), .78f, [this] { landCover(); }},
        {tr("Planting trees", "A plantar as árvores"), .1f, [this] { vegetation(); }},
        {tr("Setting up lamps and benches", "A instalar o mobiliário urbano"), .18f,
         [this] {
             props();
             power();
             sports();
             cemeteries();
         }},
        {tr("Raising walls", "A levantar as paredes"), .32f,
         [this] {
             buildFar();
             for (auto* list : {&cSurf, &cOver, &cAlways, &cFar})
                 parallel(int(list->size()), [&](int k) {  // gives back the room that the lists did not need
                     (*list)[size_t(k)].v.shrink_to_fit();
                     (*list)[size_t(k)].i.shrink_to_fit();
                 });
         }},
        {tr("Naming places", "A dar nome aos lugares"), .25f,
         [this] {
             labelsPass();
             shopSigns();
             for (Mini& m : minis) minimap(m);
             for (Ground& g : grounds) finishGround(g);
         }},
        {tr("Putting it all together", "A juntar as peças"), .18f, [this] { pack(); }},
        {tr("Making the walls solid", "A tornar sólidas as paredes"), 1.1f,
         [this] {  // round the place where everything begins; the rest when somebody comes near
             solid.open(*this);
             solid.prepare({0, 0}, 260);
         }},
    };
}

}  // namespace vv
