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

The map improves as people add to it. Any building drawn in OpenStreetMap replaces an estimated one here the next time
the data is refreshed.

## Elevation

`data/terrain_srtm1.asc` is a 227 by 170 clip of NASA SRTM 1 arc-second tile N41W009, from the public repository
`U-Shift/Declives-RedeViaria`. It is a plain ESRI grid that any GIS program opens. The program smooths it, then levels it
under streets, streams and pitches so that they are not bumpy.

The heights were compared with known places in the same tile: the library is at 81.5 m, Bom Jesus do Monte at 413 m, Sameiro
at 564 m and Braga cathedral at 192 m.

## Google Maps

Google Maps gave the positions of five places, to check that the model lines up: the library, the town hall, the new and
the old parish church, and Quinta da Praia Verde. The three-dimensional shapes, images and street views of Google Maps
were not used.

## Centre and scale

The centre is the middle of the library's outline (OpenStreetMap way 347382497), at 41.64925280 N, 8.43605065 W. East,
north and up are the axes, in metres. The projection is a flat plane that touches the WGS84 ellipsoid at the library.

## Landmarks

The outlines are mapped. No photo could be viewed while the model was made, so what stands on them follows written
descriptions, and the rest is an interpretation in the style of the region.

| Landmark | Known | Interpreted |
|---|---|---|
| Municipal library, Praça de Santo António | In the former town hall. Library there since 1986, in its present space since December 1995. | Two floors, granite dressings, pediment, balcony, hipped roof |
| Chapel of Santo António | Baroque, 17th to 18th century. Gable roof, façade with pilasters, door with a broken pediment, four-lobed openings, pinnacles and crosses, raised above Avenida António Sérgio. On the map it is only a point. | Its size: 12.2 by 6.7 m |
| New parish church | Slender, one central bell tower, front in bluish tiles | Height of the tower, windows, clock, spire |
| Old church of São Paio | One nave and a chancel, square bell tower at the side, 18th century | Openings and height |
| Church of Barbudo | Outline | Tower and façade |
| Town hall, court | Outline and position | Three floors, windows, flags, granite portico |

The descriptions come from the municipality's website, cm-vilaverde.pt, and from visitors on Google Maps.

## How the estimated houses are placed

1. Shops, cafés and offices that are on the map as points get a building around them, since one must be there.
2. The program walks along both sides of each street. Near the centre it builds continuous fronts, with shops below and
   flats above. Farther out it places houses in gardens, and fewer of them the farther they are from a hamlet.
3. A house is only placed where there is free ground: never on a street, a stream, a mapped area or another building.

The result is the same each time the program runs. The number of houses is plausible, but no single orange house should be
taken as a real one.
