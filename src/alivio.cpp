// The sanctuary of Our Lady of Alívio in Soutelo, two and a half kilometres south of the library: the church with its
// two towers and the octagonal lantern, the old chapel behind it, the yard with the balustrade and the stairs. The plan
// follows the aerial photo of 2025 and OpenStreetMap; heights, openings and mouldings were measured by eye on
// street-level pictures of 2024.
#include "carve.h"
#include "facade.h"
#include "figures.h"
#include "planes.h"

namespace vv {
namespace {

// Everything is drawn in the plan of the church: x to the east and y to the north from the middle of its front, heights
// from its threshold.
const vec2 ORIGIN(183.3f, -2537.2f), EAST = normalize(vec2(.9938f, .1115f)), NORTH = perpL(EAST);
constexpr float LEVEL = 75.1f;
vec2 M(vec2 p) { return ORIGIN + EAST * p.x + NORTH * p.y; }
Ring M(const Ring& r) {
    Ring o;
    for (vec2 p : r) o.push_back(M(p));
    return o;
}
vec3 flat(vec2 d) { return {d.x, 0, -d.y}; }
Plane plan() { return {toWorld(ORIGIN, LEVEL), flat(EAST), flat(NORTH), {0, 1, 0}}; }
Plane face(vec2 a, vec2 b) {  // of a wall from a to b, seen from its right
    const vec2 d = normalize(M(b) - M(a));
    return {toWorld(M(a), LEVEL), flat(d), {0, 1, 0}, flat(perpR(d))};
}
vec2 flip(vec2 p) { return {-p.x, p.y}; }
Ring flip(const Ring& r) {  // the same on the other side of the axis, still in the same sense
    Ring o;
    for (size_t i = r.size(); i--;) o.push_back(flip(r[i]));
    return o;
}

const Color STONE(236, 228, 211), WORN(186, 179, 163), LIME(247, 246, 242), GLASS(255, 255, 255), WOODEN(136, 84, 54),
    IRONWORK(44, 46, 46), PALE(232, 224, 206), SHEET(148, 153, 154), ROOF(182, 112, 82);

// Our Lady with the Child, a figure of our own: `at` is the middle of its foot, which is 36 cm deep.
void ourLady(Mesh& m, vec3 at, vec2 front, float size, bool fine, Color c) {
    const vec3 z = flat(front), y(0, 1, 0), x = cross(y, z);  // x to her left
    meshFigure(
        m, "madonna", fine, M_CARVED, c, [&](vec3 p) { return at + (x * p.x + y * (p.y + .36f) + z * p.z) * size; },
        [&](vec3 n) { return x * n.x + y * n.y + z * n.z; });
}
struct Church {
    Mesh& m;
    Plane p = plan();

    void wall(const Ring& line, float z0, float z1, bool stone = true) const {
        if (!stone) return sweep(m, p, line, false, {{0, z0}, {0, z1}}, M_PLASTER, LIME);
        for (size_t i = 0; i + 1 < line.size(); i++) {
            const float L = length(line[i + 1] - line[i]);
            stones(m, face(line[i], line[i + 1]), rect(0, L, z0, z1), {}, 0, STONE);
        }
    }
    // The same standing proud of a wall, or a wall of its own with openings.
    void strip(const Plane& f, const Ring& r, const std::vector<Ring>& holes, float t0, float t1, Color c = STONE,
               bool both = false, bool rim = true) const {
        plate(m, f, r, holes, t0, t1 - .003f, M_GRANITE, c, 1, both, rim);
        stones(m, f, r, holes, t1, c);
    }
    void course(const Ring& line, const std::vector<vec2>& profile, bool closed = false, Color c = STONE) const {
        sweep(m, p, line, closed, profile, M_GRANITE, c);
    }
    void block(const Ring& r, float z0, float z1, Color c = STONE, Mat mt = M_GRANITE, bool under = false) const {
        plate(m, p, r, {}, z0, z1, mt, c, 1, under);
    }
    // A turned body: radius and height from the foot up.
    void lathe(vec2 at, const std::vector<vec2>& line, int n, Mat mt, Color c,
               const std::function<float(float, float)>& ripple = {}) const {
        Site(m, M(at), 0, LEVEL, true).turned(0, 0, line, n, mt, c, ripple);
    }
    void bar(vec2 a, float za, vec2 b, float zb, float r, Mat mt, Color c, int n = 8) const {
        m.tube(p.P(a, za), p.P(b, zb), r, r, n, mt, c, true);
    }
    // A slender pyramid on a square foot, with a ball on its tip.
    void spike(vec2 at, float half, float z0, float z1, Color c = STONE) const {
        const Ring a = rect(at.x - half, at.x + half, at.y - half, at.y + half);
        for (size_t i = 0; i < 4; i++) {
            const vec3 A = p.P(a[i], z0), B = p.P(a[(i + 1) % 4], z0), T = p.P(at, z1);
            const vec3 n = normalize(cross(B - A, T - A));
            const uint32_t f = m.vert(A, n, M_GRANITE, 0, 0, c);
            m.vert(B, n, M_GRANITE, 2 * half, 0, c);
            m.vert(T, n, M_GRANITE, half, z1 - z0, c);
            m.tri(f, f + 1, f + 2);
        }
    }
    // The pinnacles of the church: a block with four small gables, a spire and a leafy knob.
    void pinnacle(vec2 at, float half, float z0, float zb, float z1, Color c = STONE) const {
        const Ring b = rect(at.x - half, at.x + half, at.y - half, at.y + half);
        block(b, z0, zb, c);
        course(b, {{0, zb - .2f}, {.07f, zb - .1f}, {.07f, zb}, {0, zb + .05f}}, true, c);
        for (size_t i = 0; i < 4; i++) {
            const Plane f = face(b[i], b[(i + 1) % 4]);
            plate(m, f, {{0, zb}, {2 * half, zb}, {half, zb + half * 1.5f}}, {}, -.1f, .03f, M_GRANITE, c);
        }
        const float top = z1 - half * 1.1f;
        spike(at, half * .84f, zb, top + .06f, c);
        knob(at, half * .34f, top - half * .25f, z1, c);
    }
    void knob(vec2 at, float r, float z0, float z1, Color c) const {  // a neck, a ring and a bud of leaves
        const float h = z1 - z0;
        lathe(at,
              {{r * .5f, z0},
               {r * .95f, z0 + h * .1f},
               {r * .95f, z0 + h * .17f},
               {r * .45f, z0 + h * .24f},
               {r * .5f, z0 + h * .36f},
               {r * 1.05f, z0 + h * .5f},
               {r * 1.1f, z0 + h * .66f},
               {r * .72f, z0 + h * .86f},
               {.01f, z1}},
              12, M_GRANITE, c, [&](float a, float z) {
                  const float k = clampv((z - z0) / h, 0.f, 1.f);
                  return k < .4f ? 1.f : 1 + .2f * std::sin(a * 4 + (k > .6f ? PI : 0)) * (1 - k) * 2;
              });
    }
    // A window with a pointed head: stone round it, the glass a hand's breadth behind the wall.
    void lancet(const Plane& f, const Arch& a, float frame, float deep = .4f, float sheen = 1.7f) const {
        const float w = frame;
        sweep(m, f, a.over(), true,
              {{0, -deep},
               {0, -.24f},
               {-w * .34f, -.1f},
               {-w * .34f, -.03f},
               {-w * .5f, .04f},
               {-w * .92f, .04f},
               {-w, 0}},
              M_GRANITE, STONE);
        plate(m, f, a.ring(), {}, -deep, -deep, M_STAINED, GLASS, sheen);
    }
    static Ring hole(const Arch& a, float frame) { return a.grown(frame - .02f).ring(); }
    // A round window: `steps` rings of moulding lead down to a wheel of stone.
    void wheel(const Plane& f, vec2 c, float outer, float inner, int leaves, float deep) const {
        const int n = 36;
        std::vector<vec2> pro = {{0, -deep}, {0, -deep + .07f}};
        const int rings = std::max(2, int(std::lround((outer - inner) / .22f)));
        const float w = (outer - inner) / float(rings);
        for (int k = 0; k < rings; k++) {
            const float x = -w * float(k), y = lerp(-deep + .07f, .02f, float(k + 1) / float(rings)),
                        b = lerp(-deep + .07f, .02f, float(k) / float(rings));
            pro.push_back({x - w * .55f, lerp(b, y, .55f) + .02f});
            pro.push_back({x - w * .85f, lerp(b, y, .6f)});
            pro.push_back({x - w, y});
        }
        pro.back().y = .05f;
        pro.push_back({-(outer - inner) - .05f, 0});
        sweep(m, f, backwards(circle(c, inner, n)), true, pro, M_GRANITE, STONE);
        std::vector<Ring> holes;
        if (leaves > 4) {
            holes.push_back(circle(c, inner * .17f, 12));
            for (int k = 0; k < leaves; k++) {  // petals
                const float a = 2 * PI * float(k) / float(leaves);
                const vec2 d(std::cos(a), std::sin(a)), e = perpL(d);
                const float r = inner * .93f * std::sin(PI / float(leaves)) / (1 + std::sin(PI / float(leaves))) * .93f;
                Ring q = {c + d * inner * .33f - e * r * .3f, c + d * inner * .33f + e * r * .3f};
                for (int j = 0; j <= 10; j++) {
                    const float b = PI * .56f - PI * 1.12f * float(j) / 10;
                    q.push_back(c + d * (inner * .93f - r + r * std::cos(b)) + e * r * std::sin(b));
                }
                holes.push_back(q);
            }
        } else holes.push_back(foiled(c, inner * .86f, leaves));
        plate(m, f, circle(c, inner + .02f, n), holes, -deep, -deep + .11f, M_GRANITE, PALE, 1, false, false);
        plate(m, f, circle(c, inner, n), {}, -deep - .06f, -deep - .06f, M_STAINED, GLASS, 1.6f);
    }

