// The screen before the town is there: first the choice of a language, then the progress, with a piece of local history
// to read meanwhile. The page of the browser version draws the same by itself (web/index.html).
#pragma once
#include "text.h"

namespace vv {

struct Fact {
    std::string when[2], text[2];  // in English and in Portuguese
};
std::vector<Fact> readHistory();  // data/history.json

class StartScreen {
public:
    bool choosing = false;
    int marked = 0;  // the language that Enter takes: 0 for English, 1 for Portuguese

    void open(const Text& t, uint64_t seed);  // the seed picks the fact that comes first
    int under(vec2 mouse) const;              // the language whose button is there, or -1
    void choice(Ui& u, float w, float h, float scale);
    // done: 0 to 1; left: seconds that the rest may take; now: seconds on any clock
    void loading(Ui& u, float w, float h, float scale, const char* stage, float done, float left, double now);

private:
    void place(float w, float h, float scale);
    const Text* font = nullptr;
    float S = 0, W = 0, H = 0, x = 0, top = 0, width = 0;  // the window and the column in the middle of it, in pixels
    float bar = 0;
    std::vector<Fact> facts;
    std::vector<std::string> lines;  // the fact on the screen, broken to the width of the column
    size_t fact = 0;
    bool leaving = false;           // it fades out, to make room for the next one
    double since = -1, before = 0;  // when it came or began to leave; time of the last picture
};

}  // namespace vv
