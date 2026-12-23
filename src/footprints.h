// Building outlines from a GeoJSON file, in the format of the Overture Maps "building" download. OpenStreetMap has few
// houses in Vila Verde, so most of the town comes from here. Without the file, houses are estimated along the streets.
#pragma once
#include "core.h"

namespace vv {

struct Footprint {
    std::vector<std::pair<double, double>> outline;  // longitude, latitude
    float height = 0;                                // metres, 0 when unknown
    int floors = 0;                                  // 0 when unknown
    std::string use, name;
    bool osm = false;  // already comes from OpenStreetMap
};
std::vector<Footprint> readFootprints(const std::string& geojson);

}  // namespace vv
