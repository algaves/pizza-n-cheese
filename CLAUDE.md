# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Pizza n' Cheese is a C99 game built with CMake, SDL3, SDL_mixer and cglm, on a small engine of its own in layers. The demo's car is driven by `pc_drive_vehicle_on`, a realistic two-axle tire model in SI units (tune it in `pc_init_handling`; the demo's arcade overrides are in `world_init.c`), on nine terrains. Loose rigid bodies are solved by the impulse solver and collide with the car through the car adapter. `pc_slide_vehicle`, `pc_bounce_vehicle`, `pc_push_vehicle` and `pc_process_vehicle` are a pycarphysics (GPL-3.0) port, golden-tested but not used by the demo. Write code, comments, messages and documentation in English. Follow `DESIGN.md` for any art. Use the Sculta MCP server for 3D modeling and pre-rendering.

## Commands

```bash
cmake -S . -B build                 # first run downloads SDL3, SDL_mixer, cglm (needs network)
cmake --build build -j
./build/pizza-n-cheese [fps] [--renderer=cpu|gpu] [--fullscreen]   # fps 10..1000, else 60; Esc quits
ctest --test-dir build --output-on-failure
cmake -S . -B build-scalar -DPC_SIMD=OFF && cmake --build build-scalar -j
emcmake cmake -S . -B build-web && cmake --build build-web   # WASM, needs emsdk (~/emsdk/emsdk_env.sh)
```

- Release build: add `-DCMAKE_BUILD_TYPE=Release` when configuring (default is Debug).
- `-DPC_DEFAULT_RENDERER=cpu|gpu` (default `gpu`) is used when `--renderer` is absent; the web build has no arguments.
- Each test is a binary `build/test_<name>` (for example `build/test_physics`); CTest runs it as `<name>`.
- Check for a change: the build must show no warnings from `src/`, `include/` or `tests/`. GCC and Clang build the project targets with `-Wall -Wextra -pedantic`.
- System packages needed to build are installed by `scripts/install-deps.sh` (Fedora, Debian, Ubuntu, Arch, Void). After installing a missing one, delete `build/` and reconfigure: CMake caches the failed lookup. SDL stops configuring without an X11 extension's headers (except XScreenSaver's, which `CMakeLists.txt` turns off when missing), but silently builds without an audio backend whose headers are missing.

## Architecture

### Layers

| Layer | Directory | CMake target | SDL |
|---|---|---|---|
| Hardware: system, window, graphics, input, audio | `src/hardware/` | `pc_hardware` | yes |
| Drawables: shape, image, texture, sprite | `src/drawable/` | `pc_hardware` | yes |
| Entities: node, event, stage | `src/entity/` | `pc_entity` | no |
| Physics | `src/physics/` | `pc_physics` | no |
| Controls | `src/input/` | `pc_controls` | no |
| Game | `src/game/` | `pc_game`, `pc_demo` | no |

- **SDL only in `src/hardware/` and `src/drawable/`** (check with `grep`). Public headers in `include/pc/` use opaque types and include neither SDL nor cglm; `pc/input.h` only forward-declares `union SDL_Event`. `src/hardware/sdl_internal.h` is the one engine header that includes SDL. Hardware and drawables are one library because they share each other's opaque types through it.
- **Targets:** `pc_controls` is `src/input/controls.c` alone (`pc_entity` and `pc_hardware` link it), `pc_game` the simulation and camera (no SDL), `pc_demo` the scene and its drawing. The executable is `src/main.c` plus `src/hardware/app*.c`. New source files must be listed in `CMakeLists.txt` under the right target.
- **Small modules:** one `.c` per responsibility, about 150 lines at most. What files share goes in a private header in `src/<layer>/`, with the `_pc_` prefix.
- **Naming** follows Allegro's conventions with the `pc` prefix (table in `README.md`): public functions `pc_<verb>_<object>` (`pc_init_vehicle`, `pc_set_polygon_angle`), types and constants `PC_UPPER_CASE` (`PC_VEHICLE`, `PC_STEP_MS`), members and variables snake_case, `static` functions unprefixed, cross-file internals `_pc_`. Apply it to all new code.

### Program and scenes

