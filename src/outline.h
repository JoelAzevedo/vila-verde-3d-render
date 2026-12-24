// The same obstacles as straight lines. A body that is pushed off lines glides along a wall without the least shake,
// whatever way the wall runs; pushed off the squares of a grid it would jump from one to the next. The lines are traced
// round the cells of a fine grid and know how high things are: one can jump on a bench, and step off a terrace.
#pragma once
#include "poly.h"

namespace vv {

class Outline {
public:
    static constexpr float WALL = 1e9f;   // the top of what nobody gets over
    static constexpr float TALL = 1.78f;  // whatever rises so far above the ground beside it counts as that

    void open(vec2 lo, vec2 hi, float level);  // an empty grid; no ground lies lower than `level`
    // Something stands there: its top above the sea and above the lower ground beside it.
    void mark(vec2 p, float top, float up);
    void mark(vec2 a, vec2 b, float top, float up);
    void ring(const Ring& r);   // something high whose exact outline is known
    void cover(const Poly& p);  // marks do not count here from now on: such an outline takes care of it
    void close();               // makes the lines and gives the grid back
    // Shapes of things that are repeated: the outlines round marks on a small grid.
    static std::vector<Ring> round(const std::vector<vec2>& spots, float cell);

    // Pushes a round body off everything that rises above `over`, and tells which ways it was pushed. False when there
    // is no room for it.
    bool clear(vec2& p, float r, float over, std::vector<vec2>* pushed = nullptr) const;
    bool room(vec2 p, float r, float over) const;
    // The highest top within r that is not above `most`, or -WALL.
    float top(vec2 p, float r, float most) const;

private:
    static constexpr float CELL = .1f, SQUARE = 2, REACH = .4f;  // a body may be .4 m thick
    static constexpr int B = 32;                                 // cells along a block of the grid
    // What a cell holds: its class in the upper two bits, then its top in steps of 2 cm above `level`.
    enum : uint16_t { LOW = 1 << 14, WAIST = 2 << 14, HIGH = 3 << 14, HEIGHT = LOW - 1, COVERED = 0xFFFF };
    using Block = std::array<uint16_t, size_t(B) * B>;
    using Bits = std::vector<std::array<uint32_t, B>>;  // a word for every row of a block
    struct Line {
        vec2 a, b;
        float ya, yb;  // the top at both ends
    };
    struct Low {
        uint32_t k;  // number of the cell
        float y;
    };
    vec2 lo;
    float level = 0;
    int bw = 0, bh = 0, sw = 0, sh = 0;  // blocks and squares of the grid
    std::vector<int> at;                 // the block of a place, -1 for an empty one
    std::vector<Block> blocks;
    std::vector<Line> lines;
    std::vector<uint32_t> from, which;  // the lines near every square of 2 m
    std::vector<Low> lows;              // the places one can stand on, by number
    std::vector<uint8_t> anyLow;        // for every block

    int cell(float v, float o) const { return int(std::floor((v - o) / CELL)); }
    int block(int bi, int bj) const {
        return bi < 0 || bj < 0 || bi >= bw || bj >= bh ? -1 : at[size_t(bj) * size_t(bw) + size_t(bi)];
    }
    uint16_t code(int i, int j) const {
        const int b = i < 0 || j < 0 ? -1 : block(i / B, j / B);
        return b < 0 ? uint16_t(0) : blocks[size_t(b)][size_t(j % B) * B + size_t(i % B)];
    }
    bool on(const Bits& s, int i, int j) const {
        const int b = i < 0 || j < 0 ? -1 : block(i / B, j / B);
        return b >= 0 && s[size_t(b)][size_t(j % B)] >> (i % B) & 1;
    }
    template <class F>
    void eachBlock(F f) const {
        for (int bj = 0; bj < bh; bj++)
            for (int bi = 0; bi < bw; bi++)
                if (const int b = block(bi, bj); b >= 0) f(bi, bj, size_t(b));
    }
    uint16_t value(float top, float up) const;
    void raise(int i, int j, uint16_t v);
    void closeGaps(Bits& s) const;
    void add(const std::vector<vec2>& p, bool closed, float tol, const std::function<float(vec2)>* top);
    void sort();
};

}  // namespace vv
