// The tools at the bottom of the window: a click uses one, and its key does the same. They stay while one walks, when
// the mouse only looks around and just the keys work. In a web page web/index.html shows the same tools.
#pragma once
#include <string>
#include <vector>

#include "text.h"

namespace vv {

class Toolbar {
public:
    enum Tool { NONE = -1, PLACES, STORIES, WALK, HOUR, NAMES, SOURCE, MEASURE, LIMIT, MOUSE };
    struct State {
        bool on[MOUSE + 1] = {};  // which of them are in use
        float hours = 12;
        std::string clock, limit;
        std::vector<std::string> places;  // where one can go, the overview last
        bool held = false;                // the mouse belongs to the view, so there is no pointer
        vec2 mouse;
    };

    void draw(Ui& u, const Text& f, const State& s, float W, float H, float S);
    void hide() { spots.clear(), menu = false, left = right = 0; }

    bool covers(vec2 p) const { return at(p) || inPanel(p); }
    bool links(vec2 p) const { return at(p) != nullptr; }
    // Uses the tool under the mouse; `place` receives the number of the one that was chosen from the list, or -1.
    Tool click(vec2 p, int& place);
    bool grab(vec2 p);           // the button went down on the scale of the hours
    float hourAt(vec2 p) const;  // where the mouse is on it
    bool menu = false;           // the list of places is open

    float left = 0, right = 0, top = 0;  // where the bar is, for what stands beside it and above

private:
    struct Spot {
        float x0, y0, x1, y1;
        Tool what;
        int place;
        bool has(vec2 p) const { return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1; }
    };
    std::vector<Spot> spots, panels;  // what was drawn last
    float scale0 = 0, scale1 = 1;     // the two ends of the hours

    const Spot* at(vec2 p) const;
    bool inPanel(vec2 p) const;
};

}  // namespace vv
