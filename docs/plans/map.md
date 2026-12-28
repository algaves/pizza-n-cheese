# The big map

Sea, islands, sand and bridges around a redrawn city, 16 times today's area. Joins the layout and
the engine proposals; where they differed, this file says what was chosen (section 12). Checked
against commit dac0c01. "Measured" means run with the repository's own code, limits raised;
"calculated" is arithmetic; "guessed" is a guess.

![Plan of the map](map.png)

The dashed square is the first city's whole map. White arrows are the ramps to the beaches and
orange ones the mounds of sand, pointing down. North is up, y down, 9 px = 1 m.

## Decisions (from the user)

- 8960 x 8960 px, today's city redrawn, built in stages that can be played.
- About 682 buildings if the game holds 30 fps, else about 400.
- Buildings turn to face their street from the start, drawn with the nearest of four picture sets.
- Six new types of building came first; the landmarks, barns, greenhouses and villas followed, then
  garages and gas stations.
- The car sinks in deep water, about 60 px from the shore, where the colour changes, and returns to
  the road.
- The ground is style C, "Clean and polished", as it is: no pavings that differ by district.

## 1. In short

| | Today | This map |
|---|---|---|
| Side | 2240 px, 249 m | 8960 px, 996 m, -4480..4480 |
| Chunks of 320 px | 7 x 7 | 28 x 28; 132 of them open sea |
| Land masses, bridges | none | 12, covering 56%; 17 |
| Roads, junctions, lanes | 10, 27, 152 | 75, 221, 932 |
| Lanes, end to end | 43,000 px | 248,000 px |
| Buildings | 26 | 682 |
| Vehicles | 40, everywhere | 48, around the player |

The start stays at 0, 0. By the shortest road at 266 px/s, without turns or traffic: 10 s to the
beach, 15 s to the docks, 19 s to the suburb, 45 s from corner to corner.

## 2. Lands and districts

| Land (ground) | District | Character | Memorable spot |
|---|---|---|---|
| **Old Crust** (paving) | Old Quarter | small tilted blocks, alleys | Dough Square, the start |
| | Downtown | offices of 4 floors, apartments of 3 | the 8 lanes of Provolone Avenue |
| | North Town | terraces cut by a diagonal | Basil Green, a wood with a pond |
| | The Crescent | hotels, ice cream, flats, 200 px of sand | the promenade, Breadstick Pier |
| | East Side | flats and shops | the palm drive over the sea |
| | Brine Docks | docks and stacked containers | container piers with cranes |
| | Dough Point | homes on a headland | view of the keys |
| **Basil Heights** (meadow) | Hills | winding roads, firs | the bends of Thyme Pass |
| | Farms | strips of wheat and basil, barns, greenhouses | two windmills |
| | Cumin Hill (grass) | loops of houses | Lake Broth in its ring, the arena |
| **Olive Links** (grass) | | golf: six greens | the clubhouse |
| **Saltine Bar** (paving) | | containers on a long bar | half way on the causeway |
| **Caraway** (grass) | | fishing village in a ring road | jetties, a far lighthouse |
| **Wafer Field** (meadow) | | airfield | driving on the runway, 2080 px |
| **Shallot, Pearl, Caper Key** (grass) | | villas and palms | the curved bridges |
| **Crouton** (meadow) | | one stop between two bridges | |
| **Sage Rock, Pepper Rock** (gravel) | | no road | the lighthouse |

The land is flat everywhere: the hills are only bends, firs and darker grass. The sea and the sand
lie lower (`elevation.md`).

## 3. Roads and bridges

| Rank | Roads | Kind, width |
|---|---|---|
| Coast highway | Crust East, North, West | avenue, 4 lanes, 178 (north), 184 (west) and 188 px (east) |
| Spine | Calzone Avenue | avenue, 4 lanes, 176 |
| Grand streets | Mozzarella Boulevard; Provolone Avenue; Saffron Street; Oregano Diagonal | 200, 4 lanes with a median; 344, 8 lanes; 196, 4 lanes one way; 120, 2 lanes |
| Country | Rosemary Road (12,400 px), Basil Drive, Cumin Road, Saltine Causeway, Shallot Way, Caraway Road | street, 104 |
| Streets and lanes | the rest; bays on Fennel, Sorrel and Market Streets | street, 98 to 122 |
| Alleys, one way | Crumb, Saucer and Ladle Alley, Arrivals Way | 1 lane, 64 and 70 |

Every junction joins exactly two roads **at right angles**, so today's traffic code can drive it as
it is. Streets bend between junctions, not in them.

Where many turn left across who comes against them, the level splits the green between the two ways
(`split <x> <y>`, from `SPLITS` in `places.py`): each has a second to itself.

A bridge is any road over the sea. All are flat: none passes over another road.

There are two kinds. Nine stand **on supports**, rows of posts in the water, and no boat passes. A
**clear span** has none, and boats sail under it: the level names a point on each (`span <x> <y>`,
from `SPANS` in `places.py`). Clear are 3, 4, 6, 7, 8, 10, 11 and 15 of the table. The patrol boat
and a launch in Crescent Bay sail under some.

