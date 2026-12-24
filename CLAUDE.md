# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Pizza n' Cheese is a C99 game built with CMake, Allegro 5 and cglm. The demo's car is driven by `pc_drive_vehicle_on`, a realistic two-axle tire model in SI units (tune it in `pc_init_handling`), on eight terrains. Loose rigid bodies are solved by the impulse solver and collide with the car through the car adapter. `pc_slide_vehicle`, `pc_bounce_vehicle`, `pc_push_vehicle` and `pc_process_vehicle` are a pycarphysics (GPL-3.0) port, golden-tested but not used by the demo. Write code, comments, messages and documentation in English. Use the Sculta MCP server for 3D modeling and pre-rendering.

## Commands

```bash
cmake -S . -B build                 # first run downloads Allegro and cglm (needs network)
cmake --build build -j
./build/pizza-n-cheese [fps]        # default 60; Esc or closing the window quits
ctest --test-dir build --output-on-failure
cmake -S . -B build-scalar -DPC_SIMD=OFF && cmake --build build-scalar -j
```

- Release build: add `-DCMAKE_BUILD_TYPE=Release` when configuring (default is Debug).
- Each test is a binary `build/test_<name>` (for example `build/test_physics`); CTest runs it as `<name>`.
- Check for a change: the build must show no warnings from `src/`, `include/` or `tests/`. GCC and Clang build the project targets with `-Wall -Wextra -pedantic`.
- System packages needed to build are installed by `scripts/install-deps.sh` (Fedora, Debian, Ubuntu, Arch, Void). After installing a missing one, delete `build/` and reconfigure: CMake caches the failed lookup.

## Architecture

- **Layout:** public headers live in `include/` (everything under `include/pc/`), sources in `src/physics/` and `src/game/`. `include/pc/types.h` holds shared typedefs.
- **Naming** follows Allegro with the `pc` prefix (table in `README.md`): public functions `pc_<verb>_<object>` (`pc_init_vehicle`, `pc_set_polygon_angle`), types and constants `PC_UPPER_CASE` (`PC_VEHICLE`, `PC_STEP_MS`), members and variables snake_case, `static` functions unprefixed, cross-file internals `_pc_`. Apply it to all new code.
- **Small translation units:** one `.c` per responsibility, about 150 lines at most. What several files share goes in a private header under `src/<layer>/`, with the `_pc_` prefix (types `_PC_`).
- **Keep headers small.** Public headers must not include cglm or Allegro. cglm is used only by `src/physics` (as a private `SYSTEM` include), Allegro only by `src/game/render.c`, `src/game/input.c` and `src/main.c`. `include/pc/input.h` only forward-declares Allegro types.
- **Platforms:** CMake 3.22+ (Ubuntu 22.04). Windows 7+ is configured (`cmake/mingw-w64.cmake`) but not verified, and neither is its gamepad input. `_WIN32_WINNT` is set only for project targets; defining it for Allegro breaks its build. Only the `main`, `image` and `primitives` addons are required.
- **Camera:** `src/game/camera.c` (in the `pc_game` library, no Allegro) is updated once per fixed step. It follows the car with inertia, looks ahead along the velocity and zooms out with speed; rotates so the direction of travel points up. `render.c` turns it into an Allegro transform.
- **Terrain:** `include/pc/terrain.h` defines the eight `PC_TERRAIN_TYPE`s (asphalt is the identity). Each sets tire effects (grip, stiffness, rolling, drag) and loose-body effects (slide, damping). `PC_TERRAIN_MAP` is a tile grid; `pc_get_terrain_at` gives asphalt outside it or for NULL. `pc_sample_ground` (`ground.h`) averages the terrain under each axle's two wheels, and `pc_drive_vehicle_on` applies the result. The demo's map is built in `src/game/world_map.c`.
- **Bodies and solver:** `body.h` holds rigid bodies, static, kinematic or dynamic. `contact.h`: `pc_find_contacts` gathers touching pairs with at least one dynamic body; `pc_solve_contacts` applies restitution and Coulomb friction impulses, then corrects the overlap. `pc_step_world` steps the bodies, then solves them together with the car, which goes last. Rotate a body's shape only with `pc_set_polygon_angle`, never `pc_rotate_polygon` (see `body.h`).
- **Car adapter:** `vehicle_body.h`. `pc_load_vehicle_body` makes a dynamic body view of the car for one step, and `pc_store_vehicle_body` writes the solved change back to it. `PC_VEHICLE` stays the owner of the car's state. A real hit (over 0.25 m/s or rad/s) sets `v->knock = 0.5`, which makes `pc_drive_vehicle_on` skip its low-speed blend while it counts down.
- **Input:** `controls.h` is device independent (`PC_CONTROLS`, analog throttle and steering). `pc_map_gamepad` applies dead zones (0.15 stick, 0.05 triggers) and a 0.35 steering curve; `pc_combine_controls` joins devices, larger magnitude per axis. `src/game/input.c` is the only Allegro input code: gamepad or first joystick, plus the keyboard. Unmapped joysticks use stick 0 and buttons 0 to 2 (`assets/gamecontrollerdb.txt` adds mappings).
- **Units:** bodies and the solver use pixels, pixels/s, kg and radians/s, in screen axes (y down); `pixels_per_meter` in `PC_HANDLING` converts from SI. The car's `velocity` is (forward, right) in world units/s (pixels = units * `ppu`); `pc_load_vehicle_body` turns it into world pixels/s. Shape angles are in degrees, and the car's collider angle is `-chassis.angle`.
- **Old and new drive functions:** `pc_drive_vehicle` (`src/physics/drive.c`) still takes integer throttle and steering. `pc_drive_vehicle_on` takes analog controls and an optional ground. `tests/drive_trace.h` is the reference for the old one.
- **Targets** in `CMakeLists.txt`:
  - `pc_physics` (`src/physics/`): the physics library, no Allegro. Linked to `m` on UNIX.
  - `pc_game` (`src/game/world_map.c`, `world_init.c`, `world_step.c`, `camera.c`): the demo scene, no Allegro. Used by the tests.
  - `pizza-n-cheese` (`src/game/render.c`, `src/main.c`): the executable.
