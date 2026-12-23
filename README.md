# Vila Verde 3D render

The centre of Vila Verde, in the district of Braga, Portugal, as a 3D model at real size. One unit in the program is one
metre in the town. The model is centred on the municipal library and ends at exactly 2,000 m from it.

Written in C++17 with OpenGL. You can fly over the town or walk through its streets, change the time and date, and measure
distances.

![The library and the square to the north of it](docs/images/library.jpg)

| | |
|---|---|
| ![The new parish church on its terrace](docs/images/church.jpg) | ![The old plane trees of the avenue](docs/images/avenue.jpg) |
| ![Praça do Município with its beds, the town hall and the library](docs/images/town.jpg) | ![The square in the evening](docs/images/evening.jpg) |
| ![Praça da República from above](docs/images/roofs.jpg) | ![The whole 2 km circle](docs/images/overview.jpg) |

## What is real and what is estimated

| Part of the model | Where it comes from |
|---|---|
| Streets, paths, streams, pitches, power lines, bus stops, names | **Mapped.** OpenStreetMap. Street widths follow the type of street. Laid over the official aerial photo of 2025, they fit the kerbs of the centre almost everywhere. Two junctions of the plane avenue are hidden under trees on every photo and were moved about 4 m after street pictures. |
| Outlines of 4,711 buildings | **Mapped.** 109 from OpenStreetMap, 1,093 traced by eye on the aerial photo of 2025, mostly in the centre and wherever the other sources had gaps, and 3,509 that Microsoft traced by machine, published by Overture Maps. The machine-traced ones can be 3 or 4 m off. |
| Library, town hall, court, manor, chapel, parish church, Praça do Município and the plane avenue | **Modelled one by one** after Street View pictures of 2024 and 2026. Positions come from the map and the photo; heights and details were measured by eye, good to about half a metre near the ground and one or two metres on the towers. |
| House fronts around Praça da República and in about ten streets of the centre | **Seen on street pictures**: number of floors, colour, tiles, balconies, shops. About 100 buildings. |
| Heights, fronts and colours of all other buildings | **Estimated** from size, position and, for the traced ones, the colour and shape of the roof on the photo. |
| Woods, fields, vineyards, orchards, built-up land | **Official.** The land-use map COS2025 of the Direção-Geral do Território, refined with about 1,100 single trees, fields, gardens, pools and car parks traced on the photo. |
| Ground | **Measured, but coarse.** NASA elevation data with a point every 30 m or so. Heights can be a few metres off. Three places in the centre were corrected by eye, and only the walls and terraces of the centre are there. |
| Parked cars, moving cars, street furniture, plants in private gardens | **Estimated.** The program places them. |

Press `V` in the program to see it in colour: outlines from a map or the photo are blue, the ones placed by eye are orange.

![Mapped outlines in blue, the ones placed by eye in orange](docs/images/mapped-estimated.jpg)

## How it is drawn

The materials are photo scans: plaster, granite, tiles, setts, asphalt, bark, leaves, soil. Light comes from a physical
model of the air over Vila Verde, with the sun where it stands on the chosen date and time. Clouds are volumes that cast
shadows on the town. Walls and streets throw light back onto each other, windows, paint and water mirror their
surroundings, and shadows get softer with distance. Lamps, windows and headlights come on at dusk.

Three levels adapt it to the machine: `--quality 0` for modest hardware, `1` as the usual and `2` for fast graphics cards.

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

If it runs slowly, start it with `--quality 0`.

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
| `G` | Drawing speed |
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
`--samples` sets how many frames are blended into a picture, 24 if you leave it out. `--help` lists the rest. On a machine without a screen, put `xvfb-run` in front.

## In a web browser

The same C++ compiles to WebAssembly with [Emscripten](https://emscripten.org):

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
python3 -m http.server -d build-web
```

Then open http://localhost:8000. The page picks a quality by itself; add `?quality=0`, `1` or `2` to the address to choose.

## The code

| File | What it does |
|---|---|
| `src/osm`, `src/terrain`, `src/footprints`, `src/geojson` | Read the map, the elevation grid, the building outlines and the traced features |
| `src/landuse.cpp`, `src/traced.cpp` | Put the land-use map and what was traced on the aerial photo into the model |
| `src/roads.cpp` | Streets, pavements, kerbs, markings, crossings, bridges, water; levels the ground around them |
| `src/town.cpp`, `src/buildings.cpp` | Decide what each building is; fronts, balconies, shops and roofs |
| `src/civic.cpp`, `src/square.cpp`, `src/parish.cpp`, `src/landmarks.cpp` | Library, court, town hall and manor; Praça do Município; the parish church with its terrace; chapel and other churches |
| `src/nature.cpp`, `src/models.cpp`, `src/traffic.cpp` | Fields, woods, street furniture and names; trees, lamps and cars; moving traffic |
| `src/air.cpp`, `src/sky.cpp`, `src/sun.cpp` | Colour of the sky, clouds, position of the sun |
| `src/surround.cpp` | How much sky each place sees and how much light its surroundings throw back |
| `src/renderer.cpp`, `src/post.cpp`, `src/gpu.cpp`, `src/shaders*.h` | Drawing: shadows, mirror images, haze, frame blending, tone curve |
| `src/textures.cpp`, `data/textures/` | Materials and leaves |
| `src/main.cpp` | Window, camera, controls and panels |
| `tools/clip_region.py`, `tools/make_textures.py` | Cut fresh map data for the area; build the materials from the scans |

## Data and licences

- Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), under the
  [Open Database License](https://opendatacommons.org/licenses/odbl/). If you share the model or pictures of it, keep
  this credit.
- Building outlines: [Overture Maps Foundation](https://overturemaps.org), release 2026-12-16.0, with data from Microsoft
  ML Buildings, also under the Open Database License.
- Land use: Carta de Uso e Ocupação do Solo 2025, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt), CC BY
  4.0, cut to the circle and simplified. `data/traced.geojson` was drawn by eye over the orthophoto of 2025 by the same
  office, also CC BY 4.0. The photo itself is not in this repository.
- Elevation: NASA SRTM, public domain.
- Materials: photo scans from [ambientCG](https://ambientcg.com), CC0. Twigs and bark from
  [ez-tree](https://github.com/dgreenheck/ez-tree), MIT licence.
- Google Maps and Street View were only looked at. No Google image, map tile or 3D model is in this repository.
- The Inter typeface and the letters of the town sign, a subset of Playfair Display, are under the SIL Open Font License.
  Clipper2, Earcut and stb are included in `third_party/` with their licences. The OpenGL loader there was generated with
  [glad](https://github.com/Dav1dde/glad), whose output is in the public domain, with parts from Khronos under Apache 2.0.
  The tone curve is AgX in the form published by Benjamin Wrensch, MIT licence.

[docs/DATA.md](docs/DATA.md) has the details: dates, how to refresh the data, and what is known about each landmark.
