// Walls with openings: shared by the generic building generator and the hand-modelled landmarks.
#pragma once
#include "world.h"

namespace vv {

enum class OK : uint8_t { Window, French, Door, Garage, Shop, Blind, Arch, Louvre, Stained, Void };
struct Open {
    float u0, u1, z0, z1;
    OK kind = OK::Window;
    bool arch = false;
    float shut = 0;
    uint32_t h = 0;
};
struct Trim {  // how openings are dressed
    Mat mat = M_GRANITE;
    Color col{190, 184, 174};
    float w = 0;
    float out = .03f;
    bool sill = true;
    float depth = .15f;
    Color reveal{235, 232, 225};
    Color frame{240, 240, 238};
    Color shutter{225, 225, 220};
    Color door{96, 62, 40};
    int glass = 0;    // dark frames
    int frameNo = 0;  // colour of the window frame, see front.h
    int pane = 0;     // how the window is divided
    bool darkBlind = false;
};
// Wall surface between z0 and z1 with rectangular (or round-headed) holes cut out of it.
void pierce(Mesh& m, const Wall& w, float z0, float z1, const std::vector<Open>& o, Mat mat, Color c);
// Fills a hole: reveals, glass or door leaf, stone frame and sill.
void dress(Mesh& m, const Wall& w, const Open& o, const Trim& t);
float h01(uint64_t seed, int a, int b = 0, int c = 0);              // the same number for the same building, always
bool partyWall(const World& w, const Building& b, const Wall& wl);  // another building stands against this wall
struct RoofSpec {
    float over = .5f, pitch = .42f, parapet = 0;
    Color soffit{240, 239, 235};
    Mat gable = M_PLASTER;
};
void meshRoof(const Building& b, Mesh& m, bool detail, float ze, const RoofSpec& rs);
void roofQuad(Mesh& m, vec3 a, vec3 b, vec3 c, vec3 d, Color col);       // a sloping face of tiles
void meshHome(const World& w, const Building& b, Mesh& m, bool detail);  // front.cpp
void balcony(Mesh& m, const Wall& w, float u0, float u1, float z, float depth, int style, Color slab, Color rail);
void railing(Mesh& m, vec3 a, vec3 b, float h, Color c);
void stripWall(const World& w, Mesh& m, vec2 a, vec2 b, float h, float thick, Mat mat, Color c, float below = .35f,
               bool cap = true);
void pediment(Mesh& m, const Wall& w, float u0, float u1, float z, float rise, float out, Mat mat, Color c, Color face);
void cross3(Mesh& m, vec2 p, vec2 along, float z, float h, Color c);

// stone details shared by landmarks.cpp and civic.cpp
const Color GRANITE(216, 201, 175), GRANITE_DK(192, 179, 158), WHITE(244, 242, 236), TILES(168, 100, 76),
    IRON(40, 43, 43), BLUE(150, 184, 222);
struct Frame {
    vec2 o, u, v;
    vec2 at(float a, float b) const { return o + u * a + v * b; }
};  // u runs into the building, v to its left
void walls(Mesh& m, const Ring& r, float z0, float z1, Mat mt, Color c);
void pinnacle(Mesh& m, vec2 p, vec2 u, float z, float s);
void band(Mesh& m, const Ring& r, float z0, float z1, float out, Color c = GRANITE);
void quoins(Mesh& m, const Ring& r, float z0, float z1, float wd, float out = .06f);
void pyramid(Mesh& m, vec2 c, vec2 u, float h0, float z, float rise, Mat mt, Color col);
void steps(Mesh& m, vec2 c, vec2 along, vec2 out, float half, float zTop, float zBot, float tread = .34f);
void disc(Mesh& m, const Wall& q, float c, float z, float rx, float ry, float out, Mat mt, Color col, int n = 20);
void lunette(Mesh& m, const Wall& q, float c, float z, float rx, float ry, float o0, float o1, Mat mt, Color col,
             float inner = 0);  // half ellipse standing on z; with inner > 0 only its rim
void arms(Mesh& m, const Wall& q, float c, float z, float h);  // carved shield under a mural crown
void recess(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float depth, Mat mt, Color c, Color side);
// Part of a wall, optionally standing in front of it.
inline Wall part(const Wall& q, float u0, float u1, float out = 0) { return Wall(q.at(u0, out), q.at(u1, out)); }
Wall wallNear(const Ring& r, vec2 p);  // the side of an outline that passes closest to p

// civic.cpp
void sashes(Mesh& m, const Wall& q, float u0, float u1, float z0, float z1, float panel, Color line, bool arch);
void eaveTiles(Mesh& m, vec3 a, vec3 b, vec3 out, Color c, float step = .21f);
void tilePicture(Mesh& m, const Wall& q, float u, float z, float wide, float high);
void roofLantern(Mesh& m, const Ring& r, float eave, float pitch);
void meshLibrary(const World& w, const Building& b, Mesh& m);  // library.cpp
void wallLantern(Mesh& m, const Wall& q, float u, float z, Color iron = {30, 32, 34});
void meshCourt(const World& w, const Building& b, Mesh& m);  // court.cpp
Ring courtOutline();
Ring courtTerrace();  // the level pavement beside it
void meshTownHall(const World& w, const Building& b, Mesh& m);
void meshManor(const World& w, const Building& b, Mesh& m);  // manor.cpp
Ring manorOutline();
void roofTri(Mesh& m, vec3 a, vec3 b, vec3 c, Color col);  // buildings.cpp: courses of tiles follow the slope
void meshSquares(const World& w, Mesh& m);                 // square.cpp
void clippedHedge(Mesh& m, Rng& g, vec2 a, vec2 b, float half, float h, const std::string& plant,
                  const std::function<float(vec2)>& z, float twigs);
// The same over a whole piece of ground: flat on top, its edge cut upright.
void clippedField(Mesh& m, Rng& g, const Ring& r, float h, const std::string& plant,
                  const std::function<float(vec2)>& z, float twigs);
void meshFence(const World& w, const Drawn& d, Mesh& m, bool detail);  // yards.cpp
void meshClipped(const World& w, const Drawn& d, Mesh& m, bool detail);
inline bool isClipped(const Drawn& d) {  // trees cut into shapes are built one by one
    const std::string& s = d.f->get("species");
    return d.kind == "tree" && (s == "umbrella" || s == "ball" || s == "cone");
}
bool isStanding(const Drawn& d);  // park.cpp: monuments, playground, racks, beds
struct Site;
bool isStation(const Drawn& d);  // station.cpp: the filling station and what stands beside it
void meshStation(const World& w, const Drawn& d, Mesh& m, bool detail);
void stationLights(const World& w, const Drawn& d, std::vector<vec4>& out);
bool roadside(const Site& s, const std::string& model, const GeoFeature* f);
// street.cpp
bool streetThing(const Site& s, const std::string& model, const GeoFeature* f);
bool alivioThing(const Site& s, const std::string& model);                    // alivio.cpp
bool kerbside(const Site& s, const std::string& model, const GeoFeature* f);  // kerbside.cpp
void dollSlide(const Site& s);                                                // doll.cpp
void wovenFountain(const Site& s);                                            // fountain.cpp
void steelBlades(const Site& s);                                              // blades.cpp
void oldGateway(const Site& s);  // gateway.cpp: the portal on the green and what stands round it
void stoneTrough(const Site& s);
void boulder(const Site& s, float size);
void plankBench(const Site& s, float half);
void platform(const World& w, const Drawn& d, Mesh& m);  // street.cpp
void greenShelter(const Site& s);
float plainLetters(Mesh& m, const std::string& text, vec3 o, vec3 along, vec3 up, float h, Color c, float thick = 0,
                   float gap = 0);  // returns how long the word is
void flowerHead(Mesh& m, Rng& g, vec3 c, float r, Color col, bool detail);
void clippedBlock(const Site& s, Rng& g, float cx, float cy, vec2 half, float z0, float z1, float hard, int tint,
                  Color core, float twigs);
void meshTable(const Site& s, float x, float y, float turn);
void meshStanding(const World& w, const Drawn& d, Mesh& m, bool detail);
void placeModel(Mesh& m, const std::string& model, vec2 p, float turn, float z, bool detail = true,
                const GeoFeature* f = nullptr);
// A loose round bush; tint picks the colour of its leaves (see the leaf shader).
void bush(Mesh& m, Rng& g, vec3 foot, float r, float h, int tint, int count, float size);  // square.cpp
void twig(Mesh& m, Rng& g, vec3 p, vec3 out, float size, int tint, float open = 1);

void meshChapel(const World& w, const Building& b, Mesh& m);    // chapel.cpp
void meshAcademy(const World& w, const Building& b, Mesh& m);   // the music academy, once the jail: civic.cpp
void meshWayside(const World& w, const Building& b, Mesh& m);   // the small chapel of Senhor do Ribeiro
void meshPavilion(const World& w, const Building& b, Mesh& m);  // cafe and tourist office: pavilion.cpp
Ring pavilionOutline();
void meshKnowledge(const World& w, const Building& b, Mesh& m);  // the House of Knowledge: knowledge.cpp
Ring knowledgeOutline();
void meshOldChurch(const World& w, const Building& b, Mesh& m);              // oldchurch.cpp
void meshFireStation(const World& w, const Building& b, Mesh& m, int part);  // firestation.cpp
void meshAvenue(const World& w, const Building& b, Mesh& m, int part);       // avenue.cpp
Ring avenueOutline(int part);
Ring fireOutline(int part);
void meshAlivio(const World& w, const Building& b, Mesh& m);  // alivio.cpp
Ring alivioOutline(bool old);
std::vector<Ring> alivioGround();  // the yard, and the lawns in it
// elevation.cpp: fronts that were measured piece by piece, data/fronts.txt
struct Elevation;
const Elevation* elevationOf(const Building& b, const std::string& side);  // its number, or A for the last storey
const Elevation* elevationOf(const Building& b, int side);
float elevationFoot(const World& w, const Building& b);  // where the heights of the front at the street begin
float elevationTop(const World& w, const Building& b);   // where its walls end, above the sea; 0 if nothing says so
void meshElevation(const World& w, const Building& b, Mesh& m, const Wall& q, const Elevation& e, bool detail,
                   float foot = 1e9f);  // foot: where its heights begin, else the ground before it
void elevationLights(const World& w, std::vector<vec4>& out);  // the lanterns on them, for the night

// parish.cpp
void meshParishChurch(const World& w, const Building& b, Mesh& m);
void meshTerrace(const World& w, Mesh& m);  // the raised ground round the church: walls, stairs, lawns, ramp
Ring churchForecourt();
Ring churchRamp();
std::vector<Ring> churchLawns();
float churchLawn(const World& w, vec2 p);

}  // namespace vv