    void front() const;
    void portal() const;
    void gable() const;
    void tower(float side) const;
    void nave() const;
    void transept() const;
    void lantern() const;
    void apse() const;
    void sacristy() const;
};

// ---------------------------------------------------------------- the front
// Plan of the block with the towers. Stone, or whitewash between the pilasters.
struct Leg {
    vec2 to;
    char what;  // s stone, w whitewash
};
const float HALF = 11, DEEP = 4.95f, SET = .2f, PLINTH = 2, STRING = 10.4f, CORNICE = 13.75f, BASE = 15.25f;
const Leg SOUTH[] = {{{-9.93f, 0}, 's'}, {{-9.93f, SET}, 's'},  {{-7.05f, SET}, 'w'},   {{-7.05f, 0}, 's'},
                     {{-6.2f, 0}, 's'},  {{-6.2f, -.25f}, 's'}, {{-4.95f, -.25f}, 's'}, {{-4.95f, 0}, 's'},
                     {{-3.9f, 0}, 's'},  {{-3.9f, SET}, 's'},   {{3.9f, SET}, 'w'},     {{3.9f, 0}, 's'},
                     {{4.95f, 0}, 's'},  {{4.95f, -.25f}, 's'}, {{6.2f, -.25f}, 's'},   {{6.2f, 0}, 's'},
                     {{7.05f, 0}, 's'},  {{7.05f, SET}, 's'},   {{9.93f, SET}, 'w'},    {{9.93f, 0}, 's'}};
const Leg SIDE[] = {{{HALF, 0}, 's'},           {{HALF, 1.07f}, 's'},       {{HALF - SET, 1.07f}, 's'},
                    {{HALF - SET, 3.85f}, 'w'}, {{HALF, 3.85f}, 's'},       {{HALF, DEEP}, 's'},
                    {{9.93f, DEEP}, 's'},       {{9.93f, DEEP - SET}, 's'}, {{6, DEEP - SET}, 'w'}};
const Arch LIGHT(8.5f, .43f, 5.1f, 8.15f, 9.05f);  // the windows beside the portal
const vec2 ROSE(0, 10.9f);
const float ROSE_R = 2.25f;
const Arch DOOR(0, 1.3f, .06f, 4.55f, 6.3f);
const float SPLAY = 1.6f;  // how much wider the portal is outside

void Church::front() const {
    Ring line = {{-6, DEEP - SET}};
    std::string what;
    auto add = [&](vec2 to, char w) {
        line.push_back(to);
        what += w;
    };
    const size_t ns = sizeof SIDE / sizeof *SIDE;
    for (size_t i = ns - 1; i--;) add(flip(SIDE[i].to), SIDE[i + 1].what);
    for (const Leg& l : SOUTH) add(l.to, l.what);
    for (const Leg& l : SIDE) add(l.to, l.what);
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const vec2 a = line[i], b = line[i + 1];
        if (what[i] == 's') {
            wall({a, b}, PLINTH, CORNICE);
            continue;
        }
        const Plane f = face(a, b);
        const float L = length(b - a), mid = a.x + L / 2;
        std::vector<Ring> holes;
        if (a.y == b.y && a.y == SET) {
            if (std::fabs(mid) > 1) {  // beside a tower
                Arch w = LIGHT;
                w.c = L / 2;
                holes.push_back(hole(w, .31f));
                lancet(f, w, .31f);
                const vec2 c(L / 2, 12.1f);  // the clock
                plate(m, f, circle(c, .68f, 32), {}, 0, .05f, M_GRANITE, PALE);
                sweep(m, f, backwards(circle(c, .57f, 32)), true,
                      {{0, .05f}, {-.03f, .08f}, {-.09f, .08f}, {-.11f, .05f}}, M_GRANITE, STONE);
                for (int k = 0; k < 12; k++) {
                    const float h = 2 * PI * float(k) / 12, r = k % 3 ? .47f : .44f;
                    const vec2 d(std::sin(h), std::cos(h)), e = perpL(d) * (k % 3 ? .012f : .02f);
                    plate(m, f, {c + d * r - e, c + d * .53f - e, c + d * .53f + e, c + d * r + e}, {}, .05f, .056f,
                          M_PLAIN, IRONWORK);
                }
                for (int k = 0; k < 2; k++) {
                    const float h = k ? 2 * PI * 10.3f / 12 : 2 * PI * 18.f / 60, r = k ? .3f : .46f;
                    const vec2 d(std::sin(h), std::cos(h)), e = perpL(d) * (k ? .03f : .02f);
                    plate(m, f, {c - d * .1f - e, c + d * r - e * .4f, c + d * r + e * .4f, c - d * .1f + e}, {}, .062f,
                          .07f + .01f * float(k), M_PLAIN, IRONWORK);
                }
            } else {
                const vec2 c(L / 2 + ROSE.x, ROSE.y);
                holes.push_back(circle(c, ROSE_R - .02f, 36));
                wheel(f, c, ROSE_R, 1.2f, 8, .55f);
                Arch o = DOOR.grown(SPLAY - .02f, 0);
                o.c = L / 2;
                o.foot = -.1f;
                holes.push_back(o.ring(9));
            }
        } else if (a.x == b.x) {  // a small window high up in the side of each tower
            const float c = L / 2 + (a.x > 0 ? -.05f : .05f);
            holes.push_back(rect(c - .62f, c + .62f, 11, 12.75f));
            sweep(m, f, {{c - .4f, 11.22f}, {c - .4f, 12.55f}, {c + .4f, 12.55f}, {c + .4f, 11.22f}}, true,
                  {{0, -.32f}, {0, .04f}, {-.23f, .04f}, {-.23f, 0}}, M_GRANITE, STONE);
            plate(m, f, rect(c - .4f, c + .4f, 11.22f, 12.55f), {}, -.3f, -.3f, M_STAINED, GLASS, 1.7f);
        }
        plate(m, f, rect(0, L, PLINTH, CORNICE), holes, 0, 0, M_PLASTER, LIME);
    }
    // foot, string course and cornice run round every pilaster; the portal and the round window break them
    const float o = SPLAY + DOOR.half + .68f;
    size_t mid = 0;
    while (line[mid].x != -3.9f || line[mid].y != SET) mid++;
    Ring west(line.begin(), line.begin() + long(mid) + 1), east(line.begin() + long(mid) + 1, line.end());
    auto both = [&](float stop, const std::vector<vec2>& pro, Color c = STONE) {
        Ring a = west, b = east;
        if (stop > 0) a.push_back({-stop, SET}), b.insert(b.begin(), {stop, SET});
        else a.insert(a.end(), b.begin(), b.end()), b.clear();
        course(a, pro, false, c);
        if (!b.empty()) course(b, pro, false, c);
    };
    both(o - .3f,
         {{.12f, -.7f}, {.12f, 1.5f}, {.2f, 1.58f}, {.2f, 1.74f}, {.08f, 1.86f}, {.08f, 1.94f}, {0, PLINTH + .02f}});
    both(ROSE_R + .02f, {{0, STRING - .08f},
                         {.08f, STRING},
                         {.17f, STRING + .1f},
                         {.17f, STRING + .19f},
                         {.03f, STRING + .28f},
                         {0, STRING + .3f}});
    both(0,
         {{0, CORNICE - .12f},
          {.07f, CORNICE - .05f},
          {.07f, CORNICE + .06f},
          {.2f, CORNICE + .16f},
          {.36f, CORNICE + .22f},
          {.36f, CORNICE + .36f},
          {.42f, CORNICE + .42f},
          {.42f, CORNICE + .48f},
          {.06f, CORNICE + .62f},
          {.02f, CORNICE + .63f}},
         WORN);
    // a row of little arches hangs under it between the towers
    {
        const Plane f = face({-4.95f, 0}, {4.95f, 0});
        for (int k = 0; k < 20; k++) {
            const float u = .08f + 9.74f * (float(k) + .5f) / 20, w = 9.74f / 20;
            const bool in = u > 1.05f && u < 8.85f;
            const Arch a(u, w / 2 - .07f, CORNICE - .62f, CORNICE - .38f, CORNICE - .2f);
            Ring r = {{u - w / 2, CORNICE - .12f}, {u - w / 2, CORNICE - .66f}, {u - w / 2 + .07f, CORNICE - .66f}};
            const Ring arch = a.over(4);
            r.insert(r.end(), arch.begin() + 1, arch.end() - 1);
            r.push_back({u + w / 2 - .07f, CORNICE - .66f});
            r.push_back({u + w / 2, CORNICE - .66f});
            r.push_back({u + w / 2, CORNICE - .12f});
            plate(m, f, r, {}, in ? -SET : 0, in ? -SET + .16f : .08f, M_GRANITE, STONE);
        }
    }
    portal();
    gable();
    tower(1);
    tower(-1);
}

void Church::portal() const {
    const float S = SET;
    // the arch: rings of moulding, each a little farther out and nearer
    std::vector<vec2> pro = {{0, -1.02f}, {0, -.84f}};
    for (int k = 0; k < 5; k++) {
        const float x = -.31f * float(k), y = -.84f + .2f * float(k);
        pro.insert(pro.end(), {{x - .05f, y + .02f},
                               {x - .1f, y + .09f},
                               {x - .18f, y + .11f},
                               {x - .23f, y + .06f},
                               {x - .27f, y + .1f},
                               {x - .31f, y + .2f}});
    }
    pro.insert(pro.end(), {{-SPLAY + .02f, .2f}, {-SPLAY, .14f}, {-SPLAY, 0}});
    const Plane f = face({0, S}, {1, S});
    Ring over = DOOR.over(12);
    over.erase(over.begin());
    over.pop_back();
    sweep(m, f, over, false, pro, M_GRANITE, STONE);
    // jambs in steps, with a free column in each of the outer three
    const Ring step = {{-DOOR.half - SPLAY, S - .16f}, {-DOOR.half - 1.5f, S - .16f}, {-DOOR.half - 1.5f, S + .04f},
                       {-DOOR.half - 1.18f, S + .04f}, {-DOOR.half - 1.18f, S + .3f}, {-DOOR.half - .86f, S + .3f},
                       {-DOOR.half - .86f, S + .56f},  {-DOOR.half - .54f, S + .56f}, {-DOOR.half - .54f, S + .7f},
                       {-DOOR.half - .36f, S + .7f},   {-DOOR.half - .36f, S + .82f}, {-DOOR.half - .18f, S + .82f},
                       {-DOOR.half - .18f, S + .92f},  {-DOOR.half, S + .92f},        {-DOOR.half, S + 1.1f}};
    for (int k = 0; k < 2; k++) {
        const float side = k ? 1.f : -1.f;
        const Ring j = k ? flip(step) : step;
        wall(j, .3f, 4.34f);
        course(j, {{.1f, -.4f}, {.1f, .3f}, {.14f, .34f}, {.14f, .42f}, {.03f, .52f}, {0, .54f}});
        course(j, {{0, 4.2f}, {.03f, 4.24f}, {.03f, 4.3f}, {.12f, 4.42f}, {.12f, 4.54f}, {-.12f, 4.56f}});
        for (int c = 0; c < 3; c++) {
            const vec2 at(side * (DOOR.half + 1.36f - .32f * float(c)), S - .07f + .26f * float(c));
            lathe(at,
                  {{.13f, .3f},
                   {.13f, .62f},
                   {.15f, .66f},
                   {.15f, .72f},
                   {.1f, .78f},
                   {.12f, .82f},
                   {.085f, .88f},
                   {.08f, 3.86f},
                   {.105f, 3.9f},
                   {.105f, 3.95f},
                   {.085f, 3.98f},
                   {.1f, 4.1f},
                   {.15f, 4.26f},
                   {.15f, 4.36f}},
                  12, M_GRANITE, PALE);
        }
        // a pier with a pinnacle on either side
        const float x = side * (DOOR.half + SPLAY + .33f);
        const Ring pier = rect(x - .33f, x + .33f, S - .4f, S + .1f);
        block(pier, -.4f, 4.62f);
        course(pier, {{.08f, -.4f}, {.08f, .3f}, {.12f, .36f}, {.12f, .44f}, {0, .54f}}, true);
        course(pier, {{0, 4.5f}, {.12f, 4.64f}, {.12f, 4.76f}, {-.04f, 4.84f}}, true);
        const Ring box = rect(x - .28f, x + .28f, S - .35f, S + .1f);
        block(box, 4.8f, 5.62f);
        course(box, {{0, 5.5f}, {.07f, 5.58f}, {.07f, 5.68f}, {-.02f, 5.74f}}, true);
        spike({x, S - .12f}, .235f, 5.7f, 7.95f);
        plate(m, face({x - .235f, S - .355f}, {x + .235f, S - .355f}), {{0, 5.7f}, {.47f, 5.7f}, {.235f, 6.15f}}, {},
              -.1f, .02f, M_GRANITE, STONE);
    }
    // doorstep, leaves of wood, and glass behind iron scrolls above them
    block(rect(-1.5f, 1.5f, S - .2f, S + 1.1f), -.4f, .06f, STONE);
    const Plane d = face({-DOOR.half, S + .98f}, {DOOR.half, S + .98f});
    const float W = 2 * DOOR.half;
    plate(m, d, rect(0, W, .06f, 4.3f), {}, 0, 0, M_WOOD, WOODEN);
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 4; j++) {
                const float u0 = .1f + 1.3f * float(k) + .56f * float(i), z0 = .3f + float(j) * 1.0f;
                sweep(m, d, backwards(rect(u0 + .06f, u0 + .44f, z0 + .06f, z0 + .8f)), true,
                      {{0, .004f}, {-.03f, .035f}, {-.06f, .03f}, {-.08f, 0}}, M_WOOD, WOODEN.scale(.86f));
            }
    plate(m, d, rect(W / 2 - .05f, W / 2 + .05f, .06f, 4.3f), {}, 0, .05f, M_WOOD, WOODEN.scale(.92f));
    plate(m, d, rect(-.05f, W + .05f, 4.28f, 4.56f), {}, -.05f, .12f, M_WOOD, WOODEN);
    Arch g = DOOR;
    g.c = DOOR.half;
    g.foot = 4.5f;
    plate(m, d, g.ring(12), {}, -.02f, -.02f, M_STAINED, GLASS, 1.2f);
    sweep(m, d, Arch(g).grown(-.14f, -.06f).over(12), true, {{0, 0}, {0, .04f}, {-.03f, .04f}, {-.03f, 0}}, M_PLAIN,
          IRONWORK);
    plate(m, d, circle({g.c, 5.32f}, .42f, 24), {circle({g.c, 5.32f}, .38f, 24)}, 0, .04f, M_PLAIN, IRONWORK);
    for (int k = 0; k < 9; k++) {  // scrolls round it
        const float a = PI * (float(k) + .5f) / 9;
        const vec2 dir(std::cos(a), std::sin(a));
        vec2 at = vec2(g.c, 5.32f) + dir * .42f;
        float turn = 0;
        for (int i = 0; i < 9; i++) {
            const float b = a + (k % 2 ? 1.f : -1.f) * turn;
            const vec2 next = at + vec2(std::cos(b), std::sin(b)) * (.14f - .009f * float(i));
            if (std::fabs(next.x - g.c) > 1.1f || next.y > 6.05f - std::fabs(next.x - g.c) * .75f) break;
            m.tube(d.P(at, .02f), d.P(next, .02f), .009f, .009f, 5, M_PLAIN, IRONWORK);
            at = next;
            turn += .28f + .09f * float(i);
        }
    }
}

