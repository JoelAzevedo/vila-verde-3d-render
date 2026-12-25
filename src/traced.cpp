// data/traced.geojson: buildings, trees and ground in the middle of the town, traced by eye from the 2025 aerial photo
// of Direção-Geral do Território and checked against street-level pictures. Inside the "traced" outline nothing else
// is used except the landmarks and the streets. The file can be edited in QGIS or geojson.io.
#include "facade.h"

namespace vv {

static Color colourOf(const std::string& s) {  // "#rrggbb"
    return Color::hex(s.size() == 7 ? uint32_t(std::strtoul(s.c_str() + 1, nullptr, 16)) : 0x9A9A98u);
}

bool World::isTraced(vec2 p) const {
    for (auto& q : tracedZone) {
        Ring r;
        for (auto& a : q) r.push_back({float(a.x / 1000.), float(a.y / 1000.)});
        if (inside(r, p)) return true;
    }
    return false;
}

void World::drawnAreas() {
    for (auto& f : traced) {
        Drawn d{f.kind, &f, {}, {}};
        for (auto& a : f.rings[0]) d.r.push_back(proj.toMap(a.second, a.first));
        if (f.shape == GeoFeature::Area) {
            makeCCW(d.r);
            d.c = centroid(d.r);
        } else d.c = d.r[d.r.size() / 2];
        if (d.kind != "traced" && d.kind != "node" && d.kind != "street" && !meets(d.r)) continue;
        if (d.kind == "traced") tracedZone.push_back(toPath(d.r));
        if (d.kind == "node") {  // a map point hidden under trees, put where street pictures show it
            auto n = osm.nodes.find(std::atoll(f.get("id").c_str()));
            if (n != osm.nodes.end()) {
                n->second.p = d.r[0];
                n->second.lon = f.rings[0][0].first;
                n->second.lat = f.rings[0][0].second;
            }
        }
        if (d.kind == "street" && d.f->is("moved", "1"))  // drawn along the middle of the lane as the photo shows it
            for (auto& w : osm.ways) {
                if (w.id != std::atoll(d.f->get("way").c_str())) continue;
                Ring to = d.r;
                std::vector<float> run = {0};  // how far along that line each of its corners lies
                auto measure = [&] {
                    run.resize(1);
                    for (size_t k = 1; k < to.size(); k++) run.push_back(run[k - 1] + length(to[k] - to[k - 1]));
                };
                auto along = [&](vec2 p) {
                    float best = 1e9f, s = 0;
                    for (size_t k = 0; k + 1 < to.size(); k++) {
                        float t = 0;
                        const float q = distToSegment(p, to[k], to[k + 1], &t);
                        if (q < best) best = q, s = lerp(run[k], run[k + 1], t);
                    }
                    return s;
                };
                measure();
                if (along(osm.nodes[w.refs[0]].p) > along(osm.nodes[w.refs.back()].p)) {
                    std::reverse(to.begin(), to.end());
                    measure();
                }
                // The points of the map between both ends move onto the line; its corners become points of the way.
                std::vector<std::pair<float, int64_t>> on;
                const float s0 = along(osm.nodes[w.refs[0]].p), s1 = along(osm.nodes[w.refs.back()].p);
                for (size_t i = 1; i + 1 < w.refs.size(); i++) {
                    vec2& p = osm.nodes[w.refs[i]].p;
                    const float s = along(p);
                    size_t k = 0;
                    while (k + 2 < run.size() && run[k + 1] < s) k++;
                    p = mix(to[k], to[k + 1], (s - run[k]) / std::max(1e-3f, run[k + 1] - run[k]));
                    on.push_back({s, w.refs[i]});
                }
                static int64_t fresh = -5000000;
                for (size_t k = 0; k < to.size(); k++) {
                    if (run[k] < s0 + 1.5f || run[k] > s1 - 1.5f) continue;
                    if (std::any_of(on.begin(), on.end(), [&](auto& q) { return std::fabs(q.first - run[k]) < 1; }))
                        continue;
                    OsmNode n;
                    n.p = to[k];
                    osm.nodes[--fresh] = n;
                    on.push_back({run[k], fresh});
                }
                std::stable_sort(on.begin(), on.end(), [](auto& a, auto& b) { return a.first < b.first; });
                const int64_t head = w.refs[0], tail = w.refs.back();
                w.refs = {head};
                for (auto& q : on) w.refs.push_back(q.second);
                w.refs.push_back(tail);
            }
        drawn.push_back(std::move(d));
    }
    // mapped things that are drawn better here
    areas.erase(
        std::remove_if(
            areas.begin(), areas.end(),
            [&](const Area& a) {
                return ((a.kind == AK::Pool || a.kind == AK::Playground || a.kind == AK::Grass) && isTraced(a.c)) ||
                       std::any_of(drawn.begin(), drawn.end(),
                                   [&](const Drawn& d) {  // redrawn by hand
                                       return d.kind == "noarea" && inside(a.p.outer, d.c);
                                   }) ||
                       (a.kind == AK::Pitch &&
                        (a.tags.is("indoor", "yes") || std::any_of(drawn.begin(), drawn.end(), [&](const Drawn& d) {
                             return d.kind == "court" && (inside(a.p.outer, d.c) || inside(d.r, a.c));
                         })));
            }),
        areas.end());
    int64_t serial = -910000;
    for (auto& d : drawn) {
        Area a;
        if (d.kind == "pool") a.kind = AK::Pool;
        else if (d.kind == "rubber") a.kind = AK::Playground;
        else if (d.kind == "parking") {
            a.kind = AK::Parking;
            a.tags.kv = {{"bays", d.f->get("bays")}};
            a.surf = d.f->is("surface", "setts")    ? Surf::Sett
                     : d.f->is("surface", "gravel") ? Surf::Dirt
                                                    : Surf::Asphalt;
        } else if (d.kind == "green" || d.kind == "court") {
            a.kind = AK::Pitch;
            const std::string& sport = d.f->get("sport");
            a.tags.kv = {{"sport", d.kind == "green" ? "padel"
                                   : sport.empty()   ? "multi"
                                                     : sport},
                         {"colour", d.f->get("colour")},
                         {"open", d.f->get("open")}};
        } else continue;
        a.p.outer = d.r;
        a.id = serial--;
        a.area = areaOf(d.r);
        a.c = d.c;
        areas.push_back(a);
    }
}

void World::drawnBuildings() {
    std::vector<Building> add;
    std::vector<Paths> taken;
    int64_t serial = -920000;
    for (auto& d : drawn) {
        if (d.kind != "building") continue;
        const GeoFeature& f = *d.f;
        const std::string &use = f.get("use"), &roof = f.get("roof");
        Building b;
        b.traced = true;
        b.id = serial--;
        b.seed = mix64(uint64_t(int64_t(d.c.x * 4)) << 24 ^ uint64_t(int64_t(d.c.y * 4)));
        b.levels = std::max(1, int(f.num("floors", 2)));
        b.levelH = 2.95f;
        b.name = f.get("name");
        b.roof = roof == "gable" || roof == "sheet" ? RK::Gable : roof == "flat" ? RK::Flat : RK::Hip;
        if (roof == "sheet") b.flags |= BF_SHEET;
        if (f.is("shops", "1")) b.flags |= BF_SHOPS;
        if (f.is("stone", "1")) b.flags |= BF_STONE | BF_OLD;
        if (f.is("glass", "1")) b.flags |= BF_GLASS;
        if (use == "house") b.kind = BK::House;
        else if (use == "row" || use == "terrace") b.kind = BK::Row;
        else if (use == "flats") b.kind = BK::Apartment;
        else if (use == "shop") {
            b.kind = BK::Market;
            b.levels = 1;
            b.levelH = 6.4f;
        } else if (use == "industry") {
            b.kind = BK::Industrial;
            b.levels = 1;
            b.levelH = 6.6f;
        } else if (use == "public") {
            b.kind = BK::Public;
            b.levelH = 3.5f;
        } else if (use == "school") {
            b.kind = BK::School;
            b.levelH = 3.5f;
        } else if (use == "hall" || use == "market") {
            b.kind = BK::Hall;
            b.levels = 1;
            b.levelH = 6.4f;
        } else if (use == "canopy") {
            b.kind = BK::Canopy;
            b.levelH = 5.1f;
            if (!f.get("accent").empty()) b.shutter = colourOf(f.get("accent"));
        } else if (use == "stand") {
            b.kind = BK::Stand;
            b.levelH = 7.4f;
        } else if (use == "ruin") b.kind = BK::Ruin;
        else if (use == "construction") {
            b.kind = BK::Frame;
            b.levelH = 3.1f;
        } else if (use == "greenhouse" || use == "net") {
            b.kind = BK::Greenhouse;
            if (use == "net") b.roofCol = Color(92, 116, 110);
        } else {
            b.kind = BK::Shed;
            b.levelH = 2.7f;
        }
        b.levelH = f.num("floor_height", b.levelH);
        if (!f.get("roof_colour").empty()) {
            b.roofCol = colourOf(f.get("roof_colour"));
            b.roofSet = true;
        }
        if (!f.get("wall_colour").empty()) {
            b.wall = colourOf(f.get("wall_colour"));
            b.wallSet = true;
        }
        if (const std::string& front = f.get("front"); !front.empty()) {  // seen from the street
            static const std::map<std::string, Skin> SKIN = {
                {"plaster", Skin::Plaster}, {"granite", Skin::Granite}, {"azulejo", Skin::Azulejo},
                {"gtile", Skin::Tiles},     {"brick", Skin::Brick},     {"bands", Skin::Bands},
                {"mosaic", Skin::Mosaic},   {"panels", Skin::Panels},   {"concrete", Skin::Concrete},
                {"metal", Skin::Metal},     {"wood", Skin::Wood}};
            static const std::map<std::string, Balcony> BALCONY = {{"iron", Balcony::Iron},
                                                                   {"slab", Balcony::Slab},
                                                                   {"box", Balcony::Box},
                                                                   {"round", Balcony::Round},
                                                                   {"glass", Balcony::Glass}};
            auto skin = [&](const std::string& n) {
                auto i = SKIN.find(n);
                return i == SKIN.end() ? Skin::Plaster : i->second;
            };
            b.frontSet = true;
            b.skin = skin(front);
            if (auto i = BALCONY.find(f.get("balcony")); i != BALCONY.end()) b.balcony = i->second;
            b.accent = f.get("accent").empty() ? mix(b.wall, Color(240, 239, 235), .5f) : colourOf(f.get("accent"));
            b.groundSkin = f.get("ground").empty() ? b.skin : skin(f.get("ground"));
            b.ground = f.get("ground_colour").empty() ? b.wall : colourOf(f.get("ground_colour"));
            if (f.is("trim", "granite")) b.flags |= BF_QUOINS | BF_OLD;
            if (b.skin == Skin::Granite) b.flags |= BF_STONE | BF_OLD;
        }
        if (!f.get("side0").empty()) {  // a front noted opening by opening, see front.h
            for (auto& [key, value] : f.properties) b.notes[key] = value;
            b.frontSet = b.wallSet = true;
            const std::string& walls = f.get("walls");
            if (const size_t at = walls.rfind('#'); at != std::string::npos) b.wall = colourOf(walls.substr(at, 7));
            b.trim = Color(198, 191, 180);
            b.accent = b.ground = b.wall;
            if (use != "house" && use != "row") b.flags |= BF_MODERN;
            b.levels = std::max(1, int(f.num("floors", 2)));
        }
        if (!f.get("landmark").empty()) {  // it has a model of its own
            static const std::map<std::string, int> KNOWN = {
                {"wayside", LM_WAYSIDE},           {"pavilion", LM_PAVILION},
                {"knowledge", LM_KNOWLEDGE},       {"academy", LM_ACADEMY},
                {"fire hall", LM_FIRE_HALL},       {"fire entrance", LM_FIRE_ENTRANCE},
                {"fire new hall", LM_FIRE_NEW},    {"fire tower", LM_FIRE_TOWER},
                {"avenue white", LM_AVENUE_WHITE}, {"avenue arcade", LM_AVENUE_ARCADE}};
            const auto known = KNOWN.find(f.get("landmark"));
            b.landmark = known == KNOWN.end() ? LM_ACADEMY : known->second;
            if (b.landmark == LM_PAVILION) b.fp = pavilionOutline();
            if (b.landmark == LM_KNOWLEDGE) b.fp = knowledgeOutline();
            const bool fire = b.landmark >= LM_FIRE_HALL && b.landmark <= LM_FIRE_TOWER;
            if (fire) b.fp = fireOutline(b.landmark - LM_FIRE_HALL);
            if (b.landmark == LM_AVENUE_WHITE || b.landmark == LM_AVENUE_ARCADE)
                b.fp = avenueOutline(b.landmark - LM_AVENUE_WHITE);
            b.kind = f.is("landmark", "wayside") ? BK::Church : BK::Public;
        }
        b.seen = b.landmark || b.frontSet ? !f.is("unseen", "1")
                                          : b.kind == BK::Canopy || b.kind == BK::Ruin || b.kind == BK::Frame;
        if (b.kind == BK::Canopy && !f.get("posts").empty()) b.notes["posts"] = f.get("posts");
        const int units = use == "terrace" ? std::max(1, int(f.num("units", 1))) : 1;
        if (units > 1 && d.r.size() == 4) {  // a row of equal houses, each with a roof of its own shade
            Ring q = d.r;
            if (length(q[1] - q[0]) < length(q[2] - q[1])) std::rotate(q.begin(), q.begin() + 1, q.end());
            for (int k = 0; k < units; k++) {
                float a = float(k) / units, e = float(k + 1) / units;
                Building u = b;
                u.fp = {mix(q[0], q[1], a), mix(q[0], q[1], e), mix(q[3], q[2], e), mix(q[3], q[2], a)};
                u.id = serial--;
                u.seed = mix64(b.seed + uint64_t(k));
                u.roof = RK::Gable;
                float s = .84f + .3f * hash2(k, int(d.c.x), 3);
                u.roofCol =
                    hash2(k, int(d.c.y), 4) < .3f ? Color(int(196 * s), int(108 * s), int(74 * s)) : b.roofCol.scale(s);
                add.push_back(u);
            }
            taken.push_back({toPath(d.r)});
            continue;
        }
        const bool own =
            b.landmark >= LM_FIRE_HALL && b.landmark <= LM_AVENUE_ARCADE;  // it keeps the outline of its model
        if (!own) b.fp = b.notes.empty() ? squareUp(d.r) : d.r;
        const float A = areaOf(b.fp);
        bool twice = false;  // seen in two neighbouring views
        for (auto& t : taken) twice |= std::fabs(Clipper2Lib::Area(intersect(t, {toPath(b.fp)}))) > A * .45e6;
        for (auto& o : buildings)  // the church, the library and the like have models of their own
            if (o.landmark && length(o.c - centroid(b.fp)) < o.rad + 20)
                twice |= std::fabs(Clipper2Lib::Area(intersect({toPath(o.fp)}, {toPath(b.fp)}))) > A * .3e6;
        const bool above =
            b.notes.count("lift") && b.notes.count("over");  // a storey of its own on the roof of a house
        if ((twice && !above) || A < 5) continue;
        if (!above) taken.push_back({toPath(b.fp)});
        add.push_back(b);
    }
    for (auto& d : drawn)
        if (d.kind == "roofbox" || d.kind == "solar")
            for (auto& b : add)
                if (inside(b.fp, d.c)) {
                    if (d.kind == "solar") b.solar.push_back(d.r);
                    else b.boxes.emplace_back(squareUp(d.r), colourOf(d.f->get("roof_colour")));
                    break;
                }
    // outlines from the other sources make way
    buildings.erase(
        std::remove_if(buildings.begin(), buildings.end(),
                       [&](const Building& b) {
                           if (b.landmark) return false;
                           if (isTraced(b.c)) return true;
                           for (auto& a : add)
                               if (length(a.fp[0] - b.c) < 120 && (inside(a.fp, b.c) || inside(b.fp, centroid(a.fp))))
                                   return true;
                           return false;
                       }),
        buildings.end());
    for (auto& b : add) {
        b.c = centroid(b.fp);
        b.rad = 0;
        for (vec2 p : b.fp) b.rad = std::max(b.rad, length(p - b.c));
        if (in(b.c)) buildings.push_back(b);
    }
}

}  // namespace vv
