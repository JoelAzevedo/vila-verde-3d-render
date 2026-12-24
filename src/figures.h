// Figures of bronze and stone, sculpted by tools/make_figures.py and read from data/figures.bin.
#pragma once
#include "mesh.h"

namespace vv {

// Lays a figure into a mesh. to() takes a point of it (x to its left, y up, z to its front, in metres) to the world,
// turn() does the same with a direction. The alpha of the colour tells the shader how open each place is. Figures that
// are painted have a picture for a material, some of them also the one after it.
void meshFigure(Mesh& m, const std::string& name, bool fine, Mat mat, Color c, const std::function<vec3(vec3)>& to,
                const std::function<vec3(vec3)>& turn);

}  // namespace vv
