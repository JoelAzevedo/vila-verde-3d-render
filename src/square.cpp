// Praca do Municipio: the raised paved ground between library, town hall and avenue with its beds, walls, lamps and
// sculptures. Positions come from data/traced.geojson (kinds "planting", "inlay" and "lowwall"), heights and shapes
// were judged by eye from street-level pictures of 2024 and 2026.
#include "carve.h"
#include "facade.h"
#include "figures.h"
#include "models.h"
#include "text.h"

namespace vv {

static const vec2 EAST = normalize(vec2(.957f, -.29f)), SOUTH = normalize(vec2(-.29f, -.957f));  // the town's grid
static const vec2 KERB(8.75f, -40);  // on the western kerb of the avenue, which runs along SOUTH
static const float LIFT = .13f;      // the slabs lie as high as a kerb
// the edge towards the lower streets in the west, held by a wall
static const Ring WEST = {{-31, 7.5f},      {-35.1f, 5.2f},   {-36, 0},         {-38.5f, -8},
                          {-39.75f, -11},   {-42, -15.5f},    {-43.5f, -18},    {-36.6f, -21.9f},
                          {-28.2f, -24.1f}, {-32.5f, -36.1f}, {-35.5f, -43.5f}, {-37.2f, -48.4f}};
// where the slabs meet the setts of the square in the north, on one level
static const Ring NORTH = {{-28.2f, 12.7f}, {-20.7f, 12},   {-19.2f, 15.5f},
                           {-9.8f, 12.6f},  {-8.6f, 15.2f}, {15.6f, 7.9f}};
static const vec2 LAMPS[] = {{13.3f, -21.8f}, {6.7f, -43.6f}, {.9f, -62.4f}, {-4.4f, -79.4f}, {-9.9f, -97.5f}};

static vec3 onUnit(Rng& g) {
    const float z = g.range(-1, 1), a = g.f() * 2 * PI, q = std::sqrt(1 - z * z);
    return {q * std::cos(a), z, q * std::sin(a)};
}
static float along(const Ring& r, vec2 p) {  // distance to an open line
    float d = 1e9f;
    for (size_t i = 0; i + 1 < r.size(); i++) d = std::min(d, distToSegment(p, r[i], r[i + 1]));
    return d;
}

// ---------------------------------------------------------------- the ground
float World::platform(vec2 p) const {
    const vec2 q = p - KERB;
    const float x = clampv((dot(q, SOUTH) + 60) / 5, 0.f, float(avenue.size()) - 1.001f);
    const size_t i = size_t(x);
    return lerp(avenue[i], avenue[i + 1], x - float(i)) - .009f * std::max(0.f, -dot(q, EAST));
}
float World::floorAt(vec2 p) const {
    if (!avenue.empty() && length(p - vec2(-14, -46)) < 78 && inside(plaza, p)) return platform(p) + LIFT;
    if (const Terrain::Deck* d = ter.deckAt(p)) return d->z + .03f;
    return ter.at(p);
}
// Pavements that are held by walls above the street, and stairwells let into the ground ("terrace" and "pit" in
// data/traced.geojson). `level` is their height above the sea.
void World::raiseDrawn() {
    for (const char* kind : {"pit", "terrace"})  // a stairwell may be inside a terrace, so it comes first
        for (auto& d : drawn) {
            if (d.kind != kind || d.r.size() < 3) continue;
            Terrain::Deck k{d.r, d.c, .1f, d.f->num("level", ter.at(d.c)), d.kind == "pit", true};
            makeCCW(k.r);
            for (vec2 p : k.r) k.rad = std::max(k.rad, length(p - k.c) + .1f);
            ter.decks.push_back(k);
            if (k.pit) continue;
            for (int j = 0; j < Terrain::N; j++)
                for (int i = 0; i < Terrain::N; i++)
                    if (const vec2 p = ter.pos(i, j); length(p - k.c) < k.rad && inside(k.r, p))
                        ter.H(i, j) = std::min(ter.H(i, j), k.z - .03f);
        }
}
void World::raisePlaza() {
    plaza = {{23.9f, 5},        {10.1f, -40},      {-10.3f, -102},   {-12.4f, -106.5f}, {-19, -104.8f},
             {-22.2f, -103.8f}, {-21.3f, -100.7f}, {-49.6f, -92.1f}, {-53.7f, -84.7f},  {-47.7f, -64.8f},
             {-46.9f, -62.1f},  {-41.8f, -63.7f},  {-37.3f, -48.6f}};
    for (size_t i = WEST.size(); i-- > 0;) plaza.push_back(WEST[i]);
    plaza.insert(plaza.end(), NORTH.begin(), NORTH.end());
    makeCCW(plaza);
    avenue.clear();
    for (int k = 0; k <= 36; k++) avenue.push_back(ter.at(KERB + SOUTH * (float(k) * 5 - 60) + EAST * 2.f));
    for (int it = 0; it < 3; it++)
        for (size_t i = 1; i + 1 < avenue.size(); i++) avenue[i] = (avenue[i - 1] + 2 * avenue[i] + avenue[i + 1]) / 4;
    for (int j = 0; j < Terrain::N; j++)
        for (int i = 0; i < Terrain::N; i++) {
            const vec2 p = ter.pos(i, j);
            if (length(p - vec2(-14, -46)) > 95) continue;
            const float d = distToRing(plaza, p), w = along(WEST, p), n = along(NORTH, p),
                        z = platform(p) + (LIFT - .02f) * (1 - smoothst(3.6f, 9, n));
            float& h = ter.H(i, j);
            if (inside(plaza, p)) h = w < 7.2f ? std::min(h, z - .1f) : z;
            else if (d < 9 && w > d + .5f) h = lerp(z, h, smoothst(0, 9, d));
        }
}
// The ground as it would be if the square went on beyond its edge: what lies on it is draped over this.
Terrain World::deck() const {
    Terrain t = ter;
    for (int j = 0; j < Terrain::N; j++)
        for (int i = 0; i < Terrain::N; i++) {
            const vec2 p = ter.pos(i, j);
            if (length(p - vec2(-14, -46)) > 95 || (!inside(plaza, p) && distToRing(plaza, p) > 7.5f)) continue;
            t.H(i, j) = platform(p);
            t.nrm[size_t(j) * Terrain::N + size_t(i)] = {0, 1, 0};
        }
    return t;
}
void World::layDeck(const Terrain& t, const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift) const {
    perChunk(intersect(p, circle), [&](int k, const Polys& v) {
        for (auto& q : v) t.drape(q, out[size_t(k)], m, c, lift);
    });
}
void World::pavePlaza(const Paths& ground) {
    const Terrain t = deck();
    layDeck(t, ground, cSurf, M_GRANITE, SLABS, LIFT);
    struct Look {
        Mat m;
        Color c;
        float lift;
    };
    static const std::map<std::string, Look> LOOK = {
        {"dark", {M_SETT, Color(118, 122, 122), .012f}},      {"ochre", {M_SETT, Color(196, 172, 128), .014f}},
        {"white", {M_CONCRETE, Color(252, 251, 247), .012f}}, {"slot", {M_PLAIN, Color(62, 64, 66), .008f}},
        {"soil", {M_SOIL, Color(176, 146, 118), .02f}},       {"buff", {M_GRAVEL, Color(238, 204, 180), .03f}},
        {"cubes", {M_CUBES, Color(184, 180, 175), .006f}}};
    const Paths all = unite(ground, intersect(intersect(pWalk, {toPath(plaza)}), circle));  // with its outer pavements
    for (auto& d : drawn) {
        if (d.kind != "inlay") continue;
        auto l = LOOK.find(d.f->get("look"));
        if (l == LOOK.end()) continue;
        const Paths p =
            d.f->shape == GeoFeature::Area ? Paths{toPath(d.r)} : ribbon({d.r}, d.f->num("width", .5f) / 2, false);
        layDeck(t, intersect(p, all), cOver, l->second.m, l->second.c, LIFT + l->second.lift);
    }
    // the parterre lies on pale gravel
    layDeck(t, {toPath(rectRing({-16.8f, -47.6f}, EAST, 5.2f, 5.6f))}, cOver, M_GRAVEL, Color(240, 206, 184),
            LIFT + .024f);
}

// ---------------------------------------------------------------- plants
struct Plant {
    Color box;    // the clipped mass
    int leaf;     // tint of its leaves, see the leaf shader
    float loose;  // how far twigs stand out
    int bloom = -1;
};
static const Plant& plantOf(const std::string& n) {
    static const std::map<std::string, Plant> P = {
        {"green", {Color(128, 160, 98), 15, .05f}},    {"gold", {Color(214, 206, 92), 1, .06f}},
        {"brown", {Color(150, 132, 98), 10, .05f}},    {"red", {Color(150, 74, 66), 0, .06f}},
        {"orange", {Color(188, 128, 78), 2, .08f}},    {"sage", {Color(150, 164, 134), 3, .12f}},
        {"yellow", {Color(150, 164, 90), 15, .1f, 4}}, {"poppy", {Color(106, 132, 76), 15, .12f, 5}}};
    auto i = P.find(n);
    return i == P.end() ? P.at("green") : i->second;
}
void twig(Mesh& m, Rng& g, vec3 p, vec3 out, float size, int tint, float open) {
    const vec3 a = normalize(out * .8f + onUnit(g) * .75f), x = normalize(cross(a, onUnit(g))) * (size * .5f);
    const vec3 n = normalize(out + vec3(0, .5f, 0));
    const Color c(int(g.range(170, 255) * open), int(g.range(90, 165)), tint * 16, LF_SHRUB);
    const uint32_t k = m.vert(p - x, n, M_LEAF, 0, 0, c);
    m.vert(p + x, n, M_LEAF, 1, 0, c);
    m.vert(p + x + a * size, n, M_LEAF, 1, 1, c);
    m.vert(p - x + a * size, n, M_LEAF, 0, 1, c);
    m.tri(k, k + 1, k + 2);
    m.tri(k, k + 2, k + 3);
}
// A clipped hedge from a to b, standing on z(p).
template <class Z>
static void hedge(Mesh& m, Rng& g, vec2 a, vec2 b, float half, float h, const Plant& t, Z z, float twigs = 130) {
    const float L = length(b - a);
    const vec2 d = normalize(b - a), n = perpL(d);
    const int K = std::max(1, int(std::ceil(L / 2.5f)));
    const float r = std::min(.09f, h * .25f);  // rounded shoulders
    for (int k = 0; k < K; k++) {
        const vec2 p = a + d * (L * float(k) / float(K)), q = a + d * (L * float(k + 1) / float(K));
        const float zp = z(p), zq = z(q), l = length(q - p), u = L * float(k) / float(K);
        for (int s = -1; s <= 1; s += 2) {
            const vec2 o = n * (half * float(s)), i = n * ((half - r) * float(s));
            const vec2 e = s > 0 ? q : p, f = s > 0 ? p : q;
            const float ze = s > 0 ? zq : zp, zf = s > 0 ? zp : zq;
            const vec3 N(n.x * float(s), 0, -n.y * float(s));
            m.quad(toWorld(e + o, ze - .2f), toWorld(f + o, zf - .2f), toWorld(f + o, zf + h - r),
                   toWorld(e + o, ze + h - r), N, M_HEDGE, t.box, {u, 0}, {u + l, h});
            m.quad(toWorld(e + o, ze + h - r), toWorld(f + o, zf + h - r), toWorld(f + i, zf + h),
                   toWorld(e + i, ze + h), normalize(N + vec3(0, 1, 0)), M_HEDGE, t.box, {u, h}, {u + l, h + r});
        }
        const vec2 i = n * (half - r);
        m.quad(toWorld(p - i, zp + h), toWorld(q - i, zq + h), toWorld(q + i, zq + h), toWorld(p + i, zp + h),
               {0, 1, 0}, M_HEDGE, t.box, {u, 0}, {u + l, 2 * half});
    }
    for (int e = 0; e < 2; e++) {
        const vec2 p = e ? b : a, x = e ? d : -d, w = perpL(x) * half;
        m.quad(toWorld(p - w, z(p) - .2f), toWorld(p + w, z(p) - .2f), toWorld(p + w, z(p) + h - r * .5f),
               toWorld(p - w, z(p) + h - r * .5f), {x.x, 0, -x.y}, M_HEDGE, t.box, {0, 0}, {2 * half, h});
    }
    const float ends = 4 * half * h, area = L * 2 * half + 2 * L * h + ends,
                fine = std::min(1.f, 7.6f / std::sqrt(std::max(1.f, twigs)));
    for (int k = int(area * twigs); k > 0; k--) {  // the more twigs, the smaller they are
        const float u = g.f() * L, pick = g.f() * area;
        vec2 p = a + d * u;
        vec3 out(0, 1, 0);
        float up = h - .04f;
        if (pick < L * 2 * half) p += n * (g.range(-.96f, .96f) * half);
        else if (pick > area - ends) {
            const float s = g.f() < .5f ? -1.f : 1.f;
            p = (s < 0 ? a : b) - d * (s * .03f) + n * (g.range(-.96f, .96f) * half);
            out = vec3(d.x * s, .25f, -d.y * s);
            up = g.f() * h;
        } else {
            const float s = g.f() < .5f ? -1.f : 1.f;
            p += n * (s * (half - .03f));
            out = vec3(n.x * s, .25f, -n.y * s);
            up = g.f() * h;
        }
        const bool bloom = t.bloom >= 0 && out.y > .5f && g.f() < .4f;
        twig(m, g, toWorld(p, z(p) + up), normalize(out), (g.range(.12f, .17f) + t.loose) * fine,
             bloom ? t.bloom : t.leaf, .6f + .4f * clampv(up / h, 0.f, 1.f));
    }
}
void clippedHedge(Mesh& m, Rng& g, vec2 a, vec2 b, float half, float h, const std::string& plant,
                  const std::function<float(vec2)>& z, float twigs) {
    hedge(m, g, a, b, half, h, plantOf(plant), z, twigs);
}
void clippedField(Mesh& m, Rng& g, const Ring& ring, float h, const std::string& plant,
                  const std::function<float(vec2)>& z, float twigs) {
    const Plant& t = plantOf(plant);
    Ring r = ring;
    makeCCW(r);
    const float in = std::min(.08f, h * .22f), CELL = 1.6f;  // rounded shoulders; the top follows the ground
    vec2 lo, hi;
    bounds(r, lo, hi);
    const Paths all = {toPath(r)}, top = inflate(all, -in);
    for (float x = lo.x; x < hi.x; x += CELL)
        for (float y = lo.y; y < hi.y; y += CELL)
            for (auto& p : toPolys(clipRect(top, {x, y}, {x + CELL, y + CELL}))) {
                Ring v;
                std::vector<uint32_t> ix;
                triangulate(p, v, ix);
                const uint32_t f = uint32_t(m.v.size());
                for (vec2 q : v) m.vert(toWorld(q, z(q) + h), {0, 1, 0}, M_HEDGE, q.x, q.y, t.box);
                for (uint32_t i : ix) m.i.push_back(f + i);
            }
    float round_ = 0;
    for (size_t i = 0; i < r.size(); i++) {
        const vec2 a = r[i], b = r[(i + 1) % r.size()], d = normalize(b - a), n = perpR(d);
        const float L = length(b - a);
        if (L < .01f) continue;
        const int K = std::max(1, int(std::ceil(L / 2)));
        for (int k = 0; k < K; k++) {
            const vec2 p = mix(a, b, float(k) / float(K)), q = mix(a, b, float(k + 1) / float(K)), o = n * -in;
            const float zp = z(p), zq = z(q), u = round_ + L * float(k) / float(K), l = L / float(K);
            const vec3 N(n.x, 0, -n.y);
            m.quad(toWorld(p, zp - .2f), toWorld(q, zq - .2f), toWorld(q, zq + h - in), toWorld(p, zp + h - in), N,
                   M_HEDGE, t.box, {u, 0}, {u + l, h});
            m.quad(toWorld(p, zp + h - in), toWorld(q, zq + h - in), toWorld(q + o, zq + h), toWorld(p + o, zp + h),
                   normalize(N + vec3(0, 1, 0)), M_HEDGE, t.box, {u, h}, {u + l, h + in});
        }
        const float fine = std::min(1.f, 7.6f / std::sqrt(std::max(1.f, twigs)));
        for (int k = int(L * h * twigs); k > 0; k--) {
            const vec2 p = a + d * (g.f() * L) - n * .03f;
            const float up = g.f() * h;
            twig(m, g, toWorld(p, z(p) + up), normalize(vec3(n.x, .25f, -n.y)), (g.range(.12f, .17f) + t.loose) * fine,
                 t.leaf, .6f + .4f * clampv(up / h, 0.f, 1.f));
        }
        round_ += L;
    }
    const float fine = std::min(1.f, 7.6f / std::sqrt(std::max(1.f, twigs)));
    for (int k = int((hi.x - lo.x) * (hi.y - lo.y) * twigs); k > 0; k--) {
        const vec2 p(g.range(lo.x, hi.x), g.range(lo.y, hi.y));
        if (!inside(r, p)) continue;
        twig(m, g, toWorld(p, z(p) + h - .04f), {0, 1, 0}, (g.range(.12f, .17f) + t.loose) * fine,
             t.bloom >= 0 && g.f() < .4f ? t.bloom : t.leaf, 1);
    }
}
void bush(Mesh& m, Rng& g, vec3 foot, float r, float h, int tint, int count,
          float size) {  // a clipped or loose round bush
    static const Color CORE[16] = {{120, 62, 54},  {150, 150, 74}, {150, 104, 62}, {118, 130, 104},
                                   {120, 130, 72}, {90, 110, 66},  {74, 96, 60},   {90, 110, 66},
                                   {110, 52, 48},  {90, 110, 66},  {90, 110, 66},  {90, 110, 66},
                                   {90, 110, 66},  {90, 110, 66},  {90, 110, 66},  {84, 108, 66}};
    const int K = 7;  // solid heart, so that no light shines through
    for (int k = 0; k < K; k++) {
        const float a = PI * float(k) / float(K), b = PI * float(k + 1) / float(K);
        m.tube(foot + vec3(0, h * (.5f - .43f * std::cos(a)), 0), foot + vec3(0, h * (.5f - .43f * std::cos(b)), 0),
               r * .84f * std::sin(a) + .003f, r * .84f * std::sin(b) + .003f, 14, M_HEDGE, CORE[clampv(tint, 0, 15)]);
    }
    for (int k = 0; k < count; k++) {
        const float y = 1 - (float(k) + .5f) / float(count) * 1.8f, a = float(k) * 2.39996f,
                    q = std::sqrt(std::max(0.f, 1 - y * y));
        const vec3 d(q * std::cos(a), y, q * std::sin(a));
        const float in = g.range(.78f, .97f);
        const vec3 p = foot + vec3(d.x * r, h * (.5f + .5f * y), d.z * r) * in;
        twig(m, g, p, d, size * g.range(.8f, 1.2f), tint, clampv(.66f + .2f * y + (in - .87f) * 1.6f, .4f, 1.f));
    }
}

// ---------------------------------------------------------------- letters
static void raisedText(Mesh& m, const std::vector<Letter>& s, const Wall& q, float u, float z, float h, float depth,
                       const std::function<Color(size_t)>& face, Color side, float out = 0) {
    for (size_t k = 0; k < s.size(); k++)
        for (auto& p : s[k].shape) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const uint32_t f = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(q.P(u + a.x * h, z + a.y * h, out + depth), q.N(), M_PLAIN, a.x, a.y, face(k));
            for (uint32_t i : ix) m.i.push_back(f + i);
            if (depth < .02f) continue;
            const uint32_t b = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(q.P(u + a.x * h, z + a.y * h, out), -q.N(), M_PLAIN, a.x, a.y, side);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) m.tri(b + ix[i], b + ix[i + 2], b + ix[i + 1]);
            auto rim = [&](const Ring& r) {
                for (size_t i = 0; i < r.size(); i++) {
                    const vec2 a = r[i] * h, c = r[(i + 1) % r.size()] * h;
                    m.quad(q.P(u + a.x, z + a.y, out), q.P(u + c.x, z + c.y, out), q.P(u + c.x, z + c.y, out + depth),
                           q.P(u + a.x, z + a.y, out + depth), M_PLAIN, side);
                }
            };
            rim(p.outer);
            for (auto& r : p.holes) rim(r);
        }
}

