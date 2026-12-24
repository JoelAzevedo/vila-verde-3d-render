#include "start.h"
#include "geojson.h"
#include "words.h"

namespace vv {

namespace {
const Color INK(255, 255, 255), DIM(255, 255, 255, 172), GREEN = Color::hex(0x5CC46C), PANEL(255, 255, 255, 24),
                                                         NIGHT(19, 26, 27);
const float SIZE = 27, LINE = 35;                 // letters of the facts, and from line to line
const float BUTTONS = 84, BUTTON = 54, GAP = 12;  // where the languages are, below the top of the column
const float OUT = .22f, IN = .4f;                 // seconds in which one fact goes and the next comes

std::vector<std::string> broken(const Text& t, const std::string& s, float size, float width, int f) {
    std::vector<std::string> out;
    std::string line;
    for (size_t i = 0; i < s.size();) {
        const size_t end = std::min(s.find(' ', i), s.size());
        const std::string word = s.substr(i, end - i), longer = line.empty() ? word : line + ' ' + word;
        if (!line.empty() && t.width(longer, size, f) > width) {
            out.push_back(line);
            line = word;
        } else line = longer;
        i = end + 1;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}
double readingTime(const std::string& s) { return 1.6 + double(s.size()) / 20; }
}  // namespace

std::vector<Fact> readHistory() {
    std::vector<Fact> out;
    Json all;
    bool ok;
    if (!parseJson(readFile(findData("history.json"), &ok), all) || !ok) return out;
    for (auto& j : all.items) {
        Fact f;
        const Json& w = j["when"];
        f.when[0] = w.type == Json::String ? w.text : w["en"].text;
        f.when[1] = w.type == Json::String ? w.text : w["pt"].text;
        f.text[0] = j["en"].text;
        f.text[1] = j["pt"].text;
        out.push_back(f);
    }
    return out;
}

void StartScreen::open(const Text& t, uint64_t seed) {
    font = &t;
    facts = readHistory();
    if (!facts.empty()) fact = size_t(mix64(seed) % facts.size());
}
void StartScreen::place(float w, float h, float scale) {
    if (w == W && h == H && scale == S) return;
    W = w;
    H = h;
    S = scale;
    lines.clear();
    width = std::min(560 * S, W - 48 * S);
    x = std::round((W - width) / 2);
    size_t most = 2;  // the column stands still, however long a fact is
    for (auto& f : facts)
        for (auto& s : f.text) most = std::max(most, broken(*font, s, SIZE * S, width, 1).size());
    top = std::round(std::max(20 * S, (H - (140 + LINE * float(most)) * S) / 2));
}
int StartScreen::under(vec2 m) const {
    const float y = top + BUTTONS * S, one = (width - GAP * S) / 2;
    if (m.y < y || m.y > y + BUTTON * S || m.x < x || m.x > x + width) return -1;
    return m.x < x + one ? 0 : m.x > x + one + GAP * S ? 1 : -1;
}
void StartScreen::choice(Ui& u, float w, float h, float scale) {
    place(w, h, scale);
    u.text(x, top + 31 * S, 40 * S, "Vila Verde Centro", INK);
    u.text(x, top + 62 * S, 17 * S, "Choose a language  ·  Escolha o idioma", DIM, 0, 1);
    const char* name[] = {"English", "Português"};
    const float one = (width - GAP * S) / 2, size = 20 * S;
    for (int i = 0; i < 2; i++) {
        const float a = x + float(i) * (one + GAP * S), b = top + BUTTONS * S;
        u.box(a, b, one, BUTTON * S, 10 * S, i == marked ? GREEN : PANEL);
        u.text(a + (one - font->width(name[i], size)) / 2, b + (BUTTON / 2 + 7) * S, size, name[i],
               i == marked ? NIGHT : INK);
    }
}
void StartScreen::loading(Ui& u, float w, float h, float scale, const char* stage, float done, float left, double now) {
    place(w, h, scale);
    if (since < 0) since = before = now;
    u.text(x, top + 31 * S, 40 * S, "Vila Verde Centro", INK);
    u.text(x, top + 62 * S, 17 * S, stage, DIM, 0, 1);
    bar = std::max(bar, lerp(bar, done, 1 - std::exp(-3.5f * float(now - before))));  // follows gently
    before = now;
    u.box(x, top + 78 * S, width, 8 * S, 4 * S, Color(255, 255, 255, 40));
    u.box(x, top + 78 * S, std::max(8 * S, width * bar), 8 * S, 4 * S, GREEN);

    if (facts.empty()) return;
    const int l = lang == Lang::Portuguese;
    if (!leaving && now - since > readingTime(facts[fact].text[l]) && left > 4) {
        leaving = true;
        since = now;
    } else if (leaving && now - since > OUT) {
        leaving = false;
        since = now;
        fact = (fact + 1) % facts.size();
        lines.clear();
    }
    if (lines.empty()) lines = broken(*font, facts[fact].text[l], SIZE * S, width, 1);
    const float t = float(now - since), a = clampv(leaving ? 1 - t / OUT : t / IN, 0.f, 1.f);
    u.text(x, top + 136 * S, SIZE * S, facts[fact].when[l], GREEN.withA(int(255 * a)));
    for (size_t i = 0; i < lines.size(); i++)
        u.text(x, top + (136 + LINE * float(i + 1)) * S, SIZE * S, lines[i], INK.withA(int(236 * a)), 0, 1);
}

}  // namespace vv
