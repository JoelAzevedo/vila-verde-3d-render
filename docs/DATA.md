# Data and sources

## The edge of the model

The model is a circle of 2,750 m around the middle of the library, `MODEL_RADIUS` in `src/core.h`: just wide enough to take in
the sanctuary of Alívio, whose furthest corner is 2.6 km away. What touches a circle of 2,850 m is kept whole in `data/`, so that
nothing is cut off at the edge. Beyond it the program shows the lie of the land as far as 36 km, in the colours of what grows
there, with woods as a sea of tree tops, but without houses, streets or single trees. With the `V` key that land turns into plain
relief with a contour line for every 5 metres of height.

The circle can grow to about 2,800 m by changing that one number; the maps of the ground end there. To go further, cut the data
again with a larger `KEEP_RADIUS` in `tools/clip_region.py` and make the wide sheet of the ground larger (`WIDE_CELL` in
`src/terrain.h`).

**The centre** is the "zona central", 56.26 hectares, of the strategic programme for the urban renewal area of Vila Verde (*Programa
estratégico de reabilitação urbana*, GeoAtributo for the town council, November 2022, pages 27 and 28, map drawn at 1:5,000), read
by eye. Versions 2.0.0 to 2.15.0 ended there. Its outline is in [centre.geojson](centre.geojson): `official` as the programme
draws it, and `model`, 57.67 hectares, widened so that the streets along it keep both their sides. In it nearly everything was
looked at one by one. Outside it the houses stand where they really stand, but how they look is estimated; see
[House fronts](#house-fronts).

`data/parishes.geojson` holds the limits of the fifteen parishes that the circle touches, from OpenStreetMap, simplified to 3 m. The
program shows the name of the parish where the street has none.

## Map

`data/vila_verde.osm` holds everything from OpenStreetMap that touches the circle of 2.85 km around the library: 17,111 points, 1,680 lines and outlines
and 2 relations. The latest edit in it is from 13 October 2026. User names and edit history were removed; positions and
tags are unchanged.

It was cut from a regional extract of north-west Portugal kept in the public GitHub repository
`JoaoMachado05/PentaMove`. To refresh it, download Portugal from [Geofabrik](https://download.geofabrik.de/europe/portugal.html)
and cut it again:

```sh
pip install osmium
python3 tools/clip_region.py osm portugal-latest.osm.pbf data/vila_verde.osm
```

The map improves as people add to it. A building drawn in OpenStreetMap takes the place of the machine-traced outline the
next time the data is refreshed.

## Building outlines

OpenStreetMap has only about 250 of the buildings in the circle. `data/buildings.geojson` adds 7,087 outlines from the
building layer of Overture Maps, release 2026-12-16.0. All of them come from Microsoft ML Buildings, which a computer
traced from aerial images. The file has positions only: this source gives no heights, floors or uses for Vila Verde.

The outlines were read from the tiles behind Overture's own map, explore.overturemaps.org, whose points lie on a grid of
about 0.45 m. To replace them with the original download:

```sh
pip install overturemaps
overturemaps download --bbox=-8.4703,41.6236,-8.4018,41.6749 -f geojson --type=building -o data/buildings.geojson
```

This route was tested with a small file written by the same tool, not with the full download.

The program changes the outlines in two ways when it loads them; the file keeps the original positions.

- It moves them 3.0 m west and 1.7 m north. As published they sit a little south-east of the streets in OpenStreetMap. The
  shift was found by sliding them until they overlapped the streets least, and all four quarters of the town agree on it.
  The overlap fell from 1.46 % to 0.49 % of their area.
- It squares them up. Walls that are nearly parallel become parallel. No corner moves more than 1.7 m, and an outline that
  cannot be squared within that limit stays as it is.

Without the file, the program places estimated houses along the streets instead.

Outlines that the aerial photo of 2025 shows differently were replaced. `data/traced.geojson` marks the area in which only
traced and OpenStreetMap buildings count. The whole official centre lies in it, so none of these machine-traced outlines is
used there.

## Land use

`data/landuse.geojson` holds 1,117 areas of the Carta de Uso e Ocupação do Solo 2025 (COS2025) of the Direção-Geral do
Território, the Portuguese mapping office, read from its public web service in December 2026 and simplified to about 2 m.
Licence: CC BY 4.0. It says where woods are and of which trees, and where fields, vineyards, orchards, scrub and built-up
land lie. The program divides large areas into single fields; their crops and borders are invented unless they were traced.

What one sees beyond the circle comes from OpenStreetMap: woods, scrub, fields, vineyards, water, towns and bare rock, as two grey
pictures of 1024 by 1024 cells, `data/cover_near.png` 8 km and `data/cover_far.png` 72 km across. `tools/clip_region.py cover` makes
them, and its list `COVER` tells what the numbers mean. Where nobody has mapped anything yet, the land is drawn as a mixture of fields.

## Traced by eye on the aerial photo of 2025

`data/traced.geojson` has 8,639 points, lines and areas drawn by eye over the orthophoto of 2025 (25 cm per pixel) that the
Direção-Geral do Território publishes under CC BY 4.0: 1,321 building outlines with their roofs, 2,183 single trees, car
parks, lawns, fields, vineyards, pools, solar panels, garden walls, and the beds, walls and paving strips of Praça do
Município. The photo itself was not copied into the repository.

It is plain GeoJSON. [QGIS](https://qgis.org) and [geojson.io](https://geojson.io) open and edit it, and the program uses
the changes at the next start. Useful properties of a building:

| Property | Values |
|---|---|
| `floors`, `floor_height` | Number; metres |
| `roof`, `roof_colour` | `hip`, `gable`, `sheet` (metal gable) or `flat`; a colour such as `#965c50` |
| `shops` | `1` for shops on the ground floor |
| `front`, `ground`, `wall_colour`, `accent`, `ground_colour`, `balcony` | A rough description, for buildings without the notes below |

### House fronts

610 buildings carry notes, opening by opening. 330 of them come from street pictures; the other 280 stand where no street sees
them, are marked `unseen` and have plain walls. The other buildings of the model have no notes: the program gives them a height, a
roof, windows, doors, balconies, colours and materials after what is usual in the region, by their size and by what the land-use map
says about the place. `src/front.h` explains the notation. An example:

```json
{"storeys": "3.9 3.4", "side0": "S2.2.S2.2.S2.2.S2.2|t.(F.F).t", "walls": "plaster #eceae3",
 "stone": "granite .24 quoins course", "frames": "green small", "balconies": "scrolls #1f2224 .6", "wear": ".2"}
```

This is a café: a ground floor of 3.9 m with four shop windows of 2.2 m, and above it a tall window, two balcony doors that
share one long balcony of iron scrolls, and another tall window.

| Property | Values |
|---|---|
| `storeys` | Height of each floor in metres, from the ground up |
| `side0`, `side1` … | Pattern of each side, floor by floor, from left to right as seen from outside. `side0` is the first edge of the outline |
| `walls`, `walls1` … | Material and colour for each floor; with a number, for one side only. `plaster`, `rough`, `tile`, `tile15`, `glazedbrick`, `mosaic`, `azulejo`, `slabs`, `brick`, `ashlar`, `rubble`, `split`, `granite`, `concrete`, `metal`, `panel`, `wood` |
| `stone`, `base` | Frames of the openings: material, width, `quoins`, `course`; height and material of the plinth |
| `frames`, `shutters` | Colour and division of the windows; `roller` or `leaves`, colour, share that is closed |
| `balconies` | `bars`, `lattice`, `scrolls`, `flat`, `tubes`, `glass`, or `solid` and `low` with a material; colour, depth, `rail`, `slab`; `hung` for baskets of bars without a floor of their own |
| `eaves`, `arcade`, `attic` | `tiles`, `slab`, `stone`, `parapet`, `wood`; depth and columns; top floor that stands back: how far, how high, how much higher its roof is at the rear, its material and colour, `front` if only on the side of the street, `blind` without windows |
| `signs`, `awnings`, `pipes`, `doors`, `panels`, `accent2` | Colours; `awnings` with `front` hang on the side of the street only |
| `jetty` | The upper storeys stand out over the street: how far, how far they hang down below their floor, the colour of the boards underneath, and the sides, such as `.55 .55 #683e2a s0 s1` |
| `bands` | Material of the strips below and above the windows of the upper floors, with their heights |
| `louvres` | Flat sunshades over the windows: colour and depth |
| `unseen` | `1` if no street has a view of the building |
| `wear` | 0 for a new wall, 1 for one that loses its paint |
| `lift`, `under`, `low0` … | Metres the ground floor stands higher than the ground before the front; height of a storey below it, on the side where the ground falls away, and its pattern on that side |
| `over` | `1`, together with `lift`: a storey that stands back on the roof of another building |
| `ridge`, `hip`, `pitch` | `front` or `deep`: a gabled roof runs along the street or away from it; heading of the one end that slopes; how steep it is |
| `chimney` | `0` for none, or its place, size, height and colours, with `flared` for one with a wider top |
| `level` | Metres east and north of the library: the heights of all drawn sides count from the ground at that place. With `=` before it, a height above the sea |
| `crown` | Corners of the tiled roof, metres east and north of the library, where it covers only part of the building; the rest is flat |
| `fall` | A roof with a single slope: heading in which it falls, and by how many metres |
| `row` | Houses with the same word share one roof |

A balcony written as `B5!` has a tray of concrete above it, the shape of the balcony once more.

### Fronts drawn piece by piece

Thirty-nine houses and a whole block follow `data/fronts.txt` instead of such notes: thirteen on the west side of Praça da República, from the
pharmacy to the pastry shop at the northern corner, eleven on its east side, from Edifício Gomes to Praça 5 de Outubro, and
fifteen on the east side of Praça 5 de Outubro, from the corner opposite the filling station to Beco da Oliveira; and the block on
Rua 24 de Outubro opposite the town hall, on all four sides. There every
frame, leaf, railing, step, gutter and lantern has its own place in metres: first along the front from its left end, then above
the pavement. A building takes a front with the property `drawn0` = its name, for the first side of its outline, `drawn1` for
the second and so on, and `drawnA` for the top floor that stands back; the other sides and the roof keep their notes.
`src/elevation.cpp` draws it.

The sizes come from street pictures: those of May 2024 for the west side, those of June 2022 and June 2024, in which the sun
does not stand behind the houses, for the east side, and for Praça 5 de Outubro those of June 2022 from the lane and of June
2026 from the main road, which show the whole row across the square. Edges that are known to be level or upright, or to repeat,
gave the place, the direction and the height of the camera, and with those a point of the picture becomes metres on the wall.
Two or three pictures of each front, taken a few steps apart, are solved together, so that a corner seen in all of them is one
point. They agree to about 10 cm. What the shops show behind the glass is made up, posters are plain sheets of colour, and shop
names are set in plain letters, without logos.

Edifício Gomes, numbers 28 to 44, was finished after those pictures were taken. Its old granite front was kept and is measured on
them. The brown storeys above it and the side in Rua Maria do Céu da Cunha come from the picture of the finished building that its
builder shows, [Construções Vilaverdense](https://construcoes-vilaverdense.com/imovel/edificio-gomes/), measured with the old front
as the ruler; the outline of its roof is that of the aerial photo of 2025. Details may have been built differently.

The block on Rua 24 de Outubro was measured on pictures of May 2024 and June 2026 from sixteen places round it, four of them for its
backs, which are seen from Rua do Município and from the lane behind. Dirt that has run down from the balconies is drawn where the
pictures show it. The boards of its shops carry their names or trades in plain letters.

Praça 5 de Outubro is shown as it was in June 2026, when numbers 84 to 90 had just been restored: dark green tiles between frames
of clean granite, a storey of ribbed metal and a roof terrace behind them. The corner house opposite the filling station stood
under scaffolding that month and is shown as it was in June 2022.

| Word | What it makes |
|---|---|
| `front NAME LENGTH` | Begins a front: `top`, the height of its walls; `foot`, how far it reaches below the pavement; `wear` |
| `skin u0 u1 z0 z1 o FACE` | A wall: from where to where, how high, how far it stands out. Openings are cut out of it by themselves |
| `window`, `door`, `shop`, `shutter`, `vent`, `void`, `hole` | An opening `u0 u1 z0 z1`. `in` is how deep it sits, `trim` the width of its frame of stone, `proud` how far that stands out; `rise` makes an arch, `cols`, `rows`, `fan`, `bars` divide it, `blind` closes part of it, `leaves` and `panels` belong to doors, `look` and `kind` choose what is behind the glass |
| `slats`, `open` on a `shop` | A blind behind the glass, its colour and how far it is up |
| `box`, `plate`, `mould`, `knob` | A block; a flat piece with a free outline, torn if it has `rag`; a profile that runs along the front, such as a cornice; a turned stone ball or button |
| `course z0 z1 FACE : a,b …` | A row of single stones from `a` to `b`, each with a shade of its own and uneven edges |
| `balcony`, `rail` | A slab with its profile and railing; a railing alone. `round` takes the corners off a slab, `way` gives its outline corner by corner, `horn` and `swell` bend a railing outwards |
| `grime u0 u1 z0 z1 FACE` | Dirt that runs down a wall from an edge: its two colours, `much` of it, and in how many `runs`; `grime` on a balcony does it for its slab |
| `iron NAME`, `stroke` | The pattern of a railing, one cell of it, as strokes of flat iron |
| `letters`, `awning`, `lamp`, `leaf`, `cooler` | Words in plain letters; awnings, with `stripes` if they have some; lanterns on a bracket; louvred shutters that stand open; air conditioners |
| `pipe`, `gutter`, `tiles`, `wire` | Downpipes; gutters; a row of roof tiles; cables from one point to another |
| `stone`, `joinery`, `doors`, `irons`, `pointing`, `wear` | What the pieces after them are made of |
| `plane` | Moves the pieces after it in or out |
| `again N du= dz= { … }` | Repeats what stands in the braces, one step further each time |

A FACE is a material and a colour, such as `granite#c0bbb0`. The materials are those of `walls`, and besides them `rosette`,
`lozenge`, `dotted` (three patterns of old wall tiles), `standing` and `slim` (glazed bricks set upright), `roughcast`, and `blocks` and `bigblocks`, squared granite in uneven
courses.

### Streets and gardens

| Kind | What it does |
|---|---|
| `street` | Changes an OpenStreetMap way: `width` of the carriageway, `walk` of the pavement, `bays` such as `left 5 18 144` (side, depth, from and to in metres along the way; `5.4/33` lets the bays slant by 33 degrees, `@2.8` sets the distance from one to the next), `surface`, `laid` for the direction of the setts, `moved` if the line itself, with all its corners, replaces the mapped one, `posts` = `0` where the houses carry the lanterns, `middle` = `solid` for an unbroken line in the middle |
| `cubes` | Shade of the granite cubes on the pavements inside it |
| `paved`, `bed`, `island`, `mark` | Yards of concrete, tiles, setts or asphalt; small lawns with an edge, with `rim` one of granite as wide as it says, and with `look` = `soil` bare earth; traffic islands; painted lines with a `dash` |
| `inset`, `sign` | Cubes of another colour let into a street, for crossings, or other paving: `look` is `white`, `concrete`, `slabs`, `asphalt` or `cubes`; the sign beside a crossing |
| `redo`, `noarea` | Nothing that follows from the map is drawn here: a junction that is drawn by hand instead; the car park or pitch of the map that holds this point is left out |
| `court` | Playing field with the lines of its game: `sport` is `soccer`, `handball`, `basketball`, `tennis` or `none`; `colour` |
| `lane`, `pavement` | The carriageway and the raised pavements of such a junction |
| `terrace`, `pit` | Ground raised or sunk to the height `level`, with its walls |
| `zebra` | A crossing from kerb to kerb: `length` along the street, `step` from stripe to stripe, `stripe` its width, `turn` its heading; `paint` = `0` if the stripes are of white cubes, drawn as `inset` |
| `fence` | A garden wall, railing or clipped hedge with its gates, or `chain`: posts of rough granite with a chain between them; `src/yards.cpp` lists the words |
| `litter` | Trodden earth under old trees, with leaves on it |
| `tree` | `species` and `crown` in metres; `cedar` is a true cedar; `umbrella`, `ball` and `cone` are clipped trees |
| `lawn`, `verge` | Grass; a strip of it beside a carriageway. `look` = `worn` lets bare soil show |
| `platform` | A raised floor at `top` metres above the sea, on a wall of `look`; `rail` lists the edges that have a railing |
| `roofbox`, `solar`, `pool`, `canopy` | What stands on a roof; solar panels, which lie flat on a sloping roof; swimming pools; roofs on posts |
| `monument` | Something with a model of its own, `model`, that looks to the compass heading `turn`: `war memorial`, `fountain`, `doll`, `woven fountain`, `old gateway`, `fireman`, `post box`, `flight` (an outside stair, `turn` is the way up, `up` the height at which it begins, `wall` the side with a wall), `glass terrace`, `rope terrace`, `corner awning` (sheets on a frame that goes round the corner of a house, with the tables below it), `zone sign`, `name board`, `way signs`, `arrow sign`, `crossing light`, `twin lamp`, `phone box`, `waste drum`, `no entry`, `stairwell` (steps down along `line` to `depth`, with a railing), `tables` (café tables with their chairs), `drum bin`, `granite table`, `notice pillar`, `old steps`, `lady fountain`, `plate` (a sign, or letters on a wall if its `colour` is `none`) and others at the end of `src/park.cpp`, `src/street.cpp`, `src/kerbside.cpp`, `src/station.cpp` and `src/alivio.cpp` |
| `hedge`, `shrubs`, `lilies`, `flowers` | Clipped hedges, along a line or over a whole area; loose bushes; beds of flowers |
| `lamp`, `bench`, `bin`, `cable` | Single lamps, benches and bins; slim posts with a wire between them |
| `noway`, `nosign` | No street, or no sign and no bus stop, is put here by the program |
| `node` | Moves a point of the map |

A building with the property `landmark` is drawn by a model of its own instead of its notes: `wayside` is the chapel of
Senhor do Ribeiro, `academy` the music academy, `pavilion` the café and tourist office, `knowledge` the House of Knowledge.
`fire hall`, `fire entrance`, `fire tower` and `fire new hall` are the four parts of the fire station, `avenue white` and
`avenue arcade` the two buildings opposite the hospital.

### The plane avenue and the park

No photo from the air shows the ground of the avenue, because the crowns close over it. It was measured on eleven street
pictures of June 2026, whose places are known. Their camera stands 1.8 m above the road; the width of cars, the stripes of the
crossings and the distance between two pictures agree on that. The carriageway is 7.6 m wide, the grass strip in the west 4.2 m,
the promenade behind it 6.5 m. The trunks of the 61 planes, the crossings, lamps, benches, hedges and the slim posts over the road
were read from the same pictures, to about half a metre.

The crowns and the trees beside the promenade come from close-ups of the aerial photo, one by one. The two agree: three
trees that the street pictures show clearly stand within a metre of their crowns in the photo.

### Praça da República

The one-way street before the houses was measured on the aerial photo of 2025 and on some twenty street pictures of May 2024, taken
from nine places along it. The carriageway is 4.8 m wide, between two flush lines of granite slabs. On the side of the houses cars
stand in a row, on the side of the park nose first in bays that slant by 33 degrees, two to five of them between one tree and the
next. The eleven planes stand at uneven distances in beds of trodden earth with granite kerbs. The path for bicycles behind them
runs round the lawn at the northern end. Trunks, beds and lines are within about half a metre.

### Praça 5 de Outubro and the way north

The main road, the taxi lane beside it, the strip between them, the stair and the kerbs before the houses were measured on
street pictures of June 2026 from thirteen places. Where each was taken was worked out from the houses, or, at the mouth of Beco
da Oliveira, from the paint of the crossing, which the aerial photo shows too. The places that the pictures give for themselves
are off by a metre and a half to the north-west there. The N101 is 7.3 m wide. South of the arm that comes from the west it lies
1.0 to 1.3 m further west than versions before 2.13.0 had it, north of it up to 2 m further east; the houses moved 1 to 2 m east,
and the two buildings of Avenida Dr. Bernardo Brito Ferreira 1.8 m south-east. Kerbs, posts and signs are within about 20 cm near
the road and half a metre further away.

### Junctions

The map gives a street as a line. Where two lines meet, the program rounds the corners, and that is often not what is there. The
junctions of the centre were therefore drawn by hand, some forty of them, on the aerial photo of 2025 at 25 cm a point, and so
were the N101 from the southern crossroads to the town hall and the streets behind it. Where trees or shadows
hide the ground, street pictures of 2024 and 2026 were used. The place where such a picture says it was taken is off by one or
two metres; it was corrected with kerbs and stripes that the photo from the air shows as well. What is hidden on both was
continued in line with what can be seen. The error is about 30 cm in the open and up to a metre under the trees.

### Between the streets

The rest of the centre was gone through in squares of 70 to 200 m, each beside the aerial photo of 2025: gardens, yards, drives,
kitchen gardens, sheds, greenhouses, pools, solar panels and 2,084 trees, one by one. Sheds and annexes of which no street has a
view stand with the outline and the roof that the photo shows; their height was judged by eye. Species of trees inside
the plots are guesses after the shape and colour of the crown.

### The filling station

The canopy measures 15.0 by 7.0 m, with 4.3 m of clear height, and its long side runs to 15.7 degrees east of north. Its four
corners were found on six street pictures of 2024 and 2026 at once and checked against the aerial photo. The pumps, the kiosk, the
price board and the smaller things around them were placed from the same pictures.

### The sanctuary of Alívio

The church was measured on street pictures from eight places round it and on two round pictures that visitors took in its yard. Where
each was taken was worked out from the front, whose corners the aerial photo of 2025 shows as well. The front is 22 m wide and 33 m
high with the crosses; readings from two places agree to about 15 cm at its foot and 30 cm on the towers. Plan, buttresses,
transept, lantern and the low wings round the chancel follow the aerial photo. The yard with its balustrade, its obelisks and stairs, the
chapel with its bell tower, the fountain, the avenue of planes, the car park, the garden and the picnic park were read from the same
pictures, tree by tree and table by table, and stand to about half a metre. The ground was judged on them at 120 places: the main
yard is 75.1 m above the sea, the car park before it three metres lower.

The image of Our Lady on the gable and the one at the fountain are figures of our own (`madonna` in `tools/make_figures.py`), not
copies. What is behind the building, as far as no picture shows it, and everything inside is a guess.

## Ground

`data/heights.csv` has 1,498 heights inside and around the centre and at the sanctuary: longitude, latitude, metres above the sea and the scale of the
map they come from. 889 were read by eye from the public planning documents of the town council:

- **787 at 1:1,000.** Survey by Infoportugal, approved by the Direção-Geral do Território on 16 June 2017, on the plans of the
  detailed plan for the area of the fire station (*Plano de Pormenor da área envolvente ao Quartel dos Bombeiros*). The survey
  states an accuracy of 0.30 m in plan and 0.40 m in height.
- **102 at 1:10,000**, from the municipal map on page 8 of the same document, for the parts the survey does not reach. Its
  heights are given to half a metre.

Another 354, marked with the scale 5000, were judged on street pictures. 120 of them lie round the sanctuary of Alívio, 18 round the chapel of Santo António, where the
ground rises by a metre and a half between two points of the survey. 49 lie round the green with the old gateway, which the
survey does not reach: seen from Rua Dr. João Macedo da Cunha, the foot of the gateway is three metres higher than the street.
38 lie round the old church and its terrace, and 21 on the main street before the granite manor, whose pavement rises 37 cm from
the kerb to the wall in pictures taken from three places. 81 lie round the fire station, whose yard stands more than a metre
above both streets, and 27 in the lane behind Avenida Dr. Bernardo Brito Ferreira, which climbs two and a half
metres from the avenue to its upper end.

Fifty-six of the 105 marked 5001 lie along the main road and at the feet of the houses between Praça 5 de Outubro and Avenida Dr. Bernardo
Brito Ferreira. The map at 1:10,000 has 88.5 m at the mouth of Beco da Oliveira, a metre lower than the street pictures show it
beside the houses. These heights move the ground right there and leave what lies more than fifteen metres away as it is. The
other 49 lie on Rua do Município, which falls by four metres in its first hundred south-west of Rua 24 de Outubro, and in the lane behind
the houses.

The last 150, marked 5002, lie round the block on Rua 24 de Outubro: its pavement, the bays before it and the yard behind it. They move
only the four metres round them.

Around each spot of the ground the program lays a small plane through the nearest points, with less weight for the coarser map.
A height judged on a picture counts for the ground right beside it, and streets are levelled only as far as their kerbs there.
Between 60 and 150 m from the nearest point it goes over to the relief measured from space. It then levels the streets and pitches a
little, so that they are not bumpy. `--check` compares the result with the points of the survey: half of them are met within
10 cm, nine in ten within 46 cm.

Three plain ESRI grids, which any GIS program opens, give the relief everywhere else, each wider and coarser than the one before:

| File | Reaches | A point every | Source |
|---|---|---|---|
| `relief_near.asc` | 7 km | 23 by 31 m | EU-DEM v1.1 |
| `relief_mid.asc` | 24 km | 69 by 93 m | NASA SRTM, 1 arc-second, tile N41W009 |
| `relief_far.asc` | 72 km | 280 by 370 m | the same |

`tools/clip_region.py dem` cuts them. EU-DEM is a model of the Copernicus programme with a point every 25 m: *produced with funding by the
European Union, © European Union, Copernicus Land Monitoring Service, European Environment Agency (EEA)*. SRTM is in the public domain.
Compared with the survey, relief measured from space is off by about a metre on average and by up to five.

The heights were compared with known places in the same tile: the library is at 81.5 m, Bom Jesus do Monte at 413 m, Sameiro
at 564 m and Braga cathedral at 192 m.

## Google Maps and photographs

Google Maps was used for looking, with the satellite view and Street View pictures taken between June 2022 and June 2026,
together with photographs found on the web. They decided:

- the shape, heights and materials of the landmarks, listed below;
- the fronts of about 170 buildings around Praça da República, along the avenue, round the library and in the larger blocks
  further out: floors, openings, colours, tiles, balconies, shops, wear;
- what the streets and pavements of the centre are made of, how the stones are laid, kerbs, parking bays and markings;
- garden walls, stairs, lamps, benches, hedges and the kinds of trees in the squares, along the avenue and round the library;
- the outline of the chapel of Santo António, its yard and stairs, and that of the granite manor beside it;
- the sanctuary of Alívio with everything round it;
- the monuments, fountains, beds and the playground of the park, and the small chapel of Senhor do Ribeiro.

For the landmarks and the fronts drawn piece by piece, the same view was drawn with the program and compared with the street
picture side by side. Names on shops come from OpenStreetMap, but for the houses of Praça da República and Praça 5 de
Outubro and the corner of the avenue, where they are those on the fronts in the pictures.

Google Maps also gave the positions of five places to check that the model lines up: the library, the town hall, the new
and the old parish church, and Quinta da Praia Verde. No Google image, map tile or 3D model is in the repository.

## Materials

Everything in `data/textures` was made with `tools/make_textures.py` from photo scans:

- [ambientCG](https://ambientcg.com), CC0: Asphalt010, Asphalt026C, Bricks029, Bricks076C, Concrete032,
  Concrete034, Grass004, Gravel004, Ground003, Ground026, Ground037, Ground042, Marble001, Metal002,
  Plaster002, Plaster003, Rock034, RoofingTiles013A, Shells001, Tiles101, Wood049;
- [ez-tree](https://github.com/dgreenheck/ez-tree) by Daniel Greenheck, MIT licence: bark and twigs.

Portuguese pavings, rubble walls and most leaves are arranged by the script out of pieces of these scans. Setts and paving
cubes are laid stone by stone, each with its own size, shade and tilt. For every picture of a twig the script makes a second
one that says which way each leaf faces and how much light it lets through; the tilt of the leaves is made up.

## People

`data/people.bin` was made with `tools/make_people.py`. Nobody in it exists: the sixteen figures are blends of the basic body
shapes in [MakeHuman](https://github.com/makehumancommunity/makehuman) (base mesh, shapes, skeleton and weights; CC0, see
`LICENSE.ASSETS.md` there). The clothes are cut out of the loose layer round that body, and the hair grows out of its scalp.
Walking follows the usual curves of the hip, the knee, the ankle and the toes over one stride, and the length of the stride is
measured on the foot that stands on the ground, so that feet do not slide.

What they do is not based on any count: where they go, how many there are at each hour and who sits outside which café is made
up by the program.

## Statues and reliefs

`data/figures.bin` was made with `tools/make_figures.py`. Each figure is a body from MakeHuman (CC0), bent into its pose, with robes,
hair and the things it holds modelled round it as distance fields; the whole is then turned into one skin and thinned out. How open
to the sky each point lies is stored with it, and the shader uses that for the patina of the bronze and the dirt in the folds. Heads
and hands are worked out by themselves on a finer grid and stored as parts of their figure, such as `suitor.head`.

The doll of the playground comes from the same script. Her paint, `data/textures/doll_c.jpg` and `dollback_c.jpg`, is drawn by it too:
each flower, heart, bird or key is laid on the curved skin where it belongs, so that nothing is stretched, and only then unrolled
into the picture. The motifs are old ones of the lovers' handkerchiefs; these drawings were made for this model.

## The opening screens

The coat of arms, `data/arms.png`, is drawn by `tools/make_arms.py` from the description that the town council gives under
[Heráldica](https://www.cm-vilaverde.pt/visitar/cultura/heraldica/): on silver, a red millstone between two green poplars with black
trunks, uprooted; round each of them a black vine that ends in a purple bunch of grapes; in the base a wavy blue band; a silver
mural crown of four towers; a white scroll with VILA VERDE in black. No existing drawing was copied.

`data/embroidery.json` holds the cross-stitch patterns, one letter for each stitch, with the colours of the threads at the top. Doves,
hearts, letters and flowers are old motifs of the lovers' handkerchiefs of Vila Verde; these patterns were drawn for this model.

## Centre and scale

The centre is the middle of the library's outline (OpenStreetMap way 347382497), at 41.64925280 N, 8.43605065 W. East,
north and up are the axes, in metres. The projection is a flat plane that touches the WGS84 ellipsoid at the library.

## Landmarks

Outlines are mapped unless the table says otherwise. Heights were worked out from street pictures: with the position and
height of the camera, an angle gives a height. Expect them to be within half a metre near the ground and within one or two
metres on the towers.

| Landmark | Follows the pictures | Guessed |
|---|---|---|
| Municipal library, in the former town hall | North front measured on two pictures of June 2026 and one of April 2015 that agree to about 10 cm: granite centre with three arches and arched leaves, long iron balcony, door with its fan, steps and ramp, parapet with the arms in a round gable; eight windows a floor on the long sides; tile picture, lantern, dormer | Exact shape of the arms, sides seen only from afar |
| Court | Sizes from ten street pictures of 2010, 2015, 2024 and 2026 and the aerial photo: seven bays with balconies above barred windows, entrance with the great window, pilasters with obelisks, north block with its window and arms, open gallery with tiles and dark beams, west wing, steps and ramp | The rear, seen only in part; the relief, which has its real place, size and theme but figures of our own |
| Café and tourist office | Thin roof, glass walls, timber block, louvres, letters, parasols and steps, placed with two pictures of May 2024 and the aerial photo | The glass rooms on the side of the park |
| Statue of Professor Machado Vilela | Place, height, dress, pedestal and inscription, from pictures of 2024 and 2026 | The figure itself, which is our own |
| Town hall | Pale stone with three bands of green glass, 10.7 m high; white north wing with ribbon windows, glass stairs and dark metal block; entrance with 11 steps, canopy and the name on the wall | West side, roof equipment |
| Granite manor beside the chapel | Corners, openings and heights from nine pictures taken from five places in May 2024 and June 2026, which agree to about 10 cm: tower with a cornice, four pinnacles and a window that goes round the corner; door 120; flat-arched windows; porch with two arches behind eight steps with a scroll of stone; slanting buttress; wing with six sash windows, three doors and three windows below; arched gate with its lattice; every wall laid stone by stone | Which stone lies where; the garden side, of which one picture shows a part; the porch inside |
| Chapel of Santo António | White front between granite corners with pinnacles and a cross, broken pediment with its volutes, four-lobed openings, nave and lower chancel in rubble granite; the raised yard with its walls, stone balls and fan of six steps. Every corner of the outline was seen in street pictures under the right angle to a few centimetres | The side towards the houses |
| Chapel of Senhor do Ribeiro | Porch on six granite columns, window and door behind it, bell gable with the bell, iron cross, small curved niche on the roof, annexe with its door, street walls and gates; sizes from three pictures of 2024 that agree to about 30 cm | The rear, the inside |
| Music academy, the old jail | Yellow panels in granite, portal with its round pediment, two barred round windows, coat of arms, the roof that comes down at its left end, the street wall with its square holes and purple gate | What the worn arms show; the sides and the halls behind |
| Old gateway | Place, length 6.7 m and height 5.3 m from the bearings of two pictures of June 2026; frame, sweeping walls, lintel, crest with six scrolls, bowl and spout, the broken wall beside it; the two stone troughs | The rear; the worn relief above the bowl; where it once stood, for which no source was found |
| Fountain of the roundabout | Place, size, round basin, stepped pillars, the idea of a cloth of steel bands | How the bands are woven, which is our own |
| Fireman | Place, size, granite block with its words, dress of the old brigades, axe | The figure itself, which is our own |
| War memorial | Square plinths, crosses of the Order of Christ, engraved lines, ribbed dome | The wording of the lines, which cannot be read in the pictures |
| Granite fountain, iron fountain, tall cross, shrine | Shape and size from pictures of 2024 and 2026 | The picture in the shrine, which is replaced by a plain cross over flames |
| Playground | Doll to climb in, 7.1 m high, whose skirt is a heart: four heart-shaped openings with scalloped frames, two tube slides with their course and posts, small open slide; swings, spring toys, low white wall | What is painted on the doll and her face, which are our own; the floors inside |
| Bronze couple | Place, size, dress and pose, white slab and bench, from pictures of 2024 and 2026 | The figures themselves, which are our own |
| Handkerchief memorial | Place, size and the idea of the handkerchief | Its embroidery |
| New parish church | Front with tiles in navy frames, stone portal and triple window; tower with clock stage, gabled belfry and octagonal spire, 31.8 m with the cross; nave with round windows, gabled chapels, lantern; terrace with both stairs, walls, ramp, lawns, lamps and saint | The rear; how far the front stands from the map outline, about 2 m |
| Praça do Município | Platform, granite slabs, beds and clipped hedges, low walls, seats, ginkgos, lamps with geraniums, flagpoles, letters of the town's name, stacked-stone sculpture, steel palm, car park stairs | Exact species of the plants |
| Thirteen houses on the west side of Praça da República | Every opening, frame, balcony, railing, gutter, step, awning and lantern, measured on street pictures of May 2024 to about 10 cm: the pharmacy in blue and white tiles, the flats with the bank, the white and the red house, the front of wooden slats, the houses with rough-cast and orange tiles, the flats with red balconies, the shops and the supermarket, the flats at the corner; the glass room of the restaurant and the deck of the pastry shop | What stands behind the glass; the backs |
| Eleven houses on the east side of Praça da República | Every opening, frame, balcony, railing, sign and awning, measured on street pictures of June 2022 and June 2024 to about 10 cm: the two jewellers, the bookshop with the granite stair beside it, the bank, the residence of the Misericórdia, the pastry shop with the awning round its corner, the white corner block with its glass balconies, the tavern of big granite blocks, the optician, the flats behind it; the kept front of Edifício Gomes | What stands behind the glass; most backs; the new storeys of Edifício Gomes, known only from the picture of its builder and from the air |
| Fifteen houses on the east side of Praça 5 de Outubro | Every opening, frame, balcony, railing, sign and awning, measured on street pictures of June 2022 and June 2026 to about 10 cm, from the white corner house to the one with the metal letters and its side in Beco da Oliveira, among them the pink house with the dark attic, the ochre one, the pharmacy, the restored house in green tiles, the house whose plaster falls off, the granite house beside the stair, the bazaar and the house in dotted tiles with its arches; the stair and the porch at its top; phone box, signs, ticket machines, containers | What stands behind the glass; the backs, which are known only from the air |
| Block on Rua 24 de Outubro opposite the town hall | All four sides, measured on street pictures of May 2024 and June 2026 to about 10 cm: the building with glazed bricks and small tiles at the eastern corner, the three white houses with their long balconies, the recesses between them, the end walls, the backs with their balconies, doors and gates; the tiled roof and the flat lids over the stairs; the street before it with bays, beds, crossing, café tables, lamps and the stair to the basement | What stands behind the glass; the yard behind, seen only in part |
| Plane avenue | Two rows of old plane trees on grass verges, carriageway of setts 7.6 m wide, crossings of red and light cubes, promenade of slabs, hedges, lamps, benches | Shape of each single tree |
| Old church of São Paio | Front of big irregular blocks under a gable edged with round tiles, green panelled door, window with a flat arch, tower with corner piers, belfry with its bell and yoke, stone spire with a weathercock, low chancel, sacristy; the terrace with its wall, lamps and setts; from pictures of May 2024 taken from two places in the lane | The sides that no picture shows; the inside |
| House of Knowledge | Long skin of dark green glass, zinc band that rises towards the east, vines on wires, doors, courtyard with its tree, from two pictures of May 2024 and the aerial photo | The rear; what stands behind the glass |
| Fire station | Four parts, measured on thirty pictures of May 2024 taken from fourteen places: old hall with seven gates between fins of concrete, keyhole windows and a heavy edge with seven arches; white and ochre block with the entrance, its balcony and the letters; training tower with its open stair; new hall with a skin of red, orange and wine-coloured panels. Backs from the aerial photo | The crest on the balcony, which is left as a plain ring; what stands behind the gates |
| Two buildings opposite the hospital | From pictures of June 2026 taken from seven places, whose positions were corrected with the paint on the road: the white one with its leaning end wall, three boxes of dark metal, storeys that turn away from each other, canopy on one column and slate stair tower; the arcade with eight bays of dark glass that step back one after the other between black posts | The backs, of which only the aerial photo shows something; what the shops sell |
| Hospital | Four blocks with heights of their own, worked out from pictures taken on three sides; the white fins before the upper windows, the canopy on the east side and the forecourt | The inner sides |
| Bus station | Three volumes of raw concrete, the letters on the wall, the long canopy on round columns, the bays; from two pictures and the aerial photo | The inside; the side towards the fairground |
| Fairground | The pattern of light cubes, the stone house with its yard, the masts and the rows of cars, from the aerial photo and pictures of 2024 | The stalls of the fair, which are not there |
| Steel blades by the secondary school | Place, height, rusted steel, the idea of tall blades that hold pierced shapes | The shapes themselves, which are our own |
| Sanctuary of Alívio | Front between two towers with their clocks, bells and spires, portal, rose window and lancets, gable with its shield and statue; nave with buttresses and pinnacles, transept, white octagonal lantern, low wings with their doors; every dressed stone of the front laid by itself; the chapel with its bell tower; yard with balustrade, obelisks and three stairs; see [above](#the-sanctuary-of-alívio) | The rear of the wings in part; the exact shape of the carved shield; the images of Our Lady, which are our own |
| Church of Barbudo | White with granite, tower towards the rear with a bulb-shaped top | Height, sides |

The descriptions come from the municipality's website, cm-vilaverde.pt, and from visitors on Google Maps.

Works of living or recent artists are stand-ins on purpose, not copies: the handkerchief memorial by Maciel Cardeira on Praça do
Município, the bronze couple beside it, the relief on the courthouse, the statue of Professor Machado Vilela, the doll in the
playground with her paintings, the woven steel fountain of the roundabout, the fireman, the steel blades at the roundabout by the
secondary school (*Tradição em Movimento* by João Sotero) and the picture in the shrine. The war memorial of 1931 follows the
original; its architect, Ernesto Korrodi, died in 1944.

## Stories of the places

`data/stories.json` holds the twenty-three places with a marker, the most important first, each with its events in English and in
Portuguese. `at` is where the marker stands, in metres east and north of the library, `up` its height, and `view` the place and
the target of the camera. To add a place, copy an entry. Only what a source says is told; where sources disagree or say nothing,
the text says so.

| Place | Sources |
|---|---|
| Library | Azevedo 1958; [Library](https://www.cm-vilaverde.pt/living/biblioteca-municipal/historia/?lang=en); [Machado Vilela](https://www.cm-vilaverde.pt/living/biblioteca-municipal/sobre-o-patrono/?lang=en) |
| Town square | Azevedo 1958; [Municipality](https://www.cm-vilaverde.pt/visitar/cultura/historia/?lang=en); Library; [RTP/Lusa, 7 May 2005](https://www.rtp.pt/noticias/cultura/sete-escultores-fazem-pecas-ao-ar-livre-para-implantar-no-concelho-de-vila-verde_n153671); the name of Rua 24 de Outubro on OpenStreetMap |
| New parish church | Azevedo 1958 |
| Old church | Azevedo 1958; [municipality](https://www.cm-vilaverde.pt/locais/igreja-velha-igreja-de-sao-paio), which dates it to the 18th century; the list of heritage in annex V of a plan of the Comunidade Intermunicipal do Cávado (cimcavado.pt), which tells of a rebuilding in the 16th |
| Sanctuary of Alívio | [Wikipedia](https://pt.wikipedia.org/wiki/Nossa_Senhora_do_Al%C3%ADvio) (1790, 18 August 1794, 7 September 1798); [All About Braga, 2 August 2022](https://allaboutbraga.wordpress.com/2022/08/02/santuario-de-nossa-senhora-do-alivio/); [Portugal Num Mapa](https://www.portugalnummapa.com/santuario-do-alivio/) (the first chapel still stands behind the church; the building was finished late in the 20th century); [SIPA 21743](http://www.monumentos.gov.pt/Site/APP_PagesUser/SIPA.aspx?id=21743) (the offering of 1818, the first stone); [Press Minho](https://www.pressminho.pt/jiboias-crocodilos-mocas-e-vestidos-de-noiva-nos-caminhos-da-fe/) on the snake skins; [Música Portuguesa](https://www.musica-portuguesa.com/oh-senhora-do-alivio-daniel-cristo-musica-tradicional/) (front, towers and nave done by about 1930); the council's page on the pilgrimages. An information panel at the place says that building began in 1813, against all the others; the story leaves that out |
| Chapel of Santo António | [Wikipedia](https://en.wikipedia.org/wiki/Vila_Verde); [Chapel](https://www.cm-vilaverde.pt/locais/capela-de-santo-antonio/?lang=en); Azevedo 1958; *O Vilaverdense*, 22 November 1964 |
| War memorial | Azevedo 1958; what the street pictures show |
| Praça da República | Azevedo 1958; the names of both squares from OpenStreetMap; the planes were counted on street pictures of 2024 and on the aerial photo |
| Praça 5 de Outubro | Azevedo 1958, which gives both 28 May and 28 December 1941. That the tall cross is the Cross of Independence of the book is likely but not stated. The celebrations of 1940 after a page about the like cross of Mesão Frio |
| Granite manor | What street pictures of June 2026 show; no source with its name or age was found |
| House of Knowledge | [Municipality: concept](https://www.cm-vilaverde.pt/living/conhecimento/conceito/?lang=en) and [origin](https://www.cm-vilaverde.pt/living/conhecimento/?lang=en); street pictures of 2024 |
| Chapel of Senhor do Ribeiro | The names of the street and of the brook from OpenStreetMap; street pictures of 2024; no source on its age was found |
| Secondary school | [RTP/Lusa, 7 May 2005](https://www.rtp.pt/noticias/cultura/sete-escultores-fazem-pecas-ao-ar-livre-para-implantar-no-concelho-de-vila-verde_n153671); street pictures of 2024 |
| Abbot of Priscos | [Municipality](https://www.cm-vilaverde.pt/?p=22792); where Rua do Reguengo begins from OpenStreetMap |
| Vilaverdense FC | Azevedo 1958 (founded on 18 January, office with the firemen); [Sofascore](https://www.sofascore.com/en-us/football/team/lank-fc-vilaverdense/81835) (25 January); RTP on the cup match of 2023; the ground from OpenStreetMap |
| Sweetheart handkerchiefs | [Mostra de Vila Verde](https://fbb.pt); [Council of Europe](https://www.coe.int/en/web/interculturalcities/vila-verde); [Government of Portugal](https://portugal.gov.pt/pt/gc25/comunicacao/noticias/lencos-de-namorados-do-minho-recebem-protecao-de-indicacao-geografica-na-ue) |
| Granite fountain | *O Vilaverdense*, 4 April 1971. It tells of the fountain of 1865 and where it was to go; that the one in the park is the same is likely but not stated |
| Fairground | Azevedo 1958; [Infopédia](https://www.infopedia.pt/$vila-verde); the programme of the harvest festival of 2024 on cm-vilaverde.pt |
| Court | [SIPA 16392](http://www.monumentos.gov.pt/Site/APP_PagesUser/SIPA.aspx?id=16392) |
| Music academy | [SIPA 11872](http://www.monumentos.gov.pt/Site/APP_PagesUser/SIPA.aspx?id=11872); [Music academy](https://acmvv.pt/wp-content/uploads/2022/01/PROJETO-EDUCATIVO-2020-2023-Atualizado-19.01.2022.pdf) |
| Hospital | *O Vilaverdense*, [27 May 1956](https://aqualibri.cimcavado.pt/bitstream/20.500.12940/7702/1/O%20Vilaverdense_0006_1956-05-27.pdf) and [7 January 1962](https://aqualibri.cimcavado.pt/bitstream/20.500.12940/8764/1/O%20Vilaverdense_0147_1962-01-07.pdf) |
| Adega Cultural | [Municipality, 9 August 2018](https://cm-vilaverde-pro.skillmind.pt/lancamento-da-1-a-pedra-da-adega-cultural-de-vila-verde-adega-convertida-em-moderno-centro-de-artes-e-espetaculos/) |
| Fire station | Azevedo 1958 |

*O Vilaverdense* is the town's paper; its old issues are in the digital library of the Cávado, that of 1964 under the number
20.500.12940/11890 and that of 1971 under 20.500.12940/11571. SIPA is the heritage register of the Portuguese state.

## History on the start screen

`data/history.json` holds the facts that the start screen shows while the town loads, each in English and in Portuguese. Both
versions of the program read that file. To add a fact, copy an entry, keep it to one or two short sentences so that it can be
read in a few seconds, and note its source below.

| Year | What the source says | Source |
|---|---|---|
| 1089 | A deed of sale places the village below the hill of Barbudo, with its waters running to the Homem. The author identifies it with the present town. | Azevedo 1958 |
| 1258 | The royal inquiries: *Sancti Pelagii de Vila Verde* is a couto and pays no dues to the king. | Azevedo 1958 |
| 1706 | 68 households and a fair on the 13th of each month, after Father Carvalho da Costa. | Azevedo 1958 |
| 13 June | Municipal holiday; feast of Santo António; baroque chapel in the centre of the town. | [Wikipedia](https://en.wikipedia.org/wiki/Vila_Verde), [Chapel](https://www.cm-vilaverde.pt/locais/capela-de-santo-antonio/?lang=en), Azevedo 1958 |
| 1834–1930 | Manuel Joaquim Machado Rebelo, born in Turiz on 29 March 1834, died in the parish of São Paio de Vila Verde. | [Abbot of Priscos](https://www.cm-vilaverde.pt/?p=22792), [Wikipedia](https://en.wikipedia.org/wiki/Manuel_Joaquim_Machado_Rebelo) |
| 1855 | Decree of 24 October; first session of the council on 5 December. | Azevedo 1958, [Municipality](https://www.cm-vilaverde.pt/visitar/cultura/historia/?lang=en) |
| 1871 | Álvaro da Costa Machado Vilela, born in Barbudo on 20 August 1871, judge at the Mixed Courts of Egypt from 1922 to 1938. | [Machado Vilela](https://www.cm-vilaverde.pt/living/biblioteca-municipal/sobre-o-patrono/?lang=en) |
| 1876–1887 | The council approved the building of the town hall on 16 March 1876; the work stood still for a time; it was finished in 1887. | Azevedo 1958, [Library](https://www.cm-vilaverde.pt/living/biblioteca-municipal/historia/?lang=en) |
| 1885 | On 12 February the council asked the government for a telephone or telegraph line. | Azevedo 1958 |
| 1908 | Work on the new church began on 9 March 1908 on the fairground; worship was allowed from 7 December 1913. | Azevedo 1958 |
| 1915 | The volunteer fire brigade was created on 15 August. | Azevedo 1958 |
| 1931 | The war memorial, a project of Ernesto Korrodi, was inaugurated on 15 November. | Azevedo 1958 |
| 1953 | Vilaverdense Futebol Clube, founded in January: on the 18th after the book, on the 25th after the others, so the start screen names only the month. | Azevedo 1958, [Wikipedia](https://en.wikipedia.org/wiki/Vilaverdense_F.C.), [Sofascore](https://www.sofascore.com/en-us/football/team/lank-fc-vilaverdense/81835) |
| 1957 | Restoration of the old church, with the discovery of the frescoes. | Azevedo 1958 |
| 1985–1986 | The council left the old town hall in 1985; the library opened there in April 1986. | [Library](https://www.cm-vilaverde.pt/living/biblioteca-municipal/historia/?lang=en) |
| 2026 | *Lenços de Namorados do Minho*, protected geographical indication in the European Union from 26 May 2026. | [Government of Portugal](https://portugal.gov.pt/pt/gc25/comunicacao/noticias/lencos-de-namorados-do-minho-recebem-protecao-de-indicacao-geografica-na-ue) |

Azevedo 1958 is Correia de Azevedo, *Monografia do Concelho de Vila Verde*, May 1958, in the
[digital library of the Cávado](https://aqualibri.cimcavado.pt/bitstream/20.500.12940/7203/1/Monografia%20do%20Concelho%20de%20Vila%20Verde.pdf).
Several facts rest on this book alone. The sources disagree on when the chapel of Santo António was built, so the start screen
gives no year for it.

## How houses are estimated without the outlines

This only runs when `data/buildings.geojson` is missing.

1. Shops, cafés and offices that are on the map as points get a building around them, since one must be there.
2. The program walks along both sides of each street. Near the centre it builds continuous fronts, with shops below and
   flats above. Farther out it places houses in gardens, and fewer of them the farther they are from a hamlet.
3. A house is only placed where there is free ground: never on a street, a stream, a mapped area or another building.

The result is the same each time the program runs. The number of houses is plausible, but none of them should be taken as
a real one.