| # | Road | Between | From (x, y) | To | Length | Width |
|---|---|---|---|---|---|---|
| 1 | Rosemary Road | Olive Links, Basil Heights | -3229, -3006 | -3095, -2091 | 928 | 104 |
| 2 | Cumin Road | Basil Heights, Wafer Field | 941, 3415 | 1745, 3255 | 827 | 104 |
| 3 | Barley Road | Old Crust, Basil Heights | -1933, 923 | -2499, 1283 | 686 | 104 |
| 4 | Ferry Road | Old Crust, Saltine Bar | 516, -2607 | 803, -3210 | 672 | 104 |
| 5 | Saltine Causeway | Saltine Bar, Caraway | 2077, -3499 | 2709, -3562 | 637 | 104 |
| 6 | Saltine Causeway | Olive Links, Saltine Bar | -687, -3464 | -97, -3512 | 598 | 104 |
| 7 | Calzone Avenue | Basil Heights, Old Crust | -2707, -383 | -2135, -290 | 589 | 176 |
| 8 | Rosemary Road | Old Crust, Olive Links | -1262, -2508 | -1137, -3049 | 559 | 104 |
| 9 | Spoon Road | Old Crust, Basil Heights | -744, 2262 | -788, 2662 | 403 | 110 |
| 10 | Cape Road | Old Crust, Wafer Field | 2978, 2297 | 2975, 2687 | 390 | 104 |
| 11 | Shallot Way | Caper Key, Old Crust | 2208, 2191 | 2476, 1964 | 352 | 104 |
| 12 | Shallot Way | Shallot Key, Pearl Key | 615, 2220 | 870, 2071 | 296 | 104 |
| 13 | Caraway Road | Crouton, Caraway | 2986, -2953 | 3174, -3140 | 265 | 104 |
| 14 | Shallot Way | Old Crust, Shallot Key | 102, 1829 | 186, 2037 | 225 | 104 |
| 15 | Shallot Way | Pearl Key, Caper Key | 1637, 2093 | 1784, 2188 | 175 | 104 |
| 16 | Key Link | Shallot Key, Basil Heights | 231, 2534 | 257, 2705 | 173 | 98 |
| 17 | Caraway Road | Old Crust, Crouton | 2761, -2550 | 2796, -2677 | 132 | 104 |

Every bridge lands on a wall, never on sand, and begins after the junction: every crossing has 50 px of land around it.

### Beaches and ramps

Every sandy coast is at least 150 px deep, from the land's edge to the water, except its last 220 px
at each end, where it narrows to a sea wall. The beaches grew into the sea: no street or building
moved. Where a channel or a bridge has no room for that, the coast is a wall.

| Beach, its middle | Length | Least depth before, now | Ramps: x, y, degrees; nearest street |
|---|---|---|---|
| Old Crust north west, -1783, -2522 | 1029 | wall, 183 | -1561, -2443, 231; Crust West |
| Old Crust east, 3860, 291 | 1313 | 70, 165 | 3750, -58, 16; Crust East |
| The Crescent, 1328, 1409 | 2317 | 124, 192 | 2147, 1401, 112; 1438, 1197, 98; 548, 1281, 76; Crust East |
| Old Quarter west, -2210, 380 | 1098 | 60, 153 | -1972, 131, 194; Crust West |
| Farms east, -2472, 660 | 1060 | 60, 165 | -2624, 831, 18; Rosemary Road |
| Bay of Yeast, -328, 2725 | 634 | 70, 164 | -262, 2917, 265; Rosemary Road |
| Farms west, -4208, 924 | 2176 | 80, 160 | -4092, 447, 169; -4084, 1179, 179; Basil Drive |
| Olive Links, -2202, -2950 | 2044 | 70, 160 | -2297, -3147, 84; -1600, -3222, 80; Rosemary Road |
| Wafer Field, 2475, 2510 | 745 | 50, 177 | 2582, 2679, 259; Air Loop |
| Caraway, 3766, -3044 | 1224 | 80, 165 | 3846, -3235, 89; Net Loop |
| Shallot Key, -229, 2439 | 1025 | 35, 172 | -25, 2420, 146; Key Link |
| Pearl Key, 1267, 2431 | 994 | 35, 170 | 1403, 2229, 70; Shallot Way |

Walls now, sand before: both ends of The Crescent, by Shallot Way; Basil Heights at Barley Road and
south of it, and around Key Link; Olive Links between bridges 6 and 8 and at its west end; the west
end of Wafer Field's beach and the coast by Cape Road; Caraway where bridge 13 lands; all of Crouton
and Caper Key; the north of Shallot Key; the north, east and west of Pearl Key.

All these ramps are 160 px long and 90 wide. A ramp starts on ground that a car reaches from a
street, ends on sand, and has nothing solid, no pier and no lamp in its way. All piers are
wood, and planks are laid only as piers: the promenade behind the Crescent's wall is paved.
No tree, lamp or parasol stands on a pier or in the 100 px straight before it (`props.py`).

**Mounds of sand** (`ramp ... sand`) are open ways up where the wall stops: near the ends of the
beaches and beside piers, often two side by side. Each beach has one to four by its length, the
Crescent five. A piece of wall stays beside a ramp of concrete where there is room. The same
rules hold; a mound may end nearer to a pier, but its crest keeps out of the cells of the height
field that the pier touches. Ramps and mounds are 47 of the 48 that `PC_MAX_RAMPS` allows.

