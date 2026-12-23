# Data and sources

## Map

`data/vila_verde.osm` holds everything from OpenStreetMap that touches the circle: 11,713 points, 1,154 lines and outlines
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

OpenStreetMap has only about 200 of the buildings in the circle. `data/buildings.geojson` adds 4,284 outlines from the
building layer of Overture Maps, release 2026-12-16.0. All of them come from Microsoft ML Buildings, which a computer
traced from aerial images. The file has positions only: this source gives no heights, floors or uses for Vila Verde.

The outlines were read from the tiles behind Overture's own map, explore.overturemaps.org, whose points lie on a grid of
about 0.45 m. To replace them with the original download:

```sh
pip install overturemaps
overturemaps download --bbox=-8.4602,41.6312,-8.4119,41.6673 -f geojson --type=building -o data/buildings.geojson
```

This route was tested with a small file written by the same tool, not with the full download.

The program changes the outlines in two ways when it loads them; the file keeps the original positions.

- It moves them 3.0 m west and 1.7 m north. As published they sit a little south-east of the streets in OpenStreetMap. The
  shift was found by sliding them until they overlapped the streets least, and all four quarters of the town agree on it.
  The overlap fell from 1.46 % to 0.49 % of their area.
- It squares them up. Walls that are nearly parallel become parallel. No corner moves more than 1.7 m, and an outline that
  cannot be squared within that limit stays as it is.

Without the file, the program places estimated houses along the streets instead.

## Elevation

`data/terrain_srtm1.asc` is a 227 by 170 clip of NASA SRTM 1 arc-second tile N41W009, from the public repository
`U-Shift/Declives-RedeViaria`. It is a plain ESRI grid that any GIS program opens. The program smooths it, then levels it
under streets, streams and pitches so that they are not bumpy.

The heights were compared with known places in the same tile: the library is at 81.5 m, Bom Jesus do Monte at 413 m, Sameiro
at 564 m and Braga cathedral at 192 m.

## Google Maps and photographs

Google Maps was used for looking, with the satellite view and Street View pictures taken between May 2024 and June 2026,
together with photographs found on the web. They decided:

- the façades and roofs of the landmarks, listed below;
- the paving, hedges, flower beds, benches, trees and car parks of the squares;
- the position of 27 buildings in the centre that neither OpenStreetMap nor Overture has, of the chapel and of the granite
  manor beside it, read by eye from the satellite view (`src/centre.cpp`, `src/town.cpp`);
- the number of floors and the roof of about 20 blocks around the library (`src/centre.cpp`).

Google Maps also gave the positions of five places to check that the model lines up: the library, the town hall, the new
and the old parish church, and Quinta da Praia Verde. No Google image, map tile or 3D model is in the repository.

## Centre and scale

The centre is the middle of the library's outline (OpenStreetMap way 347382497), at 41.64925280 N, 8.43605065 W. East,
north and up are the axes, in metres. The projection is a flat plane that touches the WGS84 ellipsoid at the library.

## Landmarks

Outlines are mapped unless the table says otherwise. Heights were judged from doors, windows and floors in the pictures,
so expect them to be within a metre or so for the library and the court and within a few metres for the towers.

| Landmark | Follows the pictures | Guessed |
|---|---|---|
| Municipal library, in the former town hall | North front with its granite centre, three arches, long iron balcony and the arms in a round gable; eight windows a floor on the long sides; tile picture, lantern, dormer | Exact shape of the arms, sides seen only from afar |
| Court | Two floors, iron balconies, granite portal, relief, north block with obelisks and arms, gallery beside it, dark roofs | South and west sides, content of the relief |
| Town hall | Flat roofs, pale stone, three green glass bands, grey metal block, letters, flags, gardens | Entrance, west side, roof equipment, designs of the flags |
| Granite manor on the avenue | Square tower with pinnacles, outside stair, long wing, green doors | Outline, placed by eye; the rear |
| Chapel of Santo António | Bare granite, gabled front, sacristy with a bell gable. Door with a broken pediment and four-lobed openings from the description of the municipality | Outline, placed by eye, since the map has only a point |
| New parish church | Cream granite, chequered tile panels with blue borders, green door, triple window, clock stage, belfry, octagonal spire, car parks, forecourt with a white lattice | Height of the tower, about 28 m with the cross; the rear |
| Old church of São Paio | Bare granite, gabled front with a green door, tower on the right | Height, sides |
| Church of Barbudo | White with granite, tower towards the rear with a bulb-shaped top | Height, sides |

The descriptions come from the municipality's website, cm-vilaverde.pt, and from visitors on Google Maps.

## How houses are estimated without the outlines

This only runs when `data/buildings.geojson` is missing.

1. Shops, cafés and offices that are on the map as points get a building around them, since one must be there.
2. The program walks along both sides of each street. Near the centre it builds continuous fronts, with shops below and
   flats above. Farther out it places houses in gardens, and fewer of them the farther they are from a hamlet.
3. A house is only placed where there is free ground: never on a street, a stream, a mapped area or another building.

The result is the same each time the program runs. The number of houses is plausible, but none of them should be taken as
a real one.
