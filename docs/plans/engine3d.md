# The coast's faults, and whether to move to real 3D

A proposal. Of it, stage 0's fixes 1 to 3 and the test of the land's edge are built
(`heights_fine.c`, `land_cut.c`, `test_relief`), and fix 5 (`place_posts.c`,
`draw_piers.c`). Of fix 4, the level's half: measured every 4 px, the shipped level
has no road over the sea or the sand that is not a bridge with one road on it, and
`build_level.py` refuses a street with a side over the water. The game itself does
not: a hand-written level can still have one, without a deck or a rail, and
`pc_apply_level` does not tell. Written against `development/retro-city`
after commit 62572f8. Efforts are rough estimates for one person.

## Summary

- The three faults are faults of the data, not of 2D drawing. The coast is
  described twice, by the baked picture and by a 40 px field of heights, and the
  two disagree. A depth buffer would draw the same wrong mesh just as wrongly.
- Recommendation: do not migrate. Keep `SDL_Renderer`, fix the field (stage 0),
  then build the relief once per chunk as one mesh with real `z` (stage 1). That
  mesh is what a 3D back end would need anyway, so nothing is lost if 3D is
  wanted later.
- "Only SDL3, CPU and GPU, and the web" rules out SDL_GPU as the one engine: in
  SDL 3.4.22 it has Vulkan, Direct3D 12 and Metal only. Real 3D under those
  constraints means two or three renderers of our own.

## Part 1: the faults

### What was measured

A throwaway probe (not in the repository) loaded `assets/level.txt`, filled
`PC_HEIGHTS` and compared, at 64 points in each cell the coast cuts, the land the
mesh draws (bilinear `inland > 0`) with the land of the level
(`pc_get_level_spot`, bare network, `shore - beach > 0`):

| | |
|---|---|
| Cells the coast cuts | 2326 |
| Of them with a corner clamped to +260 | 158 |
| Clamped corners on a road / in a zone or under a path | 158 / 65 |
| Points where the mesh has land and the level has not | 2965 (1922 of them in the 158 clamped cells) |
| Points where the level has land and the mesh has not | 1161 |
| Cells with over 200 px² wrong | 137 |
| Saddle cells | 0 |
| Road over water with no bridge (64 px² samples) | 7 |
| On a bridge where two roads meet, so `spot.bridge` is false | 34 |

### Cause A: the nodes are not a distance (images 6 and 7)

`fill_block` (`heights.c`) takes `shore` from `pc_get_level_spot`. That is the
distance to the shore only on open ground:

- on a road `find_spot` (`ground_at.c`) returns before `find_ground`, so `shore`
  stays `NO_BORDER`;
- in a zone, and under a path, `take_cover` sets `shore = NO_BORDER`;
- only `spot.bridge` and planks are replaced by `_pc_get_under`. A bridge where
  two roads meet (`roads == 2`) and a median are not.

`limit` turns those into +260. `clip` (`draw_relief.c`) then finds the coast on a
cell's edge by `t = va / (va - vb)`. Between a node at +260 and one 20 px out at
sea that is 37 px from the first, wherever the coast is. So beside any road or
zone that reaches the coast the mesh's land goes up to 40 px out to sea:

- the land polygon carries water texels at the land's height, beside the same
  water on the sea's plane: the seam in the water of image 6;
- `draw_wall` hangs the wall from that wrong edge: the loose brown slivers of
  image 6;
- along a coast the nodes are in turn true and clamped, so the edge steps every
  cell: the broken wall of image 7, by the road of a bridge's end.

