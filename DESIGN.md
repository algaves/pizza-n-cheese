# Art style

Follow this for any new art. Sizes are in world pixels (px) unless said
otherwise.

## Look

A top-down city-driving game seen from above, under one sun from the north
west. Buildings lean with volume, and vehicles are glossy and reflective (see
"Vehicles"). The ground is clean and polished: materials still recognisable, but
with no grain, only smooth surfaces and a few fat, rounded, softly lit shapes.
It stays calmer than what stands on it, in contrast and in colour.

All art is original. Screenshots of other games are for looking at only: never
copy, trace or sample them. The ground uses no photographs; older generators in
`art/` took grain from Poly Haven's scans (CC0 1.0).

## Scale

- 9 px = 1 m (`pc_init_handling`). The car's collider is 40 * 15 px.
- The window is 640 * 480 by default. The camera zooms from 1.6 (still) to 1.0
  (fast) screen pixels per px, times the player's zoom (0.6 to 2), and turns
  smoothly so the direction of travel points up.
- The ground is baked at 1.6 texels per px (64 texels per 40 px).

## Light

The sun is in the north-west of the world (north is the top of a PNG), about 40
degrees from straight overhead. The screen turns; the light stays with the world.

- Ground pictures are never rotated or flipped.
- A vehicle atlas has the sun and reflections fixed to the world: one picture
  per heading.
- Bodies turn, so sprites are lit from overhead or symmetrically. Only the cone
  and the boulder have a slight north-west touch.

## Palette

Mean colour of each ground picture, `assets/ground/`:

| Ground | Mean | Ground | Mean |
|---|---|---|---|
| asphalt | `#5C6068` | sand | `#DEC28E` |
| paving | `#B6AA95` | mud | `#624938` |
| dirt | `#987554` | water | `#488C9E` |
| gravel | `#8A8682` | ice | `#C2DBE7` |
| grass | `#6A8646` | detail (grey) | `#808080` |

For the island, beside them and not loaded yet:

| Ground | Mean | Ground | Mean |
|---|---|---|---|
| sea | `#245C7A` | meadow | `#889450` |
| shallows | `#60B2B0` | fairway | `#628B4E` |
| sand_wet | `#B7976B` | green | `#86AC5C` |
| bunker | `#ECDCBA` | wheat | `#C9A866` |
| concrete | `#9E9C96` | crop | `#547C3E` |
| quay | `#8F9496` | planks | `#A67C56` |

Road paint (`src/game/bake_paint.c`, `bake_lanes.c`): curb `#E4D7BC`, joint
`#3A393E`, yellow `#E8B84A`, white `#ECE7DA`. Iron (`bake_wear.c`): manhole
`#707278` with rings `#42444B`, drain `#686A70` with slots `#303137`.

Tell the grounds apart by hue and value, never by grain.

## Ground

Everything is composed on the CPU when the level loads (`include/pc/bake.h`).

| Material | Source | Technique |
|---|---|---|
| asphalt (zones and roads) | `asphalt_wang.png`, 16 pieces of 40 px | Wang tiles, 2 edge colours |
| paving | `paving.png`, 4 pieces of 40 px, slabs of 20 px | identical borders; the plain piece, and one in about five a marked one; each slab has a shade of its own, one in 32 a warmer stone |
| dirt, gravel, grass, sand, mud, water, ice | 256 * 256, seamless, even detail | hex-tiling: random offsets, patches 70 px apart |
| all of them | `detail.png`, grey, mean 128, almost flat | multiplied over the colour and the paint, against banding |
| all of them | value noise in world space | large, faint stains (up to 210 px), warm and cool shifts, wear |

Wear (noise at 41 and 13 px) fades road paint by up to 22% and darkens asphalt
and paving by up to 5%. Zone edges wander up to 5 px, in soft bumps of about
44 px. Keep source pictures free of large features: those show the repetition
that these techniques hide. In a picture, nothing with contrast is thinner than
about 2 texels, or it shimmers at the widest zoom; large details are drawn by
the bake, in a road's own coordinates.

### Island pictures

| Picture | Size | Use |
|---|---|---|
| `shallows`, `sand_wet`, `bunker`, `meadow`, `fairway`, `green`, `wheat`, `crop`, `concrete` | 256 * 256 | hex-tiling, as the natural grounds; `concrete` is for bridge decks, at 0.80 for runways |
| `sea` | 512 * 512, 320 px | plain repeat |
| `foam` | 256 * 256, grey | mask of the shore's foam, plain repeat; white `#F0F6F0` |
| `quay` | 256 * 64, 4 slabs of 40 px | as the paving: the plain slab, one in about five marked, a shade each |
| `planks` | 256 * 64, 16 boards of 40 * 10 px | in a pier's own coordinates: each row takes any board and starts where it likes, so that no nails line up |
| `joint` | 64 * 10, 40 * 6.25 px | a bridge's expansion joint, across the road |
| `railing`, `railing_side` | 160 * 24, 160 * 40; 4 texels per px | 40 px of a bridge's rail from above (6 px wide, the road at the foot) and from the side (10 px high) |
| `runway_marks` | 520 * 96, grey | mask of 13 figures of 25 * 60 px: 0 to 9, L, C, R |

Planks, joint and railing are lit from overhead, since they turn.

## Roads

Smooth curves (Catmull-Rom) through the level's points; two points make a
straight street. At 9 px = 1 m the car (15 px wide) needs lanes of at least
18 px. Roads of 4 lanes or more get about 43 px per lane.

| Kind | Lanes (default) | Center | In the demo: width (lanes) |
|---|---|---|---|
| bare `road <width>` | 2 | dashed white | 80 (2) |
| street | 1 to 8 (2) | dashed white | 90 (2, with bays) |
| street, `oneway` | 1 to 8 (2) | none; arrows every 180 px | 70 (1), 90 and 110 (2) |
| avenue | even, up to 8 (4) | double yellow | 100 (2), 190 (4), 272 (6) |
| avenue, `oneway` | 1 to 8 (4) | none; arrows | 190 (4) |
| boulevard | even, up to 8 (4) | curbed grass median, 32 px | 390 (8) |

| Marking | Size |
|---|---|
| gutter | dark joint, 1 px to each side of the road's edge, and a soft shade 3.6 px into the road |
| curb | a fat rounded stone, 0.2 to 4.5 px outside the edge, its sides lit from the north west |
| edge line | yellow, 4.4 to 7 px inside the edge; white on a oneway's right |
| lane line | white, 2.8 px wide, dashes of 22 px every 40 px, with round ends |
| parking bay | 22 px deep, 54 px long, solid white lines |
| zebra | 3 to 14 px before the crossing road's edge; round stripes of 5.8 px every 10 px |
| stop line | 16 to 19 px before it, across the lanes that arrive |
| manhole, mended piece | in the middle of a lane, at most one every 230 px; 11 px wide, and 32 to 62 * 15 px, 14% darker |
| drain | at the curb, 11 * 4 px, every 200 px |

The gutter and curb appear only where a road borders paving. Where roads meet,
the edge line follows the outline of them all, turning the corner along the
curb. Inside the junction there are no lane lines, the median opens, and bays,
arrows and drains stop 40 px before it. A zebra and a stop line need the other
road to be met squarely and to go on past this one: at a T the through road has
none.

## Parks and lots