// The gable between the towers, open under its edge, with Our Lady on top.
void Church::gable() const {
    const float X = 5.95f, z0 = CORNICE + .6f, foot = 15.3f, top = 18.3f, slope = (top - foot) / X;
    const Plane f = face({-X, 0}, {X, 0});
    const Ring shape = {{0, z0}, {2 * X, z0}, {2 * X, foot}, {X, top}, {0, foot}};
    std::vector<Ring> holes;
    auto edge = [&](float u) { return top - slope * std::fabs(u - X); };
    for (int k = -5; k <= 5; k++) {
        const float u = X + .98f * float(k);
        holes.push_back(rounded({u, edge(u) - .6f - (k ? 0 : .12f)}, .27f));
    }
    plate(m, f, shape, holes, -.45f, -.05f, M_GRANITE, STONE, 1, true);
    sweep(m, f, {{2 * X, foot}, {X, top}, {0, foot}}, false,
          {{-.16f, -.05f}, {-.13f, .02f}, {-.04f, .1f}, {.04f, .16f}, {.04f, .24f}, {.1f, .24f}, {.1f, -.6f}},
          M_GRANITE, WORN);
    // the sunken field below, and the carving in it
    const float in = 1.12f, u0 = X - (top - in - z0) / slope, u1 = X + (top - in - z0) / slope;
    sweep(m, f, backwards({{u0, z0}, {u1, z0}, {X, top - in}}), true,
          {{0, -.05f}, {0, .0f}, {-.06f, .07f}, {-.13f, .07f}, {-.17f, -.05f}}, M_GRANITE, STONE);
    const vec2 c(X, z0 + 1.15f);
    plate(m, f, circle(c, .62f, 26), {}, -.05f, .02f, M_GRANITE, STONE);
    for (int k = 0; k < 22; k++) {  // rays
        const float a = 2 * PI * float(k) / 22, r = k % 2 ? .92f : .8f;
        const vec2 d(std::cos(a), std::sin(a)), e = perpL(d) * .055f;
        plate(m, f, {c + d * .5f - e, c + d * r, c + d * .5f + e}, {}, -.05f, .05f, M_GRANITE, STONE);
    }
    Ring shield;
    for (int k = 0; k < 26; k++) {
        const float a = 2 * PI * float(k) / 26;
        shield.push_back(c + vec2(.4f * std::cos(a), .54f * std::sin(a)));
    }
    plate(m, f, shield, {}, -.05f, .1f, M_GRANITE, PALE);
    sweep(m, f, backwards(shield), true, {{.04f, .1f}, {.02f, .15f}, {-.05f, .15f}, {-.07f, .02f}}, M_GRANITE, STONE);
    plate(m, f,
          {{c.x - .27f, c.y + .56f},
           {c.x + .27f, c.y + .56f},
           {c.x + .34f, c.y + .84f},
           {c.x + .16f, c.y + .72f},
           {c.x, c.y + .92f},
           {c.x - .16f, c.y + .72f},
           {c.x - .34f, c.y + .84f}},
          {}, -.05f, .13f, M_GRANITE, PALE);
    for (int side = -1; side <= 1; side += 2)  // a branch on either side
        for (int k = 0; k < 9; k++) {
            const float t = float(k) / 9, x = (.95f + 1.9f * t) * float(side),
                        z = .1f + .34f * std::sin(t * 2.6f) - .42f * t;
            for (int l = -1; l <= 1; l += 2) {
                const float a = (side > 0 ? 0 : PI) + float(l * side) * .75f;
                const vec2 o = c + vec2(x, z), d(std::cos(a), std::sin(a)), e = perpL(d);
                const float s = .34f - .14f * t;
                plate(m, f, {o, o + d * s * .5f - e * s * .24f, o + d * s, o + d * s * .5f + e * s * .24f}, {}, -.05f,
                      .05f + .02f * float(k % 2), M_GRANITE, STONE);
            }
        }
    // pedestal
    const Ring ped = rect(-.74f, .74f, -.35f, .95f);
    block(ped, top - .75f, 19.45f, STONE);
    course(ped, {{.1f, top - .3f}, {.1f, top + .12f}, {0, top + .22f}}, true);
    course(ped, {{0, 19.1f}, {.08f, 19.2f}, {.14f, 19.3f}, {.14f, 19.45f}, {-.1f, 19.5f}}, true);
    block(rect(-.6f, .6f, -.2f, .8f), 19.4f, 19.58f, STONE);
    const float size = 1.42f, z1 = 19.56f;
    ourLady(m, p.P({0, .3f}, z1), -NORTH, size, true, Color(206, 199, 184));
    lathe({.045f, .285f},
          {{.115f, z1 + 2.0f * size},
           {.13f, z1 + 2.03f * size},
           {.13f, z1 + 2.05f * size},
           {.12f, z1 + 2.055f * size},
           {.17f, z1 + 2.13f * size},
           {.02f, z1 + 2.115f * size}},
          24, M_CARVED, Color(206, 199, 184),
          [&](float a, float z) { return z > z1 + 2.1f * size ? 1 + .16f * std::sin(a * 8) : 1.f; });
}

void Church::tower(float side) const {
    const float c = 8.475f * side, h = 2.525f, mid = DEEP / 2, Z = BASE, IMPOST = 18.35f, TOP = 20.45f, PAR = 21.15f,
                ROOFZ = 21.95f;
    // the blocking course under the belfry
    const Ring base = rect(c - h - .02f, c + h + .02f, mid - h, mid + h);
    {
        Ring r = base;
        r.push_back(r[0]);
        wall(r, CORNICE - 1.5f, Z - .22f);
    }
    course(base, {{0, Z - .22f}, {.1f, Z - .14f}, {.16f, Z - .1f}, {.16f, Z}, {-.12f, Z + .04f}}, true, WORN);
    block(rect(c - h, c + h, mid - h, mid + h), Z - .1f, Z + .02f, WORN);
    const float hb = h - .06f;
    const Ring b = rect(c - hb, c + hb, mid - hb, mid + hb);
    const Arch open(hb, .65f, Z + .2f, IMPOST, 19.45f);
    for (size_t i = 0; i < 4; i++) {
        const vec2 A = b[i], B = b[(i + 1) % 4];
        const Plane f = face(A, B);
        strip(f, rect(0, 2 * hb, Z, TOP), {open.ring()}, -.55f, 0, STONE, true, false);
        for (float u : {0.f, 2 * hb - .78f}) strip(f, rect(u, u + .78f, Z, TOP), {}, 0, .07f, STONE);
        // moulding round the opening
        Ring over = open.over(8);
        sweep(m, f, over, false, {{0, 0}, {-.05f, .05f}, {-.16f, .05f}, {-.2f, -.0f}}, M_GRANITE, STONE);
        Arch hood = open.grown(.34f, 0);
        hood.foot = IMPOST;
        sweep(m, f, hood.over(8), false, {{0, 0}, {.02f, .1f}, {-.08f, .13f}, {-.12f, .08f}, {-.12f, 0}}, M_GRANITE,
              STONE);
        plate(m, f, rect(open.c - .8f, open.c + .8f, Z + .02f, Z + .2f), {}, -.6f, .1f, M_GRANITE, STONE);
        // the band where the arch begins
        for (int k = 0; k < 2; k++) {
            const float u0 = k ? open.c + .99f : -.02f, u1 = k ? 2 * hb + .02f : open.c - .99f;
            plate(m, f, rect(u0, u1, IMPOST - .08f, IMPOST + .1f), {}, 0, .13f, M_GRANITE, STONE);
        }
        // corbels and the pierced parapet
        for (int k = 0; k < 11; k++) {
            const float u = .24f + (2 * hb - .48f) * float(k) / 10;
            plate(m, f, rect(u - .07f, u + .07f, TOP - .34f, TOP + .02f), {}, 0, .16f, M_GRANITE, STONE);
        }
        std::vector<Ring> holes;
        for (int k = 0; k < 8; k++) holes.push_back(rounded({.42f + (2 * hb - .84f) * float(k) / 7, PAR + .4f}, .2f));
        plate(m, f, rect(0, 2 * hb, PAR, ROOFZ - .1f), holes, -.2f, 0, M_GRANITE, STONE, 1, true);
    }
    course(b,
           {{0, TOP - .05f},
            {.1f, TOP + .05f},
            {.1f, TOP + .16f},
            {.24f, TOP + .3f},
            {.34f, TOP + .38f},
            {.34f, TOP + .52f},
            {.4f, TOP + .58f},
            {.4f, TOP + .64f},
            {-.25f, PAR + .02f}},
           true, WORN);
    course(b,
           {{-.22f, ROOFZ - .12f},
            {.06f, ROOFZ - .12f},
            {.06f, ROOFZ - .02f},
            {-.02f, ROOFZ + .04f},
            {-.22f, ROOFZ + .04f}},
           true);
    block(b, TOP, PAR + .06f, WORN, M_GRANITE, true);  // floor of the roof, ceiling of the belfry
    // eight-sided spire with small windows
    const float r0 = 1.72f, r1 = .1f, z0 = PAR + .05f, z1 = 29.7f, k0 = std::tan(PI / 8);
    for (int k = 0; k < 8; k++) {
        const float a = PI / 4 * float(k);
        const vec2 d(std::cos(a), std::sin(a)), e = perpL(d), at(c, mid);
        const vec2 A = at + d * r0 - e * (r0 * k0), B = at + d * r0 + e * (r0 * k0), T = at + d * r1;
        Plane f;
        f.o = p.P(A, z0);
        f.x = normalize(p.P(B, z0) - f.o);
        f.y = normalize(p.P(T, z1) - p.P((A + B) / 2, z0));
        f.t = cross(f.x, f.y);
        const float w0 = 2 * r0 * k0, w1 = 2 * r1 * k0, L = length(p.P(T, z1) - p.P((A + B) / 2, z0));
        std::vector<Ring> holes;
        const Arch win(w0 / 2, .21f, 2.35f, 3.35f, 3.72f);
        if (k % 2 == 0) {
            holes.push_back(win.ring(5));
            sweep(m, f, win.over(5), true, {{0, -.02f}, {0, .05f}, {-.09f, .05f}, {-.09f, 0}}, M_GRANITE, STONE);
        }
        strip(f, {{0, 0}, {w0, 0}, {w0 / 2 + w1 / 2, L}, {w0 / 2 - w1 / 2, L}}, holes, -.16f, 0, WORN, true, false);
        m.tube(p.P(B, z0), p.P(at + d * r1 + e * (r1 * k0), z1), .075f, .035f, 6, M_GRANITE, WORN);
    }
    lathe({c, mid},
          {{.1f, z1 - .3f},
           {.24f, z1 - .16f},
           {.26f, z1 - .02f},
           {.14f, z1 + .06f},
           {.12f, z1 + .3f},
           {.22f, z1 + .46f},
           {.25f, z1 + .66f},
           {.2f, z1 + .86f},
           {.09f, z1 + .98f},
           {.08f, z1 + 1.1f},
           {.15f, z1 + 1.22f},
           {.16f, z1 + 1.34f},
           {.07f, z1 + 1.46f},
           {.01f, z1 + 1.5f}},
          14, M_GRANITE, WORN);
    const float zc = z1 + 1.45f;  // iron cross
    bar({c, mid}, zc, {c, mid}, zc + 2.1f, .024f, M_STEEL, IRONWORK);
    bar({c - .5f, mid}, zc + 1.35f, {c + .5f, mid}, zc + 1.35f, .024f, M_STEEL, IRONWORK);
    for (int k = 0; k < 4; k++) {
        const vec2 q(k & 1 ? 1.f : -1.f, k & 2 ? 1.f : -1.f);
        const vec2 at = vec2(c, mid) + q * (hb - .16f);
        block(rect(at.x - .3f, at.x + .3f, at.y - .3f, at.y + .3f), PAR, ROOFZ + .12f);
        spike(at, .25f, ROOFZ + .1f, 24.75f, WORN);
    }
    // the bell with its green yoke
    const vec2 at(c, mid - .9f);
    lathe(at,
          {{.47f, 16.6f},
           {.49f, 16.62f},
           {.42f, 16.74f},
           {.35f, 16.95f},
           {.3f, 17.2f},
           {.27f, 17.38f},
           {.16f, 17.46f},
           {0, 17.48f}},
          20, M_STEEL, Color(108, 116, 92));
    lathe(at, {{0, 16.75f}, {.44f, 16.62f}}, 20, M_PLAIN, Color(40, 42, 36));
    const Plane f = face({c - 1, at.y - .1f}, {c + 1, at.y - .1f});
    plate(m, f,
          {{.42f, 17.55f},
           {1.58f, 17.55f},
           {1.5f, 17.75f},
           {1.22f, 17.85f},
           {1.16f, 18.2f},
           {.84f, 18.2f},
           {.78f, 17.85f},
           {.5f, 17.75f}},
          {}, -.2f, 0, M_PLAIN, Color(54, 104, 86), 1, true);
    bar({c - 1.95f, at.y}, 17.62f, {c + 1.95f, at.y}, 17.62f, .035f, M_STEEL, IRONWORK);
}

// ---------------------------------------------------------------- the nave
const float NAVE = 6.1f, NAVE_END = 28.9f, BLOCK = 8.8f, TS = 31.9f, TN = 41.3f, ARM = 13.6f;
const std::vector<vec2> EAVES = {{0, 11.7f},     {.08f, 11.8f},  {.08f, 11.98f}, {.26f, 12.2f},
                                 {.36f, 12.28f}, {.36f, 12.48f}, {.05f, 12.62f}, {.05f, 13.28f},
                                 {.12f, 13.33f}, {.12f, 13.44f}, {-.3f, 13.48f}, {-.3f, 12.9f}};
const Color DARK(128, 121, 106);  // rain and lichen on the cornices

