// Materials and leaves from free photo scans: data/textures, made by tools/make_textures.py.
#pragma once
#include "mesh.h"

namespace vv {
constexpr int TEX_LAYERS = MAT_TEXTURED, LEAF_LAYERS = 11;
enum Leaf {
    LF_OAK,
    LF_PLANE,
    LF_PINE,
    LF_EUCALYPT,
    LF_OLIVE,
    LF_CYPRESS,
    LF_PALM,
    LF_VINE,
    LF_SHRUB,
    LF_LIME,
    LF_GINKGO
};
float texMetres(int layer);  // size of one repeat
float texRelief(int layer);  // depth of its hollows, metres  // size of one repeat on the ground or wall
// size x size RGBA8 per layer. albedo: sRGB + height. normal: x, y, occlusion, gloss. mean: linear average colour.
void makeTexture(int layer, int size, std::vector<uint8_t>& albedo, std::vector<uint8_t>& normal, vec3& mean);
void makeLeaf(int layer, int size, std::vector<uint8_t>& rgba);
// Which way every leaf of the twig faces (right, up), and how much light comes through it.
void makeLeafFaces(int layer, int size, std::vector<uint8_t>& rgba);
void makeNoise(int size, std::vector<uint8_t>& rgba);  // tiling: smooth fbm, second fbm, white noise, cells
}  // namespace vv