A `square` zone has exact edges, and a stone border (the curb's, 4 px) unless it
is asphalt. A park is a square grass zone crossed by `paving`
zones. Natural grounds keep ragged edges.

## City

The demo level is a city inside a closed ring road, so no street is a dead end.
Buildings keep about 5 px or more of sidewalk from roads. The
square where the car starts stays clear. Roads run straight through junctions;
a road that ends on another stops at or before its centerline, so its round end
stays inside.

## Buildings

Glossy toys, like the vehicles: chunky, with fat round edges and corners, two
colours, one giant ornament on the roof that says what it is, and warm light in
some windows. Original names and shapes only; lettering in English
(Noto Serif, OFL). They are solid and never move, so their pictures
carry the light of the fixed sun; the walls away from it (S, E) and the awnings
get some fill light, the roofs none.

A floor is 27 px (3 m), 4 at most. Everything is seen from 540 px over the car:
a point at height h is drawn moved away from the car by `540 / (540 - h)`.

### Pictures

In `assets/buildings/`, one set for each type and variant, `<name>` below. All
but the awnings are opaque, so the CPU renderer copies them fast.

| File | Texels per px | Covers |
|---|---|---|
| `<name>_roof.png` | 4 | the footprint and its overhang, with all that stands on the roof |
| `<name>_wallS.png`, `E`, `N`, `W` | 2 | that side and its overhang, seen from its front; from the ground to the top of the edge |
| `<name>_awning.png` | 4 | one row for each awning, 14 px deep, the wall at the top; as wide as the widest plus 4 px, centred |

| Type | Footprint | Floors | Corner radius | Overhang | Edge, low to high | Ridge |
|---|---|---|---|---|---|---|
| `pizzeria` | 140 x 120 | 2 | 16 | 5 | 48 to 60 | |
| `house` | 100 x 90 | 1 | 9 | 6 | 25 to 30 | 27 over the edge, 12 to each side of the middle, east to west |
| `bakery` | 84 x 60 | 1 | 12 | 4 | 22 to 33 | |
| `office` | 120 x 120 | 4 | 30 | 4 | 101 to 114 | |
| `warehouse` | 130 x 150 | 2 | 9 | 4 | 49 to 59 | |
| `clock` | 120 x 110 | 4 | 16 | 5 | 101 to 114 | |
| `market` | 180 x 150 | 2 | 14 | 5 | 48 to 60 | |
| `flats` | 120 x 60 | 2 | 8 | 4 | 49 to 60 | |
| `plain`, no kind | 120 x 100 | 3 | 8 | 5 | 75 to 87 | |

| Type | Awnings: side, middle, width, height at the wall, height 14 px out |
|---|---|
| `pizzeria` | S 0, 112, 26, 18; E 0, 60, 26, 18 |
| `house` | S 0, 24, 25, 21 |
| `bakery` | S 0, 66, 24, 16 |
| `office` | S 0, 44, 26, 22 |
| `warehouse` | S 0, 118, 43, 34 |
| `clock` | S 0, 36, 29, 25 |
| `market` | S 0, 154, 28, 20; E 0, 120, 28, 20; N 0, 154, 28, 20; W 0, 120, 28, 20 |
| `flats` | S -37.5, 21, 26, 22; S 37.5, 21, 26, 22 |
| `plain` | S -12, 24, 26, 21 |

| Variant | Colours | On the roof |
|---|---|---|
| `pizzeria` | red and cream, the brand: no others | pizza with a slice out, sign, oven chimney |
| `house` | clay tiles, cream walls, blue | dormer |
| `house_teal` | teal tiles, coral | satellite dish, two windows |
| `house_ochre` | ochre tiles, white walls, green | cupola |
| `bakery` | chocolate and butter | pretzel, "BAKERY" |
| `bakery_cafe` | green and cream | cup of coffee, "COFFEE" |
| `bakery_sweets` | raspberry and pink | wrapped sweet, "SWEETS" |
| `bakery_flowers` | teal and lilac | daisy, "FLOWERS" |
| `bakery_tools` | navy and cream | hammer and nuts, "TOOLS" |
| `office` | teal | pencil |
| `office_burgundy` | burgundy | paper clip |
| `office_navy` | navy | calculator |
| `warehouse` | orange, blue walls, rust vault | parcel, "STORAGE" |
| `warehouse_green` | green, yellow walls, verdigris vault | three drums, "DEPOT" |
| `warehouse_burgundy` | burgundy, cream walls, zinc vault | tyre, "TYRES" |
| `clock` | limestone and copper green | alarm clock |
| `market` | green, cream and brick | glass hall, fruit, "MARKET" |
| `flats` | coral and teal, cream edge | laundry, tank, parasol |
| `flats_green` | green and orange, cream edge | the same |
| `plain` | brick and limestone | water tower, vegetables |
| `plain_butter` | yellow and white | pool, vegetables |
| `plain_dusk` | dusky blue and limestone | basketball court and ball |

At most four awnings and ten blocks to a building, and 24 corners to a block's
outline (12 but for the clock and the ball).

### Drawing

The volume is drawn over the vehicles, from the ground up:

1. Walls: the footprint with its round corners, from the ground to the low edge,
   only the faces turned to the car. Each face takes its picture by its place
   along its side, and a corner takes that of the side it faces most. Two
   triangles bend a picture on a leaning wall, so a wall is cut into cells of
   about 34 px by one floor.
2. Edge: the same outline from its low height to its high one, growing by the
   overhang; the top of the wall pictures.
3. Awnings, from the wall to 14 px out.
4. Roof: flat at the high edge. With a ridge it climbs from the edge's outline
   to the ridge, with the same picture, by its place from above.
5. Blocks: what stands on the roof. The part of the roof's picture inside a
   convex outline is drawn again at the block's top height, over sides of one
   flat colour down to its base. No picture with alpha: on the CPU renderer it
   costs up to ten times more.

6. Slopes: a block marked `slope`, for a vault or a pitched roof, has no top
   and no side colour. The roof's picture is stretched from its outline at its
   base height to the next block's outline, of as many corners, at its top
   height, by its place from above. Sides turned from the eye are left out.
   Slopes in a row share their corners, so they need no overlap; as steps they
   would show far from the car.

Neighbouring bands overlap by a pixel, or cracks show. The pictures need halved
copies: the roof's whole, the walls' in height alone too, since a wall near the
car is seen almost edge on.

The ground gets a soft shadow in the bake: the footprint slid to the south east,
as far as `min(9 + 9 * floors, 34)` px, at half the light at its darkest.

### Blocks

Base and top height, colour of the sides, and the outline in px from the middle
of the footprint (x east, y south). `all` is for every variant of the type; a
building's own come after those:

    pizzeria: pizza 58-73 #A16630
        -20.5,26 -3.5,25.5 24,21 30.5,14.5 36.5,-5 15.5,-40 8,-46.5 -13,-53 -38.5,-44.5 -52.5,-22 -49.5,4.5 -30.5,23
    pizzeria: sign 55-64 #C0231A
        -51,55 55,55 60,52.5 61,49.5 61,40 58.5,35.5 55,34.5 -51,34.5 -56,37 -57,40 -57,49.5 -56,52.5
    pizzeria: chimney 55-79 #A15237
        38,-26 56,-26 58.5,-27.5 59,-29 59,-47 57.5,-49.5 56,-50 38,-50 35.5,-48.5 35,-47 35,-29 35.5,-27.5
    pizzeria: fan 55-65 #D7D6D0
        40.5,7.5 55.5,7.5 58,6.5 58.5,4.5 58.5,-10.5 58,-12.5 55.5,-13.5 40.5,-13.5 38,-12.5 37.5,-10.5 37.5,4.5 38,6.5
    pizzeria: bush 55-68 #B15832
        -53.5,-40.5 -52,-41 -50,-43.5 -50,-48.5 -52,-51 -54,-51.5 -57.5,-51 -59.5,-49 -60.5,-47.5 -60.5,-44.5 -59.5,-42.5 -57,-40.5
    pizzeria: bush 55-68 #B15832
        -55,27 -53,26 -51.5,24 -51.5,21.5 -51.5,19.5 -53.5,18 -55.5,17 -58,17.5 -61,21 -60.5,23.5 -60,25 -57.5,26.5
    house: chimney 36-69 #A15237
        -31.5,-11.5 -16.5,-11.5 -15,-12.5 -14.5,-13.5 -14.5,-26.5 -15,-27.5 -16.5,-28.5 -31.5,-28.5 -32.5,-28 -33.5,-26.5 -33.5,-13.5 -32.5,-12
    house: dormer 39-55 #DCCBAA
        11.5,44.5 16.5,44.5 27,44 28,41.5 28,15.5 27,12 1,12 0,15.5 0,41.5 1,44
    house_ochre: chimney 36-65 #A15237
        -38.5,23.5 -23.5,23.5 -22,22.5 -21.5,21.5 -21.5,8.5 -22.5,7 -23.5,6.5 -38.5,6.5 -39.5,7 -40.5,8.5 -40.5,21.5 -39.5,23
    house_ochre: cupola 49-73 #D7D6D0
        2,22.5 18,16 24.5,0 18,-16 2,-22.5 -14,-16 -20.5,0 -14,16
    house_teal: chimney 36-67 #A15237
        19.5,-8.5 34.5,-8.5 35.5,-9 36.5,-10.5 36.5,-23.5 35.5,-25 34.5,-25.5 19.5,-25.5 18.5,-25 17.5,-23.5 17.5,-10.5 18.5,-9
    house_teal: dish 44-59 #D7D6D0
        -7.5,36.5 -1,32.5 2.5,25.5 2,18.5 -5.5,11 -13,10 -18.5,12 -23,15.5 -26.5,22 -26,29.5 -20,36 -17,37.5
    bakery: pretzel 28-37 #A16630
        -30.5,18 -4.5,18 3,14 6.5,6.5 5.5,-4.5 1.5,-11 -11,-18 -26.5,-17 -36.5,-11 -40.5,-4.5 -41.5,6.5 -38,14
    bakery: sign 28-35 #6A4025
        3.5,23 34.5,23 36,23 38,20.5 38.5,12 36,8.5 34.5,8 3.5,8 0.5,9 -0.5,12 0,20.5 2,23
    all bakery: fan 28-38 #D7D6D0
        15.5,0.5 28.5,0.5 31,-0.5 31.5,-2.5 31.5,-15.5 31,-17.5 28.5,-18.5 15.5,-18.5 13.5,-18 12.5,-15.5 12.5,-2.5 13,-0.5
    bakery_cafe: saucer 28-32 #237345
        -9.5,19.5 2.5,7.5 3.5,-5.5 0.5,-13 -9.5,-21.5 -18,-23 -26.5,-21.5 -33.5,-16.5 -39,-7.5 -39,5.5 -33.5,14.5 -20,21
    bakery_cafe: cup 31-45 #D7D6D0
        -31,15 -16.5,13.5 -7.5,9.5 -3,-1 -4.5,-6.5 -8.5,-12.5 -18,-16 -25,-14 -29.5,-10.5 -39,0 -41,8 -39,12
    bakery_cafe: sign 28-35 #237345
        3.5,23 34.5,23 36,23 38,20.5 38.5,12 36,8.5 34.5,8 3.5,8 0.5,9 -0.5,12 0,20.5 2,23
    bakery_sweets: wrapper 33-41 #DCA39A
        9,2 7.5,-1 -2,-22.5 -8,-7.5 -7.5,-7 -6.5,-5 -6,-3.5
    bakery_sweets: wrapper 33-41 #DCA39A
        -32,20.5 -26,5.5 -27,3.5 -28,1.5 -43,-4 -41.5,-0.5 -33.5,17.5
    bakery_sweets: sweet 30-43 #A6254C
        -17,12.5 -11,11 -7.5,8.5 -3.5,1 -5.5,-7.5 -9,-11.5 -15,-14.5 -19.5,-14 -28,-8.5 -30.5,-2 -29,5 -22,11.5
    bakery_sweets: sign 28-35 #A6254C
        3.5,23 34.5,23 36,23 38,20.5 38.5,12 36,8.5 34.5,8 3.5,8 0.5,9 -0.5,12 0,20.5 2,23
    office: pencil 111-129 #E3AE23
        -39,39 -12,27 24.5,3.5 38,-17 40.5,-21.5 40,-22.5 34.5,-22 10.5,-18.5 10,-18 -26,5.5 -48,25.5
    all office: fan 108-118 #D7D6D0
        -39.5,-19.5 -20.5,-19.5 -18.5,-20 -17.5,-22.5 -17.5,-41.5 -18,-43.5 -20.5,-44.5 -39.5,-44.5 -42,-43.5 -42.5,-41.5 -42.5,-22.5 -41.5,-20
    all office: fan 108-118 #D7D6D0
        -10.5,-27.5 4.5,-27.5 6.5,-28 7.5,-30.5 7.5,-45.5 6.5,-48 4.5,-48.5 -10.5,-48.5 -12.5,-48 -13.5,-45.5 -13.5,-30.5 -12.5,-28
    all office: skylight 108-119 #D7D6D0
        32,47 38.5,45.5 45.5,37.5 45.5,28.5 42,23 36.5,19.5 27.5,19.5 22,23 18.5,28.5 18.5,37.5 20.5,41 25.5,45.5
    office_burgundy: clip 108-117 #528AAE
        -24.5,36.5 -13.5,33.5 31.5,4 37,-4.5 37.5,-12 35,-18.5 27,-25 13,-24.5 -32,5 -36,22.5 -34,30.5 -30,34.5
    office_navy: calculator 108-121 #DCCBAA
        -24.5,48.5 9.5,40 13,38 14.5,31.5 3,-15 1,-18.5 -5.5,-20.5 -39.5,-12 -43,-10 -44.5,-3.5 -33,43 -30,47.5
    bakery_flowers: daisy 28-38 #D7D6D0
        -17,19.5 -8.5,17 -0.5,10 2.5,0 2,-14.5 -8.5,-19 -19,-21.5 -29,-18.5 -36,-10.5 -38.5,-2 -39.5,9.5 -27.5,17
    bakery_flowers: sign 28-35 #007A81
        3.5,23 34.5,23 36,23 38,20.5 38.5,12 36,8.5 34.5,8 3.5,8 0.5,9 -0.5,12 0,20.5 2,23
    bakery_tools: handle 29-38 #D7731A
        -33,16 -6,-6.5 -9,-10.5 -37.5,10.5
    bakery_tools: head 29-40 #8A8E94
        -3,10.5 2.5,6 6,0 6,-1.5 3,-5 -6,-16 -8,-17 -10.5,-17.5 -14,-14.5 -14,-12 -13.5,-10 -4.5,10
    bakery_tools: nut 28-31.4 #8A8E94
        -38.5,-10 -33.5,-10 -31.5,-14 -33.5,-18 -38.5,-18 -40.5,-14
    bakery_tools: nut 28-31.4 #8A8E94
        2,-13.5 6,-13.5 8,-17 6,-20.5 2,-20.5 0,-17
    bakery_tools: sign 28-35 #213D73
        3.5,23 34.5,23 36,23 38,20.5 38.5,12 36,8.5 34.5,8 3.5,8 0.5,9 -0.5,12 0,20.5 2,23
    all warehouse: vault 54-59.5 slope
        53,32 53,-68 -53,-68 -53,32
    all warehouse: vault 59.5-63.3 slope
        51.5,32 51.5,-68 -51.5,-68 -51.5,32
    all warehouse: vault 63.3-66.5 slope
        47,32 47,-68 -47,-68 -47,32
    all warehouse: vault 66.5-68.9 slope
        39,32 39,-68 -39,-68 -39,32
    all warehouse: vault 68.9-70.4 slope
        28,32 28,-68 -28,-68 -28,32
    warehouse: vault 70.4-70.4 #AE6737
        15.5,32 15.5,-68 -15.5,-68 -15.5,32
    warehouse: parcel 54-71 #B18C5D
        23,68 54.5,61.5 55,60 53.5,51 52.5,46 50,36.5 49,36 17.5,42.5 17,44 18.5,53 19.5,58 22,67.5
    warehouse: sign 54-62 #D7731A
        -47.5,63.5 7.5,63.5 12,61 13,58.5 13,49 10.5,44.5 7.5,43.5 -47.5,43.5 -52,46 -53,49 -53,58.5 -52,61
    warehouse_burgundy: vault 70.4-70.4 #8A96A1
        15.5,32 15.5,-68 -15.5,-68 -15.5,32
    warehouse_burgundy: tyre 54-65 #252529
        37.5,69 45,66.5 50.5,61.5 53.5,48.5 50,41 37.5,34 31,34.5 22,41 18.5,48.5 18.5,54.5 22,62 27.5,67
    warehouse_burgundy: sign 54-62 #7D1A2B
        -47.5,63.5 7.5,63.5 12,61 13,58.5 13,49 10.5,44.5 7.5,43.5 -47.5,43.5 -52,46 -53,49 -53,58.5 -52,61
    warehouse_green: vault 70.4-70.4 #6AA190
        15.5,32 15.5,-68 -15.5,-68 -15.5,32
    warehouse_green: drum 54-72 #E3AE23
        28.5,54.5 32,53 34.5,50 35.5,44.5 32,39 28.5,37.5 25.5,37.5 22,39 19.5,42 18.5,47.5 22,53 25.5,54.5
    warehouse_green: drum 54-72 #C0563D
        46,55.5 50.5,53 53,48.5 53,45.5 50.5,41 47,39 43,38.5 38.5,41 36.5,44.5 37,51 39.5,54 42,55
    warehouse_green: drum 54-72 #528AAE
        37.5,69 42.5,65 43.5,61 43,58.5 41,55 38,53 34,52.5 30,54 27,58 26.5,62 27.5,64.5 31,68.5
    warehouse_green: sign 54-62 #237345
        -47.5,63.5 7.5,63.5 12,61 13,58.5 13,49 10.5,44.5 7.5,43.5 -47.5,43.5 -52,46 -53,49 -53,58.5 -52,61
    clock: bell 108-123 #D7A84E
        31,-17 36.5,-20 40.5,-29.5 36.5,-39 31,-42.5 25,-43 19,-40.5 15,-36 13.5,-29.5 15,-23.5 17.5,-20 23,-17
    clock: bell 108-123 #D7A84E
        -23,-17 -17.5,-20 -15,-23.5 -13.5,-29.5 -15,-36 -19,-40.5 -25,-43 -31,-42.5 -36.5,-39 -40.5,-29.5 -36.5,-20 -31,-17
    clock: clock 108-124 #C0563D
        3.5,44 16.5,40.5 25,35 32,27.5 37.5,15 39,5 37.5,-5 35.5,-11.5 30,-20 25,-25 16.5,-30.5 10,-32.5 -3.5,-34 -16.5,-30.5 -25,-25 -30,-20 -35.5,-11.5 -37.5,-5 -39,5 -37.5,15 -32,27.5 -25,35 -16.5,40.5 -3.5,44
    clock: bush 108-121 #B15832
        48.5,49.5 50,49 52,46.5 52,41.5 50,39 48,38.5 44.5,39 42.5,41 41.5,42.5 41.5,45.5 42.5,47.5 45,49.5
    clock: bush 108-121 #B15832
        -45.5,49.5 -44,49 -42,46.5 -42,41.5 -44,39 -46,38.5 -49.5,39 -51.5,41 -52.5,42.5 -52.5,45.5 -51.5,47.5 -49,49.5
    market: hall 55-62 slope
        75,-5 75,-63 -75,-63 -75,-5
    market: hall 62-79 slope
        75,-5 75,-63 -75,-63 -75,-5
    market: hall 79-79 #237345
        77,-31 77,-37 -77,-37 -77,-31
    market: fruit 55-70 #CDAA7D
        -73.5,38 -36.5,33 -35.5,31.5 -39.5,5 -39.5,4.5 -40.5,4 -77.5,9 -78.5,10 -78.5,10.5 -74.5,37
    market: fruit 55-70 #CDAA7D
        2,37.5 3.5,36.5 6,9.5 5.5,8.5 5,8 -32,4.5 -33.5,5.5 -36,32.5 -35,34
    market: fruit 55-70 #CDAA7D
        10,37.5 47,34 48,33 45.5,5.5 44,4.5 7,8 6,9 8.5,36.5 9.5,37.5
    market: melon 55-71 #237345
        74.5,37.5 80.5,33.5 84.5,27.5 85.5,18.5 80.5,8.5 70.5,3.5 57.5,7 53,12 50.5,23.5 53,30 57.5,35 65.5,38.5
    market: sign 55-64 #237345
        -44,67.5 44,67.5 49,65 50,61.5 50,51.5 47.5,47 44,46 -44,46 -47.5,47 -50,51.5 -50,61.5 -49,65
    all flats: laundry 54-63 #D7D6D0
        -2.5,2.5 1.5,2 6.5,-3.5 7,-4 7,-18 6,-19 -46,-19 -47,-18 -47,-4 -44.5,1.5 -38.5,2 -22,2.5
    all flats: tank 54-72 #476A84
        46,-3.5 51,-7 52.5,-10 53,-14.5 51,-19 46,-22.5 41.5,-23 37,-21 33.5,-16 33,-11.5 35,-7 41.5,-3
    flats: parasol 63-68 #007A81
        29.5,21 35,16.5 38,10 38,6 35,-0.5 27.5,-5.5 18.5,-5 14,-2 11,2.5 10,10 14,18 22,22
    flats: stairs 54-69 #C0563D
        14,-8.5 28,-8.5 30.5,-9.5 31,-11.5 31,-22.5 30,-25 28,-25.5 14,-25.5 12,-25 11,-22.5 11,-11.5 12,-9
    all flats: bush 54-67 #B15832
        -49,22 -47,21 -45.5,19 -45.5,16.5 -45.5,14.5 -47.5,13 -49.5,12 -52,12.5 -55,16 -54.5,18.5 -54,20 -51.5,21.5
    all flats: bush 54-67 #B15832
        -38,22 -36,21 -34.5,19 -34.5,16.5 -34.5,14.5 -36.5,13 -38.5,12 -41,12.5 -44,16 -43.5,18.5 -43,20 -40.5,21.5
    all flats: bush 54-67 #B15832
        49,22 51,21 52.5,19 52.5,16.5 52.5,14.5 50.5,13 48.5,12 46,12.5 43,16 43.5,18.5 44,20 46.5,21.5
    all flats: chair 54-58 #CDAA7D
        -15.5,22.5 -10,21.5 -9.5,21 -9.5,20.5 -11.5,6.5 -12,6 -12.5,5.5 -18,6.5 -18.5,6.5 -18.5,7.5 -16.5,21.5 -16.5,22
    all flats: chair 54-58 #CDAA7D
        -3.5,22.5 2,21.5 2.5,21 2.5,20.5 0.5,6.5 0,6 -0.5,5.5 -6,6.5 -6.5,7 -6.5,7.5 -4.5,21.5 -4.5,22
    flats_green: parasol 63-68 #D7731A
        29.5,21 35,16.5 38,10 38,6 35,-0.5 27.5,-5.5 18.5,-5 14,-2 11,2.5 10,10 14,18 22,22
    flats_green: stairs 54-69 #237345
        14,-8.5 28,-8.5 30.5,-9.5 31,-11.5 31,-22.5 30,-25 28,-25.5 14,-25.5 12,-25 11,-22.5 11,-11.5 12,-9
    plain: tower 90-107 #9E734A
        -20.5,5.5 -10,0 -4.5,-12 -5.5,-21 -12.5,-30 -26,-33.5 -35.5,-30 -40,-25.5 -43.5,-16 -42,-6 -38,0 -31,4.5
    plain: hat 107-117 #73909E
        -13,5 -5,-3 -2,-14 -5,-25 -13,-33 -24,-36 -35,-33 -43,-25 -46,-14 -43,-3 -35,5 -24,7.5
    plain plain_butter: bed 81-88 #9E734A
        -46,38 -30,38 -30,16 -46,16
    plain plain_butter: bed 81-88 #9E734A
        -27,38 -11,38 -11,16 -27,16
    plain plain_butter: bed 81-88 #9E734A
        -8,38 8,38 8,16 -8,16
    all plain: fan 81-91 #D7D6D0
        25.5,-14.5 42.5,-14.5 45,-15.5 45.5,-17.5 45.5,-34.5 45,-36.5 42.5,-37.5 25.5,-37.5 23,-36.5 22.5,-34.5 22.5,-17.5 23,-15.5
    plain: stairs 81-96 #A15237
        21.5,18.5 42.5,18.5 45,17.5 45.5,15.5 45.5,0.5 45,-1.5 42.5,-2.5 21.5,-2.5 19,-1.5 18.5,0.5 18.5,15.5 19,17.5
    plain_butter: pool 81-88 #D7D6D0
        -40,5 0,5 9,1 12,-3 13.5,-20.5 11,-31 0,-37 -40,-37 -51,-31 -53,-24 -53,-8 -51,-1
    plain_butter: stairs 81-96 #DEB76A
        21.5,18.5 42.5,18.5 45,17.5 45.5,15.5 45.5,0.5 45,-1.5 42.5,-2.5 21.5,-2.5 19,-1.5 18.5,0.5 18.5,15.5 19,17.5
    plain_dusk: hoop 95-103 #D7D6D0
        -20,-22 -18.5,-22 -17,-22.5 -16,-23.5 -8,-32.5 -8,-35.5 -18.5,-38.5 -21.5,-38.5 -32,-35.5 -32,-32.5 -24,-23.5 -21.5,-22
    plain_dusk: ball 81-99 #D7731A
        -17,30 -12.5,30 -8.5,29 -5,26.5 -2,23.5 -2,22.5 -1,17.5 -1,14.5 -2,11.5 -3.5,8.5 -6,7 -10.5,4 -11,4 -15.5,4 -19.5,5 -23,7.5 -26,10.5 -26,11.5 -27,16.5 -27,19.5 -26.5,21.5 -24.5,25.5 -22,27 -17.5,30
    plain_dusk: stairs 81-96 #5D7F98
        21.5,18.5 42.5,18.5 45,17.5 45.5,15.5 45.5,0.5 45,-1.5 42.5,-2.5 21.5,-2.5 19,-1.5 18.5,0.5 18.5,15.5 19,17.5

`art/render_buildings.py` makes the pictures and prints the blocks; the parts it
builds with are in `art/building_parts.py`:

    blender -b --factory-startup --python-exit-code 1 \
        -P art/render_buildings.py -- [NAME ...] [--out DIR] [--samples N]
        [--facing S|E|N|W]

A set without a suffix faces south. `--facing` turns one under the same sun, for
a street on another side: a set of its own, called `<name>_E`, `_N` or `_W`.

### Turned sets

A facing is the side with the door. A building at any other angle takes the set
of the nearest facing, and the rest of its angle, 45 degrees at most, is
geometry.

These exist, beside the 22 that face south. Floors, corner radius, overhang,
edge and ridge heights are the type's; a ridge runs along the longer side.

| Set | Footprint | Awnings: side, middle, width, height at the wall, height 14 px out |
|---|---|---|
| `house_ochre_W` | 90 x 100 | W 0, 24, 25, 21 |
| `house_E` | 90 x 100 | E 0, 24, 25, 21 |
| `bakery_E` | 60 x 84 | E 0, 66, 24, 16 |
| `bakery_cafe_E` | 60 x 84 | E 0, 66, 24, 16 |
| `house_N` | 100 x 90 | N 0, 24, 25, 21 |
| `house_teal_N` | 100 x 90 | N 0, 24, 25, 21 |
| `bakery_flowers_N` | 84 x 60 | N 0, 66, 24, 16 |
| `bakery_sweets_N` | 84 x 60 | N 0, 66, 24, 16 |
| `bakery_sweets_W` | 60 x 84 | W 0, 66, 24, 16 |
| `bakery_tools_W` | 60 x 84 | W 0, 66, 24, 16 |
| `flats_N` | 120 x 60 | N -37.5, 21, 26, 22; N 37.5, 21, 26, 22 |
| `flats_green_E` | 60 x 120 | E -37.5, 21, 26, 22; E 37.5, 21, 26, 22 |
| `flats_green_W` | 60 x 120 | W -37.5, 21, 26, 22; W 37.5, 21, 26, 22 |
| `office_N` | 120 x 120 | N 0, 44, 26, 22 |
| `plain_E` | 100 x 120 | E -12, 24, 26, 21 |
| `office_burgundy_E` | 120 x 120 | E 0, 44, 26, 22 |
| `plain_butter_N` | 120 x 100 | N -12, 24, 26, 21 |
| `office_navy_W` | 120 x 120 | W 0, 44, 26, 22 |
| `warehouse_W` | 150 x 130 | W 0, 118, 43, 34 |

An awning's middle is along its side, to the right as seen from its front.

All the sets of the levels together may take 25 MB to download and 100 MB
decoded, with roofs at 4 texels per px. So render a facing only when a level
uses it.

Their blocks are those of the set that faces south, turned about the middle: a
corner (x, y) becomes (y, -x) for E, (-x, -y) for N and (-y, x) for W. As the
script prints them:

    house_ochre_W: chimney 36-65 #A15237
        -23.5,-38.5 -23.5,-23.5 -22.5,-22 -21.5,-21.5 -8.5,-21.5 -7,-22.5 -6.5,-23.5 -6.5,-38.5 -7,-39.5 -8.5,-40.5 -21.5,-40.5 -23,-39.5
    house_ochre_W: cupola 49-73 #D7D6D0
        -22.5,2 -16,18 0,24.5 16,18 22.5,2 16,-14 0,-20.5 -16,-14
    house_E: chimney 36-69 #A15237
        -11.5,31.5 -11.5,16.5 -12.5,15 -13.5,14.5 -26.5,14.5 -27.5,15 -28.5,16.5 -28.5,31.5 -28,32.5 -26.5,33.5 -13.5,33.5 -12,32.5
    house_E: dormer 39-55 #DCCBAA
        44.5,-11.5 44.5,-16.5 44,-27 41.5,-28 15.5,-28 12,-27 12,-1 15.5,0 41.5,0 44,-1
    bakery_E: pretzel 28-37 #A16630
        18,30.5 18,4.5 14,-3 6.5,-6.5 -4.5,-5.5 -11,-1.5 -18,11 -17,26.5 -11,36.5 -4.5,40.5 6.5,41.5 14,38
    bakery_E: sign 28-35 #6A4025
        23,-3.5 23,-34.5 23,-36 20.5,-38 12,-38.5 8.5,-36 8,-34.5 8,-3.5 9,-0.5 12,0.5 20.5,0 23,-2
    bakery_E: fan 28-38 #D7D6D0
        0.5,-15.5 0.5,-28.5 -0.5,-31 -2.5,-31.5 -15.5,-31.5 -17.5,-31 -18.5,-28.5 -18.5,-15.5 -18,-13.5 -15.5,-12.5 -2.5,-12.5 -0.5,-13
    bakery_cafe_E: saucer 28-32 #237345
        19.5,9.5 7.5,-2.5 -5.5,-3.5 -13,-0.5 -21.5,9.5 -23,18 -21.5,26.5 -16.5,33.5 -7.5,39 5.5,39 14.5,33.5 21,20
    bakery_cafe_E: cup 31-45 #D7D6D0
        15,31 13.5,16.5 9.5,7.5 -1,3 -6.5,4.5 -12.5,8.5 -16,18 -14,25 -10.5,29.5 0,39 8,41 12,39
    bakery_cafe_E: sign 28-35 #237345
        23,-3.5 23,-34.5 23,-36 20.5,-38 12,-38.5 8.5,-36 8,-34.5 8,-3.5 9,-0.5 12,0.5 20.5,0 23,-2
    bakery_cafe_E: fan 28-38 #D7D6D0
        0.5,-15.5 0.5,-28.5 -0.5,-31 -2.5,-31.5 -15.5,-31.5 -17.5,-31 -18.5,-28.5 -18.5,-15.5 -18,-13.5 -15.5,-12.5 -2.5,-12.5 -0.5,-13
    house_N: chimney 36-69 #A15237
        31.5,11.5 16.5,11.5 15,12.5 14.5,13.5 14.5,26.5 15,27.5 16.5,28.5 31.5,28.5 32.5,28 33.5,26.5 33.5,13.5 32.5,12
    house_N: dormer 39-55 #DCCBAA
        -11.5,-44.5 -16.5,-44.5 -27,-44 -28,-41.5 -28,-15.5 -27,-12 -1,-12 0,-15.5 0,-41.5 -1,-44
    house_teal_N: chimney 36-67 #A15237
        -19.5,8.5 -34.5,8.5 -35.5,9 -36.5,10.5 -36.5,23.5 -35.5,25 -34.5,25.5 -19.5,25.5 -18.5,25 -17.5,23.5 -17.5,10.5 -18.5,9
    house_teal_N: dish 44-59 #D7D6D0
        7.5,-36.5 1,-32.5 -2.5,-25.5 -2,-18.5 5.5,-11 13,-10 18.5,-12 23,-15.5 26.5,-22 26,-29.5 20,-36 17,-37.5
    bakery_flowers_N: daisy 28-38 #D7D6D0
        17,-19.5 8.5,-17 0.5,-10 -2.5,0 -2,14.5 8.5,19 19,21.5 29,18.5 36,10.5 38.5,2 39.5,-9.5 27.5,-17
    bakery_flowers_N: sign 28-35 #007A81
        -3.5,-23 -34.5,-23 -36,-23 -38,-20.5 -38.5,-12 -36,-8.5 -34.5,-8 -3.5,-8 -0.5,-9 0.5,-12 0,-20.5 -2,-23
    bakery_flowers_N: fan 28-38 #D7D6D0
        -15.5,-0.5 -28.5,-0.5 -31,0.5 -31.5,2.5 -31.5,15.5 -31,17.5 -28.5,18.5 -15.5,18.5 -13.5,18 -12.5,15.5 -12.5,2.5 -13,0.5
    bakery_sweets_N: wrapper 33-41 #DCA39A
        -9,-2 -7.5,1 2,22.5 8,7.5 7.5,7 6.5,5 6,3.5
    bakery_sweets_N: wrapper 33-41 #DCA39A
        32,-20.5 26,-5.5 27,-3.5 28,-1.5 43,4 41.5,0.5 33.5,-17.5
    bakery_sweets_N: sweet 30-43 #A6254C
        17,-12.5 11,-11 7.5,-8.5 3.5,-1 5.5,7.5 9,11.5 15,14.5 19.5,14 28,8.5 30.5,2 29,-5 22,-11.5
    bakery_sweets_N: sign 28-35 #A6254C
        -3.5,-23 -34.5,-23 -36,-23 -38,-20.5 -38.5,-12 -36,-8.5 -34.5,-8 -3.5,-8 -0.5,-9 0.5,-12 0,-20.5 -2,-23
    bakery_sweets_N: fan 28-38 #D7D6D0
        -15.5,-0.5 -28.5,-0.5 -31,0.5 -31.5,2.5 -31.5,15.5 -31,17.5 -28.5,18.5 -15.5,18.5 -13.5,18 -12.5,15.5 -12.5,2.5 -13,0.5
    bakery_sweets_W: wrapper 33-41 #DCA39A
        -2,9 1,7.5 22.5,-2 7.5,-8 7,-7.5 5,-6.5 3.5,-6
    bakery_sweets_W: wrapper 33-41 #DCA39A
        -20.5,-32 -5.5,-26 -3.5,-27 -1.5,-28 4,-43 0.5,-41.5 -17.5,-33.5
    bakery_sweets_W: sweet 30-43 #A6254C
        -12.5,-17 -11,-11 -8.5,-7.5 -1,-3.5 7.5,-5.5 11.5,-9 14.5,-15 14,-19.5 8.5,-28 2,-30.5 -5,-29 -11.5,-22
    bakery_sweets_W: sign 28-35 #A6254C
        -23,3.5 -23,34.5 -23,36 -20.5,38 -12,38.5 -8.5,36 -8,34.5 -8,3.5 -9,0.5 -12,-0.5 -20.5,0 -23,2
    bakery_sweets_W: fan 28-38 #D7D6D0
        -0.5,15.5 -0.5,28.5 0.5,31 2.5,31.5 15.5,31.5 17.5,31 18.5,28.5 18.5,15.5 18,13.5 15.5,12.5 2.5,12.5 0.5,13
    bakery_tools_W: handle 29-38 #D7731A
        -16,-33 6.5,-6 10.5,-9 -10.5,-37.5
    bakery_tools_W: head 29-40 #8A8E94
        -10.5,-3 -6,2.5 0,6 1.5,6 5,3 16,-6 17,-8 17.5,-10.5 14.5,-14 12,-14 10,-13.5 -10,-4.5
    bakery_tools_W: nut 28-31.4 #8A8E94
        10,-38.5 10,-33.5 14,-31.5 18,-33.5 18,-38.5 14,-40.5
    bakery_tools_W: nut 28-31.4 #8A8E94
        13.5,2 13.5,6 17,8 20.5,6 20.5,2 17,0
    bakery_tools_W: sign 28-35 #213D73
        -23,3.5 -23,34.5 -23,36 -20.5,38 -12,38.5 -8.5,36 -8,34.5 -8,3.5 -9,0.5 -12,-0.5 -20.5,0 -23,2
    bakery_tools_W: fan 28-38 #D7D6D0
        -0.5,15.5 -0.5,28.5 0.5,31 2.5,31.5 15.5,31.5 17.5,31 18.5,28.5 18.5,15.5 18,13.5 15.5,12.5 2.5,12.5 0.5,13
    flats_N: laundry 54-63 #D7D6D0
        2.5,-2.5 -1.5,-2 -6.5,3.5 -7,4 -7,18 -6,19 46,19 47,18 47,4 44.5,-1.5 38.5,-2 22,-2.5
    flats_N: tank 54-72 #476A84
        -46,3.5 -51,7 -52.5,10 -53,14.5 -51,19 -46,22.5 -41.5,23 -37,21 -33.5,16 -33,11.5 -35,7 -41.5,3
    flats_N: parasol 63-68 #007A81
        -29.5,-21 -35,-16.5 -38,-10 -38,-6 -35,0.5 -27.5,5.5 -18.5,5 -14,2 -11,-2.5 -10,-10 -14,-18 -22,-22
    flats_N: stairs 54-69 #C0563D
        -14,8.5 -28,8.5 -30.5,9.5 -31,11.5 -31,22.5 -30,25 -28,25.5 -14,25.5 -12,25 -11,22.5 -11,11.5 -12,9
    flats_N: bush 54-67 #B15832
        49,-22 47,-21 45.5,-19 45.5,-16.5 45.5,-14.5 47.5,-13 49.5,-12 52,-12.5 55,-16 54.5,-18.5 54,-20 51.5,-21.5
    flats_N: bush 54-67 #B15832
        38,-22 36,-21 34.5,-19 34.5,-16.5 34.5,-14.5 36.5,-13 38.5,-12 41,-12.5 44,-16 43.5,-18.5 43,-20 40.5,-21.5
    flats_N: bush 54-67 #B15832
        -49,-22 -51,-21 -52.5,-19 -52.5,-16.5 -52.5,-14.5 -50.5,-13 -48.5,-12 -46,-12.5 -43,-16 -43.5,-18.5 -44,-20 -46.5,-21.5
    flats_N: chair 54-58 #CDAA7D
        15.5,-22.5 10,-21.5 9.5,-21 9.5,-20.5 11.5,-6.5 12,-6 12.5,-5.5 18,-6.5 18.5,-6.5 18.5,-7.5 16.5,-21.5 16.5,-22
    flats_N: chair 54-58 #CDAA7D
        3.5,-22.5 -2,-21.5 -2.5,-21 -2.5,-20.5 -0.5,-6.5 0,-6 0.5,-5.5 6,-6.5 6.5,-7 6.5,-7.5 4.5,-21.5 4.5,-22
    flats_green_E: laundry 54-63 #D7D6D0
        2.5,2.5 2,-1.5 -3.5,-6.5 -4,-7 -18,-7 -19,-6 -19,46 -18,47 -4,47 1.5,44.5 2,38.5 2.5,22
    flats_green_E: tank 54-72 #476A84
        -3.5,-46 -7,-51 -10,-52.5 -14.5,-53 -19,-51 -22.5,-46 -23,-41.5 -21,-37 -16,-33.5 -11.5,-33 -7,-35 -3,-41.5
    flats_green_E: parasol 63-68 #D7731A
        21,-29.5 16.5,-35 10,-38 6,-38 -0.5,-35 -5.5,-27.5 -5,-18.5 -2,-14 2.5,-11 10,-10 18,-14 22,-22
    flats_green_E: stairs 54-69 #237345
        -8.5,-14 -8.5,-28 -9.5,-30.5 -11.5,-31 -22.5,-31 -25,-30 -25.5,-28 -25.5,-14 -25,-12 -22.5,-11 -11.5,-11 -9,-12
    flats_green_E: bush 54-67 #B15832
        22,49 21,47 19,45.5 16.5,45.5 14.5,45.5 13,47.5 12,49.5 12.5,52 16,55 18.5,54.5 20,54 21.5,51.5
    flats_green_E: bush 54-67 #B15832
        22,38 21,36 19,34.5 16.5,34.5 14.5,34.5 13,36.5 12,38.5 12.5,41 16,44 18.5,43.5 20,43 21.5,40.5
    flats_green_E: bush 54-67 #B15832
        22,-49 21,-51 19,-52.5 16.5,-52.5 14.5,-52.5 13,-50.5 12,-48.5 12.5,-46 16,-43 18.5,-43.5 20,-44 21.5,-46.5
    flats_green_E: chair 54-58 #CDAA7D
        22.5,15.5 21.5,10 21,9.5 20.5,9.5 6.5,11.5 6,12 5.5,12.5 6.5,18 6.5,18.5 7.5,18.5 21.5,16.5 22,16.5
    flats_green_E: chair 54-58 #CDAA7D
        22.5,3.5 21.5,-2 21,-2.5 20.5,-2.5 6.5,-0.5 6,0 5.5,0.5 6.5,6 7,6.5 7.5,6.5 21.5,4.5 22,4.5
    flats_green_W: laundry 54-63 #D7D6D0
        -2.5,-2.5 -2,1.5 3.5,6.5 4,7 18,7 19,6 19,-46 18,-47 4,-47 -1.5,-44.5 -2,-38.5 -2.5,-22
    flats_green_W: tank 54-72 #476A84
        3.5,46 7,51 10,52.5 14.5,53 19,51 22.5,46 23,41.5 21,37 16,33.5 11.5,33 7,35 3,41.5
    flats_green_W: parasol 63-68 #D7731A
        -21,29.5 -16.5,35 -10,38 -6,38 0.5,35 5.5,27.5 5,18.5 2,14 -2.5,11 -10,10 -18,14 -22,22
    flats_green_W: stairs 54-69 #237345
        8.5,14 8.5,28 9.5,30.5 11.5,31 22.5,31 25,30 25.5,28 25.5,14 25,12 22.5,11 11.5,11 9,12
    flats_green_W: bush 54-67 #B15832
        -22,-49 -21,-47 -19,-45.5 -16.5,-45.5 -14.5,-45.5 -13,-47.5 -12,-49.5 -12.5,-52 -16,-55 -18.5,-54.5 -20,-54 -21.5,-51.5
    flats_green_W: bush 54-67 #B15832
        -22,-38 -21,-36 -19,-34.5 -16.5,-34.5 -14.5,-34.5 -13,-36.5 -12,-38.5 -12.5,-41 -16,-44 -18.5,-43.5 -20,-43 -21.5,-40.5
    flats_green_W: bush 54-67 #B15832
        -22,49 -21,51 -19,52.5 -16.5,52.5 -14.5,52.5 -13,50.5 -12,48.5 -12.5,46 -16,43 -18.5,43.5 -20,44 -21.5,46.5
    flats_green_W: chair 54-58 #CDAA7D
        -22.5,-15.5 -21.5,-10 -21,-9.5 -20.5,-9.5 -6.5,-11.5 -6,-12 -5.5,-12.5 -6.5,-18 -6.5,-18.5 -7.5,-18.5 -21.5,-16.5 -22,-16.5
    flats_green_W: chair 54-58 #CDAA7D
        -22.5,-3.5 -21.5,2 -21,2.5 -20.5,2.5 -6.5,0.5 -6,0 -5.5,-0.5 -6.5,-6 -7,-6.5 -7.5,-6.5 -21.5,-4.5 -22,-4.5
    office_N: pencil 111-129 #E3AE23
        39,-39 12,-27 -24.5,-3.5 -38,17 -40.5,21.5 -40,22.5 -34.5,22 -10.5,18.5 -10,18 26,-5.5 48,-25.5
    office_N: fan 108-118 #D7D6D0
        39.5,19.5 20.5,19.5 18.5,20 17.5,22.5 17.5,41.5 18,43.5 20.5,44.5 39.5,44.5 42,43.5 42.5,41.5 42.5,22.5 41.5,20
    office_N: fan 108-118 #D7D6D0
        10.5,27.5 -4.5,27.5 -6.5,28 -7.5,30.5 -7.5,45.5 -6.5,48 -4.5,48.5 10.5,48.5 12.5,48 13.5,45.5 13.5,30.5 12.5,28
    office_N: skylight 108-119 #D7D6D0
        -32,-47 -38.5,-45.5 -45.5,-37.5 -45.5,-28.5 -42,-23 -36.5,-19.5 -27.5,-19.5 -22,-23 -18.5,-28.5 -18.5,-37.5 -20.5,-41 -25.5,-45.5
    plain_E: tower 90-107 #9E734A
        5.5,20.5 0,10 -12,4.5 -21,5.5 -30,12.5 -33.5,26 -30,35.5 -25.5,40 -16,43.5 -6,42 0,38 4.5,31
    plain_E: hat 107-117 #73909E
        5,13 -3,5 -14,2 -25,5 -33,13 -36,24 -33,35 -25,43 -14,46 -3,43 5,35 7.5,24
    plain_E: bed 81-88 #9E734A
        38,46 38,30 16,30 16,46
    plain_E: bed 81-88 #9E734A
        38,27 38,11 16,11 16,27
    plain_E: bed 81-88 #9E734A
        38,8 38,-8 16,-8 16,8
    plain_E: fan 81-91 #D7D6D0
        -14.5,-25.5 -14.5,-42.5 -15.5,-45 -17.5,-45.5 -34.5,-45.5 -36.5,-45 -37.5,-42.5 -37.5,-25.5 -36.5,-23 -34.5,-22.5 -17.5,-22.5 -15.5,-23
    plain_E: stairs 81-96 #A15237
        18.5,-21.5 18.5,-42.5 17.5,-45 15.5,-45.5 0.5,-45.5 -1.5,-45 -2.5,-42.5 -2.5,-21.5 -1.5,-19 0.5,-18.5 15.5,-18.5 17.5,-19
    office_burgundy_E: clip 108-117 #528AAE
        36.5,24.5 33.5,13.5 4,-31.5 -4.5,-37 -12,-37.5 -18.5,-35 -25,-27 -24.5,-13 5,32 22.5,36 30.5,34 34.5,30
    office_burgundy_E: fan 108-118 #D7D6D0
        -19.5,39.5 -19.5,20.5 -20,18.5 -22.5,17.5 -41.5,17.5 -43.5,18 -44.5,20.5 -44.5,39.5 -43.5,42 -41.5,42.5 -22.5,42.5 -20,41.5
    office_burgundy_E: fan 108-118 #D7D6D0
        -27.5,10.5 -27.5,-4.5 -28,-6.5 -30.5,-7.5 -45.5,-7.5 -48,-6.5 -48.5,-4.5 -48.5,10.5 -48,12.5 -45.5,13.5 -30.5,13.5 -28,12.5
    office_burgundy_E: skylight 108-119 #D7D6D0
        47,-32 45.5,-38.5 37.5,-45.5 28.5,-45.5 23,-42 19.5,-36.5 19.5,-27.5 23,-22 28.5,-18.5 37.5,-18.5 41,-20.5 45.5,-25.5
    plain_butter_N: pool 81-88 #D7D6D0
        40,-5 0,-5 -9,-1 -12,3 -13.5,20.5 -11,31 0,37 40,37 51,31 53,24 53,8 51,1
    plain_butter_N: bed 81-88 #9E734A
        46,-38 30,-38 30,-16 46,-16
    plain_butter_N: bed 81-88 #9E734A
        27,-38 11,-38 11,-16 27,-16
    plain_butter_N: bed 81-88 #9E734A
        8,-38 -8,-38 -8,-16 8,-16
    plain_butter_N: fan 81-91 #D7D6D0
        -25.5,14.5 -42.5,14.5 -45,15.5 -45.5,17.5 -45.5,34.5 -45,36.5 -42.5,37.5 -25.5,37.5 -23,36.5 -22.5,34.5 -22.5,17.5 -23,15.5
    plain_butter_N: stairs 81-96 #DEB76A
        -21.5,-18.5 -42.5,-18.5 -45,-17.5 -45.5,-15.5 -45.5,-0.5 -45,1.5 -42.5,2.5 -21.5,2.5 -19,1.5 -18.5,-0.5 -18.5,-15.5 -19,-17.5
    office_navy_W: calculator 108-121 #DCCBAA
        -48.5,-24.5 -40,9.5 -38,13 -31.5,14.5 15,3 18.5,1 20.5,-5.5 12,-39.5 10,-43 3.5,-44.5 -43,-33 -47.5,-30
    office_navy_W: fan 108-118 #D7D6D0
        19.5,-39.5 19.5,-20.5 20,-18.5 22.5,-17.5 41.5,-17.5 43.5,-18 44.5,-20.5 44.5,-39.5 43.5,-42 41.5,-42.5 22.5,-42.5 20,-41.5
    office_navy_W: fan 108-118 #D7D6D0
        27.5,-10.5 27.5,4.5 28,6.5 30.5,7.5 45.5,7.5 48,6.5 48.5,4.5 48.5,-10.5 48,-12.5 45.5,-13.5 30.5,-13.5 28,-12.5
    office_navy_W: skylight 108-119 #D7D6D0
        -47,32 -45.5,38.5 -37.5,45.5 -28.5,45.5 -23,42 -19.5,36.5 -19.5,27.5 -23,22 -28.5,18.5 -37.5,18.5 -41,20.5 -45.5,25.5
    warehouse_W: vault 54-59.5 slope
        -32,53 68,53 68,-53 -32,-53
    warehouse_W: vault 59.5-63.3 slope
        -32,51.5 68,51.5 68,-51.5 -32,-51.5
    warehouse_W: vault 63.3-66.5 slope
        -32,47 68,47 68,-47 -32,-47
    warehouse_W: vault 66.5-68.9 slope
        -32,39 68,39 68,-39 -32,-39
    warehouse_W: vault 68.9-70.4 slope
        -32,28 68,28 68,-28 -32,-28
    warehouse_W: vault 70.4-70.4 #AE6737
        -32,15.5 68,15.5 68,-15.5 -32,-15.5
    warehouse_W: parcel 54-71 #B18C5D
        -68,23 -61.5,54.5 -60,55 -51,53.5 -46,52.5 -36.5,50 -36,49 -42.5,17.5 -44,17 -53,18.5 -58,19.5 -67.5,22
    warehouse_W: sign 54-62 #D7731A
        -63.5,-47.5 -63.5,7.5 -61,12 -58.5,13 -49,13 -44.5,10.5 -43.5,7.5 -43.5,-47.5 -46,-52 -49,-53 -58.5,-53 -61,-52

## Vehicles

Hyperrealistic, seen from straight above: glossy paint, clear coat, glass and
chrome that reflect their surroundings; no dark outline. The ground shadow is a
separate picture, never part of the vehicle's.
Every design is original: no real makes, badges or lookalikes. The player
drives the delivery van La Bola. The first car, a red sedan that followed
`car_image.png`, is retired (`art/retired/`); the parts below are the style it
set (`art/render_vehicle.py` has the exact values):

| Part | Look |
|---|---|
| body | one smooth surface with rounded shoulders and soft creases; never flat facets |
| paint | saturated metallic (sedan: red) under a clear coat |
| glass | neutral tint, see-through, with a moving reflection |
| cabin | modelled and dim: dashboard, instruments, steering wheel, seats, parcel shelf; no bright accents |
| details | shut lines, hood vents and duct, wipers, mirrors, antenna, lamps with lenses, spoiler |
| sky | dark horizon, a low bright band, a soft box around the sun and a long cloud near the zenith |

The same sky and sun light the whole fleet. Details under about 14 cm (1.3 px)
do not read in the game, so keep the strong shapes large.

Every vehicle has its own headlamp design: no two share a lamp shape.

A vehicle is modelled in Sculta (`art/vehicles/<name>.sculta`, evaluated after
`common.sculta`; 1 unit = 1 m, nose to +x) and exported to
`art/vehicles/<name>.obj`. Sculta cannot turn the light or render with alpha, so
Blender (Cycles, orthographic, no numpy) renders it:

    blender -b --factory-startup -P art/render_vehicle.py -- <name>
    blender -b --factory-startup -P art/tint_vehicle.py -- <name> intact OUT.png

Sizes, colour and lettering are in `FLEET` in `render_vehicle.py`, and a part's
material comes from its name (`paint_`, `glass`, `chrome_`, `trim_`, `white_`,
`beacon_`...). Lettering is in English.

The atlases go to `art/atlas/`, which is not committed:

- **Colour:** `<name>_<state>.png` is the vehicle with black paint and
  `<name>_<state>_paint.png` what the colour adds. The result is
  `base + colour * paint` in linear light, so glass, chrome and liveries are
  not tinted.
- **Damage:** `intact`, `dented` and `wrecked` atlases, damaged in four zones:
  front, rear, left and right. A cell can be assembled from any mix of them:
  the deformation fades to nothing at the cuts (front and rear beyond about a
  third of the half length from the middle, left and right split on the axis).
  The game takes `assets/sprites/<name>_dented.png` and `_wrecked.png`, tinted
  and at half the size of `<name>.png` (sedan: 1024 * 512). The cuts are at
  6.75 px from the middle in the sedan and the deliveries; the other vehicles
  have their own, in the tables below (`cut` in `pc_fleet`).
- **Shadow:** `<name>_shadow.png`, to the south east, drawn under the vehicle;
  its cells are larger than the vehicle's, at 2 texels per px (sedan: 72 * 48
  px). The three states share it.