void Church::nave() const {
    for (int side = 0; side < 2; side++) {
        auto on = [&](const Ring& r) { return side ? flip(r) : r; };
        Ring line = {{NAVE, DEEP - SET}};
        for (int k = 0; k < 5; k++) {
            const float c = 9.4f + 3.9f * float(k);
            for (vec2 q :
                 {vec2(NAVE, c - .72f), vec2(NAVE + .5f, c - .72f), vec2(NAVE + .5f, c + .72f), vec2(NAVE, c + .72f)})
                line.push_back(q);
        }
        line.push_back({NAVE, NAVE_END});
        const Ring run = on(line);
        for (size_t i = 0; i + 1 < run.size(); i++) {
            const vec2 a = run[i], b = run[i + 1];
            const bool white = std::fabs(a.x) == NAVE && std::fabs(b.x) == NAVE;
            if (!white) {
                wall({a, b}, .5f, 11.75f);
                continue;
            }
            const int k = int(std::lround(((a.y + b.y) / 2 - 7.2f) / 3.9f));
            const Plane f = face(a, b);
            const float L = length(b - a), u = std::fabs(7.45f + 3.9f * float(k) - a.y);
            const Arch w(u, .48f, 5.75f, 9.5f, 10.65f);
            std::vector<Ring> holes = {hole(w, .29f)};
            lancet(f, w, .29f);
            if (k == 1) {  // the side door
                const Arch d(u, .64f, .1f, 3.65f, 4.8f);
                holes.push_back(d.grown(.46f, .4f).ring());
                sweep(m, f, d.over(), false,
                      {{0, -.45f},
                       {0, -.3f},
                       {-.05f, -.26f},
                       {-.12f, -.24f},
                       {-.16f, -.14f},
                       {-.24f, -.12f},
                       {-.28f, -.02f},
                       {-.36f, .06f},
                       {-.44f, .08f},
                       {-.48f, .06f},
                       {-.48f, 0}},
                      M_GRANITE, STONE);
                plate(m, f, d.ring(), {}, -.4f, -.4f, M_WOOD, Color(38, 46, 42));
                plate(m, f, rect(u - .03f, u + .03f, .1f, 4.6f), {}, -.4f, -.37f, M_WOOD, Color(30, 36, 33));
                for (int s = 0; s < 2; s++)
                    for (int j = 0; j < 3; j++)
                        sweep(m, f,
                              backwards(rect(u - .54f + .6f * float(s), u - .06f + .6f * float(s),
                                             .35f + 1.15f * float(j), 1.3f + 1.15f * float(j))),
                              true, {{0, -.4f}, {-.02f, -.375f}, {-.05f, -.38f}, {-.06f, -.4f}}, M_WOOD,
                              Color(34, 41, 37));
            }
            plate(m, f, rect(0, L, .5f, 11.75f), holes, 0, 0, M_PLASTER, LIME);
        }
        // the foot runs round the buttresses and stops at the door
        const float dc = 11.35f;
        const std::vector<vec2> foot = {{.07f, -.7f}, {.07f, .5f}, {0, .6f}};
        Ring a, b;
        for (vec2 q : line) (q.y < dc ? a : b).push_back(q);
        a.push_back({NAVE, dc - 1.1f});
        b.insert(b.begin(), {NAVE, dc + 1.1f});
        course(on(a), foot);
        course(on(b), foot);
        block(on(rect(NAVE - .5f, NAVE + .3f, dc - .72f, dc + .72f)), -.4f, .1f);
        course(run, EAVES, false, DARK);
        for (int k = 0; k < 5; k++) {
            const float c = 9.4f + 3.9f * float(k);
            const Ring cap = on(rect(NAVE - .35f, NAVE + .58f, c - .8f, c + .8f));
            block(cap, 13.2f, 13.86f, DARK);
            course(cap, {{0, 13.7f}, {.09f, 13.8f}, {.09f, 13.92f}, {-.4f, 14.02f}}, true, DARK);
        }
        // the lower block in the corner before the transept
        const Ring s = on({{NAVE, NAVE_END}, {7.85f, NAVE_END}, {BLOCK, NAVE_END}, {BLOCK, NAVE_END + 1}, {BLOCK, TS}});
        for (size_t i = 0; i + 1 < s.size(); i++) {
            const vec2 A = s[i], B = s[i + 1];
            const bool window = A.y == B.y && std::min(std::fabs(A.x), std::fabs(B.x)) == NAVE;
            if (window) {
                const Plane f = face(A, B);
                const float L = length(B - A), u = side ? L - .88f : .88f;
                const Arch w(u, .36f, 5.75f, 9.7f, 10.65f);
                lancet(f, w, .24f);
                plate(m, f, rect(0, L, .5f, 11.75f), {hole(w, .24f)}, 0, 0, M_PLASTER, LIME);
            } else if (std::fabs(A.x) == BLOCK && std::max(A.y, B.y) == TS) wall({A, B}, .5f, 11.75f, false);
            else {
                wall({A, B}, .5f, 11.75f);
                const Plane f = face(A, B);
                strip(f, rect(0, length(B - A), .5f, 11.75f), {}, 0, .06f, STONE);
            }
        }
        course(s, foot);
        course(s, EAVES, false, DARK);
        const float x = side ? -1.f : 1.f;
        pinnacle({x * (BLOCK - .42f), NAVE_END + .5f}, .36f, 13.3f, 15.1f, 17.35f);
        // its little roof of tiles against the wall of the lantern
        const Ring r = M(on(rect(NAVE - 1.2f, BLOCK - .4f, NAVE_END + .5f, TS + 1)));
        const vec2 lo0 = side ? r[1] : r[0], lo1 = side ? r[0] : r[1];
        const vec2 hi0 = side ? r[2] : r[3], hi1 = side ? r[3] : r[2];
        roofQuad(m, toWorld(side ? lo1 : lo0, LEVEL + 13), toWorld(side ? lo0 : lo1, LEVEL + 13),
                 toWorld(side ? hi0 : hi1, LEVEL + 14.6f), toWorld(side ? hi1 : hi0, LEVEL + 14.6f), ROOF);
    }
    gableRoof(m, M({0, (DEEP + NAVE_END + 2) / 2}), NORTH, (NAVE_END + 2 - DEEP) / 2 + .6f, NAVE - .25f, 0, 0,
              LEVEL + 12.85f, .46f, ROOF, STONE, LIME);
}

// A parapet pierced by lozenges, between two points of the plan.
static void pierced(const Church& c, vec2 a, vec2 b, float z0, float z1, float step, Color col) {
    const Plane f = face(a, b);
    const float L = length(b - a);
    const int n = std::max(1, int(std::lround(L / step)));
    std::vector<Ring> holes;
    for (int k = 0; k < n; k++) holes.push_back(rounded({L * (float(k) + .5f) / float(n), (z0 + z1) / 2 - .03f}, .23f));
    plate(c.m, f, rect(0, L, z0, z1), holes, -.26f, 0, M_GRANITE, col, 1, true);
    plate(c.m, f, rect(-.02f, L + .02f, z1 - .02f, z1 + .13f), {}, -.34f, .08f, M_GRANITE, col, 1, true);
}

void Church::transept() const {
    const float z0 = 13.35f, zp = 14.07f, zt = 15.2f;
    const std::vector<vec2> eaves = {{0, z0 - .05f},    {.08f, z0 + .05f}, {.08f, z0 + .2f}, {.24f, z0 + .36f},
                                     {.32f, z0 + .42f}, {.32f, z0 + .58f}, {.02f, zp},       {-.3f, zp + .02f}};
    for (int side = 0; side < 2; side++) {
        auto on = [&](const Ring& r) { return side ? flip(r) : r; };
        const float x = side ? -1.f : 1.f, P = 1.1f, B = ARM - .16f, S = TS + .16f, N = TN - .16f;
        // south wall, pier, gable wall, pier, north wall
        wall(on({{BLOCK, S}, {ARM - P, S}}), .5f, z0, false);
        wall(on({{ARM - P, S}, {ARM - P, TS}, {ARM, TS}, {ARM, TS + P}, {B, TS + P}}), .5f, z0);
        wall(on({{B, TN - P}, {ARM, TN - P}, {ARM, TN}, {ARM - P, TN}, {ARM - P, N}}), .5f, z0);
        wall(on({{ARM - P, N}, {5.2f, N}}), 3, z0, false);
        const Ring g = on({{B, TS + P}, {B, TN - P}});
        const Plane f = face(g[0], g[1]);
        const float L = length(g[1] - g[0]);
        const vec2 c(L / 2, 10.45f);
        plate(m, f, rect(0, L, .5f, z0), {circle(c, 1.66f, 36)}, 0, 0, M_PLASTER, LIME);
        wheel(f, c, 1.68f, .98f, 6, .45f);
        const Ring all = on({{BLOCK, S},
                             {ARM - P, S},
                             {ARM - P, TS},
                             {ARM, TS},
                             {ARM, TS + P},
                             {B, TS + P},
                             {B, TN - P},
                             {ARM, TN - P},
                             {ARM, TN},
                             {ARM - P, TN},
                             {ARM - P, N},
                             {5.2f, N}});
        course(all, {{.07f, -.7f}, {.07f, .5f}, {0, .6f}});
        course(all, eaves);
        const std::vector<vec2> band = {
            {0, STRING - .02f}, {.12f, STRING + .08f}, {.12f, STRING + .18f}, {0, STRING + .26f}};
        const float mid = (TS + TN) / 2;
        course(on({{ARM - P, S}, {ARM - P, TS}, {ARM, TS}, {ARM, TS + P}, {B, TS + P}, {B, mid - 1.68f}}), band);
        course(on({{B, mid + 1.68f}, {B, TN - P}, {ARM, TN - P}, {ARM, TN}, {ARM - P, TN}, {ARM - P, N}}), band);
        // parapets, corner pinnacles and the gable with its cross
        for (int s = 0; s < 2; s++) {
            const float y = s ? TN - .12f : TS + .12f;
            const Ring q = on(s ? Ring{{ARM - .7f, y}, {5.4f, y}} : Ring{{5.4f, y}, {ARM - .7f, y}});
            pierced(*this, q[0], q[1], zp - .02f, zt, .98f, STONE);
            pinnacle({x * (ARM - .42f), y + (s ? -.3f : .3f)}, .36f, zp - .05f, 15.65f, 17.6f);
        }
        const Ring e = on({{ARM - .05f, TS + .7f}, {ARM - .05f, TN - .7f}});
        const Plane h = face(e[0], e[1]);
        const float W = length(e[1] - e[0]), top = 17.2f, slope = (top - 14.75f) / (W / 2);
        const Ring tri = {{0, zp}, {W, zp}, {W, 14.75f}, {W / 2, top}, {0, 14.75f}};
        std::vector<Ring> holes;
        for (int k = -3; k <= 3; k++)
            if (k)
                holes.push_back(
                    rounded({W / 2 + 1.02f * float(k), top - slope * std::fabs(1.02f * float(k)) - .52f}, .2f));
        const float in = 1.0f, half = (top - in - zp - .15f) / slope;
        plate(m, h, tri, holes, -.4f, -.02f, M_GRANITE, STONE, 1, true);
        sweep(m, h, {{W, 14.75f}, {W / 2, top}, {0, 14.75f}}, false,
              {{-.14f, -.02f}, {-.1f, .06f}, {.03f, .14f}, {.03f, .22f}, {.09f, .22f}, {.09f, -.5f}}, M_GRANITE, STONE);
        const Ring field = {{W / 2 - half, zp + .15f}, {W / 2 + half, zp + .15f}, {W / 2, top - in}};
        plate(m, h, field, {}, -.02f, .0f, M_PLASTER, LIME);
        sweep(m, h, backwards(field), true, {{0, 0}, {0, .06f}, {-.12f, .06f}, {-.14f, -.02f}}, M_GRANITE, STONE);
        plate(m, h, rect(W / 2 - .06f, W / 2 + .06f, zp + .5f, zp + 1.35f), {}, 0, .1f, M_GRANITE, STONE);
        plate(m, h, rect(W / 2 - .3f, W / 2 + .3f, zp + .95f, zp + 1.07f), {}, 0, .1f, M_GRANITE, STONE);
        for (int s = -1; s <= 1; s += 2)
            for (int k = 0; k < 6; k++) {
                const vec2 o(W / 2 + float(s) * (.1f + .22f * float(k)),
                             zp + .5f - .05f * float(k) + .12f * std::sin(float(k)));
                const vec2 d = normalize(vec2(float(s), .7f * std::cos(float(k) * 2.3f))), ee = perpL(d);
                plate(m, h, {o, o + d * .13f - ee * .07f, o + d * .28f, o + d * .13f + ee * .07f}, {}, 0, .08f,
                      M_GRANITE, STONE);
            }
        const vec2 at(x * (ARM - .25f), mid);
        block(rect(at.x - .24f, at.x + .24f, at.y - .24f, at.y + .24f), top - .3f, top + .35f);
        course(rect(at.x - .24f, at.x + .24f, at.y - .24f, at.y + .24f),
               {{0, top + .2f}, {.06f, top + .28f}, {.06f, top + .36f}, {-.1f, top + .42f}}, true);
        const Plane cr = face(on({{at.x * x, at.y - 1}, {at.x * x, at.y + 1}})[0],
                              on({{at.x * x, at.y - 1}, {at.x * x, at.y + 1}})[1]);
        const float q = top + .36f;
        plate(m, cr,
              {{.92f, q},
               {1.08f, q},
               {1.08f, q + .95f},
               {1.45f, q + .92f},
               {1.45f, q + 1.13f},
               {1.08f, q + 1.1f},
               {1.1f, q + 1.6f},
               {.9f, q + 1.6f},
               {.92f, q + 1.1f},
               {.55f, q + 1.13f},
               {.55f, q + .92f},
               {.92f, q + .95f}},
              {}, -.08f, .08f, M_GRANITE, STONE, 1, true);
        gableRoof(m, M({x * (ARM / 2 + 2.4f), mid}), EAST, ARM / 2 - 2.65f, (TN - TS) / 2 - .35f, 0, 0,
                  LEVEL + zp - .25f, .55f, ROOF, STONE, STONE);
    }
}

