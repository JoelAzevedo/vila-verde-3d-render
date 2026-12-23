#include "geojson.h"
#include <cstdlib>
#include <cstring>

namespace vv {

namespace {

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

const Json& Json::operator[](const char* key) const {
    static const Json none;
    for (auto& m : members)
        if (m.first == key) return m.second;
    return none;
}

bool parseJson(const std::string& text, Json& out) {
    Reader r{text.c_str(), text.c_str() + text.size()};
    out = r.value();
    return r.ok;
}

const std::string& GeoFeature::get(const char* key) const {
    static const std::string none;
    for (auto& p : properties)
        if (p.first == key) return p.second;
    return none;
}
float GeoFeature::num(const char* key, float otherwise) const {
    const std::string& s = get(key);
    return s.empty() ? otherwise : float(std::atof(s.c_str()));
}

std::vector<GeoFeature> readFeatures(const std::string& geojson) {
    std::vector<GeoFeature> out;
    Json root;
    if (!parseJson(geojson, root)) return out;
    for (auto& f : root["features"].items) {
        const Json &g = f["geometry"], &c = g["coordinates"];
        const std::string& type = g["type"].text;
        GeoFeature o;
        for (auto& m : f["properties"].members) {
            const Json& v = m.second;
            char n[32];
            std::snprintf(n, sizeof n, "%g", v.number);
            if (v.type != Json::Null) o.properties.emplace_back(m.first, v.type == Json::String ? v.text : n);
        }
        o.kind = o.get("kind");
        auto line = [&](const Json& a) {
            std::vector<std::pair<double, double>> r;
            for (auto& p : a.items)
                if (p.items.size() > 1) r.emplace_back(p.items[0].number, p.items[1].number);
            return r;
        };
        auto area = [&](const Json& a) {
            o.rings.clear();
            for (auto& q : a.items) {
                o.rings.push_back(line(q));
                auto& r = o.rings.back();
                if (r.size() > 1 && r.front() == r.back()) r.pop_back();
            }
            if (!o.rings.empty() && o.rings[0].size() > 2) out.push_back(o);
        };
        if (type == "Point" && c.items.size() > 1) {
            o.rings = {{{c.items[0].number, c.items[1].number}}};
            out.push_back(o);
        } else if (type == "LineString") {
            o.shape = GeoFeature::Line;
            o.rings = {line(c)};
            if (o.rings[0].size() > 1) out.push_back(o);
        } else if (type == "Polygon" || type == "MultiPolygon") {
            o.shape = GeoFeature::Area;
            if (type == "Polygon") area(c);
            else
                for (auto& p : c.items) area(p);
        }
    }
    return out;
}

}  // namespace vv
