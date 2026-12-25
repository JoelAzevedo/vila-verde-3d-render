// House fronts that were measured on street pictures, piece by piece. data/fronts.txt lists the pieces of each front,
// in metres from its left end and above the pavement; docs/DATA.md explains the words. The other sides of such a house
// and its roof follow its notes (front.cpp).
#include "carve.h"
#include "facade.h"
#include "front.h"
#include "text.h"

namespace vv {

struct Piece {
    std::string kind, text;
    std::vector<float> n;
    std::vector<Face> f;
    std::map<std::string, std::string> key;
    std::vector<vec2> line;
    float at(size_t i, float d = 0) const { return i < n.size() ? n[i] : d; }
    bool has(const char* k) const { return key.count(k) > 0; }
    std::string str(const char* k, const char* d = "") const {
        const auto i = key.find(k);
        return i == key.end() ? d : i->second;
    }
    float num(const char* k, float d) const { return has(k) ? std::strtof(str(k).c_str(), nullptr) : d; }
    // "k=a,b" gives a and b; what is missing comes from d
    std::vector<float> nums(const char* k, std::vector<float> d) const {
        const auto w = has(k) ? words(str(k), ',') : std::vector<std::string>();
        for (size_t i = 0; i < w.size(); i++) {
            if (i >= d.size()) d.push_back(0);
            isNumber(w[i], d[i]);
        }
        return d;
    }
};
struct Elevation {
    float length = 1, foot = -1, top = 0, wear = .25f;
    std::vector<Piece> pieces;
};
namespace {

struct Ironwork {  // one cell of a railing: strokes of flat iron
    float cell = .3f;
    int far = R_SCROLLS;
    std::vector<float> top{.045f, .014f}, low{.06f, .012f};
    std::vector<std::pair<float, std::vector<vec2>>> strokes;
};
struct Book {
    std::map<std::string, Elevation> fronts;
    std::map<std::string, Ironwork> irons;
};

Face faced(std::string s) {  // "tile15#eceae4", "#ffffff"
    const size_t h = s.find('#');
    Color c;
    const bool set = h != std::string::npos && isColour(s.substr(h), c);
    const std::string name = s.substr(0, h);
    static const std::map<std::string, Mat> OWN = {{"", M_PLAIN},      {"paint", M_PLAIN}, {"steel", M_STEEL},
                                                   {"cloth", M_CLOTH}, {"tiles", M_TILE},  {"paver", M_PAVER}};
    const auto o = OWN.find(name);
    if (o != OWN.end()) return {o->second, set ? c : Color(220, 220, 216), 1, 1};
    return faceOf(set ? name + " " + s.substr(h) : name);
}
// "u,z" is a point, "@u,z,r,a0,a1" an arc round one, in degrees
void addPoints(const std::string& s, std::vector<vec2>& out) {
    std::vector<float> v;
    for (auto& w : words(s[0] == '@' ? s.substr(1) : s, ',')) v.push_back(std::strtof(w.c_str(), nullptr));
    if (s[0] != '@') {
        if (v.size() > 1) out.push_back({v[0], v[1]});
        return;
    }
    if (v.size() < 5) return;
    const int n = std::max(2, int(std::fabs(v[4] - v[3]) / 14 + .5f));
    for (int k = 0; k <= n; k++) {
        const float a = (v[3] + (v[4] - v[3]) * float(k) / float(n)) * PI / 180;
        out.push_back({v[0] + v[2] * std::cos(a), v[1] + v[2] * std::sin(a)});
    }
}
Piece pieceOf(const std::string& line) {
    Piece p;
    std::string l = line;
    const size_t a = l.find('"'), z = l.rfind('"');
    if (a != std::string::npos && z > a) p.text = l.substr(a + 1, z - a - 1), l = l.substr(0, a) + l.substr(z + 1);
    bool shape = false;
    for (auto& w : words(l, ' ')) {
        float v;
        if (w.empty()) continue;
        const size_t e = w.find('=');
        if (p.kind.empty()) p.kind = w;
        else if (w == ":") shape = true;
        else if (shape) addPoints(w, p.line);
        else if (e != std::string::npos) p.key[w.substr(0, e)] = w.substr(e + 1);
        else if (isNumber(w, v)) p.n.push_back(v);
        else if (w.find('#') != std::string::npos) p.f.push_back(faced(w));
        else p.key[w] = "1";
    }
    return p;
}
void shift(Piece& p, float du, float dz) {  // which numbers of a piece are places along the front, which are heights
    static const std::map<std::string, std::string> AXES = {
        {"skin", "uuzz"}, {"void", "uuzz"},    {"hole", "uuzz"}, {"window", "uuzz"}, {"door", "uuzz"},
        {"leaf", "uuzz"}, {"shutter", "uuzz"}, {"shop", "uuzz"}, {"vent", "uuzz"},   {"box", "uuzz"},
        {"mould", "uuz"}, {"balcony", "uuz"},  {"rail", "uuz"},  {"awning", "uuz"},  {"gutter", "uuz"},
        {"tiles", "uuz"}, {"letters", "uz"},   {"lamp", "uz"},   {"knob", "uz"},     {"cooler", "uz"},
        {"pipe", "uzz"},  {"wire", "uzuz"}};
    const auto a = AXES.find(p.kind);
    if (a != AXES.end())
        for (size_t i = 0; i < a->second.size() && i < p.n.size(); i++) p.n[i] += a->second[i] == 'u' ? du : dz;
    if (p.kind == "plate")
        for (vec2& q : p.line) q = q + vec2(du, dz);
    if (p.kind == "course") {
        for (vec2& q : p.line) q = q + vec2(du, du);
        for (float& z : p.n) z += dz;
    }
}
// "again 3 dz=2.9 {" ... "}" draws what stands between three times, each time 2.9 m higher
void gather(const std::vector<Piece>& all, size_t& i, float du, float dz, std::vector<Piece>& out) {
    for (; i < all.size() && all[i].kind != "}"; i++) {
        if (all[i].kind == "again") {
            const Piece& r = all[i];
            size_t end = i + 1;
            for (int k = 0; k < std::max(1, int(r.at(0, 1))); k++) {
                end = i + 1;
                gather(all, end, du + r.num("du", 0) * float(k), dz + r.num("dz", 0) * float(k), out);
            }
            i = end;
            continue;
        }
        out.push_back(all[i]);
        shift(out.back(), du, dz);
    }
}
const Book& book() {
    static const Book B = [] {
        Book b;
        bool ok = false;
        const std::string file = findData("fronts.txt"), s = file.empty() ? "" : readFile(file, &ok);
        std::string name;
        std::vector<Piece> all;
        auto close = [&] {
            size_t i = 0;
            if (!name.empty()) gather(all, i, 0, 0, b.fronts[name].pieces);
            all.clear();
            name.clear();
        };
        Ironwork* iron = nullptr;
        for (auto& raw : words(s, '\n')) {
            std::string l = raw;
            while (!l.empty() && std::isspace(uint8_t(l.back()))) l.pop_back();
            const size_t at = l.find_first_not_of(' ');
            if (at == std::string::npos || (l[at] == '#' && (at + 1 >= l.size() || l[at + 1] == ' '))) continue;
            const Piece p = pieceOf(l.substr(at));
            const std::string first = p.key.empty() ? "" : p.key.begin()->first;
            if (p.kind == "front") {
                close();
                const auto w = words(l.substr(at), ' ');
                name = w.size() > 1 ? w[1] : "";
                Elevation& e = b.fronts[name];
                e.length = p.at(0, 1), e.foot = p.num("foot", -1), e.top = p.num("top", 0),
                e.wear = p.num("wear", .25f);
                iron = nullptr;
            } else if (p.kind == "iron") {
                close();
                const auto w = words(l.substr(at), ' ');
                iron = &b.irons[w.size() > 1 ? w[1] : ""];
                iron->cell = p.at(0, .3f), iron->top = p.nums("top", iron->top), iron->low = p.nums("low", iron->low);
                const std::string far = p.str("far", "scrolls");
                iron->far = far == "bars" ? R_BARS : far == "lattice" ? R_LATTICE : far == "flat" ? R_FLAT : R_SCROLLS;
            } else if (p.kind == "stroke" && iron) iron->strokes.push_back({p.at(0, .012f), p.line});
            else all.push_back(p);
        }
        close();
        return b;
    }();
    return B;
}

struct Gap {  // an opening; its head may be an arc that rises over the last part of its height
    float u0, u1, z0, z1, rise;
};
Gap gapOf(const Piece& p) {
    const float w = p.at(1) - p.at(0);
    return {p.at(0), p.at(1), p.at(2), p.at(3), p.has("arch") ? w / 2 : p.num("rise", 0)};
}

class Draft {
    const World& w;
    const Building& b;
    Mesh& m;
    const Elevation& e;
    const Wall& q;
    const bool fine;
    float s, foot, plane = 0, wear;
    int count = 0;
    vec3 N, D;
    Face stone{M_GRANITE, {214, 204, 186}, 1, 1}, leaf{M_PLAIN, {240, 240, 236}, 1, 1},
        door{M_PLAIN, {96, 62, 40}, 1, 1};
    Color iron{44, 47, 49}, pointing{118, 109, 94};
    std::map<int, Paths> cuts;  // the openings of each plane, by its depth in millimetres

public:
    Draft(const World& W, const Building& B, Mesh& M, const Wall& Q, const Elevation& E, bool detail, float zero)
        : w(W),
          b(B),
          m(M),
          e(E),
          q(Q),
          fine(detail),
          s(Q.L / E.length),
          foot(zero < 9e8f ? zero : footOf(W, B, Q, E)),
          wear(E.wear) {
        N = q.N(), D = q.D();
    }
    static float footOf(const World& w, const Building& b, const Wall& q, const Elevation& e) {
        vec2 p;  // `level="E,N"`: all fronts of a house count from the ground at one place; `level="=77.8"`: from there
        if (const auto i = b.notes.find("level"); i != b.notes.end()) {
            if (i->second[0] == '=') return std::strtof(i->second.c_str() + 1, nullptr);
            if (std::sscanf(i->second.c_str(), "%f,%f", &p.x, &p.y) == 2) return w.ter.at(p);
        }
        return w.ter.at(q.at(e.foot < 0 ? q.L / 2 : e.foot * q.L / e.length, .25f));
    }
    void draw() {
        for (auto& p : e.pieces)
            if (p.kind == "plane") plane = p.at(0);
            else if (isGap(p.kind)) {
                Paths& c = cuts[level()];
                c = unite(c, {toPath(shape(gapOf(p), 0, 0))});
            }
        plane = 0;
        for (auto& p : e.pieces) one(p), count++;
    }

private:
    int level() const { return int(std::lround(plane * 1000)); }
    static bool isGap(const std::string& k) {
        return k == "window" || k == "door" || k == "shutter" || k == "shop" || k == "vent" || k == "void" ||
               k == "hole";
    }
    vec3 P(float u, float z, float o) const { return q.P(u * s, foot + z, plane + o); }
    static Paths rect(float u0, float u1, float z0, float z1) {
        return {toPath(Ring{{u0, z0}, {u1, z0}, {u1, z1}, {u0, z1}})};
    }
    Color tone(const Face& f) const {
        return f.mat < MAT_TEXTURED || f.mat == M_SQUARES || f.mat == M_SLABS || f.mat >= M_DOTTED
                   ? f.c.withA(255 - int(wear * 205))
                   : f.c;
    }
    Face face(const Piece& p, size_t i, const Face& d) const { return i < p.f.size() ? p.f[i] : d; }
    Face named(const Piece& p, const char* k, const Face& d) const { return p.has(k) ? faced(p.str(k)) : d; }

