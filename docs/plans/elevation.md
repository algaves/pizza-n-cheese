# Real height differences

A proposal; nothing of it is built. The CPU costs are estimates.

## What SDL3 gives

- **SDL_Renderer**, which the engine uses: 2D vertices, no depth buffer. It runs
  on the CPU, the GPU and the web.
- **SDL_GPU**: real 3D, but only over Vulkan, Direct3D 12 and Metal. No
  software back end and no web one.

Heights exist nowhere today: not in the level, the physics or the traffic. The
buildings alone are drawn in perspective (`pc_project_point`).

## Proposal: a height field on SDL_Renderer

Heights are in the level and in the physics. With the eye straight down, a flat
plane at height h is its picture scaled about the point under the eye, so this
is the true view, not a painted one. Drawing from the lowest up needs no depth
buffer.

The other way, SDL_GPU with a rasterizer of our own for the CPU and another path
for the web, rewrites all the drawing and needs 3D vehicle models, for the same
picture while the camera looks straight down.

| Part | Change |
|---|---|
| Level | `height <m>` on `island` and `area`; `ramp <width> <from_m> <to_m>` with points; a road that crosses a ledge without a ramp is an error |
| Data | `PC_SPOT.height`, `slope` and `ledge`; `z`, `vz` and `airborne` on bodies and vehicles; ledges found at load, as bridges are |
| Bake | a hard edge, without the sea wall's painted face; `_pc_classify_block` and the culling margins |
| Drawing | a chunk crossed by a ledge is split and each part projected at its height, with walls between; ramps in strips; buildings and props from their base |
| Physics | falling, contacts filtered by height, a ledge is a drop from above and a wall from below, slopes push |
| Traffic, camera | lanes carry `z`; the eye follows the car's height |

New files: `height_find.c`, `level_ledges.c`, `level_ramp.c`, `ledge_mesh.c`,
`draw_ledges.c`, `world_fall.c`, and tests for height and falling.

Not covered: a road over a road (overpasses, tunnels) needs a second deck layer.

## Steps

1. Prototype, without format changes: the sea 2 m below the coast, one can fall
   off the sea wall, one slipway ramp. Measure the worst coastal frame on the CPU
   in Release and on the web; go on if it is at most 22 ms.
2. Heights in the format, the parser and `PC_SPOT`.
3. Ledges found and indexed.
4. Bake.
5. Drawing.
6. Physics; on a flat level the recorded traces must not change.
7. Traffic.
8. Camera and minimap.

## CPU cost

About 2 to 3.5 ms more where a ledge is in sight, nothing elsewhere. If it does
not fit, cut on the CPU renderer: textured walls, then shifts under one screen
pixel, ramp strips, shadows on lower levels.