| Beach | Mounds: x, y, degrees, length, width | Nearest streets |
|---|---|---|
| Old Crust north west | -1750, -2267, 220, 125, 135; -1649, -2362, 229, 162, 110 | Crust West |
| Old Crust east | 3712, 67, 15, 121, 115; 3681, 225, 26, 145, 140; 3599, 529, 44, 137, 109 | Crust East |
| The Crescent | 689, 1253, 92, 130, 110; 872, 1220, 86, 150, 138; 1026, 1198, 92, 136, 122; 2307, 1483, 94, 138, 117; 327, 1362, 73, 168, 117 | Crust East |
| Old Quarter west | -2052, 650, 191, 137, 109; -2045, 522, 197, 138, 120; -2007, 264, 172, 142, 123 | Barley Road, Crust West |
| Farms east | -2679, 315, 357, 136, 111; -2692, 524, 1, 130, 112; -2644, 705, 355, 127, 115 | Rosemary Road |
| Bay of Yeast | -452, 2882, 264, 129, 130 | Rosemary Road |
| Farms west | -3982, 1656, 140, 131, 120; -4015, 1539, 194, 137, 121; -4011, 852, 187, 138, 138; -4080, 206, 199, 136, 122 | Basil Drive |
| Olive Links | -1437, -3196, 84, 133, 119; -1719, -3164, 77, 129, 116; -2413, -3099, 88, 128, 116; -2850, -2980, 126, 124, 117 | Saltine Causeway, Rosemary Road |
| Wafer Field | 2458, 2748, 221, 133, 123 | Air Loop |
| Caraway | 3675, -3193, 65, 122, 117; 3513, -3118, 86, 126, 131; 3306, -3116, 50, 121, 80 | Net Loop |
| Shallot Key | -57, 2337, 200, 121, 96 | Key Link |
| Pearl Key | 1185, 2256, 94, 123, 115 | Shallot Way |

## 4. Level format

**This section is the contract** between `tools/map/`, which writes the files, and the parser. What
exists today keeps working: `zone`, `road`, `parked`, `traffic` and the old `building` line. A file
without `sea` reads exactly as now. Seven statements are new:

```
sea
    At most once. Outside every island is water, not paving.
island <surface>
    <x> <y> [<beach>]      one point per line, 3 to 64
close
    A land mass: a closed curve, as a road's. beach is how deep the sand is
    at that point, in pixels, 0 unless said; between two points it changes
    evenly. The curve is the waterline.
area <surface> [stone]
    <x> <y>                3 to 64
close
    A closed curve of another ground on the land. It does not show over the
    sea, so it may reach past the coast. stone gives it the border of a park.
path <width> <surface>
    <x> <y>                2 to 64
end                        or close
    A strip along a curve, square at its ends. No street: no kerb, no
    traffic, no junctions. It does show over the sea: that is a pier.
building <name> <x> <y> [angle <degrees>]
    By its middle. The name is one of DESIGN.md, "Buildings", colours included
    (bakery_cafe), and gives the size and the floors.
prop <kind> <x> <y> [<degrees>]
    By its foot.
item <fuel|wrench|helm> <x> <y>
    For the player to drive over. `tools/map/items.py` places them:
    fuel and wrenches along the streets, a helm above each ramp.
ramp <x> <y> <degrees> <length> <width> [sand]
    From the land down to the sand. x, y is the middle of its upper end;
    degrees point downhill, clockwise from east. sand makes it a mound.
```

- **Degrees** are whole, 0 to 359, clockwise on screen. A building at 0 faces south, at 90 west, at
  180 north, at 270 east, as for `parked`. **The prototype of turned buildings counts the other
  way** (counter clockwise, 90 is east): one of the two must change before E6. A lamp's degrees are
  the travel of the lane beside it, 0 for east. Trees have none.
- **Old and new `building`** differ in the first word: a number is the old one.
- **What is on top** at a point: building, road, then the last of `zone`, `area` and `path` in the
  file that covers it, island (sand within its beach), sea. So an `area` that reaches over a beach
  hides its sand: keep every one behind the land's edge. `check_level.py` looks for it.
- **Longest statement** today is 9 words and 128 characters: enough.

### Surfaces

One table in `level_kind.c`: word, terrain, picture, paint. It replaces `PC_ZONE.paved`; `zone`
takes the same words.

| Word | Grips as | Picture `ground/` | Painted by the bake |
|---|---|---|---|
| `asphalt`, `dirt`, `gravel`, `grass`, `sand`, `mud`, `water`, `ice`, `paving` | as today | same names | as today |
| `meadow` | grass | `meadow.png` | |
| `fairway`, `green` | grass | same names | mown stripes |
| `bunker` | sand | `bunker.png` | |
| `wheat`, `crop` | dirt | same names, over `dirt.png` | rows along the path |
| `concrete` | asphalt | `concrete.png` | joints of slabs |
| `quay` | asphalt | `quay.png` | coping and tyres where it meets water |
| `planks` | asphalt | `planks.png` | |
| `runway` | asphalt | `concrete.png`, darker | `runway_marks.png`, from the path's own along and across |
| `lot` | asphalt | `asphalt_wang.png` | bays 44 px deep on both sides, 24 px wide, across the path |