// ---------------------------------------------------------------- the octagon over the crossing
void Church::lantern() const {
    const float A = 6.05f, OUT = A + .1f, K = std::tan(PI / 8), z0 = 13.2f, z1 = 21.8f, strip = .45f;
    const vec2 c(0, 36.6f);
    Ring line;
    std::vector<vec2> corners;
    auto spot = [&](int k, float apothem, float along) {
        const float a = PI / 4 * float(k);
        const vec2 d(std::cos(a), std::sin(a));
        return c + d * apothem + perpL(d) * along;
    };
    for (int k = 0; k < 8; k++) {
        const float w = A * K, o = OUT * K;
        const vec2 a = spot(k, OUT, -o), a1 = spot(k, OUT, -w + strip), a2 = spot(k, A, -w + strip),
                   b2 = spot(k, A, w - strip), b1 = spot(k, OUT, w - strip), b = spot(k, OUT, o);
        corners.push_back(a);
        for (vec2 q : {a, a1, a2, b2, b1}) line.push_back(q);
        wall({a, a1, a2}, z0, z1);
        wall({b2, b1, b}, z0, z1);
        const Plane f = face(a2, b2);
        const float L = length(b2 - a2), u = L / 2;
        if (k % 2 == 0) {
            const Arch w0(u, .84f, 16.8f, 19.1f, 20.15f);
            plate(m, f, rect(0, L, z0, z1), {w0.grown(.26f).ring()}, 0, 0, M_PLASTER, LIME);
            sweep(m, f, w0.over(8), true,
                  {{0, -.4f}, {0, -.2f}, {-.1f, -.08f}, {-.1f, 0}, {-.16f, .06f}, {-.25f, .06f}, {-.28f, 0}}, M_GRANITE,
                  STONE);
            const Arch l(u - .39f, .3f, 16.95f, 18.4f, 18.9f), r(u + .39f, .3f, 16.95f, 18.4f, 18.9f);
            plate(m, f, w0.ring(8), {l.ring(5), r.ring(5), foiled({u, 19.37f}, .36f, 4)}, -.4f, -.3f, M_GRANITE, PALE,
                  1, false, false);
            plate(m, f, w0.ring(8), {}, -.46f, -.46f, M_STAINED, GLASS, 1.6f);
        } else {
            const vec2 q(u, 18.7f);
            plate(m, f, rect(0, L, z0, z1), {circle(q, 1.34f, 36)}, 0, 0, M_PLASTER, LIME);
            wheel(f, q, 1.36f, .86f, 4, .4f);
        }
    }
    course(line,
           {{0, z1 - .25f},
            {.08f, z1 - .15f},
            {.08f, z1},
            {.22f, z1 + .16f},
            {.32f, z1 + .22f},
            {.32f, z1 + .4f},
            {.38f, z1 + .46f},
            {.38f, z1 + .52f},
            {-.6f, z1 + .58f}},
           true);
    // the balustrade with a pinnacle on every corner
    const float zb = z1 + .55f, zr = 23.4f, B = A + .12f;
    for (int k = 0; k < 8; k++) {
        const vec2 a = spot(k, B, -B * K), b = spot(k, B, B * K);
        const Plane f = face(a, b);
        const float L = length(b - a), u0 = .42f, w = (L - 2 * u0) / 10;
        std::vector<Ring> holes;
        for (int i = 0; i < 10; i++)
            holes.push_back(Arch(u0 + w * (float(i) + .5f), .15f, zb + .16f, zb + .5f, zb + .74f).ring(4));
        plate(m, f, rect(.2f, L - .2f, zb, zr - .12f), holes, -.24f, -.08f, M_GRANITE, STONE, 1, true);
        plate(m, f, rect(.1f, L - .1f, zr - .13f, zr + .02f), {}, -.32f, .0f, M_GRANITE, STONE, 1, true);
        const vec2 at = mix(a, c, .03f);
        pinnacle(at, .25f, zb - .1f, 23.85f, 25.75f, STONE);
    }
    {
        Ring floor;
        for (int k = 0; k < 8; k++) floor.push_back(spot(k, B, -B * K));
        block(floor, z1 + .3f, zb + .05f, WORN);
    }
    // a pyramid of sheet metal in eight faces, with ribs, and its cap
    const float r0 = 4.75f, r1 = .74f, zf = zb + .05f, zc = 32.2f;
    for (int k = 0; k < 8; k++) {
        const vec2 a = spot(k, r0, -r0 * K), b = spot(k, r0, r0 * K), a1 = spot(k, r1, -r1 * K),
                   b1 = spot(k, r1, r1 * K);
        const vec3 P0 = p.P(a, zf), P1 = p.P(b, zf), P2 = p.P(b1, zc), P3 = p.P(a1, zc),
                   n = normalize(cross(P1 - P0, P3 - P0));
        const int cuts = 7;
        for (int i = 0; i < cuts; i++) {
            const float t0 = float(i) / cuts, t1 = float(i + 1) / cuts;
            const Color tone = SHEET.scale(.97f + .05f * float((i * 3 + k) % 3) / 2);
            const uint32_t q = m.vert(mix(P0, P3, t0), n, M_PLAIN, 0, t0, tone);
            m.vert(mix(P1, P2, t0), n, M_PLAIN, 1, t0, tone);
            m.vert(mix(P1, P2, t1), n, M_PLAIN, 1, t1, tone);
            m.vert(mix(P0, P3, t1), n, M_PLAIN, 0, t1, tone);
            m.tri(q, q + 1, q + 2);
            m.tri(q, q + 2, q + 3);
            if (i)
                m.tube(mix(P0, P3, t0) + n * .01f, mix(P1, P2, t0) + n * .01f, .02f, .02f, 5, M_PLAIN,
                       SHEET.scale(.86f));
        }
        m.tube(P0, P3, .09f, .06f, 6, M_PLAIN, Color(196, 200, 199));
    }
    lathe(c,
          {{.72f, zc - .15f},
           {1.02f, zc + .12f},
           {1.12f, zc + .3f},
           {1.12f, zc + .55f},
           {.98f, zc + .68f},
           {.2f, zc + 1.75f},
           {.05f, zc + 1.95f}},
          8, M_PLAIN, Color(178, 182, 181));
    bar(c, zc + 1.8f, c, 37.6f, .025f, M_STEEL, IRONWORK, 6);
    // iron ladder up the northern face
    for (int s = -1; s <= 1; s += 2)
        m.tube(p.P(spot(2, A + .45f, .2f * float(s) + 1.5f), z0 + 1.5f),
               p.P(spot(2, A + .45f, .2f * float(s) + 1.5f), zr + .9f), .022f, .022f, 5, M_STEEL, WORN);
    for (int k = 0; k < 28; k++) {
        const float z = z0 + 1.7f + .3f * float(k);
        m.tube(p.P(spot(2, A + .45f, 1.3f), z), p.P(spot(2, A + .45f, 1.7f), z), .014f, .014f, 5, M_STEEL, WORN);
    }
}

// ---------------------------------------------------------------- behind the crossing
void Church::apse() const {
    const float H = 5.2f, z0 = 13.35f, zp = 14.07f, zt = 15.2f, y1 = 48.2f, y2 = 51.2f, X = 2.15f;
    const Ring line = {{H, TN - .3f}, {H, y1}, {X, y2}, {-X, y2}, {-H, y1}, {-H, TN - .3f}};
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const Plane f = face(line[i], line[i + 1]);
        const float L = length(line[i + 1] - line[i]);
        std::vector<Ring> holes;
        if (i == 1 || i == 3 || i == 0 || i == 4) {
            const float u = i == 0 ? L - 3.2f : i == 4 ? 3.2f : L / 2;
            const Arch w(u, .42f, 6.7f, 9.5f, 10.5f);
            holes.push_back(hole(w, .27f));
            lancet(f, w, .27f);
        }
        plate(m, f, rect(0, L, 3, z0), holes, 0, 0, M_PLASTER, LIME);
        for (float u : {0.f, L - .5f})
            if (!((i == 0 && u == 0) || (i == 4 && u > 0))) strip(f, rect(u, u + .5f, 3, z0), {}, 0, .08f, STONE);
    }
    course(line, {{0, STRING - .02f}, {.1f, STRING + .08f}, {.1f, STRING + .18f}, {0, STRING + .26f}});
    course(line, {{0, z0 - .05f},
                  {.12f, z0 + .05f},
                  {.12f, z0 + .2f},
                  {.26f, z0 + .36f},
                  {.34f, z0 + .42f},
                  {.34f, z0 + .58f},
                  {.02f, zp},
                  {-.4f, zp + .02f}});
    for (size_t i = 0; i + 1 < line.size(); i++) pierced(*this, line[i], line[i + 1], zp - .02f, zt, .98f, STONE);
    for (size_t i = 1; i + 1 < line.size(); i++) pinnacle(mix(line[i], {0, 46}, .035f), .3f, zp - .05f, 15.55f, 17.5f);
    hipRoof(m, M(line), -.3f, LEVEL + zp - .1f, .3f, 1.6f, Color(150, 118, 98), STONE);
}

// The low rooms round the apse, under tiles.
void Church::sacristy() const {
    const float W = 13.4f, Y0 = TN, Y1 = 54.9f, X = 8.4f, Y2 = 57.4f, z1 = 4.05f, sill = 1.75f;
    struct Hole {
        float u;
        int kind;  // 1 arch with a window, 2 door
    };
    auto side = [&](vec2 a, vec2 b, const std::vector<Hole>& at) {
        const Plane f = face(a, b);
        const float L = length(b - a);
        std::vector<Ring> holes;
        std::vector<vec2> gaps;
        for (auto& h : at) {
            if (h.kind == 2) {
                const Ring d = rect(h.u - .6f, h.u + .6f, .05f, 2.3f);
                holes.push_back(d);
                gaps.push_back({h.u - .82f, h.u + .82f});
                sweep(m, f, {{h.u - .6f, .05f}, {h.u - .6f, 2.3f}, {h.u + .6f, 2.3f}, {h.u + .6f, .05f}}, false,
                      {{0, -.24f}, {0, .05f}, {-.2f, .05f}, {-.2f, 0}}, M_GRANITE, STONE);
                plate(m, f, d, {}, -.2f, -.2f, M_WOOD, Color(96, 52, 40));
                for (int k = 0; k < 2; k++)
                    for (int j = 0; j < 2; j++)
                        sweep(m, f,
                              backwards(rect(h.u - .5f + .55f * float(k), h.u - .05f + .55f * float(k),
                                             .25f + 1.05f * float(j), 1.1f + 1.05f * float(j))),
                              true, {{0, -.2f}, {-.02f, -.17f}, {-.05f, -.175f}, {-.06f, -.2f}}, M_WOOD,
                              Color(84, 45, 35));
            } else {  // an arch of stone stands on the string course; its field is white below the window
                const Arch w(h.u, .62f, sill + .2f, 2.55f, 3.42f);
                holes.push_back(w.grown(.2f, 0).ring());
                sweep(m, f, w.over(6), true, {{0, -.16f}, {0, .0f}, {-.05f, .05f}, {-.19f, .05f}, {-.21f, 0}},
                      M_GRANITE, STONE);
                plate(m, f, w.ring(6), {}, -.16f, -.16f, M_PLAIN, Color(46, 48, 50));
                for (int k = -5; k <= 5; k++) {  // lattice of wood
                    const float s = float(k) * .2f;
                    for (int d = -1; d <= 1; d += 2) {
                        const vec2 mid(h.u, sill + .95f);
                        vec2 p0(-9, 0), p1;
                        for (int q = 0; q <= 60; q++) {
                            const float t = -1.2f + 2.4f * float(q) / 60;
                            const vec2 at2 = mid + vec2(s + t * .707f, float(d) * t * .707f);
                            if (!inside(w.grown(-.02f).ring(6), at2)) continue;
                            if (p0.x < -8) p0 = at2;
                            p1 = at2;
                        }
                        if (p0.x > -8 && length(p1 - p0) > .1f)
                            m.tube(f.P(p0, -.14f), f.P(p1, -.14f), .014f, .014f, 4, M_PLAIN, Color(92, 84, 74));
                    }
                }
            }
        }
        plate(m, f, rect(0, L, .5f, z1), holes, 0, 0, M_PLASTER, LIME);
        // foot and string course, broken by the doors
        float u = 0;
        gaps.push_back({L, L});
        std::sort(gaps.begin(), gaps.end(), [](vec2 p, vec2 q) { return p.x < q.x; });
        for (vec2 g : gaps) {
            if (g.x - u > .05f) {
                strip(f, rect(u, g.x, -.7f, .55f), {}, 0, .07f, STONE);
                if (!at.empty()) plate(m, f, rect(u, g.x, sill, sill + .18f), {}, 0, .07f, M_GRANITE, STONE);
            }
            u = g.y;
        }
        for (float e : {0.f, L - .4f}) strip(f, rect(e, e + .4f, .5f, z1), {}, 0, .05f, STONE);
    };
    for (int s = 0; s < 2; s++) {
        auto wall2 = [&](vec2 a, vec2 b, std::vector<Hole> at) {
            if (s) {
                const float L = length(b - a);
                for (auto& h : at) h.u = L - h.u;
                side(flip(b), flip(a), at);
            } else side(a, b, at);
        };
        wall2({W, Y0}, {W, Y1}, {{45.15f - Y0, 2}, {48.95f - Y0, 2}, {52.6f - Y0, 1}});
        wall2({W, Y1}, {X, Y1}, {{W - 10.8f, 1}});
        wall2({X, Y1}, {X, Y2}, {{1.15f, 2}});
        // stairs and a small roof over the door in the corner
        const float x = s ? -1.f : 1.f;
        auto at = [&](float a, float b0, float c0, float d0) {
            const Ring r = rect(a, b0, c0, d0);
            return s ? flip(r) : r;
        };
        for (int k = 0; k < 2; k++)
            block(at(X, X + 1.3f + .3f * float(1 - k), Y1 + .05f, Y1 + 2.1f), -.3f, -.12f + .09f * float(k));
        const vec2 r0 = M({x * (X - .05f), Y1 + .05f}), r1 = M({x * (X - .05f), Y1 + 2.2f}),
                   r2 = M({x * (X + 1.35f), Y1 + 2.2f}), r3 = M({x * (X + 1.35f), Y1 + .05f});
        if (s)
            roofQuad(m, toWorld(r2, LEVEL + 2.72f), toWorld(r3, LEVEL + 2.72f), toWorld(r0, LEVEL + 3.2f),
                     toWorld(r1, LEVEL + 3.2f), ROOF);
        else
            roofQuad(m, toWorld(r3, LEVEL + 2.72f), toWorld(r2, LEVEL + 2.72f), toWorld(r1, LEVEL + 3.2f),
                     toWorld(r0, LEVEL + 3.2f), ROOF);
        for (float b0 : {Y1 + .2f, Y1 + 2.05f})
            m.box(M({x * (X + 1.2f), b0}), EAST, .06f, .06f, LEVEL - .1f, LEVEL + 2.72f, M_GRANITE, STONE);
        const Ring wing = s ? flip(rect(5.2f, W, Y0 + .05f, Y1)) : rect(5.2f, W, Y0 + .05f, Y1);
        hipRoof(m, M(wing), .32f, LEVEL + z1, .36f, 2.6f, ROOF, STONE);
    }
    side({X, Y2}, {-X, Y2}, {{X - 4.45f, 1}, {X, 1}, {X + 4.45f, 1}});
    hipRoof(m, M(rect(-X, X, 49.f, Y2)), .32f, LEVEL + z1, .36f, 2.4f, ROOF, STONE);
}