    // The outline of an opening, or one that lies `grow` outside it; `under` moves its lower edge alone.
    Ring shape(const Gap& g, float grow, float under) const {
        const float a = g.u0 - grow, c = g.u1 + grow, h = (g.u1 - g.u0) / 2, mid = (g.u0 + g.u1) / 2;
        Ring r = {{a, g.z0 - under}, {c, g.z0 - under}};
        if (g.rise < .01f) {
            r.push_back({c, g.z1 + grow});
            r.push_back({a, g.z1 + grow});
            return r;
        }
        const float R0 = (h * h + g.rise * g.rise) / (2 * g.rise), R = R0 + grow, cz = g.z1 - R0,
                    a0 = std::acos(clampv((h + grow) / R, -1.f, 1.f));
        const int n = fine ? 18 : 8;
        for (int k = 0; k <= n; k++) {
            const float t = a0 + (PI - 2 * a0) * float(k) / float(n);
            r.push_back({mid + R * std::cos(t), cz + R * std::sin(t)});
        }
        return r;
    }

    // ---- flat pieces with any outline, and the narrow faces round them
    void rim(const Ring& r, float o0, float o1, const Face& f, Color c) {
        float run = 0;
        for (size_t i = 0; i < r.size(); i++) {
            const vec2 a = r[i], z = r[(i + 1) % r.size()];
            const float l = length(z - a);
            if (l < .002f) continue;
            const vec2 n = perpR((z - a) * (1 / l));  // away from what lies on the left
            m.quad(P(a.x, a.y, o0), P(z.x, z.y, o0), P(z.x, z.y, o1), P(a.x, a.y, o1), D * n.x + vec3(0, n.y, 0), f.mat,
                   c, {run * f.su, 0}, {(run + l) * f.su, (o1 - o0) * f.sv});
            run += l;
        }
    }
    void sheet(const Paths& what, float o0, float o1, const Face& f, bool sides = true) {
        const Color c = tone(f);
        for (const Poly& p : toPolys(what)) {
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const uint32_t k = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(P(a.x, a.y, o1), N, f.mat, a.x * f.su, a.y * f.sv, c);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const bool turn = cross(v[ix[i + 1]] - v[ix[i]], v[ix[i + 2]] - v[ix[i]]) < 0;
                m.tri(k + ix[i], k + ix[turn ? i + 2 : i + 1], k + ix[turn ? i + 1 : i + 2]);
            }
            if (!sides || o1 - o0 < .004f || (!fine && o1 - o0 < .09f)) continue;
            rim(p.outer, o0, o1, f, c);
            for (auto& h : p.holes) rim(h, o0, o1, f, c);
        }
    }
    void joints(float u0, float u1, float z0, float z1, float o, float dz, float du) {  // between blocks of stone
        if (!fine) return;
        auto line = [&](float a, float c, float lo, float hi) {
            m.quad(P(a, lo, o), P(c, lo, o), P(c, hi, o), P(a, hi, o), N, M_PLAIN, pointing, {0, 0}, {1, 1});
        };
        const float half = pointing.r > 180 ? .007f : .004f;  // white pointing is wider
        int row = 0;
        const int n = dz > .05f ? std::max(1, int((z1 - z0) / dz + .5f)) : 1;
        for (int k = 0; k < n; k++, row++) {
            const float lo = z0 + (z1 - z0) * float(k) / float(n), hi = z0 + (z1 - z0) * float(k + 1) / float(n);
            if (k) line(u0, u1, lo - half, lo + half);
            if (du < .05f) continue;
            for (float u = u0 + du * (row & 1 ? .5f : 1.f); u < u1 - .1f; u += du) line(u - half, u + half, lo, hi);
        }
    }

    // ---- what rain leaves on a wall: algae and dirt that run down from its upper edge, denser in some places than in
    // others. Two colours at most, mixed into that of the wall at the knots of a fine net, so that nothing has an edge.
    struct Grime {
        Color c[2];
        float much = 0, z0 = 0, z1 = 1, long_ = 1;
        int seed = 0;
    };
    Grime grime;
    static float waves(float x, float y, int k) {  // smooth noise, 0..1
        const float fx = std::floor(x), fy = std::floor(y), u = smoothst(0, 1, x - fx), v = smoothst(0, 1, y - fy);
        const int i = int(fx), j = int(fy);
        return lerp(lerp(hash2(i, j, k), hash2(i + 1, j, k), u), lerp(hash2(i, j + 1, k), hash2(i + 1, j + 1, k), u),
                    v);
    }
    Grime grimeOf(const Piece& p, float z0, float z1) const {
        Grime g;
        const auto w = words(p.str("grime"), ',');
        if (w.empty()) return g;
        g.c[0] = g.c[1] = faced(w[0]).c;
        if (w.size() > 1) g.c[1] = faced(w[1]).c;
        g.much = p.num("much", .7f), g.long_ = p.num("runs", 1), g.z0 = z0, g.z1 = z1;
        g.seed = int(b.seed & 1023) + count * 7;
        return g;
    }
    Color dirty(Color c, float u, float z, float fade = 1) const {
        const Grime& g = grime;
        const float t = clampv((g.z1 - z) / std::max(.05f, g.z1 - g.z0), 0.f, 1.f),
                    where = waves(u * 1.7f, 0, g.seed) * .45f + waves(u * 5.3f, 0, g.seed + 1) * .33f +
                            waves(u * 13, 0, g.seed + 2) * .22f,
                    len = g.long_ * (.12f + 1.25f * waves(u * 3.1f, 4, g.seed + 3) * waves(u * 9, 4, g.seed + 4)),
                    run = smoothst(.36f, .74f, where) * (1 - smoothst(len * .35f, len + .12f, t)),
                    cloud =
                        smoothst(.42f, .86f,
                                 waves(u * 1.9f, z * 2.6f, g.seed + 5) * .6f + waves(u * 6, z * 7, g.seed + 6) * .4f) *
                        (1 - .55f * t),
                    rim = .55f * (1 - smoothst(0, .16f, t)) * (.5f + .5f * waves(u * 4, 1, g.seed + 7)),
                    k = clampv((run * .95f + cloud * .75f + rim) * g.much * fade, 0.f, 1.f),
                    other = smoothst(.45f, .68f, waves(u * 2.3f, z * 1.7f, g.seed + 8));
        return mix(c, mix(g.c[0], g.c[1], other), k).withA(c.a);
    }
    // A net over a part of the wall, `o` metres before it; windows stay free, the edges fade except the upper one.
    void soiled(const Piece& p) {
        if (!fine) return;
        const float u0 = p.at(0), u1 = p.at(1), z0 = p.at(2), z1 = p.at(3), o = p.num("o", .003f), S = .11f;
        const Face f = face(p, 0, stone);
        grime = grimeOf(p, z0, z1);
        const Color c = tone(f);
        const auto holes = toPolys(cuts[level()]);
        const int nu = std::max(1, int((u1 - u0) / S)), nz = std::max(1, int((z1 - z0) / S));
        auto at = [&](int i, int j) {
            return vec2(lerp(u0, u1, float(i) / float(nu)), lerp(z0, z1, float(j) / float(nz)));
        };
        auto fade = [&](vec2 q) {
            const float l = p.has("left") ? 1 : (q.x - u0) / .4f, r = p.has("right") ? 1 : (u1 - q.x) / .4f,
                        w = std::min({l, r, (q.y - z0) / .5f, 1.f});
            return smoothst(0, 1, w);
        };
        const uint32_t k = uint32_t(m.v.size());
        for (int j = 0; j <= nz; j++)
            for (int i = 0; i <= nu; i++) {
                const vec2 q = at(i, j);
                m.vert(P(q.x, q.y, o), N, f.mat, q.x * f.su, q.y * f.sv, dirty(c, q.x, q.y, fade(q)));
            }
        for (int j = 0; j < nz; j++)
            for (int i = 0; i < nu; i++) {
                bool free = true;
                for (int e_ = 0; e_ < 5 && free; e_++) {
                    const vec2 q = e_ < 4 ? at(i + (e_ & 1), j + (e_ >> 1)) : (at(i, j) + at(i + 1, j + 1)) / 2;
                    for (auto& h : holes) free &= !inside(h.outer, q);
                }
                if (!free) continue;
                const uint32_t a = k + uint32_t(j * (nu + 1) + i), d = a + uint32_t(nu + 1);
                m.tri(a, a + 1, d + 1);
                m.tri(a, d + 1, d);
            }
        grime.much = 0;
    }