Not words, but found by distance: the sea (`sea.png`), shallows (`shallows.png`), foam (`foam.png`),
wet sand (`sand_wet.png`), a bridge's deck (`concrete.png`, `joint.png`) and rail (`railing.png`,
`railing_side.png`). The pictures and the reference rules for all this paint are the style's own;
their tiling, colours and light are in `DESIGN.md`.

### Kinds of prop

| Kind | Picture | Solid | Drawn |
|---|---|---|---|
| `basil`, `fir`, `palm` | `tree_<kind>*.png` | pot, octagon of 7 px radius | base and shadow under the vehicles, canopy over them |
| `lamp`, `lamp_double` | `street_lamp*.png` | post, 3 px radius | over the vehicles, as signals |
| `parasol` | awaiting art | no | in the bake |
| `boat`, `ship` | by place: `boat_*.png`, `ship_*.png` | against what sails (`PC_WORLD.boats`) | on the sea, under the walls and decks |
| `crane` | `crane.png` | no | with the canopies |

A kind that awaits art is read and not drawn.

The engine now places trees and lamps by rules at load (`place_props.c`), which suits a level
without `prop` lines. **A level with any `prop` line gets those alone**: on this map the rules would
not know piers, beaches, farms or the woods. Its `PC_PROP.angle` already means what is said above.

## 5. The shore, and sinking

From the signed distance to the waterline, positive on land:

| Distance | Terrain | Look |
|---|---|---|
| over `beach` | the island's | |
| 0 to `beach` | sand, below the land's wall | wet within 28 px |
| 0 to -60 px | water, shallow, as today's fords | shallows; foam at the line and a thinner wave at -21 |
| beyond -60 px | **sea**, new, a ninth `PC_TERRAIN_TYPE` | deep |

- **Grip and picture must change at the same 60 px**, wandering together by the same noise.
- **Wet sand** is paint only. Terrain of the sea to start from: grip 0.3, stiffness 0.3, rolling
  0.10, drag 60, slide 0.2, damping 4. `PC_TERRAIN_MAP` gets an `outside`, so that past the grid is
  sea too, not asphalt.
- **The car sinks** when its middle has been in the sea for 180 steps (1.5 s): it is put, standing,
  on the nearest free point of a lane, facing along it. The search exists (`traffic_recover.c`,
  `world_traffic.c`). `PC_WORLD.sunk` tells the scene, for a splash; the camera must jump with it.
- **Traffic** knocked into the sea is stuck at once, and may be taken away after the same 1.5 s even
  in sight; its new place is still out of sight. **Loose bodies** stop where they are.
- **Bridges:** `pc_get_level_spot` sets `bridge` where a road lies over water. Rails are thin static
  boxes along both edges, a piece every 64 px in a curve, found at load from the road's samples. No
  rail may cross a junction or reach over land. Piers have none: one can drive off.
- **Under a clear span** there are two floors at one place: up on the deck, as anywhere, and below.
  `spans.c` says what is on each, and the player's own height tells which is his. Neither rails nor
  traffic touch who is below.

## 6. Buildings

`DESIGN.md`, "Buildings", rules sizes and looks. The level names types only, so a new size there
must be changed in `tools/map/buildings.py` too, and the levels written again.

| Type | Count | Type | Count | Facing south only | Count |
|---|---|---|---|---|---|
| `bakery`, 5 names | 198 | `terrace`, 3 names | 17 | `villa`, `greenhouse` | 5 each |
| `house`, 3 | 165 | `office`, 3 | 17 | `barn`, `garage` | 4 each |
| `flats`, 2 | 81 | `dock`, 2 | 12 | `gas_station` | 3 |
| `containers`, 3 | 70 | `plain_butter` | 10 | `windmill`, `lighthouse` | 2 each |
| `apartments`, 3 | 42 | `hotel` | 6 | `arena`, `terminal`, `hangar` | 1 each |
| `bakery_gelato`, `bakery_ices` | 26 | `pizzeria`, `market`, `clock` | 4, 2, 1 | `clubhouse`, `dancehall`, `tower` | 1 each |
| | | | | **All** | **682** |

- **Counts move** when a street, a size or the picture budget does. `warehouse` is not used: its only
  set with three buildings gave way to the budget.
- **South only:** these have no other set. A barn, greenhouse or villa on a street that faces another
  way is drawn with the light wrong: the villas in the keys, two barns by 49 and 57 degrees. The
  generator puts all greenhouses and two of the barns where they face south (`MOVED` and `REBUILT` in
  `places.py`), and turns none away from its street.
- **Turned drawing.** The footprint, walls, awnings, blocks and roof are built in the building's own
  frame and turned; a wall is seen if its normal points at the car. The set of pictures is the
  nearest of `<name>` (0), `_W` (90), `_N` (180) and `_E` (270), turned by what is left, at most 45
  degrees; exactly between two, the generator counts the one further clockwise. `_E` and `_W` have
  their sides swapped, so theirs is the footprint turned a quarter. A set that is missing falls
  back to the same name facing south, with the light wrong, and that one to any set of the type.
- **Order** (`building_view.c`): two turned rectangles are told apart by a line that separates
  them, one of their eight sides; the one on the viewer's side is drawn later.

