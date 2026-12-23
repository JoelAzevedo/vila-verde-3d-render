// Reads GeoJSON, the plain-text map format that QGIS and geojson.io can edit.
#pragma once
#include "core.h"

namespace vv {

struct Json {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    double number = 0;
    std::string text;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> members;

    const Json& operator[](const char* key) const;  // a Null value when the key is missing
};
bool parseJson(const std::string& text, Json& out);

// One point, line or area with its properties.
struct GeoFeature {
    enum Shape { Point, Line, Area } shape = Point;
    std::string kind;                                             // property "kind"
    std::vector<std::vector<std::pair<double, double>>> rings;    // longitude, latitude; outer ring first
    std::vector<std::pair<std::string, std::string>> properties;  // everything as text
    const std::string& get(const char* key) const;
    float num(const char* key, float otherwise) const;
    bool is(const char* key, const char* value) const { return get(key) == value; }
};
std::vector<GeoFeature> readFeatures(const std::string& geojson);

}  // namespace vv
