// A small JSON reader, just enough for a GeoJSON collection of building polygons.
#include "footprints.h"
#include <cstdlib>
#include <cstring>

namespace vv {

namespace {

struct Json {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    double number = 0;
    std::string text;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> members;

    const Json& operator[](const char* key) const {
        static const Json none;
        for (auto& m : members)
            if (m.first == key) return m.second;
        return none;
    }
};

struct Reader {
    const char *p, *end;
    bool ok = true;

    void space() {
        while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    }
    bool eat(char c) {
        space();
        if (p < end && *p == c) {
            p++;
            return true;
        }
        return false;
    }
    static void utf8(std::string& s, unsigned c) {
        if (c < 0x80) s += char(c);
        else if (c < 0x800) {
            s += char(0xC0 | c >> 6);
            s += char(0x80 | (c & 63));
        } else {
            s += char(0xE0 | c >> 12);
            s += char(0x80 | (c >> 6 & 63));
            s += char(0x80 | (c & 63));
        }
    }
    std::string string() {
        std::string s;
        if (!eat('"')) {
            ok = false;
            return s;
        }
        while (p < end && *p != '"') {
            if (*p != '\\') {
                s += *p++;
                continue;
            }
            if (++p >= end) break;
            char c = *p++;
            if (c == 'n') s += '\n';
            else if (c == 't') s += '\t';
            else if (c == 'u' && end - p >= 4) {
                utf8(s, unsigned(std::strtoul(std::string(p, 4).c_str(), nullptr, 16)));
                p += 4;
            } else if (c != 'b' && c != 'f' && c != 'r') s += c;
        }
        if (p < end) p++;
        else ok = false;
        return s;
    }
    Json value(int depth = 0) {
        Json v;
        space();
        if (p >= end || depth > 64) {
            ok = false;
            return v;
        }
        if (*p == '{') {
            v.type = Json::Object;
            p++;
            if (eat('}')) return v;
            do {
                std::string key = (space(), string());
                if (!eat(':')) ok = false;
                if (!ok) return v;
                v.members.emplace_back(std::move(key), value(depth + 1));
            } while (ok && eat(','));
            if (!eat('}')) ok = false;
        } else if (*p == '[') {
            v.type = Json::Array;
            p++;
            if (eat(']')) return v;
            do v.items.push_back(value(depth + 1));
            while (ok && eat(','));
            if (!eat(']')) ok = false;
        } else if (*p == '"') {
            v.type = Json::String;
            v.text = string();
        } else if (end - p >= 4 && !std::strncmp(p, "true", 4)) {
            v.type = Json::Bool;
            v.number = 1;
            p += 4;
        } else if (end - p >= 5 && !std::strncmp(p, "false", 5)) {
            v.type = Json::Bool;
            p += 5;
        } else if (end - p >= 4 && !std::strncmp(p, "null", 4)) p += 4;
        else {
            char* stop = nullptr;
            v.type = Json::Number;
            v.number = std::strtod(p, &stop);  // the text is NUL-terminated by std::string
            if (stop == p) ok = false;
            else p = stop;
        }
        return v;
    }
};

}  // namespace

std::vector<Footprint> readFootprints(const std::string& geojson) {
    std::vector<Footprint> out;
    Reader r{geojson.c_str(), geojson.c_str() + geojson.size()};
    Json root = r.value();
    if (!r.ok) return out;
    for (auto& f : root["features"].items) {
        const Json &g = f["geometry"], &q = f["properties"], &c = g["coordinates"];
        if (q["is_underground"].number > 0) continue;
        Footprint b;
        b.height = float(q["height"].number);
        b.floors = int(q["num_floors"].number);
        b.use = q["class"].text;
        b.name = q["names"]["primary"].text;
        for (auto& s : q["sources"].items) b.osm |= s["dataset"].text == "OpenStreetMap";
        auto take = [&](const Json& polygon) {  // outer ring only; courtyards are rare here
            if (polygon.items.empty()) return;
            b.outline.clear();
            for (auto& p : polygon.items[0].items)
                if (p.items.size() > 1) b.outline.emplace_back(p.items[0].number, p.items[1].number);
            if (b.outline.size() > 1 && b.outline.front() == b.outline.back()) b.outline.pop_back();
            if (b.outline.size() > 2) out.push_back(b);
        };
        if (g["type"].text == "Polygon") take(c);
        else if (g["type"].text == "MultiPolygon")
            for (auto& p : c.items) take(p);
    }
    return out;
}

}  // namespace vv