### Garages and gas stations

Yellow marks on the plan: `G` a garage, `F` (fuel) a gas station. `SERVICES` in `places.py` has them.

| Type | x, y | Angle | Street before it | District | From stage |
|---|---|---|---|---|---|
| `garage` | -390, -605 | 3 | Calzone Avenue | North Town, by the start | 1 |
| `garage` | 2835, -1688 | 4 | Brine Lane | Brine Docks | 1 |
| `garage` | 2818, 2775 | 2 | Air Loop | Wafer Field | 3 |
| `garage` | -3548, 2388 | 1 | Quince Lane | Cumin Hill, by the farms | 4 |
| `gas_station` | -147, 893 | 0 | Crust East | Old Quarter, south of the start | 1 |
| `gas_station` | 2819, -1386 | 0 | Tarragon Street | Brine Docks | 1 |
| `gas_station` | -1036, 2746 | 0 | Rosemary Road | Cumin Hill | 4 |

- **The forecourt** of a gas station is 107 px deep, from the shop to the road's edge, and has a
  concrete `path` 150 px wide. Buildings, solid props, lamps and parked vehicles stay out of 200 px.
  A garage has 26 px of concrete, 110 wide, and 124 px clear. `FORECOURTS` in `buildings.py` has the
  numbers; `check_level.py` ends with status 1 if something stands there or the road is not reached.
- **The canopy** is not in the level: the game puts it 100 px south of the shop's middle. Its roof
  ends 2 px before the road.
- **No gas station at the airfield or in the north:** no street there has the depth for it, facing
  south within 5 degrees. The nearest are in Cumin Hill and in Brine Docks.
- They took the place of 14 other buildings; the seven next most important ones of the plan came in, so there
  are still 682.

### The budget of pictures

A **set** is the pictures of one name in one facing. All sets together may take **100 MB decoded and
25 MB of web download** (set by the developer). A set takes 0.17 to 1.18 MB to download and 0.44 to
3.4 MB decoded. Roofs have 4 texels per pixel, those of `arena`, `terminal` and `hangar` 2.

**The levels use 53 sets of 44 names: 24.72 MB to download and 66.2 MB decoded**, measured on the
files. There is room for one small set more.

- **`SHOWN` in `tools/map/pictures.py`** says which facings each name is used in, and `REPLACED` which
  type stands where a type has no set. `build_level.py` measures the files and ends with status 1 if
  one is missing or a limit is passed.
- **What gave way to the landmarks, barns, greenhouses and villas, then to the garage and the gas
  station** (the last row):

| Set | Buildings | Now |
|---|---|---|
| `office_navy_W` | 4 | `apartments_blue_W` |
| `apartments_blue_N` | 5 | `plain_butter_N`: three floors too, where a house would break the row |
| `dock_N`, `dock_navy_E` | 5, 5 | `containers_green_N`, `containers_E`: flats do not suit a harbour. Two of the ten, in the farms, became greenhouses |
| `bakery_ices_E`, `bakery_gelato_S` | 7, 5 | `bakery_E` and `bakery_cafe_E`, `bakery_flowers_S` and `bakery_tools_S` |
| `warehouse_W` | 3 | two barns, and a `dock_navy_W` at the airfield |
| `plain_E`, `plain_dusk_S` | 6, 3 | `apartments_E`, `apartments_mint_S`: three floors too. Dropping four sets of shops, houses and containers instead would leave 84 buildings in rows of three or more alike; this leaves 32 |

- **The list** is written beside the levels as `building_sets.txt`: name, facing, buildings, first
  stage, MB.
- **Smaller roofs:** `--texels 2` lists what would fit if every roof had 2 texels per pixel: 95 sets,
  24.0 MB (estimated). Most of the extra ones do not exist.

## 7. Traffic

- **48 vehicles kept around the camera**, not 48 in the whole map: one for 5000 px of lane would
  look empty.
- `_pc_add_traffic` places them within 1600 px of the start. `_pc_relocate_traffic` gets a third
  reason to move a vehicle: over 2200 px from the camera. Its new place is 1000 to 1600 px away. The
  view reaches 816 px, so neither end is seen (up to 16:9).
- `choose_place` must sum only the lanes near the ring. Trying lanes of the whole map at random
  works, but wastes nine tries of ten (measured).
- At speed the road ahead empties: prefer places ahead of the camera. To tune in the game.
- On a small island the ring may hold no lane. Then nothing moves, which is right.
- **Not needed: oblique junctions.** Under about 85 degrees a turn gets tighter than the 45 px that
  vehicles can follow (measured). `tools/map` keeps every crossing square instead.

## 8. The index of what stands still

For each 320 px cell, the statics that reach into it. The trees (in the working tree, not
committed when this was written) already send every search of the simulation through one function,
`_pc_find_obstacles` in `world_obstacles.c`, which still loops over all. **The index goes inside it**:
no new way to search. There will be 682 buildings, some 653 trees, 311 signals and the rails of 17
bridges. All who look for statics must use it:

| Who | Finds with the trees | Must find |
|---|---|---|
| The solver's near set, `world_obstacles.c` | buildings, trees | also rails, and posts if they become solid |
| The sensor, `world_step.c` | the same | the same |
| **Traffic off its lane**, `look_along` in `traffic_recover.c` | the same | the same |
| A free place, `is_free` in `world_traffic.c`, and the sunken car's | vehicles and bodies only | all |
| The bake, `ground_at.c` | loops over buildings, zones, roads | what is near the chunk |
| Drawing: roofs, walls, canopies, lamps, lights | loops over all | what is in sight |

- `is_near` there takes buildings as unturned boxes: E6 must change it.
- Its order must not depend on the path driven: two runs have to give the same world.
- Pots and posts are bodies made when needed (`_pc_get_obstacle`), not stored ones of 192 bytes.
- `_PC_SCRATCH` holds at most `_PC_MAX_OBSTACLES`, 128, near statics.
- Signals' posts are not solid today. Making them so is one more line here.
- `PC_MAX_CONTACTS` stays 128: solid props stand at least 34 px apart in the levels.

## 9. Ground on demand

Baked whole, the map would take 791 MiB and minutes. A pool of textures follows the camera instead.

- **Pool:** 81 slots, a 9 x 9 window, 83 MiB. If memory is short, 49 slots (50 MiB, as today),
  enough but for the widest zoom. All open sea shares one texture, so `sea.png` tiles plainly and has
  no stains there.
- **Baking:** `pc_bake_chunk_rows` does a few rows of blocks. Two in each fixed step make 3.6 chunks
  a second. Which cell is next depends only on the camera, and is a pure module, `ground_cache.c`.
- **A chunk gets only what is near it** (measured: same pixels, 80 ms for a city chunk however large
  the map; 184 ms without).
- **A cell not ready** shows a 32 x 32 texel stand-in from the tile grid: blurry, never a hole.
- **At load** only the 9 cells in sight are baked: about 1 s, where the game takes 4 s today.
- `_pc_classify_block` must know the shore's band, the rails' reach and every surface that is
  painted. A kind for the shore, as lanes have, saves the slow path along 73,000 px of coast.

**Must be measured before anything is built on it** (nobody has): the frame on the CPU renderer and
on the web while chunks bake, the cost of filling a texture, and the bake's speed in WebAssembly.
Drive flat out across today's city, at 640 x 480.

| Result | Then |
|---|---|
| Under 33.3 ms on the CPU renderer | go on |
| Over, only while baking | one row a step, and more stand-ins |
| Over on the web alone | bake at half the texels there |
| Over even when standing | the buildings or the tops, not the ground: see section 10 |

## 10. Budgets

### Limits

| Constant | Now | The map uses | Set to |
|---|---|---|---|
| `PC_MAP_SIDE` | 224 | 896 | 896 (803 KB) |
| Level text, the scene's and the tests' | 16,384 | 91,643 | 262,144 |
| `PC_MAX_ROADS` | 24 | 75 | 128 |
| `PC_MAX_ROAD_POINTS` | 64 | 105 | 128 |
| `PC_MAX_ZONES` | 64 | 0 | 64 |
| Islands, areas, paths | none | 12, 32, 59 | 16, 64, 96 |
| Samples of all their curves, 16 px apart, one pool | none | 8100 | 12,288 |
| Points in one outline (`PC_MAX_SHAPE_POINTS`) | none | 64, Old Crust | 64 |
| Ramps and mounds | none | 47 | 48 |
| `PC_MAX_BUILDINGS` | 64 | 682 | 768 |
| `PC_MAX_PROPS` | 1024 | 1407 | 2048 |
| `PC_MAX_JUNCTIONS` | 64 | 221 | 320 |
| `PC_MAX_TRACKS` | 512 | 2867 | 4096 |
| `PC_MAX_TRACK_POINTS` | 8192 | 37,600 | 65,535, so `uint16_t` stays |
| `PC_MAX_LIGHTS` | 128 | 311 | 512 |
| `PC_MAX_PARKED`, `PC_MAX_TRAFFIC` | 16, 48 | 5, 48 | as they are |

`PC_WORLD` grows to about 2 MB: `tests/test_physics.c` must stop holding it on the stack.
`traffic_map.c` puts two arrays of junctions there too. `pc_apply_level` takes 7 to 11 s (measured on
a busy machine) until each cell of the tile grid gets only what is near it, and `_pc_add_turns`
looks at each junction's lanes and not at every pair of the map's.

### The frame, on the CPU renderer at 30 fps

12 to 20 ms go to a frame with the new buildings on small test levels, up to 10 to baking in a city
(calculated). That leaves 3 to 11 for more vehicles, smoke and props.

**What counts is what is in sight, not the total** (calculated from the levels):

| At most in sight | 306 px, standing | 489 px, at speed | 816 px, zoomed out |
|---|---|---|---|
| Buildings, of 682 | 14 | 24 | 58 |
| Buildings, of 400 | 10 | 18 | 39 |
| Canopies | 17 | 36 | 75 |
| Lamps | 8 | 15 | 33 |

- **Buildings.** Going down to 400 takes away a third in the worst place, and costs nothing to try:
  `build_level.py --buildings 400`. Measure at Tin Street (-181, 754) and Thyme Row (-379, -1608).
- **Canopies** are the dearest prop: about 0.4 ms each at speed and 1 ms standing (calculated from
  measured sizes). In Basil Green that alone is over the whole frame. So the CPU renderer draws the
  few nearest the car and the others only as pots. `draw_trees.c` has such a limit; 4 to 8
  canopies is what this budget leaves. The GPU draws all, from one atlas.
