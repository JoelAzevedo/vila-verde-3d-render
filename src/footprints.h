// Optional building outlines from a GeoJSON file, in the format of the Overture Maps "building" download.
// OpenStreetMap has few houses in Vila Verde; with data/buildings.geojson present, these outlines replace the
// estimated ones. The README has the one-line download command.
#pragma once
#include "core.h"

namespace vv {

struct Footprint {
    std::vector<std::pair<double, double>> outline;  // longitude, latitude
    float height = 0;                                // metres, 0 when unknown
    int floors = 0;                                  // 0 when unknown
    std::string use, name;
};
std::vector<Footprint> readFootprints(const std::string& geojson);

}  // namespace vv
