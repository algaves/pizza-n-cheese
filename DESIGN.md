# Art style

Follow this for any new art. Sizes are in world pixels (px) unless said
otherwise.

## Look

A 1990s top-down city-driving game: saturated colours, chunky grain, hard
highlights and dark outlines, seen straight from above.

All art is original. Screenshots of other games are for looking at only: never
copy, trace or sample them. Photo scans used for grain are Poly Haven's
(CC0 1.0).

## Scale

- 9 px = 1 m (`pc_init_handling`). The car's collider is 40 * 15 px.
- The window is 640 * 480 by default. The camera zooms from 1.6 (still) to 1.0
  (fast) screen pixels per px, and turns so the direction of travel points up.
- The ground is baked at 1.6 texels per px (64 texels per 40 px).

## Light

The sun is in the north-west of the world (north is the top of a PNG), about 40
degrees from straight overhead. The screen turns; the light stays with the world.

- Ground pictures are never rotated or flipped.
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
raises contrast. The wall is plain `#C82828`. The green car outline and the
magenta or cyan sensor are debug shapes, not part of the style.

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

Flat roofs seen from above: a ground material with a tint (grey, brick, slate
or green), a stone parapet of 5 px with a dark outline, a grey roof unit, and a
shadow 12 px to the south east. They are solid.

## Sprites

Flat bold shapes, grain, and a dark outline about 1 px wide inside the
silhouette, on a transparent background.

The collider spans 15/16 of a body's canvas, centred, so the picture is drawn
16/15 as wide as the collider:

| Body | Collider | PNG | Made by |
|---|---|---|---|
| cone | 10 px | 64 * 64 | `art/render_tiles.py` |
| crate | 32 px | 256 * 256 | `art/render_textures.py` |
| boulder | 34 px | 256 * 256 | `art/render_tiles.py` |
| heavy crate | 56 px | 256 * 256 | `art/render_tiles.py` |

The car is the exception: `car_image.png` (996 * 522) is drawn at 1/24 of its
size, about 41.5 px wide. Pictures are reduced at load; there are no mipmaps.

## Level file

`assets/level.txt` holds terrain zones and roads as text. The format is in
`include/pc/level.h`. The same data drives grip and picture.

## Asset pipeline

The game ships and loads only `assets/`: `car_image.png`, `level.txt`,
`sprites/*.png` and `ground/*.png`. Generators and their working pictures stay
in `art/`.

    python3 -I art/render_tiles.py SCAN_DIR     # download the scans
    python3 -B art/render_ground.py SCAN_DIR    # write assets/ground/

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
