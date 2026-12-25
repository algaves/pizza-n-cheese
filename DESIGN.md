# Art style

Follow this for any new art. Sizes are in world pixels (px) unless said
otherwise.

## Look

A top-down city-driving game with realistic ground, props and vehicles, seen
from above, under one sun from the north west. Buildings lean with volume, and
vehicles are glossy and reflective (see "Vehicles"). Road paint and roofs still
use the flat 1990s colours below.

All art is original. Screenshots of other games are for looking at only: never
copy, trace or sample them. Photo scans used for grain are Poly Haven's
(CC0 1.0).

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
| asphalt | `#505077` | sand | `#DFB050` |
| paving | `#C1B385` | mud | `#462613` |
| dirt | `#7D4D22` | water | `#176CB6` |
| gravel | `#746A5B` | ice | `#AFDEF3` |
| grass | `#437409` | detail (grey) | `#7F7F7F` |

Road paint (`src/game/bake_paint.c`): curb `#E0D0A8`, gutter and joint
`#2C2826`, yellow `#E8B224`, white `#E2DED2`.

Painting colours are in `art/render_ground.py`; its `finish` step sharpens and
raises contrast.

## Ground

Everything is composed on the CPU when the level loads (`include/pc/bake.h`).

| Material | Source | Technique |
|---|---|---|
| asphalt (zones and roads) | `asphalt_wang.png`, 16 pieces of 40 px | Wang tiles, 2 edge colours |
| paving | `paving.png`, 4 pieces of 40 px, slabs of 20 px | random variants, identical borders |
| dirt, gravel, grass, sand, mud, water, ice | 256 * 256, seamless, even detail | hex-tiling: random offsets, patches 70 px apart |
| all of them | `detail.png`, grey, mean 128 | multiplied over the colour and the paint |
| all of them | value noise in world space | large stains (up to 210 px), warm and cool shifts, wear |

Wear (noise at 41 and 13 px) fades road paint by up to 65% and darkens asphalt
and paving by up to 16%. Zone edges wander up to 5 px. Keep source pictures free of large
features: those show the repetition that these techniques hide.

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
| gutter | dark line at the road's edge; 1 px shows outside the road |
| curb | 1 to 4.2 px outside the edge, then a faint joint to 5 px |
| edge line | yellow, 4.4 to 7 px inside the edge; white on a oneway's right |
| lane line | white, 2.6 px wide, dashes of 22 px every 40 px |
| parking bay | 22 px deep, 54 px long, solid white lines |

The gutter and curb appear only where a road borders paving. Where roads meet,
the edge line follows the outline of them all, turning the corner along the
curb. Inside the junction there are no lane lines, the median opens, and bays
and arrows stop 40 px before it.

## Parks and lots

A `square` zone has exact edges, and a stone border (cream, 3 px, with a dark
joint) unless it is asphalt. A park is a square grass zone crossed by `paving`
zones. Natural grounds keep ragged edges.

## City

The demo level is a city inside a closed ring road, so no street is a dead end.
Buildings keep about 5 px or more of sidewalk from roads. The
square where the car starts stays clear. Roads run straight through junctions;
a road that ends on another stops at or before its centerline, so its round end
stays inside.

## Buildings

Up to 4 floors of 27 px (3 m). The roof is the footprint scaled away from the
car, seen from a height of 540 px; the walls between show on the sides facing
it, in flat colour with a window per floor every 26 px. Walls carry no texture:
SDL_Renderer would bend it.

The roof is painted into the ground (`src/game/bake_roof.c`): a material and
tint by kind, a stone parapet of 5 px with a dark outline and a grey roof unit.
North and west walls are lighter than east and south ones. A shadow 12 px falls
to the south east. They are solid.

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

### Traffic light post

A short striped post leaning forward, with a big three-lens head tilted back so
that all three show from above. `art/render_traffic_pole.py` renders it with the
vehicles' sky and sun. Straight alpha; "along" is the travel of the traffic it
controls, "left" is that driver's left, both from the middle of the foot, in px.

| Picture `sprites/` | Size, grid | Cell | Middle of the cell (along, left) |
|---|---|---|---|
| `traffic_pole.png`, lamps off | 1024 * 384, 4 * 4 headings | 48 * 18 px, 256 * 96 texels | 16.5, 1.5 |
| `traffic_pole_shadow.png` | 960 * 960, 4 * 4 headings | 120 * 120 px, 240 * 240 texels | 16.5, 1.5 |
| `traffic_pole_lens.png` | 288 * 96: red, amber, green | 18 * 18 px, 96 * 96 texels | the lit lens |

- **Headings:** row by row, frame `i` is lit as when the traffic heads
  `i * 22.5` degrees clockwise of east. In every cell that traffic faces right.
  Posts do not turn, so the frame is chosen once; turn the picture by the exact
  heading.
- **Foot:** the anchor, at texel (40, 56) of a post cell and (87, 123) of a
  shadow cell. It is 5.8 px wide and stands on the driver's right. The head
  reaches 37 px along.
- **Lit lens:** drawn over the post, turned with it, centred at (29.8, 3.1) for
  red, (23.6, 3.1) for amber and (17.4, 3.1) for green. It includes the glow and
  makes its own light, so it has no headings.
- **Order:** the shadow under the vehicles; the post, then its lit lens, over
  them and under the buildings.

### Traffic signal

Replaces the traffic light post once the game loads it. The same striped style
with an arm over the lane and three lamps hanging in depth: the big top one is
the only one that lights and changes colour, and the two below show about half,
always dark. Made by `art/render_traffic_signal.py`. Headings, "along" and
"left" are as for the post above.

| Picture `sprites/` | Size, grid | Cell | Middle of the cell (along, left) |
|---|---|---|---|
| `traffic_signal.png`, lamps off | 832 * 832, 4 * 4 headings | 39 * 39 px, 208 * 208 texels | 14.5, 14.5 |
| `traffic_signal_shadow.png` | 960 * 960, 4 * 4 headings | 120 * 120 px, 240 * 240 texels | 14.5, 14.5 |
| `traffic_signal_lens.png` | 384 * 128: red, amber, green | 24 * 24 px, 128 * 128 texels | the lit lens |

- **Lit lens:** one place for the three colours, (15.8, 24.3), turned with the
  signal and with its glow. Marks tell them apart without colour: a white bar on
  red, a white arrow along the travel on green, none on amber.
- **Foot:** 5.8 px wide, 5 px outside the road's edge and 16 px before the
  crossing road's, so that the head clears a car waiting at the line.
- **Order:** as the post.

### Street lamps

They match the signal. Made by `art/render_street_lamp.py`, with the same
headings, foot and order; "along" is the travel of the lane beside the kerb.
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
`sprites/*.png` and `ground/*.png`. Generators and their working pictures stay
in `art/` (vehicles: see "Vehicles").

    python3 -I art/render_tiles.py SCAN_DIR     # download the scans
    python3 -B art/render_ground.py SCAN_DIR    # the previous, flat ground

The shipped ground comes from `art/render_ground_real.py` (Blender).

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