This is 65% of the area the mesh gets wrong. `INLAND 48` in `bake_decks.c` ("the
land's edge, which is not drawn quite where the bake has it") covers this up
under decks, and only there.

### Cause B: a chord through true distances is still not the coast

Without the clamp, 1043 + 1161 points remain wrong. The crossing is interpolated
from two samples 40 px apart of a function that is not linear: a sea wall has
corners, a beach's line strays with bumps 44 px apart (`EDGE_FEATURE`), and the
cut inside a cell is one straight chord. The picture has the coast to the texel;
the mesh to several pixels.

### Cause C: a deck is a sheet with nothing under it (image 5)

`_pc_draw_deck` draws the deck's picture at height 0, and its shadow as the same
picture on the sea's plane, moved 14 px. The sea's plane is shrunk about the eye
by `540 / 576`, so 300 px from the eye the shadow is 19 px nearer the eye than
the deck, plus the 14. A pier is narrower than that: the shadow comes clear of
it. That is the true view of a slab floating 4 m over the water. Nothing is drawn
between: no side, no piles. No pass draws them, so the order of the passes cannot
fix it.

### Cause D: the rail stops where another road's surface begins (image 6)

`_pc_is_rail` needs `roads == 0`, and `spot.bridge` needs `roads == 1`. Where a
joining road's asphalt reaches the bridge's edge there is no rail and no deck:
the dark kerb straight on the water, between the two pieces of rail. This is read
from the code and the picture, not reproduced: print `spot.road.roads` and
`road.bridge` at that place to confirm.

### Fixes, in the current engine (stage 0)

1. **Nodes hold the coast alone.** A `_pc_get_coast` (`ground_at.c`:
   `clear_spot` and `_pc_find_shore`, no roads, zones or covers) for every node.
   `flat` stays as it is. Removes cause A.
2. **Crossings found, not interpolated.** At load, for each grid edge whose ends
   differ in sign, bisect the same function (6 steps: 0.6 px) and keep `t` in a
   byte: two arrays of 233 x 232, for `inland` and for `shore`. `clip` reads
   them. Two cells share an edge's crossing, so the coast cannot open. Cuts
   cause B to the chord's sagitta.
3. **Finer cells where the chord is not enough.** If a test (below) still finds
   more than 1.5 px, cut those cells in 4 x 4 at load. Better done as stage 1.
4. **What is over water is a deck.** `spot.bridge` and `_pc_is_deck` true for any
   road surface whose `_pc_get_under` is water, whatever `roads` is; the rail
   wherever the deck's edge has water at its foot and no road beyond it. And the
   level must not do it by accident: `build_level.py` keeps junctions a road's
   width from a bridge's end, and `pc_apply_level` refuses a road or zone over
   water that is no deck. Removes cause D and the 34 + 7 samples.
5. **Sides and piles.** A `draw_piles.c`: along each deck's edges, which the
   level has exactly (a path's polyline and `half`; a road's and its rails'
   extents), a fascia 4 px deep on the sides that face away from the eye, and a
   pile every 48 px from the deck to the water, as `draw_wall` draws a face.
   After the sand, before the land. The shadow then starts at the piles' feet.
   On the CPU renderer: flat colours, and none under half a screen pixel wide.
6. **Tests**, so that it stays fixed: the probe as `test_relief` (no cut cell of
   the shipped level with more than 1.5 px between mesh and level; no node at
   the clamp within 80 px of the shore), and in `test_bridges` no road surface
   over water without a deck under it and a rail or a road beside it.

About 3 to 5 days. `INLAND` can then go down to a few pixels.

## Part 2: real 3D?

### What SDL 3.4.22 gives (read in `build-web/_deps/sdl3-src`)

- `SDL_Vertex` is a 2D position, a colour and a texture coordinate
  (`SDL_render.h`). `SDL_RenderGeometry` has no depth and no depth test, on any
  driver. Its software triangles (`src/render/software/SDL_triangle.c`) are
  affine.
- SDL_GPU: "in the style of Metal, Vulkan, and Direct3D 12" (`SDL_gpu.h`), and
  `src/gpu/` holds `vulkan`, `d3d12` and `metal` only; `CMakeLists.txt` sets
  `HAVE_SDL_GPU` for those three. No software device, no WebGL, no WebGPU. On
  Emscripten no device can be created. The one CPU path is a Vulkan software
  driver the user happens to have (Lavapipe, named in the header): not something
  to ship on. Shaders are SPIR-V, DXIL or DXBC, and MSL: three formats, made by
  tools outside SDL3.
- `SDL_CreateGPURenderer` and `SDL_SetGPURenderState` put custom fragment
  shaders on the 2D renderer. Still no depth.
- SDL makes OpenGL contexts and ships the OpenGL ES 2 headers
  (`SDL_opengles2.h`); on the web that is WebGL. So OpenGL ES 2 is "only SDL3" to
  build, though not an SDL drawing API.
- A streaming `SDL_Texture` shows any buffer we fill ourselves, everywhere.

### What 3D would and would not buy

The eye looks straight down. A level face at height h is then exactly its
picture scaled about the eye, which an affine 2D triangle draws without error,
and lower faces never hide higher ones, so drawing from the lowest up is exact.
A depth buffer adds nothing to this picture. It would matter for: a tilted or
free camera, roads over roads with traffic on both, 3D vehicles, lighting by
normals. None of these is asked for, and the vehicles are pictures per heading,
which a tilted camera cannot use.

### Options

| | Reuses | Throws away | Effort | Risk |
|---|---|---|---|---|
| **A. 2.5D, one relief mesh per chunk, sorted** | everything: bake, atlases, buildings, CPU workarounds | the clipping per frame in `draw_relief.c` | 1 to 2 weeks after stage 0 | low |
| **B. Our own rasterizer with a depth buffer, shown through a texture** | bake, atlases as textures, game logic | SDL's blitters and all of `src/hardware` drawing; the 23 `draw_*.c` files (4600 lines with the art loaders) move to a 3D interface | 6 to 10 weeks | high: one core fills every pixel; fullscreen and WASM (scalar) are the bad cases; the GPU is then used for nothing |
| **C. SDL_GPU, and B for the CPU** | as B | as B, plus shaders in three formats | 3 to 4 months | high: two renderers that must match, and the web gets only B |
| **D. OpenGL ES 2 through SDL's contexts (WebGL on the web), and B for the CPU** | as B | as B | 2 to 3 months | medium to high: two renderers; OpenGL is deprecated on macOS and needs drivers on Windows |
| **E. SDL_GPU alone** | | the CPU renderer and the web build | | breaks two of the constraints |

In B, C and D the vehicles, trees and smoke stay flat pictures laid at a height,
and the buildings stay boxes with pictures: the frame would look as it does now.

### Recommendation

A. The engine's limit today is not the lack of depth: it is a mesh derived a
second time from the level, coarsely, at draw time. Fix that and the faults go.
Moving to 3D now would cost months, put the CPU and web builds at risk, and
carry the same wrong coast across.

Come back to this if one of these is decided: a camera that tilts, overpasses
with traffic under them, or 3D vehicles. Then D is the path that keeps the web
and the "only SDL3" rule, and stage 2 below is its seam.

## Plan

**Stage 0, the faults (3 to 5 days).** The six points above. Check: the three
places of the screenshots on both renderers and in the web build; `test_relief`,
`test_bridges`, `test_decks`, `test_heights`.

**Stage 1, the relief as a mesh (1 to 2 weeks).** `relief_mesh.c` in `pc_game`,
without SDL: when a chunk is baked, from the same `PC_NEARBY` and in the same
budget (never while drawing), build its mesh into a fixed pool per ground slot:
vertices `x, y, z, u, v`, in layers (sand, walls, piles, land, deck sides).
Whole land cells stay one rectangle per run; only cut cells are refined, to
10 px, with bisected crossings; walls share their vertices with the land's
edge, so they cannot part. `draw_relief.c` only projects and submits, a layer at
a time: fewer triangles per frame on the CPU than today's clipping, and one
place where the coast is decided. Tests: the mesh from what is near equals the
one from the whole level, as `test_bake` does; every wall's top is a land edge;
the mesh agrees with `pc_get_level_spot` to 1.5 px. Measure the worst coastal
frame on the CPU in Release and on the web before and after.

**Stage 2, the seam (2 to 3 days, optional).** A `pc_draw_mesh` in the hardware
layer that takes vertices with `z` and the eye, and today scales about the eye
and draws in the order given. Buildings and ramps can move to it one by one.
After this the game holds 3D data and one function knows it is drawn in 2D.

**Stage 3, only if 3D is decided.** A one-week spike of D behind `pc_draw_mesh`:
the relief and the buildings alone, on Linux and in Chrome, with the software
path left as it is. Decide from its frame times and from how the vehicles look.
