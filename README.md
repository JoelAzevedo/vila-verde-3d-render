# Vila Verde 3D render

The centre of Vila Verde, in the district of Braga, Portugal, as a 3D model at real size. One unit in the program is one
metre in the town. The model is centred on the municipal library and ends at exactly 2,000 m from it.

Written in C++17 with OpenGL. You can fly over the town or walk through its streets, change the time and date, and measure
distances.

![The library and the square](docs/images/library.jpg)

| | |
|---|---|
| ![Praça do Município and the avenue in the evening](docs/images/evening.jpg) | ![The new parish church](docs/images/church.jpg) |
| ![The town hall, the gardens and the library from above](docs/images/town.jpg) | ![The whole 2 km circle](docs/images/overview.jpg) |

## What is real and what is estimated

| Part of the model | Where it comes from |
|---|---|
| Streets, paths, streams, car parks, pitches, pools, power lines, bus stops, names | **Mapped.** OpenStreetMap. Street widths follow the type of street, since almost none have a mapped width. |
| Outlines of 4,327 buildings | **Mapped.** 204 from OpenStreetMap. The other 4,123 are outlines that Microsoft traced by machine from aerial images, published by Overture Maps. They can be 3 or 4 m off, and some buildings are missing. |
| Library, town hall, court, churches and the squares between them | **Modelled one by one after photographs**: Google Street View, the satellite view of Google Maps and pictures on the web. Outlines are mapped, details are judged by eye. |
| 27 buildings within 300 m of the library that no map has, the granite manor and the chapel | **Placed by eye** from the satellite view of Google Maps, good to about 3 m. |
| Heights, façades and colours of all other buildings | **Estimated** from size and position. For about 20 blocks in the centre, the number of floors and the type of roof follow photographs. |
| Ground | **Measured.** NASA elevation data with a point every 30 m or so. Heights can be a few metres off, and most walls and terraces are missing. |
| Fields, vineyards, gardens, trees, cars, street lamps, benches | **Estimated**, apart from a few mapped woods and trees and the planting around the library. |

Press `V` in the program to see it in colour: outlines from a map are blue, the ones placed by eye are orange.

![Mapped outlines in blue, the ones placed by eye in orange](docs/images/mapped-estimated.jpg)

## Build and run

You need CMake 3.16 or newer, a C++17 compiler and a graphics card with OpenGL 3.3. The only outside library is GLFW, which
CMake downloads if it is not installed.

**Windows**, with Visual Studio and its "Desktop development with C++" workload:

```bat
cmake -S . -B build
cmake --build build --config Release
build\Release\vila_verde.exe
```

**macOS and Linux**:

```sh
cmake -S . -B build
cmake --build build -j
./build/vila_verde
```

On Ubuntu or Debian, install the tools first with `sudo apt install build-essential cmake libglfw3-dev`. On macOS, use
`xcode-select --install` and `brew install cmake`.

If it runs slowly, add `--low` for lighter graphics.

It has been built and run on Linux with GCC and in a browser with Clang. It also compiles for Windows with MinGW, but it
has not been run on Windows or macOS yet.

## Controls

| Key | Action |
|---|---|
| `W` `A` `S` `D` or arrows | Move |
| Drag with the mouse | Look around |
| `Q` `E` | Down and up |
| `Shift` | Faster |
| Wheel | Move forward or back; zoom while walking |
| `F` | Walk or fly. Walking puts your eyes at 1.70 m and walls stop you |
| `1` to `9`, `0` | Go to a landmark; `0` is the view of everything |
| `T`, `Shift` `T` | Later or earlier in the day |
| `Y`, `Shift` `Y` | A week later or earlier. The sun stands where it does in Vila Verde on that date |
| `N`, `K` | Night or day; let the clock run |
| `L` | Names: landmarks and streets, shops too, or none |
| `R` | Measure: click two points |
| `V` | Show which building outlines are mapped |
| `M`, `U` | Minimap; hide all panels |
| `P` | Save a picture |
| `H` | Show these controls |

The landmarks are the library (1), the town square (2), the new parish church (3), the chapel of Santo António (4), Praça da
República (5), the old church of São Paio (6), the Vilaverdense stadium (7), the church of Barbudo (8) and the Rio Homem (9).

## Checking the scale

```sh
./build/vila_verde --check
```

This compares the model with distances on the WGS84 ellipsoid, the one GPS uses, for all 8,555 map points in the circle.
The largest error is 10.6 cm, at the edge of the model. `ctest --test-dir build` runs the same check.

| From the library to | Model | Real |
|---|---|---|
| Town hall | 81.29 m | 81.29 m |
| New parish church | 153.03 m | 153.03 m |
| Old church of São Paio | 790.88 m | 790.89 m |
| Quinta da Praia Verde | 1,659.68 m | 1,659.71 m |

This is about positions on the map. How closely the map follows the ground is up to OpenStreetMap.

## Pictures without opening a window

```sh
./build/vila_verde --shot church.png --view 3 --time 18:30 --size 1920x1080 --no-ui
./build/vila_verde --shot above.png --cam -120,-330,120,18,-24,60
```

`--cam` takes metres east and north of the library, metres above the ground, compass direction, tilt and field of view.
`--help` lists the rest. On a machine without a screen, put `xvfb-run` in front.

## In a web browser

The same C++ compiles to WebAssembly with [Emscripten](https://emscripten.org):

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
python3 -m http.server -d build-web
```

Then open http://localhost:8000.

## The code

| File | What it does |
|---|---|
| `src/osm`, `src/terrain`, `src/footprints` | Read the map, the elevation grid and the building outlines |
| `src/roads.cpp` | Streets, pavements, markings, crossings, bridges, water; levels the ground around them |
| `src/town.cpp`, `src/centre.cpp` | Decide what each building is; gardens; corrections for the blocks around the library |
| `src/buildings.cpp` | Façades and roofs |
| `src/civic.cpp`, `src/landmarks.cpp` | Library, town hall, court, manor and squares; churches and chapel |
| `src/nature.cpp` | Fields, woods, trees, street furniture, power lines, sports pitches, names |
| `src/models.cpp`, `src/textures.cpp` | Trees, cars, lamps and all materials, generated when the program starts |
| `src/renderer.cpp`, `src/shaders.h`, `src/sun.cpp` | Drawing, shadows, sky and the position of the sun |
| `src/main.cpp` | Window, camera, controls and panels |
| `tools/clip_region.py` | Cuts fresh map and elevation data for the area |

## Data and licences

- Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), under the
  [Open Database License](https://opendatacommons.org/licenses/odbl/). If you share the model or pictures of it, keep
  this credit.
- Building outlines: [Overture Maps Foundation](https://overturemaps.org), release 2026-12-16.0, with data from Microsoft
  ML Buildings, also under the Open Database License.
- Elevation: NASA SRTM, public domain.
- Google Maps and Street View were only looked at. No Google image, map tile or 3D model is in this repository.
- The Inter typeface is under the SIL Open Font License. Clipper2, Earcut and stb are included in `third_party/` with
  their licences. The OpenGL loader there was generated with [glad](https://github.com/Dav1dde/glad), whose output is in
  the public domain, with parts from Khronos under Apache 2.0.

[docs/DATA.md](docs/DATA.md) has the details: dates, how to refresh the data, and what is known about each landmark.
