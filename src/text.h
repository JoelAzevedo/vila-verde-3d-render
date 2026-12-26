// Signed-distance-field text and flat interface drawing.
#pragma once
#include "core.h"
#include "gl.h"
#include "poly.h"
namespace vv {
struct Glyph {
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0, x = 0, y = 0, w = 0, h = 0, adv = 0;
};
struct UiVertex {
    float x, y, u, v;
    Color c;
    float k[4];
};
class Text {
public:
    bool init();  // builds the glyph atlas from data/fonts
    float width(const std::string& s, float size, int font = 0) const;
    std::vector<std::string> lines(const std::string& s, float size, float room,
                                   int font = 0) const;  // broken at spaces
    template <class F>
    void glyphs(const std::string& s, int font, F f) const;  // f(glyph, pen) in units of the font size
    GLuint atlas = 0;

private:
    std::map<uint32_t, Glyph> g[2];
};
// The outlines of a line of text, one letter after the other, for signs made of steel or stone. Capitals are 1 high;
// `from` and `to` tell where each letter begins and ends.
struct Letter {
    std::vector<Poly> shape;
    float from = 0, to = 0;
};
std::vector<Letter> letterShapes(const std::string& s, const std::string& font);

template <class F>
void Text::glyphs(const std::string& s, int font, F f) const {
    float pen = 0;
    for (size_t i = 0; i < s.size();) {
        unsigned c = (unsigned char)s[i];
        int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        unsigned v = n == 1 ? c : n == 2 ? c & 31 : n == 3 ? c & 15 : c & 7;
        for (int k = 1; k < n && i + size_t(k) < s.size(); k++) v = v << 6 | ((unsigned char)s[i + size_t(k)] & 63);
        i += size_t(n);
        auto it = g[font].find(v);
        if (it == g[font].end()) it = g[font].find('?');
        if (it == g[font].end()) continue;
        f(it->second, pen);
        pen += it->second.adv;
    }
}
class Ui {  // pixel coordinates, origin top left
public:
    std::vector<UiVertex> v;
    const Text* font = nullptr;
    void box(float x, float y, float w, float h, float r, Color c);
    void text(float x, float y, float size, const std::string& s, Color c, float outline = 0,
              int f = 0);  // y = baseline
    void ring(float x, float y, float r, float thick, Color c);
    void line(vec2 a, vec2 b, float w, Color c);
    void minimap(float cx, float cy, float r, vec2 centre, float metres, float heading, float screenH);
    // Needlework, see start.cpp. g is the size of a stitch in dots.
    bool whole = false;  // the small map shows more than the town: it needs the one of the whole circle
    GLuint shown = 0;    // the picture that picture() puts down, its colours multiplied by their alpha
    void picture(float x, float y, float w, float h, float alpha);
    void stitch(float x, float y, float g, Color c, float thread);  // a cross in the square that begins at x, y
    void cloth(float x, float y, float w, float h, float g, Color c, bool lamp = false);
    void strand(vec2 a, vec2 b, float w, Color c);                        // a line with round ends
    void shade(float x, float y, float w, float h, float soft, Color c);  // the soft shadow of a box

private:
    void quad(const vec2 p[4], const vec2 t[4], Color c, float a, float b, float d, float e);
};
}  // namespace vv
