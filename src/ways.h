// Where people walk: the town in cells of half a metre, each with the effort of a step there, and the search for the
// easiest way between two places.
#pragma once
#include "world.h"

namespace vv {

class Ways {
public:
    void build(const World& w);
    float effort(vec2 p) const;  // for a metre: 1 on a pavement, more on roads and lawns, 0 where nobody can go
    // The corners of a way from a to b. With another `taste` somebody else prefers a slightly different one.
    bool find(vec2 a, vec2 b, uint32_t taste, std::vector<vec2>& out);
    // The same a little at a time, so that no picture has to wait for it: `search` looks at so many cells and tells 0
    // while it goes on, 1 when there is a way, -1 when there is none.
    bool begin(vec2 a, vec2 b, uint32_t taste);
    int search(int cells);
    void result(std::vector<vec2>& out) const;
    // The ground is looked at in squares of 32 m by somebody who has time. A search takes those that are missing for
    // closed, unless everything is to happen `atOnce`.
    Chore next(vec2 p, float reach);
    void collect();
    bool atOnce = false;
    const Crossing* crossing(vec2 p, float margin) const;  // the zebra crossing at a place
    mutable bool beyond = false;                           // the last search came to such a one

private:
    // Cells of a square that is worked out in one go, squares across the model, cells of a search.
    static constexpr int T = 64, SIDE = 176, W = 640;
    struct Square {
        std::array<uint8_t, size_t(T) * T> effort;
        std::array<int16_t, size_t(T) * T> height;  // in units of 2 cm
    };
    static vec2 centre(int i, int j);  // of a cell
    static int ix(float v);
    const World* world = nullptr;
    mutable std::vector<std::unique_ptr<Square>> squares;
    std::vector<float> cost, guess;
    std::vector<uint8_t> from;
    std::vector<uint32_t> seen;
    uint32_t round = 0, liking = 0;
    std::vector<std::pair<float, int>> open;  // of the search that goes on: what comes next, the best on top
    int oi = 0, oj = 0, bi = 0, bj = 0, left = 0;
    void put(int i, int j, float c, uint8_t way);
    uint8_t cell(int i, int j, int* height = nullptr) const;
    void look(Square& q, int i, int j, int from, int to) const;  // some rows of a square
    bool known(int i, int j) const;  // what stands in the way in a square has been worked out
    std::vector<uint8_t> asked;
    Tray<std::pair<int, std::unique_ptr<Square>>> tray;
    int made = 0;
    float along(vec2 a, vec2 b) const;  // effort of the straight way, negative when it is blocked
};

}  // namespace vv
