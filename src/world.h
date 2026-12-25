// The town: everything the generator derives from the map and hands to the renderer.
#pragma once
#include <map>

#include "cars.h"
#include "footprints.h"
#include "geojson.h"
#include "solid.h"
#include "terrain.h"

namespace vv {

constexpr int NCH = 32;    // 32 x 32 chunks ...
constexpr float CH = 128;  // ... of 128 m
constexpr float CH0 = -NCH * CH / 2;
constexpr float OUTLINE_DX = 1.3f;  // mapped building outlines are moved this far east, see parseBuildings

enum class RC : uint8_t {
    Primary,
    Secondary,
    Tertiary,
    Residential,
    Unclassified,
    Living,
    Service,
    Track,
    Cycle,
    Foot,
    Path
};
enum class Surf : uint8_t { Asphalt, Sett, Paver, Dirt };
inline bool drivable(RC c) { return c <= RC::Service; }

struct RoadVert {
    vec2 p;
    float h = 0, h0 = 0;
    int deg = 0;
    float maxHw = 0;
    bool bridge = false;
};
struct Road {
    int64_t id = 0;
    RC cls = RC::Residential;
    Surf surf = Surf::Asphalt;
    std::vector<int> v;
    std::string name, ref;
    float hw = 3, walk = 0, len = 0;  // usual half width, pavement on each side, length
    std::vector<float> w;             // half width at each vertex, less where a building stands close
    struct Bay {
        float side, depth, from, to;  // 1 left, -1 right; metres, the last two along the street
        float lean = 0;               // slanting bays: metres along the street for each metre away from it
        float each = 0;               // from one bay to the next, where it was measured
        float step() const { return each > 0 ? each : depth < 3 ? 5.6f : 2.45f * std::sqrt(1 + lean * lean); }
    };
    std::vector<Bay> bays;  // parking between the carriageway and the pavement
    bool across = false;    // setts laid straight across the street, not in a herringbone
    bool posts = true;      // lamp posts at the kerb, where none is drawn by hand
    int lanes = 0;
    bool oneway = false, bridge = false, roundabout = false, urban = false, closed = false;
};
struct Lane {  // a straight stretch of a street: paving follows it
    Ring l;
    vec2 lo, hi;
    float angle = 0, half = 0, reach = 0;
    bool across = false;
};
struct Stream {
    std::vector<vec2> p;
    std::vector<float> h;
    float width = 3;
    bool river = false, culvert = false;
    std::string name;
};

enum class AK : uint8_t {
    Parking,
    Pitch,
    Pool,
    PoolComplex,
    Garden,
    Park,
    Playground,
    Grass,
    Cemetery,
    School,
    Civic,
    Platform,
    Square,
    Water,
    Beach,
    Stadium,
    Retail,
    Wood,
    Scrub,
    Meadow,
    Tank,
    Town,
    Forecourt
};
struct Area {
    AK kind;
    Poly p;
    int64_t id = 0;
    std::string name;
    Tags tags;
    vec2 c;
    float area = 0;
    Surf surf = Surf::Asphalt;  // car parks
};

enum class BK : uint8_t {
    House,
    Row,
    Apartment,
    Market,
    Industrial,
    Public,
    School,
    Hall,
    Church,
    Canopy,
    Ruin,
    Substation,
    Shed,
    Frame,       // under construction
    Greenhouse,  // plastic tunnel
    Stand,       // covered seating beside a sports ground
    Landmark
};
enum class RK : uint8_t { Hip, Gable, Flat, None };
enum : uint16_t {
    BF_SHOPS = 1,
    BF_STONE = 2,
    BF_TILED = 4,
    BF_BALCONY = 8,
    BF_OLD = 16,
    BF_GARAGE = 32,
    BF_CHIMNEY = 64,
    BF_QUOINS = 128,
    BF_MODERN = 256,
    BF_WING = 512,
    BF_NOWINDOWS = 1024,
    BF_SHEET = 2048,  // roof of metal sheets
    BF_GLASS = 4096   // glazed fronts
};
// What a wall is faced with, and the kinds of balcony.
enum class Skin : uint8_t { Plaster, Granite, Azulejo, Tiles, Brick, Bands, Mosaic, Panels, Concrete, Metal, Wood };
enum class Balcony : uint8_t { None, Iron, Slab, Box, Round, Glass };
struct Building {
    Ring fp;
    BK kind = BK::House;
    RK roof = RK::Hip;
    int levels = 2;
    float levelH = 2.9f, base = 0, zmin = 0, pitch = .47f;
    uint64_t seed = 0;
    bool real = true;
    int64_t id = 0;
    std::string name;
    int front = 0;
    Color wall, trim, roofCol, shutter, door;
    uint16_t flags = 0;
    vec2 c;
    float rad = 0;
    int chunk = 0;
    int landmark = 0;
    bool traced = false, wallSet = false, roofSet = false;  // from traced.geojson; colours that must stay
    bool seen = false;  // its front is known from the street; else only the outline and the roof, from the air
    Skin skin = Skin::Plaster, groundSkin = Skin::Plaster;
    Balcony balcony = Balcony::None;
    Color ground, accent;                       // walls of the ground floor; bands, panels and balcony fronts
    bool frontSet = false;                      // skin, balconies and accent come from the traced file
    std::vector<std::pair<Ring, Color>> boxes;  // rooms and plant on top of the roof
    std::vector<Ring> solar;                    // fields of solar panels on the roof
    std::map<std::string, std::string> notes;   // the surveyed front, see front.h
    float eave() const { return base + levels * levelH; }
};
struct Lot {
    Ring r;
    vec2 o, t, n;
    float w = 0, d = 0;
    uint64_t seed = 0;
    int building = -1;
    float gate = 0;
    bool urban = true;
    float drive = 0;
};

struct Yard {
    Ring r;
    vec2 c, t, n;
    float w, d;
    bool paved;
};

struct Label {
    std::string text;
    vec3 p;
    int kind = 0;
    float prio = 0;
};  // 0 landmark, 1 place, 2 business, 3 water
struct Sign {  // name of a shop on its front
    std::string text;
    vec3 p, along;  // middle of the board; reading direction
    float width = 3, height = .5f;
    bool board = true;  // on a coloured board, else on the bare wall
};
struct StreetLabel {
    std::string text;
    vec2 p, dir;
    float h = 0;
    float size = 3;
};

enum IT : int {
    I_OAK,
    I_PLANE,
    I_PINE,
    I_EUCALYPT,
    I_OLIVE,
    I_CYPRESS,
    I_PALM,
    I_LIME,    // limes, maples: dense, egg-shaped
    I_ORANGE,  // small round street trees
    I_GINKGO,
    I_AVENUE,  // old plane tree of the avenue
    I_SHRUB,
    I_LINDEN,   // limes that were kept low and grew wide
    I_SAPLING,  // a young plane with a bare stem
    I_TREES,
    I_VINE = I_TREES,
    I_LAMP,
    I_LAMP2,
    I_POLE,
    I_TOWER,
    I_CARS,  // eleven models in the order of cars.h
    I_VAN = I_CARS + CAR_VAN,
    I_COACH = I_CARS + CAR_COACH,
    I_BENCH,
    I_BINS,
    I_BUSSTOP,
    I_HEDGE,
    I_MAST,
    I_TOMB,
    I_ZEBRA,    // sign at a pedestrian crossing
    I_YIELD,    // give way
    I_TERRACE,  // table, chairs and a parasol outside a café
    I_LITTER,   // small bin
    I_COUNT
};
inline bool isCar(IT t) { return t >= I_CARS && t < I_CARS + CAR_TYPES; }
struct Inst {
    vec3 p;
    float s = 1;
    float yaw = 0, tint = 0, a = 0, b = 0;
};  // 32 bytes, fed to the GPU as is
struct Mover : Inst {
    Was was;
};
struct Range {
    uint32_t first = 0, count = 0;
};

struct Chunk {
    bool used = false;
    vec2 lo, hi;    // the square of ground
    vec2 from, to;  // what stands in it may reach over its edge
    float zlo = 1e9f, zhi = -1e9f;
    std::vector<int> buildings, lots, fences;              // the last are numbers of drawn features
    Range terrain, surf, over, always, far, water, glass;  // the last: balustrades one can see through
    std::array<Range, I_COUNT> inst{};
};
struct TerrainVertex {
    vec3 p;
    int8_t nx, ny, nz, pad;
};
struct WireVertex {
    vec3 p;
};

enum Occ : uint8_t {
    OC_ROAD = 1,
    OC_WALK = 2,
    OC_BUILD = 4,
    OC_LOT = 8,
    OC_WATER = 16,
    OC_AREA = 32,
    OC_PATH = 64,
    OC_TREE = 128
};
enum GroundClass : uint8_t {
    G_MEADOW,
    G_LAWN,
    G_DRY,
    G_FOREST,
    G_SOIL,
    G_CROP,
    G_GRAVEL,
    G_PAVED,
    G_VINE,
    G_BANK,
    G_SCRUB,
    G_MAIZE,
    G_STUBBLE,
    G_ORCHARD,
    G_CLASSES
};
// Land use from the official map (COS2025), grouped by how it is drawn.
enum LandUse : uint8_t {
    U_NONE,
    U_TOWN,
    U_HOUSES,
    U_SPARSE,
    U_INDUSTRY,
    U_PUBLIC,
    U_BARE,
    U_GREEN,
    U_CROPS,
    U_PASTURE,
    U_VINES,
    U_ORCHARD,
    U_ORCHARD_ROWS,
    U_OLIVES,
    U_GREENHOUSE,
    U_FARMED_TREES,
    U_OAKS,
    U_EUCALYPT,
    U_ACACIA,
    U_MIXED,
    U_PINES,
    U_SCRUB,
    U_WATER
};
struct LandPatch {
    LandUse use;
    Poly p;
    OBB box;
};
struct Field {  // one field, garden or vineyard parcel of a land-use area
    vec2 c, u;
    float hu, hv;
    int patch;
    GroundClass type;
    float r;
};
struct Drawn {  // a feature of data/traced.geojson in map coordinates
    std::string kind;
    const GeoFeature* f;
    Ring r;
    vec2 c;
};

struct Crossing {  // a zebra crossing: its middle, the direction of the street and half the width of that
    vec2 p, d;
    float half;
};

struct Stats {
    int seen = 0, aerial = 0, trees = 0;  // buildings whose front is known, and those only seen from the air
    double roadKm = 0, pathKm = 0;
    int crossings = 0, chunks = 0;
    size_t tris = 0;
};

class World {
public:
    struct Step {
        const char* name;
        float seconds;  // that it takes on an ordinary computer
        std::function<void()> run;
    };
    bool load(std::string& err);                   // read data files
    std::vector<Step> steps();                     // generation, split so a loading bar can be drawn between steps
    void buildDetail(int chunk, Mesh& out) const;  // close-up geometry of one chunk, made on demand
    std::string streetAt(vec2 p) const;
    const Building* buildingAt(vec2 p, float within) const;
    Solid solid;                          // what one cannot walk through
    bool sees(vec3 from, vec3 to) const;  // true when no building stands between two points
    float groundAt(vec2 p) const;         // terrain, or bridge deck where there is one
    float platform(vec2 p) const;         // height of the raised square in front of the town hall
    float floorAt(vec2 p) const;          // terrain, or the slabs of that square
    float paveAt(vec2 p) const;           // the same with the pavements and forecourts, a kerb higher than the street
    float footAt(vec2 p) const;           // what one stands on: pavement, step, bridge or ground
    Mask raised;                          // the ground that is paved at the height of a kerb

