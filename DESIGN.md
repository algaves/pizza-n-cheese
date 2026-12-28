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
- Bodies turn, so flat sprites are lit from overhead or symmetrically. The
  crates' and the cone's sheets (see "Crates and cones") have a picture for each
  heading's light instead.

## Palette

Mean colour of each ground picture, `assets/ground/`:

| Ground | Mean | Ground | Mean |
|---|---|---|---|
| asphalt | `#5C6068` | sand | `#DEC28E` |
| paving | `#B6AA95` | mud | `#624938` |
| dirt | `#987554` | water | `#488C9E` |
| gravel | `#8A8682` | ice | `#C2DBE7` |
| grass | `#6A8646` | detail (grey) | `#808080` |

For the island, beside them:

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
| promenade, beside a sea wall | `paving_promenade.png`, as the paving; mean `#CDC3AE` | pale warm slabs of 20 px, a small grey-green round stone where four meet |
| brick | `paving_brick.png`, as the paving; mean `#B29581` | muted terracotta, bricks of 10 * 5 px in pairs, each pair across the next |
| large stone | `paving_stone.png`, as the paving; mean `#A6A9AA` | slabs of 40 px, light grey, without the quay's lifting eyes; its shade must be one for each 40 px, or a slab shows its quarters |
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

The three other pavings have no marked piece: their four differ only in faint
clouds, and every 20 px line (40 for the stone) is a joint, where the shade of
the bake may change.

Where an island's beach is narrower than 12 px, the coast is a sea wall
(`bake_shore.c`), painted without a picture: from the waterline inland, 8 px of
wall face `#807568`, dark at its foot, then 10 px of coping in stones of 24 px,
the quay's `#D8CDB6` with a lit outer edge, and a dark joint. It shades the
first 16 px of the water.

Planks, joint and railing are lit from overhead, since they turn.

### Animated water

Made by `art/render_water.py`. The baked ground stays still: only the open sea
changes picture, and small sprites live over the coasts and the lakes.

| Picture | Size | What |
|---|---|---|
| `ground/sea.png`, `sea_1.png` to `sea_7.png` | 512 * 512, 320 px | a loop of 8 frames, `sea` is frame 0; 8 frames a second |
| `sprites/water.png` | 512 * 320, 32 px cells, 2 texels per px | 16 ages (columns, 0.1 s each) by 10 sprites (rows); straight alpha |

**Open sea.** Bake the open-sea chunk once per frame, with that frame as the
sea's picture, and draw the current one: it costs no more than a still sea.
Choose the frame when drawing: the slots keep the pointer of `ground->outer`,
which must stay the same. Every frame has the mean and contrast of `sea.png`,
and crests stay within a few px of where that has them. Coast chunks hold frame
0, so some crests are cut where they meet an animated one. To move their deep
part too, and that seam close to the shore, draw the chunk in 40 px squares, and
take those wholly past `_PC_OPEN_SEA` from the current open-sea chunk, at the
same place in it. Never blend two frames.

**Sprites.** Rows 0 to 2 are glints for the shallows, 3 to 5 for lakes, 6 to 9
clots of foam. Column 0 is empty and need not be drawn; the last is almost so.
Use `pc_draw_upright_part`: they have no light direction and stay upright on the
screen. Draw them right after the ground, under bridges and piers if those are
ever drawn apart, and never where a spot is a bridge, a pier or in shadow. Pick
places when a chunk is baked, not while drawing, and derive row, size, start and
rest from a hash of the place and of the turn.

- **Glints:** 13 to 18 px, one place per 24 px square in the shallows (16 to 56
  px from the shore), 3 in 10 squares in lakes, 10 px or more from their edge.
  Each lives 1.6 s, then rests 1.5 to 4.5 s and moves up to 4 px.
- **Foam laps:** seven clots 7 px apart along the shore, 13 to 18 px, the outer
  ones a third smaller and up to 0.3 s later. The engine moves them along the
  shore's normal, which makes the lap whatever its direction. By a beach from 15
  px out to 2 px and half way back; by a sea wall from 13 px to 8 px, and never
  nearer than 0.45 of the clot's size, or it climbs the wall. By a lake, which is
  calmer, a quarter smaller and from 9 px out to 3 px. A lap returns every 3.4 to
  5 s; one in five is left out.
- **Height:** a lake's sprites lie at the land's height and are drawn over it, the
  sea's at the water's, below it.
- **Limit:** 60 sprites alive at 640 * 480 (0.3 to 0.5 ms on the CPU renderer),
  30 where they are drawn over 40 screen px. Past it no new one starts; one that
  has started always runs to its last column, or it would pop.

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
| `<name>_roof.png` | 4; 2 for `arena`, `terminal` and `hangar` | the footprint and its overhang, with all that stands on the roof |
| `<name>_wallS.png`, `E`, `N`, `W` | 2 | that side and its overhang, seen from its front; from the ground to the top of the edge |
| `<name>_awning.png` | 4 | one row for each awning, 14 px deep, the wall at the top; as wide as the widest plus 4 px, centred. Those of `house`, `flats` and `apartments` end 9 px out, clear below, so that they do not hide the delivery mark at the door |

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
| `apartments` | 110 x 110 | 3 | 14 | 4 | 76 to 87 | |
| `terrace` | 200 x 84 | 2 | 5 | 5 | 50 to 56 | 24 over the edge, 58 to each side of the middle, east to west |
| `dock` | 150 x 90 | 2 | 6 | 4 | 49 to 58 | |
| `hotel` | 160 x 120 | 4 | 18 | 4 | 101 to 114 | |
| `containers` | 90 x 40 | 2 | 1 | 0 | 47 to 50 | |
| `barn` | 130 x 90 | 2 | 5 | 6 | 44 to 50 | 26 over the edge, 50 to each side of the middle, east to west |
| `greenhouse` | 110 x 60 | 1 | 5 | 4 | 25 to 29 | 18 over the edge, 34 to each side of the middle, east to west |
| `villa` | 130 x 100 | 1 | 12 | 5 | 23 to 33 | |
| `clubhouse` | 160 x 100 | 2 | 14 | 5 | 49 to 60 | |
| `dancehall` | 150 x 110 | 2 | 20 | 5 | 50 to 61 | |
| `hangar` | 200 x 150 | 2 | 8 | 4 | 46 to 55 | |
| `terminal` | 300 x 110 | 2 | 14 | 5 | 48 to 59 | |
| `tower` | 60 x 60 | 4 | 30 | 8 | 90 to 98 | |
| `arena` | 340 x 280 | 4 | 140 | 6 | 72 to 80 | |
| `lighthouse` | 44 x 44 | 4 | 22 | 7 | 90 to 97 | |
| `windmill` | 56 x 56 | 4 | 28 | 8 | 83 to 91 | |
| `garage` | 140 x 110 | 2 | 10 | 5 | 49 to 60 | |
| `gas_station` | 100 x 70 | 1 | 12 | 4 | 23 to 34 | |

`tower`, `lighthouse` and `windmill` are round: their corner radius is half the
footprint, and each wall picture shows the shaft from that side.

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
| `apartments` | S 0, 30, 27, 22 |
| `terrace` | S -87, 20, 26.5, 22.5; the same at -37, 13 and 63 |
| `dock` | S 0, 134, 41, 34 |
| `hotel` | S 0, 56, 30, 25 |
| `containers` | none, and no picture of them |
| `barn` | S 0, 54, 42, 37 |
| `greenhouse` | S 0, 24, 26, 22 |
| `villa` | S 0, 40, 26, 19 |
| `clubhouse` | S 0, 134, 28, 20 |
| `dancehall` | S 0, 64, 30, 23 |
| `hangar` | none, and no picture of them |
| `terminal` | S 0, 168, 29, 22 |
| `tower` | S 0, 26, 27, 22 |
| `arena` | S 0, 72, 40, 33 |
| `lighthouse` | S 0, 22, 26, 22 |
| `windmill` | S 0, 24, 26, 22 |
| `garage` | S 0, 124, 43, 36 |
| `gas_station` | S 0, 74, 25, 17 |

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
| `apartments` | coral, cream and teal | sofa on its rug |
| `apartments_mint` | mint, white and burgundy | cactus in a pot |
| `apartments_blue` | pale blue, cream and orange | cat asleep on a cushion |
| `terrace` | clay tiles; coral, butter, teal and ivory fronts | three chimneys, four windows |
| `terrace_slate` | slate tiles; rose, pale blue, ivory and mint fronts | the same |
| `terrace_ochre` | ochre tiles; green, white, burgundy and butter fronts | the same |
| `dock` | teal, blue walls, rust saw teeth | anchor, "CARGO" |
| `dock_navy` | navy, ivory walls, zinc saw teeth | coil of rope and buoy, "ROPES" |
| `hotel` | blue and white | pool, reception bell, "HOTEL" |
| `hotel_rose` | raspberry and ivory | pool, suitcase, "HOTEL" |
| `hotel_green` | green and mint | pool, room key, "HOTEL" |
| `containers` | orange, teal and burgundy | a white one, crooked, "FLOUR" |
| `containers_red` | red, butter and navy | the same, "TOMATO" |
| `containers_green` | green, pale blue and coral | the same, "CHEESE" |
| `bakery_gelato` | rose and mint | ice cream cone, "GELATO" |
| `bakery_ices` | blue and ivory | two ice lollies, "ICES" |
| `barn` | red boards, white trim, slate tiles | hen on her nest |
| `greenhouse` | glass and white bars, basil inside | tomato |
| `villa` | white and coral, clay deck | sunglasses, pool, parasol |
| `clubhouse` | cream and green, a putting green for a roof | golf ball, flag, "GOLF" |
| `dancehall` | raspberry, aubergine and yellow | mirror ball on a lit floor, speakers, "DANCE" |
| `hangar` | navy and yellow, rust vault | "7" on the vault, propeller, "HANGAR" |
| `terminal` | white, glass and blue | paper plane, roof lights, "AIRPORT" |
| `tower` | white and orange | dark glass cab, binoculars on its lid |
| `arena` | ivory and teal, seats in coral, yellow and blue | the bowl, football |
| `lighthouse` | red and white | lit lamp under a red cap |
| `windmill` | cream, white and blue | four sails, which do not turn |
| `garage` | petrol teal and yellow; one bay half open on a car lift | wrench, two tyres, "GARAGE" |
| `gas_station` | tomato red and cream | fuel pump with its hose, "FUEL" |

