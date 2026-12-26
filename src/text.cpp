#include "text.h"

#include "terrain.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
namespace vv {
bool Text::init() {
    const int W = 1024, H = 1024;
    std::vector<uint8_t> px(W * H, 0);
    int x = 1, y = 1, row = 0;
    const float S = 40;
    const char* files[2] = {"fonts/Inter-SemiBold-latin.ttf", "fonts/Inter-Medium-latin.ttf"};
    for (int f = 0; f < 2; f++) {
        bool ok;
        std::string d = readFile(findData(files[f]), &ok);
        if (!ok) return false;
        stbtt_fontinfo fi;
        if (!stbtt_InitFont(&fi, (const unsigned char*)d.data(),
                            stbtt_GetFontOffsetForIndex((const unsigned char*)d.data(), 0)))
            return false;
        float sc = stbtt_ScaleForPixelHeight(&fi, S);
        std::vector<int> cps;
        for (int c = 32; c < 127; c++) cps.push_back(c);
        for (int c = 160; c < 256; c++) cps.push_back(c);
        for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x2190, 0x2191, 0x2192, 0x2193,
                      0x2197, 0x2212})
            cps.push_back(c);
        for (int c : cps) {
            Glyph k;
            int adv, lsb;
            stbtt_GetCodepointHMetrics(&fi, c, &adv, &lsb);
            k.adv = adv * sc / S;
            int w = 0, h = 0, ox = 0, oy = 0;
            unsigned char* b = stbtt_GetCodepointSDF(&fi, sc, c, 6, 128, 128 / 6.f, &w, &h, &ox, &oy);
            if (b) {
                if (x + w + 1 > W) {
                    x = 1;
                    y += row + 1;
                    row = 0;
                }
                if (y + h + 1 > H) return false;
                for (int j = 0; j < h; j++) std::memcpy(&px[size_t((y + j) * W + x)], b + j * w, size_t(w));
                k.u0 = float(x) / W;
                k.v0 = float(y) / H;
                k.u1 = float(x + w) / W;
                k.v1 = float(y + h) / H;
                k.x = ox / S;
                k.y = oy / S;
                k.w = w / S;
                k.h = h / S;
                x += w + 1;
                row = std::max(row, h);
                stbtt_FreeSDF(b, nullptr);
            }
            g[f][uint32_t(c)] = k;
        }
    }
    glGenTextures(1, &atlas);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, W, H, 0, GL_RED, GL_UNSIGNED_BYTE, px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}
