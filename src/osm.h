// Reader for plain OpenStreetMap XML (.osm), the format openstreetmap.org exports.
#pragma once
#include "core.h"

namespace vv {

struct Tags {
    std::vector<std::pair<std::string, std::string>> kv;
    const std::string& get(const char* k) const {
        static const std::string none;
        for (auto& t : kv)
            if (t.first == k) return t.second;
        return none;
    }
    bool has(const char* k) const {
        for (auto& t : kv)
            if (t.first == k) return true;
        return false;
    }
    bool is(const char* k, const char* v) const { return get(k) == v; }
    float num(const char* k, float def) const;  // leading number of a value such as "7.5 m"
};
struct OsmNode {
    double lat = 0, lon = 0;
    vec2 p;
    Tags tags;
};
struct OsmWay {
    int64_t id = 0;
    std::vector<int64_t> refs;
    Tags tags;
    bool closed() const { return refs.size() > 3 && refs.front() == refs.back(); }
};
struct OsmMember {
    bool way = false;
    int64_t ref = 0;
    std::string role;
};
struct OsmRelation {
    int64_t id = 0;
    std::vector<OsmMember> members;
    Tags tags;
};

struct OsmData {
    std::unordered_map<int64_t, OsmNode> nodes;
    std::vector<OsmWay> ways;
    std::vector<OsmRelation> relations;
    std::unordered_map<int64_t, size_t> wayIndex;
    bool parse(const std::string& xml);
};

// Local tangent-plane projection on the WGS84 ellipsoid. At the edge of the model, 2.75 km from the library, it is
// within 20 cm of the true distance on the ground.
struct Projection {
    double lat0 = 41.64925280, lon0 = -8.43605065;  // library footprint centroid (OSM way 347382497)
    double kx = 1, ky = 1;                          // metres per degree of longitude and latitude
    Projection();
    vec2 toMap(double lat, double lon) const { return {float((lon - lon0) * kx), float((lat - lat0) * ky)}; }
    void toGeo(vec2 p, double& lat, double& lon) const {
        lat = lat0 + p.y / ky;
        lon = lon0 + p.x / kx;
    }
};
double geodesicMetres(double lat1, double lon1, double lat2, double lon2);  // Vincenty inverse, for the scale check

}  // namespace vv
