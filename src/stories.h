// The stories of the places: numbered markers in the town, a card that tells what happened there, and where to go next.
// They come from data/stories.json, the most important place first.
#pragma once
#include <utility>

#include "text.h"
#include "world.h"

namespace vv {

class Stories {
public:
    struct Event {
        std::string when[2], text[2];  // in English and in Portuguese
    };
    struct Story {
        std::string name[2], line[2], source[2];
        vec2 at, eye, target;         // the place; where the camera stands and what it looks at
        float up = 3, h = 2, th = 3;  // of the three, above the ground there
        std::vector<Event> events;
        bool read = false, asked = false;
    };
    struct Box {
        float x0, y0, x1, y1;
        bool has(vec2 p) const { return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1; }
    };
    struct View {
        const World& world;
        const Text& font;
        mat4 seen;  // from the town to the picture
        vec3 eye;
        float W, H, S;      // the picture and the size of the interface, in pixels
        float top, bottom;  // between which the card may stand
        float word;         // where the word on what one passes stands
        vec2 mouse;
        float dt;
        bool low;   // near the ground, where one passes by the places
        bool held;  // the mouse belongs to the view, so there is no pointer: a key opens what is beside one
    };
    std::vector<Story> all;

    void load();
    bool reading() const { return card != NONE; }
    bool covers(vec2 p) const { return over(p) >= 0; }
    bool links(vec2 p) const;         // a click there does something
    bool wheel(vec2 p, double turn);  // leafs through the card; false when the mouse is elsewhere
    bool named(vec3 p) const;         // a marker already tells the name of that landmark
    int beside() const;               // the story one is passing, or the closest within 40 m, or -1
    // The card, the list or a word on what one passes; then the markers, where nothing else stands. `used` receives
    // both.
    void panel(Ui& u, const View& v, std::vector<Box>& used);
    void markers(Ui& u, const View& v, std::vector<Box>& used);
    void onMap(Ui& u, vec2 centre, float metres, float heading, float cx, float cy, float r, float S) const;
    // True when the click was for the stories. `go` receives the place to fly to, or -1.
    bool click(vec2 p, int& go);
    void open(int k);
    void list() { show(card == LIST ? NONE : LIST); }
    void close() { show(NONE); }
    int next() const;                                    // the most important one that is still unread, or -1
    std::string spoken() const;                          // what the card says
    bool news() { return std::exchange(fresh, false); }  // a card has just opened

private:
    enum { NONE = -1, LIST = -2 };
    enum What { MARKER, CARD, CLOSE, ALL, OPEN, TURN };
    struct Spot {
        Box b;
        What what;
        int which;
        bool go;  // too far away or hidden: the camera goes there
    };
    std::vector<Spot> spots;  // what was drawn last, the topmost at the end
    int card = NONE, page = 0, pages = 1, passing = -1;
    bool fresh = false;
    float shown = 0, passed = 0;
    vec2 here;

    void show(int what);
    int over(vec2 p) const;
    int closest() const;  // unread
    bool button(Ui& u, const View& v, Box b, What what, int which, bool go = false);
    void disc(Ui& u, const Text& f, float x, float y, float r, int k, float alpha) const;
    void head(Ui& u, const View& v, float x, float y, float w, const std::string& small, bool back);
    void place(Ui& u, const View& v, float x, float y, float w, const char* what, int k);
    void turner(Ui& u, const View& v, float x, float y, float w);
};

}  // namespace vv
