// Land cover, vegetation, street furniture, power lines, sports grounds, labels and final packing.
#include <set>

#include "facade.h"
#include "models.h"

namespace vv {

static const Color OUTSIDE(138, 140, 126);  // of the relief round the model

static vec2 rot(vec2 p, float a) {
    float c = std::cos(a), s = std::sin(a);
    return {p.x * c - p.y * s, p.x * s + p.y * c};
}

// Width of the paving around a landmark.
static float apron(const Building& b) {
    return b.landmark == LM_LIBRARY  ? 5.5f
           : b.landmark == LM_CHAPEL ? 1.6f
           : b.landmark == LM_MANOR || b.landmark == LM_WAYSIDE || b.landmark == LM_ACADEMY || b.landmark == LM_COURT ||
                   b.landmark == LM_PAVILION || b.landmark == LM_KNOWLEDGE || b.landmark >= LM_FIRE_HALL
               ? .05f
               : 4.f;
}

void World::landCover() {
    divideLand();
    farLand();
    for (Ground& g : grounds) cover(g);
    // flag paving, water and buildings (with a small margin) so the grass around the walker keeps off them
    auto addHard = [&](const Paths& p) {
        perChunk(p, [&](int, const Polys& v) {
            for (auto& q : v) occ.fill(q, [&](uint8_t& c) { c |= OC_PATH; });
        });
    };
    addHard(pDrive);
    addHard(pYard);
    addHard(pApron);
    mark(plaza, OC_PATH);
    mark(square, OC_PATH);
    mark(churchForecourt(), OC_PATH);
    mark(churchRamp(), OC_PATH);
    for (auto& r : churchLawns()) mark(r, OC_PATH | OC_BUILD);
    for (auto& d : drawn)
        if (d.kind == "litter") mark(d.r, OC_PATH);  // nothing grows on ground that is trodden every day
    for (auto& b : buildings)
        if (b.landmark) mark(b.fp, OC_PATH, apron(b));
    for (size_t k = 0; k < grounds.size(); k++) {
        Ground& g = grounds[k];
        const Raster<uint8_t>& fine = occ.s[k];  // two cells of it to one of the ground
        const int N = g.use.n, reach = std::max(1, int(std::lround(1.25f / fine.cell)));
        parallel(N, [&](int j) {
            std::vector<uint8_t> all(size_t(fine.n), 0);  // of the rows that count
            for (int b = std::max(0, 2 * j - reach); b <= std::min(fine.n - 1, 2 * j + 1 + reach); b++)
                for (int a = 0; a < fine.n; a++) all[size_t(a)] |= fine.at(a, b);
            for (int i = 0; i < N; i++) {
                uint8_t o = 0;
                for (int a = std::max(0, 2 * i - reach); a <= std::min(fine.n - 1, 2 * i + 1 + reach); a++)
                    o |= all[size_t(a)];
                if (o & (OC_ROAD | OC_WALK | OC_PATH | OC_BUILD)) g.cls[(size_t(j) * size_t(N) + size_t(i)) * 2] |= 128;
            }
        });
    }
    // rows of vines
    auto vines = [&](vec2 c, vec2 u, float hu, float hv, float step, uint64_t seed,
                     const std::function<bool(vec2)>& in) {
        const vec2 v = perpL(u);
        Rng g(seed);
        const float hgt = g.range(.92f, 1.1f), tint = g.f(), yaw = std::atan2(u.y, u.x);
        for (float b = -hv + step / 2; b < hv; b += step)
            for (float a = -hu + 2.5f; a < hu; a += 5) {
                vec2 p = c + u * a + v * b, e0 = p - u * 2.3f, e1 = p + u * 2.3f;
                auto ok = [&](vec2 z) {
                    const Ground& o = groundOf(z);
                    return this->in(z, 2) && (o.cls[o.use.near(z) * 2] & 127) == G_VINE && in(z) &&
                           !(occ.get(z) & ~OC_TREE);
                };
                if (ok(e0) && ok(e1) && ok(p)) add(I_VINE, p, hgt, yaw, tint, ter.at(e1) - ter.at(e0));
            }
    };
    for (size_t k = 0; k < fields.size(); k++) {
        const Field& f = fields[k];
        if (f.type == G_VINE && length(f.c) < MODEL_RADIUS + f.hu)
            vines(f.c, f.u, f.hu + 6, f.hv + 6, 2.9f, k, [&](vec2 z) { return groundOf(z).field.get(z) == k + 1; });
    }
    for (auto& d : drawn)
        if (d.kind == "vineyard") {
            const float a = d.f->num("row", 0) * PI / 180;
            const vec2 u(std::cos(a), std::sin(a));
            float R = 0;
            for (vec2 p : d.r) R = std::max(R, length(p - d.c));
            vines(d.c, u, R, R, d.f->num("step", 3), 99, [&](vec2 z) { return inside(d.r, z); });
        }
}

void World::cover(Ground& gr) {
    const int N = gr.use.n;
    const float CELL = gr.use.cell;
    const vec2 MID = gr.use.mid;
    const auto& use = gr.use;
    const auto& field = gr.field;
    auto &groundRGBA = gr.rgba, &groundClass = gr.cls, &ownGround = gr.own;
    Raster<uint8_t> cls(N, CELL, uint8_t(G_MEADOW), MID);
    constexpr uint32_t OWN = 1u << 20;            // numbers from here on: ground that was drawn by hand
    std::vector<uint32_t> pid(size_t(N) * N, 0);  // tells neighbouring fields apart
    std::vector<float> built(size_t(N) * N, 0), ang(size_t(N) * N, 0);
    groundRGBA.assign(size_t(N) * N * 4, 128);
    groundClass.assign(size_t(N) * N * 2, 0);
    // crops keep a few metres from the houses, woods a little more
    Raster<uint8_t> nearHouse(N, CELL, 0, MID);
    for (auto& b : buildings) {
        nearHouse.stroke(b.c, b.c + vec2(.1f, 0), b.rad + 13, [](uint8_t& c, float, float, int, int) { c |= 1; });
        nearHouse.stroke(b.c, b.c + vec2(.1f, 0), b.rad + 5, [](uint8_t& c, float, float, int, int) { c |= 2; });
    }
    Raster<uint8_t> zone(N, CELL, 0, MID);
    for (auto& q : toPolys(tracedZone)) zone.fill(q, [](uint8_t& c, int, int) { c = 1; });
    // Which kind of building stands nearest: round houses lie gardens, round shops, flats and halls paved yards.
    Raster<uint8_t> hard(N, CELL, 0, MID);
    for (auto& b : buildings) {
        const float size = areaOf(b.fp);
        const bool home = b.kind == BK::House || (b.kind == BK::Shed && size < 160) || b.kind == BK::Greenhouse ||
                          (!b.seen && !b.landmark && size < 260);  // behind the houses few yards are paved
        for (size_t i = 0; i < b.fp.size(); i++)
            hard.stroke(b.fp[i], b.fp[(i + 1) % b.fp.size()], home ? 1.5f : 5.f,
                        [&](uint8_t& c, float, float, int, int) { c |= home ? 1 : 2; });
    }
    auto byStreet = [&](vec2 p) {
        uint8_t o = 0;
        for (int k = 0; k < 8; k++) o |= occ.get(p + vec2(std::cos(k * PI / 4), std::sin(k * PI / 4)) * 3.4f);
        return (o & (OC_ROAD | OC_WALK)) != 0;
    };
    auto yard = [&](vec2 p, size_t q, uint8_t green) -> uint8_t {
        if (hard.d[q] & 2) return G_PAVED;
        if (green == G_LAWN && !(nearHouse.d[q] & 2)) {  // the back of a plot is seldom mown
            const float wild = vnoise(p.x / 17, p.y / 17, 94);
            green = wild < .42f ? G_LAWN : wild < .74f ? G_MEADOW : G_DRY;
        }
        if (hard.d[q] & 1) return vnoise(p.x / 7, p.y / 7, 91) < .5f ? G_PAVED : green;
        if (nearHouse.d[q] & 2) return vnoise(p.x / 9, p.y / 9, 92) < .2f ? G_PAVED : green;
        return byStreet(p) && !(nearHouse.d[q] & 1) ? uint8_t(G_PAVED) : green;
    };
    parallel(N, [&](int j) {
        for (int i = 0; i < N; i++) {
            const vec2 p = cls.centre(i, j);
            if (!in(p, -6)) continue;
            const size_t q = size_t(j) * N + size_t(i);
            const uint8_t near = nearHouse.d[q];
            const LandUse u = LandUse(use.d[q]);
            uint8_t c;
            if (field.d[q]) {
                const Field& f = fields[size_t(field.d[q] - 1)];
                c = f.type;
                pid[q] = field.d[q];
                ang[q] = std::atan2(f.u.y, f.u.x);
                if (near && (c == G_CROP || c == G_VINE || c == G_MAIZE || c == G_STUBBLE))
                    c = f.r < .5f ? G_LAWN : G_MEADOW;
                if ((near & 2) && (c == G_FOREST || c == G_SCRUB)) c = G_DRY;
                if (zone.d[q] && c != G_FOREST) c = yard(p, q, f.r < .75f ? G_LAWN : G_MEADOW);
            } else {
                float r = vnoise(p.x / 23, p.y / 23, 33);
                c = u == U_CROPS ? (r < .45f ? G_BANK : r < .7f ? G_DRY : G_MEADOW) : r < .5f ? G_DRY : G_LAWN;
                if (zone.d[q] || u == U_TOWN) c = yard(p, q, G_LAWN);
            }
            if (occ.get(p) & OC_WATER) c = G_BANK;
            cls.d[q] = c;
        }
    });
    auto paint = [&](const Ring& r, uint8_t c) {
        Poly p;
        p.outer = r;
        cls.fill(p, [&](uint8_t& v, int i, int j) {
            v = c;
            pid[size_t(j) * N + size_t(i)] = 0;
        });
    };
    for (auto& a : areas) switch (a.kind) {
            case AK::Garden:
            case AK::Park:
            case AK::Grass:
            case AK::Stadium:
            case AK::PoolComplex: paint(a.p.outer, G_LAWN); break;
            case AK::Beach: paint(a.p.outer, G_LAWN); break;
            case AK::School:
            case AK::Civic: paint(a.p.outer, G_PAVED); break;
            case AK::Cemetery: paint(a.p.outer, G_GRAVEL); break;
            case AK::Square:
            case AK::Platform: paint(a.p.outer, G_PAVED); break;
            case AK::Retail:
                if (a.area < 9000) paint(a.p.outer, G_PAVED);
                break;
            default: break;
        }
    for (auto& l : lots) {
        float r = hash2(int(l.seed & 0xffff), 3);
        paint(l.r, l.urban ? (r < .66f   ? G_LAWN
                              : r < .86f ? G_PAVED
                                         : G_DRY)
                           : (r < .42f   ? G_LAWN
                              : r < .6f  ? G_MEADOW
                              : r < .78f ? G_PAVED
                              : r < .88f ? G_SOIL
                                         : G_DRY));
    }
    for (auto& y : yards) paint(y.r, y.paved ? G_PAVED : hash2(int(y.c.x), int(y.c.y)) < .6f ? G_LAWN : G_SOIL);
    uint32_t serial = OWN;
    auto tag = [](uint32_t p) { return int(p < OWN ? p : p - OWN + 40000); };
    std::map<uint32_t, Color> tints;  // ground whose colour was read from the photo
    for (auto& d : drawn) {
        static const std::pair<const char*, GroundClass> kinds[] = {
            {"lawn", G_LAWN},   {"meadow", G_MEADOW},  {"dry", G_DRY},       {"soil", G_SOIL},
            {"dirt", G_GRAVEL}, {"gravel", G_GRAVEL},  {"crop", G_CROP},     {"stubble", G_STUBBLE},
            {"scrub", G_SCRUB}, {"garden", G_LAWN},    {"vineyard", G_VINE}, {"hedgebeds", G_SOIL},
            {"trees", G_LAWN},  {"litter", G_FOREST},  {"paved", G_PAVED},   {"square", G_PAVED},
            {"maize", G_MAIZE}, {"orchard", G_ORCHARD}};
        for (auto& k : kinds)
            if (d.kind == k.first) {
                GroundClass g = d.f->is("name", "maize") ? G_MAIZE : k.second;
                if (d.kind == "trees" && d.f->is("clipped", "1")) g = G_GRAVEL;
                const OBB o = orientedBox(d.r);
                const float row = d.f->num("row", std::atan2(o.u.y, o.u.x) * 180 / PI) * PI / 180;
                const uint32_t id = serial++;
                if (const std::string& own = d.f->get("tint"); !own.empty())
                    tints[id] = Color::hex(uint32_t(std::strtoul(own.c_str() + 1, nullptr, 16)));
                // Paving that is laid as slabs of its own keeps clear of its border here, or the soft mask of this
                // picture would show its setts beside the slabs.
                const bool laid = d.kind == "paved" && !d.f->get("look").empty() && !d.f->is("surface", "band");
                const bool plots = d.kind == "garden", worn = d.f->is("look", "worn");
                const uint32_t earth = worn ? serial++ : id;
                if (worn) tints[earth] = Color(126, 110, 86);
                auto dab = [&](uint8_t& v, int i, int j) {
                    size_t q = size_t(j) * N + size_t(i);
                    v = g;
                    pid[q] = id;
                    ang[q] = row;
                    if (worn) {  // under the planes the grass is thin: bare soil shows between it
                        const vec2 z = cls.centre(i, j);
                        const float r =
                            .62f * vnoise(z.x * .55f, z.y * .55f, 77) + .38f * vnoise(z.x * 1.5f, z.y * 1.5f, 78);
                        if (r < .5f) v = G_GRAVEL, pid[q] = earth;  // trodden, without the furrows of a field
                    }
                    if (!plots) return;
                    vec2 z = cls.centre(i, j) - o.c;  // kitchen garden: beds, grass and bushes in small plots
                    int a = int(std::floor(dot(z, o.u) / 9)), b = int(std::floor(dot(z, o.v) / 6));
                    float r = hash2(a + tag(id) * 31, b, 6);
                    v = r < .3f ? G_CROP : r < .52f ? G_SOIL : r < .8f ? G_LAWN : G_MEADOW;
                    pid[q] = uint32_t(1 + hash2(a, b + tag(id), 7) * 30000);
                };
                if (laid) {
                    for (const Poly& p : toPolys(inflate({toPath(d.r)}, -.55f))) cls.fill(p, dab);
                } else {
                    Poly p;
                    p.outer = d.r;
                    cls.fill(p, dab);
                }
            }
    }
    for (auto& d : drawn) {  // the corners of a verge, which the squares of this picture miss
        if (d.kind != "verge") continue;
        const bool worn = d.f->is("look", "worn");
        const uint32_t id = serial++;
        if (worn) tints[id] = Color(126, 110, 86);
        for (const Poly& p : toPolys(inflate({toPath(d.r)}, .9f)))
            cls.fill(p, [&](uint8_t& v, int i, int j) {
                const size_t q = size_t(j) * N + size_t(i);
                if (pid[q] < OWN) v = worn ? G_GRAVEL : G_LAWN, pid[q] = id;
            });
    }
    for (auto& q : toPolys(inflate({toPath(courtTerrace())}, .8f))) paint(q.outer, G_PAVED);  // no green at its edge
    ownGround.assign(size_t(N) * N, 0);
    for (size_t q = 0; q < ownGround.size(); q++) ownGround[q] = pid[q] >= OWN;
    // contact shading around buildings
    const Raster<uint8_t>& fine = occ.s[size_t(&gr - grounds.data())];
    parallel(N, [&](int j) {
        for (int i = 0; i < N; i++) {
            int n = 0;
            for (int k = 0; k < 4; k++) n += (fine.at(2 * i + (k & 1), 2 * j + (k >> 1)) & OC_BUILD) != 0;
            built[size_t(j) * N + size_t(i)] = float(n) * .25f;
        }
    });
    const int near = CELL < 2 ? 2 : 1;  // cells to each side
    for (int pass = 0; pass < near; pass++) {
        std::vector<float> t(built.size());
        for (int d = 0; d < 2; d++) {
            parallel(N, [&](int j) {
                for (int i = 0; i < N; i++) {
                    float s = 0;
                    for (int k = -near; k <= near; k++) {
                        const int a = clampv(d ? j + k : i + k, 0, N - 1);
                        s += d ? built[size_t(a) * N + size_t(i)] : built[size_t(j) * N + size_t(a)];
                    }
                    t[size_t(j) * N + size_t(i)] = s / float(2 * near + 1);
                }
            });
            built.swap(t);
        }
    }
    // light and dark over some ten metres, worked out at every fourth or second cell
    const int apart = CELL < 2 ? 4 : 2, M = N / apart + 2;
    std::vector<float> rough(size_t(M) * size_t(M));
    parallel(M, [&](int j) {
        for (int i = 0; i < M; i++) {
            const vec2 p = cls.centre(i * apart, j * apart);
            rough[size_t(j) * size_t(M) + size_t(i)] = fbm(p.x / 60, p.y / 60, 3, 41);
        }
    });
    static const Color base[G_CLASSES] = {
        Color(101, 109, 66), Color(88, 105, 58),   Color(134, 126, 86),  Color(74, 76, 48),   Color(122, 98, 74),
        Color(98, 112, 56),  Color(164, 152, 130), Color(166, 162, 152), Color(120, 118, 76), Color(76, 95, 50),
        Color(98, 96, 58),   Color(70, 94, 42),    Color(166, 152, 118), Color(108, 112, 66)};
    parallel(N, [&](int j) {
        for (int i = 0; i < N; i++) {
            size_t q = size_t(j) * N + size_t(i);
            vec2 p = cls.centre(i, j);
            uint8_t c = cls.d[q];
            if (!in(p)) {  // outside the circle: bare relief in one quiet colour, nothing invented
                uint8_t* o = &groundRGBA[q * 4];
                o[0] = OUTSIDE.r, o[1] = OUTSIDE.g, o[2] = OUTSIDE.b, o[3] = 0;  // no shade: the sign for the shader
                groundClass[q * 2] = G_DRY;
                continue;
            }
            const float u = float(i % apart) / float(apart), v = float(j % apart) / float(apart);
            const float* r = &rough[size_t(j / apart) * size_t(M) + size_t(i / apart)];
            float big = lerp(lerp(r[0], r[1], u), lerp(r[M], r[M + 1], u), v), fine = hash2(i, j, 42),
                  id = pid[q] ? hash2(tag(pid[q]), 7) : .5f;
            Color k = base[c];
            float s = .86f + .28f * big + .05f * (fine - .5f) + (pid[q] ? .16f * (id - .5f) : 0);
            if (pid[q] && c == G_MEADOW) k = mix(k, Color(132, 128, 72), hash2(tag(pid[q]), 8) * .7f);
            if (c == G_FOREST) k = mix(k, Color(116, 98, 62), vnoise(p.x / 9, p.y / 9, 43) * .5f);
            if (pid[q] >= OWN)
                if (auto t = tints.find(pid[q]); t != tints.end()) {
                    k = t->second;
                    // the straw drawn over dry ground is yellower than the ground itself, which is what the photo shows
                    if (c == G_DRY) k = Color(int(float(k.r) * .77f), int(float(k.g) * .7f), int(float(k.b) * .84f));
                }
            k = k.scale(s);
            float ao = 1 - .62f * std::min(1.f, built[q] * 1.6f);
            if (c == G_FOREST) ao *= .8f;
            uint8_t* o = &groundRGBA[q * 4];
            o[0] = k.r;
            o[1] = k.g;
            o[2] = k.b;
            o[3] = uint8_t(ao * 255);
            groundClass[q * 2] = c;
            groundClass[q * 2 + 1] = pid[q] ? uint8_t(std::fmod(ang[q] + 2 * PI, PI) / PI * 255) : uint8_t(0);
        }
    });
}

void World::add(IT t, vec2 p, float s, float yaw, float tint, float a, float b, float lift) {
    static const std::set<int> STREET = {I_LAMP,  I_LAMP2, I_BENCH,   I_BINS,  I_BUSSTOP,
                                         I_ZEBRA, I_YIELD, I_TERRACE, I_LITTER};
    addAt(t, toWorld(p, (STREET.count(t) ? paveAt(p) : floorAt(p)) + lift), s, yaw, tint, a, b);
}
void World::addAt(IT t, vec3 p, float s, float yaw, float tint, float a, float b) {
    cInst[size_t(t)].push_back({p, s, yaw, tint, a, b});
}

void World::vegetation() {
    Rng g(4711);
    const vec2 from(-MODEL_RADIUS, -MODEL_RADIUS), to = -from;
    auto plant = [&](IT t, vec2 p, float s) {
        if (!in(p, 1)) return;
        add(t, p, s, g.f() * 2 * PI, g.f(), g.f());
        for (auto& o : occ.s)
            if (const int i = o.ix(p.x), j = o.iy(p.y); o.in(i, j)) o.at(i, j) |= OC_TREE;
        if (t < I_SHRUB) stats.trees++;
    };
    const uint8_t HARD = OC_ROAD | OC_WALK | OC_BUILD | OC_WATER | OC_PATH;
    auto cls = [&](vec2 p) {
        const Ground& o = groundOf(p);
        return o.cls[o.use.near(p) * 2] & 127;
    };
    auto useAt = [&](vec2 p) {
        const Ground& o = groundOf(p);
        return LandUse(o.use.d[o.use.near(p)]);
    };
    auto fieldAt = [&](vec2 p) {
        const Ground& o = groundOf(p);
        return int(o.field.d[o.use.near(p)]);
    };
    auto ownAt = [&](vec2 p) {
        const Ground& o = groundOf(p);
        return o.own[o.use.near(p)] != 0;
    };
    Sheets<uint8_t> zone;
    for (auto& q : toPolys(tracedZone)) zone.fill(q, [](uint8_t& c) { c = 1; });
    // not in the part whose trees are drawn one by one, nor on ground that the photo shows bare
    auto free = [&](vec2 p) { return !zone.get(p) && !ownAt(p); };
    auto clear = [&](vec2 p, float r, uint8_t m) {
        return !((occ.get(p, 255) | occ.get(p + vec2(r, 0), 255) | occ.get(p - vec2(r, 0), 255) |
                  occ.get(p + vec2(0, r), 255) | occ.get(p - vec2(0, r), 255)) &
                 m);
    };
    // woods, by the species that the land-use map gives
    const float S = 6.1f;
    for (float y = from.y; y < to.y; y += S)
        for (float x = from.x; x < to.x; x += S) {
            vec2 p(x + g.f() * S * .9f, y + g.f() * S * .9f);
            const int c = cls(p);
            if (c != G_FOREST || !clear(p, 3, HARD | OC_LOT | OC_AREA) || g.chance(.07f)) continue;
            const LandUse u = useAt(p);
            const int stand = fieldAt(p);
            const float age = .55f + .5f * hash2(stand, 1), r = g.f(),  // a plantation is all of one age
                patchy = .8f + .4f * vnoise(p.x / 34, p.y / 34, 52);
            if (u == U_EUCALYPT) {
                if (r < .88f) plant(I_EUCALYPT, p, (.45f + .6f * age) * g.range(.9f, 1.08f));
                else plant(r < .95f ? I_PINE : I_OAK, p, g.range(.65f, 1.f));
            } else if (u == U_PINES) {
                if (r < .8f) plant(I_PINE, p, (.62f + .5f * age) * patchy * g.range(.86f, 1.1f));
                else plant(r < .93f ? I_OAK : I_EUCALYPT, p, g.range(.7f, 1.05f));
            } else if (u == U_OAKS) plant(r < .95f ? I_OAK : I_PINE, p, patchy * g.range(.8f, 1.3f));
            else if (u == U_ACACIA) plant(I_OLIVE, p, g.range(.9f, 1.3f));
            else plant(r < .55f ? I_OAK : r < .93f ? I_PLANE : I_PINE, p, patchy * g.range(.72f, 1.18f));
        }
    // under the trees: ferns, brambles and gorse in patches
    for (float y = from.y; y < to.y; y += 4.4f)
        for (float x = from.x; x < to.x; x += 4.4f) {
            vec2 p(x + g.f() * 4.2f, y + g.f() * 4.2f);
            if (cls(p) != G_FOREST || !clear(p, 1.2f, HARD | OC_LOT | OC_AREA | OC_TREE)) continue;
            if (g.f() < .75f * smoothst(.42f, .7f, vnoise(p.x / 13, p.y / 13, 57)))
                add(I_SHRUB, p, g.range(.55f, 1.25f), g.f() * 2 * PI, g.f(), g.f());
        }
    // scrub: gorse and broom, a few young pines
    for (float y = from.y; y < to.y; y += 3.6f)
        for (float x = from.x; x < to.x; x += 3.6f) {
            vec2 p(x + g.f() * 3.4f, y + g.f() * 3.4f);
            if (cls(p) != G_SCRUB || !clear(p, 1.5f, HARD | OC_LOT | OC_AREA)) continue;
            float k = vnoise(p.x / 17, p.y / 17, 53), r = g.f();
            if (r > (k > .5f ? .62f : .2f)) continue;
            if (r < .018f) plant(I_PINE, p, g.range(.3f, .62f));
            else if (r < .03f) plant(I_OAK, p, g.range(.35f, .6f));
            else plant(I_SHRUB, p, g.range(.8f, 2.f));
        }
    // pasture and crops under trees
    for (float y = from.y; y < to.y; y += 13)
        for (float x = from.x; x < to.x; x += 13) {
            vec2 p(x + g.f() * 12, y + g.f() * 12);
            if (useAt(p) == U_FARMED_TREES && clear(p, 3, HARD | OC_LOT | OC_AREA) && g.chance(.75f))
                plant(I_OAK, p, g.range(.6f, 1.05f));
        }
    // orchards and olive groves in rows
    for (size_t k = 0; k < fields.size(); k++) {
        const Field& f = fields[k];
        if (f.type != G_ORCHARD || length(f.c) > MODEL_RADIUS + f.hu) continue;
        const LandUse u = patches[size_t(f.patch)].use;
        Rng q(mix64(k * 31 + 7));
        const bool olives = u == U_OLIVES, rows = u == U_ORCHARD_ROWS;
        const float across = rows ? 3.6f : q.range(4.8f, 6), along = rows ? 1.9f : q.range(4, 5.4f),
                    size = olives ? q.range(.55f, .8f)
                           : rows ? .3f
                                  : q.range(.32f, .46f);
        const vec2 v = perpL(f.u);
        for (float b = -f.hv - 5; b < f.hv + 5; b += across)
            for (float a = -f.hu - 5; a < f.hu + 5; a += along) {
                vec2 p = f.c + f.u * (a + q.range(-.3f, .3f)) + v * (b + q.range(-.3f, .3f));
                if (fieldAt(p) != int(k) + 1 || cls(p) != G_ORCHARD || !clear(p, 2, HARD | OC_LOT | OC_AREA) ||
                    q.chance(.05f))
                    continue;
                plant(olives ? I_OLIVE : I_OAK, p, size * q.range(.85f, 1.15f));
            }
    }
    // alders and oaks along the water
    for (auto& s : streams)
        if (!s.culvert)
            for (size_t i = 2; i + 2 < s.p.size(); i++)
                for (int side = -1; side <= 1; side += 2) {
                    if (!g.chance(.78f)) continue;
                    vec2 d = normalize(s.p[i + 1] - s.p[i - 1]),
                         p = s.p[i] +
                             perpL(d) * (side * (s.width / 2 + (s.river ? g.range(2.8f, 6.5f) : g.range(1.2f, 4.f)))) +
                             d * g.range(-2, 2);
                    if (free(p) && clear(p, 2, OC_ROAD | OC_WALK | OC_BUILD | OC_PATH | OC_LOT))
                        plant(g.chance(.7f) ? I_OAK : I_PLANE, p, g.range(.6f, 1.12f));
                }
    // back gardens: fruit trees and bushes
    const float T = 7.5f;
    for (float y = from.y; y < to.y; y += T)
        for (float x = from.x; x < to.x; x += T) {
            vec2 p(x + g.f() * T * .9f, y + g.f() * T * .9f);
            const LandUse u = useAt(p);
            if (u < U_TOWN || u > U_PUBLIC || !free(p) || !clear(p, 2.4f, HARD | OC_LOT | OC_AREA)) continue;
            const int c = cls(p);
            if (c == G_PAVED || c == G_GRAVEL || c == G_VINE || c == G_ORCHARD) continue;
            float k = fbm(p.x / 46, p.y / 46, 3, 61), r = g.f();
            if (!g.chance(k > .56f ? .8f : k > .47f ? .3f : .07f)) continue;
            if (r < .28f) plant(I_OLIVE, p, g.range(.5f, .85f));
            else if (r < .54f) plant(I_SHRUB, p, g.range(.9f, 1.5f));
            else if (r < .84f) plant(I_OAK, p, g.range(.36f, .72f));
            else if (r < .93f) plant(I_PLANE, p, g.range(.4f, .65f));
            else if (r < .97f) plant(I_PALM, p, g.range(.5f, .9f));
            else plant(I_CYPRESS, p, g.range(.5f, .7f));
        }
    // trees on the banks between the fields
    for (float y = from.y; y < to.y; y += 6.5f)
        for (float x = from.x; x < to.x; x += 6.5f) {
            vec2 p(x + g.f() * 6, y + g.f() * 6);
            const LandUse u = useAt(p);
            if ((u != U_CROPS && u != U_PASTURE) || !free(p) || !clear(p, 2.5f, HARD | OC_LOT | OC_AREA)) continue;
            const bool bank = !fieldAt(p);
            const float line = vnoise(p.x / 90, p.y / 90, 54),
                        r = g.f();  // some banks carry a row of trees, others none
            if (bank ? r < (line > .55f ? .6f : .07f) : r < .004f)
                plant(r < .02f         ? I_PINE
                      : g.chance(.62f) ? I_OAK
                      : g.chance(.5f)  ? I_PLANE
                                       : I_OLIVE,
                      p, g.range(.4f, .88f));
            else if (bank && g.chance(.25f)) plant(I_SHRUB, p, g.range(.8f, 1.7f));
        }
    // gardens around the houses
    for (auto& l : lots) {
        Rng q(l.seed ^ 5);
        const bool own = free(l.o);
        int n = !own ? 0 : l.urban ? q.irange(1, 4) : q.irange(2, 7);
        for (int i = 0; i < n * 3 && n > 0; i++) {
            vec2 p = l.o + l.t * (q.range(-.46f, .46f) * l.w) + l.n * q.range(1.2f, l.d - .8f);
            if (occ.get(p) & (HARD | OC_TREE) || !clear(p, 1.6f, OC_BUILD)) continue;
            if (std::fabs(dot(p - l.o, l.t) - l.gate) < 2.3f && dot(p - l.o, l.n) < l.drive + 1) continue;
            n--;
            float r = q.f();
            if (r < .42f) plant(I_OLIVE, p, q.range(.5f, .95f));
            else if (r < .52f) plant(I_CYPRESS, p, q.range(.35f, .8f));
            else if (r < .58f) plant(I_PALM, p, q.range(.5f, 1.f));
            else if (r < .72f) plant(I_OAK, p, q.range(.35f, .6f));
            else plant(I_SHRUB, p, q.range(.6f, 1.3f));
        }
        if (q.chance(l.urban ? .38f : .2f))
            for (float x = -l.w / 2 + .9f; x < l.w / 2 - .5f; x += 1.55f) {
                if (std::fabs(x - l.gate) < 2.4f) continue;
                vec2 p = l.o + l.t * x + l.n * .75f;
                if (!(occ.get(p) & HARD)) add(I_HEDGE, p, q.range(.95f, 1.1f), std::atan2(l.t.y, l.t.x), q.f());
            }
    }
    for (auto& y : yards)
        if (!y.paved) {
            Rng q(mix64(uint64_t(int(y.c.x * 10)) << 20 ^ uint64_t(int(y.c.y * 10))));
            for (int i = q.irange(1, 3); i > 0; i--) {
                vec2 p = y.c + y.t * (q.range(-.36f, .36f) * y.w) + y.n * (q.range(-.3f, .4f) * y.d);
                if (clear(p, 1.2f, OC_BUILD)) plant(q.chance(.6f) ? I_OLIVE : I_SHRUB, p, q.range(.5f, .85f));
            }
        }
    // parks, school and pool grounds
    for (auto& a : areas) {
        float d = a.kind == AK::Garden || a.kind == AK::Park    ? 95
                  : a.kind == AK::Grass                         ? 130
                  : a.kind == AK::School || a.kind == AK::Civic ? 420
                  : a.kind == AK::PoolComplex                   ? 260
                  : a.kind == AK::Beach                         ? 170
                  : a.kind == AK::Square                        ? 480
                                                                : 0;
        if (d <= 0 || a.area < 60) continue;
        vec2 lo, hi;
        bounds(a.p.outer, lo, hi);
        float st = std::sqrt(d);
        for (float y = lo.y; y < hi.y; y += st)
            for (float x = lo.x; x < hi.x; x += st) {
                vec2 p(x + g.f() * st * .8f, y + g.f() * st * .8f);
                if (!free(p) || !inside(a.p, p) || !clear(p, 2.6f, HARD) || distToRing(a.p.outer, p) < 1.6f ||
                    g.chance(.18f))
                    continue;
                bool inner = false;
                for (auto& o : areas)
                    inner |= &o != &a &&
                             (o.kind == AK::Pitch || o.kind == AK::Playground || o.kind == AK::Parking ||
                              o.kind == AK::Pool) &&
                             inside(o.p.outer, p);
                if (inner) continue;
                float r = g.f();
                plant(r < .5f    ? I_PLANE
                      : r < .74f ? I_OAK
                      : r < .84f ? I_PALM
                      : r < .93f ? I_CYPRESS
                                 : I_OLIVE,
                      p, a.kind == AK::Garden && a.area > 5000 ? g.range(.65f, 1.1f) : g.range(.45f, .8f));
            }
    }
    // trees seen on the aerial photo, one by one and as closed canopies
    for (auto& d : drawn) {
        const bool planes = d.f->is("species", "plane");
        if (d.kind == "tree" && !d.f->is("species", "maple") && !d.f->is("species", "plum") && !isClipped(d)) {
            const float w = d.f->num("crown", 6);
            bool bank = false;  // on the lawns below the church, which lie higher than the ground
            for (auto& r : churchLawns()) bank |= inside(r, d.c);
            if ((occ.get(d.c) & OC_BUILD) && !bank) continue;
            const float r = hash2(int(d.c.x * 10), int(d.c.y * 10), 8);
            IT t = I_OAK;
            if (d.f->is("species", "ginkgo")) t = I_GINKGO;
            else if (d.f->is("species", "avenue")) t = I_AVENUE;
            else if (d.f->is("species", "orange")) t = I_ORANGE;
            else if (d.f->is("species", "olive")) t = I_OLIVE;
            else if (d.f->is("species", "lime")) t = I_LIME;
            else if (d.f->is("species", "linden")) t = I_LINDEN;
            else if (d.f->is("species", "young plane")) t = I_SAPLING;
            else if (d.f->is("species", "palm")) t = I_PALM;
            else if (d.f->is("species", "cypress")) t = I_CYPRESS;
            else if (d.f->is("species", "cedar")) t = I_CEDAR;
            else if (d.f->is("species", "shrub")) t = I_SHRUB;
            else if (d.f->is("species", "oak")) t = I_OAK;
            else if (d.f->is("species", "pine")) t = I_PINE;
            else if (d.f->is("species", "sweetgum")) t = w < 5.5f ? I_LIME : I_PLANE;
            else if (planes) t = w < 4.6f ? I_ORANGE : w < 7 ? I_LIME : I_PLANE;  // small round ones line the avenue
            else if (w < 2.6f) t = I_SHRUB;
            else if (w < 4.4f) t = r < .5f ? I_ORANGE : r < .8f ? I_OLIVE : I_LIME;
            else t = r < .14f && w < 7 ? I_OLIVE : r < .32f ? I_PLANE : r < .6f ? I_LIME : I_OAK;
            if (bank)
                addAt(t, toWorld(d.c, churchLawn(*this, d.c) - .05f), w / crownWidth(t), g.f() * 2 * PI, g.f(), g.f()),
                    stats.trees++;
            else plant(t, d.c, w / crownWidth(t));
        } else if (d.kind == "trees") {
            const float w = d.f->num("crown", 8), st = w * .8f;
            const OBB o = orientedBox(d.r);
            const int A = int(o.hu / st) + 1, B = int(o.hv / st) + 1;
            for (int i = -A; i <= A; i++)
                for (int j = -B; j <= B; j++) {
                    vec2 p = o.c + o.u * ((float(i) + (j & 1 ? .5f : 0)) * st) + o.v * (float(j) * st * .9f) +
                             vec2(g.range(-.5f, .5f), g.range(-.5f, .5f));
                    if (!inside(d.r, p) || distToRing(d.r, p) < w * .3f || !clear(p, .6f, OC_ROAD | OC_BUILD)) continue;
                    plant(planes ? I_PLANE : I_OAK, p, w * 1.22f / crownWidth(I_PLANE) * g.range(.96f, 1.08f));
                }
        } else if (d.kind == "orchard") {
            const OBB o = orientedBox(d.r);
            const float st = d.f->num("step", 5.6f);
            for (float a = -o.hu + st / 2; a < o.hu; a += st)
                for (float e = -o.hv + st / 2; e < o.hv; e += st) {
                    const vec2 p = o.c + o.u * (a + g.range(-.8f, .8f)) + o.v * (e + g.range(-.8f, .8f));
                    if (inside(d.r, p) && clear(p, 1.5f, HARD) && g.chance(.86f))
                        plant(g.chance(.7f) ? I_ORANGE : I_OLIVE, p, g.range(.7f, 1.15f));
                }
        } else if (d.kind == "kerb") {  // granite edge of a verge
            for (size_t i = 0; i + 1 < d.r.size(); i++)
                stripWall(*this, cAlways[size_t(chunkOf(d.r[i]))], d.r[i], d.r[i + 1], .15f, .24f, M_GRANITE,
                          Color(214, 211, 203), .3f, true);
        }
    }
    for (auto& [id, n] : osm.nodes)
        if (n.tags.is("natural", "tree") && free(n.p)) plant(I_PLANE, n.p, .7f);
    // street trees on the wider pavements
    for (auto& r : roads) {
        if (!r.urban || r.walk < 1.9f || r.bridge || r.roundabout || r.surf != Surf::Asphalt) continue;
        Rng q(mix64(uint64_t(r.id)) ^ 9);
        if (!q.chance(r.cls <= RC::Tertiary ? .62f : .3f)) continue;
        bool both = q.chance(.6f);
        IT t = q.chance(.5f) ? I_PLANE : q.chance(.7f) ? I_LIME : I_ORANGE;
        float st = q.range(10, 14);
        for (int side = both ? -1 : 1; side <= 1; side += 2)
            for (float s = 9; s < r.len - 9; s += st) {
                vec2 d;
                float half;
                vec2 p = roadPoint(r, s, &d, nullptr, &half);
                p += perpL(d) * (side * (half + .7f));
                if (!free(p) || !(occ.get(p) & OC_WALK) || (occ.get(p) & (OC_ROAD | OC_BUILD | OC_TREE)) ||
                    q.chance(.15f))
                    continue;
                bool ok = true;
                for (float k = 1.5f; k < 4.6f && ok; k += 1.5f)
                    ok = !(occ.get(p + perpL(d) * (side * k)) & OC_BUILD) || k > 3;
                if (ok) plant(t, p, t == I_ORANGE ? q.range(.8f, 1.1f) : q.range(.48f, .64f));
            }
    }
}

void World::props() {
    Rng g(99);
    auto lamp = [&](vec2 p, vec2 d, IT t) {
        if (in(p, 1)) add(t, p, 1, std::atan2(d.y, d.x));
    };
    for (auto& r : roads) {
        if (!r.urban || !r.posts || !drivable(r.cls) || r.bridge || r.cls == RC::Service) continue;
        bool tall = r.cls <= RC::Tertiary;
        float st = tall ? 30 : 34;
        int side = (mix64(uint64_t(r.id)) & 1) ? 1 : -1;
        for (float s = 12; s < r.len - 6; s += st) {
            vec2 d;
            float half;
            vec2 p = roadPoint(r, s, &d, nullptr, &half), n = perpL(d) * float(side), q = p + n * (half + .4f);
            if (tall) side = -side;
            if (occ.get(q) & (OC_ROAD | OC_BUILD | OC_TREE)) q += d * 2.f;
            if ((occ.get(q) & (OC_ROAD | OC_BUILD)) || inside(plaza, q) || redrawn(q)) continue;
            lamp(q, -n, tall && length(q - vec2(5, -40)) > 130 ? I_LAMP : I_LAMP2);
        }
    }
    bool own = false;  // drawn one by one
    for (auto& d : drawn) {
        const bool l = d.kind == "lamp", b = d.kind == "bench", c = d.kind == "bin";
        if (d.kind == "sign") {  // of a pedestrian crossing; "turn" is where its face looks
            const float t = d.f->num("turn", 0) * PI / 180;
            add(I_ZEBRA, d.c, 1, std::atan2(std::cos(t), std::sin(t)));
        }
        if (!l && !b && !c) continue;
        own = true;
        const float t = d.f->num("turn", 0) * PI / 180;
        const vec2 f(std::sin(t), std::cos(t));  // to its front
        if (l) lamp(d.c, f, I_LAMP2);
        else if (b) add(I_BENCH, d.c, 1, std::atan2(-f.x, f.y));
        else add(I_LITTER, d.c, 1, std::atan2(-f.x, f.y));
    }
    for (auto& a : areas)
        if (a.kind == AK::Garden && a.area > 3000 && !own) {
            vec2 lo, hi;
            bounds(a.p.outer, lo, hi);
            for (float y = lo.y; y < hi.y; y += 24)
                for (float x = lo.x; x < hi.x; x += 24) {
                    vec2 p(x + 6, y + 6);
                    if (inside(a.p, p) && !(occ.get(p) & (OC_PATH | OC_BUILD | OC_ROAD))) {
                        lamp(p, {1, 0}, I_LAMP2);
                        add(I_BENCH, p + vec2(1.4f, .6f), 1, g.f() * 6.28f);
                    }
                }
        }
    // the square: lamp posts with two discs of light along the avenue
    static const vec2 posts[] = {{13.3f, -21.8f}, {6.7f, -43.6f}, {.9f, -62.4f}, {-4.4f, -79.4f}, {-9.9f, -97.5f}};
    for (vec2 p : posts) lamp(p, normalize(vec2(.29f, .957f)), I_LAMP2);
    for (int k : {0, 2, 3}) add(I_LITTER, posts[k] + vec2(-.5f, 1.3f), 1, .4f * float(k), 0, 0, 0, .02f);
    // cars: mapped car parks half full, some along residential kerbs
    auto glazed = [&](vec2 p) {  // the glass room of a restaurant takes the bays before it
        for (auto& d : drawn)
            if (d.kind == "monument" && d.f->is("model", "glass terrace")) {
                const float t = d.f->num("turn", 0) * PI / 180;
                const vec2 f(std::sin(t), std::cos(t)), o = p - d.c;
                if (std::fabs(dot(o, f)) < d.f->num("depth", 3.4f) / 2 + 1.1f &&
                    std::fabs(cross(o, f)) < d.f->num("length", 8) / 2 + 2.3f)
                    return true;
            }
        return false;
    };
    // A car is parked only where it fits: clear of the others, of houses, walls and trees. It stands on its four
    // wheels, on a pavement or beside it.
    std::vector<Berth> taken;
    std::vector<const Drawn*> hard;
    for (auto& d : drawn)
        if (d.kind == "tree" || d.kind == "fence" || d.kind == "hedge") hard.push_back(&d);
    auto wheelAt = [&](vec2 p) { return paveAt(p) + .01f; };
    auto fits = [&](const Berth& s) {
        for (auto& o : taken)
            if (std::fabs(o.c.x - s.c.x) < 14 && std::fabs(o.c.y - s.c.y) < 14 && s.meets(o, .34f)) return false;
        for (auto& b : buildings)
            if (length(b.c - s.c) < b.rad + 9 && b.kind != BK::Canopy && b.kind != BK::Frame && s.stands(b.fp))
                return false;
        for (auto* d : hard) {
            const vec2 at = s.in(d->c);
            if (std::fabs(at.x) > 90 || std::fabs(at.y) > 90) continue;
            if (d->kind != "tree") {
                for (size_t i = 0; i + 1 < d->r.size(); i++)
                    if (s.crosses(d->r[i], d->r[i + 1], .05f)) return false;
            } else if (std::max(std::fabs(at.x) - s.l, std::fabs(at.y) - s.w) < .15f) return false;
        }
        return true;
    };
    auto park = [&](CarType type, vec2 p, float yaw, float tint) {
        const Berth s = berthOf(type, p, yaw);
        if (!fits(s)) return false;
        const CarFacts& f = carFacts(type);
        const vec2 v = perpL(s.u);
        const float half = s.w - .12f, fl = wheelAt(p + s.u * f.front + v * half),
                    fr = wheelAt(p + s.u * f.front - v * half), rl = wheelAt(p + s.u * f.rear + v * half),
                    rr = wheelAt(p + s.u * f.rear - v * half), ahead = (fl + fr - rl - rr) / 2 / (f.front - f.rear),
                    aside = (fl + rl - fr - rr) / 4 / half;
        if (std::fabs(fl + rr - fr - rl) > .34f) return false;  // one wheel would hang in the air
        taken.push_back(s);
        const vec2 up = s.u * ahead + v * aside;  // how the ground climbs, to the east and to the north
        const vec3 n = normalize(vec3(-up.x, 1, up.y));
        addAt(IT(I_CARS + type), toWorld(p, (fl + fr + rl + rr) / 4 - ahead * (f.front + f.rear) / 2),
              1 + g.range(0, 6.28f), yaw, tint, n.x, n.z);  // the wheels stand anyhow
        return true;
    };
    auto car = [&](vec2 p, float yaw) {
        if (!in(p, 2) || glazed(p)) return;
        for (int k = 0; k < 3; k++) {  // where a long one has no room a shorter one may
            const CarChoice c = anyCar(g, true);
            if (park(c.type, p, yaw, c.tint)) return;
        }
    };
    for (auto& d : drawn)
        if (d.kind == "buses")
            for (size_t i = 0; i + 1 < d.r.size(); i++) {
                const vec2 a = d.r[i], b = d.r[i + 1], e = normalize(b - a);
                const bool tail = d.f->is("side", "1");
                for (float s = tail ? 6.2f : 1.7f; s < length(b - a); s += d.f->num("step", tail ? 14.f : 4.4f)) {
                    vec2 h = tail ? e : perpL(e);
                    if (!d.f->get("turn").empty()) {  // at an angle to the row
                        const float t = d.f->num("turn", 0) * PI / 180;
                        h = vec2(std::sin(t), std::cos(t));
                    }
                    park(CAR_COACH, a + e * s, std::atan2(h.y, h.x), .03f);
                }
            }
    // rows seen on the photo come first, and of these the ones that say which way the cars point
    for (int told = 1; told >= 0; told--)
        for (auto& d : drawn) {
            if (d.kind != "cars" || d.f->get("turn").empty() == (told > 0)) continue;
            const bool tail = d.f->is("side", "1");  // side by side or nose to tail
            const float step = d.f->num("step", tail ? 5.9f : 2.55f);
            auto stand = [&](vec2 p, vec2 e) {
                vec2 h = tail ? e : perpL(e) * (g.chance(.7f) ? 1.f : -1.f);
                if (told) {  // they stand at an angle to the row
                    const float t = d.f->num("turn", 0) * PI / 180;
                    h = vec2(std::sin(t), std::cos(t)) * (g.chance(.8f) ? 1.f : -1.f);
                }
                if (!(occ.get(p) & OC_BUILD)) car(p, std::atan2(h.y, h.x) + g.range(-.03f, .03f));
            };
            // points no further apart than cars, or a line shorter than one, are the places of single cars
            bool each = told > 0;
            for (size_t i = 0; i + 1 < d.r.size(); i++) each &= length(d.r[i + 1] - d.r[i]) < 1.3f + step;
            if (each) {
                for (size_t i = 0; i < d.r.size(); i++)
                    if (!i || length(d.r[i] - d.r[i - 1]) > 1.3f) stand(d.r[i], vec2(1, 0));
                continue;
            }
            for (size_t i = 0; i + 1 < d.r.size(); i++) {
                const vec2 a = d.r[i], b = d.r[i + 1], e = normalize(b - a);
                for (float s = 1.3f; s < length(b - a); s += step)
                    if (g.chance(.86f)) stand(a + e * s, e);
            }
        }
    for (auto& a : areas)
        if (a.kind == AK::Parking && a.area > 90 && !a.tags.is("bays", "0") && !(a.id > 0 && redrawn(a.c))) {
            OBB b = orientedBox(a.p.outer);
            bool strip = b.hv < 4;
            float row = strip ? b.hv * 2 : 16, step = strip && b.hv < 1.6f ? 5.5f : 2.5f;
            for (float y = -b.hv; y < b.hv - 2; y += row)
                for (int half = 0; half < (strip ? 1 : 2); half++)
                    for (float x = -b.hu + step / 2; x <= b.hu; x += step) {
                        float cy = strip ? 0 : y + (half ? row - 2.5f : 2.5f);
                        vec2 c = b.c + b.u * x + b.v * cy;
                        bool along = step > 4;
                        if (!inside(a.p, c + b.v * (along ? .9f : 2.2f)) ||
                            !inside(a.p, c - b.v * (along ? .9f : 2.2f)) || !inside(a.p, c + b.u) ||
                            (occ.get(c) & OC_BUILD) || !g.chance(length(b.c) < 700 ? .55f : .34f))
                            continue;
                        vec2 h = along ? b.u : b.v * (g.chance(.5f) ? 1.f : -1.f);
                        car(c, std::atan2(h.y, h.x));
                    }
        }
    for (auto& r : roads) {
        if (!r.urban || r.cls < RC::Residential || r.cls > RC::Living || r.hw < 2.6f || r.bridge || r.roundabout ||
            isTraced(rv[size_t(r.v[r.v.size() / 2])].p))
            continue;
        int side = (mix64(uint64_t(r.id)) & 2) ? 1 : -1;
        for (float s = 10; s < r.len - 10; s += 6.2f) {
            if (!g.chance(length(rv[size_t(r.v[0])].p) < 600 ? .3f : .14f)) continue;
            vec2 d;
            float half;
            const vec2 p = roadPoint(r, s, &d, nullptr, &half);
            if (half < 2.6f) continue;
            bool junction = false;
            for (int k : r.v)
                if (rv[size_t(k)].deg > 2 && length(rv[size_t(k)].p - p) < 11) junction = true;
            if (junction) continue;
            vec2 h = d * float(side > 0 ? -1 : 1);
            car(p + perpL(d) * (side * (half - 1.02f)), std::atan2(h.y, h.x));
        }
    }
    for (auto& r : roads)
        for (auto& b : r.bays)
            for (float room = std::min(b.to, r.len) - b.from,
                       step = b.lean > 0 ? room / std::max(1.f, std::round(room / b.step())) : b.step(),
                       s = b.from + (b.lean > 0    ? step / 2
                                     : b.depth < 3 ? 3.1f
                                                   : 1.5f);
                 s < b.from + room - 1.2f; s += step) {
                vec2 d;
                const float out = b.depth < 3 ? 1.05f : 2.45f;
                const vec2 m = roadPoint(r, s, &d), n = perpL(d) * b.side,
                           p = m + n * (r.hw + out) + d * (b.lean * out);
                const vec2 h = b.depth < 3  ? d
                               : b.lean > 0 ? n + d * b.lean  // nobody turns round to back into a slanting bay
                                            : n * (g.chance(.75f) ? 1.f : -1.f);
                bool clear = !(occ.get(p) & OC_BUILD) && (occ.get(p) & OC_ROAD);
                for (auto& t : drawn) clear &= t.kind != "tree" || length(t.c - p) > 2.1f;
                if (clear && g.chance(.66f)) car(p, std::atan2(h.y, h.x) + g.range(-.03f, .03f));
            }
    for (auto& y : yards)
        if (y.paved)
            for (float x = -y.w / 2 + 1.7f; x < y.w / 2 - 1.2f; x += 2.6f)
                if (g.chance(.42f)) {
                    vec2 p = y.c + y.t * x + y.n * (y.d / 2 - 2.5f);
                    vec2 h = y.n * (g.chance(.5f) ? 1.f : -1.f);
                    car(p, std::atan2(h.y, h.x));
                }
    for (auto& l : lots)
        if (g.chance(.3f) && l.drive > 4.5f) {
            vec2 p = l.o + l.t * l.gate + l.n * std::max(2.7f, l.drive - 2.9f);
            car(p, std::atan2(l.n.y, l.n.x) + (g.chance(.5f) ? PI : 0));
        }
    // mapped street furniture
    for (auto& [id, n] : osm.nodes) {
        if (!in(n.p, 3)) continue;
        if (n.tags.is("amenity", "recycling")) {
            if (redrawn(n.p)) continue;
            int k = nearestRoad(n.p, 40);
            vec2 d(1, 0);
            if (k >= 0) {
                float s;
                nearestRoad(n.p, 40, &s);
                roadPoint(roads[size_t(k)], s, &d);
            }
            add(I_BINS, n.p, 1, std::atan2(d.y, d.x));
        } else if (n.tags.is("highway", "bus_stop") || n.tags.is("public_transport", "platform")) {
            float s;
            int k = nearestRoad(n.p, 30, &s);
            if (k < 0) continue;
            bool own = false;  // its shelter is drawn from pictures
            for (auto& q : drawn) own |= q.kind == "nosign" && length(q.r[0] - n.p) < 4;
            if (own) continue;
            vec2 d;
            float half;
            const vec2 f = roadPoint(roads[size_t(k)], s, &d, nullptr, &half);
            float side = cross(d, n.p - f) > 0 ? 1.f : -1.f;
            vec2 q = f + perpL(d) * (side * (half + 1.5f));
            bool clear = true;
            for (float a : {-2.f, 0.f, 2.f}) clear &= !(occ.get(q + d * a + perpL(d) * (side * .9f)) & OC_BUILD);
            if (clear) add(I_BUSSTOP, q, 1, std::atan2(-perpL(d).y * side, -perpL(d).x * side));
        } else if (n.tags.is("highway", "crossing") || n.tags.is("highway", "give_way") ||
                   n.tags.is("highway", "stop")) {
            float s;
            const int k = nearestRoad(n.p, 3, &s);
            if (k < 0) continue;
            const Road& r = roads[size_t(k)];
            const bool zebra = n.tags.is("highway", "crossing");
            if (r.cls > RC::Living || (zebra && n.tags.is("crossing", "unmarked"))) continue;
            bool none = redrawn(n.p);  // street pictures show no sign here
            for (auto& q : drawn) none |= q.kind == "nosign" && length(q.r[0] - n.p) < 4;
            if (none) continue;
            vec2 d;
            float half;
            const vec2 f = roadPoint(r, s, &d, nullptr, &half);
            for (int way = -1; way <= 1; way += 2) {  // on the right of the traffic, facing it
                if (way < 0 && r.oneway) continue;
                const vec2 e = d * float(way), at = f - e * (zebra ? 2.7f : 1.f) + perpR(e) * (half + .45f);
                if (occ.get(at) & (OC_BUILD | OC_ROAD)) continue;
                if (!zebra) {
                    float ahead = 0;  // only towards the junction
                    for (int q : r.v)
                        if (rv[size_t(q)].deg > 2 && length(rv[size_t(q)].p - f) < 28)
                            ahead += dot(rv[size_t(q)].p - f, e);
                    if (ahead <= 0) continue;
                }
                add(zebra ? I_ZEBRA : I_YIELD, at, 1, std::atan2(-e.y, -e.x));
            }
        } else if (n.tags.is("amenity", "cafe") || n.tags.is("amenity", "bar") || n.tags.is("amenity", "pub") ||
                   n.tags.is("amenity", "restaurant")) {
            Sign g0;
            const Building* b = nullptr;
            float best = 14;
            for (auto& o : buildings)
                if (length(o.c - n.p) < o.rad + 14 && !o.landmark) {
                    const float l = inside(o.fp, n.p) ? 0 : distToRing(o.fp, n.p);
                    if (l < best) best = l, b = &o;
                }
            if (!b || !signPlace(*this, *b, n.p, g0)) continue;
            const vec2 u = normalize(toMap(g0.along)), m0 = toMap(g0.p);
            vec2 o = perpR(u);
            if (inside(b->fp, m0 + o * .8f)) o = -o;
            for (float out : {2.1f, 4.6f})
                for (float x : {-3.4f, 0.f, 3.4f}) {
                    const vec2 p = m0 + u * x + o * out;
                    bool ok = true;
                    for (float a0 = 0; a0 < 6.2f; a0 += PI / 3)
                        ok &= !(occ.get(p + vec2(std::cos(a0), std::sin(a0)) * 1.25f) & (OC_ROAD | OC_BUILD | OC_TREE));
                    if (!ok || !(occ.get(p) & (OC_WALK | OC_PATH)) || g.chance(.2f)) continue;
                    add(I_TERRACE, p, 1, g.f() * 6, 0, 0, 0, .005f);
                }
        } else if (n.tags.is("man_made", "mast"))
            add(I_MAST, n.p, n.tags.has("communication:mobile_phone") ? 1.5f : 1, g.f() * 3);
    }
    // moss-covered field walls are common along rural lanes
    for (auto& w : osm.ways) {
        const std::string& b = w.tags.get("barrier");
        if (b.empty() || w.tags.has("amenity") || w.tags.has("building")) continue;
        Ring r = wayRing(w);
        if (w.closed()) r.push_back(r[0]);
        for (size_t i = 0; i + 1 < r.size(); i++) {
            if (!in(r[i], 1) || !in(r[i + 1], 1)) continue;
            Mesh& m = cAlways[size_t(chunkOf(r[i]))];
            if (b == "wall" || b == "retaining_wall")
                stripWall(*this, m, r[i], r[i + 1], b == "wall" ? 1.6f : 1.1f, .3f, M_SPLIT, Color(255, 250, 238));
            else {
                vec2 a = r[i], c = r[i + 1];
                int k = std::max(1, int(length(c - a) / 5));
                for (int q = 0; q < k; q++) {
                    vec2 p = mix(a, c, float(q) / k), e = mix(a, c, float(q + 1) / k);
                    railing(m, toWorld(p, ter.at(p)), toWorld(e, ter.at(e)), 1.6f, Color(86, 110, 92));
                }
            }
        }
    }
}

void World::power() {
    std::unordered_map<int64_t, float> top;
    std::unordered_map<int64_t, float> dir;
    for (auto& w : osm.ways) {
        const std::string& k = w.tags.get("power");
        if (k != "line" && k != "minor_line") continue;
        for (size_t i = 0; i < w.refs.size(); i++) {
            auto P = [&](size_t q) { return osm.nodes[w.refs[q]].p; };
            vec2 d = P(std::min(i + 1, w.refs.size() - 1)) - P(i ? i - 1 : 0);
            if (!dir.count(w.refs[i])) dir[w.refs[i]] = std::atan2(d.y, d.x);
        }
    }
    for (auto& [id, n] : osm.nodes) {
        const std::string& k = n.tags.get("power");
        bool tower = k == "tower";
        if (k != "pole" && !tower) continue;
        top[id] = tower ? 17.5f : 9.6f;
        if (in(n.p, 1) && !(occ.get(n.p) & OC_BUILD))
            add(tower ? I_TOWER : I_POLE, n.p, 1, dir.count(id) ? dir[id] : 0);
    }
    for (auto& w : osm.ways) {
        const std::string& k = w.tags.get("power");
        if ((k != "line" && k != "minor_line") || w.tags.is("location", "underground")) continue;
        for (size_t i = 0; i + 1 < w.refs.size(); i++) {
            auto a = osm.nodes.find(w.refs[i]), b = osm.nodes.find(w.refs[i + 1]);
            if (a == osm.nodes.end() || b == osm.nodes.end()) continue;
            vec2 p = a->second.p, q = b->second.p;
            float L = length(q - p);
            if (L > 420 || L < 1) continue;
            auto T = [&](int64_t id, vec2 z) {
                auto t = top.find(id);
                return ter.at(z) + (t == top.end() ? 8.5f : t->second);
            };
            if (!in(p) && !in(q)) continue;
            float hp = in(p) ? T(w.refs[i], p) : T(w.refs[i + 1], q), hq = in(q) ? T(w.refs[i + 1], q) : hp,
                  sag = L * L * .00032f;
            vec2 n = perpL(normalize(q - p));
            for (float o : {-1.15f, 0.f, 1.15f}) {
                const int K = 10;
                vec3 prev;
                for (int s = 0; s <= K; s++) {
                    float t = float(s) / K;
                    vec2 z = mix(p, q, t) + n * o;
                    vec3 v = toWorld(z, lerp(hp, hq, t) - 4 * sag * t * (1 - t) + (o == 0 ? .55f : 0));
                    if (s && in(z) && in(toMap(prev))) {
                        wires.push_back({prev});
                        wires.push_back({v});
                    }
                    prev = v;
                }
            }
        }
    }
}

// Swings, slide and climbing frame.
static void playground(Mesh& m, const World& w, const Area& a, const OBB& b) {
    const Color red(196, 62, 48), blue(48, 98, 160), yel(224, 178, 52), wood(156, 116, 78);
    auto P = [&](float x, float y, float z) {
        vec2 q = b.c + b.u * x + b.v * y;
        return toWorld(q, w.ter.at(q) + z);
    };
    auto bar = [&](vec3 p, vec3 q, float r, Color c) { m.tube(p, q, r, r, 6, M_PLAIN, c); };
    if (a.area < 80) return;
    const float X = b.hu * .45f;
    for (float s : {-1.6f, 1.6f}) {
        bar(P(-X + s, -1.1f, 0), P(-X + s, 0, 2.3f), .05f, blue);
        bar(P(-X + s, 1.1f, 0), P(-X + s, 0, 2.3f), .05f, blue);
    }
    bar(P(-X - 1.6f, 0, 2.3f), P(-X + 1.6f, 0, 2.3f), .05f, blue);
    for (float s : {-.8f, .8f}) {
        for (float k : {-.22f, .22f}) bar(P(-X + s + k, 0, 2.3f), P(-X + s + k, .1f, .5f), .012f, Color(90, 90, 90));
        vec2 c = b.c + b.u * (-X + s) + b.v * .1f;
        m.box(c, b.u, .26f, .1f, w.ter.at(c) + .46f, w.ter.at(c) + .5f, M_PLAIN, Color(40, 40, 42));
    }
    vec2 t = b.c + b.u * X;
    float z = w.ter.at(t);
    for (float i : {-.8f, .8f})
        for (float j : {-.8f, .8f}) m.box(t + b.u * i + b.v * j, b.u, .06f, .06f, z, z + 2.7f, M_WOOD, wood);
    m.box(t, b.u, .9f, .9f, z + 1.3f, z + 1.38f, M_WOOD, wood, true, true);
    Ring r = rectRing(t, b.u, 1.05f, 1.05f);
    for (int k = 0; k < 4; k++) {
        vec3 p = toWorld(r[size_t(k)], z + 2.6f), q = toWorld(r[size_t(k + 1) % 4], z + 2.6f), c = toWorld(t, z + 3.6f);
        vec3 n = normalize(cross(q - p, c - p));
        uint32_t i = m.vert(p, n, M_PLAIN, 0, 0, red);
        m.vert(q, n, M_PLAIN, 1, 0, red);
        m.vert(c, n, M_PLAIN, .5f, 1, red);
        m.tri(i, i + 1, i + 2);
    }
    vec3 a0 = P(X - .9f, -.3f, 1.35f), a1 = P(X - .9f, .3f, 1.35f), b0 = P(X - 3.4f, -.3f, .25f),
         b1 = P(X - 3.4f, .3f, .25f);
    m.quad(b0, b1, a1, a0, M_PLAIN, yel);
    vec3 up(0, .2f, 0);
    m.quad(b0, a0, a0 + up, b0 + up, M_PLAIN, yel);
    m.quad(b1, a1, a1 + up, b1 + up, M_PLAIN, yel);
}

void World::sports() {
    const Color white(240, 240, 236);
    float lw = .06f, above = 0;
    auto line = [&](vec2 a, vec2 b) {
        const float w = lw;
        vec2 d = normalize(b - a);
        Poly p;
        p.outer = rectRing(mix(a, b, .5f), d, length(b - a) / 2 + w, w);
        int c = chunkOf(mix(a, b, .5f));
        if (in(mix(a, b, .5f), 1)) ter.drape(p, cOver[size_t(c)], M_PLAIN, white, .012f + above);
    };
    auto near = [](const Ring& r, vec2& lo, vec2& hi) { bounds(r, lo, hi); };
    auto surface = [&](const Ring& r, Mat m, Color c, float lift = .01f) {
        vec2 lo, hi;
        near(r, lo, hi);
        drapeAll(subtract(intersect({toPath(r)}, circle), paving(STREETS | HOUSES, lo, hi)), cSurf, m, c, lift);
    };
    for (auto& a : areas) {
        OBB b = orientedBox(a.p.outer);
        auto P = [&](float x, float y) { return b.c + b.u * x + b.v * y; };
        Mesh& m = cAlways[size_t(chunkOf(a.c))];
        float z = ter.at(a.c);
        if (!in(a.c)) continue;
        if (a.kind == AK::Pool || a.kind == AK::Playground || a.kind == AK::Platform || a.kind == AK::Tank ||
            (a.kind == AK::Pitch && a.area < 3000))
            mark(a.p.outer, OC_PATH);  // no grass there
        if (a.kind == AK::Pitch) {
            const std::string& sp = a.tags.get("sport");
            bool court = sp == "tennis" || sp == "padel", big = a.area > 3000, hard = !big && !court;
            lw = big ? .1f : .06f;
            above = a.id < -900000 ? .014f : 0.f;  // drawn by hand, on ground that was laid by hand
            Rng g(mix64(uint64_t(a.id)));
            const std::string& own = a.tags.get("colour");
            surface(a.p.outer, big ? M_TURF : M_ASPHALT,
                    !own.empty() ? Color::hex(uint32_t(std::strtoul(own.c_str() + 1, nullptr, 16)))
                    : big        ? Color(112, 150, 78, int(std::fmod(std::atan2(b.u.y, b.u.x) + 2 * PI, PI) / PI * 255))
                    : court      ? g.chance(.5f) ? Color(120, 190, 150) : Color(110, 160, 220)
                    : g.chance(.5f) ? Color(150, 214, 170)
                                    : Color(226, 150, 120),
                    .01f + above);
            if (sp == "none") continue;
            if (sp == "handball" ||
                sp == "basketball") {  // drawn by the rules: 40 x 20 and 28 x 15 m, smaller where the ground is
                const bool ball = sp == "handball";
                const float k =
                    std::min(1.f, std::min((b.hu - .2f) / (ball ? 20 : 14), (b.hv - .2f) / (ball ? 10 : 7.5f)));
                const float X = (ball ? 20 : 14) * k, Y = (ball ? 10 : 7.5f) * k;
                lw = .04f;
                auto arc = [&](vec2 c, float r, float from, float to) {
                    const int n = std::max(4, int(std::fabs(to - from) * r / .5f));
                    for (int i = 0; i < n; i++) {
                        const float p = lerp(from, to, float(i) / float(n)),
                                    q = lerp(from, to, float(i + 1) / float(n));
                        line(P(c.x + r * std::cos(p), c.y + r * std::sin(p)),
                             P(c.x + r * std::cos(q), c.y + r * std::sin(q)));
                    }
                };
                line(P(-X, -Y), P(X, -Y)), line(P(X, -Y), P(X, Y)), line(P(X, Y), P(-X, Y)), line(P(-X, Y), P(-X, -Y));
                line(P(0, -Y), P(0, Y));
                arc({0, 0}, ball ? 2.f * k : 1.8f * k, 0, 2 * PI);
                for (float s : {-1.f, 1.f}) {
                    const float in = s > 0 ? PI : 0;  // the way into the field
                    if (ball) {
                        const float r = 6 * k;
                        arc({s * X, 1.5f}, r, in, s > 0 ? PI / 2 : PI / 2),
                            arc({s * X, -1.5f}, r, in, s > 0 ? 3 * PI / 2 : -PI / 2);
                        line(P(s * (X - r), -1.5f), P(s * (X - r), 1.5f));
                        const vec3 q0 = toWorld(P(X * s, -1.5f), z), q1 = toWorld(P(X * s, 1.5f), z), up(0, 2, 0),
                                   bk = toWorld(P((X + .9f) * s, -1.5f), z) - q0;
                        for (int i = 0; i < 8; i++) {  // posts and bar in two colours
                            const Color c = i & 1 ? Color(206, 52, 44) : white;
                            const vec3 e = up * (float(i) / 8), f = up * (float(i + 1) / 8);
                            m.tube(q0 + e, q0 + f, .04f, .04f, 6, M_STEEL, c),
                                m.tube(q1 + e, q1 + f, .04f, .04f, 6, M_STEEL, c);
                            m.tube(q0 + (q1 - q0) * (float(i) / 8) + up, q0 + (q1 - q0) * (float(i + 1) / 8) + up, .04f,
                                   .04f, 6, M_STEEL, c);
                        }
                        m.quad(q0 + bk, q1 + bk, q1 + up, q0 + up, M_FENCE, Color(230, 230, 230));
                    } else {
                        line(P(s * X, -2.45f * k), P(s * (X - 5.8f * k), -2.45f * k)),
                            line(P(s * X, 2.45f * k), P(s * (X - 5.8f * k), 2.45f * k));
                        line(P(s * (X - 5.8f * k), -2.45f * k), P(s * (X - 5.8f * k), 2.45f * k));
                        arc({s * (X - 1.58f), 0}, std::min(6.75f, Y - .6f), in - 1.35f, in + 1.35f);
                        // post, arm, board and ring
                        const vec3 foot = toWorld(P(s * (X + .55f), 0), z), up(0, 3.3f, 0),
                                   d = toWorld(P(s * (X - 1.2f), 0), z) - foot;
                        const vec3 w = toWorld(P(0, .9f), z) - toWorld(P(0, 0), z);
                        const Color grey(198, 200, 200);
                        m.tube(foot, foot + up, .08f, .07f, 8, M_STEEL, grey, true);
                        m.tube(foot + up * .96f, foot + d + up * 1.02f, .05f, .05f, 7, M_STEEL, grey, true);
                        const vec3 c = foot + d + vec3(0, 3.42f, 0), h(0, .525f, 0), n = normalize(d) * .02f;
                        m.quad(c - w - h + n, c + w - h + n, c + w + h + n, c - w + h + n, M_PLAIN, white);
                        m.quad(c + w - h - n, c - w - h - n, c - w + h - n, c + w + h - n, M_PLAIN, white);
                        const vec3 o = foot + d + normalize(d) * .38f + vec3(0, 3.05f, 0);
                        for (int i = 0; i < 14; i++) {
                            const float e = 2 * PI * float(i) / 14, f = 2 * PI * float(i + 1) / 14;
                            m.tube(o + vec3(std::cos(e), 0, std::sin(e)) * .23f,
                                   o + vec3(std::cos(f), 0, std::sin(f)) * .23f, .012f, .012f, 5, M_STEEL,
                                   Color(220, 90, 40));
                        }
                    }
                }
                continue;
            }
            float X = b.hu - (big ? 2.5f : court ? 1.6f : 1.f), Y = b.hv - (big ? 2.5f : court ? 1.6f : 1.f);
            if (court) {
                X = std::min(X, 11.9f);
                Y = std::min(Y, 5.5f);
            }
            line(P(-X, -Y), P(X, -Y));
            line(P(X, -Y), P(X, Y));
            line(P(X, Y), P(-X, Y));
            line(P(-X, Y), P(-X, -Y));
            line(P(0, -Y), P(0, Y));
            if (big || hard) {
                float R = big ? 9.15f : std::min(3.f, Y * .5f);
                for (int k = 0; k < 28; k++) {
                    float q = 2 * PI * k / 28, e = 2 * PI * (k + 1) / 28;
                    line(P(R * std::cos(q), R * std::sin(q)), P(R * std::cos(e), R * std::sin(e)));
                }
                for (int s = -1; s <= 1; s += 2) {
                    float bw = big ? 20.16f : Y * .55f, bd = big ? 16.5f : std::min(6.f, X * .3f);
                    bw = std::min(bw, Y - 1);
                    line(P(X * s, -bw), P((X - bd) * s, -bw));
                    line(P((X - bd) * s, -bw), P((X - bd) * s, bw));
                    line(P((X - bd) * s, bw), P(X * s, bw));
                    float gw = big ? 3.66f : 1.5f, gh = big ? 2.44f : 2.f;
                    if (big) {
                        line(P(X * s, -9.16f), P((X - 5.5f) * s, -9.16f));
                        line(P((X - 5.5f) * s, -9.16f), P((X - 5.5f) * s, 9.16f));
                        line(P((X - 5.5f) * s, 9.16f), P(X * s, 9.16f));
                    }
                    vec3 q0 = toWorld(P(X * s, -gw), z), q1 = toWorld(P(X * s, gw), z), up(0, gh, 0);
                    m.tube(q0, q0 + up, .06f, .06f, 6, M_PLAIN, white);
                    m.tube(q1, q1 + up, .06f, .06f, 6, M_PLAIN, white);
                    m.tube(q0 + up, q1 + up, .06f, .06f, 6, M_PLAIN, white);
                    vec3 bk = toWorld(P((X + (big ? 1.8f : .9f)) * s, -gw), z) - q0;
                    m.quad(q0 + bk, q1 + bk, q1 + up, q0 + up, M_FENCE, Color(230, 230, 230));
                }
            }
            if (court) {
                line(P(-6.4f, -Y * .75f), P(6.4f, -Y * .75f));
                line(P(-6.4f, Y * .75f), P(6.4f, Y * .75f));
                line(P(-6.4f, -Y * .75f), P(-6.4f, Y * .75f));
                line(P(6.4f, -Y * .75f), P(6.4f, Y * .75f));
                vec3 n0 = toWorld(P(0, -Y - .5f), z), n1 = toWorld(P(0, Y + .5f), z);
                m.quad(n0, n1, n1 + vec3(0, 1, 0), n0 + vec3(0, 1, 0), M_FENCE, Color(60, 66, 64));
            }
            if (court || (hard && a.area < 1300))
                for (int k = 0; k < 4; k++) {
                    vec2 q[4] = {P(-b.hu, -b.hv), P(b.hu, -b.hv), P(b.hu, b.hv), P(-b.hu, b.hv)};
                    vec2 e = q[k], f = q[(k + 1) & 3];
                    m.quad(toWorld(e, z - .3f), toWorld(f, z - .3f), toWorld(f, z + 3), toWorld(e, z + 3), M_FENCE,
                           Color(70, 110, 84));
                }
        } else if (a.kind == AK::Pool) {
            surface(
                [&] {
                    Ring o;
                    for (auto& q : inflate({toPath(a.p.outer)}, .8f, true))
                        for (auto& p : q) o.push_back({float(p.x / 1000.), float(p.y / 1000.)});
                    return o;
                }(),
                M_PAVER, Color(236, 228, 214), .02f);
            Poly p;
            p.outer = a.p.outer;
            ter.drape(p, cSurf[size_t(chunkOf(a.c))], M_POOL, Color(96, 196, 214), .035f);
        } else if (a.kind == AK::PoolComplex) {
            if (std::any_of(areas.begin(), areas.end(),
                            [&](const Area& q) { return q.kind == AK::Pool && inside(a.p.outer, q.c); }))
                continue;  // its pools are known
            for (int k = 0; k < 2; k++) {
                float hu = k ? 5.f : 12.5f, hv = k ? 5.f : 8.f;
                vec2 c;
                bool ok = false;
                for (float x = -b.hu * .5f; x <= b.hu * .5f && !ok; x += 4)
                    for (float y = -b.hv * .5f; y <= b.hv * .5f && !ok; y += 4) {
                        c = P(x + (k ? 24 : 0), y);
                        ok = freeRect(c, b.u, hu + 3, hv + 3, OC_ROAD | OC_BUILD | OC_PATH);
                        for (vec2 q : rectRing(c, b.u, hu + 3, hv + 3)) ok &= inside(a.p.outer, q);
                    }
                if (!ok) continue;
                surface(rectRing(c, b.u, hu + 3, hv + 3), M_PAVER, Color(236, 228, 214), .02f);
                Poly p;
                p.outer = rectRing(c, b.u, hu, hv);
                ter.drape(p, cSurf[size_t(chunkOf(c))], M_POOL, Color(96, 196, 214), .04f);
                mark(rectRing(c, b.u, hu + 3, hv + 3), OC_AREA | OC_BUILD);
            }
        } else if (a.kind == AK::Playground) {
            const bool centre = length(a.c) < 300;  // red safety surface in Praca da Republica
            vec2 lo, hi;
            near(a.p.outer, lo, hi);
            const Paths q = subtract({toPath(a.p.outer)}, clipRect(pCycle, lo, hi));
            drapeAll(intersect(q, circle), cSurf, centre ? M_CONCRETE : M_GRAVEL,
                     centre ? Color(204, 116, 108) : Color(222, 206, 172), .02f);
            if (!centre) playground(m, *this, a, b);  // that one is drawn thing by thing, see park.cpp
        } else if (a.kind == AK::Platform) surface(a.p.outer, M_PAVER, Color(214, 210, 202), .06f);
        else if (a.kind == AK::Tank) {
            float h = a.area > 200 ? 5.2f : 4.2f;
            for (size_t i = 0; i < a.p.outer.size(); i++) {
                Wall w(a.p.outer[i], a.p.outer[(i + 1) % a.p.outer.size()]);
                w.rect(m, 0, w.L, z - 1.5f, z + h, 0, M_CONCRETE, Color(226, 224, 216));
            }
            flatRoof(m, a.p.outer, z + h, .15f, Color(226, 224, 216), Color(196, 196, 190));
        } else if (a.kind == AK::Square && a.area < 30000) {
            vec2 lo, hi;
            near(a.p.outer, lo, hi);
            const Paths p = subtract({toPath(a.p.outer)}, paving(STREETS | WALKS | PARKING | HOUSES, lo, hi));
            drapeAll(intersect(p, circle), cSurf, M_PAVER, Color(224, 218, 206), .01f);
        }
    }
    for (auto& d : drawn)
        if (d.kind == "footing")  // foundations of a building that has only just been begun
            for (size_t i = 0; i + 1 < d.r.size(); i++)
                stripWall(*this, cAlways[size_t(chunkOf(d.r[i]))], d.r[i], d.r[i + 1], .35f, .5f, M_CONCRETE,
                          Color(222, 219, 212));
    // Paving of the civic centre. Praca do Municipio: pale granite slabs (square.cpp); the square north of the library:
    // calcada with a lattice of stone bands; the church forecourt: setts with a white lattice.
    constexpr int ALL = STREETS | WALKS | PARKING | HOUSES;
    const Paths road = unite(paving(ALL, {-240, -240}, {200, 160}));  // round the squares
    Paths aprons;
    for (auto& b : buildings)
        if (b.landmark)
            for (auto& q : inflate({toPath(b.fp)}, apron(b))) aprons.push_back(q);
    const Paths green = gardensDrawn();
    aprons = subtract(unite(aprons), green);
    const vec2 south = normalize(vec2(-.29f, -.957f)), east = perpL(south);
    auto lattice = [&](const Paths& area, vec2 o, float pitch, float half, bool diagonal, bool straight, Mat bm,
                       Color bc, Mat lm, Color lc) {
        Paths lines;
        for (int k = -16; k <= 16; k++) {
            float s = float(k) * pitch;
            if (straight) {
                lines.push_back(toPath(rectRing(o + south * s, east, 110, half)));
                lines.push_back(toPath(rectRing(o + east * s, south, 110, half)));
            }
            if (diagonal) {
                vec2 p = normalize(south + east), q = perpL(p);
                lines.push_back(toPath(rectRing(o + east * s, p, 150, half * .8f)));
                lines.push_back(toPath(rectRing(o + east * s, q, 150, half * .8f)));
            }
        }
        lines = intersect(unite(lines), area);
        drapeAll(intersect(subtract(area, lines), circle), cSurf, bm, bc, .02f);
        drapeAll(intersect(lines, circle), cSurf, lm, lc, .02f);
    };
    const Paths p1 = subtract({toPath(plaza)}, road), p2 = subtract({toPath(square)}, unite(unite(road, p1), green)),
                p3 = subtract({toPath(churchForecourt())}, road);
    pavePlaza(p1);
    for (auto& d : ter.decks)  // whatever nothing else covers near the edge of a terrace
        drapeAll(subtract(intersect({toPath(d.r)}, {toPath(rectRing({-4, -147}, {.2311f, .9729f}, 40, 9))}),
                          unite(unite(p3, road), aprons)),
                 cSurf, M_CALCADA, Color(214, 208, 196));
    lattice(p2, {-8, 24}, 6.2f, .17f, true, true, M_CALCADA, Color(216, 212, 204), M_PAVER, Color(158, 150, 139));
    lattice(p3, {-6, -150}, 2.6f, .13f, true, false, M_SETT, Color(142, 140, 138), M_PAVER, Color(240, 238, 232));
    for (const Poly& q : toPolys(subtract(aprons, unite(unite(p1, p2), p3)))) {
        vec2 lo, hi;
        near(q.outer, lo, hi);
        drapeAll(intersect(subtract(toPaths(q), paving(ALL, lo, hi)), circle), cSurf, M_CALCADA, Color(238, 233, 224),
                 .02f);
    }
}

void World::cemeteries() {
    for (auto& a : areas)
        if (a.kind == AK::Cemetery && in(a.c)) {
            Mesh& m = cAlways[size_t(chunkOf(a.c))];
            Ring r = a.p.outer;
            OBB b = orientedBox(r);
            Rng g(mix64(uint64_t(a.id)));
            bool gate = false;
            for (size_t i = 0; i < r.size(); i++) {
                vec2 p = r[i], q = r[(i + 1) % r.size()];
                float L = length(q - p);
                if (!gate && L > 14) {
                    vec2 u = (q - p) / L;
                    stripWall(*this, m, p, mix(p, q, .5f) - u * 1.6f, 2.1f, .3f, M_PLASTER, Color(242, 240, 234));
                    stripWall(*this, m, mix(p, q, .5f) + u * 1.6f, q, 2.1f, .3f, M_PLASTER, Color(242, 240, 234));
                    gate = true;
                } else stripWall(*this, m, p, q, 2.1f, .3f, M_PLASTER, Color(242, 240, 234));
            }
            for (float x = -b.hu + 3; x < b.hu - 2; x += 1.75f)
                for (float y = -b.hv + 3; y < b.hv - 2; y += 3.3f) {
                    if (std::fabs(x) < 1.8f || std::fabs(y) < 1.6f || g.chance(.08f)) continue;
                    vec2 p = b.c + b.u * x + b.v * y;
                    if (!inside(r, p) || distToRing(r, p) < 2) continue;
                    add(I_TOMB, p, g.range(.92f, 1.06f), std::atan2(b.v.y, b.v.x), g.f(), g.f());
                }
            for (float x = -b.hu + 5; x < b.hu - 4; x += 9)
                for (int s = -1; s <= 1; s += 2) {
                    vec2 p = b.c + b.u * x + b.v * (1.75f * s);
                    if (inside(r, p)) {
                        add(I_CYPRESS, p, g.range(.55f, .75f), g.f() * 6, g.f(), g.f());
                        stats.trees++;
                    }
                }
            if (a.area > 700) {
                vec2 c = b.c + b.u * (b.hu * .55f);
                if (inside(r, c + b.v * 3.f)) {
                    float z = ter.at(c);
                    m.box(c, b.u, 2.6f, 2.f, z - .5f, z + 3.4f, M_PLASTER, Color(244, 242, 236), false);
                    gableRoof(m, c, b.u, 2.6f, 2.f, .2f, .3f, z + 3.4f, .6f, Color::hex(0xA8644C), Color(203, 197, 187),
                              Color(244, 242, 236));
                    cross3(m, c - b.u * 2.6f, b.v, z + 4.7f, 1, Color(203, 197, 187));
                }
            }
        }
}

void World::labelsPass() {
    auto lab = [&](const std::string& t, vec2 p, float lift, int kind, float prio) {
        if (!t.empty() && in(p)) labels.push_back({t, toWorld(p, ter.at(p) + lift), kind, prio});
    };
    std::map<std::string, int> seen;
    for (auto& b : buildings)
        if (!b.name.empty() && (b.real || b.kind == BK::School || b.kind == BK::Public)) {
            std::string n = b.name;
            if (n == "Assorted goods shop") n = "Loja de variedades";
            if (seen[n]++) continue;
            float h = b.landmark == LM_NEWCHURCH || b.landmark == LM_ALIVIO ? 39.f
                      : b.landmark                                          ? 15.f
                                                                            : b.levels * b.levelH + 5;
            if (b.landmark == LM_LIBRARY) n = "Biblioteca Municipal Prof. Machado Vilela";
            if (b.landmark == LM_NEWCHURCH) n = "Igreja Matriz de Vila Verde (São Paio)";
            if (b.landmark == LM_OLDCHURCH) n = "Igreja Velha de São Paio";
            lab(n, b.c, h, 0, b.landmark == LM_LIBRARY ? 10.f : b.landmark ? 8.f : 5.f);
        }
    for (auto& b : buildings)
        if (b.landmark == LM_OLDCHURCH && b.name.empty()) lab("Igreja Velha de São Paio", b.c, 15, 0, 8);
    for (auto& a : areas)
        if (!a.name.empty() && !seen[a.name] &&
            (a.kind == AK::School || a.kind == AK::Civic || a.kind == AK::Pitch || a.kind == AK::Beach ||
             a.kind == AK::Cemetery || a.kind == AK::Square || a.kind == AK::Stadium)) {
            seen[a.name]++;
            lab(a.name, a.c, 9, 0, 5.5f);
        }
    for (auto& [id, n] : osm.nodes) {
        const std::string& s = n.tags.get("name");
        if (s.empty()) continue;
        const std::string& pl = n.tags.get("place");
        if (pl == "hamlet" || pl == "village" || pl == "locality" || pl == "neighbourhood") lab(s, n.p, 32, 1, 7);
        else if ((n.tags.has("shop") || n.tags.has("amenity") || n.tags.has("tourism") || n.tags.has("office")) &&
                 !n.tags.is("amenity", "charging_station") && !n.tags.is("amenity", "recycling") &&
                 !n.tags.is("amenity", "place_of_worship") && !seen[s]) {
            seen[s]++;
            lab(s, n.p, 6, 2, 2);
        }
    }
    for (auto& s : streams)
        if (!s.name.empty() && s.p.size() > 20 && seen[s.name]++ < 3) {
            vec2 p = s.p[s.p.size() / 2];
            if (in(p)) labels.push_back({s.name, toWorld(p, s.h[s.p.size() / 2] + 5), 3, 4});
        }
    std::map<std::string, std::vector<vec2>> placed;
    std::vector<size_t> o(roads.size());
    for (size_t i = 0; i < o.size(); i++) o[i] = i;
    std::sort(o.begin(), o.end(), [&](size_t a, size_t b) { return roads[a].len > roads[b].len; });
    for (size_t k : o) {
        auto& r = roads[k];
        if (r.name.empty() || !drivable(r.cls) || r.len < 26) continue;
        for (float s = std::min(r.len / 2, 90.f); s < r.len; s += 230) {
            vec2 d, p = roadPoint(r, s, &d);
            if (!in(p, 6)) continue;
            bool far = true;
            for (vec2 q : placed[r.name]) far &= length(q - p) > 170;
            if (!far) continue;
            placed[r.name].push_back(p);
            if (d.x < 0) d = -d;
            streetLabels.push_back({r.name, p, d, ter.at(p), r.cls <= RC::Secondary ? 4.2f : 3.1f});
        }
    }
    std::sort(labels.begin(), labels.end(), [](const Label& a, const Label& b) { return a.prio > b.prio; });
}

// Shops, cafes and offices of the map with their real names over the door.
void World::shopSigns() {
    std::vector<vec3> taken;
    for (auto& [id, n] : osm.nodes) {
        const std::string& s = n.tags.get("name");
        if (s.empty() || !in(n.p) || n.tags.is("amenity", "place_of_worship") || n.tags.is("amenity", "recycling") ||
            n.tags.is("amenity", "charging_station") || n.tags.is("amenity", "music_school") ||
            n.tags.is("amenity", "arts_centre") ||
            !(n.tags.has("shop") || n.tags.has("amenity") || n.tags.has("office") || n.tags.has("craft")))
            continue;
        const Building* at = buildingAt(n.p, 9);
        Sign g;
        if (!at || !signPlace(*this, *at, n.p, g)) continue;
        bool free = true;
        for (vec3 q : taken) free &= length(q - g.p) > 1.2f;
        if (!free) continue;
        taken.push_back(g.p);
        g.text = s;
        signs.push_back(g);
    }
}

// The paving becomes a soft-edged mask of its own, and the ground beside it carries on underneath, so its border can be
// drawn as a clean line at any distance.
void World::finishGround(Ground& gr) {
    const int N = gr.use.n;
    const float CELL = gr.use.cell;
    auto &groundRGBA = gr.rgba, &groundClass = gr.cls, &groundKind = gr.kind;
    std::vector<float> share(size_t(N) * N, 0), t(share.size());
    std::vector<uint8_t> todo(share.size());
    auto paved = [&](size_t q) { return (groundClass[q * 2] & 127) == G_PAVED; };
    const int B = 32, M = N / B;  // only blocks with paving in or beside them need work
    std::vector<uint8_t> has(size_t(M) * M, 0);
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            const size_t q = size_t(j) * N + size_t(i);
            if (paved(q)) share[q] = 1, todo[q] = 1, has[size_t(j / B) * M + size_t(i / B)] = 1;
        }
    std::vector<std::pair<int, int>> work;
    for (int j = 0; j < M; j++)
        for (int i = 0; i < M; i++) {
            bool any = false;
            for (int a = std::max(0, j - 1); a <= std::min(M - 1, j + 1); a++)
                for (int b = std::max(0, i - 1); b <= std::min(M - 1, i + 1); b++)
                    any |= has[size_t(a) * M + size_t(b)];
            if (any) work.push_back({i * B, j * B});
        }
    auto each = [&](auto f) {
        parallel(int(work.size()), [&](int w) {
            const auto [x, y] = work[size_t(w)];
            for (int j = std::max(1, y); j < std::min(N - 1, y + B); j++)
                for (int i = std::max(1, x); i < std::min(N - 1, x + B); i++) f(i, j, size_t(j) * N + size_t(i));
        });
    };
    static const float FINE[] = {.24f, .2f, .12f, .06f}, WIDE_[] = {.6f, .2f, 0, 0};
    const float* K = CELL < 2 ? FINE : WIDE_;
    for (int d = 0; d < 2; d++) {
        each([&](int i, int j, size_t q) {
            float s = 0;
            for (int k = -3; k <= 3; k++) {
                const int a = clampv(d ? j + k : i + k, 0, N - 1);
                s += K[std::abs(k)] * (d ? share[size_t(a) * N + size_t(i)] : share[size_t(j) * N + size_t(a)]);
            }
            t[q] = s;
        });
        share.swap(t);
    }
    for (int pass = 0; pass < 7; pass++) {
        const std::vector<uint8_t> before = todo;
        each([&](int, int, size_t q) {
            if (!before[q]) return;
            for (size_t o : {q - 1, q + 1, q - size_t(N), q + size_t(N)})
                if (!before[o]) {
                    groundClass[q * 2] = uint8_t((groundClass[o * 2] & 127) | (groundClass[q * 2] & 128));
                    groundClass[q * 2 + 1] = groundClass[o * 2 + 1];
                    for (size_t k = 0; k < 3; k++) groundRGBA[q * 4 + k] = groundRGBA[o * 4 + k];
                    todo[q] = 0;
                    break;
                }
        });
    }
    groundKind.assign(share.size() * 4, 0);
    const Raster<uint8_t>& fine = occ.s[size_t(&gr - grounds.data())];
    parallel(N, [&](int j) {
        for (int i = 0; i < N; i++) {
            const size_t q = size_t(j) * N + size_t(i);
            const vec2 p = gr.use.centre(i, j);
            int hard = 0;  // streets, paths and houses, so that no grass grows on them
            for (int b = std::max(0, 2 * j - 1); b <= std::min(fine.n - 1, 2 * j + 2); b++)
                for (int a = std::max(0, 2 * i - 1); a <= std::min(fine.n - 1, 2 * i + 2); a++)
                    hard += (fine.at(a, b) & (OC_ROAD | OC_WALK | OC_PATH | OC_BUILD)) != 0;
            groundKind[q * 4] = todo[q] ? uint8_t(G_DRY) : uint8_t(groundClass[q * 2] & 127);
            groundKind[q * 4 + 1] = groundClass[q * 2 + 1];
            groundKind[q * 4 + 2] = uint8_t(clampv(share[q], 0.f, 1.f) * 255);
            groundKind[q * 4 + 3] = in(p) ? uint8_t(hard * 255 / 16) : uint8_t(255);  // no blades of grass outside
        }
    });
    groundClass = {};
}

