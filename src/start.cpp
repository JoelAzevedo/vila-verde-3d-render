#include "start.h"

#include "geojson.h"
#include "stb_image.h"
#include "words.h"

namespace vv {

namespace {
const Color FLAX(214, 200, 172), LINEN(251, 248, 241), INK(52, 42, 36), DIM(96, 78, 60), RED(176, 36, 46),
    PENCIL(104, 122, 152);
const float ARMS = 62, UNDER = 9;                // their height, and from there to the handkerchiefs, in stitches
const float WIDE = 72, HIGH = 60, APART = 16;    // the handkerchiefs of the two languages
const float SHEET = 140, VINE = 120;             // the one with the facts, and the vine on it
const float EDGE = 18;                           // what the border takes on each side
const float OUT = .22f, IN = .4f, UNFOLD = .5f;  // seconds in which a fact goes, one comes, a handkerchief opens
const float LEAD = 1.36f;                        // from line to line, in letters

double readingTime(const std::string& s) { return 1.6 + double(s.size()) / 20; }
float ease(float t) {
    t = clampv(t, 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
float spread(int x, int y) {  // 0 to 1, the same for the same stitch
    return float(mix64(uint64_t(x) * 7919 + uint64_t(y) * 104729) & 1023) / 1023;
}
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
    Json all;
    bool ok;
    if (parseJson(readFile(findData("embroidery.json"), &ok), all) && ok)
        for (auto& [name, j] : all.members) {
            if (name == "threads") {
                for (auto& [key, c] : j.members)
                    if (!key.empty() && c.text.size() == 7)
                        thread[key[0]] = Color::hex(uint32_t(std::strtoul(c.text.c_str() + 1, nullptr, 16)));
                continue;
            }
            Pattern p;
            for (auto& r : j.items) p.row.push_back(r.text);
            p.h = int(p.row.size());
            p.w = p.h ? int(p.row[0].size()) : 0;
            for (auto& r : p.row) r.resize(size_t(p.w), '.');
            art[name] = p;
        }
    const std::string d = readFile(findData("arms.png"), &ok);
    int w = 0, h = 0, k;
    stbi_uc* px = ok ? stbi_load_from_memory((const stbi_uc*)d.data(), int(d.size()), &w, &h, &k, 4) : nullptr;
    if (!px) return;
    for (int i = 0; i < w * h; i++)  // so that the edges stay clean when it is drawn smaller
        for (int c = 0; c < 3; c++) px[i * 4 + c] = uint8_t(px[i * 4 + c] * px[i * 4 + 3] / 255);
    armsWide = float(w) / float(h);
    glGenTextures(1, &arms);
    glBindTexture(GL_TEXTURE_2D, arms);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    stbi_image_free(px);
}
void StartScreen::close() {
    if (arms) glDeleteTextures(1, &arms);
    arms = 0;
    art.clear();
}
void StartScreen::place(float w, float h, float scale) {
    if (w == W && h == H && scale == S) return;
    W = w;
    H = h;
    S = scale;
    lines.clear();
    g = std::max(2.f, std::floor(std::min(W / 164, H / 168)));
    size = std::max(4.4f * g, 15 * S);
    size_t most = 2;  // the sheet keeps its size, however long a fact is
    for (auto& f : facts)
        for (auto& s : f.text) most = std::max(most, font->lines(s, size, VINE * g, 1).size());
    sheet = 4 * std::ceil((30 + (size * (1.5f + LEAD * float(most))) / g + 9) / 4);
    const float all = ARMS + UNDER + std::max(HIGH + 12, sheet + 2);
    top = std::round(std::max(2.f, (H / g - all) / 2)) * g;
}
StartScreen::Box StartScreen::card(int language) const {  // Portuguese is on the left
    const float x = language ? W / 2 - (APART / 2 + WIDE) * g : W / 2 + APART / 2 * g;
    return {std::round(x), top + (ARMS + UNDER) * g, WIDE * g, HIGH * g};
}
int StartScreen::under(vec2 m) const {
    for (int l = 0; l < 2; l++) {
        const Box b = card(l);
        if (m.x >= b.x - 2 * g && m.x <= b.x + b.w + 2 * g && m.y >= b.y - 2 * g && m.y <= b.y + b.h + 2 * g) return l;
    }
    return -1;
}

void StartScreen::sew(Ui& u, const Pattern& p, float x, float y, float done,
                      const std::function<float(int, int)>& order, float alpha, bool mirrored,
                      const Color* plain) const {
    for (int j = 0; j < p.h; j++)
        for (int i = 0; i < p.w; i++) {
            const char c = p.at(i, j);
            if (c == '.') continue;
            const int a = mirrored ? p.w - 1 - i : i;
            const float X = x + float(a) * g, Y = y + float(j) * g;
            if (order(i, j) < done) {
                const auto it = thread.find(c);
                const Color col = it == thread.end() ? RED : it->second;
                u.stitch(X, Y, g, col.scale(.93f + .14f * spread(a, j)).withA(int(255 * alpha)), .19f);
            } else if (plain) u.stitch(X, Y, g, plain->withA(int(255 * alpha)), .19f);
            else if (c == 'n' || c == 'r' || p.at(i - 1, j) == '.' || p.at(i + 1, j) == '.' || p.at(i, j - 1) == '.' ||
                     p.at(i, j + 1) == '.')
                u.stitch(X, Y, g, PENCIL.withA(int(225 * alpha)), .06f);
        }
}

void StartScreen::table(Ui& u) const {
    u.shown = arms;
    u.cloth(0, 0, W, H, g, FLAX, true);
    const auto b = art.find("border"), k = art.find("corner");
    const int N = int(W / g), M = int(H / g);
    const int gap = std::min(3, int(top / g) - 13);  // from the edge of the window to the border
    const bool room[2] = {gap > 0, float(N) >= 2 * (WIDE + EDGE) + APART + 4};  // above and below, at the sides
    if (b != art.end() && k != art.end() && b->second.w && (room[0] || room[1])) {
        const Pattern &p = b->second, &star = k->second;
        const float ox = std::floor((W - float(N) * g) / 2), oy = std::floor((H - float(M) * g) / 2);
        Pattern side, back, down;  // the same border for the other sides
        side.w = p.h, side.h = p.w;
        for (int j = 0; j < side.h; j++) {
            side.row.push_back(std::string(size_t(side.w), '.'));
            for (int i = 0; i < side.w; i++) side.row.back()[size_t(i)] = p.at(j, i);
        }
        down = p;
        std::reverse(down.row.begin(), down.row.end());
        const auto all = [](int, int) { return 0.f; };
        for (int way = 0; way < 2; way++) {
            if (!room[way]) continue;
            const int length = way ? M : N, n = (length - 40) / p.w, from = (length - n * p.w) / 2;
            for (int i = 0; i < n; i++) {
                const float s = float(from + i * p.w) * g;
                if (way) {
                    sew(u, side, ox + 3 * g, oy + s, 1, all);
                    sew(u, side, ox + float(N - 3 - p.h) * g, oy + s, 1, all, 1, true);
                } else {
                    sew(u, p, ox + s, oy + float(gap) * g, 1, all);
                    sew(u, down, ox + s, oy + float(M - gap - p.h) * g, 1, all);
                }
            }
        }
        for (int x : {3, N - 3 - star.w})
            for (int y : {room[0] ? gap : 3, M - (room[0] ? gap : 3) - star.h})
                sew(u, star, ox + float(x) * g, oy + float(y) * g, 1, all);
    }
    if (arms) {
        const float h = ARMS * g, w = h * armsWide;
        u.picture(std::round((W - w) / 2), top, w, h, 1);
    }
}

// White linen with an edge of crochet; `lift` raises it from the table.
void StartScreen::kerchief(Ui& u, const Box& b, float up, float done, float alpha) const {
    const auto A = [&](Color c, float a) { return c.withA(int(255 * a * alpha)); };
    const float x = b.x, y = b.y - up * .8f * g, w = b.w, h = b.h;
    u.shade(x - g, y + (1 + 1.4f * up) * g, w + 2 * g, h + g, (2.2f + 2.6f * up) * g, A(Color(40, 28, 16), .42f));
    const int n = std::max(1, int(std::round(w / (4 * g)))), m = std::max(1, int(std::round(h / (4 * g))));
    std::vector<vec2> p;
    for (int i = 0; i < n; i++)
        for (float e : {0.f, h}) p.push_back({x + w * (float(i) + .5f) / float(n), y + e});
    for (int i = 0; i < m; i++)
        for (float e : {0.f, w}) p.push_back({x + e, y + h * (float(i) + .5f) / float(m)});
    for (float e : {0.f, w})
        for (float o : {0.f, h}) p.push_back({x + e, y + o});
    const auto dot = [&](vec2 c, float r, Color k) { u.box(c.x - r, c.y - r, 2 * r, 2 * r, r, k); };
    for (vec2 c : p) dot(c, 1.95f * g, A(LINEN, 1));
    for (vec2 c : p) dot(c, 1.42f * g, A(Color(150, 130, 100), .62f));
    for (vec2 c : p) dot(c, .98f * g, A(LINEN, 1)), dot(c, .5f * g, A(Color(150, 130, 100), .62f));
    u.cloth(x, y, w, h, g, A(LINEN, 1));
    const int N = int(std::round(w / g)), M = int(std::round(h / g));  // the hem
    const auto thr = thread.find('r');
    const Color red = thr == thread.end() ? RED : thr->second;
    const int round_ = 2 * (N - 7 + M - 7);
    for (int i = 0; i < round_; i++) {
        int X, Y, k = i;
        if (k < N - 7) X = 3 + k, Y = 3;
        else if ((k -= N - 7) < M - 7) X = N - 4, Y = 3 + k;
        else if ((k -= M - 7) < N - 7) X = N - 4 - k, Y = M - 4;
        else X = 3, Y = M - 4 - (k - (N - 7));
        const bool is = float(i) / float(round_) < done;
        u.stitch(x + float(X) * w / float(N), y + float(Y) * h / float(M), g,
                 is ? A(red.scale(.93f + .14f * spread(X, Y)), 1) : A(PENCIL, .88f), is ? .19f : .06f);
    }
}

void StartScreen::choice(Ui& u, float w, float h, float scale, double now) {
    place(w, h, scale);
    const float dt = seen < 0 ? 0 : float(std::min(.1, now - seen));
    seen = now;
    table(u);
    const Color navy = Color::hex(0x263A6E);
    const char* name[] = {"English", "Português"};
    for (int l = 0; l < 2; l++) {
        const bool on = l == marked;
        sewn[l] = clampv(sewn[l] + (on ? dt / .6f : -dt / .3f), 0.f, 1.f);
        lift[l] = lerp(lift[l], on ? 1.f : 0.f, 1 - std::exp(-12 * dt));
        const Box b = card(l);
        const float y = b.y - lift[l] * .8f * g;
        kerchief(u, b, lift[l], ease(sewn[l]), 1);
        // the dove beats its wings while its handkerchief is marked; the two look at each other
        const bool up = on && std::fmod(now, 1.) < .58;
        const auto bird = art.find(up ? "dove up" : "dove down"), word = art.find(name[l]);
        if (bird != art.end()) {
            const Pattern& p = bird->second;
            const float x = b.x + std::floor((WIDE - float(p.w)) / 2 + (l ? -1.f : 1.f)) * g;
            sew(
                u, p, x, y + 5 * g, sewn[l] * 1.25f,
                [&](int i, int j) { return .95f * (1 - float(i) / float(p.w)) + .2f * spread(i, j) + .05f; }, 1, !l);
        }
        if (word != art.end()) {
            const Pattern& p = word->second;
            sew(
                u, p, b.x + std::floor((WIDE - float(p.w)) / 2) * g, y + 44 * g, sewn[l] * 1.25f,
                [&](int i, int j) { return .95f * float(i) / float(p.w) + .2f * spread(i, j) + .05f; }, 1, false,
                &navy);
        }
    }
    const std::string ask = "Escolha o idioma  ·  Choose a language";
    const float s = std::max(3.4f * g, 13 * S);
    u.text((W - font->width(ask, s, 1)) / 2, card(0).y + (HIGH + 6) * g + s, s, ask, INK, 0, 1);
}

void StartScreen::needle(Ui& u, vec2 tip, double now, float alpha) const {
    const float push = float(std::sin(now * 7)), a = -.62f + .07f * push, l = 13 * g;
    const vec2 d(std::cos(a), std::sin(a)), from = tip - d * ((.4f + .9f * push) * g), to = from + d * l, n = perpL(d),
                                            eye = to - d * (1.1f * g), below(.3f * g, .6f * g);
    const auto fade = [&](Color c, float a) { return c.withA(int(255 * a * alpha)); };
    const auto green = thread.find('g');
    const Color c = green == thread.end() ? Color(46, 122, 62) : green->second;
    std::vector<vec2> q;  // the thread hangs from the eye back to the last stitch
    for (int k = 0; k <= 20; k++) {
        const float t = float(k) / 20, s = 1 - t;
        q.push_back(eye * (s * s) + (tip + vec2(4 * g, 10 * g)) * (2 * s * t) + tip * (t * t));
    }
    for (int pass = 0; pass < 2; pass++)
        for (size_t k = 1; k < q.size(); k++)
            if (pass) u.strand(q[k - 1], q[k], .42f * g, fade(c.scale(k % 2 ? .95f : .8f), 1));
            else u.strand(q[k - 1] + below * .6f, q[k] + below * .6f, .4f * g, fade(INK, .13f));
    u.strand(from + below, to + below, .7f * g, fade(INK, .24f));
    for (int k = 0; k < 12; k++) {  // thicker towards the eye
        const float t = float(k) / 12, w = lerp(.22f, .84f, std::min(1.f, t * 1.8f)) * g;
        u.strand(from + d * (l * t), from + d * (l * (t + 1 / 12.f)), w, fade(Color(112, 116, 122), 1));
    }
    u.strand(from + d * (2 * g) - n * (.12f * g), to - d * (.4f * g) - n * (.12f * g), .26f * g,
             fade(Color(232, 235, 238), 1));
    u.strand(eye - d * (.5f * g), eye + d * (.5f * g), .34f * g, fade(Color(58, 52, 48), 1));
}

void StartScreen::loading(Ui& u, float w, float h, float scale, const char* stage, float done, float left, double now) {
    place(w, h, scale);
    if (since < 0) since = before = now;
    bar = std::max(bar, lerp(bar, done, 1 - std::exp(-3.5f * float(now - before))));  // follows gently
    before = now;
    table(u);
    // the handkerchief of the chosen language opens out into the sheet, the other one goes
    const float t = float(now - leftAt) / UNFOLD, k = ease(t), show = clampv(t * 2 - 1, 0.f, 1.f);
    const int l = lang == Lang::Portuguese;
    const Box big{std::round(W / 2 - SHEET / 2 * g), top + (ARMS + UNDER) * g, SHEET * g, sheet * g};
    Box b = big;
    if (k < 1) {
        const Box c = card(l);
        kerchief(u, card(!l), 0, 0, 1 - clampv(t * 1.8f, 0.f, 1.f));
        b = {lerp(c.x, big.x, k), lerp(c.y, big.y, k), lerp(c.w, big.w, k), lerp(c.h, big.h, k)};
    }
    kerchief(u, b, 1 - .6f * k, 1, 1);
    if (show <= 0) return;
    const float x = big.x + (SHEET - VINE) / 2 * g, y = big.y;
    const auto fade = [&](Color c, float a) { return c.withA(int(255 * a * show)); };
    const float small = std::max(3.2f * g, 12.5f * S);
    u.text(x, y + 10 * g, small, stage, fade(DIM, 1), 0, 1);
    const auto vine = art.find("vine");
    if (vine != art.end() && vine->second.w) {
        const Pattern& p = vine->second;
        for (int n = 0; n * p.w < int(VINE); n++)
            sew(
                u, p, x + float(n * p.w) * g, y + 13 * g, bar * VINE - float(n * p.w),
                [](int i, int j) { return float(i) + 2.2f * spread(i, j) - 1; }, show);
        const float at = clampv(bar * VINE, 1.f, VINE - 1);
        needle(u, vec2(x + at * g, y + (13 + 8 + 1.7f * std::sin(2 * PI * at / float(p.w))) * g), now, show);
    }

    if (facts.empty()) return;
    if (!leaving && now - since > readingTime(facts[fact].text[l]) && left > 4) {
        leaving = true;
        since = now;
    } else if (leaving && now - since > OUT) {
        leaving = false;
        since = now;
        fact = (fact + 1) % facts.size();
        lines.clear();
    }
    if (lines.empty()) lines = font->lines(facts[fact].text[l], size, VINE * g, 1);
    const float s = float(now - since), a = clampv(leaving ? 1 - s / OUT : s / IN, 0.f, 1.f), first = y + 31 * g + size;
    u.text(x, first, size, facts[fact].when[l], fade(RED, a));
    for (size_t i = 0; i < lines.size(); i++)
        u.text(x, first + size * LEAD * float(i + 1), size, lines[i], fade(INK, a), 0, 1);
}

}  // namespace vv