    static constexpr int GROUND_N = 2048, MINI_N = 1024;
    // Where the model ends: the line in data/centre.geojson, or a circle if there is no such file.
    Ring edge;
    std::vector<Ring> isles;                // small pieces of ground outside it, round places with a story
    void extent(vec2& lo, vec2& hi) const;  // the box that holds all of it
    bool in(vec2 p, float margin = 0) const { return float(depth.get(p, -127)) >= margin; }  // metres inside the line
    bool meets(const Ring& r) const;
    float land(vec2 p) const;  // height of the ground, also beyond the grid
    Projection proj;
    OsmData osm;
    std::vector<Footprint> outlines;          // building outlines, see footprints.h
    std::vector<GeoFeature> landuse, traced;  // data/landuse.geojson and data/traced.geojson
    std::vector<GeoFeature> line;             // data/centre.geojson
    std::string surveyed;                     // data/heights.csv: longitude, latitude, metres, scale of the map
    struct Height {
        vec2 p;
        float h;
        bool fine;   // from the survey at 1:1000
        bool close;  // judged on street pictures: true for the ground right there, not for what lies around
    };
    std::vector<Height> measured;
    std::vector<LandPatch> patches;
    std::vector<Field> fields;
    std::vector<Drawn> drawn;
    Paths tracedZone;  // everything in here comes from traced.geojson
    bool isTraced(vec2 p) const;
    Dem dem;
    Terrain ter;
    Stats stats;
    std::vector<RoadVert> rv;
    std::vector<Lane> laneRuns;
    std::vector<Road> roads;
    std::vector<Stream> streams;
    std::vector<Area> areas;
    std::vector<Building> buildings;
    std::vector<Lot> lots;
    std::vector<Yard> yards;
    std::vector<Label> labels;
    std::vector<StreetLabel> streetLabels;
    std::vector<Sign> signs;
    std::vector<Crossing> crossings;
    std::vector<int> spans;  // roads that are bridges
    Poly town;
    Ring plaza, square;
    std::vector<float> avenue;  // heights of the avenue beside the plaza, every 5 m
    float terrace = 0;          // height of the ground round the parish church
    std::vector<Chunk> chunks;
    std::vector<TerrainVertex> tv;
    std::vector<uint32_t> ti;
    Range horizon;  // the ground beyond the grid
    Mesh surf, stat, water;
    std::vector<Inst> inst;
    std::vector<WireVertex> wires;
    Raster<uint8_t> occ{4096, MAP_CELL / 2, 0};
    static constexpr int FAR_N = 512;  // the country round the model, 10 m a cell: colour, share of wood
    std::vector<uint8_t> farRGBA;
    std::vector<uint8_t> groundRGBA, groundClass, miniRGBA, heights;
    std::vector<uint8_t> ownGround;              // 1 where the ground was traced from the photo
    std::vector<uint8_t> groundKind;             // for the graphics card: class, direction of the rows, share of paving
    Raster<uint8_t> use{GROUND_N, MAP_CELL, 0};  // LandUse
    Raster<uint16_t> field{GROUND_N, MAP_CELL, 0};   // index + 1 into fields
    Raster<int8_t> depth{GROUND_N, MAP_CELL, -127};  // metres from the edge of the model, positive inside