- `src/hardware/app.c` owns `main` through SDL's main callbacks (events in `app_events.c`, arguments in `app_arguments.c`). A graphics device reset runs the app's `unload` and `load` again; a lost device ends the program. The game only defines `pc_configure_app` (`src/main.c`, no SDL); the start and frame order is in `include/pc/app.h`. Esc, F11, Alt+Enter and closing the window never reach the scene. Only keycodes below 128, without repeats, become events.
- A `PC_STAGE` runs one `PC_SCENE` over a fixed pool of 512 nodes and a queue of 128 events; step order is in `include/pc/stage.h`. Node handles go stale when freed; do not keep a `PC_NODE *` across a step.
- The demo (`src/game/drive_scene.c`): `PC_WORLD` is the simulation and the nodes only mirror its poses, for ordering and interpolation. A node's `kind` is also its layer.
- **Fixed timestep:** the world advances only in `PC_STEP_MS` (1000/120 ms) steps, driven by `pc/timestep.h`, so the demo behaves the same at any frame rate. Drawing blends each node's `previous` and `world` pose, and the camera from `previous_view`, by `pc_get_timestep_alpha`. Never pass a variable frame time to `pc_process_vehicle`, whose `dt` must always be the step length.

### Graphics

- `--renderer=cpu` is SDL's `software` renderer, `gpu` whatever accelerated one SDL picks (it warns if that is software).
- SDL_Renderer has no view matrix: `pc_transform_coordinates` applies `pc_set_graphics_view` to every vertex, and everything goes through `pc_draw_geometry`, except thin lines and upright parts on the CPU.
- **Software renderer workarounds** (`src/hardware/graphics_draw.c`), keep them: one triangle per `SDL_RenderGeometry` call (given more, SDL turns pairs into rectangle copies, wrong for a sprite turned 90 degrees and seamed between tiles); vertices rounded to whole pixels (SDL truncates); lines thinner than 1.5 screen pixels use `SDL_RenderLine`; drawing into an image flushes after each call.
- **Upright parts** (`pc_draw_upright_part`, `graphics_upright.c`) are the exception to one triangle per call: a picture that never turns and joins no other, such as a puff of smoke, is a rectangle copy on the software renderer, some nine times cheaper. Never tint or fade it (SDL falls back to a slow blend; put the fade in the atlas), and never copy a cell at exactly its own size (SDL re-encodes the whole texture each time; the function adds a pixel). Not for vehicles or ground.
- **Opaque textures** (`pc_create_opaque_texture`) are drawn without blending, for large pictures. On the software renderer they are copied fast only with white vertex colours, and one too large on screen is not drawn (limit in `texture.h`, so `draw_terrain.c` cuts chunks into parts); the one-triangle rule above still applies.
- **Window size:** `draw_world.c` scales the camera's zoom by `min(width / 640, height / 480)`, so a bigger window shows the same area, larger. `window.c` makes the window resizable (on the web it fills the tab, and F11 is kept from SDL so the browser handles it); fullscreen keys are in `app_events.c`, and do nothing on the web.
- There are no mipmaps: `pc_create_reduced_image` halves the car's picture at load, weighting colour by alpha, and gives the transparent pixels beside visible ones their colour, so linear filtering leaves no dark fringe. `SDL_LoadPNG` needs SDL 3.4 or newer; there is no SDL_image.
- **Vehicle atlases:** `vehicle_art.c` draws the car and the parked vehicles from `sprites/<name>.png` and `<name>_shadow.png`, one cell per heading, if the files exist; a kind without pictures looks like the player's (`PC_PLAYER_KIND`). `pc_fleet` (`pc/fleet.h`) has what a cell covers, not the PNG, so an atlas can be of any size; it also has each kind's collider, mass and damage cut (format in `DESIGN.md`). `vehicle_art_load.c` also takes `<name>_dented.png` and `<name>_wrecked.png`; a missing look is drawn as the next milder one. A kind's other colours, `<name>_<paint>.png` (named in `pc_fleet`), have their own damaged looks only if the files exist and come at half size. The retired sedan's art is in `art/retired/`. A vehicle whose zones differ is put together from up to three atlases in one draw call each (`draw_damage.c`), and on the CPU renderer drawn whole with its worst look. Shadows are their own layer, under the bodies (`draw_shadows.c`); on the CPU renderer the traffic's are plain outlines.
- **Smoke:** `smoke.c` (`pc_game`) keeps a ring of 128 puffs (`pc/smoke.h`), a picture only: `PC_DRIVE_SCENE.smoke`, not `PC_WORLD`, and not nodes. A puff's place, width and atlas column are functions of its age, so drawing blends steps by age. `smoke_emit.c` says when one is born, with the numbers to tune at its top. `draw_smoke.c` (`pc_demo`) emits after each step of the world and draws `sprites/smoke.png`, one row per tone and one column per age (`docs/plans/effects.md`); without the file there is no smoke. Exhaust is a layer under every vehicle, engine smoke one over them and under the buildings. Engines smoke from the thresholds in `pc/damage.h`; only the player's and the two nearest others do at once, and the four nearest of the traffic show exhaust while half the ring is free, so that the ring does not overflow (`test_smoke` checks it: rerun it after tuning).
- **Camera:** `src/game/camera.c` is updated once per fixed step. It keeps the car horizontally centred, looks ahead along the screen's up, zooms out with speed (times the player's zoom: mouse wheel as `PC_EVENT_ZOOM`, keys and stick as `PC_CONTROLS.zoom`) and eases its rotation so the direction of travel points up. `draw_world.c` turns it into the view transform.

