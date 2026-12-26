#include "osm.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#ifndef __EMSCRIPTEN__
#include <atomic>
#include <chrono>
#include <thread>
#endif
#include "stb_image.h"

namespace vv {

void logf(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    std::vprintf(fmt, a);
    va_end(a);
    std::fflush(stdout);
}

#ifndef _WIN32  // see windows.cpp
bool packedFile(const std::string&, std::string*) { return false; }
void useConsole() {}
void complain(const std::string& text) { std::fprintf(stderr, "%s\n", text.c_str()); }
#ifndef __EMSCRIPTEN__
void rest(double seconds) {
    if (seconds > 0) std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
}
#endif
#endif

// Files that end in ".z" were squeezed by tools/pack_data.py for the downloads.
static std::string unpacked(const std::string& path, std::string s, bool* ok) {
    if (path.size() < 2 || path.compare(path.size() - 2, 2, ".z") != 0) return s;
    int n = 0;
    char* p = stbi_zlib_decode_malloc_guesssize(s.data(), int(s.size()), int(s.size()) * 4, &n);
    if (ok && !p) *ok = false;
    s.assign(p ? p : "", p ? size_t(n) : 0);
    std::free(p);
    return s;
}
void parallel(int n, const std::function<void(int)>& f) {
#ifdef __EMSCRIPTEN__
    for (int k = 0; k < n; k++) f(k);
#else
    std::atomic<int> next{0};
    auto work = [&] {
        for (int k = next++; k < n; k = next++) f(k);
    };
    std::vector<std::thread> more;
    for (int t = std::min({n, 12, int(std::thread::hardware_concurrency())}); t > 1; t--) more.emplace_back(work);
    work();
    for (auto& t : more) t.join();
#endif
}

std::string readFile(const std::string& path, bool* ok) {
    if (!path.empty() && path[0] == '>') {
        std::string s;
        const bool got = packedFile(path.substr(1), &s);
        if (ok) *ok = got;
        return unpacked(path, std::move(s), ok);
    }
    std::ifstream f(path, std::ios::binary);
    if (ok) *ok = bool(f);
    if (!f) return {};
    std::stringstream s;
    s << f.rdbuf();
    return unpacked(path, s.str(), ok);
}
std::string findData(const std::string& name) {
    static const char* roots[] = {
        "data/",         "../data/", "../../data/", "/data/",
#ifdef VV_DATA_DIR
        VV_DATA_DIR "/",
#endif
    };
    for (const char* r : roots) {
        std::string p = std::string(r) + name;
        if (std::ifstream(p).good()) return p;
        if (std::ifstream(p + ".z").good()) return p + ".z";
    }
    for (const char* end : {"", ".z"})
        if (packedFile(name + end, nullptr)) return ">" + name + end;
    return {};
}

float Tags::num(const char* k, float def) const {
    const std::string& v = get(k);
    if (v.empty()) return def;
    char* e = nullptr;
    float x = std::strtof(v.c_str(), &e);
    return e == v.c_str() ? def : x;
}

static std::string unescape(const char* a, const char* b) {
    std::string o;
    o.reserve(size_t(b - a));
    while (a < b) {
        if (*a != '&') {
            o += *a++;
            continue;
        }
        const char* s = a + 1;
        const char* e = s;
        while (e < b && *e != ';') e++;
        std::string n(s, e);
        if (n == "amp") o += '&';
        else if (n == "lt") o += '<';
        else if (n == "gt") o += '>';
        else if (n == "quot") o += '"';
        else if (n == "apos") o += '\'';
        else if (!n.empty() && n[0] == '#') {
            unsigned c = unsigned(n.size() > 1 && n[1] == 'x' ? std::strtoul(n.c_str() + 2, nullptr, 16)
                                                              : std::strtoul(n.c_str() + 1, nullptr, 10));
            if (c < 0x80) o += char(c);
            else if (c < 0x800) {
                o += char(0xC0 | c >> 6);
                o += char(0x80 | (c & 63));
            } else {
                o += char(0xE0 | c >> 12);
                o += char(0x80 | (c >> 6 & 63));
                o += char(0x80 | (c & 63));
            }
        }
        a = e < b ? e + 1 : b;
    }
    return o;
}

// A tiny pull parser: walks over elements and hands out attributes. Enough for .osm files.
bool OsmData::parse(const std::string& xml) {
    const char* p = xml.data();
    const char* end = p + xml.size();
    Projection proj;
    OsmNode* node = nullptr;
    int64_t nodeId = 0;
    OsmWay* way = nullptr;
    OsmRelation* rel = nullptr;
    auto attr = [&](const char* s, const char* e, const char* name, std::string& out) {
        size_t n = std::strlen(name);
        for (const char* q = s; q + n + 2 < e; q++)
            if ((q[-1] == ' ' || q[-1] == '\t' || q[-1] == '\n') && !std::memcmp(q, name, n) && q[n] == '=' &&
                (q[n + 1] == '"' || q[n + 1] == '\'')) {
                char quote = q[n + 1];
                const char* v = q + n + 2;
                const char* w = v;
                while (w < e && *w != quote) w++;
                out = unescape(v, w);
                return true;
            }
        return false;
    };
    std::string a, b;
    while (p < end) {
        while (p < end && *p != '<') p++;
        if (p >= end) break;
        const char* s = ++p;
        char quote = 0;
        while (p < end && (quote || *p != '>')) {
            if (quote) {
                if (*p == quote) quote = 0;
            } else if (*p == '"' || *p == '\'') quote = *p;
            p++;
        }
        const char* e = p;
        if (p < end) p++;
        if (*s == '?' || *s == '!') continue;
        bool closing = *s == '/', selfClose = e > s && e[-1] == '/';
        const char* ns = s + (closing ? 1 : 0);
        const char* ne = ns;
        while (ne < e && !std::isspace((unsigned char)*ne) && *ne != '/') ne++;
        std::string name(ns, ne);
        if (closing) {
            if (name == "node") node = nullptr;
            else if (name == "way") way = nullptr;
            else if (name == "relation") rel = nullptr;
            continue;
        }
        if (name == "node") {
            OsmNode n;
            attr(ne, e, "id", a);
            nodeId = std::strtoll(a.c_str(), nullptr, 10);
            if (attr(ne, e, "lat", a)) n.lat = std::strtod(a.c_str(), nullptr);
            if (attr(ne, e, "lon", a)) n.lon = std::strtod(a.c_str(), nullptr);
            n.p = proj.toMap(n.lat, n.lon);
            auto it = nodes.emplace(nodeId, std::move(n)).first;
            node = selfClose ? nullptr : &it->second;
        } else if (name == "way") {
            ways.emplace_back();
            attr(ne, e, "id", a);
            ways.back().id = std::strtoll(a.c_str(), nullptr, 10);
            way = selfClose ? nullptr : &ways.back();
        } else if (name == "relation") {
            relations.emplace_back();
            attr(ne, e, "id", a);
            relations.back().id = std::strtoll(a.c_str(), nullptr, 10);
            rel = selfClose ? nullptr : &relations.back();
        } else if (name == "nd" && way) {
            if (attr(ne, e, "ref", a)) way->refs.push_back(std::strtoll(a.c_str(), nullptr, 10));
        } else if (name == "member" && rel) {
            OsmMember m;
            attr(ne, e, "type", a);
            m.way = a == "way";
            if (attr(ne, e, "ref", b)) m.ref = std::strtoll(b.c_str(), nullptr, 10);
            a.clear();
            attr(ne, e, "role", a);
            m.role = a;
            rel->members.push_back(std::move(m));
        } else if (name == "tag") {
            Tags* t = node ? &node->tags : way ? &way->tags : rel ? &rel->tags : nullptr;
            a.clear();
            b.clear();
            if (t && attr(ne, e, "k", a) && attr(ne, e, "v", b)) t->kv.emplace_back(a, b);
        }
    }
    for (size_t i = 0; i < ways.size(); i++) wayIndex[ways[i].id] = i;
    return !nodes.empty() && !ways.empty();
}

static constexpr double WGS_A = 6378137.0, WGS_F = 1 / 298.257223563;
Projection::Projection() {
    double e2 = WGS_F * (2 - WGS_F), r = 3.14159265358979323846 / 180, s = std::sin(lat0 * r), w = 1 - e2 * s * s;
    kx = r * WGS_A / std::sqrt(w) * std::cos(lat0 * r);
    ky = r * WGS_A * (1 - e2) / std::pow(w, 1.5);
}
double geodesicMetres(double lat1, double lon1, double lat2, double lon2) {
    const double r = 3.14159265358979323846 / 180, b = WGS_A * (1 - WGS_F);
    double U1 = std::atan((1 - WGS_F) * std::tan(lat1 * r)), U2 = std::atan((1 - WGS_F) * std::tan(lat2 * r)),
           L = (lon2 - lon1) * r, lam = L;
    double sU1 = std::sin(U1), cU1 = std::cos(U1), sU2 = std::sin(U2), cU2 = std::cos(U2), ss = 0, cs = 1, sg = 0,
           c2a = 1, c2m = 0;
    for (int i = 0; i < 60; i++) {
        double sl = std::sin(lam), cl = std::cos(lam);
        ss = std::sqrt(std::pow(cU2 * sl, 2) + std::pow(cU1 * sU2 - sU1 * cU2 * cl, 2));
        if (ss == 0) return 0;
        cs = sU1 * sU2 + cU1 * cU2 * cl;
        sg = std::atan2(ss, cs);
        double sa = cU1 * cU2 * sl / ss;
        c2a = 1 - sa * sa;
        c2m = c2a ? cs - 2 * sU1 * sU2 / c2a : 0;
        double C = WGS_F / 16 * c2a * (4 + WGS_F * (4 - 3 * c2a)), prev = lam;
        lam = L + (1 - C) * WGS_F * sa * (sg + C * ss * (c2m + C * cs * (-1 + 2 * c2m * c2m)));
        if (std::fabs(lam - prev) < 1e-12) break;
    }
    double u2 = c2a * (WGS_A * WGS_A - b * b) / (b * b),
           A = 1 + u2 / 16384 * (4096 + u2 * (-768 + u2 * (320 - 175 * u2))),
           B = u2 / 1024 * (256 + u2 * (-128 + u2 * (74 - 47 * u2)));
    double ds =
        B * ss * (c2m + B / 4 * (cs * (-1 + 2 * c2m * c2m) - B / 6 * c2m * (-3 + 4 * ss * ss) * (-3 + 4 * c2m * c2m)));
    return b * A * (sg - ds);
}

}  // namespace vv
