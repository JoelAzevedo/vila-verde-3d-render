// Reads the fronts of front.h and draws them; also knows what is usual for houses nobody has looked at closely.
#include "front.h"

namespace vv {

// ---------------------------------------------------------------- words and faces
std::vector<std::string> words(const std::string& s, char by) {
    std::vector<std::string> o;
    std::string t;
    for (char c : s + by)
        if (c != by) t += c;
        else {
            if (!t.empty() || by != ' ') o.push_back(t);
            t.clear();
        }
    return o;
}
bool isNumber(const std::string& s, float& v) {
    char* e = nullptr;
    const float f = std::strtof(s.c_str(), &e);
    if (e == s.c_str() || *e) return false;
    v = f;
    return true;
}
bool isColour(const std::string& s, Color& c) {
    if (s.size() != 7 || s[0] != '#') return false;
    c = Color::hex(uint32_t(std::strtoul(s.c_str() + 1, nullptr, 16)));
    return true;
}
static bool faceNamed(const std::string& n, Face& f) {
    static const std::map<std::string, Face> F = {
        {"plaster", {M_PLASTER, {238, 236, 230}, 1, 1}},
        {"rough", {M_PLASTER, {214, 208, 196}, 3.4f, 3.4f}},
        {"tile15", {M_SQUARES, {236, 234, 229}, 1.333f, .8f}},
        {"tile", {M_GTILE, {236, 234, 229}, 1, 1}},
        {"dotted", {M_DOTTED, {255, 255, 255}, 1.429f, .857f}},
        {"slabs", {M_SLABS, {206, 200, 190}, 1, 1}},
        {"standing", {M_STANDING, {236, 234, 229}, 1.165f, 1}},
        {"slim", {M_SLIM, {236, 234, 229}, 1.75f, 1}},
        {"glazedbrick", {M_GTILE, {236, 234, 229}, .91f, 1.72f}},
        {"mosaic", {M_GTILE, {150, 130, 110}, 7, 4.2f}},
        {"azulejo", {M_AZULEJO, {238, 241, 246}, 1, 1}},
        {"lozenge", {M_LOZENGE, {238, 241, 246}, 1, 1}},
        {"rosette", {M_ROSETTE, {232, 230, 224}, 1, 1}},
        {"roughcast", {M_CAST, {238, 236, 230}, 1, 1}},
        {"blocks", {M_BLOCKS, {226, 222, 212}, 1, 1}},
        {"bigblocks", {M_BLOCKS, {226, 222, 212}, .7f, .7f}},
        {"brick", {M_BRICK, {190, 130, 104}, 1, 1}},
        {"ashlar", {M_ASHLAR, {214, 206, 192}, 1, 1}},
        {"rubble", {M_RUBBLE, {238, 232, 220}, 1, 1}},
        {"split", {M_SPLIT, {226, 220, 208}, 1, 1}},
        {"granite", {M_GRANITE, {200, 194, 184}, 1, 1}},
        {"concrete", {M_CONCRETE, {198, 194, 184}, 1, 1}},
        {"metal", {M_METAL, {196, 198, 200}, 1, 1}},
        {"panel", {M_PLAIN, {90, 92, 96}, 1, 1}},
        {"wood", {M_WOOD, {130, 86, 56}, 1, 1}},
    };
    auto i = F.find(n);
    if (i == F.end()) return false;
    f = i->second;
    return true;
}
static void tint(Face& f, Color c) {  // pictures of brick and stone have colours of their own
    // the notes give colours as the camera saw them, in warm sunlight: a little less of it
    const int g = (c.r * 3 + c.g * 6 + c.b) / 10;
    c = mix(c, Color(g, g, g), .16f);
    if (f.mat == M_BRICK)
        f.c = mix(Color(int(c.r * 1.16f), int(c.g * 1.2f), int(c.b * 1.24f)), Color(178, 160, 148), .3f);
    else if (f.mat == M_RUBBLE || f.mat == M_SPLIT) f.c = Color(int(c.r * 1.12f), int(c.g * 1.12f), int(c.b * 1.14f));
    else f.c = c;
}
Face faceOf(const std::string& s, Face f) {
    for (auto& w : words(s, ' ')) {
        Color c;
        if (isColour(w, c)) tint(f, c);
        else faceNamed(w, f);
    }
    return f;
}
static const char* const FRAMES[] = {"white", "brown", "green", "alu", "dark", "red", "black", "cream"};
static const char* const PANES[] = {"plain", "transom", "small", "single"};

// ---------------------------------------------------------------- what a house looks like
static Look noted(const Building& b) {  // from the survey
    Look k;
    auto get = [&](const char* key) -> const std::string& {
        static const std::string none;
        auto i = b.notes.find(key);
        return i == b.notes.end() ? none : i->second;
    };
    float v;
    Color c;
    for (auto& w : words(get("storeys"), ' '))
        if (isNumber(w, v)) k.h.push_back(v);
    if (k.h.empty()) k.h.assign(size_t(b.levels), b.levelH);
    for (auto& w : words(get("walls"), '|')) k.walls.push_back(faceOf(w));
    for (auto& w : words(get("stone"), ' ')) {
        if (w == "none") break;
        if (w == "quoins") k.quoins = true;
        else if (w == "course") k.course = true;
        else if (w.size() == 3 && w.compare(0, 2, "to") == 0) k.trimTo = k.courseTo = w[2] - '0';
        else if (isNumber(w, v)) k.trim = v;
        else if (isColour(w, c)) tint(k.stone, c);
        else faceNamed(w, k.stone);
    }
    for (auto& w : words(get("base"), ' ')) {
        if (isNumber(w, v)) k.baseH = v;
        else if (isColour(w, c)) tint(k.base, c);
        else faceNamed(w, k.base);
    }
    if (get("base").find_first_not_of("0123456789. ") == std::string::npos)
        k.base = {M_PLASTER, k.wall(0).c.scale(.74f), 1, 1};
    for (auto& w : words(get("frames"), ' ')) {
        for (int i = 0; i < 8; i++)
            if (w == FRAMES[i]) k.frame = i;
        for (int i = 0; i < 4; i++)
            if (w == PANES[i]) k.pane = i;
    }
    k.old = k.pane == 2 || get("stone").compare(0, 7, "granite") == 0;
    for (auto& w : words(get("shutters"), ' ')) {
        if (w == "leaves") k.leaves = true, k.down = .3f;
        else if (w == "none") k.down = 0;
        else if (isNumber(w, v)) k.down = v;
        else if (isColour(w, c)) (k.leaves ? k.leaf : k.blind) = c;
    }
    {
        Color* to = &k.railC;
        k.para = k.wall(1);
        k.depth = k.old ? .55f : 1.2f;
        bool top = false;
        for (auto& w : words(get("balconies"), ' ')) {
            if (w == "bars") k.rail = R_BARS;
            else if (w == "lattice") k.rail = R_LATTICE;
            else if (w == "scrolls") k.rail = R_SCROLLS;
            else if (w == "flat") k.rail = R_FLAT;
            else if (w == "tubes") k.rail = R_TUBES;
            else if (w == "glass") k.rail = R_GLASS;
            else if (w == "hung") k.hung = true;
            else if (w == "solid" || w == "low") {
                k.paraH = w == "solid" ? .95f : .5f;
                to = &k.para.c;
            } else if (w == "rail") to = &k.railC, top = true;
            else if (w == "inside") to = &k.inside.c, k.dim = true;
            else if (w == "slab" || w == "sides") to = &k.slab;
            else if (isNumber(w, v)) k.depth = v;
            else if (isColour(w, c)) *to = c;
            else faceNamed(w, k.para);
        }
        if (top && k.paraH > 0) k.rail = R_TUBES;
    }
    for (auto& w : words(get("eaves"), ' ')) {
        if (w == "tiles") k.eave = E_TILES;
        else if (w == "slab") k.eave = E_SLAB;
        else if (w == "stone") k.eave = E_STONE;
        else if (w == "parapet") k.eave = E_PARAPET;
        else if (w == "wood") k.eave = E_WOOD, k.eaveC = Color(104, 72, 50);
        else if (isNumber(w, v)) k.over = v;
        else isColour(w, k.eaveC);
    }
    {
        int i = 0;
        for (auto& w : words(get("bands"), ' ')) {
            if (isNumber(w, v)) (i++ ? k.bandTop : k.bandLow) = v;
            else if (isColour(w, c)) tint(k.band, c);
            else faceNamed(w, k.band);
        }
        for (auto& w : words(get("louvres"), ' '))
            if (!isColour(w, k.louvreC)) isNumber(w, k.louvre);
    }
    isColour(get("doors"), k.door);
    isNumber(get("wear"), k.wear);
    k.sign = isColour(get("signs"), k.signC);
    for (auto& w : words(get("awnings"), ' '))
        if (w == "front") k.awnFront = true;
        else if (!isColour(w, k.awnC)) isNumber(w, k.awn);
    if (k.awn > 1) k.awnD = k.awn;  // more than all of them: how far they come out
    isColour(get("pipes"), k.pipe);
    if (!get("attic").empty()) {
        int i = 0;
        for (auto& w : words(get("attic"), ' '))
            if (w == "front") k.atticFront = true;
            else if (w == "blind") k.atticBlind = true;
            else if (isColour(w, c)) tint(k.attic, c);
            else if (!isNumber(w, v)) faceNamed(w, k.attic);
            else (i == 0 ? k.atticIn : i == 1 ? k.atticH : k.atticSlope) = v, i++;
    }
    if (!get("arcade").empty()) {
        k.column = {M_CONCRETE, {200, 196, 186}, 1, 1};
        for (auto& w : words(get("arcade"), ' ')) {
            if (isNumber(w, v)) k.arcade = v;
            else if (w == "raised") k.raised = true;
            else if (isColour(w, c)) tint(k.column, c);
            else faceNamed(w, k.column);
        }
    }
    if (!get("jetty")
             .empty()) {  // "0.55 0.5 #6e3e2a s0 s1": how far out, how far down, the boards underneath, which sides
        int i = 0;
        for (auto& w : words(get("jetty"), ' '))
            if (w.size() > 1 && w[0] == 's' && std::isdigit(uint8_t(w[1])))
                k.jettied.push_back(std::atoi(w.c_str() + 1));
            else if (!isColour(w, k.jettyC) && isNumber(w, v)) (i++ ? k.jettyDrop : k.jetty) = v;
    }
    if (!get("panels").empty()) k.panels = true, k.panel = faceOf(get("panels"));
    k.patch = faceOf(get("accent2"), k.wall(1));
    for (auto& w : words(get("tints"), ' '))
        if (isColour(w, c)) k.tints.push_back(c);
    return k;
}

static Look usual(const Building& b) {  // for houses that are only known from above
    Look k;
    Rng r(b.seed ^ 0xF207);
    const bool flat = b.kind == BK::Apartment, modern = b.flags & BF_MODERN, shops = b.flags & BF_SHOPS;
    k.old = b.flags & BF_OLD;
    for (int lv = 0; lv < b.levels; lv++) k.h.push_back(lv || !shops ? b.levelH : 3.7f);
    auto skin = [&](Skin s, Color c) {
        Face f;
        switch (s) {
            case Skin::Granite: faceNamed(r.chance(.7f) ? "rubble" : "ashlar", f); return f;
            case Skin::Azulejo: faceNamed("azulejo", f); return f;
            case Skin::Tiles:
                faceNamed(flat ? (r.chance(.6f) ? "tile15" : "tile") : r.chance(.5f) ? "tile" : "glazedbrick", f);
                break;
            case Skin::Mosaic: faceNamed("mosaic", f); break;
            case Skin::Brick: faceNamed("brick", f); break;
            case Skin::Concrete: faceNamed("concrete", f); break;
            case Skin::Metal: faceNamed("metal", f); break;
            case Skin::Wood: faceNamed("wood", f); break;
            default: break;
        }
        tint(f, c);
        return f;
    };
    k.walls = {skin(b.groundSkin, b.ground), skin(b.skin, b.skin == Skin::Bands ? b.accent : b.wall)};
    if (b.skin == b.groundSkin) k.walls[0] = k.walls[1];
    if (b.skin == Skin::Panels) k.panels = true, k.panel = {M_GTILE, b.accent, 7, 4.2f};
    if (b.skin == Skin::Bands) k.course = true, k.stone = {M_CONCRETE, {204, 200, 190}, 1, 1};
    if (k.old) k.trim = r.range(.18f, .25f), k.quoins = k.course = true;
    else if (b.flags & BF_QUOINS) k.trim = .13f, k.quoins = r.chance(.5f);
    else if (!modern && !flat && r.chance(.3f))
        k.trim = .1f, k.stone = {M_PLASTER, mix(b.wall, Color(250, 250, 248), .6f), 1, 1};
    k.baseH = k.old ? .65f : modern ? .1f : r.range(.3f, .6f);
    if (!k.old && !(b.flags & BF_QUOINS)) k.base = {M_PLASTER, b.wall.scale(.74f), 1, 1};
    k.frame = modern           ? 4
              : k.old          ? (r.chance(.55f)  ? 0
                                  : r.chance(.5f) ? 1
                                                  : 2)
              : r.chance(.72f) ? 0
              : r.chance(.5f)  ? 1
                               : 3;
    k.pane = modern ? 3 : k.old ? (r.chance(.6f) ? 2 : 1) : 0;
    k.blind = b.shutter;
    const int l = b.shutter.r + b.shutter.g + b.shutter.b;
    k.down = modern ? .15f : k.old ? 0.f : r.range(.25f, .6f);
    if (k.old && l < 420 && r.chance(.45f)) k.leaves = true, k.leaf = b.shutter, k.down = .4f;
    k.door = b.door;
    k.railC = r.chance(.6f) ? Color(48, 52, 54) : r.chance(.5f) ? Color(208, 210, 210) : Color(70, 94, 84);
    k.slab = mix(b.accent, Color(240, 239, 235), .5f);
    k.para = {M_PLASTER, b.accent, 1, 1};
    k.depth = k.old ? .55f : r.range(1.05f, 1.35f);
    k.rail = k.old ? (r.chance(.5f) ? R_LATTICE : R_SCROLLS) : R_BARS;
    if (b.balcony == Balcony::Box) k.paraH = .95f;
    if (b.balcony == Balcony::Round) k.paraH = .95f, k.para = {M_CONCRETE, b.accent, 1, 1};
    if (b.balcony == Balcony::Glass) k.rail = R_GLASS;
    k.eave = b.roof == RK::Flat                              ? E_PARAPET
             : k.old || (b.kind == BK::Row && r.chance(.6f)) ? E_TILES
             : r.chance(.72f)                                ? E_SLAB
                                                             : E_TILES;
    k.over = flat ? .55f : modern ? .3f : k.eave == E_TILES ? .32f : r.range(.4f, .65f);
    if (b.kind == BK::Row) k.over = std::min(k.over, .4f);
    k.wear = modern ? .1f : k.old ? r.range(.45f, 1.f) : flat ? r.range(.2f, .75f) : r.range(.15f, .55f);
    k.pipe = r.chance(.6f) ? Color(172, 176, 176) : b.wall.scale(.9f);
    k.sign = shops;
    static const std::vector<Color> SIGN = {Color::hex(0x7C3A34), Color::hex(0x2F4C78), Color::hex(0x3F5546),
                                            Color::hex(0x2B2C2E), Color::hex(0xD9D5CA), Color::hex(0x474543)};
    k.signC = r.pick(SIGN);
    k.awn = shops ? .35f : 0;
    k.awnC = Color::hex(r.chance(.6f) ? 0xE9E3D2 : r.chance(.5f) ? 0x3F6B55 : 0x5E6266);
    return k;
}
Look lookOf(const Building& b) { return b.notes.empty() ? usual(b) : noted(b); }

// ---------------------------------------------------------------- patterns
static bool atStreet(const World& w, const Wall& wl) {
    const vec2 p = wl.at(wl.L / 2);
    for (float o = 2; o < 11; o += 1.5f)
        if (w.occ.get(p + wl.n * o) & (OC_ROAD | OC_WALK)) return true;
    return false;
}
static std::string mirrored(const std::string& s) {  // read from right to left
    std::vector<std::string> cells;
    for (size_t i = 0; i < s.size();) {
        size_t j = i + 1;
        if (s[i] != '.' && s[i] != ',' && s[i] != '(' && s[i] != ')') {
            if (j < s.size() && s[j] == '<') j = s.find('>', j) + 1;
            else
                while (j < s.size() && (std::isdigit(uint8_t(s[j])) ||
                                        (s[j] == '.' && j + 1 < s.size() && std::isdigit(uint8_t(s[j + 1])))))
                    j++;
            while (j < s.size() && (s[j] == '\'' || s[j] == '^' || s[j] == '~')) j++;
        }
        cells.push_back(s[i] == '(' ? ")" : s[i] == ')' ? "(" : s.substr(i, j - i));
        i = j;
    }
    std::string o;
    for (size_t i = cells.size(); i--;) o += cells[i];
    return o;
}
static std::string plainSide(const Building& b, int side, float L) {  // walls towards the neighbours and the yard
    const bool flat = b.kind == BK::Apartment;
    const int n = clampv(int(L / (flat ? 3.7f : 4.1f)), 1, 12);
    std::string up, low;
    for (int k = 0; k < n; k++) {
        const float r = h01(b.seed, side + 20, k), q = h01(b.seed, side + 30, k);
        const char* c = flat       ? (r < .5f    ? "w"
                                      : r < .68f ? "B2.8"
                                      : r < .84f ? "n"
                                                 : "s")
                        : r < .5f  ? "w"
                        : r < .66f ? "s"
                        : r < .76f ? "n"
                                   : ".";
        up += std::string(k ? "." : "") + c;
        low += std::string(k ? "." : "") + (q < .16f && !flat ? "D0.9" : *c == 'B' ? "w" : c);
    }
    return low + "|" + up;
}
static std::string frontSide(const Building& b, const Look& k, int side, float L, bool front) {
    const uint64_t s = b.seed ^ uint64_t(front ? 0 : side + 1) * 7919;
    auto pick = [&](int key, std::initializer_list<const char*> l) {
        return std::string(*(l.begin() + int(h01(s, key) * (float(l.size()) - .001f))));
    };
    const bool flip = h01(s, 71) < .5f, shops = b.flags & BF_SHOPS, modern = b.flags & BF_MODERN,
               bal = b.balcony != Balcony::None;
    std::string g, u;
    if (b.kind == BK::Apartment) {  // the same flat on both sides of a staircase, once or several times
        const int n = std::max(1, int(L / 13.5f + .45f));
        const bool narrow = L < 8;
        const std::string one = b.skin == Skin::Bands ? (narrow ? "P3P3" : "P3P3P3P3")
                                : narrow              ? pick(1, {"w.B3", "w.w", "B3.w", "L3.w"})
                                : !bal                ? pick(2, {"w.W.W.w", "w.w.w.w", "W.n.n.W"})
                                : b.balcony == Balcony::Round
                                    ? pick(3, {"R3.8.W.W.R3.8", "w.V2R1.7.R1.7V2.w", "R3.6.w.w.R3.6"})
                                    : pick(4, {"B3.w.w.B3", "w.B3B3.w", "B3.W.W.B3", "w.L3L3.w", "L3.w.w.L3", "f.w.w.f",
                                               "B3.w.n.n.w.B3", "w.B3.M3.w"});
        const std::string low = shops    ? (narrow ? "S3.E" : pick(5, {"S3.S3.E.S3", "S3.E.S3", "S4.E.S4"}))
                                : narrow ? "w.E"
                                         : pick(6, {"w.w.E.w.w", "W.E.W", "w.E.G2.6"});
        for (int i = 0; i < n; i++) {
            g += (i ? "." : "") + (i & 1 ? mirrored(low) : low);
            u += (i ? "." : "") + one;
        }
        return g + "|" + u;
    }
    if (k.old || (b.kind == BK::Row && h01(s, 9) < .4f)) {
        const char* o[][2] = {{"D.w", "F.w"},
                              {"D.H", "w.w"},
                              {"D", "F"},
                              {"D.w.H", "w.F.w"},
                              {"D.w.w", "t.F.t"},
                              {"H.D.H", "(F.F.F)"},
                              {"w.D.w", "w.w.w"},
                              {"D.w.w.H", "w.F.F.w"},
                              {"w.D.w.w", "t.(F.F).t"},
                              {"H.w.D.w.H", "w.w.F.w.w"},
                              {"D.w.w.w.G2.4", "t.t.F.t.t"}};
        const int a = L < 3.6f   ? 2
                      : L < 6.2f ? int(h01(s, 10) * 1.99f)
                      : L < 10   ? 3 + int(h01(s, 10) * 3.99f)
                      : L < 13   ? 7 + int(h01(s, 10) * 1.99f)
                                 : 9 + int(h01(s, 10) * 1.99f);
        g = shops ? (L < 6 ? "S2.D" : L < 10 ? "S2.4.D.S2.4" : "S2.6.D.S2.6.S2.6") : o[a][0];
        u = o[a][1];
        if (!bal) std::replace(u.begin(), u.end(), 'F', 'f');
    } else if (modern) {
        g = L < 7 ? "D1.2.P2.4" : L < 11 ? "P3.D1.2.G3" : "P3.6.D1.2.w.G4.8";
        u = L < 7 ? "P2.8" : L < 11 ? pick(11, {"P3.L3.4", "L4.w"}) : pick(12, {"P3.4.L4.P2.6", "L4.P3.w"});
    } else {
        const bool garage = b.flags & BF_GARAGE;
        if (shops) g = L < 6 ? "S2.4.D" : L < 10 ? "S3.D.S3" : "S3.S3.D.S3";
        else if (L < 6) g = garage ? "G2.4.D0.9" : "D.w";
        else if (L < 10)
            g = garage ? pick(13, {"G2.5.D.w", "D.w.G2.5", "G2.5.w"}) : pick(14, {"w.D.w", "D.W", "W.D", "w.D.w1.6"});
        else if (L < 15)
            g = garage ? pick(15, {"G2.5.D.w.w", "W.D.G2.6", "G2.5.G2.5.D.w"})
                       : pick(16, {"w.w.D.w", "W.D.w.w", "w.D.w.W"});
        else g = garage ? "G2.6.G2.6.D.w.W" : "w.w.D.w.w";
        if (L < 6) u = bal ? pick(17, {"f.w", "B3.6"}) : "w.w";
        else if (L < 10)
            u = bal ? pick(18, {"w.F.w", "B3.4.w", "(F.F).w", "B4.w", "w.B3.4"}) : pick(19, {"w.w.w", "W.w", "w.W"});
        else if (L < 15)
            u = bal ? pick(20, {"w.B4.w", "B4.w.w", "(F.F.F).w", "w.w.F.w", "W.B3.4.w"})
                    : pick(21, {"w.w.w.w", "W.w.w", "w.W.w"});
        else u = bal ? pick(22, {"w.B4.w.w.w", "w.w.(F.F).w.w", "B4.w.w.B4"}) : "w.w.w.w.w";
    }
    if (flip) g = mirrored(g), u = mirrored(u);
    return g + "|" + u;
}
std::string sideOf(const World& w, const Building& b, const Look& k, int side) {
    if (!b.notes.empty()) {
        auto i = b.notes.find("side" + std::to_string(side));
        if (i != b.notes.end()) return i->second;
    }
    const Wall wl(b.fp[size_t(side)], b.fp[size_t(side + 1) % b.fp.size()]);
    if (wl.L < 1.7f || (b.flags & BF_NOWINDOWS) || partyWall(w, b, wl)) return ".";
    const bool front = side == b.front;
    if (front) return frontSide(b, k, side, wl.L, true);
    if ((b.kind == BK::Apartment || (b.flags & BF_SHOPS)) && atStreet(w, wl) && b.notes.empty())
        return frontSide(b, k, side, wl.L, false);
    return plainSide(b, side, wl.L);
}

static void measure(Cell& c, const Look& k, float H) {
    const bool o = k.old;
    struct D {
        float w, h, z;
    } d{1, 1, 1};
    switch (c.k) {
        case 'w': d = o ? D{1.05f, 1.55f, .85f} : D{1.2f, 1.25f, .95f}; break;
        case 'W': d = {2, 1.3f, .95f}; break;
        case 'P': d = {2.8f, 1.75f, .7f}; break;
        case 't': d = H < 2.9f ? D{1, 1.5f, .75f} : D{1.05f, 2, .55f}; break;
        case 'n': d = {.55f, 1.25f, .95f}; break;
        case 's': d = {.6f, .5f, 1.7f}; break;
        case 'f': d = {1.35f, 2.15f, .06f}; break;
        case 'F': d = o ? D{1.12f, 2.5f, .05f} : D{1.25f, 2.15f, .05f}; break;
        case 'H': d = {1.15f, 2.7f, .04f}; break;
        case 'D': d = o ? D{1.15f, 2.7f, .04f} : D{1.05f, 2.15f, .04f}; break;
        case 'E': d = {1.6f, 2.5f, .04f}; break;
        case 'G': d = {2.6f, 2.3f, .02f}; break;
        case 'S': d = {2.6f, 2.65f, .06f}; break;
        case 'Z': d = {2.2f, 1.85f, .85f}; break;
        case 'X': d = {2.4f, 2.7f, .04f}; break;
        case 'L': d = {3, H - .42f, .04f}; break;
        case 'M': d = {3, H - .2f, 0}; break;
        case 'V': d = {2, 1.45f, .9f}; break;
        case 'J': d = {2.4f, H - .1f, .05f}; break;
        case 'K': d = {3, H, 0}; break;
        case 'R': d = {3.4f, H, 0}; break;
        case 'O': d = {5, H, 0}; break;
        case 'B': d = {3, H, 0}; break;
        case 'C': d = {5, H, 0}; break;
        case 'I': d = {9, H, 0}; break;
        case 'A': d = {4, 2.6f, H - 2.6f}; break;
        case 'o': d = {1.2f, 0, 0}; break;
        case ',': d = {k.old ? .4f : .3f, H, 0}; break;
        default: break;
    }
    if (c.w <= 0) c.w = d.w;
    if (c.k == 'o' && c.h <= 0) c.h = c.w, c.z = std::max(.3f, std::min(1.95f - c.w / 2, H - c.w - .4f));
    if (c.h <= 0) c.h = d.h, c.z = d.z;
    if (std::strchr("wWPtnsfFHDEGSZX", c.k)) {
        c.h = std::min(c.h, H - .28f - c.z);
        if (c.h < .4f) c.h = .4f, c.z = std::max(.1f, H - .8f);
    }
}
Row layOut(const std::string& s, const Look& k, float H, float L) {
    Row row;
    std::vector<float> gap;  // how much bare wall comes before each cell, in shares
    float fixed = 0, loose = 0, share = 0;
    int open = -1;
    auto num = [&](size_t& i, float& v) {
        const size_t j = i;
        while (i < s.size() &&
               (std::isdigit(uint8_t(s[i])) ||
                (s[i] == '.' && i + 1 < s.size() && std::isdigit(uint8_t(s[i + 1])) && s.find('.', j) >= i)))
            i++;
        if (i > j) v = std::strtof(s.substr(j, i - j).c_str(), nullptr);
    };
    for (size_t i = 0; i < s.size();) {
        const char ch = s[i++];
        if (ch == '.') {
            share += 1;
            continue;
        }
        if (ch == '_') {
            float v = 1;
            num(i, v);
            share += v;
            continue;
        }
        if (ch == '(') {
            open = int(row.c.size());
            continue;
        }
        if (ch == ')') {
            if (open >= 0) row.together.push_back({open, int(row.c.size()) - 1});
            open = -1;
            continue;
        }
        Cell c;
        c.k = ch;
        if (i < s.size() && s[i] == '<') {
            const size_t e = s.find('>', i);
            std::sscanf(s.c_str() + i, "<%f,%f,%f>", &c.w, &c.h, &c.z);
            i = e == std::string::npos ? s.size() : e + 1;
        } else num(i, c.w);
        for (; i < s.size() && std::strchr("'^~!", s[i]); i++)
            (s[i] == '\'' ? c.arch : s[i] == '^' ? c.crown : s[i] == '!' ? c.hood : c.apron) = true;
        measure(c, k, H);
        const bool edge = ch == ',';
        gap.push_back(share + (row.c.empty() ? (edge ? 0.f : .5f) : 1.f));
        loose += gap.back();
        fixed += c.w;
        share = 0;
        row.c.push_back(c);
    }
    if (row.c.empty()) return row;
    share += row.c.back().k == ',' ? 0.f : .5f;
    loose += share;
    const float squeeze = fixed > L * .97f ? L * .97f / fixed : 1.f,
                one = (L - fixed * squeeze) / std::max(loose, .01f);
    float u = 0;
    for (size_t i = 0; i < row.c.size(); i++) {
        Cell& c = row.c[i];
        u += gap[i] * one;
        c.w *= squeeze;
        c.u0 = u;
        c.u1 = u += c.w;
    }
    return row;
}
static std::vector<std::string> rowsOf(const std::string& s) { return words(s, '|'); }
static const std::string& rowAt(const std::vector<std::string>& r, int lv) {
    return r[size_t(std::min(lv, int(r.size()) - 1))];
}

// ---------------------------------------------------------------- building
// The alpha of a wall tells the shader how worn it is: 255 is new.
static int worn(float x) { return 255 - int(clampv(x, 0.f, 1.f) * 205); }
static void piece(Mesh& m, const Wall& w, float u0, float u1, float z0, float z1, float out, const Face& f, float below,
                  float above) {
    if (u1 - u0 < .004f || z1 - z0 < .004f) return;
    const Color a = f.c.withA(worn(below)), b = f.c.withA(worn(above));
    const uint32_t k = m.vert(w.P(u0, z0, out), w.N(), f.mat, u0 * f.su, z0 * f.sv, a);
    m.vert(w.P(u1, z0, out), w.N(), f.mat, u1 * f.su, z0 * f.sv, a);
    m.vert(w.P(u1, z1, out), w.N(), f.mat, u1 * f.su, z1 * f.sv, b);
    m.vert(w.P(u0, z1, out), w.N(), f.mat, u0 * f.su, z1 * f.sv, b);
    m.tri(k, k + 1, k + 2);
    m.tri(k, k + 2, k + 3);
}
struct Scaled {  // whatever is added to the mesh while this lives gets the pattern and the wear of a face
    Mesh& m;
    size_t from;
    const Face& f;
    int a;
    Scaled(Mesh& M, const Face& F, float wear) : m(M), from(M.v.size()), f(F), a(worn(wear)) {}
    ~Scaled() {
        for (size_t i = from; i < m.v.size(); i++)
            if (m.v[i].mat == f.mat) m.v[i].u *= f.su, m.v[i].v *= f.sv, m.v[i].c.a = uint8_t(a);
    }
};
struct Hole {
    float u0, u1, z0, z1;
    char k;
    bool arch = false, crown = false, apron = false;
    float shut = 0;
    uint32_t h = 0;
    bool bare = false;   // inside a balcony: no stone round it
    bool round = false;  // a full circle
};
// The wall of one storey round its openings. Under every sill the rain has left its mark.
static void around(Mesh& m, const Wall& w, float z0, float z1, const std::vector<Hole>& o, const Face& f, float wear,
                   float top) {
    std::vector<float> us = {0, w.L};
    for (auto& q : o) us.push_back(clampv(q.u0, 0.f, w.L)), us.push_back(clampv(q.u1, 0.f, w.L));
    std::sort(us.begin(), us.end());
    for (size_t k = 0; k + 1 < us.size(); k++) {
        const float a = us[k], b = us[k + 1], mid = (a + b) / 2;
        if (b - a < .004f) continue;
        std::vector<const Hole*> in;
        for (auto& q : o)
            if (q.u0 < mid && q.u1 > mid) in.push_back(&q);
        std::sort(in.begin(), in.end(), [](const Hole* p, const Hole* q) { return p->z0 < q->z0; });
        float z = z0;
        for (auto* q : in) {
            piece(m, w, a, b, z, std::min(z1, q->z0), 0, f, wear * .8f, std::min(1.f, wear * 1.7f + .08f));
            z = std::max(z, q->z1);
        }
        piece(m, w, a, b, z, z1, 0, f, wear, std::min(1.f, wear * top));
    }
    for (auto& q : o)
        if ((q.arch || q.round) && q.z1 > z0 && q.z1 <= z1 + .01f) {
            const float r = (q.u1 - q.u0) / 2, uc = (q.u0 + q.u1) / 2, zs = q.z1 - r;
            const int N = 10;
            for (int k = 0; k < N && q.round; k++) {  // below the middle of a round window
                const float a0 = PI * float(k) / N, a1 = PI * float(k + 1) / N, x0 = uc - r * std::cos(a0),
                            x1 = uc - r * std::cos(a1), y0 = zs - r * std::sin(a0), y1 = zs - r * std::sin(a1);
                const Color c = f.c.withA(worn(wear));
                const uint32_t v = m.vert(w.P(x0, q.z0), w.N(), f.mat, x0 * f.su, q.z0 * f.sv, c);
                m.vert(w.P(x1, q.z0), w.N(), f.mat, x1 * f.su, q.z0 * f.sv, c);
                m.vert(w.P(x1, y1), w.N(), f.mat, x1 * f.su, y1 * f.sv, c);
                m.vert(w.P(x0, y0), w.N(), f.mat, x0 * f.su, y0 * f.sv, c);
                m.tri(v, v + 1, v + 2);
                m.tri(v, v + 2, v + 3);
            }
            const Color c = f.c.withA(worn(wear));
            for (int k = 0; k < N; k++) {
                const float a0 = PI * float(k) / N, a1 = PI * float(k + 1) / N, x0 = uc - r * std::cos(a0),
                            x1 = uc - r * std::cos(a1), y0 = zs + r * std::sin(a0), y1 = zs + r * std::sin(a1);
                const uint32_t v = m.vert(w.P(x0, y0), w.N(), f.mat, x0 * f.su, y0 * f.sv, c);
                m.vert(w.P(x1, y1), w.N(), f.mat, x1 * f.su, y1 * f.sv, c);
                m.vert(w.P(x1, q.z1), w.N(), f.mat, x1 * f.su, q.z1 * f.sv, c);
                m.vert(w.P(x0, q.z1), w.N(), f.mat, x0 * f.su, q.z1 * f.sv, c);
                m.tri(v, v + 1, v + 2);
                m.tri(v, v + 2, v + 3);
            }
        }
}
static Color paneCode(const Look& k, float W, float H, float shut, uint32_t rnd, int pane) {
    const bool dark = k.blind.r + k.blind.g + k.blind.b < 420;
    return Color(int(W / 4 * 255), int(H / 4 * 255), k.frame << 5 | pane << 3 | int(rnd & 7),
                 int(clampv(shut, 0.f, 1.f) * 127) | (dark ? 128 : 0));
}
static Color shopCode(float W, float H, uint32_t rnd) {
    return Color(int(W / 4 * 255), int(H / 4 * 255), int(rnd & 255), 255);
}
// what stands in an opening: panes, a door, a shutter
static void leafOf(Mesh& m, const Wall& w, const Hole& o, const Look& k, float out) {
    const float W = o.u1 - o.u0, H = o.z1 - o.z0;
    auto put = [&](Mat mt, Color c) {
        m.quad(w.P(o.u0, o.z0, out), w.P(o.u1, o.z0, out), w.P(o.u1, o.z1, out), w.P(o.u0, o.z1, out), w.N(), mt, c,
               {0, 0}, {W, H});
    };
    switch (o.k) {
        case 'D': put(M_DOOR, k.door.withA(k.old ? 255 : (o.h & 1 ? 200 : 150))); break;
        case 'G': put(M_SLATS, (k.old ? k.door : Color(214, 214, 210)).withA(k.old ? 40 : 112)); break;
        case 'X': put(M_SLATS, Color(176, 178, 178).withA(27)); break;
        case 'S':
        case 'Z': put(M_SHOP, shopCode(W, H, o.h)); break;
        case 'E': put(M_GLASS, paneCode(k, W, H, 0, o.h, 1)); break;
        case 'H': put(M_GLASS, paneCode(k, W, H, 0, o.h, k.old ? 2 : 1)); break;
        default: put(M_GLASS, paneCode(k, W, H, o.shut, o.h, H > 1.9f && k.pane == 0 ? 0 : k.pane)); break;
    }
}
static void slats(Mesh& m, const Wall& w, float u0, float u1, float z0, float z1, float out, float thick, Color c) {
    w.slab(m, u0, u1, z0, z1, out, out + thick, M_PLAIN, c);
    m.quad(w.P(u0 + .04f, z0 + .05f, out + thick + .004f), w.P(u1 - .04f, z0 + .05f, out + thick + .004f),
           w.P(u1 - .04f, z1 - .05f, out + thick + .004f), w.P(u0 + .04f, z1 - .05f, out + thick + .004f), w.N(),
           M_SLATS, c.withA(12), {0, 0}, {u1 - u0 - .08f, z1 - z0 - .1f});
}
static void open(Mesh& m, const Wall& w, const Hole& o, const Look& k, const Face& wall, bool framed) {
    const float W = o.u1 - o.u0, d = -(o.k == 'S' || o.k == 'Z' || o.k == 'E' ? .12f
                                       : wall.mat == M_RUBBLE || k.old        ? .24f
                                                                              : .15f);
    if (W < .05f || o.z1 - o.z0 < .05f) return;
    const Color in = framed ? k.stone.c : wall.mat == M_PLASTER ? wall.c.scale(.97f) : Color(222, 219, 210);
    const Mat im = framed ? k.stone.mat : M_PLASTER;
    const vec3 D = w.D();
    const float H = o.z1 - o.z0;
    m.quad(w.P(o.u0, o.z0, 0), w.P(o.u0, o.z0, d), w.P(o.u0, o.z1, d), w.P(o.u0, o.z1, 0), D, im, in, {0, 0}, {-d, H});
    m.quad(w.P(o.u1, o.z0, d), w.P(o.u1, o.z0, 0), w.P(o.u1, o.z1, 0), w.P(o.u1, o.z1, d), -D, im, in, {0, 0}, {-d, H});
    m.quad(w.P(o.u0, o.z1, d), w.P(o.u1, o.z1, d), w.P(o.u1, o.z1, 0), w.P(o.u0, o.z1, 0), {0, -1, 0}, im,
           in.scale(.85f), {0, 0}, {W, -d});
    m.quad(w.P(o.u0, o.z0, 0), w.P(o.u1, o.z0, 0), w.P(o.u1, o.z0, d), w.P(o.u0, o.z0, d), {0, 1, 0}, k.stone.mat,
           k.stone.c, {0, 0}, {W, -d});
    leafOf(m, w, o, k, d);
    if (o.round) {  // a ring of stone and a grille
        const float r = W / 2, uc = (o.u0 + o.u1) / 2, zc = (o.z0 + o.z1) / 2, q = std::max(k.trim * .45f, .14f),
                    e = .05f;
        const int K = 24;
        auto P = [&](float an, float rr, float out) {
            return w.P(uc - rr * std::cos(an), zc + rr * std::sin(an), out);
        };
        for (int i = 0; i < K; i++) {
            const float a0 = 2 * PI * float(i) / K, a1 = 2 * PI * float(i + 1) / K;
            m.quad(P(a0, r, e), P(a1, r, e), P(a1, r + q, e), P(a0, r + q, e), w.N(), k.stone.mat, k.stone.c, {0, 0},
                   {r * .26f, q});
            m.quad(P(a0, r + q, e), P(a1, r + q, e), P(a1, r + q, 0), P(a0, r + q, 0), k.stone.mat, k.stone.c);
            m.quad(P(a0, r, d), P(a1, r, d), P(a1, r, e), P(a0, r, e), k.stone.mat, k.stone.c.scale(.9f));
        }
        for (int i = 1; i < 5; i++) {
            const float x = r * (float(i) / 2.5f - 1), h = std::sqrt(std::max(0.f, r * r - x * x));
            m.tube(w.P(uc + x, zc - h, -.03f), w.P(uc + x, zc + h, -.03f), .012f, .012f, 4, M_STEEL, k.railC);
            m.tube(w.P(uc - h, zc + x, -.03f), w.P(uc + h, zc + x, -.03f), .012f, .012f, 4, M_STEEL, k.railC);
        }
        return;
    }
    const bool window = std::strchr("wWPtns", o.k);
    if (framed) {
        const float q = k.trim, e = .035f;
        const Mat t = k.stone.mat;
        const Color c = k.stone.c;
        const float foot = window ? o.z0 : o.z0 - .04f;
        w.slab(m, o.u0 - q, o.u0, foot, o.z1 + (o.arch ? 0 : q), 0, e, t, c);
        w.slab(m, o.u1, o.u1 + q, foot, o.z1 + (o.arch ? 0 : q), 0, e, t, c);
        if (!o.arch) w.slab(m, o.u0, o.u1, o.z1, o.z1 + q, 0, e, t, c);
        else {
            const float r = W / 2, uc = (o.u0 + o.u1) / 2, zs = o.z1 - r;
            const int K = 10;
            for (int i = 0; i < K; i++) {
                const float a0 = PI * float(i) / K, a1 = PI * float(i + 1) / K;
                auto P = [&](float an, float rr, float out) {
                    return w.P(uc - rr * std::cos(an), zs + rr * std::sin(an), out);
                };
                m.quad(P(a0, r, e), P(a1, r, e), P(a1, r + q, e), P(a0, r + q, e), w.N(), t, c, {0, 0}, {r * .4f, q});
                m.quad(P(a0, r + q, e), P(a1, r + q, e), P(a1, r + q, 0), P(a0, r + q, 0), t, c);
            }
            w.slab(m, uc - .11f, uc + .11f, o.z1 - .02f, o.z1 + q + .05f, 0, e + .03f, t, c);
        }
        if (window) w.slab(m, o.u0 - q - .05f, o.u1 + q + .05f, o.z0 - .13f, o.z0, 0, e + .06f, t, c);
        const float zt = o.z1 + q;
        if (o.crown) {
            w.slab(m, o.u0 - q, o.u1 + q, zt, zt + .14f, 0, e, t, c);
            w.slab(m, o.u0 - q - .06f, o.u1 + q + .06f, zt + .14f, zt + .2f, 0, .1f, t, c);
            w.slab(m, o.u0 - q - .12f, o.u1 + q + .12f, zt + .2f, zt + .27f, 0, .17f, t, c);
        }
        if (o.apron && window) {
            w.slab(m, o.u0 - q, o.u1 + q, o.z0 - .46f, o.z0 - .13f, 0, .025f, t, c);
            w.slab(m, o.u0 + .08f, o.u1 - .08f, o.z0 - .39f, o.z0 - .2f, .025f, .045f, t, c);
        }
    } else if (window)
        w.slab(m, o.u0 - .06f, o.u1 + .06f, o.z0 - .05f, o.z0, 0, .05f, M_CONCRETE, Color(206, 202, 194));
    if (k.leaves && window && o.k != 's' && o.k != 'P') {  // outer shutters, open against the wall or closed
        const float q = framed ? k.trim * .3f : 0, h = W / 2;
        if (o.shut > .35f) {
            slats(m, w, o.u0, (o.u0 + o.u1) / 2 - .005f, o.z0, o.z1, -.02f, .035f, k.leaf);
            slats(m, w, (o.u0 + o.u1) / 2 + .005f, o.u1, o.z0, o.z1, -.02f, .035f, k.leaf);
        } else {
            slats(m, w, o.u0 - q - h, o.u0 - q, o.z0, o.z1, .04f, .035f, k.leaf);
            slats(m, w, o.u1 + q, o.u1 + q + h, o.z0, o.z1, .04f, .035f, k.leaf);
        }
    }
}

// ---- balconies
static void rail(Mesh& m, vec3 a, vec3 b, float h, const Look& k, bool detail) {
    const vec3 d = b - a, up(0, h, 0);
    const float L = length(d);
    if (L < .05f) return;
    const vec3 n = normalize(cross(d, {0, 1, 0}));
    m.quad(a, b, b + up, a + up, n, M_RAIL, (k.rail == R_GLASS ? Color(156, 184, 190) : k.railC).withA(k.rail), {0, 0},
           {L, h});
    if (detail) m.tube(a + up, b + up, .022f, .022f, 4, M_STEEL, k.railC);
}
static void fence(Mesh& m, const Wall& q, float u0, float u1, float z, float d, const Look& k, int lv, bool detail,
                  bool ends = true) {
    float at = z;
    if (k.paraH > 0) {
        Face f = k.para;
        if (!k.tints.empty()) f.c = k.tints[size_t(clampv(lv - 1, 0, int(k.tints.size()) - 1))];
        Scaled s(m, f, k.wear * 1.15f);
        const float t = .1f, z0 = z - .18f, z1 = z + k.paraH;
        if (detail) q.slab(m, u0, u1, z0, z1, d - t, d + .012f, f.mat, f.c);
        else q.rect(m, u0, u1, z0, z1, d + .012f, f.mat, f.c);
        if (ends) {
            const Wall l(q.at(u0), q.at(u0, d)), r(q.at(u1, d), q.at(u1));
            if (detail) l.slab(m, 0, d, z0, z1, -t, 0, f.mat, f.c), r.slab(m, 0, d, z0, z1, -t, 0, f.mat, f.c);
            else l.rect(m, 0, d, z0, z1, 0, f.mat, f.c), r.rect(m, 0, d, z0, z1, 0, f.mat, f.c);
        }
        at = z1;
        if (k.rail == 0) return;
        if (detail) {
            const float y = at + (k.paraH < .8f ? .42f : .13f);
            const vec3 A = q.P(u0 + .05f, y, d - .05f), B = q.P(u1 - .05f, y, d - .05f);
            m.tube(A, B, .02f, .02f, 5, M_STEEL, k.railC);
            if (k.paraH < .8f) m.tube(A - vec3(0, .2f, 0), B - vec3(0, .2f, 0), .02f, .02f, 5, M_STEEL, k.railC);
            const int n = std::max(1, int((u1 - u0) / 1.4f));
            for (int i = 0; i <= n; i++) {
                const float u = lerp(u0 + .05f, u1 - .05f, float(i) / float(n));
                m.tube(q.P(u, at, d - .05f), q.P(u, y, d - .05f), .014f, .014f, 4, M_STEEL, k.railC);
            }
        }
        return;
    }
    const float e = .04f, h = 1.f;
    if (ends) {
        rail(m, q.P(u0 + e, z, 0), q.P(u0 + e, z, d - e), h, k, detail);
        rail(m, q.P(u1 - e, z, d - e), q.P(u1 - e, z, 0), h, k, detail);
    }
    rail(m, q.P(u0 + e, z, d - e), q.P(u1 - e, z, d - e), h, k, detail);
}
static void veranda(Mesh& m, const Wall& q, float u0, float u1, float z, const Look& k, int lv, bool detail) {
    u0 = std::max(u0, .02f), u1 = std::min(u1, q.L - .02f);
    const float d = k.depth;
    if (k.hung) {
        fence(m, q, u0, u1, z + .04f, d, k, lv, detail);
        if (detail)
            for (float u : {u0 + .04f, u1 - .04f})
                m.tube(q.P(u, z + .1f, 0), q.P(u, z + .1f, d - .04f), .016f, .016f, 4, M_STEEL, k.railC);
        if (detail)
            m.tube(q.P(u0 + .04f, z + .1f, d - .04f), q.P(u1 - .04f, z + .1f, d - .04f), .018f, .018f, 4, M_STEEL,
                   k.railC);
        return;
    }
    if (k.old && k.paraH <= 0) {  // a stone plate on brackets
        const Mat t = k.trim > 0 ? k.stone.mat : M_CONCRETE;
        const Color c = k.trim > 0 ? k.stone.c : k.slab;
        q.slab(m, u0, u1, z - .12f, z, 0, d, t, c);
        if (detail) {
            q.slab(m, u0 + .05f, u1 - .05f, z - .19f, z - .12f, 0, d - .07f, t, c);
            const int n = std::max(2, int((u1 - u0) / 1.15f) + 1);
            for (int i = 0; i < n; i++) {
                const float u = lerp(u0 + .22f, u1 - .22f, float(i) / float(n - 1));
                q.slab(m, u - .08f, u + .08f, z - .36f, z - .19f, 0, d * .72f, t, c);
                q.slab(m, u - .08f, u + .08f, z - .52f, z - .36f, 0, d * .4f, t, c);
            }
        }
    } else {
        Scaled s(m, k.para, k.wear);
        q.slab(m, u0, u1, z - .18f, z, 0, d, M_PLASTER, k.slab.withA(worn(k.wear)));
    }
    fence(m, q, u0, u1, z, d, k, lv, detail);
}
static void roundOne(Mesh& m, const Wall& w, float u0, float u1, float z, const Look& k, bool detail) {
    const int K = detail ? 12 : 6;
    const float h = k.paraH > 0 ? k.paraH : 0, t = .1f, dp = std::min(k.depth, (u1 - u0) * .55f);
    auto P = [&](float a, float in, float y) {
        const float r = (u1 - u0) / 2 - in;
        return w.P((u0 + u1) / 2 - r * std::cos(a), y, .02f + (dp - in) * std::pow(std::max(0.f, std::sin(a)), .55f));
    };
    const Face& f = k.para;
    float run = 0;
    for (int i = 0; i < K; i++) {
        const float a = PI * float(i) / float(K), b = PI * float(i + 1) / float(K), l = length(P(b, 0, 0) - P(a, 0, 0));
        const vec3 n = normalize(cross(P(b, 0, z) - P(a, 0, z), {0, 1, 0}));
        const float z0 = z - .2f, z1 = h > 0 ? z + h : z;
        m.quad(P(a, 0, z0), P(b, 0, z0), P(b, 0, z1), P(a, 0, z1), n, f.mat, f.c.withA(worn(k.wear)),
               {run * f.su, z0 * f.sv}, {(run + l) * f.su, z1 * f.sv});
        const vec3 c = w.P((u0 + u1) / 2, z), e = w.P((u0 + u1) / 2, z - .2f);
        for (int s = 0; s < 2; s++) {
            const vec3 p = P(a, 0, s ? z - .2f : z), q = P(b, 0, s ? z - .2f : z), nn(0, s ? -1.f : 1.f, 0);
            const uint32_t v = m.vert(s ? e : c, nn, M_CONCRETE, 0, 0, k.slab);
            m.vert(p, nn, M_CONCRETE, p.x, p.z, k.slab);
            m.vert(q, nn, M_CONCRETE, q.x, q.z, k.slab);
            m.tri(v, s ? v + 2 : v + 1, s ? v + 1 : v + 2);
        }
        if (h > 0 && detail) {
            m.quad(P(b, t, z), P(a, t, z), P(a, t, z + h), P(b, t, z + h), M_PLASTER, f.c.scale(.94f));
            m.quad(P(a, 0, z + h), P(b, 0, z + h), P(b, t, z + h), P(a, t, z + h), M_CONCRETE, f.c);
            m.tube(P(a, t / 2, z + h + .13f), P(b, t / 2, z + h + .13f), .018f, .018f, 4, M_STEEL,
                   Color(196, 198, 198));
        } else if (h <= 0) rail(m, P(a, .03f, z), P(b, .03f, z), 1, k, detail);
        run += l;
    }
}
// doors and windows at the back of a balcony of this width
static void behind(std::vector<Hole>& o, float u0, float u1, float z, float H, uint32_t rnd, float shut, bool bare) {
    const float W = u1 - u0;
    const int n = std::max(1, int(W / 4.4f + .5f));
    for (int i = 0; i < n; i++) {
        const float a = u0 + W * float(i) / float(n), b = a + W / float(n), w = b - a,
                    top = std::min(z + 2.15f, z + H - .42f);
        const uint32_t r = rnd * 31 + uint32_t(i) * 977;
        const float s = float(r % 97) / 97.f < shut ? .35f + .65f * float(r % 13) / 12.f : 0.f;
        if (w > 2.9f) {
            const bool f = (rnd >> 3) & 1;
            const float dw = std::min(1.7f, w * .46f), ww = std::min(1.2f, w * .3f), g = (w - dw - ww) / 3;
            const float d0 = f ? a + g : b - g - dw, w0 = f ? b - g - ww : a + g;
            o.push_back({d0, d0 + dw, z + .06f, top, 'f', false, false, false, s, r, bare});
            o.push_back({w0, w0 + ww, z + .95f, top, 'w', false, false, false, s * .8f, r >> 2, bare});
        } else {
            const float dw = std::min(2.f, w * .72f), d0 = (a + b - dw) / 2;
            o.push_back({d0, d0 + dw, z + .06f, top, 'f', false, false, false, s, r, bare});
        }
    }
}
static void box(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float d, const Face& f, float wear,
                bool top) {
    Scaled s(m, f, wear);
    const Wall l(q.at(u0), q.at(u0, d)), r(q.at(u1, d), q.at(u1));
    q.rect(m, u0, u1, z0, z1, d, f.mat, f.c);
    l.rect(m, 0, d, z0, z1, 0, f.mat, f.c);
    r.rect(m, 0, d, z0, z1, 0, f.mat, f.c);
    m.quad(q.P(u0, z0, 0), q.P(u1, z0, 0), q.P(u1, z0, d), q.P(u0, z0, d), {0, -1, 0}, f.mat, f.c, {u0, 0}, {u1, d});
    if (top)
        m.quad(q.P(u0, z1, d), q.P(u1, z1, d), q.P(u1, z1, 0), q.P(u0, z1, 0), {0, 1, 0}, f.mat, f.c, {u0, 0}, {u1, d});
}
static void glassBox(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float d, const Look& k,
                     uint32_t rnd, float step) {
    const Wall sides[3] = {Wall(q.at(u0), q.at(u0, d)), Wall(q.at(u0, d), q.at(u1, d)), Wall(q.at(u1, d), q.at(u1))};
    for (int s = 0; s < 3; s++) {
        const int n = std::max(1, int(sides[s].L / step + .4f));
        for (int i = 0; i < n; i++) {
            const Hole o{sides[s].L * float(i) / float(n),
                         sides[s].L * float(i + 1) / float(n),
                         z0,
                         z1,
                         'w',
                         false,
                         false,
                         false,
                         ((rnd >> i) & 3) == 0 ? .5f : 0.f,
                         rnd + uint32_t(i),
                         true};
            leafOf(m, sides[s], o, k, -.02f);
        }
    }
}

// a plate of concrete before the wall, with half a circle cut out of its lower edge
static void hood(Mesh& m, const Wall& w, float u0, float u1, float z0, float z1, float out, const Face& f, float wear,
                 bool detail) {
    const float r = std::min((u1 - u0) / 2 - .22f, z1 - z0 - .3f), uc = (u0 + u1) / 2;
    const int N = detail ? 16 : 8;
    const Scaled s(m, f, wear);
    w.rect(m, u0, uc - r, z0, z1, out, f.mat, f.c);
    w.rect(m, uc + r, u1, z0, z1, out, f.mat, f.c);
    for (int k = 0; k < N; k++) {
        const float a = PI * float(k) / float(N), b = PI * float(k + 1) / float(N), x0 = uc - r * std::cos(a),
                    x1 = uc - r * std::cos(b), y0 = z0 + r * std::sin(a), y1 = z0 + r * std::sin(b);
        const uint32_t v = m.vert(w.P(x0, y0, out), w.N(), f.mat, x0, y0, f.c);
        m.vert(w.P(x1, y1, out), w.N(), f.mat, x1, y1, f.c);
        m.vert(w.P(x1, z1, out), w.N(), f.mat, x1, z1, f.c);
        m.vert(w.P(x0, z1, out), w.N(), f.mat, x0, z1, f.c);
        m.tri(v, v + 1, v + 2);
        m.tri(v, v + 2, v + 3);
        m.quad(w.P(x0, y0, 0), w.P(x1, y1, 0), w.P(x1, y1, out), w.P(x0, y0, out), f.mat, f.c.scale(.92f));
    }
    const Wall l(w.at(u0), w.at(u0, out)), e(w.at(u1, out), w.at(u1));
    l.rect(m, 0, out, z0, z1, 0, f.mat, f.c);
    e.rect(m, 0, out, z0, z1, 0, f.mat, f.c);
    m.quad(w.P(u0, z1, out), w.P(u1, z1, out), w.P(u1, z1, 0), w.P(u0, z1, 0), {0, 1, 0}, f.mat, f.c, {u0, 0},
           {u1, out});
}

// ---- one storey of one wall
struct Job {
    const World& w;
    const Building& b;
    const Look& k;
    Mesh& m;
    bool detail;
};
static void storey(const Job& j, const Wall& wl, const Row& row, int side, int lv, float z, float H, bool street,
                   float from = 0, float to = 1e9f) {
    Mesh& m = j.m;
    const Look& k = j.k;
    const Face& f = k.wall(lv);
    const bool last = lv + 1 == int(k.h.size()), framed = k.trim > 0 && lv < k.trimTo;
    std::vector<Hole> holes;
    to = std::min(to, wl.L);
    auto shutOf = [&](int i) {
        const float r = h01(j.b.seed, side + 40, lv, i);
        return r < k.down ? .3f + .7f * h01(j.b.seed, side + 41, lv, i) : 0.f;
    };
    for (size_t i = 0; i < row.c.size(); i++) {
        const Cell& c = row.c[i];
        const uint32_t h = uint32_t(mix64(j.b.seed ^ uint64_t(side * 131 + lv * 17 + int(i))) & 0xFFFFFF);
        if (std::strchr("wWPtnsfFHDEGSZX", c.k))
            holes.push_back(
                {c.u0, c.u1, z + c.z, z + c.z + c.h, c.k, c.arch, c.crown, c.apron, shutOf(int(i)), h, false});
        else if (c.k == 'B' || c.k == 'R') behind(holes, c.u0, c.u1, z, H, h, k.down, false);
        else if (c.k == 'L') holes.push_back({c.u0, c.u1, z, z + c.h, 'L', false, false, false, 0, h, false});
        else if (c.k == 'o')
            holes.push_back({c.u0, c.u1, z + c.z, z + c.z + c.h, 'o', false, false, false, 0, h, true, true});
        else if (c.k == 'C')
            holes.push_back({c.u0 + .1f, c.u1 - .1f, z + .3f, z + H - .3f, 'C', false, false, false, 0, h, true});
        else if (c.k == 'I') {
            const int n = std::max(1, int((c.u1 - c.u0) / 2.6f + .4f));
            const float one = (c.u1 - c.u0) / float(n), sill = z + c.z + (c.h > H - .1f ? .45f : .1f);
            for (int q = 0; q < n; q++)
                holes.push_back({c.u0 + one * (float(q) + .17f), c.u0 + one * (float(q) + .83f), sill,
                                 z + c.z + c.h - (c.h > H - .1f ? .6f : .1f), 'C', false, false, false, 0,
                                 h * 31 + uint32_t(q), true});
        }
    }
    // the wall itself; in some modern blocks the strips below and above the windows have another face
    auto skin = [&](auto&& wall) {
        if (!lv || k.bandLow + k.bandTop <= 0) {
            wall(z, z + H, f);
            return;
        }
        wall(z, z + k.bandLow, k.band);
        wall(z + k.bandLow, z + H - k.bandTop, f);
        wall(z + H - k.bandTop, z + H, k.band);
    };
    if (j.detail) {
        if (from > 0 || to < wl.L) {  // open at an end: an arcade runs on there
            piece(m, wl, from, to, z, z + H, 0, f, k.wear, k.wear);
            return;
        }
        skin([&](float a, float e, const Face& face) {
            around(m, wl, a, e, holes, face, k.wear, last && e > z + H - .01f ? 1.5f : 1.f);
        });
        for (auto& o : holes) {
            if (o.k != 'L') {
                open(m, wl, o, k, f, framed && !(o.k == 'S' && k.trim < .2f));
                continue;
            }
            const float d = -1.25f;  // a room without a front wall
            const Wall back = part(wl, o.u0, o.u1, d);
            const Face in = k.dim ? k.inside : Face{M_PLASTER, f.mat == M_PLASTER ? f.c : Color(232, 229, 221), 1, 1};
            const float a = o.z0, e = o.z1;
            m.quad(wl.P(o.u0, a, 0), wl.P(o.u0, a, d), wl.P(o.u0, e, d), wl.P(o.u0, e, 0), wl.D(), M_PLASTER, in.c,
                   {0, 0}, {-d, e - a});
            m.quad(wl.P(o.u1, a, d), wl.P(o.u1, a, 0), wl.P(o.u1, e, 0), wl.P(o.u1, e, d), -wl.D(), M_PLASTER, in.c,
                   {0, 0}, {-d, e - a});
            m.quad(wl.P(o.u0, e, d), wl.P(o.u1, e, d), wl.P(o.u1, e, 0), wl.P(o.u0, e, 0), {0, -1, 0}, M_PLASTER,
                   in.c.scale(.94f), {0, 0}, {o.u1 - o.u0, -d});
            m.quad(wl.P(o.u0, a, 0), wl.P(o.u1, a, 0), wl.P(o.u1, a, d), wl.P(o.u0, a, d), {0, 1, 0}, M_CONCRETE,
                   Color(186, 178, 166), {0, 0}, {o.u1 - o.u0, -d});
            std::vector<Hole> in2;
            behind(in2, 0, back.L, a, e - a + .3f, o.h, k.down, true);
            around(m, back, a, e, in2, in, k.wear * .5f, 1);
            for (auto& q : in2) open(m, back, q, k, in, false);
            if (k.hung) veranda(m, wl, o.u0 - .12f, o.u1 + .12f, a, k, lv, true);
            else fence(m, wl, o.u0, o.u1, a + .02f, 0, k, lv, true, false);
        }
    } else {
        const float a = std::max(0.f, from), e = to;
        skin([&](float low, float high, const Face& face) { piece(m, wl, a, e, low, high, 0, face, k.wear, k.wear); });
        if (from > 0 || to < wl.L) return;
        for (auto& o : holes) {
            const float W = o.u1 - o.u0, S = o.z1 - o.z0;
            auto put = [&](float g, float out, Mat mt, Color c, vec2 uv) {
                m.quad(wl.P(o.u0 - g, o.z0 - g * .6f, out), wl.P(o.u1 + g, o.z0 - g * .6f, out),
                       wl.P(o.u1 + g, o.z1 + g, out), wl.P(o.u0 - g, o.z1 + g, out), wl.N(), mt, c, {0, 0}, uv);
            };
            if (framed && o.k != 'L' && o.k != 'G' && o.k != 'X')
                put(k.trim, .012f, M_PLASTER, k.stone.c.withA(200), {W, S});
            if (o.k == 'L') put(0, .02f, M_GLASS, paneCode(k, std::min(W, 3.9f), S, .1f, o.h, 0), {W, S});
            else leafOf(m, wl, o, k, .024f);
        }
        for (auto& o : holes)
            if (o.k == 'L') fence(m, wl, o.u0, o.u1, o.z0, .05f, k, lv, false, false);
    }
    // whatever stands in front of the wall
    for (size_t i = 0; i < row.c.size(); i++) {
        const Cell& c = row.c[i];
        const uint32_t h = uint32_t(mix64(j.b.seed ^ uint64_t(side * 131 + lv * 17 + int(i))) & 0xFFFFFF);
        const bool shared = std::any_of(row.together.begin(), row.together.end(),
                                        [&](auto& g) { return int(i) >= g.first && int(i) <= g.second; });
        switch (c.k) {
            case 'B':
                veranda(m, wl, c.u0, c.u1, z, k, lv, j.detail);
                if (c.hood) {  // the shape of the balcony once more, over its door
                    const float y = z + H - .08f, d = k.depth;
                    const Face& p = k.para;
                    const Color tone = p.c.withA(worn(std::min(1.f, k.wear + .2f)));
                    wl.slab(m, c.u0, c.u1, y, y + .74f, 0, d, p.mat, tone);
                    if (j.detail)
                        wl.slab(m, c.u0 + .1f, c.u1 - .1f, y + .741f, y + .746f, .1f, d - .1f, M_CONCRETE,
                                Color(92, 94, 88));
                }
                break;
            case 'R': roundOne(m, wl, c.u0, c.u1, z, k, j.detail); break;
            case 'F':
                if (!shared)
                    veranda(m, wl,
                            c.u0 - (k.hung  ? .26f
                                    : k.old ? .38f
                                            : .55f),
                            c.u1 + (k.hung  ? .26f
                                    : k.old ? .38f
                                            : .55f),
                            z, k, lv, j.detail);
                break;
            case 'f':
                if (!shared) {
                    const vec3 a = wl.P(c.u0 - .03f, z + .06f, .07f), e = wl.P(c.u1 + .03f, z + .06f, .07f);
                    rail(m, a, e, .95f, k, j.detail);
                }
                break;
            case 'M': {
                Look g = k;
                if (g.paraH < .8f) g.paraH = .95f, g.rail = 0;
                const float d = std::min(k.depth, 1.f);
                box(m, wl, c.u0, c.u1, z - .16f, z + .92f, d, k.paraH > 0 ? k.para : Face{M_PLASTER, k.slab, 1, 1},
                    k.wear, false);
                glassBox(m, wl, c.u0, c.u1, z + .92f, z + H - .32f, d, k, h, j.detail ? .95f : 3.f);
                box(m, wl, c.u0, c.u1, z + H - .32f, z + H - .15f, d, Face{M_PLASTER, k.slab, 1, 1}, k.wear, true);
                break;
            }
            case 'O': {  // a round tower of glass, storey upon storey
                const int K = j.detail ? 8 : 5;
                const float W = c.u1 - c.u0, d = std::min(k.depth * 1.3f, W * .42f), mid = z + 1.25f;
                const Color band = Color(150, 160, 158);
                auto P = [&](int q) {
                    const float a = PI * float(q) / float(K);
                    return wl.at(c.u0 + W / 2 * (1 - std::cos(a)), .02f + d * std::sin(a));
                };
                Look g = k;
                g.frame = 3, g.pane = 3;
                for (int q = 0; q < K; q++) {
                    const Wall s(P(q), P(q + 1));
                    s.slab(m, 0, s.L, z - .16f, z + .3f, -.05f, .03f, M_STEEL, band);
                    for (float y : {z + .3f, mid}) {
                        const Hole o{0,
                                     s.L,
                                     y,
                                     y == mid ? z + H - .16f : mid,
                                     'w',
                                     false,
                                     false,
                                     false,
                                     ((h >> q) & 7) == 3 && y == mid ? .4f : 0.f,
                                     h + uint32_t(q),
                                     true};
                        leafOf(m, s, o, g, 0);
                    }
                }
                for (float y : {z - .16f, z + H - .16f}) {  // floor and lid
                    if (y > z && !last) continue;
                    const vec3 n(0, y > z ? 1.f : -1.f, 0);
                    const uint32_t f = m.vert(wl.P(c.u0, y), n, M_CONCRETE, 0, 0, Color(206, 204, 197));
                    for (int q = 1; q <= K; q++)
                        m.vert(toWorld(P(q), y), n, M_CONCRETE, float(q), 0, Color(206, 204, 197));
                    for (int q = 1; q < K; q++)
                        y > z ? m.tri(f, f + uint32_t(q), f + uint32_t(q) + 1)
                              : m.tri(f, f + uint32_t(q) + 1, f + uint32_t(q));
                }
                break;
            }
            case 'V': {
                const float d = .55f;
                box(m, wl, c.u0, c.u1, z - .02f, z + c.z, d, f, k.wear, false);
                glassBox(m, wl, c.u0, c.u1, z + c.z, z + c.z + c.h, d, k, h, j.detail ? 1.05f : 3.f);
                box(m, wl, c.u0, c.u1, z + c.z + c.h, z + H, d, f, k.wear, last);
                break;
            }
            case 'J': {
                const float a = z + .06f, e = z + H - .06f;
                if (k.patch.mat == M_WOOD) {  // boards of timber on steel posts, a little way before the glass
                    wl.rect(m, c.u0, c.u1, a, e, .012f, M_GLASS, paneCode(k, c.u1 - c.u0, e - a, 0, h, 1));
                    const float step = j.detail ? .27f : .54f;
                    for (float y = a + .1f; y < e; y += step) {
                        const Color own = k.patch.c.scale(.86f + .24f * h01(h, 71, int(y * 37)));
                        if (j.detail) wl.slab(m, c.u0, c.u1, y, y + .15f, .3f, .34f, M_WOOD, own);
                        else wl.rect(m, c.u0, c.u1, y, y + .3f, .32f, M_WOOD, own);
                    }
                    for (float u : {c.u0 + .04f, c.u1 - .04f})
                        wl.slab(m, u - .04f, u + .04f, z, z + H, .02f, .3f, M_STEEL, Color(112, 116, 118));
                    break;
                }
                m.quad(wl.P(c.u0, a, .05f), wl.P(c.u1, a, .05f), wl.P(c.u1, e, .05f), wl.P(c.u0, e, .05f), wl.N(),
                       M_SLATS, Color(138, 141, 143, 20), {0, 0}, {c.u1 - c.u0, e - a});
                if (j.detail)
                    for (float u : {c.u0, (c.u0 + c.u1) / 2 - .03f, c.u1 - .06f})
                        wl.slab(m, u, u + .06f, a, e, .02f, .09f, M_STEEL, Color(150, 153, 155));
                break;
            }
            case 'K': piece(m, wl, c.u0, c.u1, z, z + H, .014f, k.patch, k.wear, k.wear); break;
            case 'C': {  // concrete frame, glass, and dark slats standing .4 m before it
                const Color dark(58, 61, 65);
                for (float u : {c.u0, c.u1}) wl.slab(m, u - .1f, u + .1f, z, z + H, 0, .55f, f.mat, f.c);
                wl.slab(m, c.u0, c.u1, z - .16f, z + .16f, 0, .55f, f.mat, f.c);
                if (last) wl.slab(m, c.u0, c.u1, z + H - .16f, z + H + .02f, 0, .55f, f.mat, f.c);
                for (float y = z + .5f; y < z + H - .3f; y += j.detail ? .45f : .9f)
                    if (j.detail) wl.slab(m, c.u0 + .1f, c.u1 - .1f, y - .03f, y + .03f, .34f, .5f, M_METAL, dark);
                    else wl.rect(m, c.u0 + .1f, c.u1 - .1f, y - .07f, y + .07f, .42f, M_METAL, dark);
                break;
            }
            case 'I': {
                const float a = z + c.z, e = a + c.h;
                const Color white(240, 240, 236);
                const int n = std::max(2, int((c.u1 - c.u0) / (j.detail ? .55f : 1.1f)));
                for (int q = 0; q <= n; q++) {
                    const float u = lerp(c.u0 + .06f, c.u1 - .06f, float(q) / float(n));
                    if (j.detail) wl.slab(m, u - .06f, u + .06f, a, e, .03f, .38f, M_PLASTER, white);
                    else wl.rect(m, u - .11f, u + .11f, a, e, .2f, M_PLASTER, white);
                }
                break;
            }
            case 'A': hood(m, wl, c.u0, c.u1, z + c.z, z + c.z + c.h, .9f, k.stone, k.wear, j.detail); break;
            case ',': wl.slab(m, c.u0, c.u1, z, z + H, 0, .05f, k.stone.mat, k.stone.c); break;
            default: break;
        }
        if (k.panels && lv > 0 && std::strchr("wW", c.k)) {
            const Face& p = k.panel;
            piece(m, wl, c.u0, c.u1, z, z + c.z - .05f, .012f, p, k.wear, k.wear);
            piece(m, wl, c.u0, c.u1, z + c.z + c.h, z + H, .012f, p, k.wear, k.wear);
        }
        if (k.louvre > 0 && lv > 0 && std::strchr("wWP", c.k))
            wl.slab(m, c.u0 - .15f, c.u1 + .15f, z + c.z + c.h + .06f, z + c.z + c.h + .12f, 0, k.louvre, M_METAL,
                    k.louvreC);
    }
    for (auto& g : row.together) {
        const float e = k.old ? .38f : .3f;
        veranda(m, wl, row.c[size_t(g.first)].u0 - e, row.c[size_t(g.second)].u1 + e, z, k, lv, j.detail);
    }
    if (lv || !street) return;
    // names and awnings over the shops
    float s0 = 1e9f, s1 = -1;
    for (auto& c : row.c)
        if (std::strchr("SZX", c.k)) s0 = std::min(s0, c.u0), s1 = std::max(s1, c.u1);
    if (s1 > s0 && k.sign)
        wl.slab(m, std::max(0.f, s0 - .12f), std::min(wl.L, s1 + .12f), z + H - .78f, z + H - .24f, 0, .09f, M_PLAIN,
                k.signC);
    for (size_t i = 0; i < row.c.size(); i++) {
        const Cell& c = row.c[i];
        if (!std::strchr("SZ", c.k)) continue;
        if (h01(j.b.seed, side + 60, int(i)) < k.awn && (!k.awnFront || side == j.b.front)) {
            const float a = c.u0 - .14f, e = c.u1 + .14f, y = z + c.z + c.h + .1f, out = k.awnD, dy = .32f + .17f * out;
            const vec3 A = wl.P(a, y, .06f), B = wl.P(e, y, .06f), C = wl.P(e, y - dy, out), D = wl.P(a, y - dy, out),
                       v(0, .22f, 0);
            const vec3 n = normalize(vec3(0, 1, 0) + wl.N() * .45f);
            m.quad(D, C, B, A, n, M_CLOTH, k.awnC, {0, 0}, {e - a, 1.25f});
            m.quad(A - v * .1f, B - v * .1f, C - v * .1f, D - v * .1f, -n, M_CLOTH, k.awnC.scale(.8f), {0, 0},
                   {e - a, 1.25f});
            m.quad(D - v, C - v, C, D, wl.N(), M_CLOTH, k.awnC, {0, 0}, {e - a, .22f});
        } else if (j.detail && h01(j.b.seed, side + 61, int(i)) < .22f) {  // air conditioning over a shop
            const float u = (c.u0 + c.u1) / 2, y = z + H - .2f;
            wl.slab(m, u - .4f, u + .4f, y, y + .56f, .06f, .36f, M_PLAIN, Color(226, 226, 222));
            const vec3 o = wl.P(u - .1f, y + .28f, .365f);
            const uint32_t v = m.vert(o, wl.N(), M_PLAIN, 0, 0, Color(70, 72, 74));
            for (int q = 0; q <= 12; q++) {
                const float t = 2 * PI * float(q) / 12;
                m.vert(o + wl.D() * (.21f * std::cos(t)) + vec3(0, .21f * std::sin(t), 0), wl.N(), M_PLAIN, 0, 0,
                       Color(70, 72, 74));
                if (q) m.tri(v, v + uint32_t(q), v + uint32_t(q) + 1);
            }
        }
    }
}
// Where the ground falls away, the storey below shows: garages and small windows.
static void footing(const Job& j, const Wall& wl, int side, bool party, float skip0, float skip1) {
    const Building& b = j.b;
    const Look& k = j.k;
    // On a slope a house may have a storey below the one its front begins with, seen from the lower street only.
    const auto u = b.notes.find("under"), l = b.notes.find("low" + std::to_string(side));
    if (u != b.notes.end() && l != b.notes.end()) {
        const float h = std::strtof(u->second.c_str(), nullptr), z = b.base - h;
        const float low = std::min({j.w.ter.at(wl.a), j.w.ter.at(wl.at(wl.L)), z}) - .5f;
        storey(j, wl, layOut(l->second, k, h, wl.L), side, 0, z, h, true);
        piece(j.m, wl, 0, wl.L, low, z + .02f, 0, k.base, .9f, k.wear);
        return;
    }
    const float ga = j.w.ter.at(wl.a), gb = j.w.ter.at(wl.at(wl.L)), low = std::min({ga, gb, b.base}) - .5f,
                drop = b.base - std::min(ga, gb);
    Mesh& m = j.m;
    std::vector<Hole> op;
    if (drop > 1.7f && wl.L > 2.4f && !party) {
        const float h = 2.7f;
        const int below = clampv(int(std::ceil((drop - .4f) / h)), 1, 3), nb = std::max(1, int(wl.L / 3.4f));
        const float bb = wl.L / float(nb);
        for (int q = 0; q < below; q++)
            for (int i = 0; i < nb; i++) {
                const float uc = (float(i) + .5f) * bb, g0 = lerp(ga, gb, uc / wl.L), z0 = b.base - h * float(q + 1),
                            r = h01(b.seed, side + 70, q, i);
                if (g0 < z0 + .3f && g0 > z0 - .7f && bb > 2.9f && r < .6f)
                    op.push_back({uc - 1.25f, uc + 1.25f, std::max(g0, z0) + .04f, z0 + 2.3f, 'G', false, false, false,
                                  0, uint32_t(i), true});
                else if (g0 < z0 + 1.15f && r < .85f)
                    op.push_back(
                        {uc - .5f, uc + .5f, z0 + 1.2f, z0 + 2.2f, 'w', false, false, false, 0, uint32_t(i), true});
            }
    }
    Face f = drop > 1.7f ? k.wall(0) : k.base;
    if (op.empty() || !j.detail) piece(m, wl, skip0, wl.L - skip1, low, b.base + .02f, 0, f, .9f, k.wear);
    else around(m, wl, low, b.base + .02f, op, f, k.wear, 1);
    for (auto& o : op)
        if (j.detail) open(m, wl, o, k, f, false);
        else leafOf(m, wl, o, k, .02f);
    if (k.baseH > .05f && j.detail) {
        const Scaled s(m, k.base, k.wear);
        wl.slab(m, skip0, wl.L - skip1, b.base - .05f, b.base + k.baseH, 0, .025f, k.base.mat, k.base.c);
    } else if (k.baseH > .05f) piece(m, wl, skip0, wl.L - skip1, b.base, b.base + k.baseH, .008f, k.base, .7f, k.wear);
}

// The outline of a last storey that stands back, on every side or only from the street.
static Ring atticOf(const Building& b, const Look& k) {
    if (k.atticIn <= 0) return b.fp;
    Paths in = inflate({toPath(b.fp)}, k.atticFront ? -.12f : -k.atticIn, true);
    if (k.atticFront && b.front >= 0) {
        const Wall f(b.fp[size_t(b.front)], b.fp[size_t(b.front + 1) % b.fp.size()]);
        Ring strip = {f.at(-40, 5), f.at(f.L + 40, 5), f.at(f.L + 40, -k.atticIn), f.at(-40, -k.atticIn)};
        makeCCW(strip);
        in = subtract(in, {toPath(strip)});
    }
    Polys q = toPolys(in);
    if (q.empty()) return {};
    makeCCW(q[0].outer);
    return q[0].outer;
}
// Houses that share one roof, told by the same `row` in their notes: it lies on the highest of them, and the first one
// carries it.
struct Terrace {
    float top = -1e9f;
    Ring outline;  // only for the first
    bool first = false;
};
static Terrace terraceOf(const World& w, const Building& b) {
    Terrace t;
    const auto i = b.notes.find("row");
    if (i == b.notes.end()) return t;
    Paths all;
    for (const Building& o : w.buildings) {
        const auto n = o.notes.find("row");
        if (n == o.notes.end() || n->second != i->second) continue;
        if (all.empty()) t.first = &o == &b;
        const Look k = lookOf(o);
        t.top = std::max(t.top, o.base + k.top() + (k.atticIn > 0 ? k.atticH : 0));
        all.push_back(toPath(atticOf(o, k)));
    }
    const Polys q = toPolys(inflate(inflate(all, .3f, true), -.3f, true));
    if (t.first && !q.empty()) t.outline = simplify(q[0].outer, .4f);
    return t;
}
// The outline of the ground floor where the storeys above stand out over the street.
static bool jettied(const Building& b, const Look& k, int side) {
    if (k.jetty <= 0) return false;
    return k.jettied.empty() ? side == b.front : std::find(k.jettied.begin(), k.jettied.end(), side) != k.jettied.end();
}
static Ring footOf(const Building& b, const Look& k) {
    Ring r = b.fp;
    const int n = int(b.fp.size());
    for (int i = 0; i < n; i++) {
        const int before = (i + n - 1) % n;
        const vec2 p = b.fp[size_t(i)], a = perpR(normalize(p - b.fp[size_t(before)])),
                   c = perpR(normalize(b.fp[size_t((i + 1) % n)] - p));
        const float da = jettied(b, k, before) ? k.jetty : 0, dc = jettied(b, k, i) ? k.jetty : 0,
                    det = a.x * c.y - a.y * c.x;
        if (std::abs(det) < .1f) r[size_t(i)] = p - c * std::max(da, dc);
        else r[size_t(i)] = p + vec2(-da * c.y + dc * a.y, da * c.x - dc * a.x) * (1 / det);
    }
    return r;
}
static float riseOf(const Look& k) {  // how far the walls go on above the last storey
    return k.eave == E_PARAPET ? .62f : k.eave == E_STONE ? .7f : 0.f;
}
// Chimneys whose place is known: `chimney="U BACK WIDE DEEP TOP #wall #cap; ..."`, in metres along the front from its
// left end, behind it, and above the pavement like a drawn front. `flared` has a hood that opens upwards and a small
// dome on it.
static void chimneysOf(const World& w, const Building& b, Mesh& m) {
    const auto n = b.notes.find("chimney");
    if (n == b.notes.end() || b.front < 0) return;
    const Wall s(b.fp[size_t(b.front)], b.fp[size_t(b.front + 1) % b.fp.size()]);
    const float zero = elevationFoot(w, b);
    for (auto& one : words(n->second, ';')) {
        std::vector<float> v;
        std::vector<Color> c;
        bool flared = false;
        for (auto& t : words(one, ' ')) {
            Color q;
            float x;
            if (t == "flared") flared = true;
            else if (isColour(t, q)) c.push_back(q);
            else if (isNumber(t, x)) v.push_back(x);
        }
        if (v.size() < 5) continue;
        if (c.empty()) c.push_back({214, 208, 198});
        if (c.size() < 2) c.push_back(c[0].scale(.8f));
        const vec2 p = s.at(v[0], -v[1]);
        const float a = v[2] / 2, d = v[3] / 2, z = zero + v[4];
        const bool brick = c[0].r > c[0].b + 60;
        if (!flared) {
            m.box(p, s.d, a, d, z - 2.4f, z - .2f, brick ? M_BRICK : M_PLASTER, c[0]);
            m.box(p, s.d, a + .02f, d + .02f, z - .2f, z, M_PLAIN, c[1]);
            continue;
        }
        m.box(p, s.d, a * .38f, d * .38f, z - 1.6f, z - .62f, M_PLASTER, c[0]);
        const vec2 q[4] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        const vec2 out = perpL(s.d);
        auto P = [&](vec2 k, float r, float h) { return toWorld(p + s.d * (k.x * a * r) + out * (k.y * d * r), h); };
        for (int i = 0; i < 4; i++) {
            const vec2 k = q[i], l = q[(i + 1) % 4];
            const vec3 A = P(k, .62f, z - .66f), B = P(l, .62f, z - .66f), C = P(l, 1, z - .34f), E = P(k, 1, z - .34f);
            const vec3 away = (A + B) * .5f - P({0, 0}, 1, z - .66f);
            if (dot(cross(B - A, E - A), away) > 0) m.quad(A, B, C, E, M_PLASTER, c[0]);
            else m.quad(B, A, E, C, M_PLASTER, c[0]);
        }
        m.box(p, s.d, a, d, z - .36f, z - .3f, M_PLASTER, c[0]);
        m.box(p, s.d, a * .4f, d * .4f, z - .3f, z - .12f, M_PLASTER, c[1]);
        m.box(p, s.d, a * .26f, d * .26f, z - .12f, z, M_PLASTER, c[1]);
    }
}
// `crown="E,N E,N ..."`: the tiles follow a line of their own, not every bay and recess of the walls.
static Ring crownOf(const Building& b) {
    Ring r;
    const auto n = b.notes.find("crown");
    if (n == b.notes.end()) return r;
    for (auto& c : words(n->second, ' '))
        if (vec2 p; std::sscanf(c.c_str(), "%f,%f", &p.x, &p.y) == 2) r.push_back(p);
    makeCCW(r);
    return r;
}
void meshHome(const World& w, const Building& b, Mesh& m, bool detail) {
    chimneysOf(w, b, m);
    const Look k = [&] {
        Look q = lookOf(b);
        if (const float top = elevationTop(w, b); top > 0) q.h.back() += top - b.base - q.top() - riseOf(q);
        return q;
    }();
    const Job j{w, b, k, m, detail};
    const int n = int(b.fp.size()), floors = int(k.h.size());
    const float top = b.base + k.top();
    const Color white(240, 239, 235);
    const bool far = !detail && b.notes.empty() && length(b.c) > 700;  // the shader paints the windows of these
    const float rise = riseOf(k);
    const Look& all = k;
    const Ring foot = k.jetty > 0 ? footOf(b, k) : b.fp;
    for (int i = 0; i < n; i++) {
        const Wall wl(b.fp[size_t(i)], b.fp[size_t(i + 1) % b.fp.size()]);
        if (wl.L < .05f) continue;
        if (const Elevation* e = elevationOf(b, i)) {
            meshElevation(w, b, m, wl, *e, detail);
            continue;
        }
        const Wall low(foot[size_t(i)], foot[size_t(i + 1) % foot.size()]);
        Look own;  // a side may be faced differently from the front
        const auto other = b.notes.empty() ? b.notes.end() : b.notes.find("walls" + std::to_string(i));
        if (other != b.notes.end()) {
            own = all;
            own.walls.clear();
            for (auto& s : words(other->second, '|')) own.walls.push_back(faceOf(s));
        }
        const Look& k = other != b.notes.end() ? own : all;
        const Job j{w, b, k, m, detail};
        const bool party = partyWall(w, b, wl), front = i == b.front,
                   street = front || (((b.flags & BF_SHOPS) || b.kind == BK::Apartment) && !party && atStreet(w, wl));
        const float in = k.arcade > 0 && !front ? k.arcade : 0,  // the neighbours of an arcade are open at that end
            skip0 = in > 0 && i == (b.front + 1) % n ? in : 0, skip1 = in > 0 && (i + 1) % n == b.front ? in : 0;
        footing(j, low, i, party, 0, 0);
        const std::string pattern = sideOf(w, b, k, i);
        const std::vector<std::string> rows = rowsOf(pattern);
        float z = b.base;
        if (far && pattern != ".") {
            if ((b.flags & BF_SHOPS) && street) {
                const Row row = layOut(rows[0], k, k.h[0], wl.L);
                storey(j, wl, row, i, 0, z, k.h[0], street);
                z += k.h[0];
            }
            const Row row = layOut(rowAt(rows, 1), k, k.h.back(), wl.L);
            const Face& f = k.wall(1);
            const Color c = f.mat == M_AZULEJO || f.mat == M_LOZENGE ? Color(176, 192, 220)
                            : f.mat == M_RUBBLE || f.mat == M_ASHLAR ? Color(200, 193, 182)
                                                                     : f.c;
            const int lv = floors - (z > b.base ? 1 : 0);
            if (lv > 0)
                m.quad(wl.P(0, z), wl.P(wl.L, z), wl.P(wl.L, top), wl.P(0, top), wl.N(), M_FACADE,
                       c.withA((b.kind == BK::Apartment ? 1 : 0) * 64 + int(h01(b.seed, 5) * 63)), {0, 0},
                       {float(std::max<size_t>(1, row.c.size())), float(lv)});
            z = top;
        } else
            for (int lv = 0; lv < floors; lv++) {
                const float H = k.h[size_t(lv)];
                if (lv == 0 && k.arcade > 0 && front) {
                    const float d = k.arcade, up = k.raised ? .85f : 0.f, soffit = z + H - .05f;
                    const Wall back = part(wl, 0, wl.L, -d);
                    const Row row = layOut(rows[0], k, H - up, wl.L);
                    storey(j, back, row, i, 0, z + up, H - up, true);
                    m.quad(wl.P(0, soffit, -d), wl.P(wl.L, soffit, -d), wl.P(wl.L, soffit, 0), wl.P(0, soffit, 0),
                           {0, -1, 0}, M_PLASTER, white.scale(.94f), {0, 0}, {wl.L, d});
                    m.quad(wl.P(0, z + up + .02f, 0), wl.P(wl.L, z + up + .02f, 0), wl.P(wl.L, z + up + .02f, -d),
                           wl.P(0, z + up + .02f, -d), {0, 1, 0}, M_PAVER, Color(206, 200, 190), {0, 0}, {wl.L, d});
                    piece(m, wl, 0, wl.L, z + H - .6f, z + H, 0, k.column, k.wear, k.wear);
                    const int cols = std::max(1, int(wl.L / 4.4f + .5f));
                    for (int q = 0; q <= cols; q++) {
                        const float u = clampv(wl.L * float(q) / float(cols), .22f, wl.L - .22f);
                        const vec2 c = wl.at(u, -.23f);
                        m.box(c, wl.d, .2f, .2f, b.zmin - .3f, z + H - .58f, k.column.mat,
                              k.column.c.withA(worn(k.wear)), false);
                        if (k.raised && q < cols) {
                            const float v = wl.L * float(q + 1) / float(cols) - .2f;
                            Scaled s(m, k.base, k.wear);
                            wl.slab(m, u + .2f, v, b.zmin - .3f, z + up + .1f, -.3f, -.14f, k.base.mat, k.base.c);
                            for (float y : {.45f, .85f})
                                m.tube(wl.P(u, z + up + y, -.22f), wl.P(v, z + up + y, -.22f), .035f, .035f, 6, M_STEEL,
                                       Color(186, 192, 194));
                        }
                    }
                } else if (lv == 0 && k.jetty > 0) {  // the storeys above begin further out
                    const float up = z + H - k.jettyDrop, d = k.jetty;
                    storey(j, low, layOut(rows[0], k, H - k.jettyDrop, low.L), i, 0, z, H - k.jettyDrop, street);
                    piece(m, wl, 0, wl.L, up, z + H, 0, k.wall(1), k.wear, k.wear);
                    if (jettied(b, k, i)) {
                        m.quad(low.P(0, up), low.P(low.L, up), wl.P(wl.L, up), wl.P(0, up), {0, -1, 0}, M_WOOD,
                               k.jettyC, {0, 0}, {wl.L, d});
                        if (!b.notes.count("under"))
                            wl.slab(m, 0, wl.L, b.zmin - .4f, b.base - .1f, -d - .02f, .02f, M_CONCRETE,
                                    Color(196, 190, 178));
                    }
                } else {
                    const float rest = wl.L - skip0 - skip1;
                    if (lv == 0 && skip0 + skip1 > 0 && rest > 5 &&
                        rows[0] != ".") {  // beside the open end of an arcade
                        const Wall q = part(wl, skip0, wl.L - skip1, 0);
                        storey(j, q, layOut(rows[0], k, H, rest), i, lv, z, H, street);
                    } else
                        storey(j, wl, layOut(rowAt(rows, lv), k, H, wl.L), i, lv, z, H, street, lv == 0 ? skip0 : 0,
                               lv == 0 && skip1 > 0 ? wl.L - skip1 : 1e9f);
                }
                if (k.course && lv < k.courseTo && !party && lv + 1 < floors) {
                    if (k.trim > 0) wl.slab(m, 0, wl.L, z + H - .12f, z + H + .1f, 0, .05f, k.stone.mat, k.stone.c);
                    else
                        wl.slab(m, 0, wl.L, z + H - .3f, z + H + .3f, 0, .03f, k.stone.mat,
                                k.stone.c.withA(worn(k.wear)));
                }
                z += H;
            }
        // the upper edge of the wall
        const float o = party ? 0.f : 1.f;
        if (rise > 0)
            piece(m, wl, 0, wl.L, top, top + rise, 0, k.eave == E_STONE ? k.wall(floors - 1) : k.wall(floors - 1),
                  k.wear, std::min(1.f, k.wear * 2));
        if (k.eave == E_STONE && !party) {
            for (int q = 0; q < 3; q++)
                wl.slab(m, -.08f * float(q), wl.L + .08f * float(q), top - .1f + .1f * float(q), top + .1f * float(q),
                        0, .09f + .09f * float(q), k.stone.mat, k.stone.c);
            wl.slab(m, 0, wl.L, top + rise - .02f, top + rise + .08f, -.2f, .05f, k.stone.mat, k.stone.c);
        } else if (k.eave == E_PARAPET)
            wl.slab(m, 0, wl.L, top + rise - .01f, top + rise + .05f, -.24f, .04f, M_CONCRETE, Color(206, 203, 196));
        else if (k.eave == E_TILES && !party && detail) {
            const Mat t = k.trim > 0 ? k.stone.mat : M_PLASTER;
            const Color c = k.trim > 0 ? k.stone.c : white;
            wl.slab(m, 0, wl.L, top - .24f, top - .1f, 0, .1f, t, c);
            wl.slab(m, 0, wl.L, top - .1f, top + .02f, 0, .19f, t, c);
            if (k.old && (front || street))  // two rows of round tiles under the edge of the roof
                for (int r = 0; r < 2; r++)
                    for (float u = .1f + .11f * float(r); u < wl.L - .05f; u += .22f) {
                        const float y = top + .02f + .075f * float(r), out = .27f + .09f * float(r);
                        vec3 p[4];
                        for (int q = 0; q < 4; q++)
                            p[q] = wl.P(u - .1f * std::cos(PI * float(q) / 3), y + .085f * std::sin(PI * float(q) / 3),
                                        out);
                        const vec3 back = wl.N() * -.3f;
                        const Color tc = b.roofCol.scale(.86f + .3f * hash2(int(u * 50), r, i));
                        for (int q = 0; q < 3; q++) m.quad(p[q] + back, p[q], p[q + 1], p[q + 1] + back, M_PLASTER, tc);
                        const uint32_t v = m.vert(p[0], wl.N(), M_PLASTER, 0, 0, tc.scale(.55f));
                        for (int q = 1; q < 4; q++) m.vert(p[q], wl.N(), M_PLASTER, 0, 0, tc.scale(.55f));
                        m.tri(v, v + 3, v + 2);
                        m.tri(v, v + 2, v + 1);
                    }
        } else if (k.eave == E_SLAB && !party)
            wl.slab(m, -k.over * o, wl.L + k.over * o, top, top + .17f, -.3f, k.over, M_PLASTER,
                    k.eaveC.withA(worn(k.wear * 1.3f)));
        if (k.quoins && wl.L > 1.5f && !far)
            for (float u : {0.f, wl.L - .38f}) wl.slab(m, u, u + .38f, b.base, top, 0, .03f, k.stone.mat, k.stone.c);
        if (detail && !party && wl.L > 3 && k.eave != E_PARAPET) {  // gutter and downpipes
            const float over = k.eave == E_STONE ? .3f : k.over + .05f, zg = k.eave == E_STONE ? top + .1f
                                                                             : k.eave == E_SLAB
                                                                                 ? top + .1f
                                                                                 : top - k.over * .42f + .1f;
            if (k.eave != E_STONE)
                m.tube(wl.P(-over * .5f, zg, over), wl.P(wl.L + over * .5f, zg, over), .06f, .06f, 6, M_STEEL, k.pipe);
            const float u = i & 1 ? .16f : wl.L - .16f;
            m.tube(wl.P(u, zg, over), wl.P(u, top - .45f, .08f), .04f, .04f, 5, M_STEEL, k.pipe);
            m.tube(wl.P(u, top - .45f, .08f), wl.P(u, b.base + .1f, .08f), .04f, .04f, 5, M_STEEL, k.pipe);
        } else if (detail && !party && front && k.eave == E_PARAPET && !b.notes.empty()) {
            const float u = wl.L - .14f, y = jettied(b, k, i) ? b.base + k.h[0] - k.jettyDrop + .1f : b.base + .1f;
            m.tube(wl.P(u, top + .1f, .08f), wl.P(u, y, .08f), .045f, .045f, 6, M_STEEL, k.pipe);
            if (jettied(b, k, i)) {  // back to the wall of the ground floor, and down
                const vec3 q = low.P(low.L - .2f, y - .32f, .08f);
                m.tube(wl.P(u, y, .08f), q, .045f, .045f, 6, M_STEEL, k.pipe);
                m.tube(q, low.P(low.L - .2f, b.base + .05f, .08f), .045f, .045f, 6, M_STEEL, k.pipe);
            }
        }
        if (detail && k.old && front && wl.L > 4) {  // cables run from house to house over the ground floor
            const float y = b.base + k.h[0] - .3f;
            vec3 p = wl.P(0, y, .07f);
            const int q = std::max(2, int(wl.L / 1.6f));
            for (int s = 1; s <= q; s++) {
                const vec3 e = wl.P(wl.L * float(s) / float(q), y - (s < q ? .05f * hash2(s, i, 9) : 0.f), .07f);
                m.tube(p, e, .012f, .012f, 3, M_PLAIN, Color(38, 38, 40));
                p = e;
            }
        }
    }
    RoofSpec rs;
    rs.over = k.eave == E_STONE ? -.2f : k.eave == E_SLAB ? k.over + .04f : k.over;
    rs.pitch = b.kind == BK::Apartment || b.kind == BK::Public ? .36f : b.pitch;
    rs.soffit = k.eave == E_WOOD ? k.eaveC : white;
    rs.gable = k.wall(floors - 1).mat;
    float ze = top + (k.eave == E_SLAB ? .17f + k.over * rs.pitch * (b.roof == RK::Flat ? 0.f : 1.f) : 0.f);
    const Terrace row = terraceOf(w, b);
    auto crown = [&](const Building& a, float z, const Face& f) {  // the roof, or its part of a roof over a whole row
        if (row.top < 0) return meshRoof(a, m, detail, z, rs);
        const float to = row.top + (z - top - (k.atticIn > 0 ? k.atticH : 0));
        for (size_t i = 0; i < a.fp.size() && to > z + .02f; i++) {
            const Wall wl(a.fp[i], a.fp[(i + 1) % a.fp.size()]);
            if (wl.L > .05f) piece(m, wl, 0, wl.L, z, to, 0, f, k.wear, k.wear);
        }
        if (!row.first || row.outline.size() < 3) return;
        Building all = a;
        all.fp = row.outline;
        meshRoof(all, m, detail, to, rs);
    };
    if (k.atticIn > 0) {  // a last storey that stands back, and a terrace round it
        const Wall street_(b.fp[size_t(b.front)], b.fp[size_t(b.front + 1) % b.fp.size()]);
        if (k.atticFront && b.roof != RK::Flat) {  // tiles slope up to it from the street
            const float T = .14f, deep = k.atticSlope >= 0 ? std::min(k.atticSlope, k.atticIn) : k.atticIn,
                        lo = ze - rs.over * rs.pitch, hi = ze + deep * rs.pitch, L = street_.L;
            auto P = [&](float u, float z, float o) { return street_.P(u, z, o); };
            if (deep < k.atticIn) {
                const float z = deep > .1f ? hi + T - .02f : top + .02f;
                m.quad(P(0, z, -deep), P(L, z, -deep), P(L, z, -k.atticIn), P(0, z, -k.atticIn), {0, 1, 0}, M_CONCRETE,
                       Color(182, 174, 164), {0, 0}, {L / 3, (k.atticIn - deep) / 3});
            }
            if (deep > .1f) {
                roofQuad(m, P(0, lo + T, rs.over), P(L, lo + T, rs.over), P(L, hi + T, -deep), P(0, hi + T, -deep),
                         b.roofCol);
                m.quad(P(0, lo, rs.over), P(L, lo, rs.over), P(L, lo + T, rs.over), P(0, lo + T, rs.over), street_.N(),
                       M_PLASTER, rs.soffit, {0, 0}, {L, T});
                m.quad(P(L, lo, rs.over), P(0, lo, rs.over), P(0, ze, 0), P(L, ze, 0), {0, -1, 0}, M_PLASTER,
                       rs.soffit.scale(.82f), {0, 0}, {L, rs.over});
                const Face& f = k.wall(floors - 1);
                for (float u : {0.f, L}) {
                    const vec3 n = street_.D() * (u > 0 ? 1.f : -1.f);
                    m.quad(P(u, top, 0), P(u, top, -deep), P(u, hi + T, -deep), P(u, ze + T, 0), n, f.mat, f.c, {0, 0},
                           {deep, hi - top});
                }
            }
        } else flatRoof(m, b.fp, top + .02f, 0, white, Color(176, 168, 158));
        const Ring in = atticOf(b, k);
        if (!in.empty()) {
            Building a = b;
            const auto along = b.notes.find("ridge");
            const std::string way = along == b.notes.end() ? "" : along->second;
            a.notes.clear();
            if (!way.empty()) a.notes["ridge"] = way;
            a.fp = in;
            for (size_t i = 0; i < in.size(); i++)
                if (dot(normalize(in[(i + 1) % in.size()] - in[i]), street_.d) > .9f) a.front = int(i);
            a.boxes.clear();
            a.solar.clear();
            const Face f = k.attic;
            a.wall = f.c;
            for (size_t i = 0; i < a.fp.size(); i++) {
                const Wall wl(a.fp[i], a.fp[(i + 1) % a.fp.size()]);
                if (wl.L < .05f) continue;
                if (const Elevation* own = int(i) == a.front ? elevationOf(b, "A") : nullptr) {
                    meshElevation(w, b, m, wl, *own, detail, elevationFoot(w, b));
                    continue;
                }
                std::vector<Hole> h;
                if (wl.L > 2.4f && !k.atticBlind && !partyWall(w, b, wl))
                    for (int c = 0, q2 = std::max(1, int(wl.L / 3.6f)); c < q2; c++) {
                        const float u = wl.L * (float(c) + .5f) / float(q2);
                        h.push_back({u - .8f, u + .8f, top + .1f, top + k.atticH - .3f, 'f', false, false, false, 0,
                                     uint32_t(c), true});
                    }
                if (detail) {
                    around(m, wl, top, top + k.atticH, h, f, k.wear, 1);
                    for (auto& o : h) open(m, wl, o, k, f, false);
                } else {
                    piece(m, wl, 0, wl.L, top, top + k.atticH, 0, f, k.wear, k.wear);
                    for (auto& o : h) leafOf(m, wl, o, k, .02f);
                }
            }
            rs.over = .35f;
            rs.parapet = b.roof == RK::Flat ? .2f : 0;
            rs.gable = f.mat;
            crown(a, top + k.atticH, f);
            return;
        }
    }
    if (const Ring line = crownOf(b); line.size() > 2 && b.roof != RK::Flat && row.top < 0) {
        const float lid = top + rise;
        const Paths in = inflate({toPath(line)}, rise > 0 ? -.26f : 0.f, true);
        for (const Poly& p : toPolys(subtract({toPath(b.fp)}, in))) {  // the walls are thick, bays have a flat lid
            Ring v;
            std::vector<uint32_t> ix;
            triangulate(p, v, ix);
            const uint32_t f = uint32_t(m.v.size());
            for (vec2 a : v) m.vert(toWorld(a, lid), {0, 1, 0}, M_CONCRETE, a.x, a.y, Color(196, 193, 184));
            for (uint32_t q : ix) m.i.push_back(f + q);
        }
        rs.over = 0;
        for (const Poly& p : toPolys(in)) {
            Building a = b;
            a.fp = p.outer;
            for (size_t i = 0; i < a.fp.size() && rise > 0; i++) {  // the inner side of the parapet
                const Wall q(a.fp[(i + 1) % a.fp.size()], a.fp[i]);
                q.rect(m, 0, q.L, ze - .05f, lid, 0, M_PLASTER, Color(206, 202, 192));
            }
            meshRoof(a, m, detail, ze, rs);
        }
        return;
    }
    if (k.eave == E_PARAPET && b.roof != RK::Flat) rs.over = -.2f;
    if (b.roof == RK::Flat) rs.parapet = rise;
    crown(b, ze, k.wall(floors - 1));
}

// ---------------------------------------------------------------- for the rest of the town
bool homeSign(const World& w, const Building& b, vec2 near, Sign& s) {
    if (elevationOf(b, b.front)) return false;  // its letters belong to the drawn front
    const Look k = lookOf(b);
    float best = 1e9f;
    for (int i = 0; i < int(b.fp.size()); i++) {
        const Wall wl(b.fp[size_t(i)], b.fp[size_t(i + 1) % b.fp.size()]);
        if (wl.L < 2.4f || partyWall(w, b, wl) || (i != b.front && !atStreet(w, wl))) continue;
        const Row row = layOut(rowsOf(sideOf(w, b, k, i))[0], k, k.h[0], wl.L);
        const float back = i == b.front ? k.arcade : 0;
        for (auto& c : row.c) {
            const bool shop = std::strchr("SZX", c.k);
            if (!shop && !std::strchr("DEHwWPt", c.k)) continue;
            const float uc = (c.u0 + c.u1) / 2,
                        d = length(wl.at(uc) - near) + (shop ? 0.f : 3.f) + (i == b.front ? 0.f : 2.f);
            if (d >= best) continue;
            best = d;
            s.board = shop && k.sign;
            s.width = std::min(shop ? std::max(c.w * .92f, 2.f) : 3.4f, wl.L * .9f);
            s.height = shop ? .44f : .36f;
            s.p = wl.P(clampv(uc, s.width / 2, wl.L - s.width / 2), b.base + k.h[0] - .51f,
                       (shop && k.sign ? .104f : .03f) - back);
            s.along = wl.D();
        }
    }
    return best < 22;
}
bool homeDoor(const World& w, const Building& b, vec2& p, vec2& out) {
    const Look k = lookOf(b);
    const Wall wl(b.fp[size_t(b.front)], b.fp[size_t(b.front + 1) % b.fp.size()]);
    const Row row = layOut(rowsOf(sideOf(w, b, k, b.front))[0], k, k.h[0], wl.L);
    out = wl.n;
    p = wl.at(wl.L / 2);
    for (char want : {'G', 'D', 'E', 'H'})
        for (auto& c : row.c)
            if (c.k == want) {
                p = wl.at((c.u0 + c.u1) / 2);
                return want == 'G';
            }
    return false;
}

}  // namespace vv