    // helpers shared by the generator modules
    static int chunkOf(vec2 p) {
        int i = clampv(int((p.x - CH0) / CH), 0, NCH - 1), j = clampv(int((p.y - CH0) / CH), 0, NCH - 1);
        return j * NCH + i;
    }
    void perChunk(const Paths& p, const std::function<void(int, const Polys&)>& f) const;
    void drapeAll(const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift = 0) const;
    Ring wayRing(const OsmWay& w) const;
    bool freeRect(vec2 c, vec2 u, float hu, float hv, uint8_t mask) const;
    void mark(const Ring& r, uint8_t bit, float grow = 0);
    vec2 roadPoint(const Road& r, float s, vec2* dir = nullptr, float* h = nullptr, float* half = nullptr) const;
    int nearestRoad(vec2 p, float maxDist, float* s = nullptr, bool named = false) const;
    void add(IT t, vec2 p, float scale, float yaw, float tint = 0, float a = 0, float b = 0, float lift = 0);
    void addAt(IT t, vec3 p, float scale, float yaw, float tint = 0, float a = 0, float b = 0);
    float distTo(vec2 p) const { return length(p); }
    int addBuilding(Building b);
    void finishBuilding(Building& b) const;  // derived values: base height, front edge, centre
    void styleBuilding(Building& b) const;   // colours and flags from kind and seed