void World::minimap(Mini& mini) {
    const int N = mini.n;
    const float CELL = 2 * mini.half / float(N);
    Raster<Color> m(N, CELL, Color(228, 231, 220));
    parallel(N, [&](int j) {
        for (int i = 0; i < N; i++) {
            vec2 p = m.centre(i, j);
            const Ground& gr = grounds[mini.half > TOWN_HALF ? SHEET_WIDE : SHEET_TOWN];
            uint8_t c = gr.cls[gr.use.near(p) * 2] & 127;
            vec3 n = ter.normal(p);
            float sh = clampv(.94f + .5f * (-n.x + n.z) * .7f, .7f, 1.12f);
            Color k = c == G_FOREST ? Color(190, 210, 172)
                      : c == G_LAWN ? Color(206, 226, 184)
                      : c == G_BANK ? Color(196, 216, 196)
                                    : Color(230, 232, 220);
            m.at(i, j) = k.scale(sh);
        }
    });
    if (!town.outer.empty()) m.fill(town, [](Color& c, int, int) { c = mix(c, Color(236, 230, 220), .75f); });
    for (auto& s : streams)
        for (size_t i = 0; i + 1 < s.p.size(); i++)
            m.stroke(s.p[i], s.p[i + 1], s.river ? 16 : 4,
                     [](Color& c, float, float, int, int) { c = Color(142, 186, 212); });
    for (auto& b : buildings) {
        Poly p;
        p.outer = b.fp;
        m.fill(p, [&](Color& c, int, int) {
            c = b.landmark ? Color(196, 84, 60) : b.real ? Color(172, 150, 136) : Color(200, 186, 174);
        });
    }
    for (int pass = 0; pass < 2; pass++)
        for (auto& r : roads) {
            if (r.cls > RC::Track) continue;
            float w = r.cls == RC::Track ? 2.4f : r.cls <= RC::Secondary ? 8.f : r.cls <= RC::Tertiary ? 6.5f : 4.6f;
            Color c = r.cls == RC::Track       ? Color(206, 190, 160)
                      : r.cls == RC::Primary   ? Color(240, 176, 110)
                      : r.cls == RC::Secondary ? Color(248, 214, 134)
                                               : Color(255, 255, 255);
            if (!pass) {
                if (r.cls == RC::Track) continue;
                w += 2.2f;
                c = Color(176, 168, 156);
            }
            for (size_t i = 0; i + 1 < r.v.size(); i++)
                m.stroke(rv[size_t(r.v[i])].p, rv[size_t(r.v[i + 1])].p, w,
                         [&](Color& k, float, float, int, int) { k = c; });
        }
    std::vector<uint8_t>& miniRGBA = mini.rgba;
    miniRGBA.resize(size_t(N) * N * 4);
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            size_t q = (size_t(j) * N + size_t(i)) * 4;
            Color c = m.at(i, j);
            const bool shown = in(m.centre(i, j));
            miniRGBA[q] = c.r;
            miniRGBA[q + 1] = c.g;
            miniRGBA[q + 2] = c.b;
            miniRGBA[q + 3] = shown ? 255 : 0;
        }
}