### Level and ground

- `parked` lines in the level are vehicles that can be pushed (`PC_WORLD.parked`, kinds in `pc/fleet.h`, `level_parked.c`, `world_parked.c`).
- `assets/level.txt` (a city) holds `building` blocks, with `floors` and a kind (static bodies in `PC_WORLD.buildings`; only those near a moving body reach the solver, see `world_obstacles.c`; roofs baked in `bake_roof.c`; volume projected and ordered in `building_view.c` and drawn by `draw_buildings.c`, leaning away from the car), terrain zones and roads: street, avenue or boulevard (grass median), with `lanes`, `oneway` and `parking`; zones can be `square` (parks) or `paving` (format in `include/pc/level.h`, road words read in `level_kind.c`, lane markings in `bake_lanes.c`). `pc_get_level_spot` (`ground_at.c`) says what is at a point, for both the grip and the picture, so they agree. Outside everything the ground is paving, which grips as asphalt, or sea if the level has `sea`.
- Parsing (`level_parse.c`, `level_statement.c`), roads (`road_curve.c`: Catmull-Rom polylines; `road_find.c`: nearest road), `noise.c` and the bake (`bake_*.c`, `include/pc/bake.h`) are in `pc_game`, without SDL. The bake files, `road_find.c`, `ground_at.c` and `noise.c` are compiled `-O2` even in Debug (GCC, Clang).
- **Ground on demand:** the ground is 29 x 29 cells of 320 px (`PC_GROUND_CHUNKS`), centred on the origin like the tile grid, baked around the camera into a fixed pool of 81 textures. `ground_cache.c` (`pc_game`) says which cell is next and in which slot, from the camera alone: what is in sight, then what is on the way, then what is near. A slot only changes to a cell of the 9 x 9 window around the camera. `drive_scene_bake.c` (`pc_demo`) bakes the cells in sight at the start and then a few rows in each step, counting blocks and not time (`BUDGET`: more makes heavier frames, less shows more of the overview at speed). Never bake while drawing.
- `drive_scene_ground.c` (`pc_demo`) reads the level and the pictures in `assets/ground/` at load, which stay loaded, and makes one chunk of paving for everything outside and the overview (`bake_overview.c`): the whole ground at 32 texels a chunk, drawn wherever a chunk is not ready. `draw_terrain.c` picks between the three, for the ground and the roofs.
- A chunk is baked from what is near it (`pc_find_nearby`, `bake_cull.c`), and must come out the same as from the whole level (`test_bake`): if the bake looks farther, or at something new in the level, change the margins there too, and never paint by an index into the level.
- Most 8 x 8 texel blocks of the bake are told from their corners (`bake_blocks.c`): plain ones, and lanes, the shore and paths, whose distances are interpolated. Anything new that is painted or changes the ground must be reflected in `_pc_classify_block`.
- **Size and limits:** the map is 8960 px each way, and the `PC_MAX_*` of `level.h`, `prop.h` and `traffic.h` are for `docs/plans/map.md`. What does not fit is an error, never dropped: the parser and `pc_build_road_network` fail, and `pc_apply_level` returns what is wrong (`PC_TRAFFIC_MAP.full` for the traffic's), with which the scene does not start. In a step, `PC_WORLD.crowded` counts what did not fit. A world, a level and a road network are megabytes: static storage only.
- **Sea and shapes:** `sea`, `island`, `area` and `path` lines (`level_shape.c`) become polylines in one pool of `PC_ROAD_NETWORK` (`shape_curve.c`). `shore_find.c` gives the signed distance to the shore, with its wandering, and `cover_find.c` the last area or path over a point and a quay's wall; `ground_at.c` orders them with the zones by `PC_ZONE.order`. An area does not show over the sea, a path does (a pier). The first 60 px of water (`PC_SHALLOWS`) are shallow, then `PC_TERRAIN_SEA`: the grip and the picture change there together. `pc_surfaces` (`level.h`) says how each surface word grips and looks; `bake_surface.c`, `bake_runway.c` and `bake_shore.c` paint it. Chunks of open sea share one texture. A level without `sea` bakes and drives as before there was one.
- **Sinking** (`world_water.c`): after `PC_SINK_STEPS` in the sea the player's car comes back standing on the nearest free lane (at the start if there is no traffic), and `PC_WORLD.sunk` tells the scene to cut the view. Traffic in the sea is stuck, then relocated though in sight. Terrain `water` sinks nothing.
- `building <name>` lines are checked, counted in `PC_LEVEL.unbuilt_count` and not built yet: the scene prints how many.
- **What stands still is indexed** (`pc/cells.h`, `world_cells.c`): buildings, props and traffic lights, each in the 320 px cell of its middle, and found in ascending order. Search with `_pc_find_obstacles`, or `_pc_find_in_sight` to draw, never with a loop over all; call `pc_index_world` after changing any of them by hand (`test_limits`).

- **Traffic tracks** (`pc/traffic.h`, `traffic_*.c`): `pc_build_traffic_map` cuts the roads at their crossings (`traffic_cross.c`) into lanes (`traffic_map.c`) and joins them with turns (`traffic_turn.c`), noting which turns conflict (`traffic_conflict.c`). `road_lane.c` says where lanes are, for the paint and the traffic alike. A road must meet others straight, or its turns get tighter than 45 px, which no vehicle can follow: `test_traffic_map` checks it on the shipped level, with its count of junctions and lanes.
- **Traffic** (`PC_WORLD.traffic`, as many as the level's `traffic` line says): each vehicle is a `PC_VEHICLE` driven through `PC_CONTROLS` with `pc_init_handling`'s handling, not the player's arcade one, and is solved with the other bodies (`PC_HIT_TRAFFIC`). `world_traffic.c` places them, `traffic_route.c` keeps the tracks each will take, `traffic_sense.c` finds what is ahead on them, and `traffic_drive.c` turns it into pedals and steering: the numbers to tune are at their tops. Each thinks every 8 steps, by index, with a random generator of its own: the same inputs give the same world. A kind plus a paint (`pc_fleet`'s `paints`) chooses the picture.
- **Junctions:** `traffic_yield.c` gives each vehicle its turn, before the stop line: one that no other holds a conflicting turn against, with a green light, room for it in the exit lane and nothing on the way (`traffic_way.c`). It holds one turn at a time, so a lane must hold a waiting vehicle clear of both its junctions (`PC_LEAST_LANE`), or the map is not built. Queues that wait for each other in a ring would lock the city, so a vehicle that stands long at a green light chooses another way. After changing any of it run many vehicles for a long time: `test_junctions` runs 48 for three minutes.
- **Off its lane:** `traffic_recover.c` moves a vehicle between the states of `PC_TRAFFIC_STATE`: hit or pushed off it brakes, then goes back to the nearest track, slowly, and reverses if blocked, or if it has long faced another on a turn that neither may drive; with its engine at 1, or no way back, it is stuck. In every state but driving it holds no turn. `_pc_relocate_traffic` (`world_traffic.c`) puts those stuck, or standing for a minute, on another lane, repaired, only if both places are over 900 px from the camera; the scene does not blend a jump like that (`JUMP` in `drive_scene.c`). Nothing goes around a blocked lane yet: they queue. Buildings are not sought for a vehicle that is driving, so what takes it off its lane must change its state.
- **Lights:** `traffic_lights.c` puts them at every junction with an avenue or a boulevard, one signal per approach, and works out the lamp from the step alone. Junctions with less than 64 px between share a controller. `draw_lights.c` draws the signals, their lit lens and the street lamps over the vehicles and under the buildings; their shadows only on an accelerated renderer. They are not solid.
- **Props** (`pc/prop.h`): trees and street lamps are a plain table, `PC_WORLD.props`, not nodes or bodies. `place_props.c` offers places from the roads (curbs, medians) and zones (grass, around paved squares), and `place_rules.c` refuses those near anything else; but a level with any `prop` line gets those alone, without the kinds that have no picture yet and those on a road (`PC_PROPS.on_road`, printed). They are placed last, and what varies comes from the position alone. Trees are solid (`PC_HIT_TREE`): `_pc_find_obstacles` (`world_obstacles.c`) is the one search for buildings and trees, used by the solver, the car's sensor, `traffic_recover.c`, `world_traffic.c` and the placing. `prop_art_load.c` loads the pictures of all of them; `draw_trees.c` draws the pots under the vehicles and the canopies over them, never turned, and thin over the player's car: by vertex alpha on the GPU, from a faded copy on the CPU, where the shadows are left out, the canopies have a budget of pixels and a level's own lamps are at most 12.

### Input and audio

- `controls.h` is device independent (`PC_CONTROLS`, analog throttle and steering). `pc_map_gamepad` applies dead zones (0.15 stick, 0.05 triggers) and a 0.35 steering curve; `pc_combine_controls` joins devices, larger magnitude per axis.
- `src/hardware/`: `keyboard.c` reads WASD and Space by scancode; M (mute) and R (repair) are keycode events. `gamepad.c` opens the first gamepad, else the first joystick (axis 0, buttons 0 to 2), and reopens on hot-plug.
- The build overwrites `assets/gamecontrollerdb.txt` next to the executable with the downloaded one. A mapping of your own goes in the `SDL_GAMECONTROLLERCONFIG` environment variable.
- Every audio function accepts NULL, so a machine without a device needs no special cases. SDL_mixer is built with only its own WAV, OGG, MP3 and FLAC decoders. Its listener is fixed at the origin: `pc_get_listener_position` converts world pixels to listener space. There are no sound files; the demo generates the boulder's hum.

### Physics and game

- **Terrain:** `include/pc/terrain.h` defines the nine `PC_TERRAIN_TYPE`s (asphalt is the identity). Each sets tire effects (grip, stiffness, rolling, drag) and loose-body effects (slide, damping). `PC_TERRAIN_MAP` is a tile grid; `pc_get_terrain_at` gives its `outside` past it, and asphalt for NULL. `pc_sample_ground` (`ground.h`) averages the terrain under each axle's two wheels, and `pc_drive_vehicle_on` applies the result. The demo's grid is 896 x 896 tiles of `PC_TILE_SIZE` (10 px): `pc_init_world` sets fallback patches (`world_map.c`) and the scene replaces them from the level file with `pc_apply_level` (`world_level.c`).
- **Bodies and solver:** `body.h` holds rigid bodies, static, kinematic or dynamic. `contact.h`: `pc_find_contacts` gathers touching pairs with at least one dynamic body; `pc_solve_contacts` applies restitution and Coulomb friction impulses, then corrects the overlap; `pc_solve_contacts_measured` does the same and reports each point's impulse. `_pc_step_bodies` (`world_bodies.c`) steps the bodies, then solves them together with the car, which goes last; the order is in `_PC_SCRATCH`. Past `PC_MAX_CONTACTS` (128) the last bodies' contacts are the ones lost. Rotate a body's shape only with `pc_set_polygon_angle`, never `pc_rotate_polygon` (see `body.h`).
- **Hits:** `_pc_record_hits` (`world_hits.c`) turns each step's measured contacts into `PC_WORLD.hits`, naming both sides by `PC_HIT_REF` (`pc/damage.h`) and giving each one's change of speed in m/s. Read them in `step_scene`, never while drawing. `pc_get_world_vehicle` gives any vehicle's place, velocity, throttle, kind and damage by the same reference.
- **Damage:** `damage.c` adds it to a `PC_DAMAGE` in four zones, split along x at the fleet's `cut` (left is y < 0), and to the engine; the numbers to tune are at its top. A contact with two points is a segment, shared by length. The contacts of six steps are one crash (`taken`, `window`): their sum loses the harmless 2.5 m/s once. A push that lasts counts once (`burst`, `quiet`). `pc_apply_damage` gives the weakened handling to a copy, down to 40% of the engine: never write to `PC_WORLD.handling`. R (`pc_repair_world`) repairs every vehicle.
- **Car adapter:** `vehicle_body.h`. `pc_load_vehicle_body` makes a dynamic body view of the car for one step, and `pc_store_vehicle_body` writes the solved change back to it. `PC_VEHICLE` stays the owner of the car's state. A real hit (over 0.25 m/s or rad/s) sets `v->knock = 0.5`, which makes `pc_drive_vehicle_on` skip its low-speed blend while it counts down.
- **Units:** bodies and the solver use pixels, pixels/s, kg and radians/s, in screen axes (y down); `pixels_per_meter` in `PC_HANDLING` converts from SI. The car's `velocity` is (forward, right) in world units/s (pixels = units * `ppu`); `pc_load_vehicle_body` turns it into world pixels/s. Shape angles are in degrees, and the car's collider angle is `-chassis.angle`.
- **Old and new drive functions** (`src/physics/drive.c`): `pc_drive_vehicle` still takes integer throttle and steering. `pc_drive_vehicle_on` takes analog controls and an optional ground. `tests/drive_trace.h` is the reference for the old one.
- **SIMD:** `PC_SIMD` (default ON) enables SSE2 in `src/physics/collision.c` when `__SSE2__` is defined. Turning it off defines `PC_NO_SIMD`. Polygon vertices are stored in groups of 4, so `PC_MAX_VERTICES` must stay a multiple of 4.

### Build

- **Dependencies** come from `FetchContent`, not the system, pinned in `CMakeLists.txt`: SDL `release-3.4.22` and SDL_mixer `release-3.2.6` (both static), cglm `v0.9.7` (headers only, private to `src/physics`) and a commit of SDL_GameControllerDB. Sources land in `build/_deps/`. They are declared before the C99 settings, which must not apply to them.
- **Platforms:** CMake 3.22+. `FetchContent`'s `SYSTEM` keyword is from 3.25; older versions read it as one more value of the option before it. That is harmless after `GIT_SHALLOW TRUE` and breaks the fetch after `GIT_SUBMODULES ""`, so keep that order. Windows 7+ (`cmake/mingw-w64.cmake`) is configured but not verified; WASM builds with Emscripten 7.0.5 and runs in Chrome. `_WIN32_WINNT` is set only for project targets. On the web the assets are preloaded at link time, SIMD is scalar and tests are off.

## Tests

- One binary per module; they use `CHECK` (`tests/check.h`) rather than `assert`, so they also run in release builds. By the library they link:
  - `pc_game`: `physics` (golden collision results, a golden `pc_process_vehicle` trace, zero `dt`, `pc_drive_vehicle` handling, frame rate independence), `trace`, `controls`, `terrain`, `bodies`, `contacts`, `ground`, `vehicle_body`, `level`, `road`, `bake` (joins, parts and culling the same to the byte), `ground_cache` (a cell in sight is never given up, the same path bakes the same cells, on a 28 x 28 grid), `buildings`, `damage` (hits, zones, bursts, engine, repair), `smoke` (when puffs are born, move and end), `traffic` (vehicles stay on their lanes, stop for what is ahead, and two runs agree), `traffic_map` (tracks on the shipped level: on their road, wide enough turns, every lane reaching every other), `junctions` (the lights' cycle and posts, nobody over the line on red, no conflicting turns at once, no contact among 48 vehicles), `recover` (knocks at several angles, breaking down, relocation out of sight, a wreck across a junction, a player who rams everyone), `limits` (the index finds the same as a loop over all, a level near the limits works, and each limit passed is told), `props` (trees and lamps clear of everything on the shipped level and on a diagonal one, always the same, a car that hits a tree, and a level's own props), `shore` (how shapes are read, the shore's distance and bands, what covers what), `water` (who sinks, and where they come back). `level` also checks the shipped `assets/level.txt` (every road kind, one-way, 1, 4 and 8 lanes, a junction, a median, a closed ring, buildings clear of roads and of the central square), so a redesigned level may need that test changed.
  - `pc_entity`: `node`, `event`, `stage`.
  - `pc_hardware`: `transform`, `listener`, `draw` (software renderer into an image, no window).
  - `pc_demo`: `scene` (the demo without window or audio; needs the `assets` target; it sees `src/game/`'s private header, to draw on the CPU the mixed vehicles only the GPU shows).
  - No library: `arguments` compiles `src/hardware/app_arguments.c` itself.
- `tests/drive_trace.h` is a recorded reference trace used by `test_trace`. Never regenerate it to make a test pass.
- `tests/golden.h` is generated by `tests/gen_golden.py` from a checkout of pycarphysics: `python tests/gen_golden.py /path/to/pycarphysics > tests/golden.h` (needs numpy). Do not edit it by hand.

## Commits, pull requests and issues

Name branches `<type>/<short-topic>` with the types in `CONTRIBUTING.md` (`development/`, `fixing/`, `refactoring/`, `documenting/`, `testing/`, `designing/`). Use the templates in `.github/` for pull requests and issues. End commit messages with the `Co-Authored-By` line only. Do not add links to the chat session or "Generated with Claude" lines to commits, pull requests or issues.

## Subagents

- Subagents default to Haiku (`CLAUDE_CODE_SUBAGENT_MODEL` in `.claude/settings.json`).
- Project agents in `.claude/agents/`:
  - `physics-reviewer`: reviews changes under `src/physics` and `include/pc` (read-only).
  - `build-verifier`: builds and runs the tests with and without SIMD, and reports warnings and errors (read-only).
  - `vehicle-designer`: studies vehicle style and makes original, reflective vehicle sprites with Sculta.
  - `building-planner`: plans building types, their look and how the engine draws them (writes plans, not code).
  - `damage-planner`, `effects-planner`, `traffic-planner`: plan those systems in `docs/plans/` (`README.md` there holds the joint roadmap).
- After changing physics or collision code, use `physics-reviewer`; before declaring a change done, use `build-verifier`. Orchestrate them from the main session.
- Model policy for subagents. Always pass the model explicitly:
  - Haiku: the default, and for docs and reading.
  - Sonnet: contained implementation.
  - Opus: solver and tire math, and reviews.
  - Fable: advisor on interfaces and integration.
- Project skills are in `.claude/skills/`: `ponytail`, `ponytail-audit`, `ponytail-review` and `ponytail-debt` (see `.claude/skills/README.md`). Subagents should read the `SKILL.md` they need by path, for example `.claude/skills/ponytail/SKILL.md`, because a same-named skill in `~/.claude/skills` takes precedence.

## graphify

This project has a knowledge graph at graphify-out/ with god nodes, community structure, and cross-file relationships.

Rules:
- When graphify-out/graph.json exists, use the graph before your first grep, search or source-file read for a codebase question, and put this rule in every subagent prompt that explores code. For a precise structural lookup, run a terse `file:line` command — `graphify def NAME`, `graphify callers NAME` / `graphify callees NAME` (add `--depth 3` for callers of callers), `graphify chain FROM TO`, `graphify importers FILE`, `graphify tests NAME`, or `graphify outline FILE`; `callers` already cross-checks with rg, so do not grep again to confirm. Use `graphify query "<question>"` for a broad question about how a feature spans files. Read raw files only for the lines these commands point to. Use `graphify path "<A>" "<B>"` for relationships and `graphify explain "<concept>"` for focused concepts. When the answer is under a Markdown heading, `graphify section "<heading>"` prints that section's text, so the .md need not be opened. These return a scoped subgraph, usually much smaller than GRAPH_REPORT.md or raw grep output.
- If graphify-out/wiki/index.md exists, use it for broad navigation instead of raw source browsing.
- Read graphify-out/GRAPH_REPORT.md only for broad architecture review or when query/path/explain do not surface enough context.
- After modifying code, run `graphify update .` to keep the graph current (AST-only, no API cost).
- A committed graphify-out/graph.json is rewritten whole on every build, so a large diff to it in a pull request is expected. Do not flag it as churn or suggest skipping the graph rebuild or its hooks.
