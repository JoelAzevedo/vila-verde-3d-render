#include "people.h"

#include "osm.h"

namespace vv {

bool People::load(std::string& err) {
    bool ok = false;
    const std::string file = findData("people.bin"), s = file.empty() ? "" : readFile(file, &ok);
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
    uint32_t n[4] = {};
    take(head, 4);
    take(n, sizeof n);
    if (!ok || std::memcmp(head, "VVP1", 4) != 0 || n[0] != uint32_t(PEOPLE_BODIES) || n[1] != uint32_t(FIGURES) ||
        n[2] != uint32_t(PEOPLE_BONES) || n[3] != uint32_t(MOVES)) {
        err = "data/people.bin is missing or damaged";
        return false;
    }
    const size_t bones = size_t(MOVES) * PEOPLE_BONES;
    moves.resize(size_t(PEOPLE_BODIES) * bones * 12);
    std::vector<int16_t> r(bones * 9), t(bones * 3);
    for (size_t b = 0; b < size_t(PEOPLE_BODIES); b++) {
        take(&height[b], 4);
        take(&stride[b], 4);
        take(r.data(), r.size() * 2);
        take(t.data(), t.size() * 2);
        for (size_t k = 0; k < bones; k++)
            for (size_t i = 0; i < 3; i++) {
                float* m = &moves[(b * bones + k) * 12 + i * 4];
                for (size_t j = 0; j < 3; j++) m[j] = float(r[k * 9 + i * 3 + j]) / 32767;
                m[3] = float(t[k * 3 + i]) / 8192;
            }
    }
    figures.resize(FIGURES);
    for (auto& f : figures) {
        uint32_t body = 0;
        take(&body, 4);
        f.body = int(std::min<uint32_t>(body, PEOPLE_BODIES - 1));
        for (int l = 0; l < 3 && ok; l++) {
            uint32_t c[2] = {};
            take(c, sizeof c);
            const size_t V = c[0], T = c[1];
            if (!ok || V > 65535 || at + V * 19 + T * 6 > s.size()) {
                ok = false;
                break;
            }
            f.v[l].resize(V);
            const char* p = s.data() + at;
            for (size_t k = 0; k < V; k++) {
                SkinVertex& o = f.v[l][k];
                std::memcpy(o.p, p + k * 6, 6);
                std::memcpy(o.n, p + V * 6 + k * 3, 3);
                o.region = uint8_t(p[V * 9 + k]);
                o.shade = uint8_t(p[V * 10 + k]);
                o.none = 0;
                std::memcpy(o.bone, p + V * 11 + k * 4, 4);
                std::memcpy(o.weight, p + V * 15 + k * 4, 4);
            }
            at += V * 19;
            f.i[l].resize(T * 3);
            take(f.i[l].data(), T * 6);
        }
    }
    if (!ok) err = "data/people.bin is damaged";
    return ok;
}

}  // namespace vv
