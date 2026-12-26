#include "stories.h"
#include "geojson.h"
#include "words.h"

namespace vv {

namespace {
const Color INK(255, 255, 255), SOFT(255, 255, 255, 232),
    DIM(255, 255, 255, 170), GREEN = Color::hex(0x5CC46C), NIGHT(19, 26, 27), PANEL(16, 24, 26, 230),
                             KNOB(255, 255, 255, 26), LIT(255, 255, 255, 56);
const float NEAR = 130;                       // metres up to which a marker tells its name
const float WHEN = 14, BODY = 15, STEP = 21;  // letters of the card, and from line to line
int tongue() { return lang == Lang::Portuguese; }
void both(const Json& j, std::string out[2]) {
    out[0] = j.type == Json::String ? j.text : j["en"].text;
    out[1] = j.type == Json::String ? j.text : j["pt"].text;
}
std::string metres(float d) {
    char b[32];
    std::snprintf(b, sizeof b, "%d m", d < 100 ? int(std::lround(d)) : int(std::lround(d / 10)) * 10);
    return b;
}
}  // namespace

void Stories::load() {
    Json j;
    bool ok;
    if (!parseJson(readFile(findData("stories.json"), &ok), j) || !ok) return;
    for (auto& s : j.items) {
        Story o;
        both(s["name"], o.name);
        both(s["line"], o.line);
        auto n = [&](const char* key, size_t k) {
            return k < s[key].items.size() ? float(s[key].items[k].number) : 0.f;
        };
        o.at = {n("at", 0), n("at", 1)};
        o.up = float(s["up"].number);
        o.eye = {n("view", 0), n("view", 1)};
        o.h = n("view", 2);
        o.target = {n("view", 3), n("view", 4)};
        o.th = n("view", 5);
        std::vector<std::string> from;  // "Library|Biblioteca" where the name depends on the language
        for (auto& e : s["events"].items) {
            Event t;
            both(e["when"], t.when);
            t.text[0] = e["en"].text;
            t.text[1] = e["pt"].text;
            o.events.push_back(t);
            const std::string& list = e["source"].text;
            for (size_t a = 0; a < list.size();) {
                const size_t b = std::min(list.find("; ", a), list.size());
                const std::string one = list.substr(a, b - a);
                if (std::find(from.begin(), from.end(), one) == from.end()) from.push_back(one);
                a = b + 2;
            }
        }
        for (auto& f : from)
            for (int l = 0; l < 2; l++) {
                const size_t bar = f.find('|');
                o.source[l] += (o.source[l].empty() ? "" : "; ") + (bar == std::string::npos ? f
                                                                    : l                      ? f.substr(bar + 1)
                                                                                             : f.substr(0, bar));
            }
        if (World::in(o.at)) all.push_back(o);  // the light edition does not reach all of them
    }
}
void Stories::show(int what) {
    card = what;
    page = 0;
    shown = 0;
    passing = -1;
    fresh = true;
}
std::string Stories::spoken() const {
    const int l = tongue();
    if (card == NONE) return "";
    if (card == LIST) return tr("Stories of Vila Verde", "Histórias de Vila Verde");
    const Story& s = all[size_t(card)];
    std::string t = s.name[l] + ". " + s.line[l] + ". ";
    for (auto& e : s.events) t += e.when[l] + ": " + e.text[l] + " ";
    return t;
}
void Stories::open(int k) {
    if (k < 0 || k >= int(all.size())) return;
    show(k);
    all[size_t(k)].read = all[size_t(k)].asked = true;
}
int Stories::next() const {
    for (size_t k = 0; k < all.size(); k++)
        if (!all[k].read) return int(k);
    return -1;
}
int Stories::closest() const {
    int best = -1;
    for (size_t k = 0; k < all.size(); k++)
        if (!all[k].read && (best < 0 || length(all[k].at - here) < length(all[size_t(best)].at - here))) best = int(k);
    return best;
}
int Stories::beside() const {
    if (passing >= 0) return passing;
    int best = -1;
    float near = 40;
    for (size_t k = 0; k < all.size(); k++)
        if (const float d = length(all[k].at - here); d < near) near = d, best = int(k);
    return best;
}
int Stories::over(vec2 p) const {
    for (size_t k = spots.size(); k-- > 0;)
        if (spots[k].b.has(p)) return int(k);
    return -1;
}
bool Stories::links(vec2 p) const {
    const int k = over(p);
    return k >= 0 && spots[size_t(k)].what != CARD;
}
bool Stories::wheel(vec2 p, double turn) {
    if (card == NONE) return false;
    for (auto& s : spots)
        if (s.what == CARD && s.b.has(p)) {
            page = clampv(page + (turn < 0 ? 1 : -1), 0, pages - 1);
            return true;
        }
    return false;
}
bool Stories::click(vec2 p, int& go) {
    go = -1;
    const int k = over(p);
    if (k < 0) return false;
    const Spot s = spots[size_t(k)];
    switch (s.what) {
        case CARD: break;
        case CLOSE: close(); break;
        case ALL: show(LIST); break;
        case TURN: page = (page + s.which + pages) % pages; break;
        case MARKER:
            if (card == s.which) {
                close();
                break;
            }
            [[fallthrough]];
        case OPEN:
            open(s.which);
            if (s.go) go = s.which;
    }
    return true;
}
bool Stories::named(vec3 p) const {
    for (auto& s : spots)
        if (s.what == MARKER && length(toMap(p) - all[size_t(s.which)].at) < 42) return true;
    return false;
}

void Stories::disc(Ui& u, const Text& f, float x, float y, float r, int k, float alpha) const {
    const bool read = all[size_t(k)].read;
    const std::string n = std::to_string(k + 1);
    const float size = r * 1.18f;
    u.ring(x, y, r, r, read ? INK.withA(int(60 * alpha)) : GREEN.withA(int(255 * alpha)));
    u.text(x - f.width(n, size) / 2, y + size * .36f, size, n, (read ? INK : NIGHT).withA(int(255 * alpha)));
}

void Stories::markers(Ui& u, const View& v, std::vector<Box>& used) {
    const float S = v.S;
    struct Mark {
        int k;
        float d, x, y, foot;
        bool hidden;
    };
    std::vector<Mark> list;
    for (size_t k = 0; k < all.size(); k++) {
        const Story& s = all[k];
        const vec3 base = toWorld(s.at, v.world.floorAt(s.at));
        const float d = length(base - v.eye);
        if (d > 1500) continue;
        // seen from afar a marker stands higher, above the roofs
        const vec3 p = base + vec3(0, s.up + clampv((d - 60) * .06f, 0.f, 22.f), 0);
        const vec4 c = v.seen.mul(p), g = v.seen.mul(base + vec3(0, s.up * .55f, 0));
        if (c.w < 1) continue;
        const float x = (c.x / c.w * .5f + .5f) * v.W, y = (.5f - c.y / c.w * .5f) * v.H,
                    foot = g.w > 1 ? (.5f - g.y / g.w * .5f) * v.H : y;
        if (x < 0 || x > v.W || y < 16 * S || y > v.H) continue;
        list.push_back({int(k), d, x, y, foot, !v.world.sees(v.eye, p)});
    }
    std::sort(list.begin(), list.end(), [](const Mark& a, const Mark& b) { return a.d < b.d; });
    std::vector<std::pair<Mark, Box>> kept;
    const int l = tongue();
    for (auto& m : list) {
        const Story& s = all[size_t(m.k)];
        const float w = v.font.width(s.name[l], 14 * S);
        Box small{m.x - 13 * S, m.y - 13 * S, m.x + 13 * S, m.y + 13 * S},
            full{m.x - (w + 46 * S) / 2, m.y - 15 * S, m.x + (w + 46 * S) / 2, m.y + 15 * S};
        auto free = [&](const Box& b) {
            for (auto& q : used)
                if (b.x0 < q.x1 && b.x1 > q.x0 && b.y0 < q.y1 && b.y1 > q.y0) return false;
            return true;
        };
        Box b = (m.d < NEAR && !m.hidden) || m.k == card || small.has(v.mouse) ? full : small;
        if (!free(b)) b = small;
        if (!free(b)) continue;
        used.push_back(b);
        kept.push_back({m, b});
    }
    for (size_t i = kept.size(); i-- > 0;) {  // the near ones on top
        auto& [m, b] = kept[i];
        const bool full = b.x1 - b.x0 > 30 * S, hot = b.has(v.mouse);
        const float alpha = hot || m.k == card ? 1.f : m.hidden ? .5f : 1.f;
        if (m.foot > b.y1 + 3 * S)
            u.line({m.x, b.y1}, {m.x, std::min(m.foot, b.y1 + 54 * S)}, 1.6f * S, INK.withA(int(200 * alpha)));
        if (full) {
            u.box(b.x0, b.y0, b.x1 - b.x0, 30 * S, 15 * S, hot ? Color(44, 62, 64, 244) : Color(16, 24, 26, 214));
            disc(u, v.font, b.x0 + 15 * S, m.y, 11 * S, m.k, 1);
            u.text(b.x0 + 32 * S, m.y + 5 * S, 14 * S, all[size_t(m.k)].name[l], INK);
        } else {
            u.ring(m.x, m.y, 13 * S, 13 * S, Color(16, 24, 26, int(214 * alpha)));
            disc(u, v.font, m.x, m.y, 11 * S, m.k, alpha);
        }
        spots.push_back({b, MARKER, m.k, m.d > 70 || m.hidden});
    }
}

void Stories::onMap(Ui& u, vec2 centre, float metres, float heading, float cx, float cy, float r, float S) const {
    const float s = std::sin(heading), c = std::cos(heading);
    for (auto& t : all) {
        const vec2 o = t.at - centre, q((o.x * c - o.y * s) / metres * r, -(o.x * s + o.y * c) / metres * r);
        if (length(q) > r - 7 * S) continue;
        u.ring(cx + q.x, cy + q.y, 4.5f * S, 4.5f * S, Color(16, 24, 26, 230));
        u.ring(cx + q.x, cy + q.y, 3.2f * S, 3.2f * S, t.read ? Color(196, 204, 204) : GREEN);
    }
}

bool Stories::button(Ui& u, const View& v, Box b, What what, int which, bool go) {
    const bool hot = b.has(v.mouse);
    u.box(b.x0, b.y0, b.x1 - b.x0, b.y1 - b.y0, 9 * v.S, hot ? LIT : KNOB);
    spots.push_back({b, what, which, go});
    return hot;
}
// The upper line of a card: what it is, the way back to the list, and the cross that closes it.
void Stories::head(Ui& u, const View& v, float x, float y, float w, const std::string& small, bool back) {
    const float S = v.S;
    u.text(x + 18 * S, y + 28 * S, 13 * S, small, DIM, 0, 1);
    const Box shut{x + w - 42 * S, y + 8 * S, x + w - 10 * S, y + 40 * S};
    button(u, v, shut, CLOSE, 0);
    const vec2 c((shut.x0 + shut.x1) / 2, (shut.y0 + shut.y1) / 2);
    const float a = 5.2f * S;
    u.line(c + vec2(-a, -a), c + vec2(a, a), 2 * S, INK);
    u.line(c + vec2(-a, a), c + vec2(a, -a), 2 * S, INK);
    if (!back) return;
    const std::string t = tr("All stories", "Todas as histórias");
    const float tw = v.font.width(t, 13 * S);
    const Box b{shut.x0 - tw - 34 * S, y + 8 * S, shut.x0 - 8 * S, y + 40 * S};
    button(u, v, b, ALL, 0);
    u.text(b.x0 + 13 * S, y + 28.6f * S, 13 * S, t, INK);
}
// A place to go to, as a button over the whole width.
void Stories::place(Ui& u, const View& v, float x, float y, float w, const char* what, int k) {
    const float S = v.S;
    button(u, v, {x, y, x + w, y + 42 * S}, OPEN, k, true);
    disc(u, v.font, x + 22 * S, y + 21 * S, 11 * S, k, 1);
    const std::string d = metres(length(all[size_t(k)].at - here));
    const float dw = v.font.width(d, 13 * S, 1);
    u.text(x + w - 14 * S - dw, y + 26 * S, 13 * S, d, DIM, 0, 1);
    float a = x + 41 * S;
    if (what) {
        u.text(a, y + 26 * S, 13 * S, what, DIM, 0, 1);
        a += v.font.width(what, 13 * S, 1) + 7 * S;
    }
    u.text(a, y + 26.2f * S, 14.5f * S, all[size_t(k)].name[tongue()], INK);
}
void Stories::turner(Ui& u, const View& v, float x, float y, float w) {
    const float S = v.S, one = (w - 8 * S) / 2;
    const std::string n = std::to_string(page + 1) + " / " + std::to_string(pages);
    for (int k = 0; k < 2; k++) {
        if (k ? page + 1 >= pages : page == 0) continue;
        const Box b{x + float(k) * (one + 8 * S), y, x + float(k) * (one + 8 * S) + one, y + 34 * S};
        button(u, v, b, TURN, k ? 1 : -1);
        const std::string t = k ? tr("More", "Mais") : tr("Back", "Voltar"), all_ = t + "  " + (k ? n : "");
        u.text(b.x0 + (one - v.font.width(all_, 14 * S)) / 2, y + 22 * S, 14 * S, t, INK);
        if (k)
            u.text(b.x0 + (one - v.font.width(all_, 14 * S)) / 2 + v.font.width(t + "  ", 14 * S), y + 22 * S, 14 * S,
                   n, DIM, 0, 1);
    }
}

void Stories::panel(Ui& u, const View& v, std::vector<Box>& used) {
    spots.clear();
    here = toMap(v.eye);
    if (all.empty()) return;
    const float S = v.S, W = v.W;
    const int l = tongue();
    const bool narrow = W / S < 620;
    shown += v.dt;
    int seen = 0;
    for (auto& s : all) seen += s.read;

    if (card == NONE) {  // a word on what one passes
        for (size_t k = 0; k < all.size(); k++) {
            const float d = length(all[k].at - here);
            if (d > 70) all[k].asked = all[k].read;
            else if (v.low && d < 27 && !all[k].asked && passing < 0) {
                passing = int(k);
                passed = 0;
                all[k].asked = true;
            }
        }
        if (passing < 0) return;
        passed += v.dt;
        if (passed > 9 || length(all[size_t(passing)].at - here) > 60) {
            passing = -1;
            return;
        }
        const std::string n = all[size_t(passing)].name[l], t = v.held ? tr("E: read its story", "E: ler a história")
                                                                       : tr("Read its story", "Ler a história");
        const float a = v.font.width(n, 15 * S), b = v.font.width(t, 14 * S, 1), w = a + b + 66 * S, x = (W - w) / 2,
                    y = v.word;
        const Box box{x, y, x + w, y + 40 * S};
        u.box(x, y, w, 40 * S, 20 * S, box.has(v.mouse) ? Color(44, 62, 64, 246) : PANEL);
        disc(u, v.font, x + 21 * S, y + 20 * S, 12 * S, passing, 1);
        u.text(x + 40 * S, y + 25.4f * S, 15 * S, n, INK);
        u.text(x + 50 * S + a, y + 25 * S, 14 * S, t, GREEN, 0, 1);
        spots.push_back({box, OPEN, passing, false});
        used.push_back(box);
        return;
    }

    // on a phone the card leaves the upper part of the picture to the town
    const float w = std::min(narrow ? W - 28 * S : 404 * S, W - 28 * S), x = 14 * S, in = x + 18 * S, iw = w - 36 * S,
                room = std::min(v.bottom - v.top, narrow && card >= 0 ? v.H * .56f : 1e9f);
    auto frame = [&](float h) {
        const float y = narrow ? v.bottom - h : v.top;
        u.box(x, y, w, h, 12 * S, PANEL);
        spots.push_back({{x, y, x + w, y + h}, CARD, 0, false});
        used.push_back({x, y, x + w, y + h});
        return y;
    };
    if (card == LIST) {
        const float row = 42, gap = 6, top = 88;
        const int n = int(all.size()), fit = std::max(1, int((room / S - top - 12) / (row + gap))),
                  each = n <= fit ? n : std::max(1, int((room / S - top - 54) / (row + gap)));
        pages = (n + each - 1) / each;
        page = std::min(page, pages - 1);
        const int from = page * each, to = std::min(n, from + each);
        const float y = frame((top + float(to - from) * (row + gap) + (pages > 1 ? 48 : 6)) * S);
        head(u, v, x, y, w, "", false);
        u.text(in, y + 40 * S, 21 * S, tr("Stories of Vila Verde", "Histórias de Vila Verde"), INK);
        const std::string count =
            std::to_string(seen) + tr(" of ", " de ") + std::to_string(n) +
            tr(" read. The most important places come first.", " lidas. Os locais mais importantes vêm primeiro.");
        u.text(in, y + 64 * S, 13 * S, count, DIM, 0, 1);
        for (int k = from; k < to; k++)
            place(u, v, x + 10 * S, y + (top + float(k - from) * (row + gap)) * S, w - 20 * S, nullptr, k);
        if (pages > 1) turner(u, v, x + 10 * S, y + (top + float(to - from) * (row + gap) + 2) * S, w - 20 * S);
        return;
    }

    const Story& s = all[size_t(card)];
    std::vector<std::vector<std::string>> text;
    std::vector<float> tall;
    for (auto& e : s.events) {
        text.push_back(v.font.lines(e.text[l], BODY * S, iw, 1));
        tall.push_back(24 + STEP * float(text.back().size()) + 12);
    }
    const std::vector<std::string> from =
        v.font.lines(std::string(tr("Sources: ", "Fontes: ")) + s.source[l], 11.5f * S, iw, 1);
    const int go[2] = {next(), closest()}, ways = (go[0] >= 0) + (go[1] >= 0 && go[1] != go[0]);
    const float top = 98, sources = 16 * float(from.size()) + 10,
                rest = sources + (ways ? 4 + 48 * float(ways) : 34);  // what comes after the last piece
    tall.push_back(rest);
    float sum = 0;
    for (float t : tall) sum += t;
    std::vector<size_t> starts = {0};
    if (top + sum > room / S) {  // as much as fits on one page, the rest behind "More"
        const float free = room / S - top - 44;
        float used = 0;
        for (size_t k = 0; k < tall.size(); k++) {
            if (used > 0 && used + tall[k] > free) {
                starts.push_back(k);
                used = 0;
            }
            used += tall[k];
        }
    }
    pages = int(starts.size());
    page = std::min(page, pages - 1);
    const size_t a = starts[size_t(page)], b = page + 1 < pages ? starts[size_t(page) + 1] : tall.size();
    float h = top + (pages > 1 ? 44 : 0);
    for (size_t k = a; k < b; k++) h += tall[k];
    float y = frame(h * S);
    head(u, v, x, y, w,
         tr("Story ", "História ") + std::to_string(card + 1) + tr(" of ", " de ") + std::to_string(all.size()), true);
    u.text(in, y + 60 * S, 21 * S, s.name[l], INK);
    u.text(in, y + 80 * S, 14 * S, s.line[l], DIM, 0, 1);
    y += top * S;
    for (size_t k = a; k < std::min(b, text.size()); k++) {
        u.text(in, y + 13 * S, WHEN * S, s.events[k].when[l], GREEN);
        for (size_t i = 0; i < text[k].size(); i++)
            u.text(in, y + (34 + STEP * float(i)) * S, BODY * S, text[k][i], SOFT, 0, 1);
        y += tall[k] * S;
    }
    if (b == tall.size()) {
        for (size_t i = 0; i < from.size(); i++)
            u.text(in, y + (9 + 16 * float(i)) * S, 11.5f * S, from[i], Color(255, 255, 255, 140), 0, 1);
        y += sources * S;
        if (!ways) u.text(in, y + 14 * S, 14 * S, tr("You have read them all.", "Já leu todas as histórias."), GREEN);
        for (int k = 0; k < ways; k++)
            place(u, v, x + 10 * S, y + 48 * float(k) * S, w - 20 * S,
                  k ? tr("Closest", "Mais perto") : tr("Next", "A seguir"), go[k]);
        y += (rest - sources) * S;
    }
    if (pages > 1) turner(u, v, x + 10 * S, y, w - 20 * S);
}

}  // namespace vv