At most four awnings and ten blocks to a building, and 24 corners to a block's
outline (12 but for the large round ones).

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
   would show far from the car. A slope may also go down: the arena's stands,
   from the rim to the pitch, which stays above the roof's edge or it would not
   be drawn. A ball is plain sides up to its middle, then a dome of slopes.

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
    all apartments: fan 81-91 #D7D6D0
        29.5,-23.5 44.5,-23.5 47,-24.5 47.5,-26.5 47.5,-41.5 47,-43.5 44.5,-44.5 29.5,-44.5 27,-43.5 26.5,-41.5 26.5,-26.5 27.5,-24
    all apartments: bush 81-94 #B15832
        -43,48 -41,47 -39.5,45 -39.5,42.5 -39.5,40.5 -41.5,39 -43.5,38 -46,38.5 -49,42 -48.5,44.5 -48,46 -45.5,47.5
    all apartments: bush 81-94 #B15832
        -30,48 -28,47 -26.5,45 -26.5,42.5 -26.5,40.5 -28.5,39 -30.5,38 -33,38.5 -36,42 -35.5,44.5 -35,46 -32.5,47.5
    apartments: seat 81-94 #E3AE23
        8,9 10.5,5.5 16,-16 15,-20.5 11.5,-23 -31,-34 -36,-33 -38.5,-29.5 -44,-8 -43,-3.5 -39.5,-1 3,10
    apartments: back 81-101 #E3AE23
        19,-14.5 21,-17 22,-21 19.5,-25 18,-25.5 -35.5,-39 -37.5,-39 -42,-36 -42.5,-32 -42,-30 -38.5,-27.5 15,-14
    apartments: arm 81-96 #E3AE23
        -45.5,-1 -42.5,-1.5 -40,-5 -33.5,-30.5 -34.5,-34.5 -37.5,-37 -41,-37.5 -44.5,-35 -45.5,-33 -51.5,-8 -51.5,-6 -50.5,-3
    apartments: arm 81-96 #E3AE23
        15,12.5 17.5,9 23.5,-16 23,-20 19.5,-22.5 16.5,-23 13,-21 12,-19 5.5,6.5 5.5,8.5 7.5,12 10.5,13
    apartments: stairs 81-96 #C0563D
        29,44.5 45,44.5 47,44 48,41.5 48,26.5 47,24 45,23.5 29,23.5 26.5,24.5 26,26.5 26,41.5 26.5,43.5
    apartments_mint: pot 81-99 #B15832
        -11.5,16 -4.5,14 0,12 5.5,7 9,0.5 10.5,-4 11,-9 10.5,-14 9,-18.5 5.5,-25 0,-30 -4.5,-32 -14,-34 -19,-33.5 -23.5,-32 -28,-30 -33.5,-25 -37,-18.5 -38.5,-14 -38.5,-4 -35,5 -30,10.5 -23.5,14 -19,15.5
    apartments_mint: cactus 99-114 #458A4E
        -16.5,11 -6,9.5 -5.5,9 3,2 3,1.5 6,-9 3,-19.5 3,-20 -5.5,-27 -6,-27.5 -16.5,-29 -17.5,-28.5 -27,-24 -33,-15 -33.5,-14.5 -33.5,-3.5 -33,-3 -27,6 -17.5,10.5
    apartments_mint: stairs 81-96 #90C0AA
        29,44.5 45,44.5 47,44 48,41.5 48,26.5 47,24 45,23.5 29,23.5 26.5,24.5 26,26.5 26,41.5 26.5,43.5
    apartments_blue: cushion 81-89 #96B6CB
        -11,25.5 -5.5,24.5 0,22.5 9.5,15.5 16.5,6 18.5,0.5 19.5,-5 19.5,-11 18.5,-16.5 13.5,-27 9.5,-31.5 0,-38.5 -11,-41.5 -17,-41.5 -28,-38.5 -37.5,-31.5 -44.5,-22 -47.5,-11 -47.5,-5 -44.5,6 -37.5,15.5 -28,22.5 -22.5,24.5 -17,25.5
    apartments_blue: cat 87-103 #D58A3D
        -10,19.5 -0.5,16.5 3.5,13.5 7.5,10 10.5,6 12.5,1.5 14,-3.5 14,-10.5 5,-22 -0.5,-27 -5,-29.5 -10,-30.5 -15,-31 -20,-30 -24.5,-28.5 -28.5,-25.5 -32,-22 -34.5,-17.5 -36,-13 -36.5,-8 -35.5,8.5 -34,11 -28.5,15 -19.5,19
    apartments_blue: stairs 81-96 #96B6CB
        29,44.5 45,44.5 47,44 48,41.5 48,26.5 47,24 45,23.5 29,23.5 26.5,24.5 26,26.5 26,41.5 26.5,43.5
    all terrace: chimney 69.4-97.4 #A15237
        -57.5,-4.5 -42.5,-4.5 -41.5,-5 -40.5,-6.5 -40.5,-19.5 -41.5,-21 -42.5,-21.5 -57.5,-21.5 -59,-20.5 -59.5,-19.5 -59.5,-6.5 -59,-5.5
    all terrace: chimney 69.4-97.4 #A15237
        -7.5,21.5 7.5,21.5 9,20.5 9.5,19.5 9.5,6.5 8.5,5 7.5,4.5 -7.5,4.5 -8.5,5 -9.5,6.5 -9.5,19.5 -9,20.5
    all terrace: chimney 69.4-97.4 #A15237
        42.5,-4.5 57.5,-4.5 59,-5.5 59.5,-6.5 59.5,-19.5 59,-20.5 57.5,-21.5 42.5,-21.5 41.5,-21 40.5,-19.5 40.5,-6.5 41.5,-5
    all dock: tooth 53-69 slope
        -35,9.5 -35,-38.5 -69,-38.5 -69,9.5
    all dock: tooth 69-69 #D7D6D0
        -60,9.5 -60,-38.5 -62,-38.5 -62,9.5
    all dock: tooth 53-69 slope
        -1,9.5 -1,-38.5 -35,-38.5 -35,9.5
    all dock: tooth 69-69 #D7D6D0
        -25.5,9.5 -25.5,-38.5 -27.5,-38.5 -27.5,9.5
    all dock: tooth 53-69 slope
        34,9.5 34,-38.5 0,-38.5 0,9.5
    all dock: tooth 69-69 #D7D6D0
        9,9.5 9,-38.5 7,-38.5 7,9.5
    all dock: tooth 53-69 slope
        68,9.5 68,-38.5 34,-38.5 34,9.5
    all dock: tooth 69-69 #D7D6D0
        43.5,9.5 43.5,-38.5 41.5,-38.5 41.5,9.5
    dock: sign 53-61 #007A81
        -59.5,36.5 5.5,36.5 10.5,33.5 11,22 9.5,18 5.5,16.5 -59.5,16.5 -61.5,17 -64.5,20 -65,31.5 -64.5,33.5 -61.5,36
    dock: anchor 53-58.5 #C0563D
        46,43.5 53.5,37 58,30 58.5,26 58,22 56.5,18 53.5,15 46,8.5 20.5,21 18,24.5 18,27.5 20.5,31
    dock_navy: sign 53-61 #213D73
        -59.5,36.5 5.5,36.5 10.5,33.5 11,22 9.5,18 5.5,16.5 -59.5,16.5 -61.5,17 -64.5,20 -65,31.5 -64.5,33.5 -61.5,36
    dock_navy: coil 53-59 #C0A173
        39,40.5 45.5,38 49.5,32.5 55,17.5 39,13 33,13 27.5,15.5 23.5,20 22,26 23,32 27,37 32.5,40
    dock_navy: buoy 53-64 #C0563D
        61.5,39 66,36 67.5,32.5 66.5,27 64,24 59,22.5 55,23.5 53,25 51,28.5 51,33.5 53,37 55,38.5
    all hotel: loungers 108-112 #CDAA7D
        15,16.5 65,16.5 66,16.5 66.5,15.5 67,3 67,2 66.5,1.5 61,1.5 19,1.5 13.5,1.5 13,3 13.5,15.5
    hotel: base 108-114 #905834
        -34,13.5 -28.5,12 -22,8.5 -14.5,1 -10,-8 -9,-18.5 -10,-24 -13,-31 -16,-35.5 -19.5,-39 -28.5,-44 -34,-45.5 -44,-45.5 -49.5,-44 -58.5,-39 -63.5,-33 -67,-26.5 -68.5,-21 -68.5,-11 -67,-5.5 -63.5,1 -58.5,7 -54,10 -44,13.5
    hotel: bell 114-130 #D7A84E
        -34.5,10 -28,8 -20,3 -15,-5 -13,-11.5 -13,-20.5 -15,-27 -18.5,-33 -22,-36.5 -28,-40 -36.5,-42.5 -46,-41.5 -52.5,-39 -56,-36.5 -62,-29.5 -64,-25 -65.5,-18.5 -65.5,-13.5 -64,-7 -62,-2.5 -58,3 -54.5,6 -50,8 -43.5,10
    hotel: pool 108-113 #D7D6D0
        27,-2 51,-2 54.5,-2.5 58.5,-3.5 64.5,-7.5 68.5,-13.5 69.5,-17.5 70,-23 68.5,-30.5 67,-33.5 61.5,-39 54.5,-41.5 51,-42 27,-42 23.5,-41.5 16.5,-39 11,-33.5 8.5,-26.5 8,-21 8.5,-17.5 9.5,-13.5 13.5,-7.5 19.5,-3.5 23.5,-2.5
    hotel: parasol 117-122 #528AAE
        44,19 49.5,14.5 51,7.5 49.5,3.5 44,-1 40,-2 33.5,0.5 30.5,3.5 29,9 30.5,14.5 32,17 38.5,20
    hotel: sign 108-117 #528AAE
        -62,51.5 18,51.5 23,49 24,45.5 24,35.5 21.5,31 18,30 -62,30 -65.5,31 -68,35.5 -68,45.5 -67,49
    hotel: stairs 108-123 #D7D6D0
        46.5,48.5 65.5,48.5 67.5,48 68.5,45.5 68.5,34.5 67.5,32 65.5,31.5 46.5,31.5 44,32.5 43.5,34.5 43.5,45.5 44.5,48
    hotel_rose: suitcase 108-125 #905834
        -61,5 -9.5,-4 -8,-5 -7,-8 -12.5,-42 -15,-44.5 -17,-45 -68.5,-36 -70,-35 -71,-32 -65.5,2 -64.5,4
    hotel_rose: handle 114-118 #1A1A1E
        -42.5,7.5 -34,7.5 -26.5,4.5 -25.5,-1.5 -26.5,-1.5 -28.5,-1.5 -29.5,-1.5 -41.5,0.5 -45,1.5 -45,2
    hotel_rose: pool 108-113 #DED5C0
        27,-2 51,-2 54.5,-2.5 58.5,-3.5 64.5,-7.5 68.5,-13.5 69.5,-17.5 70,-23 68.5,-30.5 67,-33.5 61.5,-39 54.5,-41.5 51,-42 27,-42 23.5,-41.5 16.5,-39 11,-33.5 8.5,-26.5 8,-21 8.5,-17.5 9.5,-13.5 13.5,-7.5 19.5,-3.5 23.5,-2.5
    hotel_rose: parasol 117-122 #A6254C
        44,19 49.5,14.5 51,7.5 49.5,3.5 44,-1 40,-2 33.5,0.5 30.5,3.5 29,9 30.5,14.5 32,17 38.5,20
    hotel_rose: sign 108-117 #A6254C
        -62,51.5 18,51.5 23,49 24,45.5 24,35.5 21.5,31 18,30 -62,30 -65.5,31 -68,35.5 -68,45.5 -67,49
    hotel_rose: stairs 108-123 #DED5C0
        46.5,48.5 65.5,48.5 67.5,48 68.5,45.5 68.5,34.5 67.5,32 65.5,31.5 46.5,31.5 44,32.5 43.5,34.5 43.5,45.5 44.5,48
    hotel_green: tag 108-115 #C03A34
        -43.5,21 -27.5,13 -23.5,8 -23,3.5 -26,-2.5 -29.5,-5.5 -37,-6 -53,2.5 -56,5.5 -57,10 -54,17.5 -49.5,21.5
    hotel_green: key 110-117 #D7A84E
        -45.5,8.5 -42.5,6.5 -11.5,-31.5 -15.5,-37 -22.5,-42 -58.5,-20.5 -62,-17 -64.5,-11 -64.5,-6.5 -63.5,-2 -61,1.5 -50,8
    hotel_green: pool 108-113 #90C0AA
        27,-2 51,-2 54.5,-2.5 58.5,-3.5 64.5,-7.5 68.5,-13.5 69.5,-17.5 70,-23 68.5,-30.5 67,-33.5 61.5,-39 54.5,-41.5 51,-42 27,-42 23.5,-41.5 16.5,-39 11,-33.5 8.5,-26.5 8,-21 8.5,-17.5 9.5,-13.5 13.5,-7.5 19.5,-3.5 23.5,-2.5
    hotel_green: parasol 117-122 #237345
        44,19 49.5,14.5 51,7.5 49.5,3.5 44,-1 40,-2 33.5,0.5 30.5,3.5 29,9 30.5,14.5 32,17 38.5,20
    hotel_green: sign 108-117 #237345
        -62,51.5 18,51.5 23,49 24,45.5 24,35.5 21.5,31 18,30 -62,30 -65.5,31 -68,35.5 -68,45.5 -67,49
    hotel_green: stairs 108-123 #90C0AA
        46.5,48.5 65.5,48.5 67.5,48 68.5,45.5 68.5,34.5 67.5,32 65.5,31.5 46.5,31.5 44,32.5 43.5,34.5 43.5,45.5 44.5,48
    all containers: container 50-73 #D7D6D0
        -41.5,16 46,5.5 46.5,4.5 46,1.5 45,-10.5 44,-13.5 43.5,-14 -44,-3.5 -44.5,-2.5 -44,0.5 -43,12.5 -42,15.5
    bakery_gelato: cone 28-41 #C59052
        -36.5,10 -10.5,6.5 -7,5 -7,4 -7.5,3 -11,-5 -14,-11.5 -15,-12.5 -18,-11 -38.5,6 -38.5,8 -38,9
    bakery_gelato: scoops 28-42 #D7847F
        -5,8.5 0,7 3,4 7.5,-5 10,-11 8.5,-14.5 2.5,-16.5 -7.5,-19 -10,-19.5 -13,-18.5 -16,-16 -18,-12.5 -18,-9.5 -17.5,-7 -12.5,3 -10,6.5
    bakery_gelato: sign 28-35 #D7847F
        3.5,23 34.5,23 36,23 38,20.5 38.5,12 36,8.5 34.5,8 3.5,8 0.5,9 -0.5,12 0,20.5 2,23
    bakery_ices: lolly 28-37 #E3AE23
        -18,21 -17,19 -16.5,2.5 -16.5,0.5 -19.5,-12 -23.5,-16.5 -28.5,-16.5 -33,-12.5 -33.5,-8.5 -30,4 -29.5,6 -21,20
    bakery_ices: lolly 28-37 #D7D6D0
        -12,17 -10,16 -0.5,0 3,-12 3,-15 0.5,-19.5 -5.5,-20.5 -9,-18.5 -10.5,-16 -14,-3.5 -14,-1.5 -14,15
    bakery_ices: sign 28-35 #528AAE
        3.5,23 34.5,23 36,23 38,20.5 38.5,12 36,8.5 34.5,8 3.5,8 0.5,9 -0.5,12 0,20.5 2,23
    barn: nest 68-83 #E3AE23
        -19,22 -13.5,20.5 -8.5,17.5 -4.5,13.5 -1.5,8.5 -0.5,5.5 0,0 -0.5,-5.5 -1.5,-8.5 -4.5,-13.5 -8.5,-17.5 -13.5,-20.5 -19,-22 -25,-22 -30.5,-20.5 -35.5,-17.5 -41,-11 -44,-3 -44,3 -41,11 -37.5,15.5 -35.5,17.5 -30.5,20.5 -25,22
    barn: hen 81-99 #E5E3DC
        -19,14.5 -8,14 2,12.5 2,12 -2,3 -7.5,-6.5 -8.5,-7.5 -10,-9 -12,-10 -14,-11.5 -16.5,-12.5 -20,-13.5 -40.5,-17 -41.5,-17 -45,-12.5 -46.5,-7.5 -46,-6.5 -31.5,8.5 -30.5,9 -28.5,11 -26.5,12 -24.5,13.5 -22.5,14 -20.5,14.5
    greenhouse: tomato 39-53 #C0231A
        22,17 24.5,16.5 27,15 33,10.5 34.5,8.5 36.5,3.5 37,0.5 36.5,-2 34,-9 30.5,-13.5 26,-16 23.5,-16 15.5,-16 13,-15.5 10.5,-14 6.5,-10.5 5.5,-8 3.5,-0.5 3,2 3.5,4.5 6,9.5 8,11 14,15.5 16.5,16.5
    greenhouse: tomato 53-62.7 slope
        36,0 35.5,-4 34,-8 31.5,-11.5 28,-14 24,-15.5 20,-16 16,-15.5 12,-14 8.5,-11.5 6,-8 4.5,-4 4,0 4.5,4 6,8 8.5,11.5 12,14 16,15.5 20,16 24,15.5 28,14 31.5,11.5 34,8 35.5,4
    greenhouse: tomato 62.7-67.6 slope
        32.5,0 32.5,-3.5 31,-6.5 29,-9 26.5,-11 23.5,-12.5 20,-12.5 16.5,-12.5 13.5,-11 11,-9 9,-6.5 7.5,-3.5 7.5,0 7.5,3.5 9,6.5 11,9 13.5,11 16.5,12.5 20,12.5 23.5,12.5 26.5,11 29,9 31,6.5 32.5,3.5
    greenhouse: tomato 67.6-67.6 #C0231A
        26.5,0 26.5,-1.5 25.5,-3.5 24.5,-4.5 23.5,-5.5 21.5,-6.5 20,-6.5 18.5,-6.5 16.5,-5.5 15.5,-4.5 14.5,-3.5 13.5,-1.5 13.5,0 13.5,1.5 14.5,3.5 15.5,4.5 16.5,5.5 18.5,6.5 20,6.5 21.5,6.5 23.5,5.5 24.5,4.5 25.5,3.5 26.5,1.5
    villa: pool 28-33 #D7D6D0
        14,-4 38,-4 41,-4.5 46.5,-6.5 50.5,-10.5 52.5,-16 53,-21 52.5,-24 50.5,-29.5 46.5,-33.5 41,-35.5 38,-36 14,-36 11,-35.5 5.5,-33.5 3.5,-31.5 0,-26.5 -0.5,-24 -1,-19 -0.5,-16 1.5,-10.5 3.5,-8.5 8.5,-5 11,-4.5
    villa: lens 28-36 #C03A34
        10,32.5 19.5,31 21.5,30 26,27.5 28.5,23 29.5,18.5 28.5,11 27.5,9 25,5 23,3 18.5,1.5 13.5,1.5 4,3.5 -0.5,5 -2.5,7 -4,8.5 -5.5,11 -6,13 -6.5,15.5 -5,23 -4.5,25 -3,27.5 0.5,31 5,32.5
    villa: lens 28-36 #C03A34
        -29.5,40.5 -20,38.5 -15.5,37 -13.5,35 -10.5,31 -9.5,26.5 -10,24 -11.5,17 -13,14.5 -14.5,12.5 -18.5,10 -21,9.5 -26,9.5 -35.5,11 -37.5,12 -40,13 -42,14.5 -44.5,19 -45.5,23.5 -44.5,31 -43.5,33 -41,37 -36.5,40 -34.5,40.5
    villa: parasol 39-45 #E3AE23
        -22.5,-1 -20,-1.5 -15.5,-3.5 -13.5,-5.5 -11.5,-7.5 -9.5,-12 -9,-17.5 -9.5,-20 -11.5,-24.5 -15.5,-28.5 -19,-30 -21.5,-31 -26.5,-31 -29,-30 -32.5,-28.5 -34.5,-26.5 -37.5,-22.5 -39,-18.5 -39,-13.5 -37.5,-9.5 -36.5,-7.5 -33.5,-4.5 -31.5,-3 -26.5,-1
    villa: bush 28-41 #B15832
        -59,-33 -57,-34 -55.5,-36 -55.5,-38.5 -55.5,-40.5 -57.5,-42 -59.5,-43 -62,-42.5 -65,-39 -64.5,-36.5 -64,-35 -61.5,-33.5
    villa: bush 28-41 #B15832
        -47,-33 -45,-34 -43.5,-36 -43.5,-38.5 -43.5,-40.5 -45.5,-42 -47.5,-43 -50,-42.5 -53,-39 -52.5,-36.5 -52,-35 -49.5,-33.5
    villa: fan 28-38 #D7D6D0
        -56.5,-2.5 -43.5,-2.5 -41,-3.5 -40.5,-5.5 -40.5,-18.5 -41.5,-21 -43.5,-21.5 -56.5,-21.5 -59,-20.5 -59.5,-18.5 -59.5,-5.5 -59,-3.5
    clubhouse: flag 77-81 #C03A34
        44,-13 45.5,-22 44,-31 41.5,-31.5 39,-31.5 36,-31 33.5,-30.5 31,-29 28.5,-27.5 26,-25.5 18,-19.5
    clubhouse: sign 55-63 #237345
        -57.5,41.5 5.5,41.5 8.5,40.5 11,36.5 11,27 9.5,23 5.5,21.5 -57.5,21.5 -61.5,23 -63,27 -63,36.5 -60.5,40.5
    clubhouse: ball 55-73 #E5E3DC
        -33.5,8 -27,6 -20.5,1.5 -17,-4 -15.5,-7.5 -15,-15 -16,-19 -18.5,-25 -21,-28 -24.5,-30.5 -31.5,-33.5 -38,-34 -40.5,-33.5 -47.5,-30.5 -51,-28 -53.5,-25 -56,-19 -57,-15 -57,-11 -56,-7 -53.5,-1 -51,2 -47.5,4.5 -40.5,7.5
    clubhouse: ball 73-85.7 slope
        -15,-13 -15.5,-18.5 -18,-23.5 -21,-28 -25.5,-31 -30.5,-33.5 -36,-34 -41.5,-33.5 -46.5,-31 -51,-28 -54,-23.5 -56.5,-18.5 -57,-13 -56.5,-7.5 -54,-2.5 -51,2 -46.5,5 -41.5,7.5 -36,8 -30.5,7.5 -25.5,5 -21,2 -18,-2.5 -15.5,-7.5
    clubhouse: ball 85.7-92.2 slope
        -19.5,-13 -20,-17.5 -21.5,-21.5 -24,-25 -27.5,-27.5 -31.5,-29 -36,-29.5 -40.5,-29 -44.5,-27.5 -48,-25 -50.5,-21.5 -52,-17.5 -52.5,-13 -52,-8.5 -50.5,-4.5 -48,-1 -44.5,1.5 -40.5,3 -36,3.5 -31.5,3 -27.5,1.5 -24,-1 -21.5,-4.5 -20,-8.5
    clubhouse: ball 92.2-92.2 #E5E3DC
        -27.5,-13 -27.5,-15 -28.5,-17.5 -30,-19 -31.5,-20.5 -34,-21.5 -36,-21.5 -38,-21.5 -40.5,-20.5 -42,-19 -43.5,-17.5 -44.5,-15 -44.5,-13 -44.5,-11 -43.5,-8.5 -42,-7 -40.5,-5.5 -38,-4.5 -36,-4.5 -34,-4.5 -31.5,-5.5 -30,-7 -28.5,-8.5 -27.5,-11
    clubhouse: fan 55-65 #D7D6D0
        -8.5,-26.5 4.5,-26.5 6.5,-27 7.5,-29.5 7.5,-42.5 6.5,-45 4.5,-45.5 -8.5,-45.5 -10.5,-45 -11.5,-42.5 -11.5,-29.5 -10.5,-27
    dancehall: ball 55-75 #8A96A1
        7,9.5 11.5,7.5 17.5,2.5 21.5,-5.5 22.5,-10 22,-18 20.5,-22 18,-25.5 14.5,-29.5 8,-33.5 3,-34.5 -1.5,-34.5 -5.5,-34 -13,-30.5 -19,-24.5 -21,-21 -22.5,-16 -22.5,-11.5 -22,-7.5 -21,-3 -16.5,3.5 -13.5,6.5 -9,9 -1.5,10.5
    dancehall: ball 75-88.6 slope
        22.5,-12 21.5,-18 19.5,-23 16,-28 11.5,-31.5 6,-33.5 0,-34.5 -6,-33.5 -11,-31.5 -16,-28 -19.5,-23 -21.5,-18 -22.5,-12 -21.5,-6 -19.5,-1 -16,4 -11.5,7.5 -6,9.5 0,10.5 6,9.5 11.5,7.5 16,4 19.5,-0.5 21.5,-6
    dancehall: ball 88.6-95.5 slope
        18,-12 17.5,-16.5 15.5,-21 12.5,-24.5 9,-27.5 4.5,-29.5 0,-30 -4.5,-29.5 -9,-27.5 -12.5,-24.5 -15.5,-21 -17.5,-16.5 -18,-12 -17.5,-7.5 -15.5,-3 -12.5,0.5 -9,3.5 -4.5,5.5 0,6 4.5,5.5 9,3.5 12.5,0.5 15.5,-3 17.5,-7.5
    dancehall: ball 95.5-95.5 #8A96A1
        9,-12 9,-14.5 8,-16.5 6.5,-18.5 4.5,-20 2.5,-21 0,-21 -2.5,-21 -4.5,-20 -6.5,-18.5 -8,-16.5 -9,-14.5 -9,-12 -9,-9.5 -8,-7.5 -6.5,-5.5 -4.5,-4 -2.5,-3 0,-3 2.5,-3 4.5,-4 6.5,-5.5 8,-7.5 9,-9.5
    dancehall: speaker 55-71 #476A84
        -65,-17 -58,-17 -56,-17.5 -55,-20 -55,-40 -56,-42.5 -58,-43 -65,-43 -67,-42.5 -68,-40 -68,-20 -67,-17.5
    dancehall: speaker 55-71 #476A84
        58,-17 65,-17 67,-17.5 68,-20 68,-40 67,-42.5 65,-43 58,-43 56,-42.5 55,-40 55,-20 56,-17.5
    dancehall: sign 55-64 #E3AE23
        -58.5,48 18.5,48 23,46 25,42 25,30 23,27 18.5,25.5 -58.5,25.5 -64,28 -65,31.5 -65,42 -64,45
    dancehall: fan 55-65 #D7D6D0
        45.5,46.5 58.5,46.5 60.5,46 61.5,43.5 61.5,30.5 60.5,28 58.5,27.5 45.5,27.5 43.5,28 42.5,30.5 42.5,43.5 43.5,46
    hangar: vault 50-58.7 slope
        94,30 94,-68 -94,-68 -94,30
    hangar: vault 58.7-64.7 slope
        91,30 91,-68 -91,-68 -91,30
    hangar: vault 64.7-69.9 slope
        83,30 83,-68 -83,-68 -83,30
    hangar: vault 69.9-73.7 slope
        68.5,30 68.5,-68 -68.5,-68 -68.5,30
    hangar: vault 73.7-76.1 slope
        50,30 50,-68 -50,-68 -50,30
    hangar: vault 76.1-76.1 #AE6737
        27.5,30 27.5,-68 -27.5,-68 -27.5,30
    hangar: propeller 50-61 #CDAA7D
        -79.5,69 -9.5,58 -6,57 -1.5,52.5 -1,45.5 -3,42 -12.5,39 -82.5,50 -90.5,55.5 -91.5,60 -89,66 -83,69
    hangar: hub 58-70 #C0231A
        -44.5,63 -40.5,61.5 -38.5,59.5 -37,54 -37.5,51 -38.5,48.5 -40.5,46.5 -46,45 -49,45.5 -51.5,46.5 -54.5,51 -55,54 -54.5,57 -53.5,59.5 -51.5,61.5 -47.5,63
    hangar: sign 50-59 #213D73
        12.5,66.5 83.5,66.5 89,63.5 90,60 90,48 88,44.5 83.5,43 12.5,43 8,44.5 6,49 6,60 9,65.5
    terminal: light 54-62 #D7D6D0
        -129,-15 -55,-15 -52,-16 -50,-20 -50,-34 -52,-38 -55,-39 -129,-39 -132,-38 -134,-34 -134,-20 -132,-16
    terminal: light 54-62 #D7D6D0
        61,-15 131,-15 134,-16 136,-20 136,-34 134,-38 131,-39 61,-39 58,-38 56,-34 56,-20 57,-17
    terminal: sign 54-63 #528AAE
        -129.5,42.5 -14.5,42.5 -11,41 -8,36 -8,25 -9,22 -14.5,19 -129.5,19 -135,22 -136,25 -136,36 -135,39.5
    terminal: fan 54-64 #D7D6D0
        47.5,43.5 64.5,43.5 66.5,43 67.5,40.5 67.5,23.5 66.5,21 64.5,20.5 47.5,20.5 45.5,21 44.5,23.5 44.5,40.5 45,42.5
    terminal: fan 54-64 #D7D6D0
        73.5,43.5 90.5,43.5 92.5,43 93.5,40.5 93.5,23.5 92.5,21 90.5,20.5 73.5,20.5 71.5,21 70.5,23.5 70.5,40.5 71.5,43
    terminal: stairs 54-69 #D7D6D0
        108.5,41.5 131.5,41.5 134,40.5 134.5,38.5 134.5,23.5 133.5,21 131.5,20.5 108.5,20.5 106.5,21 105.5,23.5 105.5,38.5 106.5,41
    terminal: wing 59-72 #D7D6D0
        43.5,13.5 -4.5,-57.5 -16.5,-34.5 -16,-27.5 33,6.5
    terminal: wing 59-72 #D7D6D0
        43.5,13.5 32.5,7 -19.5,-22.5 -26,-19.5 -41.5,1.5
    terminal: fold 59-68 #A3A6A5
        43.5,13.5 -16,-27.5 -24.5,-29 -19.5,-22
    tower: cab 95-114 #476A84
        2.5,26 12.5,23 16.5,20 20,16.5 23,12.5 26,2.5 26,-2.5 23,-12.5 20,-16.5 16.5,-20 12.5,-23 2.5,-26 -2.5,-26 -12.5,-23 -16.5,-20 -20,-16.5 -23,-12.5 -26,-2.5 -26,2.5 -23,12.5 -20,16.5 -16.5,20 -12.5,23 -2.5,26
    tower: lid 114-121 #D7731A
        8,29 17,24.5 21,21 24.5,17 29,8 30,-2.5 29,-8 24.5,-17 21,-21 17,-24.5 8,-29 -2.5,-30 -8,-29 -17,-24.5 -21,-21 -24.5,-17 -29,-8 -30,2.5 -29,8 -24.5,17 -21,21 -17,24.5 -8,29 -2.5,30
    tower: barrel 121-135 #213D73
        9.5,18.5 24,12 24,10 23.5,8.5 18.5,-1.5 4,-26.5 2.5,-27 -7,-22.5 -7.5,-21 2.5,6 6.5,14.5 8.5,18
    tower: barrel 121-135 #213D73
        -3.5,26.5 10,18.5 10,17 9.5,15.5 3.5,5.5 -13,-18 -14.5,-18.5 -24,-13 -24.5,-11.5 -11.5,14.5 -7.5,22.5 -5,25.5
    tower: bridge 121-133 #8A8E94
        1,8.5 1.5,8.5 5.5,6 6.5,5.5 -1,-8.5 -1.5,-8.5 -5.5,-6 -6.5,-5.5
    arena: bowl 80-115 slope
        30,140 73.5,133 112.5,113.5 143.5,82.5 163,43.5 170,0 170,0 163,-43.5 143.5,-82.5 112.5,-113.5 73.5,-133 30,-140 -30,-140 -73.5,-133 -112.5,-113.5 -143.5,-82.5 -163,-43.5 -170,0 -170,0 -163,43.5 -143.5,82.5 -112.5,113.5 -73.5,133 -30,140
    arena: bowl 115-115.5 slope
        30,128 69.5,121.5 105,103.5 133.5,75 151.5,39.5 158,0 158,0 151.5,-39.5 133.5,-75 105,-103.5 69.5,-121.5 30,-128 -30,-128 -69.5,-121.5 -105,-103.5 -133.5,-75 -151.5,-39.5 -158,0 -158,0 -151.5,39.5 -133.5,75 -105,103.5 -69.5,121.5 -30,128
    arena: bowl 115.5-88 slope
        30,119 67,113 100,96.5 126.5,70 143,37 149,0 149,0 143,-37 126.5,-70 100,-96.5 67,-113 30,-119 -30,-119 -67,-113 -100,-96.5 -126.5,-70 -143,-37 -149,0 -149,0 -143,37 -126.5,70 -100,96.5 -67,113 -30,119
    arena: bowl 88-88 #528A3D
        30,77 54,73 75.5,62.5 92.5,45.5 103,24 107,0 107,0 103,-24 92.5,-45.5 75.5,-62.5 54,-73 30,-77 -30,-77 -54,-73 -75.5,-62.5 -92.5,-45.5 -103,-24 -107,0 -107,0 -103,24 -92.5,45.5 -75.5,62.5 -54,73 -30,77
    arena: ball 88-102 #E5E3DC
        0,17 4.5,17 7,15.5 11.5,12.5 13.5,11 15,8.5 17,3 17,-1 16,-6.5 14.5,-9.5 10.5,-13.5 6.5,-16 0,-17 -4.5,-17 -7,-15.5 -11.5,-12.5 -13.5,-11 -15,-8.5 -17,-3 -17,1 -16,6.5 -14.5,9.5 -10.5,13.5 -6.5,16
    arena: ball 102-112.3 slope
        17,0 16.5,-4.5 14.5,-8.5 12,-12 8.5,-14.5 4.5,-16.5 0,-17 -4.5,-16.5 -8.5,-14.5 -12,-12 -14.5,-8.5 -16.5,-4.5 -17,0 -16.5,4.5 -14.5,8.5 -12,12 -8.5,14.5 -4.5,16.5 0,17 4.5,16.5 8.5,14.5 12,12 14.5,8.5 16.5,4.5
    arena: ball 112.3-117.5 slope
        13.5,0 13,-3.5 11.5,-7 9.5,-9.5 7,-11.5 3.5,-13 0,-13.5 -3.5,-13 -7,-11.5 -9.5,-9.5 -11.5,-7 -13,-3.5 -13.5,0 -13,3.5 -11.5,7 -9.5,9.5 -7,11.5 -3.5,13 0,13.5 3.5,13 7,11.5 9.5,9.5 11.5,7 13,3.5
    arena: ball 117.5-117.5 #E5E3DC
        7,0 6.5,-2 6,-3.5 5,-5 3.5,-6 2,-6.5 0,-7 -2,-6.5 -3.5,-6 -5,-5 -6,-3.5 -6.5,-2 -7,0 -6.5,2 -6,3.5 -5,5 -3.5,6 -2,6.5 0,7 2,6.5 3.5,6 5,5 6,3.5 6.5,2
    lighthouse: lamp 94-113 #EDCD86
        0,12 3,11.5 7.5,9.5 9.5,7.5 11.5,3 12,0 11.5,-3 9.5,-7.5 7.5,-9.5 3,-11.5 0,-12 -3,-11.5 -4.5,-11 -7.5,-9.5 -9.5,-7.5 -11,-4.5 -11.5,-3 -12,0 -11.5,3 -11,4.5 -9.5,7.5 -7.5,9.5 -4.5,11 -3,11.5
    lighthouse: cap 112-116 slope
        18,0 17.5,-4.5 15.5,-9 12.5,-12.5 9,-15.5 4.5,-17.5 0,-18 -4.5,-17.5 -9,-15.5 -12.5,-12.5 -15.5,-9 -17.5,-4.5 -18,0 -17.5,4.5 -15.5,9 -12.5,12.5 -9,15.5 -4.5,17.5 0,18 4.5,17.5 9,15.5 12.5,12.5 15.5,9 17.5,4.5
    lighthouse: cap 116-127 slope
        17,0 16.5,-4.5 14.5,-8.5 12,-12 8.5,-14.5 4.5,-16.5 0,-17 -4.5,-16.5 -8.5,-14.5 -12,-12 -14.5,-8.5 -16.5,-4.5 -17,0 -16.5,4.5 -14.5,8.5 -12,12 -8.5,14.5 -4.5,16.5 0,17 4.5,16.5 8.5,14.5 12,12 14.5,8.5 16.5,4.5
    lighthouse: cap 127-127 #C0231A
        4.5,0 4.5,-1 4,-2 3,-3 2.5,-4 1,-4.5 0,-4.5 -1,-4.5 -2,-4 -3,-3 -4,-2 -4.5,-1 -4.5,0 -4.5,1 -4,2 -3,3 -2.5,4 -1,4.5 0,4.5 1,4.5 2.5,4 3,3 4,2.5 4.5,1
    windmill: cap 88-94 slope
        25.5,0 24.5,-6.5 22,-12.5 18,-18 13,-22 6.5,-24.5 0,-25.5 -6.5,-24.5 -12.5,-22 -18,-18 -22,-12.5 -24.5,-6.5 -25.5,0 -24.5,6.5 -22,12.5 -18,18 -13,22 -6.5,24.5 0,25.5 6.5,24.5 13,22 18,18 22,13 24.5,6.5
    windmill: cap 94-102 slope
        24,0 23,-6 21,-12 17,-17 12,-21 6,-23 0,-24 -6,-23 -12,-21 -17,-17 -21,-12 -23,-6 -24,0 -23,6 -21,12 -17,17 -12,21 -6,23 0,24 6,23 12,21 17,17 21,12 23,6
    windmill: cap 102-102 #528AAE
        12,0 11.5,-3 10.5,-6 8.5,-8.5 6,-10.5 3,-11.5 0,-12 -3,-11.5 -6,-10.5 -8.5,-8.5 -10.5,-6 -11.5,-3 -12,0 -11.5,3 -10.5,6 -8.5,8.5 -6,10.5 -3,11.5 0,12 3,11.5 6,10.5 8.5,8.5 10.5,6 11.5,3
    windmill: sail 106.5-109.5 #CDAA7D
        3.5,-1 10.5,-2 11.5,-2 35,-25 35,-26 32.5,-30 30,-32.5 26,-35 25,-35 2,-11.5 2,-10.5 1,-3.5
    windmill: sail 106.5-109.5 #CDAA7D
        -3.5,-1 -1,-3.5 -2,-10.5 -2,-11.5 -25,-35 -26,-35 -30,-32.5 -32.5,-30 -35,-26 -35,-25 -11.5,-2 -10.5,-2
    windmill: sail 106.5-109.5 #CDAA7D
        -26,35 -25,35 -2,11.5 -2,10.5 -1,3.5 -3.5,1 -10.5,2 -11.5,2 -35,25 -35,26 -32.5,30 -30,32.5
    windmill: sail 106.5-109.5 #CDAA7D
        26,35 30,32.5 32.5,30 35,26 35,25 11.5,2 10.5,2 3.5,1 1,3.5 2,10.5 2,11.5 25,35
    windmill: hub 104-113 #D7A84E
        0,6.5 4,5.5 5.5,4 6.5,0 5.5,-4 4,-5.5 0,-6.5 -2,-6.5 -4,-5.5 -5.5,-4 -6.5,-2 -6.5,0 -6.5,2 -5.5,4 -4,5.5 -2,6.5
    garage: shaft 55-65 #8A8E94
        -36.5,4.5 -13,-3 37,-21 32,-34 -17,-14.5 -40,-4
    garage: jaw 55-67 #8A8E94
        39.5,-46 35.5,-44.5 32,-42 29.5,-39 28,-35 27.5,-31 28,-27 29.5,-23.5 31.5,-20 35,-17.5 38.5,-16 42.5,-15.5
    garage: jaw 55-67 #8A8E94
        55.5,-40 54,-41.5 52.5,-43 51,-44 49,-45 47.5,-45.5 45.5,-46 43.5,-46.5 41.5,-46.5 39.5,-46 38,-37
    garage: jaw 55-67 #8A8E94
        39.5,-24 42.5,-15.5 44.5,-15.5 46.5,-16 48.5,-16.5 50.5,-17 52,-18.5 53.5,-19.5 55,-21 56,-22.5 57,-24.5
    garage: ring 55-67 #8A8E94
        -45.5,17.5 -41,17 -37,15 -34,12.5 -32,10 -31,7.5 -30.5,3 -31,-1 -32,-3.5 -34.5,-7 -37.5,-10 -41.5,-11.5 -46,-11.5 -48.5,-11 -54,-8.5 -56,-6.5 -58,-3 -59.5,1 -59.5,4 -59,6.5 -58,9.5 -55.5,13 -52,15.5 -49.5,16.5
    garage: sign 55-64 #E3AE23
        -49.5,49 33.5,49 38,47 40,43 40,31 38,28 33.5,26.5 -49.5,26.5 -55,29 -56,32.5 -56,43 -55,46
    garage: tyres 55-71 #252529
        -45,-26 -39.5,-30.5 -37.5,-37.5 -40,-44 -43.5,-47.5 -49.5,-48.5 -53,-48 -57.5,-45 -60.5,-40 -60.5,-35 -57,-28.5 -52,-25.5
    garage: fan 55-65 #D7D6D0
        44.5,19.5 59.5,19.5 61.5,19 62.5,16.5 62.5,1.5 62,-0.5 59.5,-1.5 44.5,-1.5 42.5,-1 41.5,1.5 41.5,16.5 42.5,19
    gas_station: pump 29-43 #C0231A
        -34,25.5 -8,21.5 -7,21 -6,20 -6,19 -6.5,16.5 -15.5,-20 -15.5,-21.5 -16,-22.5 -17.5,-24 -18.5,-24.5 -20.5,-25 -21.5,-25 -35.5,-22.5 -36.5,-22.5 -37.5,-22 -39,-20.5 -39.5,-19.5 -40,-17.5 -40,-16.5 -37,21.5 -36.5,24 -36,25 -35.5,25.5
    gas_station: hose 29-38 #252529
        -4.5,7.5 -1,5 0.5,0.5 1,-6 0.5,-12 -1,-18 -3.5,-22.5 -8,-25 -13,-24.5 -18,-21 -9,4 -7.5,6.5
    gas_station: sign 29-36 #C0231A
        3,28 39,28 43,26 44,23.5 44,15.5 43,13 39,11 3,11 -1,13 -2,15.5 -2,23.5 -1,26
    gas_station: fan 29-39 #D7D6D0
        27.5,-5.5 40.5,-5.5 42.5,-6 43.5,-8.5 43.5,-21.5 42.5,-24 40.5,-24.5 27.5,-24.5 25,-23.5 24.5,-21.5 24.5,-8.5 25,-6.5