The pizza delivery fleet is the face of the game. It shines like the rest, but
is old and well used: chips down to the primer, rusty edges and road dust. A
big pizza on the roof tells it from above.

| Vehicle | Body | Ornament | Headlamps | Collider, cell, shadow cell (px) |
|---|---|---|---|---|
| `delivery_a`, La Bola | round one-box van, red and cream | whole pizza with a slice pulled out | a single round one | 41 * 16, 51 * 25.5, 90 * 60 |
| `delivery_b`, La Nonna | 1930s panel van, green with cream fenders | giant slice | teardrops on the fenders | 42 * 16, 51 * 25.5, 90 * 60 |
| `delivery_c`, La Caja | small box truck, turquoise | pizza in an open box on rails, with the roof showing round it | slices with three projectors | 38 * 16, 48 * 24, 90 * 60 |

- For these, evaluate `pizza.sculta` between `common.sculta` and the vehicle.
- `cream_`, `primer_`, `card_` and the food parts (`crust_`, `cheese_`...) keep
  their colours; only `paint_` is tinted.
- Crashes break pieces off the pizza (`bites` in `FLEET`) and fold the box lid.
- "PIZZA N' CHEESE" is set in URW Bookman Demi Italic (AGPL-3 with a font
  exception); the font is not in the repository, only pictures of its letters.

