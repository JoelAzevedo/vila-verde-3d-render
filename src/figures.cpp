#include "figures.h"

#include "osm.h"

namespace vv {

namespace {
struct Figure {
    struct Point {
        vec3 p, n;
        uint8_t open;
        vec2 at;  // its place in a picture; from 1 to 2 across in the next picture
    };
    bool painted = false;
    std::vector<Point> v[2];  // for close by, and for further off
    std::vector<uint16_t> i[2];
};

std::map<std::string, Figure> readFigures() {
    std::map<std::string, Figure> out;
    bool ok = false;
    const std::string file = findData("figures.bin"), s = file.empty() ? "" : readFile(file, &ok);
    size_t at = 0;
    auto take = [&](void* to, size_t n) {
        if (at + n > s.size()) {
            ok = false;
            return;
        }
        std::memcpy(to, s.data() + at, n);
        at += n;
    };
    char head[4] = {};
    uint32_t count = 0;
    take(head, 4);
    take(&count, 4);
    if (!ok || std::memcmp(head, "VVF2", 4) != 0) return out;
    for (uint32_t k = 0; k < count && ok; k++) {
        char name[17] = {};
        float lo[3] = {}, size[3] = {};
        take(name, 16);
        take(lo, sizeof lo);
        take(size, sizeof size);
        Figure f;
        for (int l = 0; l < 2 && ok; l++) {
            uint32_t n[3] = {};
            take(n, sizeof n);
            const size_t V = n[0], T = n[1], size_ = n[2] ? 14 : 10;
            f.painted = n[2] != 0;
            if (!ok || V > 65535 || at + V * size_ + T * 6 > s.size()) {
                ok = false;
                break;
            }
            const char* p = s.data() + at;
            f.v[l].resize(V);
            for (size_t j = 0; j < V; j++) {
                uint16_t q[3];
                int8_t d[3];
                std::memcpy(q, p + j * 6, 6);
                std::memcpy(d, p + V * 6 + j * 3, 3);
                auto one = [&](int a) { return lo[a] + size[a] * float(q[a]) / 65535; };
                uint16_t uv[2] = {};
                if (f.painted) std::memcpy(uv, p + V * 10 + j * 4, 4);
                f.v[l][j] = {{one(0), one(1), one(2)},
                             vec3(d[0], d[1], d[2]) / 127.f,
                             uint8_t(p[V * 9 + j]),
                             vec2(uv[0], uv[1]) * (2.f / 65535)};
            }
            at += V * size_;
            f.i[l].resize(T * 3);
            take(f.i[l].data(), T * 6);
            for (uint16_t j : f.i[l]) ok = ok && j < V;
        }
        if (ok) out[name] = std::move(f);
    }
    return out;
}
}  // namespace

void meshFigure(Mesh& m, const std::string& name, bool fine, Mat mat, Color c, const std::function<vec3(vec3)>& to,
                const std::function<vec3(vec3)>& turn) {
    static const std::map<std::string, Figure> all = readFigures();
    // heads and hands were worked out by themselves: "suitor.head" and so on
    for (auto it = all.lower_bound(name); it != all.end() && it->first.compare(0, name.size(), name) == 0; ++it) {
        if (it->first.size() > name.size() && it->first[name.size()] != '.') continue;
        const Figure& f = it->second;
        const int l = fine ? 0 : 1;
        const uint32_t k = uint32_t(m.v.size());
        for (auto& v : f.v[l]) {
            const bool next = f.painted && v.at.x >= 1;
            const vec2 at = f.painted ? vec2(v.at.x - (next ? 1.f : 0.f), v.at.y) : vec2(v.p.x, v.p.y);
            m.vert(to(v.p), normalize(turn(v.n)), next ? Mat(mat + 1) : mat, at.x, at.y, c.withA(v.open));
        }
        for (uint16_t j : f.i[l]) m.i.push_back(k + j);
    }
}

}  // namespace vv
