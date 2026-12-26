// The official land-use map (data/landuse.geojson) as rasters, cut into fields, gardens and vineyards.
#include "stb_image.h"
#include "world.h"

namespace vv {

static LandUse useOf(const std::string& code) {
    static const std::pair<const char*, LandUse> table[] = {
        // longest match wins
        {"1.1.1", U_TOWN},       {"1.1.2.1", U_HOUSES}, {"1.1.2.2", U_SPARSE},   {"1.2.1.1", U_INDUSTRY},
        {"1.2.1.2", U_INDUSTRY}, {"1.3", U_PUBLIC},     {"1.4", U_BARE},         {"1.5", U_BARE},
        {"1.6", U_BARE},         {"1.7", U_BARE},       {"1.8", U_GREEN},        {"2.1", U_CROPS},
        {"2.2.1", U_VINES},      {"2.2.2", U_ORCHARD},  {"2.2.3", U_OLIVES},     {"2.2.2.3", U_ORCHARD_ROWS},
        {"2.3", U_CROPS},        {"2.4", U_GREENHOUSE}, {"3.", U_PASTURE},       {"4.", U_FARMED_TREES},
        {"5.1.1.3", U_OAKS},     {"5.1.1.4", U_OAKS},   {"5.1.1.6", U_EUCALYPT}, {"5.1.1.7", U_ACACIA},
        {"5.1.1.8", U_MIXED},    {"5.1.2", U_PINES},    {"6.", U_SCRUB},         {"9.", U_WATER}};
    LandUse u = U_NONE;
    size_t best = 0;
    for (auto& t : table)
        if (std::strlen(t.first) > best && !code.compare(0, std::strlen(t.first), t.first)) {
            best = std::strlen(t.first);
            u = t.second;
        }
    return u;
}

// What grows in one parcel. r is a random number that belongs to the parcel.
static GroundClass typeOf(LandUse u, float r) {
    struct Share {
        GroundClass g;
        float to;
    };
    auto pick = [&](std::initializer_list<Share> s) {
        for (auto& q : s)
            if (r < q.to) return q.g;
        return (s.end() - 1)->g;
    };
    switch (u) {
        case U_TOWN:
            return pick(
                {{G_PAVED, .4f}, {G_LAWN, .62f}, {G_GRAVEL, .72f}, {G_DRY, .82f}, {G_SOIL, .9f}, {G_MEADOW, 1}});
        case U_HOUSES:
            return pick(
                {{G_LAWN, .3f}, {G_MEADOW, .5f}, {G_DRY, .64f}, {G_SOIL, .76f}, {G_CROP, .88f}, {G_ORCHARD, 1}});
        case U_SPARSE:
            return pick({{G_LAWN, .18f},
                         {G_MEADOW, .46f},
                         {G_DRY, .6f},
                         {G_SOIL, .7f},
                         {G_CROP, .82f},
                         {G_VINE, .9f},
                         {G_ORCHARD, 1}});
        case U_INDUSTRY: return pick({{G_PAVED, .6f}, {G_GRAVEL, .84f}, {G_DRY, 1}});
        case U_PUBLIC: return pick({{G_LAWN, .45f}, {G_PAVED, .8f}, {G_DRY, 1}});
        case U_BARE: return pick({{G_DRY, .4f}, {G_GRAVEL, .75f}, {G_SOIL, 1}});
        case U_GREEN: return G_LAWN;
        case U_CROPS:
            return pick({{G_MAIZE, .33f},
                         {G_CROP, .42f},
                         {G_SOIL, .5f},
                         {G_STUBBLE, .64f},
                         {G_MEADOW, .82f},
                         {G_DRY, .93f},
                         {G_VINE, 1}});
        case U_PASTURE: return pick({{G_MEADOW, .75f}, {G_DRY, 1}});
        case U_VINES: return G_VINE;
        case U_ORCHARD:
        case U_ORCHARD_ROWS:
        case U_OLIVES: return G_ORCHARD;
        case U_GREENHOUSE: return G_SOIL;
        case U_OAKS:
        case U_EUCALYPT:
        case U_ACACIA:
        case U_MIXED:
        case U_PINES: return G_FOREST;
        case U_SCRUB: return G_SCRUB;
        case U_WATER: return G_BANK;
        default: return G_MEADOW;
    }
}
static float parcelSide(LandUse u) {  // usual length of a parcel in metres, 0 for uses that are not divided
    switch (u) {
        case U_TOWN: return 20;
        case U_HOUSES: return 26;
        case U_SPARSE: return 34;
        case U_INDUSTRY:
        case U_PUBLIC:
        case U_BARE: return 45;
        case U_CROPS: return 92;
        case U_PASTURE: return 130;
        case U_VINES:
        case U_ORCHARD:
        case U_ORCHARD_ROWS:
        case U_OLIVES: return 240;
        default: return 0;
    }
}

namespace {
struct Cut {
    vec2 u;
    float t;
    int a, b;  // where to go on either side: another cut, or ~index of a field
};
struct Divider {
    std::vector<Field>& fields;
    std::vector<Cut> cuts;
    LandUse use;
    int patch;
    Rng g;
    float side;
    int divide(vec2 c, vec2 u, float hu, float hv) {
        if (hv > hu) {
            std::swap(hu, hv);
            u = perpL(u);
        }
        if (side <= 0 || 2 * hu < side * g.range(.75f, 1.35f) || cuts.size() > 4000) {
            float r = g.f();
            fields.push_back({c, u, hu, hv, patch, typeOf(use, r), g.f()});
            return ~int(fields.size() - 1);
        }
        const float t = g.range(-.26f, .26f) * hu;
        const int k = int(cuts.size());
        cuts.push_back({u, dot(c, u) + t, 0, 0});
        int a = divide(c + u * ((t - hu) / 2), u, (t + hu) / 2, hv),
            b = divide(c + u * ((t + hu) / 2), u, (hu - t) / 2, hv);
        cuts[size_t(k)].a = a;
        cuts[size_t(k)].b = b;
        return k;
    }
};
}  // namespace

// Fills the maps use and field; field stays 0 along the banks and paths between fields.
void World::divideLand() {
    for (auto& f : landuse)
        if (f.shape == GeoFeature::Area) {
            LandPatch q;
            q.use = useOf(f.get("code"));
            for (size_t k = 0; k < f.rings.size(); k++) {
                Ring r;
                for (auto& a : f.rings[k]) r.push_back(proj.toMap(a.second, a.first));
                if (r.size() < 3) continue;
                if (k) q.p.holes.push_back(r);
                else q.p.outer = r;
            }
            if (q.p.outer.empty()) continue;
            q.box = orientedBox(q.p.outer);
            patches.push_back(q);
        }
    for (size_t k = 0; k < patches.size(); k++) {
        LandPatch& q = patches[k];
        Divider d{fields, {}, q.use, int(k), Rng(mix64(k * 7919 + 5)), parcelSide(q.use)};
        const int root = d.divide(q.box.c, q.box.u, q.box.hu + 6, q.box.hv + 6);
        const float bank = q.use == U_CROPS ? 1.5f : q.use == U_SPARSE || q.use == U_HOUSES ? .7f : 0;
        for (Ground& g : grounds)
            g.use.fill(q.p, [&](uint8_t& c, int i, int j) {
                c = q.use;
                vec2 p = g.use.centre(i, j);
                // field boundaries are never quite straight
                p += vec2(vnoise(p.x / 38, p.y / 38, 71) - .5f, vnoise(p.x / 38, p.y / 38, 72) - .5f) *
                     std::min(9.f, d.side * .12f);
                int n = root;
                float edge = 1e9f;
                while (n >= 0) {
                    const Cut& s = d.cuts[size_t(n)];
                    float o = dot(p, s.u) - s.t;
                    edge = std::min(edge, std::fabs(o));
                    n = o < 0 ? s.a : s.b;
                }
                g.field.at(i, j) = edge < (bank > 0 ? std::max(bank, g.use.cell * .55f) : 0.f) ? 0u : uint32_t(~n + 1);
            });
    }
}

// Beyond the official map there are no houses and no trees, only the lie of the land in its colours: as OpenStreetMap
// has it, and where nobody has drawn anything there, as such land usually looks.
namespace {
struct Look {
    Color c;
    int wood;  // how much of it lies under trees, 0 to 255
};
}  // namespace
void World::farLand() {
    static const std::array<Look, U_WATER + 1> LOOK = [] {
        std::array<Look, U_WATER + 1> l;
        l.fill({Color(112, 118, 74), 40});
        l[U_TOWN] = {Color(134, 132, 112), 0}, l[U_HOUSES] = {Color(114, 120, 80), 60};
        l[U_SPARSE] = {Color(106, 116, 70), 80}, l[U_INDUSTRY] = {Color(146, 144, 134), 0};
        l[U_PUBLIC] = {Color(120, 124, 92), 40}, l[U_BARE] = {Color(144, 132, 104), 0};
        l[U_GREEN] = {Color(98, 116, 62), 40}, l[U_CROPS] = {Color(112, 122, 64), 0};
        l[U_PASTURE] = {Color(122, 126, 74), 0}, l[U_VINES] = {Color(104, 116, 62), 0};
        l[U_ORCHARD] = l[U_ORCHARD_ROWS] = {Color(98, 110, 60), 110}, l[U_OLIVES] = {Color(112, 116, 82), 110};
        l[U_GREENHOUSE] = {Color(170, 172, 168), 0}, l[U_FARMED_TREES] = {Color(88, 102, 56), 150};
        l[U_OAKS] = {Color(76, 94, 46), 255}, l[U_EUCALYPT] = {Color(82, 96, 66), 255};
        l[U_ACACIA] = {Color(90, 104, 50), 255}, l[U_MIXED] = {Color(76, 92, 48), 255};
        l[U_PINES] = {Color(62, 78, 44), 255}, l[U_SCRUB] = {Color(112, 108, 68), 60};
        l[U_WATER] = {Color(62, 76, 78), 0};
        return l;
    }();
    static const Look ROCK{Color(134, 128, 112), 0}, ROAD{Color(120, 118, 112), 0};
    static const std::array<LandUse, 9> DRAWN = {U_NONE,  U_MIXED, U_SCRUB,  U_NONE,    U_PASTURE,
                                                 U_CROPS, U_VINES, U_HOUSES, U_INDUSTRY};  // numbers of the pictures
    Raster<uint8_t> mapped(FAR_N, FAR_CELL[0], U_NONE);
    for (auto& q : patches) mapped.fill(q.p, [&](uint8_t& c, int, int) { c = q.use; });
    for (size_t k = 0; k < 2; k++) {
        int w = 0, h = 0, n = 0;
        stbi_uc* px = farCover[k].empty() ? nullptr
                                          : stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(farCover[k].data()),
                                                                  int(farCover[k].size()), &w, &h, &n, 1);
        const float cell = FAR_CELL[k], half = cell * FAR_N / 2;
        farRGBA[k].resize(size_t(FAR_N) * FAR_N * 4);
        // Fields differ from one to the next, and among houses there are roofs and walls.
        auto divided = [&](vec2 p, LandUse use) -> Look {
            const float a = vnoise(p.x / 610, p.y / 610, 61), b = vnoise(p.x / 230, p.y / 230, 62);
            const vec2 q(p.x * .92f + p.y * .39f + 30 * b, p.y * .92f - p.x * .39f + 30 * a);
            auto draw = [](float x, float y) {
                return int(mix64((uint64_t(uint32_t(int(std::floor(x)))) << 32) ^ uint32_t(int(std::floor(y)))) & 255);
            };
            if (k && use != U_CROPS)
                return {use == U_TOWN     ? Color(150, 134, 116)
                        : use == U_HOUSES ? Color(134, 126, 90)
                                          : Color(120, 122, 74),
                        30};
            if (use == U_HOUSES || use == U_SPARSE || use == U_TOWN) {
                const int x = draw(p.x / std::max(15.6f, cell) + 7, p.y / std::max(15.6f, cell));
                if (x < (use == U_TOWN ? 120 : use == U_HOUSES ? 72 : 26))
                    return x % 3 ? Look{Color(172, 116, 92), 0} : Look{Color(188, 182, 170), 0};
            }
            const int x = draw(q.x / 96, q.y / 62);
            return x < 74    ? Look{Color(104, 124, 58), 0}
                   : x < 118 ? Look{Color(80, 110, 56), 0}
                   : x < 152 ? Look{Color(126, 128, 74), 0}
                   : x < 178 ? Look{Color(146, 122, 92), 0}
                   : x < 202 ? Look{Color(172, 156, 112), 0}
                   : x < 230 ? LOOK[U_VINES]
                             : Look{Color(84, 100, 50), 170};
        };
        // Unmapped land, in patches of some hundred metres: woods where it is steep, fields and scattered houses on
        // the flat, heath on the heights.
        auto usual = [&](vec2 p) -> Look {
            const float e = std::max(60.f, cell), z = seenFromSpace(p);
            if (z < 1.5f) return LOOK[U_WATER];
            const float steep = length(vec2(seenFromSpace(p + vec2(e, 0)) - seenFromSpace(p - vec2(e, 0)),
                                            seenFromSpace(p + vec2(0, e)) - seenFromSpace(p - vec2(0, e)))) /
                                (2 * e),
                        a = vnoise(p.x / 610, p.y / 610, 61), b = vnoise(p.x / 230, p.y / 230, 62);
            if (z > 520 + 260 * a) return LOOK[U_SCRUB];
            if (steep * 2.6f + .55f * a + .4f * b + z / 1500 > .78f) return LOOK[b > .6f ? U_EUCALYPT : U_MIXED];
            const float homes = vnoise(p.x / 340, p.y / 340, 63) - steep;
            return divided(p, homes > .62f ? U_HOUSES : homes > .46f ? U_SPARSE : U_CROPS);
        };
        parallel(FAR_N, [&](int j) {
            for (int i = 0; i < FAR_N; i++) {
                const vec2 p((float(i) + .5f) * cell - half, (float(j) + .5f) * cell - half);
                const size_t at = (size_t(j) * FAR_N + size_t(i)) * 4;
                // the two maps meet in a line that wanders
                const uint8_t own = std::max(std::fabs(p.x), std::fabs(p.y)) <
                                            2930 - 480 * vnoise(p.x / 260, p.y / 260, 64)
                                        ? mapped.get(p, U_NONE)
                                        : U_NONE,
                              drawn =
                                  px && w == h && w % FAR_N == 0
                                      ? px[size_t((FAR_N - 1 - j) * (w / FAR_N)) * size_t(w) + size_t(i * (w / FAR_N))]
                                      : 0;
                Look l;
                if (own == U_CROPS || own == U_HOUSES || own == U_SPARSE || own == U_TOWN) l = divided(p, LandUse(own));
                else if (own) l = LOOK[own];
                else if (drawn == 9) l = LOOK[U_WATER];
                else if (drawn == 10) l = ROAD;
                else if (drawn == 3) l = ROCK;
                else if (drawn == 5 || drawn == 7) l = divided(p, drawn == 5 ? U_CROPS : U_HOUSES);
                else if (drawn && drawn < DRAWN.size()) l = LOOK[DRAWN[drawn]];
                else l = usual(p);
                const float grain = k ? 1100.f : 140.f, s = .84f + .32f * fbm(p.x / grain, p.y / grain, 3, 57);
                const Color c = l.c.scale(l.c.r == 62 && l.c.g == 76 ? 1.f : s);
                uint8_t* o = &farRGBA[k][at];
                o[0] = c.r, o[1] = c.g, o[2] = c.b, o[3] = uint8_t(l.wood);
            }
        });
        stbi_image_free(px);
        farCover[k] = {};
    }
}

}  // namespace vv