- **Lamps:** the nearest 12 on the CPU renderer.

## 11. Stages

Each leaves a game that works, and is one commit or a few. New files go in `CMakeLists.txt`; those
of the bake and `shore_find.c` in its `-O2` list too.

### The engine

| # | Stage | Files | Tests |
|---|---|---|---|
| E1 | **Ground on demand**, on today's level. Ends with the measurement of section 9 | `bake_ground.c`, `bake.h`, `drive_scene_ground.c`, `draw_terrain.c`; new `ground_cache.c`, `bake_cull.c` | `bake`: rows in parts are the same as whole; new `ground_cache`: never gives up a cell in sight, same path same cells; `scene` |
| E2 | **Limits, the index**, tile grid and turns by what is near | `level.h`, `world.h`, `traffic.h`, `world_level.c`, `traffic_turn.c`, `world_obstacles.c`, the rest of section 8 | `buildings`, `recover`; new case: the index finds the same as a loop over all. `physics-reviewer` |
| E3 | **Style C and surfaces** | `assets/ground/`, `level_kind.c`, `bake_*.c` | `bake`, `level` |
| E4 | **Sea, islands, areas, paths, the shore** | `level_parse.c`, `level_statement.c`, `ground_at.c`, `bake_blocks.c`, `terrain.h`, `src/physics/terrain.c`; new `shore_find.c`, `bake_shore.c` | new `shore`: sign and size of the distance, bands, order of what covers; a level without `sea` is unchanged. `terrain`, `ground` |
| E5 | **Sinking** | new `world_water.c`; `world_step.c`, `world_traffic.c`, `drive_scene.c` | new `water`: sinks and returns, twice the same; never onto a vehicle |
| E6 | **Buildings by type, at any angle** | `level_statement.c`, `world_buildings.c`, `ground_at.c`, `building_view.c`, `draw_buildings.c` | `buildings`: colliders, spots and order when turned; `scene` |
| E7 | **Traffic around the camera** | `world_traffic.c` | `traffic`, `junctions`; new case: a moving camera, nothing moved in sight |
| E8 | **Bridges**: deck, rails, shadow | new `level_bridges.c`, `world_rails.c`; `world_hits.c`, `damage.h`, `ground_at.c`, `bake_paint.c` | new `bridges`: the car cannot leave, rails clear of lanes |
| E9 | **Props from the level**, on top of the rules there are | new `level_props.c`; `place_props.c`, `draw_trees.c`, `draw_lights.c` | `level`: a file with `prop` lines gets those alone, none on a road; caps on the CPU renderer |

E3 to E7 can go on in parallel after E2, on small test levels.

### The levels

`tools/map/build_level.py` writes one file for each stage; each has all of the one before. A road is
in a stage once every land it touches is, so no stage has a dead end.

| Level | Adds | Roads, junctions | Buildings | Bridges | Needs |
|---|---|---|---|---|---|
| L1 `stage_1_old_crust` | the main island, its beach and promenade | 37, 134 | 448 | 0 | E1 to E7 |
| L2 `stage_2_keys` | the three keys, both rocks | 39, 141 | 454 | 11, 12, 14, 15 | E8 |
| L3 `stage_3_wafer_field` | the airfield | 43, 147 | 477 | 10 | |
| L4 `stage_4_basil_heights` | hills, farms, suburb, golf | 69, 210 | 637 | 1, 2, 3, 7, 8, 9, 16 | |
| L5 `stage_5_north` | Saltine Bar, Crouton, Caraway | 75, 221 | 682 | the last five | |

The files name every prop from L1 on. Until E9 the parser may skip `prop`, or write the levels with
`--no-props`. L1 alone has the busiest place of the map, so **E1 and L1 decide between 682 and 400**.

### The shipped level and the tests

Today's level is a fixture as well: `traffic_map` demands its 27 junctions and 152 lanes, and
`level` a closed road, which L1 and L2 do not have. **Move today's file to `tests/city.txt`** for
those, and give the shipped level its own test: it parses, is under every limit, all lanes reach each
other, no turn under 45 px, buildings and props clear of roads. `level`'s `is_clear` also keeps free
a wall that is long gone, and must turn with the building.

## 12. Where the proposals differed

| Question | Chosen | Instead of |
|---|---|---|
| Size | 8960 px | 6720 |
| Crossings | square, today's traffic code | oblique ones, 70 to 110 degrees: more engine work |
| Buildings | any angle at once, four sets of pictures | four facings first, angles later |
| Limit of buildings | 768, with an index | 448 |
| Shallow water | 60 px | 30 |
| Beach | a depth at each point of the coast | one for the whole island |
| Piers, runways, car parks, fields | `path` with a surface | a road kind for each, a `lot` statement, turned rectangles |
| Rows of lamps and woods | the script writes every prop | `row`, `line` and `scatter` rules in the engine |
| Zebra crossings | style C paints them at every square crossing where the other road goes on | a `crossing` word |
| Looks of bridges | one, the style's red rail | three |
| Plaza mosaics, a paving for each district | none | `tiles` |
| Track indices | 16 bits: 37,600 points | 32 |
| Order of the levels | main island, keys, airfield, hills and suburb, north | suburb before the airfield: it left dead ends |
| Source of the level | the script | the text file |