The ambulance and the citizens' cars share that style, old and well used too.
Each tells what it is from above by its silhouette and what it carries. Shadow
cells are 90 * 60 px, the ambulance's 99 * 66.

| Vehicle | Body | Ornament | Headlamps | Collider, cell, cut (px) |
|---|---|---|---|---|
| `ambulance`, La Doctora | white box van with an orange nose | stethoscope round AMBULANCE | large round ones in painted bowls | 50 * 19, 60 * 30, 8.25 |
| `hatchback`, La Canica | small and round | folding canvas roof | almonds with a pupil | 35 * 15, 48 * 24, 6 |
| `familiar`, El Contador | family sedan with small tail fins | none, a clean roof | three small lenses in a row | 41 * 16, 51 * 25.5, 6.75 |
| `wagon`, La Excursion | long roof, wood trim | luggage on a chrome rack | square brackets round the corners | 42 * 16, 51 * 25.5, 6.75 |
| `suv`, La Cabra | square, dark flares and steps | ribbed roof, spare wheel behind | square ones behind a guard | 43 * 17, 51 * 25.5, 7.5 |
| `minivan`, La Guarderia | one curve from nose to tail | roof box, set to one side | one strip of light across the nose | 44 * 17, 51 * 25.5, 7.5 |

- For these, evaluate `common`, `pizza`, `fleet`, the vehicle and, for the
  citizens' cars, `citizen.sculta`, in that order.