    // ---- a profile drawn along a line. The line is given in plan, along the wall and away from it, and runs from left
    // to right; the profile in (out, up).
    void mould(const std::vector<vec2>& way, const std::vector<vec2>& prof, float z, const Face& f, bool caps,
               int from = 0, int less = 0) {
        const size_t n = way.size();
        if (n < 2 || prof.size() < 2) return;
        std::vector<vec2> miter(n);
        for (size_t i = 0; i < n; i++) {
            const vec2 d0 = i ? normalize(way[i] - way[i - 1]) : normalize(way[1] - way[0]),
                       d1 = i + 1 < n ? normalize(way[i + 1] - way[i]) : d0, a = perpL(d0), c = perpL(d1);
            miter[i] = (a + c) * (1 / std::max(.2f, 1 + dot(a, c)));
        }
        const Color c = tone(f);
        for (size_t i = size_t(from); i + 1 + size_t(less) < n; i++) {
            const vec2 a = way[i], d = way[i + 1], ma = miter[i], md = miter[i + 1];
            const float l = length(d - a);
            float up = 0;
            for (size_t k = 0; k + 1 < prof.size(); k++) {
                const vec2 lo = prof[k], hi = prof[k + 1], a0 = a + ma * lo.x, d0 = d + md * lo.x, a1 = a + ma * hi.x,
                           d1 = d + md * hi.x;
                const float h = length(hi - lo);
                if (h < .001f) continue;
                const vec3 A = P(a0.x, z + lo.y, a0.y), B = P(d0.x, z + lo.y, d0.y), C = P(d1.x, z + hi.y, d1.y),
                           E = P(a1.x, z + hi.y, a1.y);
                vec3 no = cross(B - A, E - A);
                if (length(no) < 1e-7f) no = cross(C - E, E - A);
                no = normalize(no);
                if (grime.much > 0 && std::fabs(no.y) < .3f && h > .1f) {
                    if (!fine) {
                        m.quad(A, B, C, E, no, f.mat,
                               mix(c, mix(grime.c[0], grime.c[1], .4f), grime.much * .42f).withA(c.a),
                               {a.x * f.su, up * f.sv}, {(a.x + l) * f.su, (up + h) * f.sv});
                    } else {
                        const int nu = std::max(1, int(l / .1f)), nz = std::max(1, int(h / .09f));
                        const uint32_t v0 = uint32_t(m.v.size());
                        for (int j = 0; j <= nz; j++)
                            for (int x = 0; x <= nu; x++) {
                                const float s_ = float(x) / float(nu), t = float(j) / float(nz);
                                const float run = a.x + a.y * 1.7f + l * s_, hz = z + lerp(lo.y, hi.y, t);
                                m.vert(mix(mix(A, B, s_), mix(E, C, s_), t), no, f.mat, (a.x + l * s_) * f.su,
                                       (up + h * t) * f.sv, dirty(c, run, hz));
                            }
                        const bool turn = dot(cross(B - A, C - A), no) < 0;
                        for (int j = 0; j < nz; j++)
                            for (int x = 0; x < nu; x++) {
                                const uint32_t q0 = v0 + uint32_t(j * (nu + 1) + x), q1 = q0 + uint32_t(nu + 1);
                                m.tri(q0, turn ? q1 + 1 : q0 + 1, turn ? q0 + 1 : q1 + 1);
                                m.tri(q0, turn ? q1 : q1 + 1, turn ? q1 + 1 : q1);
                            }
                    }
                } else
                    m.quad(A, B, C, E, no, f.mat, std::fabs(no.y) > .3f ? c.withA(255) : c, {a.x * f.su, up * f.sv},
                           {(a.x + l) * f.su, (up + h) * f.sv});
                up += h;
            }
        }
        if (!caps) return;
        for (int side = 0; side < 2; side++) {
            const vec2 a = side ? way.back() : way[0], t = side ? miter.back() : miter[0];
            Ring r = prof;
            if (std::fabs(r[0].x) > .001f) r.insert(r.begin(), {0, r[0].y});
            if (std::fabs(r.back().x) > .001f) r.push_back({0, r.back().y});
            Poly p;
            p.outer = simplify(r, .0005f);
            if (p.outer.size() < 3) continue;
            makeCCW(p.outer);
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const vec2 along = side ? normalize(way[n - 1] - way[n - 2]) : normalize(way[0] - way[1]);
            const vec3 no = D * along.x + N * along.y;
            const uint32_t k = uint32_t(m.v.size());
            for (vec2 x : v) m.vert(P(a.x + t.x * x.x, z + x.y, a.y + t.y * x.x), no, f.mat, x.x * f.su, x.y * f.sv, c);
            for (size_t i = 0; i + 2 < ix.size(); i += 3) {
                const vec3 g = cross(m.v[k + ix[i + 1]].p - m.v[k + ix[i]].p, m.v[k + ix[i + 2]].p - m.v[k + ix[i]].p);
                const bool turn = dot(g, no) < 0;
                m.tri(k + ix[i], k + ix[turn ? i + 2 : i + 1], k + ix[turn ? i + 1 : i + 2]);
            }
        }
    }
    Ring ragged(const std::vector<vec2>& line, float much) const {  // an outline torn as plaster tears
        Ring r;
        for (size_t i = 0; i < line.size(); i++) {
            const vec2 a = line[i], c = line[(i + 1) % line.size()], n = perpL(normalize(c - a));
            const int parts = std::max(1, int(length(c - a) / .05f));
            for (int k = 0; k < parts; k++) {
                const vec2 q = mix(a, c, float(k) / float(parts));
                const float u = q.x * 9 + q.y * 5, v = q.y * 11 - q.x * 3;
                r.push_back(q + n * (much * (.5f * std::sin(u + 1.7f * std::sin(v)) + .3f * std::sin(2.7f * u - v) +
                                             .25f * std::sin(5.3f * v + 2 * u))));
            }
        }
        return r;
    }
    void level(const Ring& plan, float z, bool up, const Face& f) {  // a horizontal face
        Poly p;
        p.outer = plan;
        makeCCW(p.outer);
        Ring v;
        std::vector<uint32_t> ix;
        triangulate(p, v, ix);
        const Color c = tone(f).withA(255);
        const vec3 no(0, up ? 1.f : -1.f, 0);
        const uint32_t k = uint32_t(m.v.size());
        for (vec2 x : v) m.vert(P(x.x, z, x.y), no, f.mat, x.x * f.su, x.y * f.sv, c);
        for (size_t i = 0; i + 2 < ix.size(); i += 3) {
            const vec3 g = cross(m.v[k + ix[i + 1]].p - m.v[k + ix[i]].p, m.v[k + ix[i + 2]].p - m.v[k + ix[i]].p);
            const bool turn = dot(g, no) < 0;
            m.tri(k + ix[i], k + ix[turn ? i + 2 : i + 1], k + ix[turn ? i + 1 : i + 2]);
        }
    }