// ---------------------------------------------------------------- everything that stands on the square
void meshSquares(const World& w, Mesh& m) {
    Rng g(2026);
    auto Z = [&](vec2 p) { return w.platform(p) + LIFT; };
    auto W3 = [&](vec2 p, float up) { return toWorld(p, Z(p) + up); };
    const Color granite(178, 178, 174), cap(202, 201, 195), dark(150, 150, 147), steel(92, 95, 96), bronze(72, 62, 50);

    for (auto& d : w.drawn) {
        if (d.kind == "planting") {
            const Plant& t = plantOf(d.f->get("plant"));
            const float h = d.f->num("height", .5f);
            if (d.f->shape == GeoFeature::Area) {
                const OBB o = orientedBox(d.r);
                for (int k = int(areaOf(d.r) * 90); k > 0; k--) {
                    const vec2 p = o.c + o.u * (g.range(-1, 1) * o.hu) + o.v * (g.range(-1, 1) * o.hv);
                    if (!inside(d.r, p)) continue;
                    twig(m, g, W3(p, g.f() * h * .5f), {0, 1, 0}, h * g.range(.4f, .8f),
                         t.bloom >= 0 && g.f() < .34f ? t.bloom : t.leaf);
                }
            } else
                for (size_t i = 0; i + 1 < d.r.size(); i++)
                    hedge(m, g, d.r[i], d.r[i + 1], d.f->num("width", 1) / 2, h, t, Z);
        } else if (d.kind == "lowwall") {
            const float h = d.f->num("height", .5f), hv = d.f->num("width", .5f) / 2;
            for (size_t i = 0; i + 1 < d.r.size(); i++) {
                const vec2 a = d.r[i], b = d.r[i + 1], u = normalize(b - a), c = mix(a, b, .5f);
                const bool here = length(c - vec2(-10, -40)) < 110;  // others follow the ground
                auto foot = [&](vec2 p) { return here ? Z(p) : w.floorAt(p); };
                const float L = length(b - a), z = foot(c), zl = std::min(foot(a), foot(b)) - .3f;
                if (d.f->is("bench", "1")) {
                    m.box(c, u, L / 2 - .05f, hv - .05f, zl, z + .07f, M_PLAIN, Color(70, 70, 70));
                    const int n = L > 2.5f ? 2 : 1;
                    for (int k = 0; k < n; k++)
                        m.box(a + u * (L * (float(k) + .5f) / float(n)), u, L / float(n) / 2 - .006f, hv, z + .06f,
                              z + h, M_GRANITE, granite, true, true);
                    continue;
                }
                const int n = std::max(1, int(L / 2.6f));
                const float l = L / float(n), top = z + h;
                for (int k = 0; k < n; k++) {  // big panels with open joints
                    const vec2 q = a + u * (l * (float(k) + .5f));
                    m.box(q, u, l / 2 - .006f, hv, zl, h > .8f ? z + h * .52f : top - .1f, M_GRANITE, dark, false);
                    if (h > .8f)
                        m.box(q + u * .4f, u, l / 2 - .006f, hv, z + h * .52f + .012f, top - .1f, M_GRANITE, dark,
                              false);
                }
                m.box(c, u, L / 2 + .02f, hv + .035f, top - .1f, top, M_GRANITE, cap, true, true);
                if (h > .8f)  // five bare flagpoles
                    for (int k = 0; k < 5; k++) {
                        const vec2 q = a + u * (L * (float(k) + .6f) / 5.2f);
                        m.tube(toWorld(q, top), toWorld(q, top + 9.2f), .058f, .036f, 10, M_PLAIN,
                               Color(170, 173, 174));
                        m.tube(toWorld(q, top), toWorld(q, top + .05f), .13f, .13f, 10, M_PLAIN, Color(150, 152, 152),
                               true);
                    }
            }
        } else if (d.kind == "tree" && d.f->is("species", "ginkgo")) {
            // the trunk wears a coat of ivy and stands in a clipped hedge
            const vec2 c = d.c;
            bush(m, g, W3(c, .05f), .44f, 2.05f, 6, 420, .24f);
            const Plant& t = plantOf("green");
            for (int s = -1; s <= 1; s += 2) {
                hedge(m, g, c + EAST * (.62f * float(s)) - SOUTH * 1.35f, c + EAST * (.62f * float(s)) + SOUTH * 1.35f,
                      .34f, .55f, t, Z);
                hedge(m, g, c + SOUTH * (1.05f * float(s)) - EAST * .3f, c + SOUTH * (1.05f * float(s)) + EAST * .3f,
                      .32f, .53f, t, Z);
            }
        } else if (d.kind == "tree" && (d.f->is("species", "maple") || d.f->is("species", "plum"))) {  // red leaves
            const bool plum = d.f->is("species", "plum");
            Mesh t = propMesh(I_ORANGE, 1);
            const float k = plum ? d.f->num("crown", 4) / 2.9f : .8f;
            const vec3 at = toWorld(d.c, w.floorAt(d.c));
            for (auto& v : t.v) {
                v.p = v.p * k + at;
                if (v.mat == M_LEAF) v.c.b = plum ? 9 * 16 : 8 * 16;
            }
            m.append(t);
        }
    }

    // ---- the parterre: squares within squares, a red heart of wire in the middle
    const vec2 heart(-16.8f, -47.6f);
    for (int k = 0; k < 3; k++) {
        const float r = k == 0 ? 4.4f : k == 1 ? 2.95f : 1.5f, half = k == 2 ? .33f : .38f;
        const Plant& t = plantOf(k == 1 ? "gold" : "red");
        for (int s = -1; s <= 1; s += 2) {
            const float o = r * float(s);
            hedge(m, g, heart + SOUTH * (o * 1.06f) - EAST * (r + half),
                  heart + SOUTH * (o * 1.06f) + EAST * (r + half), half, .5f, t, Z);
            hedge(m, g, heart + EAST * o - SOUTH * (r * 1.06f - half), heart + EAST * o + SOUTH * (r * 1.06f - half),
                  half, .5f, t, Z);
        }
    }
    {
        const Color red(188, 34, 40);
        const vec3 c = W3(heart, .95f), x(SOUTH.x, 0, -SOUTH.y), y(0, 1, 0), o(EAST.x, 0, -EAST.y);
        std::vector<vec3> last;
        for (int ring = -3; ring <= 3; ring++) {
            const float f = float(ring) / 3.6f, s = std::sqrt(1 - f * f) * .041f;
            std::vector<vec3> line;
            for (int k = 0; k < 26; k++) {
                const float a = float(k) * PI / 13, sn = std::sin(a);
                line.push_back(
                    c + x * (16 * sn * sn * sn * s) + o * (f * .36f) +
                    y * ((13 * std::cos(a) - 5 * std::cos(2 * a) - 2 * std::cos(3 * a) - std::cos(4 * a)) * s));
            }
            for (size_t k = 0; k < line.size(); k++) {
                m.tube(line[k], line[(k + 1) % line.size()], .013f, .013f, 5, M_PLAIN, red);
                if (!last.empty() && k % 2 == 0)
                    m.tube(last[k], line[(k + 1) % line.size()], .009f, .009f, 4, M_PLAIN, red);
            }
            last = line;
        }
        m.tube(W3(heart, -.1f), c - y * .62f, .03f, .03f, 6, M_PLAIN, red);
    }

    // ---- a couple in bronze on a bench of white stone: she and he about 1900, dressed for a feast
    {
        const vec2 her(-20.58f, -59.99f), him(-20.04f, -58.74f), mid = (her + him) * .5f;
        const float to = std::atan2(EAST.x, EAST.y) * 180 / PI;
        const Site s(m, mid, to, Z(mid), true);
        const Color white(240, 239, 234, 240), metal(98, 78, 55);
        auto place = [&](vec2 p) { return vec2(dot(p - mid, s.f), dot(p - mid, s.r)); };
        const vec2 h = place(her), g_ = place(him);
        // slab and bench, their edges broken
        auto block = [&](float x0, float x1, float y0, float y1, float z0, float z1) {
            const float e = .008f;
            auto r = [&](float i) {
                return Ring{{x0 + i, y0 + i}, {x1 - i, y0 + i}, {x1 - i, y1 - i}, {x0 + i, y1 - i}};
            };
            s.solid(r(0), z0, z1 - e, M_CARVED, white, false);
            s.loft(r(0), z1 - e, r(e), z1, M_CARVED, white, true);
        };
        const float top = .17f;
        block(-.66f, .78f, -1.36f, 1.31f, -.3f, top);
        block(-.46f, .04f, h.y - .2f, g_.y + .42f, top, top + .5f);
        auto sit = [&](const char* name, vec2 at, float turn) {
            const float c = std::cos(turn), n = std::sin(turn);  // she and he turn a little towards each other
            auto way = [&](vec3 p) { return vec3(p.x * c + p.z * n, p.y, p.z * c - p.x * n); };
            meshFigure(
                m, name, true, M_BRONZE, metal,
                [&](vec3 p) {
                    const vec3 q = way(p);
                    return s.P(at.x + q.z, at.y + q.x, top + q.y);
                },
                [&](vec3 d) {
                    const vec3 q = way(d);
                    return s.D(q.z, q.x, q.y);
                });
        };
        sit("sweetheart", {h.x - .12f, h.y}, .06f);
        sit("suitor", {g_.x - .12f, g_.y}, -.08f);
    }

    // ---- a palm of steel in front of the town hall
    {
        const vec2 c(-29.5f, -67.3f);
        const Color shine(222, 226, 228);
        m.tube(W3(c, -.2f), W3(c, 5.4f), .085f, .05f, 10, M_PLAIN, shine);
        for (float y = .3f; y < 5.3f; y += .17f)
            m.tube(W3(c, y), W3(c, y + .05f), .115f - .008f * y, .1f - .008f * y, 10, M_PLAIN, shine);
        for (int k = 0; k < 13; k++) {
            const float a = float(k) * 2 * PI / 13 + .2f, reach = 1.25f + .25f * float(k % 3);
            const vec3 d(std::cos(a), 0, std::sin(a)), top = W3(c, 5.4f);
            vec3 last = top;
            for (int i = 1; i <= 8; i++) {
                const float t = float(i) / 8;
                const vec3 p = top + d * (reach * t) + vec3(0, 1.55f * t - (1.75f + .3f * float(k % 2)) * t * t, 0);
                m.tube(last, p, .02f, .016f, 5, M_PLAIN, shine);
                const vec3 side = normalize(cross(d, vec3(0, 1, 0)));
                for (int s = -1; s <= 1; s += 2)
                    m.tube(p, p + side * (.17f * float(s)) - vec3(0, .12f, 0), .008f, .005f, 3, M_PLAIN, shine);
                last = p;
            }
        }
    }

    // ---- the tower of rough granite blocks on its cone, in the white star
    {
        const vec2 c(-29.25f, -7.25f);
        const float z = Z(c);
        const Color stone(232, 216, 188), moss(196, 184, 152);
        m.tube(toWorld(c, z - .1f), toWorld(c, z + .86f), .72f, 1.16f, 32, M_GRANITE, Color(172, 173, 170));
        m.tube(toWorld(c, z + .86f), toWorld(c, z + .9f), 1.16f, 1.16f, 32, M_GRANITE, Color(172, 173, 170), true);
        static const float HALF[] = {1.1f, 1.36f, 1.55f, 1.44f, 1.62f, 1.5f, 1.52f, 1.34f};
        for (int k = 0; k < 8; k++) {
            const float z0 = z + .88f + .53f * float(k), r = HALF[k], turn = (k & 1 ? .06f : -.05f) + .3f;
            const vec2 u(std::cos(turn), std::sin(turn));
            m.box(c, u, r - .42f, r - .42f, z0, z0 + .53f, M_GRANITE, moss, true, true);
            for (int s = 0; s < 4; s++) {  // three or four blocks on each side, pushed in and out
                const vec2 n = s == 0 ? u : s == 1 ? perpL(u) : s == 2 ? -u : -perpL(u), a = perpL(n);
                float at = -r + g.range(-.05f, .1f);
                while (at < r - .3f) {
                    const float len = std::min(g.range(.55f, 1.15f), r - at), push = g.range(-.12f, .22f);
                    const float lo = g.range(0, .02f), hi = .53f - g.range(.0f, .035f);
                    m.box(c + n * (r - .32f + push) + a * (at + len / 2), a, len / 2 - .02f, .34f, z0 + lo, z0 + hi,
                          M_GRANITE, mix(stone, moss, g.f() * .8f).scale(g.range(.74f, 1.08f)), true, true);
                    at += len;
                }
            }
        }
    }

    // ---- lamps with bowls of geraniums, light portals across the avenue
    for (vec2 c : LAMPS)
        for (int s = -1; s <= 1; s += 2) {
            const vec2 e = c + SOUTH * (1.13f * float(s));
            m.tube(W3(c, 3.7f), W3(e, 3.7f), .024f, .024f, 6, M_PLAIN, steel);
            const vec3 b = W3(e, 2.86f);
            for (int k = 0; k < 3; k++) {
                const float a = float(k) * 2 * PI / 3;
                m.tube(b + vec3(std::cos(a) * .3f, .22f, std::sin(a) * .3f), W3(e, 3.68f), .005f, .005f, 3, M_PLAIN,
                       steel);
            }
            m.tube(b, b + vec3(0, .1f, 0), .13f, .27f, 18, M_PLAIN, Color(52, 48, 46));
            m.tube(b + vec3(0, .1f, 0), b + vec3(0, .23f, 0), .27f, .33f, 18, M_PLAIN, Color(52, 48, 46));
            m.tube(b + vec3(0, .2f, 0), b + vec3(0, .21f, 0), .31f, .31f, 16, M_SOIL, Color(120, 90, 70), true);
            bush(m, g, b + vec3(0, .17f, 0), .36f, .24f, 15, 60, .13f);
            bush(m, g, b + vec3(0, .22f, 0), .38f, .27f, 7, 110, .1f);
        }
    for (float y : {-34.f, -53.5f, -71.f, -91.5f}) {
        const float s = (y - KERB.y) / SOUTH.y;
        vec2 a = KERB + SOUTH * s - EAST * .35f, b = a + EAST * 7.4f;
        const float za = Z(a), zb = w.ter.at(b) + LIFT;
        const Color post(132, 134, 134);
        m.box(a, EAST, .032f, .032f, za - .2f, za + 5.75f, M_PLAIN, post, true);
        m.box(b, EAST, .032f, .032f, zb - .2f, za + 5.75f, M_PLAIN, post, true);
        for (float up : {5.72f, 5.6f})
            m.tube(toWorld(a, za + up), toWorld(b, za + up), .012f, .012f, 4, M_PLAIN, Color(40, 42, 44));
        for (float t = .06f; t < .95f; t += .045f)
            m.tube(toWorld(mix(a, b, t), za + 5.72f), toWorld(mix(a, b, t + .022f), za + 5.6f), .006f, .006f, 3,
                   M_PLAIN, Color(40, 42, 44));
    }

    // ---- the town's name
    {
        const std::vector<Letter> name = letterShapes("VilaVerde", "TownSignSerif.ttf");
        if (!name.empty()) {
            const Wall q(vec2(-24.9f, -81.8f), vec2(-16.9f, -78.f));
            const float h = 1.72f, len = name.back().to * h, z = std::max(Z(q.at(0)), Z(q.at(q.L))),
                        u = (q.L - len) / 2;
            const Color white(246, 247, 245), green(112, 190, 84);
            m.box(q.at(q.L / 2), q.d, len / 2 + .25f, .42f, z - .3f, z + .1f, M_PLASTER, Color(236, 237, 235));
            raisedText(
                m, name, part(q, 0, q.L, -.2f), u, z + .1f, h, .4f,
                [&](size_t k) { return k == 0 || k == 4 ? white : green; }, white);
        }
    }

    // ---- stairs down to the car park behind walls of green glass
    struct Stair {
        vec2 c;
        float he, hs;  // half sizes along the grid
        int open;      // the side one goes in: 0 east, 1 south
    };
    const std::vector<Letter> sign = letterShapes("PARQUE COBERTO", "Inter-SemiBold-latin.ttf");
    for (const Stair& s : {Stair{{6.25f, -18.65f}, 2.05f, 1.4f, 0}, Stair{{-36.4f, -59.8f}, 1.4f, 2.4f, 1}}) {
        const float z = Z(s.c);
        const Color deep(20, 104, 66), mint(150, 208, 186);
        auto P = [&](float e, float o) { return s.c + EAST * (e * s.he) + SOUTH * (o * s.hs); };
        const vec2 in = s.open ? -SOUTH : -EAST, side = perpL(in);
        const float run = s.open ? s.hs : s.he, wide = s.open ? s.he : s.hs;
        for (int k = 0; k < 11; k++) {  // steps seen from above: darker the deeper they lie
            const float a = -run + 2 * run * float(k) / 11, light = std::pow(.8f, float(k));
            const vec2 q = s.c + in * (a + run / 11);
            Ring r = rectRing(q, in, run / 11, wide - .05f);
            const Color c = Color(168, 167, 162).scale(light);
            m.quad(toWorld(r[0], z + .012f), toWorld(r[1], z + .012f), toWorld(r[2], z + .012f),
                   toWorld(r[3], z + .012f), {0, 1, 0}, M_PLAIN, c, {0, 0}, {1, 1});
            m.quad(toWorld(q - in * (run / 11 - .03f) - side * (wide - .05f), z + .016f),
                   toWorld(q - in * (run / 11 - .03f) + side * (wide - .05f), z + .016f),
                   toWorld(q - in * (run / 11) + side * (wide - .05f), z + .016f),
                   toWorld(q - in * (run / 11) - side * (wide - .05f), z + .016f), {0, 1, 0}, M_PLAIN, c.scale(.55f),
                   {0, 0}, {1, 1});
        }
        auto panel = [&](vec2 a, vec2 b, Color c, bool text) {
            const Wall q(a, b);
            q.slab(m, 0, q.L, z - .1f, z + 1.22f, -.025f, .025f, M_SOLAR, c);
            q.slab(m, 0, q.L, z + 1.22f, z + 1.25f, -.03f, .03f, M_PLAIN, Color(150, 154, 152));
            for (float u : {0.f, q.L})
                q.slab(m, u - .03f, u + .03f, z - .1f, z + 1.25f, -.03f, .03f, M_PLAIN, Color(150, 154, 152));
            if (text && !sign.empty()) {
                const float h = .2f, len = sign.back().to * h;
                raisedText(
                    m, sign, q, (q.L - len) / 2, z + .55f, h, .004f, [&](size_t) { return Color(236, 246, 240); },
                    WHITE, .027f);
            }
        };
        if (!s.open) {
            panel(P(-1, -1), P(-1, 1), deep, false);
            panel(P(-1, 1), P(1, 1), deep, true);
            panel(P(1.55f, -1), P(-1, -1), mint, true);
        } else {
            panel(P(-1, -1), P(-1, 1), mint, false);
            panel(P(1, 1), P(1, -1), deep, true);
            panel(P(1, -1), P(-1, -1), deep, false);
        }
    }

    // ---- the way down for cars: a concrete box at the western edge
    {
        const Ring r = {{-37.6f, -16.9f}, {-36.4f, -21.2f}, {-28.5f, -23.4f}, {-28.1f, -19.3f}};
        const Color concrete(204, 201, 192);
        for (size_t i = 0; i < 4; i++) {
            const Wall q(r[i], r[(i + 1) % 4]);
            const float base = std::min(w.ter.at(q.at(0)), w.ter.at(q.at(q.L))) - .5f, top = Z(r[2]);
            auto high = [&](vec2 p) { return top + 1.7f + 1.6f * clampv((p.x + 37.6f) / 9.5f, 0.f, 1.f); };
            const float h0 = high(q.a), h1 = high(q.at(q.L));
            m.quad(q.P(0, base), q.P(q.L, base), q.P(q.L, h1), q.P(0, h0), q.N(), M_CONCRETE, concrete, {0, base},
                   {q.L, (h0 + h1) / 2});
            if (dot(q.n, EAST) > .7f) {  // the banner on the end that faces the square
                q.slab(m, .35f, q.L - .35f, top + .35f, h1 - .25f, 0, .05f, M_PLASTER, Color(92, 78, 148));
                q.slab(m, .35f, q.L - .35f, h1 - .8f, h1 - .55f, .05f, .056f, M_PLAIN, Color(238, 238, 244));
                for (int k = 0; k < 3; k++)
                    q.slab(m, .7f + 1.05f * float(k), 1.55f + 1.05f * float(k), top + 1.15f, top + 2.05f, .05f, .056f,
                           M_PLAIN, Color(176 + 20 * k, 160 + 10 * k, 208));
            }
            if (dot(q.n, EAST) < -.7f)
                q.rect(m, .3f, q.L - .3f, base + .4f, base + 2.9f, .01f, M_PLAIN, Color(20, 21, 22));
            m.quad(q.P(0, h0), q.P(q.L, h1), q.P(q.L, h1, -.25f), q.P(0, h0, -.25f), {0, 1, 0}, M_CONCRETE, cap, {0, 0},
                   {q.L, .25f});
        }
        const float top = Z(r[2]) + 1.55f;
        m.quad(toWorld(r[0], top), toWorld(r[1], top), toWorld(r[2], top + 1.5f), toWorld(r[3], top + 1.5f), {0, 1, 0},
               M_CONCRETE, Color(176, 174, 168), {0, 0}, {9, 4});
    }

    // ---- the wall that holds the square above the streets in the west, with a rail, and the steps beside the court
    // house
    const Color rail(226, 228, 226);
    for (size_t i = 0; i + 1 < WEST.size(); i++) {
        const Wall q(WEST[i], WEST[i + 1]);
        if (i == 6 || i == 7) continue;  // the ramp stands there
        const int n = std::max(1, int(q.L / 1.7f));
        for (int k = 0; k < n; k++) {
            const float a = q.L * float(k) / float(n), b = q.L * float(k + 1) / float(n), za = Z(q.at(a)),
                        zb = Z(q.at(b)), lo = std::min(w.ter.at(q.at(a, .5f)), w.ter.at(q.at(b, .5f))) - .5f;
            const Color c = Color(214, 211, 202).scale(g.range(.9f, 1.06f));
            m.quad(q.P(a, lo), q.P(b, lo), q.P(b, zb), q.P(a, za), q.N(), M_GRANITE, c, {a, lo}, {b, za});
            const float mid = za - (k % 3 ? .52f : .38f);
            q.rect(m, a, a + .014f, lo, za, .004f, M_PLAIN, Color(84, 83, 80));
            q.rect(m, a, b, mid, mid + .012f, .004f, M_PLAIN, Color(84, 83, 80));
            m.quad(q.P(a, za + .02f, .03f), q.P(b, zb + .02f, .03f), q.P(b, zb + .02f, -.4f), q.P(a, za + .02f, -.4f),
                   {0, 1, 0}, M_GRANITE, cap, {a, 0}, {b, .43f});
            m.quad(q.P(a, za - .07f, .03f), q.P(b, zb - .07f, .03f), q.P(b, zb + .02f, .03f), q.P(a, za + .02f, .03f),
                   q.N(), M_GRANITE, cap, {a, 0}, {b, .09f});
            const bool stairs = i == 1 && a > .9f && b < 5;
            if (i > 5 || stairs) continue;
            m.tube(q.P(a, za, -.15f), q.P(a, za + .95f, -.15f), .021f, .021f, 6, M_STEEL, rail);
            m.tube(q.P(a, za + .95f, -.15f), q.P(b, zb + .95f, -.15f), .024f, .024f, 6, M_STEEL, rail);
            if (i < 3) {
                m.tube(q.P(a, za + .5f, -.15f), q.P(b, zb + .5f, -.15f), .014f, .014f, 5, M_STEEL, rail);
                continue;
            }
            m.tube(q.P(a, za + .1f, -.15f), q.P(b, zb + .1f, -.15f), .016f, .016f, 5, M_STEEL, rail);  // upright bars
            for (int j = 1; j < 13; j++) {
                const float u = lerp(a, b, float(j) / 13), zu = lerp(za, zb, float(j) / 13);
                m.tube(q.P(u, zu + .1f, -.15f), q.P(u, zu + .95f, -.15f), .0095f, .0095f, 4, M_STEEL, rail);
            }
        }
    }
    {
        const Wall q(WEST[1], WEST[2]);
        const vec2 c = q.at(2.9f);
        const float top = Z(c), foot = w.ter.at(q.at(2.9f, 2.2f)) + .02f;
        const int n = std::max(1, int(std::ceil((top - foot) / .17f)));
        for (int k = 0; k < n; k++) {
            const float out = .36f * float(n - k);
            m.box(c + q.n * (out / 2), q.d, 1.6f, out / 2, foot - .3f, foot + (top - foot) * float(k + 1) / float(n),
                  M_CONCRETE, Color(206, 203, 194).scale(k & 1 ? .95f : 1.f));
        }
        const float run = .36f * float(n);
        for (float u : {1.36f, 4.44f}) {
            for (float h : {.92f, .5f})
                m.tube(q.P(u, top + h, -.1f), q.P(u, foot + h, run), .022f, .022f, 7, M_STEEL, rail, true);
            for (float t : {-.1f, run * .5f, run}) {
                const float z = t < 0 ? top : lerp(top, foot, t / run);
                m.tube(q.P(u, z - .1f, t), q.P(u, z + .92f, t), .022f, .022f, 7, M_STEEL, rail);
            }
        }
    }
}

}  // namespace vv