- `enamel_`, `livery_`, `flare_`, `roofbox`, `canvas` and the luggage keep
  their colours. The ambulance is not tinted.
- `<name>.png` has the default colour. The citizens' other colours are
  `<name>_<colour>.png`, intact only and at half size, listed as `tints` in
  `FLEET`; they share the shadow.
- `black_sockets` under every lens is what a lost lens leaves in view.
- `loose` in `FLEET` moves pieces a crash knocks off their place (luggage, spare
  wheel, spoiler). They must not cross a cut: the renderer stops if they do.
- Keep mirrors clear of the cut too, or a lost one leaves a sliver behind.
- The ambulance has no red cross or star of life. AMBULANCE is set in Noto Serif
  Black Italic (OFL).

A vehicle is `assets/sprites/<name>.png`, an 8 * 8 atlas of 2:1 cells
with straight alpha, row by row. A cell (48 * 24 px for the sedan's 40 * 15
collider) is centred on the collider, with a transparent margin and no ground shadow; 256 * 128
texels. The car faces right in every cell: frame `i` is lit and reflects as
when it heads `i * 5.625` degrees clockwise of east, so the light turns
counter-clockwise by that angle, from the top left in frame 0 and the bottom
left in frame 16.

## Sprites

Realistic, rendered from above by `art/render_props_real.py`, on a transparent
background. The game casts a flat shadow of each body's outline 5 px to the
south east.