// ---------------------------------------------------------------- the old chapel, its bell tower to the north
const float CX = .66f, CH_S = 64.2f, CH_N = 77.4f, CH_W = 3.55f, TW_W = 1.82f, TW_N = 80.4f;

void chapel(const Church& c) {
    Mesh& m = c.m;
    const float eave = 6.25f, ZF = .63f;
    auto X = [](float x) { return CX + x; };
    const std::vector<vec2> foot = {{.24f, -.8f}, {.24f, .3f}, {.18f, .36f}, {.1f, .36f},
                                    {.1f, .92f},  {.05f, 1},   {0, 1.02f}};
    const Ring body = rect(X(-CH_W), X(CH_W), CH_S, CH_N);
    // walls with their pilasters; u counts from the first corner
    struct Hole {
        float u, half, z0, z1;
        int kind;  // 0 window with bars, 1 small window, 2 red door
    };
    auto wall = [&](vec2 a, vec2 b, float z1, const std::vector<Hole>& at, float pil, bool ends[2]) {
        const Plane f = face(a, b);
        const float L = length(b - a);
        std::vector<Ring> holes;
        std::vector<vec2> gaps;
        for (auto& h : at) {
            const Ring r = rect(h.u - h.half, h.u + h.half, h.z0, h.z1);
            holes.push_back(r);
            const float w = h.kind == 1 ? .14f : .2f, deep = h.kind == 2 ? .22f : .3f;
            if (h.kind == 2) {
                sweep(m, f, {{h.u - h.half, h.z0}, {h.u - h.half, h.z1}, {h.u + h.half, h.z1}, {h.u + h.half, h.z0}},
                      false, {{0, -deep}, {0, .06f}, {-w, .06f}, {-w, 0}}, M_GRANITE, STONE);
                gaps.push_back({h.u - h.half - w, h.u + h.half + w});
                plate(m, f, r, {}, -deep, -deep, M_WOOD, Color(150, 40, 40));
                plate(m, f, rect(h.u - .02f, h.u + .02f, h.z0, h.z1), {}, -deep, -deep + .03f, M_WOOD,
                      Color(128, 34, 34));
                for (int k = 0; k < 3; k++) {  // three steps
                    const float w2 = h.half + w + .34f * float(k), d = .3f * float(k + 1) + .24f,
                                top = h.z0 - .02f - .19f * float(k);
                    plate(
                        m, c.p,
                        [&] {
                            const vec2 dir = normalize(b - a), out = perpR(dir), o = a + dir * h.u;
                            return Ring{o - dir * w2, o + dir * w2, o + dir * w2 + out * d, o - dir * w2 + out * d};
                        }(),
                        {}, -.4f, top, M_GRANITE, STONE);
                }
            } else {
                sweep(m, f, backwards(r), true, {{0, -deep}, {0, .05f}, {-w, .05f}, {-w, 0}}, M_GRANITE, STONE);
                plate(m, f, r, {}, -deep, -deep, M_PLAIN, Color(36, 42, 50));
                const int nu = std::max(2, int(h.half * 2 / .14f)), nz = std::max(2, int((h.z1 - h.z0) / .16f));
                for (int k = 1; k < nu; k++) {
                    const float u = h.u - h.half + 2 * h.half * float(k) / float(nu);
                    m.tube(f.P({u, h.z0}, -.1f), f.P({u, h.z1}, -.1f), .009f, .009f, 4, M_PLAIN, IRONWORK);
                }
                for (int k = 1; k < nz; k++) {
                    const float z = h.z0 + (h.z1 - h.z0) * float(k) / float(nz);
                    m.tube(f.P({h.u - h.half, z}, -.1f), f.P({h.u + h.half, z}, -.1f), .009f, .009f, 4, M_PLAIN,
                           IRONWORK);
                }
            }
        }
        plate(
            m, f, rect(0, L, .9f, z1),
            [&] {
                std::vector<Ring> o = holes;
                for (Ring& r : o)
                    for (vec2& q : r) q.y = std::max(q.y, .9f);
                return o;
            }(),
            0, 0, M_PLASTER, LIME);
        for (int e = 0; e < 2; e++)
            if (ends[e]) {
                const float u = e ? L - pil : 0;
                c.strip(f, rect(u, u + pil, .9f, z1), {}, 0, .1f, STONE);
                plate(m, f, rect(u - (e ? .05f : .1f), u + pil + (e ? .1f : .05f), z1 - .42f, z1 - .3f), {}, 0, .16f,
                      M_GRANITE, STONE);
            }
        // the foot stops at the doors
        const vec2 dir = normalize(b - a);
        float u = 0;
        gaps.push_back({L, L});
        std::sort(gaps.begin(), gaps.end(), [](vec2 p, vec2 q) { return p.x < q.x; });
        for (vec2 g : gaps) {
            const float u0 = u <= 0 ? -.24f : u, u1 = g.x >= L ? L + .24f : g.x;
            if (u1 - u0 > .05f) c.course({a + dir * u0, a + dir * u1}, foot);
            u = g.y;
        }
    };
    bool yes[2] = {true, true}, last[2] = {false, true}, first[2] = {true, false};
    const std::vector<Hole> east = {{67.7f - CH_S, .5f, ZF, 2.75f, 2},
                                    {75.75f - CH_S, .5f, ZF, 2.75f, 2},
                                    {73.3f - CH_S, .5f, 2.7f, 4.8f, 0},
                                    {75.75f - CH_S, .3f, 3.95f, 4.9f, 1}};
    std::vector<Hole> west;
    for (Hole h : east) {
        h.u = CH_N - CH_S - h.u;
        west.push_back(h);
    }
    wall(body[1], body[2], eave, east, .8f, yes);
    wall(body[3], body[0], eave, west, .8f, yes);
    wall(body[0], body[1], eave, {{CH_W, .45f, 3.2f, 4.7f, 0}}, .8f, yes);
    wall(body[2], {X(TW_W), CH_N}, eave, {}, .8f, first);
    wall({X(-TW_W), CH_N}, body[3], eave, {}, .8f, last);
    const std::vector<vec2> eaves = {{0, eave - .3f},   {.1f, eave - .2f},  {.1f, eave - .08f}, {.24f, eave + .06f},
                                     {.3f, eave + .1f}, {.3f, eave + .24f}, {-.2f, eave + .28f}};
    c.course(body, eaves, true);
    gableRoof(m, M({CX, (CH_S + CH_N) / 2}), NORTH, (CH_N - CH_S) / 2, CH_W, .12f, .22f, LEVEL + eave + .22f, .52f,
              ROOF, STONE, LIME);
    for (float x : {-CH_W + .4f, CH_W - .4f})
        for (float y : {CH_N - .4f, CH_S + .4f}) {
            const vec2 at(X(x), y);
            c.block(rect(at.x - .34f, at.x + .34f, at.y - .34f, at.y + .34f), eave + .2f, eave + .95f);
            c.course(rect(at.x - .34f, at.x + .34f, at.y - .34f, at.y + .34f),
                     {{0, eave + .8f}, {.08f, eave + .88f}, {.08f, eave + 1}, {-.1f, eave + 1.06f}}, true);
            c.lathe(at,
                    {{.16f, eave + 1},
                     {.12f, eave + 1.1f},
                     {.26f, eave + 1.36f},
                     {.27f, eave + 1.5f},
                     {.16f, eave + 1.8f},
                     {.05f, eave + 2.25f},
                     {.09f, eave + 2.36f},
                     {0, eave + 2.46f}},
                    12, M_GRANITE, WORN);
        }
    // ---- the tower
    auto ringAt = [&](float w) { return rect(X(-w), X(w), TW_N - TW_W - w, TW_N - TW_W + w); };
    const Ring t = {{X(-TW_W), CH_N - .1f}, {X(TW_W), CH_N - .1f}, {X(TW_W), TW_N}, {X(-TW_W), TW_N}};
    wall(t[1], t[2], 6.6f, {}, .74f, last);
    wall(t[2], t[3], 6.6f, {{TW_W, .32f, 5.45f, 6.15f, 1}}, .74f, yes);
    wall(t[3], t[0], 6.6f, {}, .74f, first);
    const Ring sq = ringAt(TW_W), up = ringAt(TW_W - .05f);
    {
        Ring r = sq;
        r.push_back(r[0]);
        c.wall(r, 6, 6.6f);
    }
    c.course(sq, {{0, 6.5f}, {.08f, 6.58f}, {.08f, 6.7f}, {.26f, 6.86f}, {.32f, 6.9f}, {.32f, 7.04f}, {-.2f, 7.1f}},
             true);
    auto stage = [&](const Ring& r, float z0, float z1, float pil, int kind) {
        for (size_t i = 0; i < 4; i++) {
            const Plane f = face(r[i], r[(i + 1) % 4]);
            const float L = length(r[(i + 1) % 4] - r[i]), u = L / 2;
            if (kind == 0) {
                const Ring h = rect(u - .27f, u + .27f, 7.95f, 8.95f);
                plate(m, f, rect(0, L, z0, z1), {h}, 0, 0, M_PLASTER, LIME);
                sweep(m, f, backwards(h), true, {{0, -.25f}, {0, .05f}, {-.15f, .05f}, {-.15f, 0}}, M_GRANITE, STONE);
                plate(m, f, h, {}, -.22f, -.22f, M_PLAIN, Color(36, 42, 50));
                for (float e : {0.f, L - pil}) c.strip(f, rect(e, e + pil, z0, z1), {}, 0, .08f, STONE);
            } else {
                Ring o = {{u - .55f, z0 + .02f}, {u + .55f, z0 + .02f}};
                for (int k = 0; k <= 12; k++) {
                    const float a = PI * float(k) / 12;
                    o.push_back({u + .55f * std::cos(a), z0 + 2.05f + .55f * std::sin(a)});
                }
                c.strip(f, rect(0, L, z0, z1), {o}, -.45f, 0, STONE, true, false);
                Ring over(o.begin() + 1, o.end());
                over.push_back(o[0]);
                sweep(m, f, backwards(over), false, {{0, 0}, {0, .07f}, {-.2f, .07f}, {-.2f, 0}}, M_GRANITE, STONE);
                for (float e : {0.f, L - pil}) c.strip(f, rect(e, e + pil, z0, z1), {}, 0, .08f, STONE);
                plate(m, f, rect(u - .98f, u - .52f, z0 + 1.95f, z0 + 2.07f), {}, 0, .11f, M_GRANITE, STONE);
                plate(m, f, rect(u + .52f, u + .98f, z0 + 1.95f, z0 + 2.07f), {}, 0, .11f, M_GRANITE, STONE);
            }
        }
    };
    stage(up, 7, 9.8f, .74f, 0);
    c.course(up, {{0, 9.7f}, {.1f, 9.8f}, {.1f, 9.92f}, {.2f, 10}, {.2f, 10.1f}, {-.6f, 10.12f}}, true);
    stage(up, 10, 13.25f, .72f, 1);
    c.course(up,
             {{0, 13.1f},
              {.08f, 13.2f},
              {.08f, 13.34f},
              {.24f, 13.5f},
              {.32f, 13.56f},
              {.32f, 13.72f},
              {.38f, 13.78f},
              {.38f, 13.86f},
              {-1, 13.94f}},
             true);
    c.block(ringAt(TW_W - .1f), 13.2f, 13.9f, WORN, M_GRANITE, true);
    pyramid(m, M({CX, TW_N - TW_W}), EAST, 1.35f, LEVEL + 13.9f, 1.35f, M_TILE, ROOF);
    c.knob({CX, TW_N - TW_W}, .13f, 15.15f, 15.7f, WORN);
    for (int k = 0; k < 4; k++) {
        const vec2 at = vec2(CX, TW_N - TW_W) + vec2(k & 1 ? 1.f : -1.f, k & 2 ? 1.f : -1.f) * (TW_W - .3f);
        c.block(rect(at.x - .25f, at.x + .25f, at.y - .25f, at.y + .25f), 13.85f, 14.3f);
        c.lathe(at,
                {{.13f, 14.3f},
                 {.1f, 14.38f},
                 {.2f, 14.6f},
                 {.2f, 14.7f},
                 {.12f, 14.95f},
                 {.04f, 15.4f},
                 {.07f, 15.48f},
                 {0, 15.56f}},
                10, M_GRANITE, WORN);
    }
    c.lathe({CX, TW_N - TW_W},
            {{.36f, 11.2f}, {.38f, 11.22f}, {.32f, 11.34f}, {.26f, 11.55f}, {.22f, 11.8f}, {.1f, 11.88f}, {0, 11.9f}},
            18, M_STEEL, Color(108, 116, 92));
    c.bar({CX - 1.7f, TW_N - TW_W}, 12.02f, {CX + 1.7f, TW_N - TW_W}, 12.02f, .06f, M_WOOD, WOODEN);
}