    // ---- openings
    void reveal(const Gap& g, float d, const Face& f) {
        Ring r = shape(g, 0, 0);
        std::reverse(r.begin(), r.end());
        rim(r, -d, 0, f, tone(f));
    }
    void surround(const Piece& p, const Gap& g, bool sill) {
        const float t = p.num("trim", 0), proud = p.num("proud", .04f), spring = g.z1 - g.rise;
        const Face st = named(p, "stone", stone);
        if (t > 0) {
            const float over = p.num("lintel", t);  // the lintel may be higher than the jambs are wide
            Ring outer = shape(g, t, 0);
            if (g.rise < .01f) outer[2].y = outer[3].y = g.z1 + over;
            Paths ring = {toPath(outer)};
            if (p.has("ears")) {  // the lintel reaches out over the jambs
                const auto a = p.nums("ears", {.1f, .2f});
                ring = unite(ring, rect(g.u0 - t - a[0], g.u1 + t + a[0], g.z1 - a[1], g.z1 + over));
            }
            if (p.has("feet")) {  // and the sill's ends hang down
                const auto a = p.nums("feet", {.1f, .3f});
                ring = unite(ring, rect(g.u0 - t - a[0], g.u1 + t + a[0], g.z0 - .02f, g.z0 + a[1]));
            }
            sheet(subtract(ring, {toPath(shape(g, 0, 1))}), 0, proud, st);
            if (p.has("edge")) {  // a raised band along its outside; round an arch only above the imposts
                const auto a = p.nums("edge", {.06f, .025f});
                Paths band = subtract({toPath(outer)}, {toPath(shape(g, t - a[0], 1))});
                if (g.rise > .01f) band = intersect(band, rect(g.u0 - t - 1, g.u1 + t + 1, spring, g.z1 + t + 1));
                sheet(band, 0, proud + a[1], st);
            }
            if (p.has("joint") && fine) seams(p, g, t, proud + .0015f);
            if (p.has("impost") && fine) {
                const auto a = p.nums("impost", {.1f, .04f, .03f});
                for (int k = 0; k < 2; k++) {
                    const float u0 = k ? g.u1 - .01f : g.u0 - t - a[2], u1 = k ? g.u1 + t + a[2] : g.u0 + .01f;
                    mould({{u0, 0}, {u1, 0}},
                          {{proud, 0}, {proud + a[1], a[0] * .45f}, {proud + a[1], a[0]}, {0, a[0]}}, spring - a[0], st,
                          true);
                }
            }
            if (p.has("key") && fine) {
                const auto a = p.nums("key", {.2f, .1f, .04f});
                const float mid = (g.u0 + g.u1) / 2;
                sheet({toPath(Ring{{mid - a[0] * .38f, g.z1 - .02f},
                                   {mid + a[0] * .38f, g.z1 - .02f},
                                   {mid + a[0] / 2, g.z1 + over + a[1]},
                                   {mid - a[0] / 2, g.z1 + over + a[1]}})},
                      0, proud + a[2], st);
            }
            if (p.has("cap")) {  // a small cornice on top
                const auto a = p.nums("cap", {.16f, .12f, .05f});
                const float z = g.z1 + over, h = a[0], o = a[1];
                mould({{g.u0 - t - a[2], 0}, {g.u1 + t + a[2], 0}},
                      {{proud, 0},
                       {proud + o * .35f, h * .3f},
                       {proud + o * .4f, h * .5f},
                       {proud + o, h * .72f},
                       {proud + o, h},
                       {0, h}},
                      z, st, true);
            }
        }
        if ((sill && t > 0 && !p.has("nosill")) || p.has("sill")) {
            const auto a = p.nums("sill", {.12f, .1f, .05f});
            mould({{g.u0 - t - a[2], 0}, {g.u1 + t + a[2], 0}},
                  {{a[1] * .6f, -a[0]}, {a[1], -a[0] * .55f}, {a[1], 0}, {0, 0}}, g.z0, st, true);
            if (p.has("apron")) {
                const auto c = p.nums("apron", {.35f, .03f, 0});
                sheet(rect(g.u0 - t - c[2], g.u1 + t + c[2], g.z0 - a[0] - c[0], g.z0 - a[0]), 0, c[1], st);
            }
        }
    }
    void seams(const Piece& p, const Gap& g, float t, float o) {  // joints between the stones round an opening
        const float dz = p.num("joint", .5f), spring = g.z1 - g.rise;
        const Color c = pointing;
        const float half = pointing.r > 180 ? .007f : .004f;
        const int n = std::max(1, int((spring - g.z0) / dz + .5f));
        for (int k = 1; k < n; k++)
            for (int side = 0; side < 2; side++) {
                const float z = lerp(g.z0, spring, float(k) / float(n)), a = side ? g.u1 : g.u0 - t;
                m.quad(P(a, z - half, o), P(a + t, z - half, o), P(a + t, z + half, o), P(a, z + half, o), N, M_PLAIN,
                       c, {0, 0}, {1, 1});
            }
        if (g.rise < .3f) return;
        const float mid = (g.u0 + g.u1) / 2, h = (g.u1 - g.u0) / 2, R = (h * h + g.rise * g.rise) / (2 * g.rise);
        const int v = 2 * int(p.num("stones", 7) / 2) + 1;
        for (int k = 1; k < v; k++) {
            const float a = PI * float(k) / float(v);
            const vec2 d(std::cos(a), std::sin(a)), x = perpL(d) * half, q(mid, g.z1 - R), i = q + d * R,
                                                    e = q + d * (R + t);
            m.quad(P(i.x - x.x, i.y - x.y, o), P(e.x - x.x, e.y - x.y, o), P(e.x + x.x, e.y + x.y, o),
                   P(i.x + x.x, i.y + x.y, o), N, M_PLAIN, c, {0, 0}, {1, 1});
        }
    }
    int frameCode(Color c) const {  // the nearest of the colours that the shader knows for windows far away
        static const Color K[8] = {{222, 222, 220}, {96, 64, 48},  {50, 82, 66}, {172, 174, 176},
                                   {66, 68, 70},    {128, 44, 48}, {40, 40, 40}, {202, 192, 172}};
        int best = 0, at = 1 << 30;
        for (int i = 0; i < 8; i++) {
            const int r = c.r - K[i].r, g = c.g - K[i].g, u = c.b - K[i].b, d = r * r + g * g + u * u;
            if (d < at) at = d, best = i;
        }
        return best;
    }
    void pane(const Gap& g, float d, int look, int frame, int division, float shut) {
        const float W = g.u1 - g.u0, H = std::min(g.z1 - g.z0, 3.98f);
        const int n = std::max(1, int(std::ceil(W / 3.05f)));
        for (int k = 0; k < n; k++) {
            const float a = g.u0 + W * float(k) / float(n), c = g.u0 + W * float(k + 1) / float(n);
            const Color code(int((c - a) / 4 * 255), int(H / 4 * 255), frame << 5 | division << 3 | (look & 7),
                             int(clampv(shut, 0.f, 1.f) * 127));
            m.quad(P(a, g.z0, -d), P(c, g.z0, -d), P(c, g.z1, -d), P(a, g.z1, -d), N, M_GLASS, code, {0, 0},
                   {c - a, H});
        }
    }
    int look(const Piece& p) const {
        return p.has("look") ? int(p.num("look", 0))
                             : int(h01(b.seed, 71, count, int(p.at(0) * 10 + p.at(2) * 7)) * 7.99f);
    }
    // frame, mullions, transoms and glazing bars as one piece of joinery
    Paths joinery(const Piece& p, const Gap& g, float fw) {
        Paths t = subtract({toPath(shape(g, 0, 0))}, {toPath(shape(g, -fw, p.has("sillless") ? .2f : -fw))});
        const float over = p.num("over", g.rise > .3f ? g.rise : 0), zt = over > 0 ? g.z1 - over : g.z1,
                    W = g.u1 - g.u0;
        std::vector<float> at = {g.u0};
        for (float x : p.nums("split", {})) at.push_back(g.u0 + x);
        if (at.size() == 1)
            for (int k = 1, n = std::max(1, int(p.num("cols", W > .8f ? 2 : 1))); k < n; k++)
                at.push_back(g.u0 + W * float(k) / float(n));
        at.push_back(g.u1);
        auto add = [&](float u0, float u1, float z0, float z1) {
            const Paths r = rect(u0, u1, z0, z1);
            t.insert(t.end(), r.begin(), r.end());
        };
        const float beam = p.num("beam", fw * 1.4f) / 2;
        if (over > 0) add(g.u0, g.u1, zt - beam, zt + beam);
        const float thin = p.num("bar", .028f) / 2;
        for (size_t i = 0; i + 1 < at.size(); i++) {
            const float a = at[i], c = at[i + 1];
            if (i) add(a - fw * .8f, a + fw * .8f, g.z0, zt);
            const int rows = int(p.num("rows", 1)), sub = int(p.num("sub", 1));
            for (int k = 1; k < rows; k++) {
                const float z = g.z0 + (zt - g.z0) * float(k) / float(rows);
                add(a, c, z - thin, z + thin);
            }
            for (int k = 1; k < sub; k++) {
                const float u = a + (c - a) * float(k) / float(sub);
                add(u - thin, u + thin, g.z0, zt);
            }
        }
        for (float z : p.nums("rail", {})) add(g.u0, g.u1, g.z0 + z - fw * .6f, g.z0 + z + fw * .6f);
        for (float z : p.nums("bars", {})) add(g.u0, g.u1, g.z0 + z - thin, g.z0 + z + thin);
        if (over > 0) {
            for (int k = 1, n = int(p.num("lights", 1)); k < n; k++) {
                const float u = g.u0 + W * float(k) / float(n);
                add(u - fw * .4f, u + fw * .4f, zt, g.z1);
            }
            for (int k = 1, n = int(p.num("tiers", 1)); k < n; k++) {
                const float z = zt + over * float(k) / float(n);
                add(g.u0, g.u1, z - thin, z + thin);
            }
            const int n = int(p.num("fan", 0));
            const vec2 c((g.u0 + g.u1) / 2, zt);
            for (int k = 1; k < n; k++) {  // bars that spread from the middle of the transom
                const float a = PI * float(k) / float(n);
                const vec2 d(std::cos(a), std::sin(a)), x = perpL(d) * (fw * .42f);
                t.push_back(toPath(Ring{c - x, c + d * (W + over) - x, c + d * (W + over) + x, c + x}));
            }
        }
        return intersect(unite(t), {toPath(shape(g, 0, 0))});
    }
    void slatted(float u0, float u1, float z0, float z1, float o, float slat, Color c) {
        m.quad(P(u0, z0, o), P(u1, z0, o), P(u1, z1, o), P(u0, z1, o), N, M_SLATS,
               c.withA(clampv(int(slat / .004f), 6, 60)), {0, 0}, {u1 - u0, z1 - z0});
    }
    void window(const Piece& p) {
        const Gap g = gapOf(p);
        const float d = p.num("in", .2f), fw = p.num("fw", .055f), shut = p.num("blind", 0), H = g.z1 - g.z0;
        const Face f = face(p, 0, leaf);
        const Color blind = named(p, "blindc", {M_PLAIN, {236, 235, 230}, 1, 1}).c;
        surround(p, g, g.z0 > .25f);
        reveal(g, d,
               p.num("trim", 0) > 0 ? named(p, "stone", stone) : named(p, "side", {M_PLASTER, {232, 230, 224}, 1, 1}));
        if (!fine) {
            const int rows = int(p.num("rows", 1) * p.num("sub", 1));
            pane(g, d, look(p), frameCode(f.c), rows > 2 ? 2 : p.num("over", 0) > 0 ? 1 : 0, shut);
            return;
        }
        if (shut < .97f) {
            pane(g, d + .015f, look(p), frameCode(f.c), 3, 0);
            sheet(joinery(p, g, fw), -d - .012f, -d + .035f, f);
        }
        if (shut > .02f) {
            const float z = g.z1 - H * std::min(shut, 1.f), o = -std::max(.03f, d - .07f);
            slatted(g.u0, g.u1, z + .05f, g.z1, o, p.num("slat", .045f), blind);
            box(g.u0 + .01f, g.u1 - .01f, z, z + .05f, o - .012f, o + .012f, {M_PLAIN, blind.scale(.9f), 1, 1});
        }
    }
    void box(float u0, float u1, float z0, float z1, float o0, float o1, const Face& f) {
        sheet(rect(u0, u1, z0, z1), o0, o1, f);
    }
    void doorway(const Piece& p) {
        const Gap g = gapOf(p);
        const float d = p.num("in", .2f), over = p.num("over", g.rise > .3f ? g.rise : 0), zt = g.z1 - over,
                    W = g.u1 - g.u0;
        const Face f = face(p, 0, door);
        surround(p, g, false);
        reveal(g, d,
               p.num("trim", 0) > 0 ? named(p, "stone", stone) : named(p, "side", {M_PLASTER, {232, 230, 224}, 1, 1}));
        if (!fine) {
            m.quad(P(g.u0, g.z0, -d), P(g.u1, g.z0, -d), P(g.u1, zt, -d), P(g.u0, zt, -d), N, M_DOOR, f.c.withA(255),
                   {0, 0}, {W, zt - g.z0});
            if (over > 0) pane({g.u0, g.u1, zt, g.z1, 0}, d, look(p), frameCode(f.c), 0, 0);
            return;
        }
        if (over > 0) {  // a light above it
            Piece t = p;
            Gap l = {g.u0, g.u1, zt, g.z1, g.rise};
            t.key["cols"] = "1", t.key["rows"] = "1", t.key.erase("sub"), t.key.erase("rail"), t.key.erase("split");
            if (g.rise > .3f) t.key["over"] = std::to_string(over - .001f);
            else t.key["cols"] = p.str("lights", "1"), t.key["rows"] = p.str("tiers", "1"), t.key.erase("over");
            pane({l.u0, l.u1, l.z0, l.z1, 0}, d + .015f, look(p), frameCode(f.c), 3, 0);
            sheet(joinery(t, l, .05f), -d - .012f, -d + .035f, f);
        }
        // Leaves with raised panels. `panels=.9,.5` gives the heights of the rows from the ground up, the rest is the
        // last row; `glazed=2` makes panes of the rows from the second on.
        const int leaves = std::max(1, int(p.num("leaves", W > 1.25f ? 2 : 1)));
        std::vector<float> rows = p.nums("panels", {});
        const float edge = p.num("stile", .11f), H = zt - g.z0;
        float used = 0;
        for (float& r : rows) used += r;
        if (used < H - .3f) rows.push_back(H - used);
        const size_t glazed = size_t(p.num("glazed", 99));
        Paths frame, fields, raised;
        for (int k = 0; k < leaves; k++) {
            const float a = g.u0 + W * float(k) / float(leaves) + .004f,
                        c = g.u0 + W * float(k + 1) / float(leaves) - .004f;
            const Paths whole = rect(a, c, g.z0 + .008f, zt);
            frame.insert(frame.end(), whole.begin(), whole.end());
            const int side = std::max(1, int(p.num("across", 1)));
            float z = g.z0;
            for (size_t r = 0; r < rows.size(); r++) {
                const float lo = z + (r ? edge * .5f : edge * 1.4f),
                            hi = z + rows[r] - (r + 1 < rows.size() ? edge * .5f : edge);
                for (int x = 0; x < side; x++) {
                    const float u0 = lerp(a + edge * .5f, c - edge * .5f, float(x) / float(side)) + edge * .5f,
                                u1 = lerp(a + edge * .5f, c - edge * .5f, float(x + 1) / float(side)) - edge * .5f;
                    const Paths hole =
                        r + 1 >= glazed && p.has("halved")  // with a bar across the middle
                            ? unite(rect(u0, u1, lo, (lo + hi) / 2 - .014f), rect(u0, u1, (lo + hi) / 2 + .014f, hi))
                            : rect(u0, u1, lo, hi);
                    fields.insert(fields.end(), hole.begin(), hole.end());
                    if (r + 1 >= glazed) pane({u0, u1, lo, hi, 0}, d + .01f, 1, frameCode(f.c), 3, 0);
                    else {
                        const Paths in = rect(u0 + .045f, u1 - .045f, lo + .045f, hi - .045f);
                        raised.insert(raised.end(), in.begin(), in.end());
                        m.quad(P(u0, lo, -d), P(u1, lo, -d), P(u1, hi, -d), P(u0, hi, -d), N, f.mat, tone(f), {u0, lo},
                               {u1, hi});
                    }
                }
                z += rows[r];
            }
        }
        sheet(subtract(frame, fields), -d - .02f, -d + .028f, f);
        sheet(raised, -d, -d + .016f, f);
        const float h = g.z0 + 1.05f, u = leaves > 1 ? g.u0 + W / float(leaves) + .06f : g.u1 - .07f;
        const Color brass(196, 168, 104);
        m.tube(P(u, h, -d + .02f), P(u, h, -d + .075f), .028f, .034f, 8, M_STEEL, brass);
        box(u - .02f, u + .02f, h - .2f, h - .08f, -d + .02f, -d + .034f, {M_STEEL, brass, 1, 1});
    }
    void shutter(const Piece& p) {
        const Gap g = gapOf(p);
        const float d = p.num("in", .12f);
        const Face f = face(p, 0, {M_PLAIN, {196, 198, 198}, 1, 1});
        surround(p, g, false);
        reveal(g, d,
               p.num("trim", 0) > 0 ? named(p, "stone", stone) : named(p, "side", {M_PLASTER, {226, 224, 218}, 1, 1}));
        slatted(g.u0, g.u1, g.z0 + .06f, g.z1, -d, p.num("slat", .09f), f.c);
        box(g.u0, g.u1, g.z0, g.z0 + .06f, -d - .02f, -d + .02f, {M_PLAIN, f.c.scale(.85f), 1, 1});
    }
    void shop(const Piece& p) {
        const Gap g = gapOf(p);
        const float d = p.num("in", .12f), H = std::min(g.z1 - g.z0, 3.98f), W = g.u1 - g.u0;
        const Face f = face(p, 0, leaf);
        surround(p, g, false);
        reveal(g, d,
               p.num("trim", 0) > 0 ? named(p, "stone", stone) : named(p, "side", {M_PLASTER, {226, 224, 218}, 1, 1}));
        const int n = std::max(1, int(std::ceil(W / 3.9f)));
        const int code = int(p.num("kind", 1)) * 32 + int(p.num("look", float(int(h01(b.seed, 77, count) * 31.9f))));
        for (int k = 0; k < n; k++) {
            const float a = g.u0 + W * float(k) / float(n), c = g.u0 + W * float(k + 1) / float(n);
            m.quad(P(a, g.z0, -d), P(c, g.z0, -d), P(c, g.z1, -d), P(a, g.z1, -d), N, M_SHOP,
                   Color(int((c - a) / 4 * 255), int(H / 4 * 255), code & 255, fine ? 240 : 255), {0, 0}, {c - a, H});
        }
        if (p.has("slats"))  // a blind behind the glass
            slatted(g.u0, g.u1, g.z0 + (g.z1 - g.z0) * p.num("open", 0), g.z1, -d + .004f, p.num("slat", .035f),
                    named(p, "slats", f).c);
        if (!fine) return;
        sheet(joinery(p, g, p.num("fw", .06f)), -d - .01f, -d + .045f, f);
        for (float u : p.nums("pull", {}))  // long handles of glass doors
            m.tube(P(g.u0 + u, g.z0 + .75f, -d + .09f), P(g.u0 + u, g.z0 + 1.35f, -d + .09f), .014f, .014f, 6, M_STEEL,
                   Color(190, 194, 196));
    }
    void vent(const Piece& p) {
        const Gap g = gapOf(p);
        const Face f = face(p, 0, {M_PLAIN, {150, 152, 152}, 1, 1});
        reveal(g, .08f, f);
        slatted(g.u0, g.u1, g.z0, g.z1, -.06f, p.num("slat", .07f), f.c);
    }
    void hollow(const Piece& p) {  // a loggia, or a doorway that stands back; its sides may be splayed
        const Gap g = gapOf(p);
        const float d = p.at(4, 1);
        const auto lean = p.nums("splay", {0, 0});
        const float a = g.u0 + lean[0], c = g.u1 - lean[1];
        const Face left = face(p, 0, {M_PLASTER, {232, 230, 224}, 1, 1}), right = named(p, "right", left),
                   top = named(p, "ceiling", {M_PLASTER, {236, 234, 228}, 1, 1}),
                   floor = named(p, "floor", {M_CONCRETE, {188, 184, 174}, 1, 1});
        for (int k = 0; k < 2; k++) {
            const Face& f = k ? right : left;
            const float l = std::hypot(d, lean[size_t(k)]);
            const vec3 n = normalize(D * (k ? -d : d) + N * lean[size_t(k)]);
            const vec2 o = k ? vec2(c, -d) : vec2(g.u0, 0), i = k ? vec2(g.u1, 0) : vec2(a, -d);
            m.quad(P(o.x, g.z0, o.y), P(i.x, g.z0, i.y), P(i.x, g.z1, i.y), P(o.x, g.z1, o.y), n, f.mat, tone(f),
                   {0, g.z0 * f.sv}, {l * f.su, g.z1 * f.sv});
        }
        m.quad(P(a, g.z1, -d), P(c, g.z1, -d), P(g.u1, g.z1, 0), P(g.u0, g.z1, 0), {0, -1, 0}, top.mat,
               tone(top).withA(255), {0, 0}, {g.u1 - g.u0, d});
        m.quad(P(g.u0, g.z0, 0), P(g.u1, g.z0, 0), P(c, g.z0, -d), P(a, g.z0, -d), {0, 1, 0}, floor.mat,
               tone(floor).withA(255), {0, 0}, {g.u1 - g.u0, d});
    }