static void put(MeshList& to, Mesh& m, Range& r) {
    r.count = uint32_t(m.i.size());
    r.first = to.add(m);
}
void World::packSurfaces() {
    if (cSurf.empty()) return;
    for (size_t c = 0; c < chunks.size(); c++) {
        put(surf, cSurf[c], chunks[c].surf);
        put(surf, cOver[c], chunks[c].over);
    }
    cSurf.clear();
    cOver.clear();
    stats.tris = surf.indices / 3;
}
void World::pack() {
    // ground mesh: shared grid vertices, triangles grouped by chunk, rim cells clipped to the circle
    const int N = Terrain::N;
    std::vector<int> id(size_t(N) * N, -1);
    const int SEG = 1440;
    auto rim = [&](int k) {
        double a = 2 * 3.14159265358979 * (k % SEG) / SEG;
        return vec2(float(std::cos(a) * MODEL_RADIUS), float(std::sin(a) * MODEL_RADIUS));
    };
    auto tvx = [&](vec2 p) {
        vec3 n = ter.normal(p);
        tv.push_back({toWorld(p, ter.at(p)), snorm(n.x), snorm(n.y), snorm(n.z), 0});
        return uint32_t(tv.size() - 1);
    };
    auto gv = [&](int i, int j) {
        int& k = id[size_t(j) * N + size_t(i)];
        if (k < 0) k = int(tvx(ter.pos(i, j)));
        return uint32_t(k);
    };
    std::vector<std::vector<uint32_t>> idx(chunks.size());
    const float R = MODEL_RADIUS, Rin = R * std::cos(PI / SEG);
    // One cell of the grid, or four in one where the ground is laid out more widely.
    auto cell = [&](int i, int j, int step) {
        const float size = Terrain::CELL * float(step);
        const vec2 a = ter.pos(i, j), c = a + vec2(size, size), mid = mix(a, c, .5f);
        const vec2 q[4] = {a, {c.x, a.y}, c, {a.x, c.y}};
        if (length(mid) > R + size * 2) return;
        int in = 0;
        for (vec2 p : q) in += length(p) <= Rin;
        auto& o = idx[size_t(chunkOf(mid))];
        auto lay = [&](const vec2* w, int n) {
            const uint32_t f = tvx(w[0]);
            uint32_t b = tvx(w[1]);
            for (int z = 2; z < n; z++) {
                const uint32_t d = tvx(w[z]);
                o.insert(o.end(), {f, b, d});
                b = d;
            }
        };
        const Terrain::Deck* pit = nullptr;
        for (auto& d : ter.decks)
            if (d.pit && length(mid - d.c) < d.rad + size) pit = &d;
        if (in == 4 && pit) {
            for (const Poly& piece : toPolys(subtract({toPath(Ring(q, q + 4))}, {toPath(pit->r)}))) {
                Ring v;
                std::vector<uint32_t> ix;
                triangulate(piece, v, ix);
                for (size_t k = 0; k + 2 < ix.size(); k += 3) ter.split(v[ix[k]], v[ix[k + 1]], v[ix[k + 2]], lay);
            }
            return;
        }
        if (in == 4) {
            const uint32_t A = gv(i, j), B = gv(i + step, j), C = gv(i + step, j + step), D = gv(i, j + step);
            // beside finer ground its points are taken over, so that no gap opens between the two
            auto fine = [&](int u, int v) { return step > 1 && !ter.isWide(u, v); };
            const bool ab = j > 0 && fine(i, j - 1), bc = i + step < N - 1 && fine(i + step, j),
                       cd = j + step < N - 1 && fine(i, j + step), da = i > 0 && fine(i - 1, j);
            if (ab) {
                const uint32_t m = gv(i + 1, j);
                if (bc) {
                    const uint32_t n = gv(i + 2, j + 1);
                    o.insert(o.end(), {m, B, n, m, n, C, m, C, A});
                } else o.insert(o.end(), {m, B, C, m, C, A});
            } else if (bc) {
                const uint32_t n = gv(i + 2, j + 1);
                o.insert(o.end(), {n, C, A, n, A, B});
            } else o.insert(o.end(), {A, B, C});
            if (cd) {
                const uint32_t m = gv(i + 1, j + 2);
                if (da) {
                    const uint32_t n = gv(i, j + 1);
                    o.insert(o.end(), {m, D, n, m, n, A, m, A, C});
                } else o.insert(o.end(), {m, D, A, m, A, C});
            } else if (da) {
                const uint32_t n = gv(i, j + 1);
                o.insert(o.end(), {n, A, C, n, C, D});
            } else o.insert(o.end(), {A, C, D});
            return;
        }
        std::vector<vec2> p(q, q + 4);
        const int k0 = int(std::floor(std::atan2(mid.y, mid.x) / (2 * PI) * SEG));
        for (int k = k0 - 3; k <= k0 + 3 && !p.empty(); k++) {
            const vec2 e = rim(k + SEG), f = rim(k + 1 + SEG), n = perpL(f - e);
            std::vector<vec2> t;
            for (size_t s = 0; s < p.size(); s++) {
                const vec2 u = p[s], v = p[(s + 1) % p.size()];
                const float du = dot(u - e, n), dv = dot(v - e, n);
                if (du >= 0) t.push_back(u);
                if ((du > 0 && dv < 0) || (du < 0 && dv > 0)) t.push_back(u + (v - u) * (du / (du - dv)));
            }
            p.swap(t);
        }
        for (size_t s = 1; s + 1 < p.size(); s++) ter.split(p[0], p[s], p[s + 1], lay);
    };
    for (int j = 0; j + 1 < N; j += 2)
        for (int i = 0; i + 1 < N; i += 2) {
            if (ter.isWide(i, j)) cell(i, j, 2);
            else
                for (int k = 0; k < 4; k++) cell(i + (k & 1), j + (k >> 1), 1);
        }
    packSurfaces();
    // What reaches into the way of people, and roofs and floors, stays in memory for solid.h.
    kept.assign(chunks.size(), {});
    parallel(int(chunks.size()), [&](int n) {
        const Mesh& m = cAlways[size_t(n)];
        Mesh& o = kept[size_t(n)];
        std::vector<int> number(m.v.size(), -1);
        for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
            if (m.v[m.i[t]].mat == M_LEAF) continue;  // one brushes past those
            const vec3 v[3] = {m.v[m.i[t]].p, m.v[m.i[t + 1]].p, m.v[m.i[t + 2]].p},
                       n3 = cross(v[1] - v[0], v[2] - v[0]);
            const vec2 mid = toMap((v[0] + v[1] + v[2]) / 3);
            const float a = ter.at(mid), b = floorAt(mid), lo = std::min({v[0].y, v[1].y, v[2].y}),
                        hi = std::max({v[0].y, v[1].y, v[2].y}),
                        wide = std::max({length(v[0] - v[1]), length(v[1] - v[2]), length(v[2] - v[0])});
            if (std::fabs(n3.y) <= .2f * length(n3) && (lo > std::max(a, b) + 2.5f + wide || hi < std::min(a, b) - 3))
                continue;
            for (size_t k = 0; k < 3; k++) {
                int& q = number[m.i[t + k]];
                if (q < 0) q = int(o.v.size()), o.v.push_back(m.v[m.i[t + k]]);
                o.i.push_back(uint32_t(q));
            }
        }
        o.v.shrink_to_fit();
        o.i.shrink_to_fit();
    });
    const int RAYS = 720, RINGS = 120;  // of the land beyond the model, see below
    size_t grid = size_t(RAYS) * RINGS * 6, things = 0;
    for (auto& v : idx) grid += v.size();
    for (auto& v : cInst) things += v.size();
    ti.reserve(grid);  // a list that grows step by step needs up to three times its size for a moment
    tv.reserve(tv.size() + size_t(RAYS) * (RINGS + 1));
    inst.reserve(things);
    for (size_t c = 0; c < chunks.size(); c++) {
        Chunk& k = chunks[c];
        k.terrain = {uint32_t(ti.size()), uint32_t(idx[c].size())};
        k.from = k.lo - vec2(7, 7);  // tree crowns
        k.to = k.hi + vec2(7, 7);
        for (const Mesh* q : {&cAlways[c], &cFar[c]})
            for (auto& v : q->v) {
                k.from = {std::min(k.from.x, v.p.x), std::min(k.from.y, -v.p.z)};
                k.to = {std::max(k.to.x, v.p.x), std::max(k.to.y, -v.p.z)};
            }
        ti.insert(ti.end(), idx[c].begin(), idx[c].end());
        const uint32_t clear = cAlways[c].glassLast();
        put(stat, cAlways[c], k.always);
        k.always.count -= clear;
        k.glass = {k.always.first + k.always.count, clear};
        put(stat, cFar[c], k.far);
        put(water, cWater[c], k.water);
        k.used = k.terrain.count > 0;
        if (!k.used) continue;
        stats.chunks++;
        for (uint32_t q : idx[c]) {
            k.zlo = std::min(k.zlo, tv[q].p.y);
            k.zhi = std::max(k.zhi, tv[q].p.y);
        }
        k.zlo -= 3;
        k.zhi += 30;
        for (int b : k.buildings)
            k.zhi = std::max(k.zhi, buildings[size_t(b)].eave() + 34 * (buildings[size_t(b)].landmark ? 1.f : .3f));
    }
    idx = {};
    id = {};
    for (int t2 = 0; t2 < I_COUNT; t2++) {
        auto& v = cInst[size_t(t2)];
        std::stable_sort(v.begin(), v.end(),
                         [](const Inst& a, const Inst& b) { return chunkOf(toMap(a.p)) < chunkOf(toMap(b.p)); });
        uint32_t base2 = uint32_t(inst.size());
        size_t s = 0;
        for (size_t c = 0; c < chunks.size(); c++) {
            size_t e = s;
            while (e < v.size() && chunkOf(toMap(v[e].p)) == int(c)) e++;
            chunks[c].inst[size_t(t2)] = {base2 + uint32_t(s), uint32_t(e - s)};
            s = e;
        }
        inst.insert(inst.end(), v.begin(), v.end());
        v = {};
    }
    // From the end of the grid to the mountains, 36 km away: the same bare relief, in a mesh that gets coarser. So far
    // out the round of the earth counts: what lies at the horizon sinks by some eighty metres.
    horizon.first = uint32_t(ti.size());
    const uint32_t first = uint32_t(tv.size());
    auto sunk = [&](vec2 p) { return land(p) - dot(p, p) / 14.8e6f; };
    for (int j = 0; j <= RINGS; j++)
        for (int k = 0; k < RAYS; k++) {
            const float a = 2 * PI * float(k) / RAYS, r = (R - 8) * std::pow(35500 / R, float(j) / RINGS),
                        e = std::max(12.f, r * .006f);
            const vec2 p = vec2(std::cos(a), std::sin(a)) * r;
            const vec3 n = normalize(
                vec3(sunk(p - vec2(e, 0)) - sunk(p + vec2(e, 0)), 2 * e, sunk(p + vec2(0, e)) - sunk(p - vec2(0, e))));
            tv.push_back({toWorld(p, sunk(p) - (j ? 0.f : 1.5f)), snorm(n.x), snorm(n.y), snorm(n.z), 0});
            if (!j) continue;
            const uint32_t A = first + uint32_t((j - 1) * RAYS + k),
                           B = first + uint32_t((j - 1) * RAYS + (k + 1) % RAYS),
                           C = first + uint32_t(j * RAYS + (k + 1) % RAYS), D = first + uint32_t(j * RAYS + k);
            ti.insert(ti.end(), {A, D, C, A, C, B});
        }
    horizon.count = uint32_t(ti.size()) - horizon.first;
    heights.resize(size_t(N) * N * 2);
    for (size_t k = 0; k < ter.h.size(); k++) {
        int v = clampv(int(ter.h[k] * 150), 0, 65535);
        heights[k * 2] = uint8_t(v & 255);
        heights[k * 2 + 1] = uint8_t(v >> 8);
    }
    stats.tris += (ti.size() + stat.indices + water.indices) / 3;
    cAlways.clear();
    cFar.clear();
    cWater.clear();
}

}  // namespace vv