The collider spans 15/16 of a body's canvas, centred, so the picture is drawn
16/15 as wide as the collider:

| Body | Collider | PNG | Made by |
|---|---|---|---|
| cone | 10 px | 64 * 64 | `art/render_props_real.py` |
| crate | 32 px | 256 * 256 | `art/render_props_real.py` |
| boulder | 34 px | 256 * 256 | `art/render_props_real.py` |
| heavy crate | 56 px | 256 * 256 | `art/render_props_real.py` |

Without the atlas the car is `car_image.png` (996 * 522), drawn at 1/24 of its
size, about 41.5 px wide. Pictures are reduced at load; there are no mipmaps.

### Traffic signal

A striped post with an arm over the lane and three lamps hanging in depth: the
big top one is the only one that lights and changes colour, and the two below
show about half, always dark. `art/render_traffic_signal.py` renders it with
the vehicles' sky and sun. Straight alpha; "along" is the travel of the traffic
it controls, "left" is that driver's left, both from the middle of the foot, in
px.

| Picture `sprites/` | Size, grid | Cell | Middle of the cell (along, left) |
|---|---|---|---|
| `traffic_signal.png`, lamps off | 832 * 832, 4 * 4 headings | 39 * 39 px, 208 * 208 texels | 14.5, 14.5 |
| `traffic_signal_shadow.png` | 960 * 960, 4 * 4 headings | 120 * 120 px, 240 * 240 texels | 14.5, 14.5 |
| `traffic_signal_lens.png` | 384 * 128: red, amber, green | 24 * 24 px, 128 * 128 texels | the lit lens |