`art/render_buildings.py` makes the pictures and prints the blocks; the parts it
builds with are in `art/building_parts.py`:

    blender -b --factory-startup --python-exit-code 1 \
        -P art/render_buildings.py -- [NAME ...] [--out DIR] [--samples N]
        [--facing S|E|N|W]

A set without a suffix faces south. `--facing` turns one under the same sun, for
a street on another side: a set of its own, called `<name>_E`, `_N` or `_W`.

### The filling station's canopy

It stands apart from `gas_station`, before its door: vehicles pass under it.
`draw_station.c` draws it. `art/render_canopy.py` makes its pictures, as
the trees': straight alpha, seen from straight above, already at the density
they are drawn at. One cell each, not square and not turned.

| Picture `sprites/` | Size | Covers | Middle, from the island's: east, south |
|---|---|---|---|
| `gas_canopy.png`, the roof | 368 * 232 | 138 x 87 px | (0, 0) |
| `gas_canopy_base.png`, island, two pumps, posts | 288 * 80 | 108 x 30 px | (0, 0) |
| `gas_canopy_shadow.png`, of both | 360 * 264 | 180 x 132 px | (18, 18) |

- **Pivot:** the middle of the island. 100 px south of the shop's middle leaves
  25 px between its wall and the roof.
- **Size:** the roof is 130 x 80 px with corners of 14, its edge from 34 to
  42 px high. The island is 100 x 19 px; the posts are 6 px wide, 43 px east and
  west of the pivot, and end at 34 px. A lane of 30 px stays free on each side.
- **Order:** shadow, then base, under the vehicles; then the posts and the roof
  over them and under the buildings.
- **Lean:** the roof is a flat picture at 42 px, moved away from the car like a
  building's (`540 / (540 - 42)`), and each post a white strip from its foot to
  the same point at 34 px.
- **Fade:** the posts and the roof at about 40% while the player's car is under
  it; on the CPU renderer from a faded copy, and without the shadow.
- **Light:** in the base it is that of the roof's shade. Turn the station by a
  few degrees at most: the shadow falls to the south east.
- **Collider:** the island alone.

### Turned sets

A facing is the side with the door. A building at any other angle takes the set
of the nearest facing, and the rest of its angle, 45 degrees at most, is
geometry. Angles in a level are clockwise on screen: 0 faces south, 90 west
(`_W`), 180 north (`_N`), 270 east (`_E`).

These exist, beside the 41 that face south: all the variants above but
`apartments`, `apartments_blue`, `terrace`, `terrace_ochre`, `dock_navy`,
`hotel`, `hotel_rose`, `hotel_green`, `containers_green` and `bakery_ices`.
Floors, corner radius, overhang, edge and ridge heights are the type's; a ridge
runs along the longer side.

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
| `containers_green_N` | 90 x 40 | none |
| `bakery_gelato_W` | 60 x 84 | W 0, 66, 24, 16 |
| `bakery_ices_N` | 84 x 60 | N 0, 66, 24, 16 |
| `containers_E` | 40 x 90 | none |
| `containers_red_W` | 40 x 90 | none |
| `apartments_E` | 110 x 110 | E 0, 30, 27, 22 |
| `apartments_blue_W` | 110 x 110 | W 0, 30, 27, 22 |
| `bakery_ices_E` | 60 x 84 | E 0, 66, 24, 16 |
| `terrace_E` | 84 x 200 | E -87, 20, 26.5, 22.5; E -37, 20, 26.5, 22.5; E 13, 20, 26.5, 22.5; E 63, 20, 26.5, 22.5 |
| `dock_navy_W` | 90 x 150 | W 0, 134, 41, 34 |
| `hotel_W` | 120 x 160 | W 0, 56, 30, 25 |
| `apartments_blue_N` | 110 x 110 | N 0, 30, 27, 22 |
| `dock_N` | 150 x 90 | N 0, 134, 41, 34 |
| `dock_navy_E` | 90 x 150 | E 0, 134, 41, 34 |
| `terrace_ochre_W` | 84 x 200 | W -87, 20, 26.5, 22.5; W -37, 20, 26.5, 22.5; W 13, 20, 26.5, 22.5; W 63, 20, 26.5, 22.5 |