    std::vector<Mesh> cSurf, cOver, cAlways, cFar, cWater;
    std::array<std::vector<Inst>, I_COUNT> cInst;
    Paths circle, pCarriage, pSett, pWalk, pDirt, pFoot, pCycle, pPark, pIsland, pBed, pBuild, pDrive, pYard, pApron,
        pLawn, pRide, pRedo;

private:
    Paths gardensDrawn() const;
    bool redrawn(vec2 p) const;
    void readEdge();
    void trustSurvey();
    float shift = 0;  // what was added to the satellite heights to meet the surveyed ones
    void parseAreas();
    void parseBuildings();
    void narrow(Road& r) const;
    void parseRoads();
    void parseStreams();
    void shapeTerrain();
    void raisePlaza();                    // square.cpp
    void raiseTerrace();                  // parish.cpp
    void raiseYard();                     // chapel.cpp
    void raiseCourt();                    // court.cpp
    void raiseDrawn();                    // square.cpp
    void pavePlaza(const Paths& ground);  // square.cpp
    Terrain deck() const;
    void layDeck(const Terrain& t, const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift) const;
    void surfaces();
    // Lays stones along the streets: carriageways in a herringbone, bays and pavements in rows.
    void pave(const Paths& p, std::vector<Mesh>& out, Mat m, Color c, float lift, bool carriageway) const;
    void paveCubes(Paths p, float lift);
    void markings();
    void bridges();
    void waterMesh();
    void occupancy();
    void infill();
    void gardens();
    void drawnAreas();      // traced.cpp
    void drawnBuildings();  // traced.cpp
    void divideLand();      // landuse.cpp
    void farLand();
    void landCover();
    void vegetation();
    void props();
    void power();
    void sports();
    void cemeteries();
    void labelsPass();
    void shopSigns();
    void minimap();
    void finishGround();
    void buildFar();
    void pack();
};

// buildings.cpp / landmarks.cpp
void meshBuilding(const World& w, const Building& b, Mesh& m, bool detail);
bool garagePosition(const World& w, const Building& b, vec2& p,
                    vec2& out);  // middle of the garage door (or front door) and the outward direction
bool signPlace(const World& w, const Building& b, vec2 near, Sign& s);  // where a shop close to a point has its name
void meshLandmark(const World& w, const Building& b, Mesh& m);
void meshLot(const World& w, const Lot& l, Mesh& m, bool detail);
void hipRoof(Mesh& m, const Ring& fp, float overhang, float zEave, float pitch, float maxRise, Color tile,
             Color soffit);
void gableRoof(Mesh& m, vec2 c, vec2 u, float hu, float hv, float overU, float overV, float zEave, float pitch,
               Color tile, Color soffit, Color gableWall, Mat gableMat = M_PLASTER, int hipped = 0);
void flatRoof(Mesh& m, const Ring& fp, float z, float parapet, Color wall, Color deck);

const Color SLABS(216, 214, 207, 200);  // granite slabs with fine joints: the shader knows them by the alpha value

// landmark numbers used by Building::landmark
enum {
    LM_NONE,
    LM_LIBRARY,
    LM_TOWNHALL,
    LM_COURT,
    LM_NEWCHURCH,
    LM_CHAPEL,
    LM_OLDCHURCH,
    LM_BARBUDO,
    LM_MANOR,
    LM_HALL,
    LM_RURALCHURCH,
    LM_WAYSIDE,
    LM_ACADEMY,
    LM_PAVILION,
    LM_KNOWLEDGE,
    LM_FIRE_HALL,  // the four parts of the fire station: firestation.cpp
    LM_FIRE_ENTRANCE,
    LM_FIRE_NEW,
    LM_FIRE_TOWER,
    LM_AVENUE_WHITE,  // two buildings opposite the hospital: avenue.cpp
    LM_AVENUE_ARCADE
};

}  // namespace vv
