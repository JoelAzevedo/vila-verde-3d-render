#include "toolbar.h"

#include <algorithm>
#include <cmath>

#include "words.h"

namespace vv {

static const Color INK(255, 255, 255), DIM(255, 255, 255, 174), PANEL(16, 24, 26, 199), DARK(20, 32, 34);

// One key, drawn as the cap of a key with its letter.
static float cap(Ui& u, const Text& f, float x, float y, float S, const std::string& k, bool dark) {
    const float size = 11.5f * S, w = std::max(20 * S, f.width(k, size) + 11 * S), h = 20 * S;
    u.box(x, y - h / 2, w, h, 5 * S, dark ? Color(20, 32, 34, 40) : Color(255, 255, 255, 46));
    u.text(x + (w - f.width(k, size)) / 2, y + size * .36f, size, k, dark ? DARK : INK);
    return w;
}

void Toolbar::draw(Ui& u, const Text& f, const State& s, float W, float H, float S) {
    struct Item {
        Tool what;
        const char* key;
        std::string word;
        float w = 0;
    };
    std::vector<Item> items = {
        {PLACES, "1-9", tr("Go to", "Ir para")}, {STORIES, "I", tr("Stories", "Histórias")},
        {WALK, "F", tr("Walk", "A pé")},         {HOUR, "T", s.clock},
        {NAMES, "L", tr("Names", "Nomes")},      {SOURCE, "V", tr("What is real", "O que é real")},
        {MEASURE, "R", tr("Measure", "Medir")},  {LIMIT, "X", s.limit}};
    if (s.held) items.push_back({MOUSE, "Esc", tr("Use the mouse here", "Usar o rato aqui")});
    if (s.held) menu = false;

    // As large as the bar of the page; where the window is narrow first the scale goes, then everything gets smaller.
    float Z = S, total = 0;
    bool scale = !s.held;
    auto measure = [&] {
        total = 12 * Z + 4 * Z * float(items.size() - 1);
        for (auto& i : items) {
            const float key = std::max(20 * Z, f.width(i.key, 11.5f * Z) + 11 * Z) + 7 * Z;
            const float word = i.what == HOUR ? 42 * Z : f.width(i.word, 14.5f * Z);
            i.w = 22 * Z + key + word + (i.what == HOUR && scale ? 141 * Z : 0) + (i.what == PLACES ? 15 * Z : 0);
            total += i.w;
        }
    };
    measure();
    const float room = W - 24 * S;
    if (total > room && scale) scale = false, measure();
    if (total > room) Z = S * std::max(.62f, room / total), measure();

    spots.clear();
    panels.clear();
    const float h = 44 * Z, y0 = H - 16 * S - h - 12 * Z, yc = y0 + 6 * Z + h / 2;
    float x = (W - total) / 2;
    left = x;
    right = x + total;
    top = y0;
    u.box(x, y0, total, h + 12 * Z, 14 * Z, PANEL);
    panels.push_back({x, y0, x + total, H, NONE, -1});
    x += 6 * Z;
    float listX = x;
    for (auto& i : items) {
        const Spot b{x, yc - h / 2, x + i.w, yc + h / 2, i.what, -1};
        const bool on = s.on[i.what] || (i.what == PLACES && menu), over = !s.held && b.has(s.mouse);
        if (i.what == PLACES) listX = x;
        if (on) u.box(x, yc - h / 2, i.w, h, 9 * Z, INK);
        else if (over) u.box(x, yc - h / 2, i.w, h, 9 * Z, Color(255, 255, 255, 40));
        else if (i.what == MOUSE) u.box(x, yc - h / 2, i.w, h, 9 * Z, Color(255, 255, 255, 26));
        float px = x + 11 * Z;
        px += cap(u, f, px, yc, Z, i.key, on) + 7 * Z;
        if (i.what == HOUR && scale) {  // from night to night, as the light changes
            const float w = 128 * Z, n = 32;
            static const Color sky[] = {Color(38, 52, 92),    Color(38, 52, 92),    Color(224, 154, 90),
                                        Color(156, 199, 238), Color(156, 199, 238), Color(224, 121, 74),
                                        Color(38, 52, 92),    Color(38, 52, 92)};
            static const float hour[] = {0, 5.2f, 6.6f, 8.6f, 18, 20.4f, 22, 24};
            for (int k = 0; k < int(n); k++) {
                const float t = (float(k) + .5f) / n * 24;
                size_t q = 0;
                while (hour[q + 1] < t) q++;
                const float a = (t - hour[q]) / (hour[q + 1] - hour[q]);
                auto m = [&](uint8_t c, uint8_t d) { return int(std::lround(float(c) + (float(d) - float(c)) * a)); };
                u.box(px + w * float(k) / n - .4f * Z, yc - 2 * Z, w / n + .8f * Z, 4 * Z, k && k + 1 < n ? 0 : 2 * Z,
                      Color(m(sky[q].r, sky[q + 1].r), m(sky[q].g, sky[q + 1].g), m(sky[q].b, sky[q + 1].b)));
            }
            scale0 = px;
            scale1 = px + w;
            u.ring(px + w * s.hours / 24, yc, 9 * Z, 9 * Z, INK);
            px += w + 13 * Z;
        }
        u.text(px, yc + 5.2f * Z, 14.5f * Z, i.word, on ? DARK : i.what == MOUSE ? DIM : INK);
        if (i.what == PLACES) {  // an arrow: there is a list
            const float ax = x + i.w - 15 * Z, ay = yc + (menu ? 1.5f : -1.5f) * Z, d = (menu ? -4.f : 4.f) * Z;
            u.line({ax - 4 * Z, ay}, {ax, ay + d}, 1.6f * Z, on ? DARK : DIM);
            u.line({ax, ay + d}, {ax + 4 * Z, ay}, 1.6f * Z, on ? DARK : DIM);
        }
        if (!s.held) spots.push_back(b);
        x += i.w + 4 * Z;
    }
    if (!menu) return;
    float w = 0;
    for (auto& p : s.places) w = std::max(w, f.width(p, 14.5f * Z));
    const float row = 34 * Z, lh = row * float(s.places.size()) + 12 * Z, lw = w + 62 * Z, ly = y0 - 8 * Z - lh;
    u.box(listX, ly, lw, lh, 12 * Z, Color(16, 24, 26, 232));
    panels.push_back({listX, ly, listX + lw, y0, NONE, -1});
    for (size_t k = 0; k < s.places.size(); k++) {
        const int number = k + 1 == s.places.size() ? 0 : int(k) + 1;
        const Spot b{
            listX + 6 * Z, ly + 6 * Z + row * float(k), listX + lw - 6 * Z, ly + 6 * Z + row * float(k + 1), PLACES,
            number};
        if (b.has(s.mouse)) u.box(b.x0, b.y0, b.x1 - b.x0, row, 8 * Z, Color(255, 255, 255, 40));
        const float c = cap(u, f, b.x0 + 9 * Z, (b.y0 + b.y1) / 2, Z, std::to_string(number), false);
        u.text(b.x0 + 19 * Z + c, (b.y0 + b.y1) / 2 + 5.2f * Z, 14.5f * Z, s.places[k], INK);
        spots.push_back(b);
    }
}

const Toolbar::Spot* Toolbar::at(vec2 p) const {
    for (auto& b : spots)
        if (b.has(p)) return &b;
    return nullptr;
}
bool Toolbar::inPanel(vec2 p) const {
    for (auto& b : panels)
        if (b.has(p)) return true;
    return false;
}

Toolbar::Tool Toolbar::click(vec2 p, int& place) {
    place = -1;
    const Spot* b = at(p);
    if (!b) return menu = false, NONE;
    const Tool t = b->what;
    place = b->place;
    menu = t == PLACES && place < 0 && !menu;
    return t;
}

bool Toolbar::grab(vec2 p) {
    const Spot* b = at(p);
    return b && b->what == HOUR && p.x > scale0 - 12 && p.x < scale1 + 12;
}
float Toolbar::hourAt(vec2 p) const { return clampv((p.x - scale0) / (scale1 - scale0), 0.f, 1.f) * 23.95f; }

}  // namespace vv
