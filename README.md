# Pizza n' Cheese

A driving demo written in C99 with Allegro 5 and cglm. The car is driven by
`pc_drive_vehicle_on`, a realistic two-axle tire model in SI units with weight transfer,
friction limit, engine power, drag and speed-sensitive steering. It drives over
eight terrains and collides with loose rigid bodies. `pc_slide_vehicle`,
`pc_bounce_vehicle`, `pc_push_vehicle` and `pc_process_vehicle` are the
[pycarphysics](https://github.com/SealtielFreak/pycarphysics) (GPL-3.0) port;
they are golden-tested but the demo does not use them.

## Requirements

CMake 3.22 or newer and Git. CMake downloads Allegro 5.2.11.3 and cglm v0.9.7
and builds them with the game, so neither needs to be installed. The first
configure needs network access.

### Linux

Install the compiler and the libraries Allegro builds against:

    sh scripts/install-deps.sh

The script supports Fedora, Debian, Ubuntu, Arch Linux and Void Linux; read it
for the package names. The system also needs working OpenGL drivers (on Void,
`mesa-dri`). Allegro silently disables features whose library is missing, so
check the configuration summary that CMake prints.

### Windows 7 or newer (not verified yet)

The game only needs Allegro's core, image and primitives, which use what Windows
already provides. Font, TTF, audio and codec addons are linked only if Allegro
could build them. The DLLs are copied next to the executable.

- Visual Studio: `cmake -S . -B build`, then
  `cmake --build build --config Release`. Use a toolset that still targets
  Windows 7.
- MinGW-w64, cross-compiling from Linux:

      cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
      cmake --build build-win -j

### Platform status

| Platform               | Build and tests                             |
|------------------------|---------------------------------------------|
| Fedora 45              | verified                                    |
| Debian 12              | verified                                    |
| Ubuntu 22.04, 24.04    | verified                                    |
| Arch Linux             | verified                                    |
| Void Linux             | builds, tests pass; window not verified     |
| Windows 7+             | configured, not verified                    |

## Build and run

    cmake -S . -B build
    cmake --build build -j
    ./build/pizza-n-cheese [fps]

The frame rate defaults to 60 and
must be between 10 and 1000; other values fall back to 60. The physics runs at a
fixed 120 Hz regardless of the frame rate.

Keyboard: W throttle, S brake/reverse, A/D steer, Space handbrake, Esc quit.

Gamepad: left stick steers, right trigger accelerates, left trigger brakes and
reverses, A or the right shoulder button is the handbrake. The keyboard and the
gamepad are combined: on each axis the larger input wins, and either handbrake
counts. A joystick without a gamepad mapping is read raw: stick 0 steers, buttons
0, 1 and 2 accelerate, brake and handbrake. Add a mapping for it to
`assets/gamecontrollerdb.txt` to choose other controls.

Gamepads go through Allegro: XInput and DirectInput on Windows, evdev on Linux.
Gamepad support is not verified on Windows, and no button press has been tested
on real hardware.

The build downloads SDL_GameControllerDB (zlib license) and copies its mappings
to `assets/`, so common pads have analog triggers.

Tune the feel in `pc_init_handling` (`src/physics/handling.c`). Values are in
SI units (kg, m, N, W, m/s, degrees). `front_grip` versus `handbrake_grip`
sets how much the car slides when drifting.

Run the tests:

    ctest --test-dir build --output-on-failure

There is one test binary per module, `build/test_<name>` (for example
`build/test_physics`), run by CTest as `<name>`. To build without SIMD in the
physics code:

    cmake -S . -B build-scalar -DPC_SIMD=OFF
    cmake --build build-scalar -j

## Naming

The framework follows Allegro's conventions with the `pc` prefix.

| Item | Rule | Example (Allegro) |
|---|---|---|
| Functions | `pc_<verb>_<object>`, snake_case | `pc_rotate_polygon` (`al_rotate_transform`) |
| Getters and setters | `pc_get_*`, `pc_set_*` | `pc_set_polygon_angle` |
| Creation in caller memory | `pc_init_*` | `pc_init_vehicle` |
| Drawing | `pc_draw_*` | `pc_draw_world` |
| Types | `PC_UPPER_CASE` typedef, same struct tag | `PC_VEHICLE` (`ALLEGRO_DISPLAY`) |
| Constants and macros | `PC_UPPER_CASE` | `PC_MAX_VERTICES` |
| Members, parameters, variables | snake_case, no prefix | `angular_velocity` |
| File-private (`static`) functions | no prefix | `update_acceleration` |
| Internal symbols shared between files | `_pc_` | none yet |

## Project layout

    CMakeLists.txt   build configuration and dependency download
    include/pc/      public headers
    src/physics/     pc_physics library, no Allegro
    src/game/        pc_game library (no Allegro, used by the tests), plus
                     render.c and input.c, which use Allegro
    src/main.c       entry point
    scripts/         dependency installation
    cmake/           toolchain files
    tests/           physics tests and the golden data they use
    assets/          images copied next to the executable

Headers are kept small: shared typedefs are in `include/pc/types.h`, and public
headers include neither cglm nor Allegro.

`tests/golden.h` is generated by `tests/gen_golden.py` from a checkout of
pycarphysics (needs numpy):

    python tests/gen_golden.py /path/to/pycarphysics > tests/golden.h

Do not edit `tests/golden.h` by hand.

## Terrain and bodies

The demo world is a 42 by 42 grid of 40 px tiles. It is asphalt, except for
seven 10 by 10 tile patches around the start: dirt, gravel, grass, sand, mud,
shallow water and ice. The center and the north east patch stay asphalt, and
tiles outside the grid are asphalt. Each terrain sets the car's grip, stiffness,
rolling resistance and drag, and the loose bodies' sliding and damping; see
`include/pc/terrain.h`.

Besides the car, the demo has a kinematic wall that spins, four cones, a light
crate (200 kg), a heavy crate (3000 kg) and a boulder (4000 kg) that patrols
back and forth. The bodies collide with each other and with the car. A sensor
ahead of the car reports whether anything is in front of it.

## Camera

The camera follows the car with inertia, looks ahead along its velocity and
zooms out with speed. It rotates so the direction of travel points up, follows
the heading when reversing and holds still when stopped. Tune it in `pc_init_camera`
(`src/game/camera.c`).

## Tooling

- **graphify**: knowledge graph of the project, written to `graphify-out/`
  (not committed). Refresh it with `graphify update .`; exclusions live in
  `.graphifyignore`.
- **Sculta** (MCP server): 3D modeling and pre-rendering. Register it with
  `claude mcp add sculta -- npx -y -p sculta-3d sculta-mcp`.
