// Corrections for the blocks around the library, judged by eye from aerial and street-level photographs: buildings that
// neither OpenStreetMap nor the machine-traced outlines have, and the floors and roofs of those that they do have.
// Positions are metres east and north of the library and good to about 3 m.
#include "world.h"

namespace vv {

namespace {
struct Missing {
    BK kind;
    int levels;
    RK roof;
    Ring r;
};
struct Known {
    vec2 c;  // near the middle of the building
    BK kind;
    int levels;
    RK roof;
    bool shops;
};
}  // namespace

void World::centreBlocks() {
    const std::vector<Missing> missing = {
        // Rua 25 de Abril, west side
        {BK::Row, 3, RK::Hip, {{-57.4f, 92}, {-61.2f, 79.2f}, {-75.2f, 84.7f}, {-70.6f, 97.1f}}},
        {BK::Row, 2, RK::Hip, {{-61.2f, 79.2f}, {-63.8f, 69.5f}, {-78.6f, 75.8f}, {-75.2f, 84.7f}}},
        {BK::Row, 2, RK::Hip, {{-63.8f, 69.5f}, {-69.4f, 56.2f}, {-83, 62.5f}, {-78.6f, 75.8f}}},
        {BK::Row, 2, RK::Hip, {{-69.4f, 56.2f}, {-75.7f, 45.1f}, {-90.6f, 54.1f}, {-83, 62.5f}}},
        {BK::Row, 2, RK::Hip, {{-75.7f, 45.1f}, {-83.4f, 24.6f}, {-103.9f, 34.3f}, {-95, 51.5f}}},
        // Rua Primeiro de Maio, the long block with cafes
        {BK::Apartment, 3, RK::Hip, {{-107.5f, 14}, {-54.1f, -13.4f}, {-61.2f, -27.2f}, {-114.6f, .2f}}},
        // Praca da Republica and Rua Maria do Ceu Vilhena da Cunha
        {BK::Row, 2, RK::Flat, {{78.3f, 83.2f}, {85.4f, 80.5f}, {81.7f, 69.8f}, {74.9f, 72.4f}}},
        {BK::Apartment, 2, RK::Flat, {{86.8f, 77.8f}, {103.5f, 71.4f}, {98.8f, 57}, {80.9f, 64.7f}}},
        {BK::Apartment, 2, RK::Flat, {{105.6f, 71}, {125.7f, 63.4f}, {121, 49.4f}, {100.5f, 57}}},
        {BK::Row, 2, RK::Hip, {{75, 67.7f}, {99.6f, 47.2f}, {94.6f, 41.2f}, {70, 61.7f}}},
        {BK::Row, 1, RK::Hip, {{71.5f, 56.6f}, {106.5f, 34.6f}, {102.9f, 29}, {67.9f, 51}}},
        // the avenue opposite the town hall
        {BK::Row, 2, RK::Hip, {{20.1f, -52.5f}, {37.1f, -60.1f}, {34.3f, -67.8f}, {14.2f, -62}}},
        {BK::Shed, 1, RK::Flat, {{45.6f, -47.2f}, {55.8f, -47.8f}, {52, -60.5f}, {41.8f, -58}}},
        {BK::Apartment, 2, RK::Flat, {{9.9f, -68.5f}, {21.8f, -72.1f}, {17.4f, -95}, {5, -92.5f}}},
        // south of the parish church and Rua Joao Paulo II
        {BK::Apartment, 2, RK::Flat, {{-53.4f, -179.7f}, {-44.7f, -176.8f}, {-34, -225.6f}, {-47.6f, -229}}},
        {BK::Apartment, 4, RK::Flat, {{-81.4f, -159.1f}, {-67.5f, -167.8f}, {-106.7f, -198}, {-118.3f, -183.5f}}},
        // Praca da Republica, north-west and north-east sides
        {BK::Apartment, 4, RK::Hip, {{23.5f, 212}, {38, 202.6f}, {21, 176.5f}, {7.6f, 193.4f}}},
        {BK::Row, 2, RK::Hip, {{27.5f, 214.8f}, {40, 204.9f}, {64.4f, 238}, {51.6f, 247.6f}}},
        {BK::Row, 2, RK::Hip, {{51.6f, 247.6f}, {64.4f, 238}, {82.7f, 269.4f}, {66.7f, 275.2f}}},
        {BK::Row, 2, RK::Hip, {{119.8f, 228.7f}, {137.2f, 222}, {130.8f, 202}, {113.4f, 206.9f}}},
        {BK::Apartment, 3, RK::Flat, {{113.4f, 204.9f}, {143.9f, 193.3f}, {140.4f, 180}, {109, 190.4f}}},
        // Travessa dos Bombeiros and Rua dos Bombeiros, west side
        {BK::Apartment, 3, RK::Flat, {{-114.8f, 195.3f}, {-98.3f, 189.5f}, {-104.7f, 141.6f}, {-119.2f, 141.6f}}},
        {BK::Apartment, 3, RK::Flat, {{-206, 33}, {-224, -4.7f}, {-248.7f, -6.2f}, {-227.8f, 32.2f}}},
        {BK::Apartment, 2, RK::Flat, {{-224, -4.7f}, {-235.6f, -27.9f}, {-256.8f, -27.9f}, {-248.7f, -6.2f}}},
        {BK::Apartment, 2, RK::Flat, {{-235.6f, -27.9f}, {-243.5f, -51.2f}, {-263.8f, -48.3f}, {-256.8f, -27.9f}}},
        {BK::Apartment, 2, RK::Flat, {{-243.5f, -51.2f}, {-247.2f, -68.6f}, {-266.7f, -65.7f}, {-263.8f, -48.3f}}},
        {BK::Apartment, 3, RK::Flat, {{-247.2f, -68.6f}, {-248.7f, -94.8f}, {-269.6f, -94.8f}, {-266.7f, -65.7f}}},
    };
    static const Known known[] = {
        {{131, 43}, BK::Apartment, 4, RK::Flat, true},
        {{153, 36}, BK::Apartment, 4, RK::Flat, true},
        {{144, 80}, BK::Apartment, 4, RK::Flat, true},
        {{175, 79}, BK::Apartment, 2, RK::Flat, false},
        {{70, 19}, BK::Row, 2, RK::Hip, true},
        {{88, 10}, BK::House, 1, RK::Flat, false},
        {{28, -50}, BK::Row, 2, RK::Hip, true},
        {{65, -22}, BK::House, 2, RK::Hip, false},
        {{-135, -145}, BK::Apartment, 3, RK::Flat, true},
        {{-114, -136}, BK::Apartment, 3, RK::Flat, true},
        {{-104, -160}, BK::Apartment, 4, RK::Hip, true},
        {{-79, -122}, BK::Apartment, 4, RK::Hip, true},
        {{-75, -214}, BK::Apartment, 3, RK::Flat, true},
        {{-147, -82}, BK::Apartment, 2, RK::Hip, true},
        {{86, 96}, BK::Row, 2, RK::Hip, true},
        {{16, 245}, BK::Apartment, 2, RK::Flat, true},
        {{0, 175}, BK::Row, 2, RK::Flat, true},
        {{-154, 18}, BK::Apartment, 5, RK::Flat, true},
        {{-174, -7}, BK::Apartment, 5, RK::Flat, true},
        {{59, -103}, BK::Apartment, 5, RK::Flat, true},
    };
    for (auto& k : known) {
        Building* best = nullptr;
        float d = 20;  // metres; 0 when the point is inside the outline
        for (auto& b : buildings) {
            if (b.landmark) continue;
            float q = inside(b.fp, k.c) ? 0.f : length(b.c - k.c);
            if (q < d) {
                d = q;
                best = &b;
            }
        }
        if (!best) continue;
        best->kind = k.kind;
        best->levels = k.levels;
        best->levelH = 2.95f;
        best->roof = k.roof;
        best->flags = uint16_t(k.shops ? best->flags | BF_SHOPS : best->flags & ~BF_SHOPS);
    }
    const size_t n = buildings.size();
    for (size_t i = 0; i < missing.size(); i++) {
        Paths p = {toPath(missing[i].r)};
        vec2 c = centroid(missing[i].r);
        for (size_t k = 0; k < n; k++)
            if (length(buildings[k].c - c) < buildings[k].rad + 45)
                p = subtract(p, inflate({toPath(buildings[k].fp)}, .4f, true));
        Ring best;
        for (auto& q : toPolys(p))
            if (best.empty() || areaOf(q.outer) > areaOf(best)) best = q.outer;
        if (best.size() < 3 || areaOf(best) < 40) continue;
        Building b;
        b.fp = squareUp(best);
        b.real = false;
        b.kind = missing[i].kind;
        b.levels = missing[i].levels;
        b.levelH = 2.95f;
        b.roof = missing[i].roof;
        if (b.kind != BK::Shed) b.flags = uint16_t(b.flags | BF_SHOPS);
        b.id = -920000 - int64_t(i);
        b.seed = mix64(uint64_t(i) * 104729 + 17);
        b.c = centroid(b.fp);
        for (vec2 q : b.fp) b.rad = std::max(b.rad, length(q - b.c));
        buildings.push_back(b);
    }
}

}  // namespace vv
