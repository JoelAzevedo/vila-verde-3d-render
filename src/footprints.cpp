#include "footprints.h"
#include "geojson.h"

namespace vv {

std::vector<Footprint> readFootprints(const std::string& geojson) {
    std::vector<Footprint> out;
    Json root;
    if (!parseJson(geojson, root)) return out;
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