    // ---- iron
    void ironwork(vec3 a, vec3 z, float h, const std::string& kind, Color c) {
        const float L = length(z - a);
        if (L < .04f) return;
        const vec3 t = (z - a) / L, up(0, 1, 0), n = normalize(cross(t, up));
        const auto& known = book().irons;
        const auto i = known.find(kind);
        if (kind == "glass" || !fine || i == known.end()) {
            const int code = kind == "glass" ? R_GLASS : i != known.end() ? i->second.far : R_BARS;
            m.quad(a, z, z + up * h, a + up * h, n, M_RAIL, (code == R_GLASS ? Color(156, 184, 190) : c).withA(code),
                   {0, 0}, {L, h});
            const bool bare =
                code == R_GLASS && c.r == iron.r && c.g == iron.g && c.b == iron.b;  // no rail along its edge
            if (fine)
                m.tube(a + up * h, z + up * h, bare ? .008f : .02f, bare ? .008f : .02f, 5, bare ? M_PLAIN : M_STEEL,
                       bare ? Color(178, 200, 194) : c);
            return;
        }
        const Ironwork& k = i->second;
        auto strip = [&](vec3 p, vec3 r, float wide, float deep_) {
            const vec3 d = r - p, v = normalize(cross(n, d)) * (wide / 2), o = n * (deep_ / 2);
            const Mat mt = c.r + c.g + c.b > 420 ? M_PLAIN : M_STEEL;
            m.quad(p - v + o, r - v + o, r + v + o, p + v + o, n, mt, c, {0, 0}, {1, 1});
            m.quad(r - v - o, p - v - o, p + v - o, r + v - o, -n, mt, c, {0, 0}, {1, 1});
            m.quad(p + v + o, r + v + o, r + v - o, p + v - o, normalize(v), mt, c, {0, 0}, {1, 1});
            m.quad(p - v - o, r - v - o, r - v + o, p - v + o, normalize(v) * -1.f, mt, c, {0, 0}, {1, 1});
        };
        const int cells = std::max(1, int(L / k.cell + .5f));
        const float w1 = L / float(cells), sx = w1 / k.cell;
        for (int x = 0; x <= cells; x++)
            for (auto& st : k.strokes) {
                bool post = true;
                for (vec2 p : st.second) post &= std::fabs(p.x) < 1e-4f;
                if (x == cells && !post) continue;
                for (size_t j = 0; j + 1 < st.second.size(); j++) {
                    const vec2 p = st.second[j], r = st.second[j + 1];
                    strip(a + t * (w1 * float(x) + p.x * sx) + up * (p.y * h),
                          a + t * (w1 * float(x) + r.x * sx) + up * (r.y * h), st.first, .009f);
                }
            }
        strip(a + up * h, z + up * h, k.top[1], k.top[0]);
        if (k.low[0] > 0) strip(a + up * k.low[0], z + up * k.low[0], k.low[1], .02f);
    }
    void balcony(const Piece& p) {
        const float u0 = p.at(0), u1 = p.at(1), z = p.at(2), out = p.at(3, .8f), thick = p.at(4, .15f),
                    sl = p.num("slant", 0), h = p.num("h", 1), solid = p.num("solid", 0), bow = p.num("bow", 0);
        const Face f = face(p, 0, stone), under = named(p, "under", f),
                   floor = named(p, "floor", {M_CONCRETE, {190, 186, 176}, 1, 1}), para = named(p, "para", f);
        const float R = p.num("round", 0), horn = p.num("horn", 0);
        const int arc = R > 0 ? (fine ? 7 : 3) : 0;
        // `way=u,o;u,o;...`: any outline, corner by corner from left to right, both ends at a wall
        std::vector<vec2> own;
        if (p.has("way"))
            for (auto& c : words(p.str("way"), ';')) addPoints(c, own);
        // its outline `o` metres outside the given one; the front may bulge, the ends may be quarters of a circle
        auto outline = [&](float o, float back) {
            std::vector<vec2> r;
            if (own.size() > 2) {
                for (size_t i = 0; i < own.size(); i++) {
                    const vec2 a = normalize(own[i ? i : 1] - own[i ? i - 1 : 0]),
                               c = i + 1 < own.size() ? normalize(own[i + 1] - own[i]) : a, x = perpL(a), y = perpL(c);
                    r.push_back(own[i] + (x + y) * (o / std::max(.2f, 1 + dot(x, y))));
                }
                return r;
            }
            for (int side = 0; side < 2 && arc; side++)
                for (int k = 0; k <= arc; k++) {
                    const float t = PI / 2 * float(k) / float(arc), a = side ? PI / 2 - t : PI - t;
                    r.push_back(
                        {(side ? u1 - R : u0 + R) + (R + o) * std::cos(a), back + (out + o - back) * std::sin(a)});
                }
            if (arc) return r;
            r.push_back({u0 - o, back});
            if (const auto w = p.nums("swell", {0, 0, 0}); w[1] > 0) {  // it comes further out round one place
                r.push_back({u0 - o, out + o});
                const int n = fine ? 14 : 6;
                for (int k = 0; k <= n; k++) {
                    const float t = 2 * float(k) / float(n) - 1;
                    r.push_back({w[0] + w[1] * t, out + o + w[2] * (.5f + .5f * std::cos(PI * t))});
                }
                r.push_back({u1 + o, out + o});
                r.push_back({u1 + o, back});
                return r;
            }
            const int n = bow > 0 ? (fine ? 8 : 4) : 1;
            for (int k = 0; k <= n; k++) {
                const float t = 2 * float(k) / float(n) - 1;
                r.push_back({lerp(u0 + sl, u1 - sl, (t + 1) / 2) + o * (k == 0   ? -1.f
                                                                        : k == n ? 1.f
                                                                                 : 0.f),
                             out + o + bow * (1 - t * t)});
            }
            r.push_back({u1 + o, back});
            return r;
        };
        const std::vector<vec2> way = outline(0, 0);
        std::vector<vec2> prof = p.line;
        if (prof.size() < 2) prof = {{0, -thick}, {0, 0}};
        grime = grimeOf(p, z - thick, z + solid);
        mould(way, prof, z, f, false);
        level(outline(prof[0].x, 0), z + prof[0].y, false, under);
        level(outline(prof.back().x, 0), z + prof.back().y, true, floor);
        float at = z;
        if (solid > 0) {
            const float t = p.num("thick", .1f), low = p.num("skirt", 0);
            mould(way, {{0, -low}, {0, solid}}, z, para, false);
            grime.much = 0;
            mould(way, {{0, solid}, {-t, solid}, {-t, 0}}, z, para, false);
            if (horn > 0 && arc)  // the parapet is higher where it is round
                for (int side = 0; side < 2; side++) {
                    const auto from = side ? way.end() - arc - 1 : way.begin();
                    mould({from, from + arc + 1}, {{0, solid}, {0, solid + horn}, {-t, solid + horn}, {-t, solid}}, z,
                          para, true);
                }
            at += solid;
        }
        grime.much = 0;
        const std::string kind = p.str("rail", solid > 0 ? "" : "bars");
        if (kind.empty()) return;
        const float in = p.num("inset", solid > 0 ? .05f : .03f), top = h - (at - z);
        const Color c = named(p, "iron", {M_STEEL, iron, 1, 1}).c;
        const std::vector<vec2> r = outline(-in, p.num("back", 0));
        for (size_t k = 0; k + 1 < r.size(); k++)
            ironwork(P(r[k].x, at, r[k].y), P(r[k + 1].x, at, r[k + 1].y), top, kind, c);
    }
    void louvred(const Piece& p) {  // a leaf of a shutter: a frame round fields of slats
        const float u0 = p.at(0), u1 = p.at(1), z0 = p.at(2), z1 = p.at(3), o = p.at(4, .03f);
        const Face f = face(p, 0, {M_PLAIN, {74, 52, 44}, 1, 1});
        if (!fine) return slatted(u0, u1, z0, z1, o + .03f, .06f, f.c);
        const float e = std::min(.065f, (u1 - u0) * .2f);
        const auto rails = p.nums("rails", {(z1 - z0) * .5f});
        Paths holes;
        float lo = z0 + e * 1.3f;
        for (size_t k = 0; k <= rails.size(); k++) {
            const float hi = k < rails.size() ? z0 + rails[k] - e * .5f : z1 - e;
            const Paths r = rect(u0 + e, u1 - e, lo, hi);
            holes.insert(holes.end(), r.begin(), r.end());
            slatted(u0 + e, u1 - e, lo, hi, o + .012f, p.num("slat", .05f), f.c.scale(.94f));
            lo = hi + e;
        }
        sheet(subtract(rect(u0, u1, z0, z1), holes), o, o + .038f, f);
    }
    void awning(const Piece& p) {
        const float u0 = p.at(0), u1 = p.at(1), z = p.at(2), drop = p.at(3, .7f), out = p.at(4, 1.1f),
                    v = p.num("valance", .2f), in = p.num("narrow", 0);
        const Face f = face(p, 0, {M_CLOTH, {230, 224, 208}, 1, 1});
        const Color c = f.c, c2 = named(p, "edge", f).c;
        const vec3 A = P(u0, z, .06f), B = P(u1, z, .06f), C = P(u1 - in, z - drop, out), E = P(u0 + in, z - drop, out),
                   d(0, v, 0), n = normalize(cross(B - A, A - E));
        const int parts = fine ? 2 * int(p.num("stripes", 0)) + 1 : 1;  // stripes of a second colour from front to back
        const Color c3 = named(p, "stripe", f).c;
        for (int k = 0; k < parts; k++) {
            const float a = float(k) / float(parts), e_ = float(k + 1) / float(parts);
            m.quad(E + (C - E) * a, E + (C - E) * e_, A + (B - A) * e_, A + (B - A) * a, n, M_CLOTH, k & 1 ? c3 : c,
                   {(u1 - u0) * a, 0}, {(u1 - u0) * e_, 1.3f});
        }
        m.quad(A - d * .06f, B - d * .06f, C - d * .06f, E - d * .06f, -n, M_CLOTH, c.scale(.8f), {0, 0},
               {u1 - u0, 1.3f});
        m.quad(E - d, C - d, C, E, N, M_CLOTH, c2, {0, 0}, {u1 - u0, v});
        if (!fine) return;
        m.quad(E, C, C - d, E - d, -N, M_CLOTH, c2.scale(.8f), {0, 0}, {u1 - u0, v});
        for (float u : {u0 + .04f, u1 - .04f})
            m.tube(P(u, z - drop * .9f - .1f, .05f), P(u + (u < (u0 + u1) / 2 ? in : -in), z - drop, out - .02f), .012f,
                   .012f, 5, M_STEEL, Color(170, 172, 172));
    }
    // A street lantern that stands on a wrought bracket: z is the foot of its glass, `big` the width of its roof.
    void lantern(float u, float z, float big, float out, Color c) {
        const float k = big / .5f;
        auto at = [&](float x, float y, float o) { return P(u + x * k, z + y * k, out + o * k); };
        const Color glass(122, 132, 126);
        m.tube(P(u, z - .52f * k, .02f), P(u, z - .08f * k, .02f), .022f * k, .022f * k, fine ? 6 : 4, M_STEEL, c);
        vec3 last = P(u, z - .48f * k, .03f);
        for (int i = 1; i <= 6; i++) {
            const float t = float(i) / 6 * PI / 2;
            const vec3 q = P(u, z - .48f * k + .44f * k * std::sin(t), .03f + (out - .03f) * (1 - std::cos(t)));
            m.tube(last, q, .017f * k, .017f * k, fine ? 6 : 4, M_STEEL, c);
            last = q;
        }
        if (fine) {  // a scroll in the corner
            last = P(u, z - .1f * k, .06f);
            for (int i = 1; i <= 12; i++) {
                const float t = float(i) / 12 * 5.2f, r = .1f * k * (1 - .055f * float(i));
                const vec3 q =
                    P(u, z - .1f * k - .12f * k + r * std::cos(t), .06f + .1f * k + r * std::sin(t) - .1f * k);
                m.tube(last, q, .009f * k, .009f * k, 4, M_STEEL, c);
                last = q;
            }
        }
        m.tube(at(0, -.06f, 0), at(0, .02f, 0), .04f * k, .075f * k, fine ? 8 : 4, M_STEEL, c);
        const vec2 S[4] = {{1, 1}, {1, -1}, {-1, -1}, {-1, 1}};
        for (int i = 0; i < 4; i++) {
            const vec2 a = S[i], b_ = S[(i + 1) % 4], n = (a + b_) * .5f;
            const vec3 no = normalize(D * n.x + N * n.y);
            const vec3 p0 = at(a.x * .1f, .02f, a.y * .1f), p1 = at(b_.x * .1f, .02f, b_.y * .1f),
                       p2 = at(b_.x * .2f, .48f, b_.y * .2f), p3 = at(a.x * .2f, .48f, a.y * .2f);
            m.quad(p1, p0, p3, p2, no, M_LAMP, glass, {0, 0}, {1, 1});
            m.tube(p0, p3, .012f * k, .012f * k, 4, M_STEEL, c);
            m.tube(p2, p3, .014f * k, .014f * k, 4, M_STEEL, c);
            const vec3 e0 = at(a.x * .25f, .48f, a.y * .25f), e1 = at(b_.x * .25f, .48f, b_.y * .25f),
                       t0 = at(a.x * .07f, .68f, a.y * .07f), t1 = at(b_.x * .07f, .68f, b_.y * .07f),
                       up = normalize(no + vec3(0, .9f, 0));
            m.quad(e1, e0, t0, t1, up, M_STEEL, c, {0, 0}, {1, 1});
            m.quad(at(b_.x * .25f, .455f, b_.y * .25f), at(a.x * .25f, .455f, a.y * .25f), e0, e1, no, M_STEEL, c,
                   {0, 0}, {1, 1});
            m.quad(at(b_.x * .07f, .74f, b_.y * .07f), at(a.x * .07f, .74f, a.y * .07f),
                   at(a.x * .02f, .78f, a.y * .02f), at(b_.x * .02f, .78f, b_.y * .02f), up, M_STEEL, c, {0, 0},
                   {1, 1});
            m.quad(t1, t0, at(a.x * .07f, .74f, a.y * .07f), at(b_.x * .07f, .74f, b_.y * .07f), no, M_STEEL, c, {0, 0},
                   {1, 1});
        }
        m.tube(at(0, .77f, 0), at(0, .88f, 0), .02f * k, .006f * k, 5, M_STEEL, c);
    }
    void cooler(float u, float z) {  // the outside unit of an air conditioner
        box(u - .4f, u + .4f, z, z + .56f, .05f, .36f, {M_PLAIN, {226, 226, 222}, 1, 1});
        if (!fine) return;
        Ring r;
        for (int k = 0; k < 16; k++)
            r.push_back({u - .1f + .22f * std::cos(k * PI / 8), z + .28f + .22f * std::sin(k * PI / 8)});
        sheet({toPath(r)}, .36f, .366f, {M_PLAIN, {70, 72, 74}, 1, 1});
    }

