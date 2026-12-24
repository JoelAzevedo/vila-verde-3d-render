// The screens before the town is there: first the choice of a language, then the progress, with a piece of local
// history to read meanwhile. They look like needlework, for Vila Verde is known for its lovers' handkerchiefs: the arms
// of the village on a cloth of flax, a handkerchief for each language with a dove that brings a letter, and a vine that
// is stitched while the town is being built. The patterns are in data/embroidery.json; the page of the browser version
// draws the same by itself (web/index.html).
#pragma once
#include "text.h"

namespace vv {

struct Fact {
    std::string when[2], text[2];  // in English and in Portuguese
};
std::vector<Fact> readHistory();  // data/history.json

struct Pattern {  // rows of stitches; a dot is bare cloth, a letter the colour of a thread
    int w = 0, h = 0;
    std::vector<std::string> row;
    char at(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? '.' : row[size_t(y)][size_t(x)]; }
};

class StartScreen {
public:
    bool choosing = false;
    int marked = 0;  // the language that Enter takes: 0 for English, 1 for Portuguese

    void open(const Text& t, uint64_t seed);  // the seed picks the fact that comes first
    void close();                             // the pictures are not needed any more
    void chosen(double now) { leftAt = now; }
    int under(vec2 mouse) const;  // the language whose handkerchief is there, or -1
    void choice(Ui& u, float w, float h, float scale, double now);
    // done: 0 to 1; left: seconds that the rest may take; now: seconds on any clock
    void loading(Ui& u, float w, float h, float scale, const char* stage, float done, float left, double now);

private:
    struct Box {
        float x = 0, y = 0, w = 0, h = 0;
    };
    void place(float w, float h, float scale);
    void table(Ui& u) const;  // the cloth of flax, its border and the arms
    void kerchief(Ui& u, const Box& b, float lift, float sewn, float alpha) const;
    // How far a pattern is stitched: before(x, y) from 0 to 1, against `sewn`. What is not yet done shows as thin
    // lines.
    void sew(Ui& u, const Pattern& p, float x, float y, float sewn, const std::function<float(int, int)>& order,
             float alpha = 1, bool mirrored = false, const Color* plain = nullptr) const;
    Box card(int language) const;
    void needle(Ui& u, vec2 tip, double now, float alpha) const;

    const Text* font = nullptr;
    std::map<std::string, Pattern> art;
    std::map<char, Color> thread;
    GLuint arms = 0;
    float armsWide = 1;                           // its width, when it is 1 high
    float S = 0, W = 0, H = 0, g = 6, size = 20;  // the window, a stitch and the letters, in dots
    float top = 0;                                // where the arms begin
    float sheet = 60;                             // height of the handkerchief with the facts, in stitches
    float sewn[2] = {0, 0}, lift[2] = {0, 0};     // of the two languages
    double leftAt = -1e9, seen = -1;              // when the language was chosen, when the last picture was drawn
    float bar = 0;
    std::vector<Fact> facts;
    std::vector<std::string> lines;  // the fact on the screen, broken to the width of the column
    size_t fact = 0;
    bool leaving = false;           // it fades out, to make room for the next one
    double since = -1, before = 0;  // when it came or began to leave; time of the last picture
};

}  // namespace vv