- **Headings:** row by row, frame `i` is lit as when the traffic heads
  `i * 22.5` degrees clockwise of east. In every cell that traffic faces right.
  Signals do not turn, so the frame is chosen once; turn the picture by the
  exact heading.
- **Lit lens:** drawn over the signal. One place for the three colours, (15.8, 24.3), turned with the
  signal and with its glow; it makes its own light, so it has no headings. Marks tell them apart without colour: a white bar on
  red, a white arrow along the travel on green, none on amber.
- **Foot:** 5.8 px wide, on the driver's right, 5 px outside the road's edge and 16 px before the
  crossing road's, so that the head clears a car waiting at the line.
- **Order:** the shadow under the vehicles; the signal, then its lit lens, over
  them and the trees and under the buildings.

### Street lamps

They match the signal. Made by `art/render_street_lamp.py`, with the same
headings, foot and order; "along" is the travel of the lane beside the kerb,
or against it on a one way road's left, so that the arm is over the road.
Nothing to light: the glass is as by day.

| Picture `sprites/` | Size, grid | Cell | Middle of the cell (along, left) |
|---|---|---|---|
| `street_lamp.png`, for the kerb | 576 * 640, 4 * 4 headings | 27 * 30 px, 144 * 160 texels | 8.25, 9 |
| `street_lamp_double.png`, for medians | 576 * 1024, 4 * 4 headings | 27 * 48 px, 144 * 256 texels | 8.25, 0 |
| each one's `_shadow.png` | 960 * 960, 4 * 4 headings | 120 * 120 px, 240 * 240 texels | as its lamp |

