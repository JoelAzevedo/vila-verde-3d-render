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
    void prepare(vec2 p, float reach);  // looks at some more ground around here, so that later searches need not
    const Crossing* crossing(vec2 p, float margin) const;  // the zebra crossing at a place

private:
    static constexpr int T = 64, SIDE = 4096 / T,
                         W = 640;  // cells of a square that is worked out in one go; of a search
    struct Square {
        std::array<uint8_t, size_t(T) * T> effort;
        std::array<int16_t, size_t(T) * T> height;  // in units of 2 cm
    };
    const World* world = nullptr;
    mutable std::vector<std::unique_ptr<Square>> squares;
    std::vector<float> cost, guess;
    std::vector<uint8_t> from;
    std::vector<uint32_t> seen;
    uint32_t round = 0, liking = 0;
    std::vector<std::pair<float, int>> open;  // of the search that goes on: what comes next, the best on top
    int oi = 0, oj = 0, bi = 0, bj = 0, left = 0;
    void put(int i, int j, float c, uint8_t way);
    mutable std::unique_ptr<Square> part;  // a square that is being worked out
    mutable int partAt = -1, partRow = 0;
    uint8_t cell(int i, int j, int* height = nullptr) const;
    void work(int i, int j, int rows = T) const;
    float along(vec2 a, vec2 b) const;  // effort of the straight way, negative when it is blocked
};

}  // namespace vv