// ---------------------------------------------------------------- the yard
const float YW = -19.5f, YE = 19.15f, YS = -9.9f;
const Ring YARD = {{-18.1f, YS - .25f}, {-5.1f, YS - .25f}, {-3.85f, -8.85f},   {3.85f, -8.85f},    {5.1f, YS - .25f},
                   {17.95f, YS - .25f}, {YE + .28f, -8.6f}, {YE + .28f, 86.5f}, {YW - .28f, 86.5f}, {YW - .28f, -8.6f}};
const Ring LAWN_E = {{8.9f, 64.6f}, {YE - .1f, 64.6f}, {YE - .1f, 86.3f}, {8.9f, 86.3f}};
const Ring LAWN_W = {{YW + .1f, 63.9f}, {-7.2f, 63.9f}, {-7.2f, 86.3f}, {YW + .1f, 86.3f}};

struct Fence {
    const Church& c;
    // a post with a niche, four small gables, an obelisk and a bud of leaves
    void post(vec2 at, vec2 along, float below) const {
        Mesh& m = c.m;
        const vec2 u = normalize(along), v = perpR(u);
        auto sq = [&](float h) {
            return Ring{at - u * h - v * h, at - u * h + v * h, at + u * h + v * h, at + u * h - v * h};
        };
        auto ccw = [&](float h) {
            Ring r = sq(h);
            makeCCW(r);
            return r;
        };
        const Ring b = ccw(.32f);
        plate(m, c.p, b, {}, -.35f, .98f, M_GRANITE, STONE);
        for (int k = 0; k < 7; k++) {  // rough blocks below the ledge
            const float z1 = -.36f - .42f * float(k);
            if (z1 < below) break;
            c.block(ccw(.33f), z1 - .4f, z1, STONE);
            c.block(ccw(.31f), z1 - .44f, z1 - .38f, WORN.scale(.8f));
            for (size_t i = 0; i < 4; i++) {
                const Ring o = ccw(.33f);
                plate(m, face(o[i], o[(i + 1) % 4]), rect(.08f, .58f, z1 - .33f, z1 - .07f), {}, 0, .025f, M_SPLIT,
                      Color(255, 250, 238));
            }
        }
        c.course(b, {{.02f, -.36f}, {.12f, -.34f}, {.12f, -.2f}, {.02f, -.12f}, {0, -.1f}}, true);
        c.course(b, {{0, .78f}, {.07f, .85f}, {.07f, .97f}, {-.03f, 1.02f}}, true);
        for (size_t i = 0; i < 4; i++) {
            const Plane f = face(b[i], b[(i + 1) % 4]);
            const Arch n(.32f, .13f, .02f, .42f, .66f);
            sweep(m, f, n.over(4), true, {{.01f, .012f}, {0, .03f}, {-.05f, .03f}, {-.06f, 0}}, M_GRANITE, STONE);
            plate(m, f, {{-.03f, .97f}, {.67f, .97f}, {.32f, 1.42f}}, {}, -.12f, .05f, M_GRANITE, STONE);
        }
        const Ring o = ccw(.27f);
        const float z0 = .98f, z1 = 2.32f;
        for (size_t i = 0; i < 4; i++) {  // the obelisk ends in a small square
            const vec2 A = o[i], B = o[(i + 1) % 4], a = mix(at, A, .3f), d = mix(at, B, .3f);
            const vec3 P0 = c.p.P(A, z0), P1 = c.p.P(B, z0), P2 = c.p.P(d, z1), P3 = c.p.P(a, z1);
            const uint32_t q = uint32_t(m.v.size());
            m.quad(P0, P1, P2, P3, M_GRANITE, STONE);
            for (uint32_t k = 2; k < 4; k++) m.v[q + k].c = WORN.scale(.86f);
        }
        c.knob(at, .165f, 2.26f, 2.86f, WORN.scale(.88f));
    }
    // arcade, coping and ledge from post to post; what lies outside is on the right
    void run(vec2 a, vec2 b, float below) const {
        Mesh& m = c.m;
        const Plane f = face(a, b);
        const float L = length(b - a), e = .33f, in = L - 2 * e;
        const int n = std::max(1, int(std::lround(in / 1.05f)));
        std::vector<Ring> holes;
        for (int k = 0; k < n; k++)
            for (int s = -1; s <= 1; s += 2) {
                const float u = e + in * (float(k) + .5f) / float(n) + .195f * float(s) * in / (1.05f * float(n));
                holes.push_back(Arch(u, .125f, .06f, .33f, .56f).ring(4));
            }
        plate(m, f, rect(e - .05f, L - e + .05f, -.12f, .72f), holes, -.1f, .1f, M_GRANITE, STONE, 1, true, false);
        // the beams are closed profiles drawn from post to post
        auto beam = [&](std::vector<vec2> pro, Color col) {
            pro.push_back(pro[0]);
            sweep(m, c.p, {a + normalize(b - a) * (e - .06f), b - normalize(b - a) * (e - .06f)}, false, pro, M_GRANITE,
                  col);
        };
        beam({{-.22f, .7f}, {.22f, .7f}, {.22f, .8f}, {.08f, .93f}, {-.08f, .93f}, {-.22f, .8f}}, WORN);
        beam({{-.18f, -.2f}, {.18f, -.2f}, {.18f, -.08f}, {.12f, -.04f}, {-.12f, -.04f}, {-.18f, -.08f}}, STONE);
        if (below > -.4f) return;
        beam({{-.3f, -.36f}, {.36f, -.36f}, {.43f, -.28f}, {.43f, -.2f}, {.2f, -.16f}, {-.3f, -.16f}}, WORN);
        plate(m, f, rect(0, L, below, -.34f), {}, 0, .3f, M_RUBBLE, Color(250, 238, 216), 1, false, false);
    }
    void line(const std::vector<vec2>& posts, float below) const {
        for (size_t i = 0; i < posts.size(); i++) {
            const vec2 d = i + 1 < posts.size() ? posts[i + 1] - posts[i] : posts[i] - posts[i - 1];
            post(posts[i], d, below);
            if (i + 1 < posts.size()) run(posts[i], posts[i + 1], below);
        }
    }
};

void yard(const Church& c) {
    Mesh& m = c.m;
    {
        const Ring band0 = rect(YW - .2f, YW + 3.2f, -8.6f, 63.9f), band1 = rect(YE - 3.2f, YE + .2f, -8.6f, 64.6f);
        const Paths lawns = unite({toPath(LAWN_E), toPath(LAWN_W)}),
                    edge = intersect(unite({toPath(band0), toPath(band1)}), {toPath(YARD)});
        for (int k = 0; k < 2; k++)
            for (const Poly& q : toPolys(k ? edge : subtract(subtract({toPath(YARD)}, lawns), edge)))
                plate(m, c.p, q.outer, q.holes, 0, 0, M_PAVER, k ? Color(196, 193, 185, 200) : SLABS);
        // the edge that is seen from below
        sweep(m, c.p, YARD, true, {{0, -.3f}, {0, 0}}, M_GRANITE, STONE);
    }
    const Fence f{c};
    f.line({{YW, 33.3f}, {YW, 26.95f}, {YW, 20.55f}, {YW, 14.1f}}, -2.6f);
    f.line(
        {{YW, 11.15f}, {YW, 4.5f}, {YW, -1.95f}, {YW, -8.5f}, {-18.05f, YS}, {-11.4f, YS}, {-4.9f, YS}, {-3.7f, -8.7f}},
        -3.2f);
    f.line({{3.7f, -8.7f}, {4.9f, YS}, {11.4f, YS}, {17.8f, YS}, {YE, -8.5f}, {YE, -1.95f}, {YE, 4.5f}, {YE, 11.15f}},
           -3.2f);
    f.line({{YE, 14.1f}, {YE, 20.55f}, {YE, 26.95f}, {YE, 33.3f}, {YE, 39.3f}}, -2.2f);
    // low walls of dressed granite beyond it
    auto low = [&](vec2 a, vec2 b) {
        const Plane q = face(a, b);
        const float L = length(b - a);
        plate(m, q, rect(0, L, -1, .4f), {}, -.36f, 0, M_GRANITE, STONE, 1, true);
        plate(
            m, c.p,
            [&] {
                const vec2 o = perpL(normalize(b - a)) * .38f, i = perpR(normalize(b - a)) * .02f;
                Ring r = {a + i, b + i, b + o, a + o};
                makeCCW(r);
                return r;
            }(),
            {}, .38f, .42f, M_GRANITE, WORN);
    };
    low({YE + .26f, 41.4f}, {YE + .26f, 44.3f});
    low({YE + .26f, 46.1f}, {YE + .26f, 61.6f});
    low({YE + .1f, 65}, {YE + .1f, 86.5f});
    low({8.9f, 86.5f}, {-6.2f, 86.5f});
    low({YW - .26f, 86.5f}, {YW - .26f, 57.5f});
    low({YW - .26f, 54.5f}, {YW - .26f, 34.2f});
    // ---- the stairs: four steps, a landing, seven more that open to three sides
    {
        const float rise = .85f / 4, tread = .36f, y0 = -8.85f;
        for (int k = 1; k < 4; k++) {
            const float a = y0 - tread * float(k - 1), b = y0 - tread * float(k), wa = 3.85f + (y0 - a),
                        wb = 3.85f + (y0 - b);
            c.block({{-wb, b}, {wb, b}, {wa, a}, {-wa, a}}, -1.6f, -rise * float(k));
        }
        const float y1 = y0 - tread * 3;
        const Ring top = {{-4.95f, y1}, {-1.95f, -12.55f}, {1.95f, -12.55f}, {4.95f, y1}},
                   foot = {{-7.1f, y1}, {-3.4f, -15.35f}, {3.4f, -15.35f}, {7.1f, y1}};
        const int n = 7;
        for (int k = 0; k < n; k++) {
            Ring r;
            for (size_t i = 0; i < 4; i++) r.push_back(mix(top[i], foot[i], float(k) / float(n)));
            const float z = -.85f - .21f * float(k);
            c.block(r, -3.2f, z, k ? STONE : Color(216, 206, 186));
            c.course({r[0], r[1], r[2], r[3]}, {{.03f, z - .05f}, {.03f, z + .001f}, {-.02f, z + .002f}});
        }
        for (int s = -1; s <= 1; s += 2) {  // handrails of steel
            const float x = float(s);
            struct Post {
                vec2 p;
                float z;
            };
            const Post p[] = {{{5.7f * x, -12.9f}, -2.3f},
                              {{4.6f * x, -11.35f}, -1.27f},
                              {{4.0f * x, -10.3f}, -.85f},
                              {{3.45f * x, -9.95f}, -.85f},
                              {{3.05f * x, -8.75f}, 0}};
            for (int k = 0; k < 5; k++)
                c.bar(p[k].p, p[k].z - .1f, p[k].p, p[k].z + .92f, .022f, M_STEEL, Color(186, 190, 192));
            for (int k = 0; k < 4; k++)
                c.bar(p[k].p, p[k].z + .92f, p[k + 1].p, p[k + 1].z + .92f, .024f, M_STEEL, Color(186, 190, 192));
        }
    }
    auto flight = [&](float x, float dir, int n, float drop) {  // out of the yard to the lanes on either side
        for (int k = 1; k < n; k++) {
            const float a = x + dir * .33f * float(k - 1), b = x + dir * .33f * float(k);
            c.block(rect(std::min(a, b), std::max(a, b), 11.5f, 13.75f), -drop - .5f, -drop * float(k) / float(n));
        }
        for (float y : {11.7f, 13.55f}) {
            const float e = x + dir * .33f * float(n - 1);
            c.bar({x, y}, -.1f, {x, y}, .92f, .022f, M_STEEL, Color(186, 190, 192));
            c.bar({e, y}, -drop - .1f, {e, y}, .92f - drop, .022f, M_STEEL, Color(186, 190, 192));
            c.bar({x, y}, .92f, {e, y}, .92f - drop, .024f, M_STEEL, Color(186, 190, 192));
        }
        for (float y : {11.32f, 13.75f})
            c.block(rect(std::min(x, x + dir * .33f * float(n)), std::max(x, x + dir * .33f * float(n)), y, y + .18f),
                    -drop - .6f, -.36f, STONE);
    };
    flight(YW - .28f, -1, 7, 1.35f);
    flight(YE + .28f, 1, 4, .8f);
}