## 13. The generator

    python3 -B tools/map/build_level.py OUT_DIR [--buildings N] [--no-props]
        [--texels 2]

Needs only Python 3.8, and takes half a minute to some minutes. Edit the sketch, never what it writes:

| File | Has |
|---|---|
| `coasts.py`, `streets.py`, `places.py` | the drawing: land, roads, grounds, piers, ramps, landmarks, stages |
| `plots.py` | the first coasts: rows of buildings are laid out on them, so that a new coast moves none |
| `ramps.py` | the checks of ramps and mounds |
| `buildings.py`, `props.py` | types, sizes and forecourts, the mix of each district, rules for trees and lamps |
| `pictures.py` | the building pictures that are used, their budget and its list |
| `clearance.py` | the room that trees, posts and cranes need from roads, corners and walls |
| `afloat.py` | open water around every boat and ship, and the cranes' feet on their piers |
| `sea_routes.py` | the ways of the boats that sail, and their checks: room, bends, under clear spans alone, apart from each other and from what is moored |
| `settle.py` | bends the streets until every crossing is square |
| `ground.py`, `curves.py` | what is land and free; the game's curve |
| `check_level.py` | crossings, short lanes, dead ends, overlaps, solid props in the way, forecourts, the depth and the sand of every beach, counts |

It ends with status 1 if a check fails. The game's `traffic_map` and `junctions` tests are still the
judges: run them on every new level.

### Results on the levels as written

The game's own tests, in a copy of commit 94887ca with the limits raised and turned buildings added.
`junctions` drives 48 vehicles for three minutes and allows no contact.

| Level | `traffic_map`: junctions, lanes, lights | Tightest turn | `junctions`: hits spread, within 1600 px, packed in 800 px | Longest wait |
|---|---|---|---|---|
| L1 | passed: 134, 637, 281 | 45.02 px | 0, 0, 0 | 21 s |
| L2 | passed: 141, 667, 291 | 45.02 | 0, 0, 0 | 26 s |
| L3 | passed: 147, 686, 294 | 45.02 | 0, 0, 0 | 29 s |
| L4 | passed: 210, 896, 307 | 45.09 | 0, 0, 0 | 23 s |
| L5 | passed: 221, 932, 311 | 45.09 | 0, 0, 0 | 26 s |

- **Little margin on turns:** the limit is 45. Widening Crust West from 184 to 188 px gave 44.34 in L1
  to L3, though the generator found nothing wrong. Run `traffic_map` after any change to a street.
- **One hit in an earlier run:** L2, kept within 1600 px, with Crust West 178 px wide. It has not come
  back since, and its cause was not looked for. Watch for it in E7.
- **`level` fails, as expected.** It has checks made for the first city: a closed road (L1, L2), three
  parked vehicles (L1, L2), a parser case for 64 points in a road, and `is_clear`, which ignores a
  building's angle and keeps a lost wall free. The generator checks turned buildings against roads and
  each other, and found no overlap.
- **A step** takes 0.18 to 0.23 ms with 448 to 682 buildings, without an index.
- **The engine of commit 0913d5f** reads the levels as they are now, with garages and gas stations.
  `test_map` (which reads the shipped level) and `junctions` pass on all five: 0 hits, at most 25 s
  standing. `traffic_map` gives the tracks above and fails only its two fixed counts of
  `tests/city.txt` (27 junctions, 152 lanes). Every forecourt is free of buildings, props, signals and
  parked vehicles, and touches its road.
- **With the wider beaches and the ramps**, on the engine with real heights (72b2093): all its
  tests pass on L5; `map`, `junctions` and `water` pass on all five, 0 hits, at most 25 s standing;
  `traffic_map` as above. `map`, `water`, `level`, `scene`, `bridges`, `limits` and `recover` pass
  again on d1f09d8. With the mounds and the junctions moved inland, on 7856b7d: the same, and the car
  climbs all 46 ways from three places at the foot of each. There the car drives down and back up each of the 16 ramps, from a standstill.
- **Not checked** in the first copy: anything on screen, on either renderer or the web; ground on demand; `sea`,
  `island`, `area`, `path` and `prop`, which the copy leaves out; props and rails as obstacles; the
  relocation of section 7, which the copy only imitates.

## 14. Risks

- **The CPU renderer and the web**, until E1 is measured. Everything else here was at least computed.
- **Building pictures are at their limit:** a new set must take the place of another. 198 shops in two
  names for each facing will look alike.
- **Light on turned buildings** is up to 45 degrees wrong. Nobody has seen how much it shows.
- **The order of turned buildings** may form a ring of three around the viewer; today's rule falls
  back to distance.
- **Vehicles leaving the ring at speed** may leave the road ahead empty, or bunch up behind.
- **Long roads** with few sights: Rosemary Road and Basil Drive need lay-bys and views.
- **Two sources of a type's size:** `DESIGN.md` and `tools/map/buildings.py`. A test that reads the
  shipped level with the engine's own table catches a building that reaches a road.
- **Not drawn anywhere yet:** aeroplanes, stalls, fences, hay, flags. They are props to come.