The globes are 8 px wide, at (12.2, 19.5) on the single lamp and
(12.2, 16.8 and -16.8) on the double one.

### Trees

Three static trees that lean to the north east, so the pot shows:
`basil` (round and leafy, clay pot), `fir` (tiered star, oak tub) and `palm`
(open fronds, cream and teal pot). `art/render_trees.py` renders them with the
vehicles' sky and sun. Straight alpha, already at the density they are drawn
at: do not reduce them at load. Middles are from the foot, the middle of the
pot, in px east and south.

| Picture `sprites/` | Size, 4 cells in a row | Cell | Middle: basil, fir, palm |
|---|---|---|---|
| `tree_<name>.png`, canopy | 768 * 192 | 72 px, 192 texels | (11, -8), (6, -5), (16, -12) |
| `tree_<name>_base.png`, pot and trunk | 448 * 112 | 42 px, 112 texels | (4, -4) |
| `tree_<name>_shadow.png` | 864 * 216 | 108 px, 216 texels | (30, 18), (26, 13), (34, 18) |

- **Cells:** four shapes of the same tree, not headings. Choose one per tree
  and use it in all three pictures.
- **Light:** trees never turn. Draw them at world angle 0, never turned or
  flipped, and the sun stays in the north west however the camera turns.
- **Order:** shadow, then base, under the vehicles; canopy over them and under
  the buildings.
- **Collider:** the pot, a static octagon of radius 7 px at the foot. Vehicles
  pass under the canopy, about 45 px wide.
- **Fade:** draw only the canopy at about 40% while the player's car is under
  it. The base stays opaque, so the obstacle never disappears.

### Smoke

No collider and no cast shadow. Straight alpha, 64 px square cells, at least 2
transparent texels around each.

`sprites/smoke.png` (1024 * 256, `art/render_smoke.py`): 16 ages (columns,
left to right) by 4 tones (rows): exhaust `#C2C2C4` peak alpha 35%, thin
`#EEEEEE` 45%, thick `#303030` 60%, black `#1C1C1C` 75%. A row's colour is on
every texel, transparent ones too. No light direction: puffs stay upright on
the screen. See `docs/plans/effects.md`.

## Level file

`assets/level.txt` holds terrain zones and roads as text. The format is in
`include/pc/level.h`. The same data drives grip and picture.

## Asset pipeline

The game ships and loads only `assets/`: `car_image.png`, `level.txt`,
`sprites/*.png`, `ground/*.png` and `buildings/*.png`. Generators and their
working pictures stay in `art/` (vehicles: see "Vehicles").

    python3 -I art/render_tiles.py SCAN_DIR     # download the scans
    python3 -B art/render_ground.py SCAN_DIR    # an earlier, flat ground
    blender -b --factory-startup -P art/render_ground_clean.py -- assets/ground

The last one makes the shipped ground, the same bytes each time with the same
Blender; `art/retired/render_ground_real.py` is the realistic set before it.

`SCAN_DIR` is outside the repository. `render_ground.py` needs numpy and Pillow.
The sprite generators need Blender; see their docstrings. `render_tiles.py` also
renders single tiles to `art/tiles/`, which the game does not use.

## Performance limits

For the CPU renderer:

- Ground chunks are opaque textures drawn with white vertex colours; anything
  else loses SDL's fast copy.
- A chunk's texture is 514 px (320 px of world plus a 1 texel border). SDL's
  software renderer draws nothing if such a texture exceeds about 1000 screen
  pixels, so check this before raising the zoom or the chunk size.