    void one(const Piece& p) {
        const std::string& k = p.kind;
        if (k == "plane") plane = p.at(0);
        else if (k == "stone") stone = face(p, 0, stone);
        else if (k == "joinery") leaf = face(p, 0, leaf);
        else if (k == "doors") door = face(p, 0, door);
        else if (k == "irons") iron = face(p, 0, stone).c;
        else if (k == "wear") wear = p.at(0, wear);
        else if (k == "pointing") pointing = face(p, 0, stone).c;
        else if (k == "skin") {
            const float low = p.at(2) < .01f ? std::min(p.at(2), b.zmin - .5f - foot) : p.at(2);
            sheet(subtract(rect(p.at(0), p.at(1), low, p.at(3)), cuts[level()]), 0, p.at(4), face(p, 0, stone));
        } else if (k == "window") window(p);
        else if (k == "door") doorway(p);
        else if (k == "shutter") shutter(p);
        else if (k == "shop") shop(p);
        else if (k == "vent") vent(p);
        else if (k == "void") hollow(p);
        else if (k == "grime") soiled(p);
        else if (k == "box") {
            const Face f = face(p, 0, stone);
            const float low = p.at(2) < .01f ? std::min(p.at(2), b.zmin - .5f - foot) : p.at(2);
            Paths r = rect(p.at(0), p.at(1), low, p.at(3));
            if (p.has("cut")) r = subtract(r, cuts[level()]);
            sheet(r, p.at(4), p.at(5), f);
            if (p.has("joint")) {
                const auto a = p.nums("joint", {.5f, 0});
                joints(p.at(0), p.at(1), std::max(0.f, p.at(2)), p.at(3), p.at(5) + .0015f, a[0], a[1]);
            }
        } else if (k == "plate") {
            Paths r = {toPath(p.has("rag") ? ragged(p.line, p.num("rag", .05f)) : p.line)};
            if (p.has("cut")) r = subtract(r, cuts[level()]);
            sheet(unite(r), p.at(0), p.at(1), face(p, 0, stone));
        } else if (k == "course") {  // a row of stones: a shade and slightly uneven edges for each
            const Face f = face(p, 0, stone);
            const float gap = p.num("gap", .03f) / 2, out = p.num("out", .012f);
            for (size_t i = 0; i < p.line.size(); i++) {
                const float a = p.line[i].x, c = p.line[i].y, z0 = p.at(0), z1 = p.at(1);
                auto dice = [&](int n) { return h01(b.seed, 211 + n, int(a * 50), int(z0 * 50)); };
                Ring r;
                const vec2 at[4] = {{a, z0}, {c, z0}, {c, z1}, {a, z1}};
                for (int e_ = 0; e_ < 4; e_++) {  // corners cut off a little, a bend in the middle of long edges
                    const vec2 q = at[e_], to = at[(e_ + 1) % 4], d = normalize(to - q), in = perpL(d);
                    const float l = length(to - q), r0 = std::min(.03f + .03f * dice(e_), l * .2f),
                                r1 = std::min(.03f + .03f * dice((e_ + 1) % 4), l * .2f);
                    r.push_back(q + d * (gap + r0) + in * (gap + .008f * dice(e_ + 4)));
                    if (l > .4f) r.push_back(q + d * (l * (.35f + .3f * dice(e_ + 8))) + in * (gap - .008f));
                    r.push_back(q + d * (l - gap - r1) + in * (gap + .008f * dice(e_ + 12)));
                }
                Face g = f;
                const float shade = .86f + .24f * dice(17), warm = .05f * (dice(18) - .5f);
                g.c = Color(int(clampv(float(f.c.r) * shade * (1 + warm), 0.f, 255.f)),
                            int(clampv(float(f.c.g) * shade, 0.f, 255.f)),
                            int(clampv(float(f.c.b) * shade * (1 - warm * 1.6f), 0.f, 255.f)));
                sheet(fine ? subtract({toPath(r)}, cuts[level()]) : Paths{toPath(r)}, 0, out, g);
            }
        } else if (k == "mould") {
            std::vector<vec2> way = {{p.at(0), 0}, {p.at(1), 0}};
            const float l = p.num("l", 0), r = p.num("r", 0);  // it goes round the corner of the house
            if (l > 0) way.insert(way.begin(), {p.at(0), -l});
            if (r > 0) way.push_back({p.at(1), -r});
            mould(way, p.line, p.at(2), face(p, 0, stone), true);
        } else if (k == "balcony") balcony(p);
        else if (k == "rail")
            ironwork(P(p.at(0), p.at(2), p.num("o", .06f)), P(p.at(1), p.at(2), p.num("o", .06f)), p.at(3, 1),
                     p.str("kind", "bars"), face(p, 0, {M_STEEL, iron, 1, 1}).c);
        else if (k == "letters") {
            if (!fine) return;
            const float h = p.at(2, .3f);
            Mesh none;
            const float own = plainLetters(none, p.text, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, h, iron);
            const size_t n = letterShapes(p.text, "Inter-SemiBold-latin.ttf").size();
            const float wide = p.num("wide", own), slim = std::min(1.f, wide / std::max(own, .01f)),
                        gap = n > 1 ? (wide - own * slim) / float(n - 1) : 0;
            plainLetters(m, p.text, P(p.at(0), p.at(1), p.num("o", .06f)), D * slim, {0, 1, 0}, h,
                         face(p, 0, {M_PLAIN, iron, 1, 1}).c, p.num("thick", .02f), gap);
        } else if (k == "awning") awning(p);
        else if (k == "lamp") {
            const Color c = face(p, 0, {M_STEEL, {30, 32, 34}, 1, 1}).c;
            if (p.has("hangs")) wallLantern(m, q, p.at(0) * s, foot + p.at(1), c);
            else lantern(p.at(0), p.at(1), p.at(2, .5f), p.num("o", .5f), c);
        } else if (k == "pipe") {
            const float r = p.num("r", .045f), o = p.num("o", .07f);
            m.tube(P(p.at(0), p.at(1), o), P(p.at(0), p.at(2), o), r, r, fine ? 8 : 4, M_STEEL,
                   face(p, 0, {M_STEEL, {160, 164, 166}, 1, 1}).c);
        } else if (k == "gutter")
            m.tube(P(p.at(0), p.at(2), p.num("o", .4f)), P(p.at(1), p.at(2), p.num("o", .4f)), p.num("r", .06f),
                   p.num("r", .06f), fine ? 8 : 4, M_STEEL, face(p, 0, {M_STEEL, {160, 164, 166}, 1, 1}).c);
        else if (k == "tiles") {
            if (fine)
                eaveTiles(m, P(p.at(0), p.at(2), p.at(3, .4f)), P(p.at(1), p.at(2), p.at(3, .4f)), N,
                          face(p, 0, {M_BRICK, {176, 108, 82}, 1, 1}).c, p.num("step", .21f));
        } else if (k == "cooler") cooler(p.at(0), p.at(1));
        else if (k == "leaf") louvred(p);
        else if (k == "knob") {  // a cone of iron on the corner of a railing
            const float r = p.at(2, .05f), o = p.num("o", .4f), at[] = {0, .6f, 1.5f, 2.4f, 3.3f},
                        w1[] = {.45f, .5f, 1, .75f, .08f};
            const Color c = face(p, 0, {M_STEEL, iron, 1, 1}).c;
            for (int i = 0; i < 4; i++)
                m.tube(P(p.at(0), p.at(1) + at[i] * r, o), P(p.at(0), p.at(1) + at[i + 1] * r, o), w1[i] * r,
                       w1[i + 1] * r, fine ? 8 : 4, M_STEEL, c);
        } else if (k == "wire" && fine) {
            const float sag = p.num("sag", .08f), o = p.num("o", .05f);
            vec3 last = P(p.at(0), p.at(1), o);
            for (int i = 1; i <= 8; i++) {
                const float t = float(i) / 8;
                const vec3 a = P(lerp(p.at(0), p.at(2), t), lerp(p.at(1), p.at(3), t) - sag * 4 * t * (1 - t), o);
                m.tube(last, a, .009f, .009f, 3, M_PLAIN, face(p, 0, {M_PLAIN, {38, 38, 40}, 1, 1}).c);
                last = a;
            }
        }
    }
};
}  // namespace