- **New source files** must be listed in `CMakeLists.txt` under the right target. A new Allegro addon goes in the required or the optional `foreach` list.
- **Fixed timestep:** the world advances only in `PC_STEP_MS` (1000/120 ms) steps, driven by `pc/timestep.h`, so the demo behaves the same at any frame rate. Drawing interpolates between the previous and current world using `pc_get_timestep_alpha`. Never pass a variable frame time to `pc_process_vehicle`, whose `dt` must always be the step length.
- **SIMD:** `PC_SIMD` (default ON) enables SSE2 in `src/physics/collision.c` when `__SSE2__` is defined. Turning it off defines `PC_NO_SIMD`. Polygon vertices are stored in groups of 4, so `PC_MAX_VERTICES` must stay a multiple of 4.
- **Allegro is built from source** by `FetchContent` (tag 5.2.11.3, pinned in `CMakeLists.txt`), not taken from the system. Its sources land in `build/_deps/`. Allegro quietly drops features whose system library is missing, so check its configuration summary when a file format or audio backend does not work. cglm v0.9.7 is fetched as headers only.
- **Two workarounds in `CMakeLists.txt` are load-bearing:** `CMAKE_POLICY_VERSION_MINIMUM` lets Allegro configure on CMake 4.x, and the override of the `allegro` target's `INTERFACE_INCLUDE_DIRECTORIES` avoids a generate-time error. Re-check both when changing the Allegro tag.

## Tests

- One test file per module, each linked to `pc_game`: `test_physics` (golden collision results, a golden vehicle trace (`pc_process_vehicle`), zero `dt`, `pc_drive_vehicle` handling (steering, grip, drift), and frame rate independence), `test_trace`, `test_controls`, `test_terrain`, `test_bodies`, `test_contacts`, `test_ground` and `test_vehicle_body`. They use `CHECK` rather than `assert`, so they also run in release builds.
- `tests/drive_trace.h` is a recorded reference trace used by `test_trace`. Never regenerate it to make a test pass.
- `tests/golden.h` is generated by `tests/gen_golden.py` from a checkout of pycarphysics: `python tests/gen_golden.py /path/to/pycarphysics > tests/golden.h` (needs numpy). Do not edit it by hand.

## Commits, pull requests and issues

End commit messages with the `Co-Authored-By` line only. Do not add links to the chat session or "Generated with Claude" lines to commits, pull requests or issues.

## Subagents

- Subagents default to Haiku (`CLAUDE_CODE_SUBAGENT_MODEL` in `.claude/settings.json`).
- Project agents in `.claude/agents/`:
  - `physics-reviewer`: reviews changes under `src/physics` and `include/pc` (read-only).
  - `build-verifier`: builds and runs the tests with and without SIMD, and reports warnings and errors (read-only).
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