An awning's middle is along its side, to the right as seen from its front.

All the sets of the levels together may take 25 MB to download and 100 MB
decoded. So render a facing only when a level
uses it.

Their blocks are those of the set that faces south, turned about the middle: a
corner (x, y) becomes (-y, x) for W, (-x, -y) for N and (y, -x) for E.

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
    blender -b --factory-startup -P art/tint_vehicle.py -- <name> dented OUT.png half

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
| `delivery_d`, La Fiera | chunky two-door sedan with wide hips, red with twin cream stripes, a cream spoiler and chrome side pipes | race roundel with a flat pizza slice instead of a number | a big and a small round lens in one frame | 40 * 15, 48 * 24, 90 * 60 |

- For these, evaluate `pizza.sculta` between `common.sculta` and the vehicle;
  for `delivery_d`, `pizza` and then `fleet.sculta`.
- La Fiera has no lettering: the roundel is its sign. The roundel is 7.8 px wide
  and its middle 2.76 px behind the vehicle's, just inside the cut at 6.75 px;
  do not move it back. In a crash it and the slice break (`bites`), the spoiler
  comes loose (`loose`) and in a wreck the hood opens with its stripes and vents.
- `cream_`, `primer_`, `card_` and the food parts (`crust_`, `cheese_`...) keep
  their colours; only `paint_` is tinted.
- Crashes break pieces off the pizza (`bites` in `FLEET`) and fold the box lid.
- "PIZZA 'N' CHEESE" is set in URW Bookman Demi Italic (AGPL-3 with a font
  exception); the font is not in the repository, only pictures of its letters.

The ambulance and the citizens' cars share that style, old and well used too.
Each tells what it is from above by its silhouette and what it carries. Shadow
cells are 90 * 60 px, the ambulance's 99 * 66, the fire engine's 120 * 80.

| Vehicle | Body | Ornament | Headlamps | Collider, cell, cut (px) |
|---|---|---|---|---|
| `ambulance`, La Doctora | white box van with an orange nose | stethoscope round AMBULANCE | large round ones in painted bowls | 50 * 19, 60 * 30, 8.25 |
| `police`, El Sargento | 1950s turtle back, navy with a white roof and doors | handcuffs on the hood, POLICE, two big beacons | half moons under frowning lids | 42 * 16, 51 * 25.5, 6.75 |
| `fire_engine`, La Sirena | short red pumper, white cab | ladder, coiled hose, FIRE, a brass bell | flames blown back | 62 * 22, 72 * 36, 10.5 |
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
- The ambulance has no red cross or star of life, the police car no badge. Their
  names and FIRE are set in Noto Serif Black Italic (OFL).
- Nothing on the road is longer than 62 px, or it cannot take the 45 px turns.

**Flashing lights:** `police`, `fire_engine` and `ambulance` have
`<name>_lights_a.png` and `<name>_lights_b.png`, with the lamps on the left (a)
and on the right (b) as if lit, a small glow and nothing else, in the same cells
and texels as `<name>.png`. Draw one over the body, turned the same way, and
change to the other every 0.25 s; the bodies' own lamps are unlit. The police car
is red on the left and blue on the right.

    blender -b --factory-startup -P art/render_vehicle.py -- <name> --lights assets/sprites

- The sun does not reach them, so the 64 cells are all alike: one would do.
- The lamps by the middle, all but the fire engine's and the ambulance's rear
  ones, are in the zones left and right. Dented, the police car and the fire
  engine keep them whole and may go on flashing; wrecked they are broken, so draw
  no lights. The ambulance loses its lamps already when dented.

A vehicle is `assets/sprites/<name>.png`, an 8 * 8 atlas of 2:1 cells
with straight alpha, row by row. A cell (48 * 24 px for the sedan's 40 * 15
collider) is centred on the collider, with a transparent margin and no ground shadow; 256 * 128
texels. The car faces right in every cell: frame `i` is lit and reflects as
when it heads `i * 5.625` degrees clockwise of east, so the light turns
counter-clockwise by that angle, from the top left in frame 0 and the bottom
left in frame 16.

## Boats

In the vehicles' style: gelcoat, varnished wood, chrome and glass under the same
sun and sky, original designs, no makes or registrations. Each has one feature
that reads from above. Modelled in Sculta (`art/boats/<name>.sculta`, evaluated
after `common`, `pizza` and `boats.sculta`; 1 unit = 1 m, the bow to +x, the waterline
at z = 0) and rendered by

    blender -b --factory-startup -P art/render_boats.py -- <name>

into `assets/sprites/<name>.png`, `<name>_shadow.png` and, at half size,
`<name>_<paint>.png`. There is no water, foam or wake in them. `boat_ski`, a jet ski,
is modelled but not rendered, to save its 0.4 MB.

| Boat | What tells it | Paints | Collider, cell, shadow cell (px) | Length, mass, top speed |
|---|---|---|---|---|
| `boat_pizza`, La Marinara | red and cream sister of the vans, a pizza on the roof, boxes in the stern; the player's | none | 44 * 19, 54 * 24, 84 * 68 | 4.9 m, 1100 kg, 15 m/s |
| `boat_speed`, El Peperoncino | a whole chilli on the foredeck | teal; `yellow`, `navy` | 44 * 17, 54 * 24, 72 * 56 | 4.9 m, 900 kg, 19 m/s |
| `boat_launch`, La Duquesa | mahogany planks, two cockpits, a picnic aft | none | 44 * 16, 54 * 24, 72 * 56 | 4.9 m, 1000 kg, 12 m/s |
| `boat_fishing`, La Sardina | an orange net, crates of fish on ice | blue; `red`, `green` | 43 * 19, 54 * 24, 96 * 80 | 4.8 m, 1800 kg, 6 m/s |
| `boat_trawler`, La Gamba | shrimp trawler: two raised booms with orange nets, crates of shrimp and one of lemons | teal | 136 * 41, 148 * 66, 264 * 184 | 15 m, 42 t, 5 m/s |
| `boat_patrol` | navy and white in an orange collar, PATROL, the police car's light bar | none | 81 * 27, 92 * 36, 132 * 80 | 9 m, 2600 kg, 20 m/s |
| `boat_cutter` | the same livery, bridge and radar mast, an orange rigid boat on the stern ramp | none | 164 * 41, 172 * 50, 252 * 144 | 18 m, 38 t, 11 m/s |
| `boat_sail`, La Siesta, moored | cream sail tied along the boom, red jib rolled | none | 43 * 16, 54 * 24, 124 * 108 | 4.8 m, 600 kg, moored |

- **Atlases** are the vehicles', centred on the pivot, 8 cells to a row, at 4
  texels per px (`boat_patrol` 3.2, `boat_trawler` and `boat_cutter` 2); shadows at 1, those
  two boats' at 0.5. `boat_pizza` has 64 headings in 8 rows; the others
  32 in 4 rows: frame `i` is the heading `i * 11.25` degrees clockwise of east.
  So the rows give the headings: height / (width / 8 * cell height / cell width).
- **On the CPU renderer** leave out the shadows of `boat_trawler`, `boat_cutter`, the
  ships and the crane, or draw them as plain outlines: their cells are large.
- **Berths:** small boats lie 24 px from a pier and 44 px apart, so those for the
  `boat` places are at most 44 px long and 20 wide. The trawler and the patrol
  boats do not fit there: they sail, or lie along a big pier as the ships do.
- **The patrol's lights** are steady, in the picture: red to port, blue to
  starboard, at x 4.5, y -+3.3 (`boat_cutter` 12, -+5), if the game is to flash them.
- **Points**, in px from the pivot, x forward and y to the right:

| Boat | Bow | Stem at the water | Stern at the water, half beam | Propeller | Helm |
|---|---|---|---|---|---|
| `boat_pizza` | 22 | 19.3 | -18, 6.9 | -21, 0 | 9.5, 3 |
| `boat_speed` | 22 | 19.3 | -17.6, 6.4 | -21, 0 | 0.5, 3 |
| `boat_launch` | 22 | 19.3 | -21.6, 2.3 | -17, 0 | 3.8, 2.7 |
| `boat_fishing` | 22 | 19.3 | -20.7, 7 | -18, 0 | 7, 0 |
| `boat_trawler` | 67.5 | 61.2 | -68.4, 15.7 | -62, 0 | 37, 0 |
| `boat_patrol` | 40.5 | 36.4 | -33.8, 10.8 | -38, +-3.2 | 9, 3.5 |
| `boat_cutter` | 81.5 | 74.3 | -81.9, 15.1 | -76, +-9 | 15, 0 |
| `boat_sail` | 21.8 | 19.1 | -21.2, 4.2 | none | -13, 1 |
| `ship_cargo` | 95.4 | 87.3 | -95.4, 16.7 | -88, 0 | -61, 0 |
| `ship_ferry` | 73.8 | 67.5 | -73.8, 18.4 | -68, 0 | 47, 0 |

- **Outlines**, port quarter first, then clockwise on screen, convex. The
  waterline is where foam goes; the collider is the deck's edge. Starboard mirrors
  port, so only port is given, from the stern to the bow, which is on the axis:

    boat_speed
        waterline -17.6,-6.4 -16.1,-7.2 -12.2,-7.6 -6.2,-7.9 0.9,-7.7
            7.9,-6.5 13.9,-4.1 17.9,-1.6 19.3,0.0
        collider -22.0,-2.0 -16.2,-7.7 -9.0,-8.4 0.0,-8.4 13.5,-5.7
            18.0,-3.4 20.7,-1.5 22.0,0.0
    boat_launch
        waterline -21.6,-2.3 -20.0,-4.2 -15.6,-6.0 -9.0,-7.0 -1.2,-7.4
            6.6,-6.6 13.3,-4.2 17.7,-1.6 19.3,0.0
        collider -21.6,-2.5 -20.7,-4.0 0.0,-7.9 13.5,-5.4 18.0,-3.2
            20.7,-1.4 22.0,0.0
    boat_fishing
        waterline -20.7,-7.0 -19.2,-7.8 -14.8,-8.2 -8.4,-8.5 -0.7,-8.5
            6.9,-8.0 13.4,-5.8 17.7,-2.4 19.3,0.0
        collider -20.7,-7.6 -18.9,-8.4 -10.8,-9.0 0.0,-9.2 12.6,-7.6
            17.1,-5.4 20.2,-2.7 22.0,0.0
    boat_sail
        waterline -21.2,-4.2 -19.7,-5.1 -15.3,-6.3 -8.8,-7.2 -1.1,-7.3
            6.6,-5.9 13.2,-3.3 17.5,-1.1 19.1,0.0
        collider -21.2,-4.5 -19.8,-5.4 -3.6,-7.9 10.8,-5.6 16.2,-3.2
            20.2,-1.1 21.8,0.0
    boat_pizza
        waterline -18.0,-6.9 -16.6,-7.7 -12.5,-8.2 -6.5,-8.4 0.6,-8.3
            7.8,-7.3 13.8,-4.7 17.8,-1.9 19.3,0.0
        collider -22.0,-2.2 -16.7,-8.3 -9.0,-9.0 0.0,-9.0 12.2,-7.0
            17.1,-4.5 20.2,-2.2 22.0,0.0
    boat_patrol
        waterline -33.8,-10.8 -31.1,-11.6 -23.5,-12.0 -12.1,-12.3 1.3,-12.2
            14.8,-10.8 26.2,-7.4 33.8,-3.1 36.4,0.0
        collider -40.6,-5.5 -31.5,-12.4 -18.0,-13.0 0.0,-13.2 24.3,-10.0
            32.4,-6.6 37.4,-3.6 40.5,0.0
    boat_cutter
        waterline -81.9,-15.1 -76.0,-16.8 -59.0,-18.2 -33.7,-18.6 -3.8,-18.5
            26.1,-16.9 51.4,-10.7 68.3,-4.1 74.3,0.0
        collider -81.9,-16.2 -73.8,-18.4 -55.8,-19.6 -9.0,-20.1 49.5,-14.1
            65.7,-8.4 76.5,-3.9 81.5,0.0
    boat_trawler
        waterline -68.4,-15.7 -63.5,-17.4 -49.4,-18.3 -28.4,-18.8 -3.6,-18.8
            21.2,-17.6 42.2,-12.4 56.3,-5.1 61.2,0.0
        collider -68.4,-16.9 -64.8,-18.5 -45.0,-19.8 -9.0,-20.2 43.2,-14.8
            56.7,-9.0 63.9,-4.3 67.5,0.0
    ship_cargo
        waterline -95.4,-16.7 -88.4,-23.8 -68.6,-25.8 -39.0,-26.1 -4.1,-26.2
            30.9,-26.1 60.5,-22.4 80.3,-9.7 87.3,0.0
        collider -95.4,-18.0 -92.7,-23.4 -54.0,-27.9 45.0,-27.9 65.7,-24.8
            81.0,-16.2 90.9,-7.6 95.4,0.0
    ship_ferry
        waterline -73.8,-18.4 -68.4,-23.9 -53.1,-25.2 -30.2,-25.4 -3.2,-25.4
            23.9,-25.1 46.8,-20.6 62.1,-9.8 67.5,0.0
        collider -73.8,-19.8 -71.1,-24.3 -54.0,-27.0 27.0,-27.0 47.7,-23.8
            62.1,-16.2 70.2,-8.1 73.8,0.0

### Ships and the port crane

They stand still, so they have no atlas of headings. The level turns ships 6 to
14 degrees from due east; a picture made for east, turned with the prop, is off
by as much from the sun, which does not show.

| Picture | What | Cell, texels per px | Shadow cell | Cells |
|---|---|---|---|---|
| `ship_cargo`, Santa Harina | coaster with the containers of `containers`, FLOUR and TOMATO | 200 * 65, 3.2 | 288 * 152 | 2 |
| `ship_ferry`, El Tiramisu | car ferry in cream and coffee, three cars of the fleet on deck | 160 * 60, 3.2 | 240 * 144 | 2 |
| `crane` | yellow gantry astride the pier, over the ships on both sides | 64 * 256, 3 | 240 * 384 | 1 |

- The cells are one under the other: the upper for a bow to the east, the lower
  for a bow to the west, each drawn facing right and turned to its angle. Take the
  lower when the angle is between 90 and 270. Shadows, at 1 texel per px, alike.
- A ship is 193 * 58 px, the ferry 150 * 57: they fit beside a pier with their
  middle 36 px from it, 210 px apart.
- The pictures are flat: nothing leans.
- The crane's x runs along its pier. It stands over ships, vehicles and people, so
  draw it with the canopies, and its shadow with the vehicles'. Vehicles pass
  between its legs, whose feet are 12 * 7 px at (+-20, +-45); only they may be
  solid. The girders are 96 px up and 251 px long.

### The delivery vans on the water

With the power-up a van sails as it is, without floats: its picture, its shadow
and, for the foam, its outline in `docs/plans/tracks.md`. The wake starts under the
middle of the rear bumper: x -20.5 for `delivery_a`, -20.3 for `_b`, -18.5 for `_c`,
-20.0 for `_d`.

## Sprites

Realistic, rendered from above by `art/render_props_real.py`, on a transparent
background. The game casts a flat shadow of the boulder's outline 5 px to the
south east, and of any of these that is drawn flat.

The collider spans 15/16 of a body's canvas, centred, so the picture is drawn
16/15 as wide as the collider:

| Body | Collider | PNG | Made by |
|---|---|---|---|
| cone | 10 px | 64 * 64 | `art/render_props_real.py` |
| crate | 32 px | 256 * 256 | `art/render_props_real.py` |
| boulder | 34 px | 256 * 256 | `art/render_props_real.py` |
| heavy crate | 56 px | 256 * 256 | `art/render_props_real.py` |

The cone's and the crates' are only the flat stand-ins of the pictures in "Crates and cones".

Without the atlas the car is `car_image.png` (996 * 522), drawn at 1/24 of its
size, about 41.5 px wide. Pictures are reduced at load; there are no mipmaps.

### Traffic signal

A striped post with an arm over the lane, and a yellow head of three equal
square sections: red at the top, amber, and green at the bottom, nearest the
driver. Each lamp has LEDs, a dark ring and a deep round hood, and lights in
its own place. The head stands upright and its lamps look at the traffic.
`art/render_traffic_signal.py` renders it with the vehicles' sky and sun.
Straight alpha; "along" is the travel of the traffic it controls, "left" is that
driver's left, both from the middle of the foot, in px.

| Picture `sprites/` | Size, grid | Cell | Middle of the cell (along, left) |
|---|---|---|---|
| `traffic_signal.png`, lamps off, each a dim tint of its colour | 832 * 832, 4 * 4 headings | 39 * 39 px, 208 * 208 texels | 14.5, 14.5 |
| `traffic_signal_shadow.png` | 960 * 960, 4 * 4 headings | 120 * 120 px, 240 * 240 texels | 14.5, 14.5 |
| `traffic_signal_lens.png` | 624 * 208, 3 * 1: red, amber, green | 39 * 39 px, 208 * 208 texels | 14.5, 14.5 |

- **Headings:** row by row, frame `i` is lit as when the traffic heads
  `i * 22.5` degrees clockwise of east. In every cell that traffic faces right.
  Signals do not turn, so the frame is chosen once; turn the picture by the
  exact heading.
- **Lit lens:** drawn over the signal, at the same place, size and angle: each
  cell has its lamp where the post's cell has it, with the light on its hood
  and a small glow, and the rest is clear. It makes its own light, so it has no
  headings. The lamps' middles are at (24.1, 24.3), (15.2, 24.3) and
  (6.4, 24.3). Their places tell them apart without colour. The LEDs are few
  and large, as smaller ones would flicker without mipmaps.
- **Head:** 27.7 px along, from 2.3 to 30, and 9.9 px wide.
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

### Props with height

