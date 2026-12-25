// House fronts. A front is written down the way a surveyor would note it: storey by storey from the ground up, each
// from left to right as seen from outside. "S3.E.S3|w.F.w" is a ground floor with two shop windows of 3 m and an
// entrance between them, under a floor with a window, a balcony door and a window.
//
// clang-format off
//   w  window             f  door with a rail in the opening  S  shop window to the ground  L  balcony cut into the wall
//   W  wide window        F  door with a balcony of its own   Z  shop window on a low wall  B  balcony in front of it
//   P  very wide window   H  glazed door                      X  closed metal shutter       R  round balcony
//   t  tall old window    D  door                             G  garage                     M  balcony behind glass
//   n  narrow window      E  glazed entrance                  J  metal louvres              V  bay window
//   s  small window       K  patch of another colour          O  round tower of glass       ,  stone pilaster
//   o  round window       C  glass behind level slats         I  glass behind upright slats  A  arched hood of concrete
//   .  some more wall     _2 as much wall as two dots         |  next storey; the last one given repeats
//   ( ) one balcony for all inside
// clang-format on
//
// A number after a letter is its width in metres; <1.3,2.9,.9> gives width, height and height above the floor.
// ' makes the head round, ^ puts a stone cornice over an opening, ~ a stone panel under it, ! a tray of concrete over a
// balcony.
#pragma once
#include "facade.h"

namespace vv {

struct Face {  // what a piece of wall is covered with
    Mat mat = M_PLASTER;
    Color c{240, 238, 232};
    float su = 1, sv = 1;  // makes the pattern smaller
};
struct Look {  // what all the fronts of a house share
    std::vector<float> h;
    std::vector<Face> walls;  // from the ground up; the last goes on
    Face stone{M_GRANITE, {204, 197, 186}, 1, 1}, base{M_GRANITE, {196, 190, 180}, 1, 1}, para, patch, panel, column,
        inside;
    Face band;                                   // the lowest and the highest strip of the upper storeys
    float bandLow = 0, bandTop = 0, louvre = 0;  // ... and how far flat sunshades stand out over the windows
    float trim = 0, baseH = .4f, paraH = 0, depth = 1.2f, over = .35f, wear = .25f, down = .4f, awn = 0, awnD = 1.15f,
          arcade = 0;
    float jetty = 0,
          jettyDrop = .4f;  // the upper storeys stand out over the street, and hang down so far below their floor
    Color jettyC{104, 62, 42};
    std::vector<int> jettied;  // these sides; none: the front only
    int trimTo = 99, courseTo = 99, frame = 0, pane = 0, rail = 0, eave = 0;
    bool quoins = false, course = false, leaves = false, sign = false, panels = false, old = false, raised = false,
         dim = false, hung = false,
         awnFront = false;  // hung: balconies are baskets of bars without a floor of their own
    Color blind{236, 235, 230}, leaf{47, 81, 64}, door{96, 62, 40}, railC{52, 55, 57}, slab{234, 232, 226},
        signC{62, 64, 68}, awnC{230, 224, 208}, louvreC{74, 77, 80}, pipe{160, 164, 166}, eaveC{232, 230, 224};
    std::vector<Color> tints;  // colours of the balcony fronts, floor by floor
    float atticIn = 0, atticH = 0;
    Face attic{M_PLASTER, {232, 230, 224}, 1, 1};
    bool atticFront = false;  // it stands back on the side of the street only
    bool atticBlind = false;  // no windows in it
    float atticSlope = -1;    // how far the tiles before it reach; the rest is a terrace
    const Face& wall(int lv) const { return walls[size_t(std::min(lv, int(walls.size()) - 1))]; }
    float top() const {
        float s = 0;
        for (float x : h) s += x;
        return s;
    }
};
enum Rail { R_BARS = 255, R_LATTICE = 240, R_SCROLLS = 225, R_FLAT = 210, R_TUBES = 195, R_GLASS = 60 };
enum Eave { E_TILES, E_SLAB, E_STONE, E_PARAPET, E_WOOD };

struct Cell {
    char k = '.';
    float w = 0, h = 0, z = 0;
    bool arch = false, crown = false, apron = false, hood = false;
    float u0 = 0, u1 = 0;
};
struct Row {
    std::vector<Cell> c;
    std::vector<std::pair<int, int>> together;  // first and last cell on one balcony
};

// the words of the notation: "tile15 #eceae4" is a face, "S3.E" a pattern
std::vector<std::string> words(const std::string& s, char by);
bool isNumber(const std::string& s, float& v);
bool isColour(const std::string& s, Color& c);
Face faceOf(const std::string& s, Face f = {});

Look lookOf(const Building& b);
// The pattern of one side of a house: from the survey, or one that is usual in the region for its size and age.
std::string sideOf(const World& w, const Building& b, const Look& k, int side);
Row layOut(const std::string& pattern, const Look& k, float storey, float length);
bool homeSign(const World& w, const Building& b, vec2 near, Sign& s);  // where the name of a shop goes
bool homeDoor(const World& w, const Building& b, vec2& p, vec2& out);  // garage, if any (then true), or front door

}  // namespace vv