const Elevation* elevationOf(const Building& b, int side) { return elevationOf(b, std::to_string(side)); }
const Elevation* elevationOf(const Building& b, const std::string& side) {
    if (b.notes.empty()) return nullptr;
    const auto i = b.notes.find("drawn" + side);
    if (i == b.notes.end()) return nullptr;
    const auto f = book().fronts.find(i->second);
    return f == book().fronts.end() ? nullptr : &f->second;
}
float elevationTop(const World& w, const Building& b) {
    for (size_t i = 0; i < b.fp.size(); i++)
        if (const Elevation* e = elevationOf(b, int(i)); e && e->top > 0)
            return Draft::footOf(w, b, Wall(b.fp[i], b.fp[(i + 1) % b.fp.size()]), *e) + e->top;
    return 0;
}
float elevationFoot(const World& w, const Building& b) {
    const Elevation* e = elevationOf(b, b.front);
    const Wall q(b.fp[size_t(b.front)], b.fp[size_t(b.front + 1) % b.fp.size()]);
    return e ? Draft::footOf(w, b, q, *e) : w.ter.at(q.at(q.L / 2, .25f));
}
void meshElevation(const World& w, const Building& b, Mesh& m, const Wall& q, const Elevation& e, bool detail,
                   float foot) {
    Draft(w, b, m, q, e, detail, foot).draw();
}
void elevationLights(const World& w, std::vector<vec4>& out) {
    for (auto& b : w.buildings)
        for (size_t i = 0; i < b.fp.size(); i++)
            if (const Elevation* e = elevationOf(b, int(i))) {
                const Wall q(b.fp[i], b.fp[(i + 1) % b.fp.size()]);
                for (auto& p : e->pieces)
                    if (p.kind == "lamp") {
                        const bool hangs = p.has("hangs");
                        const vec3 a =
                            q.P(p.at(0) * q.L / e->length, Draft::footOf(w, b, q, *e) + p.at(1) + (hangs ? -.2f : .3f),
                                p.num("o", .5f) + .3f);
                        out.push_back({a.x, a.y, a.z, 7.f});
                    }
            }
}

}  // namespace vv