float Text::width(const std::string& s, float size, int f) const {
    float w = 0;
    glyphs(s, f, [&](const Glyph& g, float pen) { w = pen + g.adv; });
    return w * size;
}
std::vector<std::string> Text::lines(const std::string& s, float size, float room, int f) const {
    std::vector<std::string> out;
    std::string line;
    for (size_t i = 0; i < s.size();) {
        const size_t end = std::min(s.find(' ', i), s.size());
        const std::string word = s.substr(i, end - i), longer = line.empty() ? word : line + ' ' + word;
        if (!line.empty() && width(longer, size, f) > room) {
            out.push_back(line);
            line = word;
        } else line = longer;
        i = end + 1;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}
void Ui::quad(const vec2 p[4], const vec2 t[4], Color c, float a, float b, float d, float e) {
    static const int o[6] = {0, 1, 2, 0, 2, 3};
    for (int i : o) v.push_back({p[i].x, p[i].y, t[i].x, t[i].y, c, {a, b, d, e}});
}
void Ui::box(float x, float y, float w, float h, float r, Color c) {
    vec2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, t[4] = {{0, 0}, {w, 0}, {w, h}, {0, h}};
    quad(p, t, c, 0, w, h, r);
}
void Ui::text(float x, float y, float size, const std::string& s, Color c, float outline, int f) {
    font->glyphs(s, f, [&](const Glyph& g, float pen) {
        if (g.w <= 0) return;
        float a = x + (pen + g.x) * size, b = y + g.y * size, w = g.w * size, h = g.h * size;
        vec2 p[4] = {{a, b}, {a + w, b}, {a + w, b + h}, {a, b + h}},
             t[4] = {{g.u0, g.v0}, {g.u1, g.v0}, {g.u1, g.v1}, {g.u0, g.v1}};
        quad(p, t, c, 1, outline, 0, 0);
    });
}
void Ui::ring(float x, float y, float r, float th, Color c) {
    float q = r + 2;
    vec2 p[4] = {{x - q, y - q}, {x + q, y - q}, {x + q, y + q}, {x - q, y + q}},
         t[4] = {{-q, -q}, {q, -q}, {q, q}, {-q, q}};
    quad(p, t, c, 3, r, r - th, 0);
}
void Ui::line(vec2 a, vec2 b, float w, Color c) {
    vec2 d = normalize(b - a), n = perpL(d) * (w / 2);
    vec2 p[4] = {a - n, b - n, b + n, a + n}, t[4] = {{5, 5}, {5, 5}, {5, 5}, {5, 5}};
    quad(p, t, c, 0, 10, 10, 0);
}
void Ui::picture(float x, float y, float w, float h, float alpha) {
    vec2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, t[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    quad(p, t, Color(255, 255, 255, int(255 * alpha)), 4, 0, 0, 0);
}
void Ui::stitch(float x, float y, float g, Color c, float thread) {
    const float a = -.2f, b = 1.25f;  // the ends of the threads and the shadow go a little further
    vec2 p[4] = {{x + a * g, y + a * g}, {x + b * g, y + a * g}, {x + b * g, y + b * g}, {x + a * g, y + b * g}},
         t[4] = {{a, a}, {b, a}, {b, b}, {a, b}};
    quad(p, t, c, 5, g, thread, 0);
}
void Ui::cloth(float x, float y, float w, float h, float g, Color c, bool lamp) {
    vec2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, t[4] = {{0, 0}, {w, 0}, {w, h}, {0, h}};
    quad(p, t, c, 6, g, lamp ? w : 0, h);
}
void Ui::strand(vec2 a, vec2 b, float w, Color c) {
    const float l = length(b - a) + w, r = w / 2, e = 1;  // with a dot more on each side for a soft edge
    const vec2 d = length(b - a) > 1e-4f ? normalize(b - a) : vec2(1, 0), n = perpL(d);
    const vec2 o = a - d * r - n * r;
    auto at = [&](float u, float v) { return o + d * u + n * v; };
    vec2 p[4] = {at(-e, -e), at(l + e, -e), at(l + e, w + e), at(-e, w + e)},
         t[4] = {{-e, -e}, {l + e, -e}, {l + e, w + e}, {-e, w + e}};
    quad(p, t, c, 0, l, w, r);
}
void Ui::shade(float x, float y, float w, float h, float soft, Color c) {
    const float a = w / 2 + soft, b = h / 2 + soft;
    const vec2 m(x + w / 2, y + h / 2);
    vec2 t[4] = {{-a, -b}, {a, -b}, {a, b}, {-a, b}}, p[4];
    for (int i = 0; i < 4; i++) p[i] = m + t[i];
    quad(p, t, c, 7, w / 2, h / 2, soft);
}
void Ui::minimap(float cx, float cy, float r, vec2 c, float m, float head, float H) {
    vec2 p[4] = {{cx - r, cy - r}, {cx + r, cy - r}, {cx + r, cy + r}, {cx - r, cy + r}}, t[4];
    float s = std::sin(head), k = std::cos(head);
    whole = std::max(std::fabs(c.x), std::fabs(c.y)) + m > TOWN_HALF - 2;
    const float half = whole ? WIDE_HALF : TOWN_HALF;
    for (int i = 0; i < 4; i++) {
        float x = (p[i].x - cx) / r * m, y = -(p[i].y - cy) / r * m;
        vec2 q = c + vec2(x * k + y * s, -x * s + y * k);
        t[i] = {(q.x / half + 1) / 2, (q.y / half + 1) / 2};
    }
    quad(p, t, Color(255, 255, 255), 2, cx, H - cy, r);
}

std::vector<Letter> letterShapes(const std::string& s, const std::string& font) {
    std::vector<Letter> out;
    bool ok;
    const std::string d = readFile(findData("fonts/" + font), &ok);
    stbtt_fontinfo fi;
    if (!ok || !stbtt_InitFont(&fi, (const unsigned char*)d.data(), 0)) return out;
    int x0, y0, x1, y1;
    stbtt_GetCodepointBox(&fi, 'V', &x0, &y0, &x1, &y1);
    const float k = 1.f / float(y1);
    float pen = 0;
    for (size_t i = 0; i < s.size();) {
        const unsigned c = (unsigned char)s[i];
        int code = int(c);
        if (c >= 0xC0 && i + 1 < s.size()) code = int((c & 31) << 6 | ((unsigned char)s[i + 1] & 63)), i++;
        i++;
        stbtt_vertex* v = nullptr;
        const int n = stbtt_GetCodepointShape(&fi, code, &v);
        Paths all;
        Ring r;
        auto close = [&] {
            if (r.size() > 2) all.push_back(toPath(r));
            r.clear();
        };
        for (int j = 0; j < n; j++) {
            const vec2 p(pen + float(v[j].x) * k, float(v[j].y) * k);
            if (v[j].type == STBTT_vmove) close();
            if (v[j].type == STBTT_vcurve && !r.empty()) {
                const vec2 a = r.back(), q(pen + float(v[j].cx) * k, float(v[j].cy) * k);
                for (int t = 1; t < 5; t++) {
                    const float u = float(t) / 5;
                    r.push_back(mix(mix(a, q, u), mix(q, p, u), u));
                }
            }
            r.push_back(p);
        }
        close();
        stbtt_FreeShape(&fi, v);
        int adv, lsb;
        stbtt_GetCodepointHMetrics(&fi, code, &adv, &lsb);
        Letter l;
        if (!all.empty()) l.shape = toPolys(all);
        l.from = pen;
        pen += float(adv) * k;
        l.to = pen;
        out.push_back(std::move(l));
    }
    return out;
}
}  // namespace vv
