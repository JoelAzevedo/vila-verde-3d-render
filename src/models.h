// Small meshes that are repeated all over the town.
#pragma once
#include "textures.h"
#include "world.h"
namespace vv {
Mesh propMesh(IT type, int lod);  // lod 0 close-up, 1 medium (trees only)
float crownWidth(IT tree);        // of the unscaled model, metres
float propRange(IT type);         // metres at which a prop stops being drawn
}  // namespace vv