// ---------------------------------------------------------------- things under the trees round the church
// A table for a picnic: a slab on two legs, a bench along either side, all of granite.
void graniteTable(const Site& s) {
    const Color top(214, 194, 176), leg(188, 178, 160);
    Rng g(uint64_t(int64_t(s.c.x * 7)) * 977 + uint64_t(int64_t(s.c.y * 7)));
    const Color c = top.scale(.9f + .12f * g.f());
    auto slab = [&](float hx, float hy, float z0, float z1) {
        s.loft(cut(hx, hy, .02f), z0, cut(hx, hy, .02f), z1 - .012f, M_GRANITE, c);
        Ring a = cut(hx, hy, .02f), b = cut(hx - .012f, hy - .012f, .02f);
        s.loft(a, z1 - .012f, b, z1, M_GRANITE, c.scale(1.03f), true);
        s.loft(a, z0, a, z0 + .001f, M_GRANITE, c, false, true);
    };
    slab(.38f, 1.05f, .66f, .75f);
    for (float y : {-.68f, .68f}) s.box(0, y, .24f, .09f, -.1f, .66f, M_GRANITE, leg);
    for (float x : {-.74f, .74f}) {
        const Ring a = {{x - .17f, -1.05f}, {x + .17f, -1.05f}, {x + .17f, 1.05f}, {x - .17f, 1.05f}};
        s.solid(a, .36f, .45f, M_GRANITE, c, true, true);
        for (float y : {-.7f, .7f}) s.box(x, y, .11f, .09f, -.1f, .36f, M_GRANITE, leg);
    }
}
// A pillar of granite blocks with a glazed case for notices and a hood of rusty sheet.
void noticePillar(const Site& s) {
    const Color c(206, 198, 182);
    for (int k = 0; k < 4; k++) {
        const float z = .37f * float(k);
        s.box(0, 0, .29f, .65f, z - (k ? 0.f : .3f), z + .36f, M_GRANITE, c.scale(.93f + .05f * float(k % 2)), true);
        if (s.fine) s.box(0, 0, .28f, .64f, z + .35f, z + .375f, M_GRANITE, c.scale(.6f));
        if (s.fine && k % 2) s.box(0, -.12f, .2925f, .006f, z, z + .36f, M_GRANITE, c.scale(.62f));
        if (s.fine && !(k % 2)) s.box(0, .2f, .2925f, .006f, z, z + .36f, M_GRANITE, c.scale(.62f));
    }
    s.box(.3f, 0, .05f, .58f, .5f, 1.42f, M_STEEL, Color(96, 62, 50));
    s.box(.352f, 0, .004f, .53f, .56f, 1.36f, M_PLAIN, Color(222, 224, 220));
    s.box(.36f, 0, .003f, .53f, .56f, 1.36f, M_RAIL, Color(180, 196, 200, 60));
    for (int k = 0; k < 5 && s.fine; k++)
        s.box(.357f, -.4f + .2f * float(k), .002f, .08f, .75f + .04f * float(k % 3), 1.2f - .03f * float(k % 2),
              M_PLAIN, k % 2 ? Color(250, 248, 240) : Color(206, 214, 226));
    const Color rust(128, 62, 48);
    s.box(.02f, 0, .42f, .74f, 1.49f, 1.53f, M_STEEL, rust, true, true);
}
// The round basin beside the lane: a pile of rough blocks stands in it, with two spouts, and Our Lady on top.
void ladyFountain(const Site& s) {
    const Color c(190, 182, 164), dark(150, 143, 126), wet(112, 108, 96);
    const int n = s.fine ? 48 : 20;
    s.turned(0, 0,
             {{1.56f, -.3f},
              {1.56f, .03f},
              {1.52f, .06f},
              {1.52f, .52f},
              {1.6f, .54f},
              {1.66f, .57f},
              {1.68f, .62f},
              {1.66f, .67f},
              {1.4f, .7f},
              {1.36f, .66f},
              {1.36f, .3f}},
             n, M_GRANITE, c);
    if (s.fine)
        for (int k = 0; k < 12; k++) {  // joints between its slabs
            const float a = 2 * PI * (float(k) + .3f) / 12;
            const vec2 d(std::cos(a), std::sin(a)), e = perpL(d) * .008f;
            s.solid({d * 1.5f - e, d * 1.526f - e, d * 1.526f + e, d * 1.5f + e}, .06f, .52f, M_PLAIN, JOINT);
        }
    s.level(0, 0, 0, 1.37f, .52f, n, M_WATER, Color(62, 74, 64));
    Rng g(1813);
    auto rock = [&](float x, float y, float hx, float hy, float z0, float z1) {
        const float j = .03f;
        const Ring lo = {{x - hx + g.range(-j, j), y - hy + g.range(-j, j)},
                         {x + hx + g.range(-j, j), y - hy + g.range(-j, j)},
                         {x + hx + g.range(-j, j), y + hy + g.range(-j, j)},
                         {x - hx + g.range(-j, j), y + hy + g.range(-j, j)}};
        const vec2 mid(x, y);
        Ring up;
        for (vec2 p : lo) up.push_back(mid + (p - mid) * g.range(.93f, .99f));
        Ring top;
        for (vec2 p : up) top.push_back(mid + (p - mid) * .9f);
        const Color k = mix(c, dark, g.f()).scale(z0 < .7f ? .7f : .95f);
        s.loft(lo, z0, up, z1 - .035f, M_GRANITE, z0 < .6f ? wet : k);
        s.loft(up, z1 - .035f, top, z1, M_GRANITE, k, true);
    };
    // steps of blocks on all four sides, narrower from layer to layer
    const float level[] = {.25f, .62f, .9f, 1.18f, 1.46f}, reach[] = {.98f, .84f, .66f, .52f};
    for (int k = 0; k < 4; k++) {
        const float r = reach[k], w = .19f + .02f * float(k);
        s.box(0, 0, .42f, .42f, level[k], level[k + 1], M_GRANITE, wet);
        for (int side = 0; side < 4; side++)
            for (int i = -1; i <= 1; i++) {
                if (g.f() < .16f && k) continue;
                const float a = r - w, b = float(i) * .36f * (1 - .13f * float(k));
                const vec2 p = side == 0 ? vec2(a, b) : side == 1 ? vec2(-a, b) : side == 2 ? vec2(b, a) : vec2(b, -a);
                const bool deep = side < 2;
                rock(p.x, p.y, deep ? w + .06f : .17f, deep ? .17f : w + .06f, level[k] - .06f,
                     level[k + 1] - g.range(0, .07f));
            }
    }
    s.box(0, 0, .44f, .44f, 1.4f, 1.86f, M_GRANITE, c.scale(.94f), true);
    s.box(0, 0, .4f, .4f, 1.86f, 2.33f, M_GRANITE, c, true);
    s.box(0, 0, .43f, .43f, 1.84f, 1.92f, M_GRANITE, c.scale(.9f), true, true);
    for (float y : {-.52f, .3f}) {  // boulders, the left one is the mouth of the spring
        std::vector<vec2> round;
        for (int k = 0; k <= 8; k++)
            round.push_back({.19f * std::sin(PI * float(k) / 8) + .004f, 1.6f - .19f * std::cos(PI * float(k) / 8)});
        const float x = y < 0 ? .3f : .44f;
        s.turned(x, y, round, s.fine ? 14 : 8, M_GRANITE, dark,
                 [&](float a, float z) { return 1 + .09f * std::sin(a * 3 + z * 9 + y * 7); });
        s.bar(s.P(x + .14f, y, 1.55f), s.P(x + .27f, y, 1.5f), .028f, .024f, 8, M_STEEL, Color(70, 66, 58), true);
        if (s.fine)
            for (int k = 0; k < 7; k++) {  // the jet
                const float t0 = float(k) / 7, t1 = float(k + 1) / 7;
                auto q = [&](float t) { return s.P(x + .27f + .34f * t, y, 1.5f - .98f * t * t); };
                s.bar(q(t0), q(t1), .009f + .006f * t0, .009f + .006f * t1, 6, M_RAIL, Color(214, 226, 230, 74));
            }
    }
    ourLady(s.m, s.P(0, 0, 2.33f), s.f, 1.0f, s.fine, Color(188, 180, 164));
}
// Two round steps of an old pedestal, with a tree growing where the cross stood.
void oldSteps(const Site& s) {
    const Color c(176, 168, 150);
    auto eight = [](float r) {
        Ring o;
        for (int k = 0; k < 8; k++)
            o.push_back({r * std::cos(PI / 8 + PI / 4 * float(k)), r * std::sin(PI / 8 + PI / 4 * float(k))});
        return o;
    };
    s.solid(eight(1.05f), -.2f, .17f, M_GRANITE, c);
    s.solid(eight(.74f), .17f, .35f, M_GRANITE, c.scale(1.05f));
    s.solid(eight(.4f), .35f, .47f, M_GRANITE, c);
    s.level(0, 0, 0, .3f, .475f, 12, M_SOIL, Color(150, 128, 100));
}

}  // namespace

// ---------------------------------------------------------------- what the rest of the program asks for
bool alivioThing(const Site& s, const std::string& model) {
    if (model == "granite table") graniteTable(s);
    else if (model == "notice pillar") noticePillar(s);
    else if (model == "old steps") oldSteps(s);
    else if (model == "lady fountain") ladyFountain(s);
    else return false;
    return true;
}
Ring alivioOutline(bool old) {
    if (old)
        return M({{CX - CH_W, CH_S},
                  {CX + CH_W, CH_S},
                  {CX + CH_W, CH_N},
                  {CX + TW_W, CH_N},
                  {CX + TW_W, TW_N},
                  {CX - TW_W, TW_N},
                  {CX - TW_W, CH_N},
                  {CX - CH_W, CH_N}});
    const Ring half = {{HALF, 0},         {HALF, DEEP},   {NAVE + .5f, DEEP}, {NAVE + .5f, NAVE_END},
                       {BLOCK, NAVE_END}, {BLOCK, TS},    {ARM, TS},          {ARM, TN},
                       {13.4f, TN},       {13.4f, 54.9f}, {8.4f, 54.9f},      {8.4f, 57.4f}};
    Ring r = half;
    for (size_t i = half.size(); i--;) r.push_back(flip(half[i]));
    return M(r);
}
std::vector<Ring> alivioGround() { return {M(YARD), M(LAWN_E), M(LAWN_W)}; }

void World::raiseAlivio() {
    const Ring r = M(YARD);
    const vec2 mid = M({0, 38});
    if (!in(mid)) return;
    ter.decks.push_back({r, mid, 54, LEVEL});
    const Ring lawn[] = {M(LAWN_E), M(LAWN_W)};
    ter.each(mid - vec2(60, 60), mid + vec2(60, 60), [&](vec2 p, float& h) {
        bool green = false;
        for (auto& q : lawn) green |= inside(q, p) || distToRing(q, p) < 2.55f;
        if (green) h = LEVEL - .03f;
        else if (inside(r, p)) h = std::min(h, LEVEL - .3f);
    });
}

void meshAlivio(const World&, const Building& b, Mesh& m) {
    const Church c{m};
    if (b.landmark == LM_ALIVIO_OLD) return chapel(c);
    c.front();
    c.nave();
    c.transept();
    c.lantern();
    c.apse();
    c.sacristy();
    yard(c);
}

}  // namespace vv