Trees, street lamps and traffic signals stand upright at their real heights
(#145) and lean only with the view: a point at height `h` shows at
`eye + (p - eye) * 540 / (540 - h)`, as walls do. Trees are built of strips and
of pictures from above, as follows; the posts are solids, in the next section.
Pictures are in `assets/props/`, straight alpha, at the density they are drawn
at: do not reduce them at load. `art/render_props_3d.py` makes the trees'.

| Picture `props/` | Texels | Covers, px | What |
|---|---|---|---|
| `tree_<name>_pot.png` | 48 * 48 | 18 * 18 | pot and soil, from above |
| `tree_<name>_trunk.png` | 24 * see below | 9 wide | trunk |
| `tree_<name>_canopy.png` | 640 * 160, 4 shapes | cell 60 * 60 | canopy, from straight above |
| `tree_<name>_shadow.png` | 512 * 128, 4 shapes | cell 96 * 96, its middle (24, 24) east, south of the foot | shadow |

**Trunk:** a strip, `v` from the top at 0 to the foot at 1. Project the points
of the axis, then widen on the screen by half the width to each side, square to
the projected axis. It is the same on both sides of the axis, so it turns to
the eye unnoticed. One shorter than about 0.1 px is not drawn.

**From above** (pot, canopy): a square at its height, its middle projected and
its side times the same scale. Draw them at world angle 0, never turned: the
light is the world's.

| Tree | Pot, up | Trunk, up | Trunk's texels | Canopy, up |
|---|---|---|---|---|
| basil | 6 | 5 to 48 | 24 * 57 | 48 |
| fir | 6 | 5 to 40 | 24 * 47 | 40 |
| palm | 6 | 5 to 60 | 24 * 73 | 60 |

The canopy hides the pot from right above. Foliage is about 45 px wide, a
palm's 52, before the scale of its height.

**Shadows** lie on the ground, under the vehicles, from the upright models: 0.84
px to the south east for each px of height.

- **Order:** shadows, then feet and pots, under the vehicles; over them the
  trunks and canopies, then the posts. A trunk or a pole goes over the vehicles,
  as they pass behind it as seen from the eye.
- **Colliders** do not change: a radius of 7 px for a pot and 3 px for a post,
  at the foot.
- **Fade:** measure from the car to the canopy where it is drawn. Fade the
  canopy alone: the trunk and the pot stay.
- **In sight:** a part shows up to `h / (540 - h)` of its distance from the eye
  farther out than its foot: 0.13 at the most.

### Posts as solids

Street lamps and traffic signals are solids at their real size, drawn as the
buildings are (#159): each face has a picture made square to it, with no
perspective or foreshortening of its own, and the engine projects its corners,
each by its own height. `art/post_parts.py` has the numbers and prints the
table below; `art/render_posts.py` makes the pictures from the same numbers.

| Picture `props/` | Texels | What |
|---|---|---|
| `posts.png`, opaque | 512 * 160: 4 * 2 blocks of 128 * 80 | every face of every post, once for each of 8 lights |
| `posts_lit.png`, straight alpha | 108 * 45: 3 columns, red, amber, green | the lit lens, 36 * 36 at the top; under it the lit underside of its brow, 22 * 6 from (1, 38) of the column |
| `signal_shadow.png` | 560 * 560, 4 * 4 headings | cell 140 px, its middle (17, 23) along, left of the foot |
| `lamp_shadow.png` | 448 * 448, 4 * 4 headings | cell 112 px, its middle (0, 15) |
| `lamp_double_shadow.png` | 592 * 592, 4 * 4 headings | cell 148 px, its middle (0, 0) |

**Parts.** Each has its own frame, in px: `x` out, `y` to the left of `x`, and
up. Its `turn` is that of `x` from the travel of the traffic ("along"), toward
that driver's left, in degrees. So `along = x cos(turn) - y sin(turn)` and
`left = x sin(turn) + y cos(turn)`.

| Post | Its parts, with their turn, in the order they are drawn |
|---|---|
| every one | foot 0, under the vehicles; the rest over them, from pole 0 |
| signal | neck 90, arm to 19.2 at 90, head 0: see "Signal order" |
| lamp | neck 90, arm to 19.5 at 90, globe |
| double lamp | twin neck and arm to 16.8 at 90, the same at -90, then both globes |

- **Pole and arm:** one square tube 3.4 px wide, up to a neck that slants out to
  the arm, whose top is at 46.7. The neck and the arm share the slanted cut
  between them. The far end is inside the globe or under the head. The pole
  begins on top of the foot and not at the ground, or it would cover the
  foot's near side, which is drawn before the vehicles.
- **Signal order:** the arm, the head's sides, its face, the lit lens, the
  brows. With `head_face` turned away, the brows go before the head, which then
  hides what is behind it, and there is no lit lens. With `head_side -90` in
  sight, the arm goes after everything, as it is nearer than that side.
- **Head:** 29.4 * 9.6 px and 5.4 deep, its face's middle at (-2.7, 24, 47), so that
  the arm runs straight to the middle of it. It is upright, its lamps looking at
  the traffic, red over amber over green, as a real signal. They are seen
  foreshortened, the more the nearer the eye is to overhead, and not at all from
  behind, where the back is plain.
- **Brows:** one flat visor over each lamp, 0.6 px deep, in place of the deep
  round hoods, which hid the lamps. A deeper one covers most of an upright lamp
  from a nearly overhead eye.
- **Globe:** its middle is at the arm's far end. It has eight sides that narrow
  downwards, eight slopes above them and a flat top, the last two of one
  picture from above, as for a building's dome. It never turns with its post:
  here `x` is east and `y` north. Side `k`, 0 to 7, looks `45 * k` degrees
  clockwise of east: turn side 0's corners by that, and take block `k`. Slope
  `k` is made the same way, with `u` and `v` turned about the picture's middle
  (92, 12); slopes and top are always of block 0.

**Faces.** Each line of the table is a picture, its side, and its corners as
`x,y,up@u,v`, clockwise from the top left as seen from outside; `u` and `v` are
texels inside a block, from its top left.

- **Block:** `floor((angle - turn - side) / 45 + 0.5) mod 8`, with the post's
  angle in degrees clockwise from east. The column is the block mod 4, the row
  the block / 4. A side's picture is lit as it is when that side looks
  `45 * block` degrees clockwise of east, so one picture serves all of them.
- **Turned away:** draw a face only if its projected corners go round clockwise
  on the screen, `y` down: twice the signed area is positive. No other test is
  needed, for tops neither.
- **Filtering:** each picture has a border of one texel of its own colours, so
  use the corners as they are, with no inset.
- **Pole cut short** (behind a building): any `up` between 2.7 and 39.74 is a
  corner, with `v = 25 + (39.74 - up) * 50 / 37.04`.
- **Lit lens:** a square of 13 px in the face's plane round its lens, over the
  face and under the brows, with the lens and a glow that reaches past the
  head; its corners are at the end of the table, from the cell's top left. The
  lit lamp's `brow_under` comes from `posts_lit.png` too, in place of
  its own: the same corners, `u - 80 + 36 * column` and `v - 27`. Neither has
  a block.
- **Left out**, as they are never seen, or too thin to be missed: the ends of
  the brows, the far end of an arm and the underside of its straight part.

    foot
      foot_top 0:
        -2.9,2.9,2.7@105,1 2.9,2.9,2.7@121,1 2.9,-2.9,2.7@121,17
        -2.9,-2.9,2.7@105,17
      foot_side 0:
        2.9,-2.9,2.7@1,67 2.9,2.9,2.7@17,67 2.9,2.9,0@17,73 2.9,-2.9,0@1,73
      foot_side 90:
        2.9,2.9,2.7@1,67 -2.9,2.9,2.7@17,67 -2.9,2.9,0@17,73 2.9,2.9,0@1,73
      foot_side 180:
        -2.9,2.9,2.7@1,67 -2.9,-2.9,2.7@17,67 -2.9,-2.9,0@17,73 -2.9,2.9,0@1,73
      foot_side -90:
        -2.9,-2.9,2.7@1,67 2.9,-2.9,2.7@17,67 2.9,-2.9,0@17,73 -2.9,-2.9,0@1,73
    pole
      pole 0:
        1.7,-1.7,39.74@118,25 1.7,1.7,39.74@127,25 1.7,1.7,2.7@127,75
        1.7,-1.7,2.7@118,75
      pole 90:
        1.7,1.7,39.74@118,25 -1.7,1.7,39.74@127,25 -1.7,1.7,2.7@127,75
        1.7,1.7,2.7@118,75
      pole 180:
        -1.7,1.7,39.74@118,25 -1.7,-1.7,39.74@127,25 -1.7,-1.7,2.7@127,75
        -1.7,1.7,2.7@118,75
      pole -90:
        -1.7,-1.7,39.74@118,25 1.7,-1.7,39.74@127,25 1.7,-1.7,2.7@127,75
        -1.7,-1.7,2.7@118,75
    neck
      neck_top 0:
        -1.7,1.7,39.74@51,45 5.84,1.7,46.7@77.95,45 5.84,-1.7,46.7@77.95,54
        -1.7,-1.7,39.74@51,54
      neck_side -90:
        -1.7,-1.7,39.74@51,56 5.84,-1.7,46.7@77.95,56
        7.16,-1.7,43.3@74.44,64.98 1.7,-1.7,38.26@54.93,64.98
      neck_side 90:
        5.84,1.7,46.7@77.95,56 -1.7,1.7,39.74@51,56 1.7,1.7,38.26@54.93,64.98
        7.16,1.7,43.3@74.44,64.98
      neck_side 0:
        7.16,-1.7,43.3@74.44,56 7.16,1.7,43.3@74.44,65 1.7,1.7,38.26@54.93,65
        1.7,-1.7,38.26@54.93,56
    neck, twin
      neck_top 0:
        0,1.7,41.31@57.08,45 5.84,1.7,46.7@77.95,45 5.84,-1.7,46.7@77.95,54
        0,-1.7,41.31@57.08,54
      neck_side -90:
        0,-1.7,41.31@57.08,56 5.84,-1.7,46.7@77.95,56
        7.16,-1.7,43.3@74.44,64.98 0,-1.7,38.26@51.64,61.93
      neck_side 90:
        5.84,1.7,46.7@77.95,56 0,1.7,41.31@57.08,56 0,1.7,38.26@51.64,61.93
        7.16,1.7,43.3@74.44,64.98
      neck_side 0:
        7.16,-1.7,43.3@74.44,56 7.16,1.7,43.3@74.44,65 0,1.7,38.26@51.64,65
        0,-1.7,38.26@51.64,56
    arm, to 19.2
      arm_top 0:
        5.84,1.7,46.7@1,45 19.2,1.7,46.7@36.24,45 19.2,-1.7,46.7@36.24,54
        5.84,-1.7,46.7@1,54
      arm_side -90:
        5.84,-1.7,46.7@1,56 19.2,-1.7,46.7@36.24,56 19.2,-1.7,43.3@36.24,65
        7.16,-1.7,43.3@4.48,65
      arm_side 90:
        19.2,1.7,46.7@36.24,56 5.84,1.7,46.7@1,56 7.16,1.7,43.3@4.48,65
        19.2,1.7,43.3@36.24,65
    head
      head_near 180:
        -2.7,28.8,32.3@81,41 -2.7,19.2,32.3@107,41 2.7,19.2,32.3@107,55
        2.7,28.8,32.3@81,55
      head_far 0:
        -2.7,19.2,61.7@81,25 -2.7,28.8,61.7@107,25 2.7,28.8,61.7@107,39
        2.7,19.2,61.7@81,39
      head_side -90:
        -2.7,19.2,32.3@1,29 -2.7,19.2,61.7@79,29 2.7,19.2,61.7@79,43
        2.7,19.2,32.3@1,43
      head_side 90:
        -2.7,28.8,61.7@79,29 -2.7,28.8,32.3@1,29 2.7,28.8,32.3@1,43
        2.7,28.8,61.7@79,43
      head_side 0:
        2.7,19.2,61.7@79,29 2.7,28.8,61.7@79,43 2.7,28.8,32.3@1,43
        2.7,19.2,32.3@1,29
      head_face 180:
        -2.7,28.8,32.3@1,1 -2.7,28.8,61.7@79,1 -2.7,19.2,61.7@79,27
        -2.7,19.2,32.3@1,27
    brow, red
      brow_out 0:
        -3.3,20,61.5@81,57 -3.3,28,61.5@103,57 -2.7,28,61.5@103,63
        -2.7,20,61.5@81,63
      brow_under 180:
        -3.3,28,60.8@81,65 -3.3,20,60.8@103,65 -2.7,20,60.8@103,71
        -2.7,28,60.8@81,71
      brow_front 180:
        -3.3,28,61.5@81,73 -3.3,20,61.5@103,73 -3.3,20,60.8@103,75
        -3.3,28,60.8@81,75
    brow, amber
      brow_out 0:
        -3.3,20,51.7@81,57 -3.3,28,51.7@103,57 -2.7,28,51.7@103,63
        -2.7,20,51.7@81,63
      brow_under 180:
        -3.3,28,51@81,65 -3.3,20,51@103,65 -2.7,20,51@103,71 -2.7,28,51@81,71
      brow_front 180:
        -3.3,28,51.7@81,73 -3.3,20,51.7@103,73 -3.3,20,51@103,75
        -3.3,28,51@81,75
    brow, green
      brow_out 0:
        -3.3,20,41.9@81,57 -3.3,28,41.9@103,57 -2.7,28,41.9@103,63
        -2.7,20,41.9@81,63
      brow_under 180:
        -3.3,28,41.2@81,65 -3.3,20,41.2@103,65 -2.7,20,41.2@103,71
        -2.7,28,41.2@81,71
      brow_front 180:
        -3.3,28,41.9@81,73 -3.3,20,41.9@103,73 -3.3,20,41.2@103,75
        -3.3,28,41.2@81,75
    globe
      globe_side 0:
        3.79,-1.57,47@20,67 3.79,1.57,47@29,67 2.68,1.11,44@27.68,76
        2.68,-1.11,44@21.32,76
      globe_top 0:
        3.79,1.57,47@101.92,7.89 3.79,-1.57,47@101.92,16.11
        2.54,-1.05,50.5@98.65,14.76 2.54,1.05,50.5@98.65,9.24
      globe_top 0:
        2.54,1.05,50.5@98.65,9.24 2.54,-1.05,50.5@98.65,14.76
        1.05,-2.54,50.5@94.76,18.65 -1.05,-2.54,50.5@89.24,18.65
        -2.54,-1.05,50.5@85.35,14.76 -2.54,1.05,50.5@85.35,9.24
        -1.05,2.54,50.5@89.24,5.35 1.05,2.54,50.5@94.76,5.35
    lit lenses
      red: -2.7,30.5,50.3 -2.7,30.5,63.3 -2.7,17.5,63.3 -2.7,17.5,50.3
      amber: -2.7,30.5,40.5 -2.7,30.5,53.5 -2.7,17.5,53.5 -2.7,17.5,40.5
      green: -2.7,30.5,30.7 -2.7,30.5,43.7 -2.7,17.5,43.7 -2.7,17.5,30.7

**Cost:** a signal is 8 to 19 faces, a lamp 12 to 19 and a double one 23 to
33, of which a globe takes 9 to 11: 8 slopes, a top of 6 triangles, and at most
4 sides that hardly show. The rest are quads. All but the lit parts is one
opaque texture, so a lamp is one draw call; the lit lens comes between the face
and the brows. The CPU renderer may draw a globe as its outer ring alone, flat
at 47, with the corners' own `u` and `v`: 6 triangles. Higher, the arm's end
would show beside it.

### Crates and cones

The crate and the heavy crate are solids, drawn as the posts are; the cone is a sprite that changes
with the side it is seen from and falls when it is hit (#176). Both lean from the same eye as the
walls: a point at height `h` shows at `eye + (p - eye) * 540 / (540 - h)`. All of it is a picture:
bodies, masses and colliders stay as they are. `art/crate_parts.py` has the numbers and prints the
table below; `art/render_crates.py` makes the pictures. They are at the density they are drawn at:
do not reduce them at load. Without them, draw `sprites/` flat, as before.

| Picture `props/` | Texels | What |
|---|---|---|
| `crate.png`, opaque | 784 * 278: 8 * 2 blocks of 98 * 139 | its top and its side, once for each of 16 lights |
| `heavy_crate.png`, opaque | 1360 * 452: 8 * 2 blocks of 170 * 226 | the same |
| `cone_stand.png`, straight alpha | 1056 * 528: 16 * 8 cells of 66, 22 px | columns: lights. Rows 0 to 6: the cone without its base, leaning more each row; row 7: the base |
| `cone_fall.png`, straight alpha | 1800 * 1200: 24 * 16 cells of 75, 25 px | 3 * 2 blocks of 8 * 8, one a pose: columns are lights, rows the side the eye is on |

**Crates.** The crate is 32 px square and 26 high, the heavy one 56 and 36: the footprint is the
collider, not the 16/15 of the flat pictures. The table is in the posts' form: a picture, its side,
and corners `x,y,up@u,v`, clockwise from the top left as seen from outside, `x` along the body and
`y` to the left of it, `u` and `v` in texels of a block. The four sides share one picture.

- **Block:** `floor((angle - side) / 22.5 + 0.5) mod 16`, with the body's angle in degrees
  clockwise from east, and `side` 0 for the top; column `block mod 8`, row `block / 8`. 16 lights
  and not the posts' 8, because a crate spins.
- **Which faces:** only those whose projected corners go round clockwise on the screen (`y` down).
  A box hides no face of its own, so no order is needed: the top and at most two sides, 3 quads in
  one draw call, 6 triangles.
- **Pictures** have a border of one texel of their own colours: use the corners with no inset. A
  side has 1.5 texels for each px up and 3 across, as it is seen aslant.

**Shadow** of a crate: one flat polygon in the shade of today's outlines, the outline (convex hull)
of the footprint and of the footprint moved by `0.594 * height` px both east and south: 15.4 px for
the crate, 21.4 for the heavy one. At most 6 corners, on both renderers.

**Order.** Crates and standing cones go over all vehicles and people, and under the engine's smoke,
trees, posts and buildings: they lean away from the player, so they cover only what is behind them
and never him. A fallen cone stays under the vehicles, as today, since its ends pass its collider.
Among crates and standing cones, of each two draw last the one on the eye's side: of the 8 lines
along the sides of both footprints take the one that keeps them farthest apart (or overlaps least);
the eye is on one side of it, and what is on that side goes last. The distance of their middles is
not enough beside the heavy crate.

**The cone** is 10 px wide, as its collider, and 16 high. Its pictures are drawn with their middle
on the body's, but for what follows, and turned.

- **Standing**, two sprites of 22 px. First the base: row 7, its middle
  projected as a point 1.2 px up (or its shade shows beside a far cone's foot), turned by the
  body's `angle`, column `floor(angle / 22.5 + 0.5) mod 16`. Then the cone: with `away` the direction from the eye to the
  body, in degrees clockwise from east, and `d` their distance, turned by `away`, column
  `floor(away / 22.5 + 0.5) mod 16`, row `min(6, floor(d / 45.9))`.
- **It falls** when it stands and its body moves faster than 18 px/s (2 m/s); slower, it slides
  standing. Then note `turn = 90 * floor((course - angle) / 90 + 0.5)`, with `course` the direction
  it moves in: it falls over the nearest side of its base, and its square does not turn. From then on its
  heading is `angle + turn`, and it follows the body's spin.
- **Fallen**, one sprite of 25 px turned by `heading`, the tip ahead. Block by the pose of the next
  table (block mod 3 across, block / 3 down); in it, column `floor(heading / 45 + 0.5) mod 8` and
  row `floor((away + 180 - heading) / 45 + 0.5) mod 8`.
- **While it falls** draw it, and its shadow, `3.8 * (1 - steps / 25)` px ahead of the body along
  `heading`, down to 0 at step 25: the first pose's base is then where it stood, and the lying cone
  ends with its middle on the body's.
- **Afterwards** it lies until the world starts again, or its body is put elsewhere: another hit
  makes it slide and roll, not fall. The state is one of the scene, stepped with the world: the
  steps since it fell, `turn` and `slid`.

| Pose | Block | When, in steps of 1/120 s since it began to fall |
|---|---|---|
| falling, 28 degrees | 0 | 0 to 10 |
| falling, 56 | 1 | 11 to 18 |
| falling, 84 | 2 | 19 to 24 |
| rolling, on the base's corner | 3 | from 25, while it moves faster than 5 px/s and `slid mod 10` is from 2.5 to 7.5 |
| lying, seen from near | 4 | from 25, otherwise, with `d` under 140 px |
| lying, seen from far | 5 | the same, from 140 px |

`slid` is the way it has gone sideways, in px: add `abs(velocity across the heading) / 120` each
step, but 0.6 at the most, or a fast one flickers between the two pictures. A quarter turn takes 10 px, so a cone that slides along its own axis does not roll, and one
that goes across it tumbles over the corners of its base.

**Shadow** of a cone: the outline of the six points of its pose in the table, `x,y,up` along the
heading (standing: along the angle), each moved by `0.594 * up` px both east and south.

    crate, block 98 * 139
      top 0: -16,16,26@1,1 16,16,26@97,1 16,-16,26@97,97 -16,-16,26@1,97
      side 0: 16,-16,26@1,99 16,16,26@97,99 16,16,0@97,138 16,-16,0@1,138
      side 90: 16,16,26@1,99 -16,16,26@97,99 -16,16,0@97,138 16,16,0@1,138
      side 180: -16,16,26@1,99 -16,-16,26@97,99 -16,-16,0@97,138 -16,16,0@1,138
      side -90: -16,-16,26@1,99 16,-16,26@97,99 16,-16,0@97,138 -16,-16,0@1,138
    heavy_crate, block 170 * 226
      top 0: -28,28,36@1,1 28,28,36@169,1 28,-28,36@169,169 -28,-28,36@1,169
      side 0: 28,-28,36@1,171 28,28,36@169,171 28,28,0@169,225 28,-28,0@1,225
      side 90: 28,28,36@1,171 -28,28,36@169,171 -28,28,0@169,225 28,28,0@1,225
      side 180: -28,28,36@1,171 -28,-28,36@169,171 -28,-28,0@169,225 -28,28,0@1,225
      side -90: -28,-28,36@1,171 28,-28,36@169,171 28,-28,0@169,225 -28,-28,0@1,225
    cone's shadow
      standing:
        -4.8,-4.8,0 4.8,-4.8,0 4.8,4.8,0 -4.8,4.8,0 0,-0.8,16 0,0.8,16
      falling 1:
        -8,-4.8,4.6 0.5,-4.8,0.1 0.5,4.8,0.1 -8,4.8,4.6 3.8,-0.8,16.5 3.8,0.8,16.5
      falling 2:
        -9.3,-4.8,8.1 -3.9,-4.8,0.2 -3.9,4.8,0.2 -9.3,4.8,8.1 6.6,-0.8,13.1 6.6,0.8,13.1
      falling 3:
        -8.5,-4.8,9.7 -7.5,-4.8,0.2 -7.5,4.8,0.2 -8.5,4.8,9.7 8,-0.8,6.6 8,0.8,6.6
      rolling:
        -7.5,-6.8,6.7 -9.9,0,0.3 -7.5,6.8,6.7 -5,0,13 7.3,-0.6,0.4 7.7,0.6,1.5
      lying, near:
        -6.5,-4.8,9.8 -9,-4.8,0.5 -9,4.8,0.5 -6.5,4.8,9.8 7.7,-0.8,0.9 7.7,0.8,0.9

**Cost:** 6 triangles a crate, 4 a standing cone and 2 a fallen one, and up to 4 for each shadow.
The four textures take 14 MB.

### Smoke

No collider and no cast shadow. Straight alpha, 64 px square cells, at least 2
transparent texels around each.

`sprites/smoke.png` (1024 * 256, `art/render_smoke.py`): 16 ages (columns,
left to right) by 4 tones (rows): exhaust `#C2C2C4` peak alpha 35%, thin
`#EEEEEE` 45%, thick `#303030` 60%, black `#1C1C1C` 75%. A row's colour is on
every texel, transparent ones too. No light direction: puffs stay upright on
the screen. See `docs/plans/effects.md`.

### Tracks and wakes

What tyres leave, what flies, and what boats and sinking vehicles do to the water. Made by
`art/render_effects.py` (plain Python). The rules and numbers are in `docs/plans/tracks.md`.
Straight alpha; empty texels carry a colour of their row. Nothing is lit from a side: tracks turn
with their vehicle, and puffs stay upright on the screen.

`sprites/tracks.png` (96 * 256): strips, 2 texels per px, one row of 16 texels (8 px across) each.
Along it goes 48 px whose ends join, in 4 columns of 24 texels: each 12 px of track takes the next.

| Rows | |
|---|---|
| 0 rubber, 1 sand, 2 sand_deep, 3 grass, 4 torn, 5 dirt, 6 mud, 7 gravel, 8 ice | what a tyre leaves: 1 and 3 rolling, 0, 2 and 4 slipping, the others both, stronger and wider when slipping |
| 9 wet, 10 dirty | on hard ground, by a tyre that comes out of water or mud |
| 11 foam, 12 ripple | a boat's bow wave, fast and slow; the crest is at the top, outwards |
| 13 to 15 | empty |

`sprites/spray.png` (768 * 1024): 64 px cells, 12 ages (columns, left to right) by 16 rows:
0 sand, 1 earth, 2 grass, 3 stones, 4 dust, 5 smoke (of tyres), 6 powder (ice), 7 splash,
8 and 9 churn (a propeller's wake, two to alternate), 10 ring, 11 froth, 12 bubbles, 13 silt,
14 drops (spare), 15 box. Drawn 5 to 72 px wide, growing with age; each says all of its fading.

- **Look:** fat, rounded, soft pieces, few of them, as the ground's. Rubber is nearly black, or it is
  lost on the asphalt. Grass is pressed pale and torn to brown earth. Sand and mud have raised pale edges.
  Foam is white `#F4F9F5` and breaks into a net of threads over paler water `#66B4BE`.
- **The box** is a pizza box that floats up after a pizza van sinks. It is the one cell that is turned.
- **A delivery van that sails** (the water power-up) looks just as on land, without floats. A line of
  foam, row 11, hugs its outline where it meets the water, and its ground shadow is half as strong.
- **A sinking vehicle** needs no picture: its own is tinted towards the sea, faded and narrowed from the
  nose to the tail by its vertices.

## People

Pedestrians: believable people seen from above, not toys. Real proportions,
folded cloth, matt fabrics and hair in strands; only plastic, rubber, leather
and eyes shine. Age, build and gait tell them apart as much as clothes, and each
has one bold thing that reads from far. Modelled in Sculta
(`art/people/<name>.sculta`, evaluated after `common.sculta` in an empty scene,
exported to `<name>.obj`, of which only positions and faces are kept).
`art/render_people.py` gives them bones, folds, hair and weave, poses them and
renders them with the vehicles' sky and a softer sun. They are drawn at 17.5 px
a metre, twice the world's scale: about 10 px across standing and 15 in full
stride. A true one would not read. All the frames of a person have one scale.

    blender -b --factory-startup -P art/render_people.py -- [NAME ...]

| `sprites/person_<name>.png` | Who | Where |
|---|---|---|
| `student` | slim teenager, hair in two puffs, yellow hoodie, red backpack | Old Quarter, North Town, Downtown, Cumin Hill |
| `sunhat` | woman strolling, small coral straw hat tipped back, turquoise dress | the Crescent and its beach, the keys, Olive Links |
| `swimmer` | tall man, red and white swim ring, orange shirt, long blue shorts, goggles | beaches, boardwalk and piers only |
| `grower` | sturdy farmer, dotted orange headscarf, crate of tomatoes on her hip | Farms, Hills, the market, Caraway |
| `parasol` | stooped old lady, pink and cream parasol, white shawl, lavender dress | the Crescent, Old Quarter, parks, the keys |
| `kid` | child running, blue cap with a red propeller, striped shirt | parks, Cumin Hill, Dough Point, the beach |
| `shopper` | stout old man, bald, white moustache, two full bags | Old Quarter, East Side, Market Street |
| `scarf` | woman in a hurry, emerald headscarf, coral coat, mustard bag | Downtown, North Town, East Side |
| `courier_man`, `courier_man_free` | tall, heavy, bearded pizza courier: red cap with a cream front, red jacket with cream sleeves; 350 and 321 KB | beside a parked delivery van, pizzerias, any door |
| `courier_woman`, `courier_woman_free` | slight, quick pizza courier with a ponytail: the cap, red polo piped in cream, navy trousers; 323 and 292 KB | the same |
| `chef_man` | stout cook with a grey moustache: tall pleated toque, white double-breasted jacket, green apron; 346 KB | pizzerias, restaurants, the market |
| `chef_woman` | pizza cook, solid and brisk: low white cap, red neckerchief, slate apron, a wooden peel on her shoulder; 332 KB | the same |
| `police_man` | upright young officer: peaked cap with a white top, navy uniform, white shoulder boards; 332 KB | beside police cars, Downtown, the harbour |
| `police_woman` | calm older officer, fair bun: navy cap and vest, pale blue shirt; 312 KB | the same |
| `medic_man` | tall paramedic of the 80s, full curls and moustache: orange zipped blouson with a navy yoke, stethoscope, navy cargo trousers, belt with pouches and radio, a big hard orange and white case; 326 KB | beside ambulances, Downtown |
| `medic_woman` | small, fast ambulance woman of the 70s, black hair with turned-up ends: burnt orange tunic with cream collar and belt, cream flares and side cap, a white enamelled case; 304 KB | the same |
| `postal_man` | lean postman near his pension, white beard: mustard cap, blue-grey shirt and shorts, mustard bag of letters, one in his hand; 326 KB | Old Quarter, North Town, the Crescent, any door |
| `postal_woman` | sturdy postwoman, auburn plait: blue-grey sun visor and bag, mustard shirt; 323 KB | the same |
| `onepiece` | full-figured woman in her fifties, raspberry one-piece edged in white, dark bun | beaches, boardwalk and piers only |
| `trunks` | broad man of thirty, lime green trunks, short fair hair | the same |
| `twopiece` | lean young woman, violet sports top and swim shorts edged in yellow, black ponytail | the same |
| `strawhat` | old man with a round belly and a white beard, small straw hat tipped back, teal spotted trunks | the same |

**Atlas**, the same for all: 1024 * 1024, 16 * 16 cells of 64 * 64 texels, 24 *
24 px (2.67 texels per px: do not reduce it at load). Straight alpha, RGBA, no
ground shadow. The pivot, between the feet, is the middle of the cell.

- **Rows, heading:** row `i` is a person heading `i * 22.5` degrees clockwise on
  screen from east, as a vehicle's frames are counted: row 0 faces right, row 4
  down. Unlike a vehicle, the figure itself is turned in the cell, and the sun
  is at the cell's top left in all of them.
- **GPU renderer:** take the row from the heading *in the world*, `round(heading
  / 22.5) mod 16`, and draw the cell as a quad in world axes, as a tree. The sun
  is right, and people turn smoothly with the ground when the camera does.
- **CPU renderer:** `pc_draw_upright_part`, 24 px, one copy each, never turned.
  Take the row from the heading *on the screen*, after the view transform. The
  cost: the sun stays with the screen, and people turn in steps of 22.5 degrees
  while the camera does.

**Columns, frames:**

| Column | Frame | Shown for | Moves along the heading |
|---|---|---|---|
| 0 to 7 | walk, a closed loop | by distance | 20 px a loop, 2.5 a frame (`kid` 16.4 and 2.05) |
| 8 | stand | 2 to 5 s, at random | 0 |
| 9 | stand, looking to the left with a hand out | 0.8 s | 0 |
| 10 | leap: pushing off | 0.08 s | 3 px |
| 11 | leap: in the air | 0.24 s | 13 px |
| 12 | crouch: landed, or getting up | 0.15 s | 2 px, 0 when getting up |
| 13 | tumble: down on the hands and knees | 0.12 s | 6 px |
| 14 | tumble: on the back, legs up | 1.1 s | 8 px, slowing down |
| 15 | tumble: sitting, legs out, dizzy | 0.6 s | 0 |

- **Walk:** choose the column from the distance walked, `floor(distance /
  advance) mod 8`, with an advance of 2.5 px, or 2.05 for `kid`: the planted foot
  then keeps its place at any speed, to within one advance. Usual speeds: 16
  px/s (6.4 frames a second), `kid` 18, `parasol` and `shopper` 12.
- **Couriers:** they walk to the door with a pizza box held level in both hands,
  and back to the van as `_free`, with empty hands and swinging arms. Change
  the picture in frame 8, at the door. They walk at 18 px/s, 2.5 px a frame.
- **In uniform:** 2.5 px a frame too, at 16 px/s, `chef_man` and `postal_man`
  13, `medic_woman` 20. The police wear navy and white, with POLICE on the back
  of the vest, and carry no weapon. The medics are retro, in the ambulance's
  orange: he of the 80s, with navy, she of the 70s, with cream. No reflective
  vest, red cross or star of life. The post office is our own: blue-grey and
  mustard, no badge.
- **Leap:** 10, 11, 12, then 8. Turn the person to where it leaps first: across
  the car's path, to the nearer side.
- **Tumble:** 13, 14, 15, 12, then 8. Turn the person to where it was pushed. It
  is a comic fall: nobody is hurt and what they carry stays with them.

The game loads the atlases of the level's cast, at scene load; a kind whose
picture is missing is not drawn. The people in swimwear live on the beaches and
all others beside the roads (`docs/plans/pedestrians.md`, section 11).

**Shadow:** `sprites/person_shadow.png`, shared, 32 * 32 texels for 16 * 16 px: a
soft round spot, black, alpha up to 46%, the same from every side. Centred (2.5, 2.5) px south east of the feet *in the world*, turned
with the camera. In frame 11 at (6, 6). GPU renderer only: the CPU
one leaves it out, as it would double the copies.

- **Collider:** a circle of radius 4 px at the feet, 3 for `kid`. A sensor: people
  do not push vehicles.
- **Order:** over the ground and the vehicles' shadows, all the people's shadows
  and then all the people; under the vehicles, tree canopies, lamps and buildings.
- **Memory:** 4 MB each once loaded, 34 MB for the eight, 4 MB more for each
  picture of a courier or of somebody in uniform. Load only those the level uses.

### Moves

Running, the people in swimwear, swimming, sunbathing and towels, made by
`art/render_people_moves.py`, which takes everything else from
`render_people.py`. The people in swimwear are modelled as the others, after
`common.sculta` and `bare.sculta`. They are adults in plain sports swimwear.

    blender -b --factory-startup -P art/render_people_moves.py -- KIND [NAME ...]

| KIND | File | Who |
|---|---|---|
| `walk` | `person_<name>.png` | the swimwear people, 16 columns as everybody's |
| `run` | `person_<name>_run.png` | the people of the table below |
| `beach` | `person_<name>_beach.png` | the swimwear people; `swimmer`, in his ring, has only columns 0 to 3 |
| `towels` | `towel_stripes.png`, `towel_pizza.png`, `towel_sunny.png` | |

Rows, light, straight alpha and texels per px are those of the walk atlas. The
files are indexed PNGs of 255 colours with alpha, a third smaller than RGBA;
`pc_load_image` gives the same RGBA.

**Run**, 512 * 1024, 8 * 16 cells of 24 px, the pivot between the feet: a closed
loop. A foot stands for 3 frames (0 to 2 the left, 4 to 6 the right), and in 3
and 7 both are in the air (`parasol` hurries: 4 frames each, never in the air).
Take the column from the distance run, `floor(distance / advance) mod 8`, and
the feet do not slide. Go from walking to running at frame 0 or 4 of both.

| Who | Advance, px | Loop, px | Usual speed, px/s |
|---|---|---|---|
| `student`, `scarf` | 4.6 | 36.8 | 48 |
| `swimmer` | 4.8 | 38.4 | 50 |
| `trunks`, `twopiece` | 4.9 | 39.2 | 54 |
| `sunhat`, a hand on her hat | 4.0 | 32.0 | 40 |
| `onepiece` | 4.0 | 32.0 | 42 |
| `grower` | 3.9 | 31.2 | 38 |
| `kid` | 3.8 | 30.4 | 44 |
| `strawhat` | 3.5 | 28.0 | 32 |
| `shopper` | 3.3 | 26.4 | 30 |
| `parasol` | 2.9 | 23.2 | 26 |
| `courier_man`, with the box | 3.7 | 29.6 | 38 |
| `courier_woman`, with the box | 4.4 | 35.2 | 48 |
| `courier_man_free` | 4.6 | 36.8 | 46 |
| `courier_woman_free` | 4.8 | 38.4 | 54 |
| `chef_man` | 3.2 | 25.6 | 28 |
| `chef_woman`, with her peel | 4.0 | 32.0 | 42 |
| `police_man` | 4.6 | 36.8 | 52 |
| `police_woman` | 4.5 | 36.0 | 48 |
| `postal_man`, a letter in his hand | 3.2 | 25.6 | 28 |
| `postal_woman` | 4.3 | 34.4 | 45 |
| `medic_man`, with his case | 4.3 | 34.4 | 47 |
| `medic_woman`, with her case | 4.6 | 36.8 | 52 |

**Beach**, 1792 * 1792, 16 * 16 cells of 42 px, 112 texels (`swimmer` 448 *
1792). The pivot is the middle of the body, and of the towel.

| Column | Frame | Shown for | Moves along the heading |
|---|---|---|---|
| 0 to 3 | treading water, a closed loop; `swimmer` drifting in his ring | 0.3 s each, `swimmer` 0.45 | 0 to 2 px/s |
| 4 to 9 | front crawl, a closed loop | by distance, 0.25 s each | 25 px a loop, 4.2 a frame, 16 px/s |
| 10, 11 | on the back: still, then the chest full and a knee and the head moved | 10 for 2 to 4 s, 11 for 0.8 to 1.5 s | 0 |
| 12, 13 | on the front: still, then a shin up and the head moved | the same | 0 |
| 14 | sitting back on the hands | as long as wanted; 0.4 s on the way | 0 |
| 15 | sitting over the knees | 0.4 s on the way | 0 |

- **Lying down:** 12 of the walk atlas, 15, 14, 10. Standing up is the reverse.
  On to the front: 14, 12. The heading is where the feet point: the head is at
  the other end in 10 to 13, so that nobody changes row to roll over. In 15 and 14
  the person looks along the heading.
- **Water:** what is under it is tinted `#2E8696` and fades to nothing 0.6 m
  down, by its alpha, over `sea` and `shallows` alike. No shadow in the water.
  `strawhat` takes his hat off to swim; on his back it is over his face, on his
  front over his nape.
- **For the game to add**, in px from the pivot, along the heading and to the
  left of it. Crawl: a small splash where the left hand goes in at the start of
  column 4, (16, 2.5), and the right one at 7, (16, -2.5); foam where the feet
  break the surface, (-16, 1) in columns 5 and 8 and (-16, -1) in 6 and 9, and a
  wake from there. Treading: a ripple ring of 7 to 10 px round (0, 0), once a
  loop. `swimmer`: his ring's outer edge is 6 px from (-1, 0).

**Towels:** 104 * 56 texels, 39 * 21 px, of which the towel is 33 * 17; the soft
dark edge is where it meets the sand. Lit from overhead, so drawn turned at any
angle, along the person's heading, on the same pivot, before all the shadows
of people. The slice's crust is at the head, opposite the heading. On the CPU renderer turn them to the
person's row. The usual round shadow suits 14 and 15; leave it out in 10 to 13.

- **Memory:** a run is 2 MB once loaded, a beach atlas 12.3 MB (`swimmer` 3.1),
  a walk 4. So a kind of the cast costs 6.3 MB, `swimmer` 9.4 and the others in
  swimwear 19.1. Load the beach ones only for a level with a beach.

## Doors and getting in

The format of the art for getting in and out and for the pizzas to collect (#62, #69,
#74). The doors and the courier's sheets are rendered. Places are "vehicle axes": px from the pivot, x
to the nose, y to the right (as an atlas cell, y down). The driver sits on the left, y < 0.

Decided: the game starts with the player on foot, who must get in, and gets out to collect
the pizzas; boxes do not slow them; the courier, a woman by default or a man, is chosen when
the game opens; doors move by themselves, and the passenger's is used when traffic is on
the driver's side.

### Door overlays

One small overlay of the driver's door for each delivery vehicle; no body atlas changes. It
holds the **leaf** and the **opening**, an opaque dark strip with the sill that covers the
closed door painted on the body (it reaches half a texel past it). Closed, nothing is
drawn. All hinge in front, behind the mirror, which stays on the body. The leaf is 1.8 px
thick with its armrest: body colour outside, a light edge, dark inside.

| Vehicle | Hinge | Rear edge, closed | Long | Cell's middle | Damage zone |
|---|---|---|---|---|---|
| `delivery_a` | (8.6, -7.9) | x 0.5 | 8.1 | (5, -11.5) | left |
| `delivery_b` | (2.6, -6.5) | x -5.4 | 8.0 | (-1, -10.5) | left |
| `delivery_c` | (12, -7) | x 7 | 5.0 | (9, -10.5) | front |
| `delivery_d` | (4.4, -6.9) | x -4.6 | 9.0 | (0, -10.5) | left |

The door opens to 20, 40, 60 and 75 degrees. `delivery_c`'s is the smallest and the one to
try first; `delivery_b`'s opens over the running board.

Files in `assets/sprites/`, the same for each vehicle:

| File | Size | Cell | Loaded, with reduced copies |
|---|---|---|---|
| `<name>_door.png` | 1024 x 512 | 64 texels, 5.33 a px | 2.8 MB |
| `<name>_door_dented.png`, `_door_wrecked.png` | 512 x 256 each | 32 texels | 0.7 MB each |
| `<name>_door_shadow.png` | 640 x 320 | 80 texels, 2 a px | 0.8 MB, GPU only |

- A cell is 12 x 12 px at the middle above, not the body's cell: an open door does not fit
  in that one.
- **32 headings**, 11.25 degrees apart. 16 columns, 8 rows: heading `h` and opening `k`
  (0 to 3) are in column `(h mod 4) * 4 + k`, row `h / 4`. The shadow has one cell a
  heading, fully open, 8 columns by 4 rows; a quarter of its alpha for each opening.
- Drawn with the body's pose and height view, turned about the vehicle's pivot, and by
  what is left between the body's heading and the door's.
- **Passenger's door:** heading `h` takes heading `(8 - h) mod 32`, v swapped, y negated;
  the shadow too.
- **Damage:** on the GPU the look of the zone in the table, on the CPU the body's. A
  missing look is the next milder one. Dented and wrecked are rendered as the bodies, with
  the closed door bent and then turned; wrecked, it hangs 4 degrees and opens to 15, 30,
  40 and 50, with cracked glass.
- **The shadow** holds only what the door adds to the vehicle's: alpha
  `1 - (1 - with) / (1 - without)`.
- **Making them:** `art/vehicles/<name>_door.sculta` with its `.obj`, and
  `art/render_doors.py -- <name>`, the vehicle's parts as holdouts that
  still cast shadows and reflect.

### The courier's sheets

For the woman and the man, in the format of "People" and "Moves" (64 texel cells of 24 px,
16 headings, 255 colours), so changing the number of pizzas changes only the file.

| In hand | Walk | Run | Speeds, px/s |
|---|---|---|---|
| nothing | `person_courier_<who>_free.png` | `..._free_run.png` | 18, 54 (made) |
| 1 pizza | `person_courier_<who>.png` | `..._run.png` | 18, 48 (made) |
| 2 or 3 | `person_courier_<who>_stack.png` | `..._stack_run.png` | as with 1 pizza |
| 4 or more | `person_courier_<who>_tower.png` | `..._tower_run.png` | as with 1 pizza |
| getting in and out | `person_courier_<who>_van.png`, 512 x 1024 | | |

The run's advance with a pile, in px a frame: `stack` 4.0 (woman) and 3.7 (man), `tower` 3.4
and 3.2; the walk's is 2.5 for all. A pile does not slow him. `art/render_courier.py` makes
these sheets.

- From above, a stack looks like one box, so the number is told by the outline. `stack` is
  three boxes, each turned some 12 degrees on the one below, 8.5 x 8.5 px. `tower` is five,
  leaning forwards, the arms spread and the head to one side to see past, about 10 x 10 px,
  never more than 11 px from the pivot. The top boxes sway 1 px against the step.
- `_van` is 8 columns by 16 rows. "Faces" is against the vehicle's heading, clockwise.

| Column | Frame | Faces |
|---|---|---|
| 0 | reaching for the handle with the left hand | 90 |
| 1 | pulling, weight on the back foot | 90 |
| 2 | ducking, a foot on the sill, a hand on the roof's edge | 90 |
| 3 | hips in, turning, the other leg still out | 45 |
| 4 | seated, hands in front | 0 |
| 5 | seated, the left arm out to the door | 0 |
| 6 | pushing the door shut from outside | 90 |
| 7 | leaning in with both arms: putting the boxes in or taking them | 90 |

### Getting in and out

Places in vehicle axes, so they follow a van that is pushed. At the passenger's door negate
y and "faces"; the pictures are not mirrored.

| | Stand | Step | Duck | Hips | Seat |
|---|---|---|---|---|---|
| `delivery_a` | (-2, -13.5) | (1.5, -12.5) | (2.5, -10.5) | (4, -7.5) | (6.5, -2.8) |
| `delivery_b` | (-8, -12) | (-4.5, -11) | (-3.5, -9) | (-2.5, -6) | (-1.6, -1.3) |
| `delivery_c` | (4.5, -12.5) | (7, -11.5) | (7.5, -9.5) | (8, -6.5) | (8.5, -1.8) |
| `delivery_d` | (-7, -12.5) | (-3.5, -11.5) | (-2.5, -9.5) | (-1.2, -6.5) | (0.2, -1.9) |

Column 5 reaches out: show 4 until the door is at its last opening, on a damaged van, and at
the passenger's door of all but `delivery_a`.

Getting in, the player first runs round to Stand at the nearer door. Steps are the world's,
120 a second, and the timings are to be tuned.

| Steps | Column, free hands | With pizzas | To | Door |
|---|---|---|---|---|
| 16 | 0 | standing with the stack | Stand | closed |
| 40 | 1 | the same, the door opens by itself | Stand | 4 openings, 10 steps each |
| 24 | walk | walk with the stack | Step | open |
| 24 | only with pizzas | 7; the stack goes at its middle | Step | open |
| 14 x 3 | 2, 3, 4 | the same | Duck, Hips, Seat | open |
| 14 | 5 | the same | Seat | open |
| 32 | 5 | the same | Seat | closing, 8 steps each |

The engine starts as the door begins to close, and the vehicle answers 120 steps later.

| Steps | Column, free hands | With pizzas | To | Door |
|---|---|---|---|---|
| 0 | the engine stops | | | |
| 40 | 5 | the same | Seat | opening |
| 14 x 3 | 4, 3, 2 | the same | Hips, Duck, Step | open |
| 24 | only with pizzas | 7; the stack comes at its middle | Step | open |
| 24 | walk | walk with the stack | Stand | open |
| 32 | 6 | standing; the door falls shut | Stand | closing |

- The door and the player need a strip from 5 px behind Stand to the hinge, 10 px wide from
  the flank: at the driver's door, else the passenger's, else nothing happens.
- Draw order: the vehicles' shadows, the door's, the people's; the people, the player last;
  exhaust; the vehicles, each with its door; canopies, lamps and buildings.
- Without a vehicle's door or the courier's `_van`, getting in and out takes no steps.
  Without `_tower` the `_stack` is used, without that the one box, without that `_free`;
  without a run, the walk, faster.

### The pizzas at the pizzeria

In `assets/icons/`, as the other items: 128 x 128 for a 32 px cell, never turned.

| Picture | What | When |
|---|---|---|
| `item_pizza`, the spinning stack of boxes (#78) | the one thing to collect | cooked: to take |
| `item_oven`, `item_oven_lit` | a round brick oven, the iron door ajar, twelve small lamps round it; lit, the embers bright | cooking: the two change every 0.25 s |
| `item_oven_lamp`, 32 x 32 | one lit lamp | one for each twelfth done |

Lamp `i` is at `30 i` degrees clockwise from the top, 8.4 px from the middle; on the CPU no
lamps. On the screen, a COOK sign like the power-up signs, a slice over a flame on ember
orange, its bulbs filling as the batch cooks; ready, it blinks for 3 s and goes.

### Delivery markers

The guide of a round (#69). By `art/render_markers.py`. Straight
alpha, the anchor at the middle of each picture. The four kinds are **base** (a
pizza box, tomato `#D4241C`), **door** (amber `#FFB930`), **beach** (teal
`#00808A`) and **park** (green `#3C8C28`, for parks and squares). Every mark of a delivery point is a thin ring in flat colour, by `art/make_halo.py`,
lying on the ground: no wall, no rising rings, no glow. It is a thing of the
world, turned and zoomed with the view, not upright on the screen. The guide
arrow keeps the kind's symbol.

**It goes away when the player is on it:** a mark fades out in a
quarter of a second while the player's place (the van, or the courier on foot)
is inside its circle, and comes back on leaving. On the CPU renderer it fades in
two steps, by a half-faded copy.

| Picture | Texels | Drawn at | Where |
|---|---|---|---|
| `icons/mark_door.png` | 256 x 256 | 32 px cell, ring 24 px across | on the ground at an order's door |
| `icons/mark_beach.png` | 256 x 256 | 32 px cell, ring 24 px across | on the ground at a beach order |
| `icons/mark_park.png` | 256 x 256 | 32 px cell, ring 24 px across | on the ground at a park's or square's order |
| `effects/pizza_flight.png` | 1536 x 768 | see "The box in flight" | the box thrown from the van; `art/render_toss.py` |
| `effects/pizza_toss.png` | 96 x 96 | the box fills 94%; spun and scaled by the engine | the earlier flat box; shown only while `pizza_flight.png` is missing |
| `hud/arrow.png` | 128 x 128 | 48 x 48 px times the instrument's scale `s` | at the window's edge; points to +x, turned to the target |
| `hud/arrow_base.png`, `arrow_door.png`, `arrow_beach.png`, `arrow_park.png` | 128 x 128 | the same | the symbol, over the arrow, never turned |
| `hud/count_pizza.png`, `count_money.png` | 96 x 96 | 24 x 24 px times `s` | beside the numbers: a pizza box, a gold coin with a slice |

- A ground mark is drawn with the items, under the vehicles; its middle is the
  stop. The engine halves its picture at load. A mark at a door is drawn over the posts' arms and the trees' leaves, so that they do not hide it. It may breathe between 1 and 1.1 of its size, once a second.
- An order that closes takes its mark and arrow away.
- Without a picture the plain shape is drawn.
- Over the counts, once there is one, the pizzas delivered since the start: the words "DELIVERED n".

### The box in flight

`effects/pizza_flight.png` (#175): the closed box as a solid, an ivory lid with the pizza
and a red line round it, its sides and the kraft tray under it. It spins once on the way
and sways, up to 46 degrees, so that its sides come into view. Indexed, straight alpha;
4.7 MB once loaded.

- **Sheet:** 16 columns by 8 rows of 96 x 96 texels. The box's middle is the cell's.
- **Row, heading:** row `r` is a flight towards `r * 45` degrees clockwise from east *in the
  world*: `r = round(heading / 45) mod 8`. Draw the cell as a quad in world axes, turned
  only by what is left, `heading - 45 r`, 22.5 degrees at most. The sun stays right, and the
  camera's turn is the quad's own.
- **Column, way gone:** `min(15, floor(16 t))`, `t` from 0 at the van to 1 in the hands. No
  other spin: the engine's own is for the flat picture alone. Column 0 is level and square
  to the way, and follows 15, so a long flight may go round twice, `floor(32 t) mod 16`:
  use it from 100 steps on.
- **Size:** the cell is 1.5 times the box's side. The side is 7 px, as in the hands, at both
  ends and 17.5 half way: `7 * (1 + 6 t (1 - t))`, times the height's scale. So the cell is
  10.5 to 26.3 px. It must not land larger than 7, or it shrinks when it is caught.
- **Where it ends:** in the customer's hands, 6.5 px from the feet towards the thrower. The
  step in which it lands it is not drawn any more, and the customer shows column 4.
- **Shadow:** `sprites/person_shadow.png`, 10 px, on the ground under it, (2.5, 2.5) px south
  east at the ends and up to 6 px more half way. On the CPU renderer the plain diamond.
- **CPU renderer:** an upright copy, never turned, the row from the heading *on the screen*,
  as with people.

### The customers

Somebody waits at every order and catches the box (#175). By `art/render_catch.py`:

    blender -b --factory-startup -P art/render_catch.py -- [NAME ...]

`sprites/person_<name>_catch.png`: 512 x 1024, 8 columns by 16 rows, in the format of
"People" (64 texel cells of 24 px, pivot between the feet, the same rows, light, renderers
and shadow). The sheets stand alone: nobody needs their walk to be a customer.

| Who | Where | Why |
|---|---|---|
| `shopper`, without his bags | doors | at home, his empty hands show; magenta reads on paving |
| `parasol`, without parasol or bag | doors | small and white-haired, unlike him; lavender |
| `student`, without her backpack | doors, parks | young; yellow reads on grass and paving |
| `sunhat` | parks | dressed to be outdoors; coral and turquoise |
| `twopiece`, `strawhat` | beaches | in swimwear; both sunbathe in the shipped level, so one can get up from the towel |

An order keeps its customer, chosen from its place and not at random each time. 2 MB each
once loaded, 12 MB for all six; a level without beach orders does not need the last two. The
web page must preload them by name, as the couriers'.

The person looks at the thrower: the heading is from the feet to the van, or to the courier
on foot, and while a box is in the air it is the flight's plus 180 degrees, and stays so.

| Column | Frame | Shown |
|---|---|---|
| 0 | waiting | while the order is open |
| 1 | waving, the right arm out | in turn with 0, 0.3 s each, four times, when the van comes within 200 px and every 4 s while it is near |
| 2 | ready: knees bent, both hands out | from the throw |
| 3 | reaching up, on the toes | the last 16 steps of the flight |
| 4 | caught, the box at arm's length | from the step it lands, for 10 steps |
| 5 | its weight taken, knees bent, leaning back | 20 steps |
| 6 | holding it, looking at the pizza | 1.5 s |
| 7 | holding it, looking up at the player | then, in turn with 6, 1.5 s each |

- **Timing:** 2 and 3 are counted back from the landing, so they fit the shortest flight, 48
  steps. The throw, its length and the pay do not change.
- **The box's middle**, px ahead of the feet for everybody whatever their size: 6.5 in column
  4, 5.4 in 5 and 5.8 in 6 and 7. It is level and square to the heading, 7 px a side.
- **Where:** the feet at the order's place (the door's, or the towel's middle; there leave
  the sunbather out). The box flies to 6.5 px before them.
- **Before and after:** the order closes at the throw, but its customer stays, holding the
  box, until out of sight. There is no picture of leaving with it.
- **On foot:** the courier hands it over with 2 as he comes within 30 px, then 5, 6 and 7;
  nothing flies. He is stopped 11 px short of the customer: they hardly overlap, and he is
  in the mark's ring (12 px), which fades.
- **Missing picture:** nobody is drawn, and the box still lands.

## Icons

`assets/icons/`, made by `art/render_icons.py` (`helm` by `art/render_helm_icon.py`). Straight alpha, the pivot at the
middle of each picture. `draw_instrument.c` draws the markers and `draw_items.c`
the items; the CPU renderer leaves out their shadows.

| Picture | Size | Drawn at | What |
|---|---|---|---|
| `map_<name>.png` | 64 * 64 | 12 to 16 screen px | minimap marker |
| `item_<name>.png` | 128 * 128 | 32 px cell, 4 texels per px; the item is about 19 px | pickup on the road |
| `item_<name>_shadow.png` | 128 * 128 | 64 px cell, 2 texels per px | its ground shadow |

| Name | Meaning | Marker | Item |
|---|---|---|---|
| `fuel` | gas station, fuel | red `#D4241C` | red pump, cream face with a drop, black hose, red nozzle |
| `wrench` | garage, repair | teal `#00808A` | steel, a ring and an open jaw, yellow grip |
| `helm` | water power-up: the van sails | none yet | ship's wheel, varnished wood, brass ring, hub and caps |
| `pizza` | the pizzas are cooked: take them | none yet | three pizza boxes, ivory, tomato and kraft, turning |
| `oven` | the pizzas cook: wait | none yet | cream dome, brick mouth, red base with twelve lamps |

- **Same objects:** they match the giant ones on the roofs of the gas station
  and the garage.
- **Markers:** flat, a cream `#FFF4DC` shape and rim on the badge, and a thin
  dark line `#2B262C` that keeps the rim visible over sand. One colour per
  meaning. Always upright on the screen, though the minimap turns. Halve them
  at load.
- **Items:** no rim: their own shading and a dark ground shadow set them off.
  Their sun is
  fixed to the world, so draw them at world angle 0, never turned or flipped.
- **Shadow:** drawn first, at the same middle, with the item 3 px off the road.
  To bob the item, move only its own picture.

### The pizza and the oven

`pizza` and `oven` by `art/render_pizza_icons.py`. `item_pizza.png` and its shadow are sheets, the
exception to the 128 * 128 of the others:

| Picture | Size | Cell | What |
|---|---|---|---|
| `item_pizza.png` | 2048 * 2048 | 16 * 16 of 128 texels, 32 px | a turning stack of three pizza boxes, to take; its sides show as the camera turns |
| `item_pizza_shadow.png` | 512 * 512 | 4 * 4 of 128 texels, 64 px | its ground shadow, one cell a turn of the boxes |
| `item_oven.png`, `item_oven_lit.png` | 128 * 128 | 32 px | the oven, in the stack's place while the pizzas cook; lit: its fire bright |
| `item_oven_shadow.png` | 128 * 128 | 64 px | its ground shadow, one for both |
| `item_oven_lamp.png` | 32 * 32 | 8 px | one lit lamp with its glow |

- **The stack:** the couriers' boxes: an ivory lid with a tomato border and a small pizza, kraft
  sides. It is seen a little from the screen's bottom side, so its front shows, and it is drawn
  **upright on the screen**. The sun stays with the world.
- **Its cells:** with `spin = step / 6 % 16 * 5.625` degrees (clockwise in the world) and `t` the
  angle the camera has turned the world on the screen, clockwise: column
  `round((spin + t) / 5.625) mod 16`, the stack's yaw on the screen (a quarter turn leaves it the
  same), and row `round(t / 22.5) mod 16`, which turns the light.
- **Its shadow** is drawn flat on the ground, turned with the world, with cell `step / 6 % 16` of
  its own sheet. Both middles are the ground under the stack. To bob it, move its picture alone,
  straight up the screen. Cell 0 is the one for a still.
- **The oven:** a cream dome with a brick mouth and a chimney, a pizza by the fire, on a round
  tomato base with twelve lamps, as the signs' bulbs. It stands on the ground: no bob. Show one of
  the oven and the stack, never both. The two pictures change every 30 steps (0.25 s).
- **Its lamps:** all are dark in the picture. Lamp `i`, from 0 at the top (north), clockwise, is at
  `a = 30 i` degrees, `(8.4 sin a, -8.4 cos a)` px from the middle, y down. Draw `item_oven_lamp`
  over the first `floor(12 * done)`, with `done` from 0 to 1: the last one lights as the pizzas are
  ready.
- **CPU renderer:** no shadows, as for the other items; stack, oven and lamps are rectangle copies.
  The lamps' offsets are in the oven picture's own axes: where it is copied upright on the screen,
  do not turn them with the camera either.

## Instrument

One round instrument in the lower right corner: the speed, the fuel, the engine
and the van's four sides, with a place for the delivery's time. Polished chrome,
a brass lip, a satin dial and tomato enamel, as on the dashboard of an old
delivery van. There are two versions, of the same size and in the same place:

- **With the tachometer**, a second satin dial in the middle. The game shows this
  one, and beside it a sign for each power-up that lasts.
- **With the map** in the middle. Kept, not shown.

Neither has the speed in figures: the dial tells it, in km/h or in mph. `art/render_hud.py` renders
both:

    blender -b --factory-startup --python-exit-code 1 -P art/render_hud.py

Lengths are in px of the 640 * 480 screen, times `s = min(width / 640,
height / 480)`. Positions are from the instrument's centre, x right and y down.
Angles are in degrees, clockwise on the screen from straight up. The centre is at
`(width - 88 s, height - 90 s)`: the whole is 168 * 170 px, 4 px from the
corner's edges.

Every picture has 4 texels per px. Reduce each at load
(`pc_create_reduced_image` to its px times `s`), and again if the window
changes size. It turns about its own middle, as `pc_draw_sprite` does. Those
marked 1:1 are made to the exact pixel (`pc_create_resized_image`) and copied at
their own size. A turned picture's middle that is given as a distance is
`(d sin a, -d cos a)`, with `a` the angle it is turned by.

### With the tachometer

From the back to the front:

| Order | Picture `hud/` | Texels | Px | Middle | Turned by |
|---|---|---|---|---|---|
| 1 | `dial_frame.png`, 1:1 | 672 * 680 | 168 * 170 | (0, 1) | 0 |
| 2 | `mph.png`, 1:1, only in miles | 672 * 680 | 168 * 170 | (0, 1) | 0 |
| 3 | `zones.png`, a part for each side | 168 * 104 | see below | see below | 0 |
| 4 | `shutter.png`, 1:1 | 80 * 40 | 20 * 10 | (21.5, 64) | 0 |
| 5 | `needle.png`, fuel | 32 * 120 | 8 * 30 | (-53, 53) | -100 empty to 100 full |
| 6 | `needle.png`, engine | 32 * 120 | 8 * 30 | (53, 53) | -100 dead to 100 sound |
| 7 | `dial_pointer.png`, speed | 40 * 112 | 10 * 28 | 69 from the centre, at its own angle | -110 at 0 to 110 at 200 km/h or 120 mph |
| 8 | `dial_tach.png`, its hub on the centre | 40 * 216 | 10 * 54 | 18 from the centre, at its own angle | -120 at 0 to 120 at 6000 rpm |

- **Tachometer:** `-120 + 0.04 * min(rpm, 6000)`, with `rpm` the engine that is
  heard, `PC_DRIVE_SCENE.sound.engine.rpm`, before its trim and misfires. It is
  stepped with the world even without an audio device. Its marks: idle 850
  (-86 degrees; 700 when dead), gear up at 3000 with no load to 4500 at full,
  top 5400 (96 degrees), which fourth gear reaches at 156 km/h. Red from 5000.
  Its needle is a long one of the small dials' kind, with a black hub, and the
  speed's blade hangs from the bezel, so they are not taken for each other.
- **The van's condition** is told by its four sides and the engine's dial. There is
  no health bar here: the one below is the player's.
- **Opaque:** `zones.png` and `shutter.png`. The glare on the glass is in the
  frame, under the needles.
- **CPU renderer:** all of it, with a sign, takes 0.1 ms at 640 * 480 and 0.5 at
  1920 * 1080, against 0.6 and 2.1 with the map: there is no fan and there are no
  arcs.

### Power-up signs

What lasts a while has a sign of its own, outside the instrument: a roadside sign
of the fifties, a tomato and chrome disc with a symbol and twelve bulbs, a cream
plate with a word, and a post that stands on the screen's lower edge. It shows
only while its power-up lasts.

| Order | Picture `hud/` | Texels | Px | Middle | When |
|---|---|---|---|---|---|
| 1 | `sign_sail.png`, 1:1 | 256 * 320 | 64 * 80 | see below | lit |
| 1 | `sign_sail_off.png`, 1:1 | 256 * 320 | 64 * 80 | the same | the dark half of a blink |
| 2 | `sign_bulb.png`, 1:1, once for each lit bulb | 32 * 32 | 8 * 8 | see below | lit |

- **Place:** the middle of sign `n`, from 0, is at `(width - (208 + 68 n) s,
  height - 40 s)`: a row from the instrument to the left, 4 px apart, along the
  lower edge. It is 80 px high and the van stays above it, so it covers only road
  already driven. Signs keep the order in which their power-ups began; when one
  ends, those to its left move up. On a screen of 4:3 the first two are right of
  the van, and six fit.
- **Bulbs:** one for each twelfth of the time left, 5 s when sailing:
  `lit = ceil(12 * left / whole)`, with `sail_steps` and `PC_SAIL_STEPS`. Bulb
  `i`, from 0 at the lower left, clockwise, is at an angle of
  `a = 23.5 * (i - 5.5)`, at `(25.2 sin a, -8 - 25.2 cos a)` from the sign's
  middle. The first `lit` of them are lit; the others are in the picture.
- **The last ten seconds:** the whole sign blinks twice a second. It is lit if
  `sail_steps > 1200` or `sail_steps / 30` is even; else draw the dark picture and
  no bulbs.
- **Another power-up** needs only its two pictures: a symbol, a word of at most
  five letters and a colour for the disc, in `sign()` of `art/render_hud.py`. The
  bulb is shared. Aqua is the water's.

The cooking has a sign too:

| Picture `hud/` | Texels | Px | When |
|---|---|---|---|
| `sign_cook.png`, 1:1 | 256 * 320 | 64 * 80 | the pizzas cook |
| `sign_cook_off.png`, 1:1 | 256 * 320 | 64 * 80 | the dark half of a blink |

- A slice of pizza with volume in three layers of flame on a dark ember red disc, and the word COOK. Place and bulbs as the
  others', with `sign_bulb.png`.
- It is a wait and not a power that ends, so its bulbs **fill**: the first `floor(12 * done)` are
  lit, as many as on the oven. When the batch is ready all twelve are, and it blinks twice a second
  for 3 s and goes.

### The player's health

**The game neither loads nor draws it yet**: the player has no health of his own.
It is his, not the van's. A chrome and enamel plate with a heart and a window that
fills from the left with coloured glass, for the top left corner of the screen.

| Order | Picture `hud/` | Texels | Px | Middle on the screen |
|---|---|---|---|---|
| 1 | `player_health.png`, 1:1: the plate, the heart and the empty window | 416 * 104 | 104 * 26 | (56 s, 17 s), 4 px from both edges |
| 2 | `player_health_sound.png`, `player_health_worn.png` or `player_health_low.png`, 1:1, opaque, its left share | 280 * 52 | 70 * 13 | (64.5 s, 17 s) |

The filling is cut at the health, from 0 to 1: the copy is `ceil(health * w)` of
the picture's `w` pixels wide, on both sides, and none at 0. Its colour: sound
over 0.6, worn over 0.3, else low. Brass bands mark each quarter.

### With the map

From the back to the front:

| Order | Picture `hud/` | Texels | Px | Middle | Turned by |
|---|---|---|---|---|---|
| 1 | the map, a textured fan | - | radius 53.5 | (0, 0) | see below |
| - | the health, an arc | - | radius 48 to 51 | from 220 to 140 degrees | see below |
| 2 | `../icons/map_wrench.png`, `../icons/map_fuel.png` | 64 * 64 | 15 * 15 | its place, at most 43 from the centre | 0 |
| 3 | `player.png` | 56 * 72 | 14 * 18 | (0, 14) | `camera.angle + 90 - chassis.angle` |
| 4 | `north.png` | 56 * 56 | 14 * 14 | 44.5 from the centre, at `camera.angle` | 0 |
| 5 | `frame.png` | 672 * 680 | 168 * 170 | (0, 1) | 0 |
| - | `mph.png`, only in miles | 672 * 680 | 168 * 170 | (0, 1) | 0 |
| 6 | `zones.png`, a part for each side | 168 * 104 | see below | see below | 0 |
| 7 | `shutter.png` | 80 * 40 | 20 * 10 | (21.5, 64) | 0 |
| 8 | `needle.png`, fuel | 32 * 120 | 8 * 30 | (-53, 53) | -100 empty to 100 full |
| 9 | `needle.png`, engine | 32 * 120 | 8 * 30 | (53, 53) | -100 dead to 100 sound |
| 10 | `pointer.png` | 40 * 72 | 10 * 18 | 73 from the centre, at its own angle | -110 at 0 to 110 at 200 km/h or 120 mph |

- **Map:** 1 px shows 20 world px (2.2 m), at any speed: 231 m across the
  window, whose glass has a radius of 52 px, and 147 m ahead of the van, 3 s at
  its top speed. It turns with the camera about the van's place, (0, 14), not
  about the middle: a point `d` world px from the van is drawn at
  `(0, 14) + turn(d, camera.angle) / 20`. Outside the level all is sea.
- **Markers:** all that fall within 43 px of the centre show. Past it, only the
  nearest garage and the nearest filling station, each at 43 px on the line from
  the van to its place, moved apart along the rim where they would overlap.
- **Health:** an arc along the lower edge of the glass, over the map and under
  the markers, full from left to right with `pc_get_player_health`: green
  `#3AC757`, amber `#F5B324` from 0.6 and red `#E83932` from 0.3 down, on a
  band of `#2B262C` that goes 0.8 px past it.
- **Time left to sail:** while the water power-up lasts, the same arc along the
  upper edge of the glass, from -40 to 40 degrees, in `#5FC8D8`; it empties
  toward the left and blinks in the last ten seconds.
- **Opaque:** `zones.png` and `shutter.png`. `frame.png` holds the lip's shadow and the glass's glare, so there is no other picture over the map.
- **CPU renderer:** what is not turned must be a rectangle copy, not triangles.
  Scale the frame once to its exact size on screen and always copy it 1 to 1:
  0.01 ms at 640 * 480 and 0.05 at 1920 * 1080, against 0.15 and 1.1 as a scaled
  copy, and 2 and 10 as two triangles. The fan takes 0.4 and 1.8 ms, a turned
  picture under 0.1.

| Map | Colour | Map | Colour |
|---|---|---|---|
| road, with its median | `#F3E9D0` | grass, meadow, crops | `#7F9A58` |
| bridge | `#E0823C` | sand | `#D2B27A` |
| paving, dirt, gravel | `#A79D86` | lake, shallows | `#5FA0A8` |
| asphalt lot, runway, quay, pier | `#C9C2B0` | sea | `#2F6A86` |
| building, if drawn | `#6E6558` | | |

Buildings are best left out: the streets read better without them.

### In both

| Side | In a van of `zones.png`: left, top, width, height | Middle |
|---|---|---|
| front | 0, 0, 14, 7 | (0, 61) |
| left | 0, 7, 7, 12 | (-3.5, 70.5) |
| right | 7, 7, 7, 12 | (3.5, 70.5) |
| rear | 0, 19, 14, 7 | (0, 80) |

- **Speed:** with `v = pc_get_player_speed`, in km/h, the angle is
  `-110 + 1.1 * min(v, 200)`, or in miles
  `-110 + 220 / 120 * min(0.621371 v, 120)`. The slider rides on the bezel. The
  tip of `pointer.png` points at the figures; that of `dial_pointer.png` crosses
  them and ends at the brass lip. The van reaches 174 km/h, 108 mph.
- **Units:** km/h, or mph with the U key. The scale in km/h, to 200 and red from
  160, is in both frames. `mph.png`, to 120 and red from 100, covers just that
  ring, so one picture serves both: lay it over the frame, at the same place, and
  under all the rest. Everything else stays.
- **Engine:** `100 - 200 * car_damage.engine`. The dial turns amber at 0.3 and
  red at 0.7, as the engine weakens and smokes. **Fuel:** `-100 + 200 * fuel`,
  red below about an eighth.
- **The van's sides:** `zones.png` holds three vans of 14 * 26 px side by side,
  sound, dented and wrecked (`pc_get_zone_look`): add 14 px to the left for each
  step.
- **Delivery's time:** the shutter covers its window while no order is open. To show
  `m:ss`, leave the shutter out and draw from `digits.png` (red in the last 10 s) the minutes at
  (14.5, 64), the colon (the last 2 px, from 66) at (18.5, 64) and the seconds
  at (22.5, 64) and (28.5, 64). It is opaque, its cells are 6 * 10 px, and
  nothing else needs it.

## Interface

The menus and windows are the front of a 1950s radio in the frame of a theatre's
sign, as a computer of the mid 90s would have rendered them: hard Phong highlights,
chrome that reflects a striped sky, few and large pixels with no anti-aliasing, and
colours of 16 bits. The words and the logo over them are sharp.

    blender -b --factory-startup --python-exit-code 1 -P art/render_interface.py
    blender -b --factory-startup --python-exit-code 1 -P art/render_portraits.py

How they go together, with every size and each window's layout, is in
`docs/plans/interface.md`.

- **Pieces, not pictures of windows:** everything in `assets/ui/` is used again in any
  window. Never bake a word or a value into one.
- **Dots:** the pieces' own pixels, 480 * 360 on the screen, enlarged a whole number of
  times and never filtered, turned or stretched by the renderer. What turns has a
  frame for each angle.
- **Words and logo:** in the window's pixels, over the pieces, never enlarged. The game
  behind is as sharp as always, only darker.
- **Edges are rough on purpose:** outlines that break at a corner are part of it. Do
  not smooth or repair them.
- **Windows:** a tomato frame with chrome trims, bulbs and a dark plate. A small cream
  nameplate in the frame has the only title. No blue or teal, and nothing written
  over the window.
- **Pop-ups:** bare brushed tin with a rolled edge and rivets, no bulbs. Their title is
  stamped in the metal.
- **What the light says:** a white ring (`focus`) is where the keyboard or the gamepad
  is, and in a list or on the glass the red plate (`tag`); amber is what is on. The
  focus never depends on colour alone.
- **Light** comes from the upper left.
- **Lettering:** Tactical on keys and lists; the serif `sign_112` on nameplates, the
  glass and pop-ups only. ASCII, in capitals.

| Colour | Where |
|---|---|
| `#FFF4DC` | words on the dark plate |
| `#342A2E` | words on cream keys |
| `#5A1206` | words on lit keys |
| `#3A1604` | words on the glass |
| `#FFB930` | numbers, values and the heads of a list |
| `#A8160E` | the nameplate's word |
| `#1E1C20` | the stamped title of a pop-up |

**Portraits:** realistic faces as a computer of the mid 90s rendered them, modelled by
`art/render_portraits.py`, from the front and turned a little to each other, in dots as the pieces.

**Logo:** `art/interface/logo.svg`, flat, with no shadow or shine added, over the
menu. Its slice is the icon, `assets/favicon/`: `favicon.svg` is the source, save the
one of 16 px, drawn apart in `art/interface/icon_16.svg`. The icons are not of dots.

**Signature:** `assets/ui/algaves.png`, 600 * 100 with alpha, "Algaves™" in ivory
on a dark rim, by `art/render_signature.py`. In the main menu between the logo
and the window, about 100 * 17 dots wide and high, in the window's pixels as the
logo, scaled down smoothly.

## Sound

Real things, rounder and warmer than life, and a little exaggerated: an even, low
engine with no metallic edge, a low squeal of rubber, short and heavy crashes,
two-note horns, sirens of the 1950s to 80s, each with a voice of its own, and
water that is neither hiss nor bubbles. The deliveries' are things at hand too: boxes,
coins, a counter's bell, a kitchen timer. No beeps, no cartoon effects. All sounds are made by `art/audio/make_sounds.sh`, with
no recordings of others: OGG, mono, 32 kHz, loops at -20 LUFS, one-shots peaking
near -2 dBFS, 1150 kB in all at most. `docs/plans/audio.md` says which plays when.

## Level file

`assets/level.txt` holds zones, areas, paths, islands and roads as text. The format is in
`include/pc/level.h`. The same data drives grip and picture.

## Asset pipeline

The game ships and loads only `assets/`: `car_image.png`, `level.txt`,
`sprites/*.png`, `props/*.png`, `ground/*.png` and `buildings/*.png`. Generators and their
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
