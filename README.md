# Pizza 'n' Cheese

Developed by Algaves™.

![C99](https://img.shields.io/badge/C-99-A8B9CC?logo=c&logoColor=white)
[![CMake 3.22+](https://img.shields.io/badge/CMake-3.22%2B-064F8C?logo=cmake&logoColor=white)](https://cmake.org)
[![SDL 3.4.22](https://img.shields.io/badge/SDL-3.4.22-173C66)](https://libsdl.org)
[![SDL_mixer 3.2.6](https://img.shields.io/badge/SDL__mixer-3.2.6-173C66)](https://github.com/libsdl-org/SDL_mixer)
[![cglm 0.9.7](https://img.shields.io/badge/cglm-0.9.7-555555)](https://github.com/recp/cglm)
[![WebAssembly](https://img.shields.io/badge/WebAssembly-Emscripten-654FF0?logo=webassembly&logoColor=white)](https://emscripten.org)

![Platforms: Linux and web](https://img.shields.io/badge/platform-Linux%20%7C%20Web-2E7D32)
[![License: WTFPL](https://img.shields.io/badge/license-WTFPL-lightgrey)](LICENSE.md)
[![Built with Claude Code](https://img.shields.io/badge/Built%20with-Claude%20Code-D97757?logo=claude&logoColor=white)](https://claude.com/claude-code)

A driving demo written in C99 with SDL3, SDL_mixer and cglm, on a small engine
of its own.

## Features

- A two-axle tire model in SI units, `pc_drive_vehicle_on`, with weight
  transfer, friction limit, engine power, drag and speed-sensitive steering.
- Nine terrains, and loose rigid bodies that collide with each other and with
  the car.
- A city read from a text file, with streets, avenues, boulevards, parks and buildings, and a ground
  composed from it at load.
- Buildings with up to 4 floors that lean away from the car.
- Traffic that follows the lanes, turns at the junctions and brakes for what is
  in its way, driven with the same tire model as the player's car, and traffic
  lights where the larger roads cross.
- Parked vehicles that can be pushed, and shadows under vehicles and props.
- Crashes that damage the part of each vehicle that was hit, and its engine.
- Traffic that is knocked off its lane brakes, comes back to it, or stays there
  broken down until it is out of sight.
- Exhaust behind the vehicles, more when they pull away and none at speed, and smoke
  from damaged engines.
- A smooth camera fixed on the car, which turns with it and zooms with speed,
  with manual zoom.
- Drawing on the CPU or the GPU, chosen at start.
- Keyboard and gamepads, with hot-plug.
- Tyre tracks by ground, wet and dirty tyres, and what wheels throw up: smoke, sand,
  earth, grass, stones and splashes.
- Moving water: a rolling open sea, glints on shallows and lakes, foam lapping the coasts.
- Boats that sail around the islands or lie at the piers, solid, with their wakes, to be taken and driven (the F key).
- A van that can sail (the B key, to try): foam, ripples and a wake.
- Sound placed in space around the listener.
- Pizza deliveries: load at a pizzeria, take each pizza to its door and come back.
- Scenes, nodes and events in plain C, with a fixed 120 Hz step.

`pc_slide_vehicle`, `pc_bounce_vehicle`, `pc_push_vehicle` and
`pc_process_vehicle` are the
[pycarphysics](https://github.com/SealtielFreak/pycarphysics) (GPL-3.0) port;
they are golden-tested but the demo does not use them.

## Requirements

Git, a C compiler and CMake 3.22 or newer.

CMake downloads SDL 3.4.22, SDL_mixer 3.2.6, cglm v0.9.7 and
SDL_GameControllerDB and builds them with the game, linked statically, so none
needs to be installed. The first configure needs network access.

### Linux

Install the compiler and the development files SDL builds against (X11,
Wayland, OpenGL/EGL, ALSA, PulseAudio, PipeWire, udev, D-Bus):

    sh scripts/install-deps.sh

The script supports Fedora, Debian, Ubuntu, Arch Linux and Void Linux; read it
for the package names. Its lists have not yet been verified with a build. Run it
before configuring, or delete `build/` afterwards: CMake remembers what it did
not find. Without the X11 extension headers the configure step fails, except for
XScreenSaver's, without which the game is built without that support. Without
the audio headers it succeeds and the game has no sound.

### Windows 7 or newer (configured, not verified)

- Visual Studio: `cmake -S . -B build`, then
  `cmake --build build --config Release`. Use a toolset that still targets
  Windows 7.
- MinGW-w64, cross-compiling from Linux:

      cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
      cmake --build build-win -j

### Web (WASM)

Install [Emscripten](https://emscripten.org), for example with its SDK:

    git clone https://github.com/emscripten-core/emsdk.git
    cd emsdk && ./emsdk install latest && ./emsdk activate latest
    source ./emsdk_env.sh

Then, from the project:

    emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
    cmake --build build-web -j
    python3 -m http.server --directory build-web    # http://localhost:8000/pizza-n-cheese.html

The page must be served over HTTP, not opened as a file. The assets are packed
in at link time, the tests are not built, and there are no command line
arguments: choose the renderer with `-DPC_DEFAULT_RENDERER=cpu` or `gpu` when
configuring. Built with Emscripten 7.0.5 and tried in Chrome, keyboard only.

### Platform status

| Platform   | Status                                                        |
|------------|---------------------------------------------------------------|
| Fedora 45  | builds and tests pass; window, sound and gamepad not verified |
| Debian, Ubuntu, Arch, Void | not verified since the move to SDL3           |
| Windows 7+ | configured, not verified                                      |
| Web        | built, tried in Chrome                                        |

The Fedora build was made without the XScreenSaver and audio headers.

## Build and run

    cmake -S . -B build
    cmake --build build -j
    ./build/pizza-n-cheese [fps] [--renderer=cpu|gpu] [--fullscreen]

The frame rate is from 10 to 1000; without one, or with any other value, it is
60. An unknown `--` option prints the usage and exits. The physics runs at a fixed 120 Hz
regardless of the frame rate.

`--renderer=cpu` draws with SDL's software renderer. `--renderer=gpu`, the
default, uses the accelerated renderer SDL picks, and warns if it falls back to
software. The program prints which one it got. Change the default with
`-DPC_DEFAULT_RENDERER=cpu`.

## Controls

The menu's CONTROLS window changes each action's key and gamepad button: pick a
row (Enter or a click) and press the new one; a taken one is swapped, DEFAULT
puts all back, and the desktop keeps the choice. Enter, Esc, Backspace, the
arrows, F11, Start, the directional pad, the sticks and the triggers cannot be
changed. The keys below are the defaults.

Keyboard: W throttle, S brake/reverse, A/D steer, Space handbrake (on foot, WASD walks toward the way pressed on the screen and Shift sprints), Q/E or the mouse wheel zoom, H horn (inside a delivery circle it throws the pizza), R repair, F gets out of the van and back in (beside a boat, on and off it), B to try sailing on water, M mute, U km/h or mph, F11 or
Alt+Enter fullscreen, Esc pause. The top left shows the frames per second and
the milliseconds each frame takes to make. The keys are read by position, so they stay in place on any layout.

The window can be resized: the view scales with it, so the same area is seen,
larger, and a wider window sees more to the sides. In a browser the game
fills the tab and F11 is the browser's own fullscreen (Alt+Enter does nothing there).

The game opens with its main menu: PLAY, OPTIONS, CONTROLS and QUIT (no QUIT
in a browser). Esc or P pauses the drive (RESUME, OPTIONS, CONTROLS, MAIN MENU),
and the world waits, silent, behind every window. In the windows, W and S or the
arrows move, A and D change a value, Enter accepts, Esc or Backspace go back,
and every key, arrow, knob and scale can be clicked. OPTIONS has the volumes
(master, engines, effects), km/h or mph, sound on or off and window or full
screen; they are not saved.

The first PLAY opens a window where you choose your courier, a woman (chosen at
first) or a man: A and D, the arrows, the stick or the directional pad, or a
click on a portrait; ENTER, the gamepad's bottom face button or a click on ENTER
starts.

The game then starts with you on foot beside the van. Press F by it to get in (it
answers after a second), and F again, standing still, to get out. On foot the
same keys walk and turn you: keep the throttle held to run. Walls, buildings and
deep water stop you, a beach's wall does not, the traffic waits for you, and a
vehicle that hits you costs a pizza.
The door opens and closes as you get in and out: the far one if traffic passes
on the driver's side or there is no room there, and neither if both sides are
blocked.

Beside each pizzeria wait two more delivery vehicles. On foot, press F by one
to take it: yours stays parked in its place, and each keeps its fuel, its damage
and the pizzas that did not fit in the other.

Beside a boat, on land, on a pier or on the water, stop and press F: you drive
it, with the same keys. To get off, stop beside land or a pier and press F again:
the van stands there, and the boat waits where you left it. Ships cannot be taken.

What is heard: the engines of the van and of the nearest traffic, the tyres on
each ground, crashes and scrapes, falls and splashes, the sea, and the horns,
also of a vehicle that is kept waiting. The patrolling boulder hums, placed where
it is on screen. The sounds are in `assets/sounds/`.

Gamepad: left stick steers (on foot it walks any way, and the lower or right face button sprints), right trigger accelerates, left trigger brakes and
reverses, the bottom face button (A) or the right shoulder button is the
handbrake, pressing the left stick sounds the horn, the top face button (Y) does as the F key, and the right stick zooms.
The left face button (X) repairs, the left shoulder button tries sailing, Back
mutes, pressing the right stick changes km/h and mph, and Start pauses. In the
windows the directional pad or the left stick move, the bottom face button (A)
accepts and the right one (B) goes back. The keyboard and the gamepad are combined: on each axis the larger
input wins, and either handbrake or horn counts. The first gamepad is used; without one,
the first joystick, read raw: axis 0 steers (axes 0 and 1 walk, button 2 sprints), buttons 0 to 3 accelerate,
brake, handbrake and horn, and the hat zooms. No gamepad has been tested with this version on real
hardware.

### Gamepad mappings

The build downloads
[SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) (zlib
license) and copies its `gamecontrollerdb.txt` to `assets/` next to the
executable. Every build overwrites that file, so edits to it are lost. This also
happens to a `gamecontrollerdb.txt` you put in the project's `assets/`.

To add or change a mapping, set SDL's environment variable to a mapping line,
which takes priority over the file (not tried here):

    SDL_GAMECONTROLLERCONFIG='<mapping line>' ./build/pizza-n-cheese

## Tuning and tests

Tune the feel in `pc_init_handling` (`src/physics/handling.c`). Values are in
SI units (kg, m, N, W, m/s, degrees). `front_grip` versus `handbrake_grip`
sets how much the car slides when drifting.

Run the tests:

    ctest --test-dir build --output-on-failure

There is one test binary per module, `build/test_<name>` (for example
`build/test_physics`), run by CTest as `<name>`. None opens a window. To build
without SIMD in the physics code:

    cmake -S . -B build-scalar -DPC_SIMD=OFF
    cmake --build build-scalar -j

## Naming

The framework follows Allegro's conventions with the `pc` prefix.

| Item | Rule | Example (Allegro) |
|---|---|---|
| Functions | `pc_<verb>_<object>`, snake_case | `pc_rotate_polygon` (`al_rotate_transform`) |
| Getters and setters | `pc_get_*`, `pc_set_*` | `pc_set_polygon_angle` |
| Creation in caller memory | `pc_init_*` | `pc_init_vehicle` |
| Creation that returns a pointer or handle | `pc_create_*`, `pc_load_*` | `pc_create_texture` |
| Drawing | `pc_draw_*` | `pc_draw_sprite` |
| Types | `PC_UPPER_CASE` typedef, same struct tag | `PC_VEHICLE` (`ALLEGRO_DISPLAY`) |
| Constants and macros | `PC_UPPER_CASE` | `PC_MAX_VERTICES` |
| Members, parameters, variables | snake_case, no prefix | `angular_velocity` |
| File-private (`static`) functions | no prefix | `update_acceleration` |
| Internal symbols shared between files | `_pc_` | `_pc_draw_terrain` |

See [CONTRIBUTING.md](CONTRIBUTING.md) before sending a change.

## Project layout

    CMakeLists.txt   build configuration and dependency download
    include/pc/      public headers
    src/hardware/    system, window, graphics, input, audio and main (SDL)
    src/drawable/    shapes, images, textures and sprites (SDL)
    src/entity/      nodes, events and scenes
    src/physics/     vehicle, collision and rigid body simulation
    src/input/       device independent controls
    src/game/        the demo: world, camera and its scene
    src/main.c       tells the app which scene to run
    scripts/         dependency installation
    cmake/           toolchain files
    tests/           tests and the golden data they use
    art/             art generators, not needed to build
    assets/          images and the level, copied next to the executable
    DESIGN.md        the art style

Only `src/hardware` and `src/drawable` use SDL. Headers are kept small: shared
typedefs are in `include/pc/types.h`, and public headers include neither cglm
nor SDL.

`tests/golden.h` is generated by `tests/gen_golden.py` from a checkout of
pycarphysics (needs numpy):

    python tests/gen_golden.py /path/to/pycarphysics > tests/golden.h

Do not edit `tests/golden.h` by hand.

## Terrain and bodies

The demo's level is `assets/level.txt`, five districts on islands joined by bridges: solid `building`s, terrain zones (asphalt, dirt, gravel,
grass, sand, mud, shallow water, ice and paving), with ragged or `square` edges,
and roads through a list of points. A road is a `street`, `avenue` or
`boulevard` with a grass median, with 1 to 8 `lanes`, and may be `oneway` or
have `parking` on either side. The format is described in `include/pc/level.h`.
Outside every zone and road the
ground is paving, which grips as asphalt. A level may also have `sea` with
`island`s, areas and paths of any shape, and its own trees and lamps; the car
goes down in deep water, with its splash and bubbles, and after three seconds comes back on the nearest road. A road that crosses the
sea is a bridge with solid rails. Physics uses the ground as an 896 by 896 grid of
10 px tiles. Each terrain sets the car's grip, stiffness, rolling resistance and
drag, and the loose bodies' sliding and damping; see `include/pc/terrain.h`. For
the art style, see [DESIGN.md](DESIGN.md).

Besides the car, the demo has four cones, a light
crate (200 kg), a heavy crate (3000 kg) and a boulder (4000 kg) that patrols
back and forth, and the level's parked vehicles (1200 kg). The bodies collide
with each other and with the car. `traffic <count>` in the level sets how many
vehicles drive around, up to 48; the junctions of its avenues and boulevards get
traffic lights by themselves. A sensor
ahead of the car reports whether anything is in front of it.

## Damage

A crash damages the front, rear, left or right of every vehicle in it, by how
much it changes that vehicle's speed. A wall dents the nose from about 20 km/h
and wrecks it from about 43; cones and gentle touches do nothing. A damaged
engine loses power, down to 40%, and smokes: white, then grey, then black.
The arc under the map is the van's health, taken from all of it: with none left
it is towed to the nearest garage and repaired. Standing before a garage repairs
it too, in four seconds. <kbd>R</kbd> repairs the car, the parked vehicles and the traffic. Dents show only in the
kinds of vehicle that have pictures for them
(`assets/sprites/<name>_dented.png` and `_wrecked.png`). Tune it at the top of
`src/game/damage.c`, and the smoke at the top of `src/game/smoke_emit.c`.

An instrument in the bottom right corner has a map that turns with the view, the
speed, the fuel, the engine, the van's damaged sides and the way to garages and
filling stations. Fuel goes down with the
throttle; with an empty tank the van only crawls, at walking pace. Stand before a
filling station to refill it, in four seconds. <kbd>R</kbd> refills it anywhere. Items lie on the
streets: a pump gives half a tank and a wrench repairs half of every part's
damage. A ship's wheel, before each ramp
to a beach, lets the van sail for a minute: the arc over the map says how much is
left. Each is there again a minute after it is taken.

## Deliveries

A red mark shows a pizzeria's door: walk to it to take the van's load of pizzas, once they are cooked: the oven and a COOK sign show how far it is, and the next batch cooks while you are away. As you leave, as many
addresses order, marked in amber. Stop the van on a mark, or walk to the door with the pizzas, to hand
one over, and with the last one gone, go back for more. Each order has a time limit, longer the farther along the
round it is: in time it pays 10 and a tip of up to 5, out of time nothing. The guide points to the order with the
least time left, which the instrument counts down, red in its last 10 s. A hard crash loses a pizza and the most urgent order, harder ones more than one;
the sea and the tow lose them all. When the next stop is out of sight an arrow at the window's edge points to it,
with the distance. Above the instrument are the pizzas aboard, out of the van's load, and the money.

People on the beaches order too, marked in teal with a parasol. Leave the van on
the road, walk down to the sand with the pizza, and you have 20 seconds more.

## Camera

The camera keeps the car horizontally centred, slides up or down to look ahead
and zooms out with speed. It rotates so the direction of travel points up,
easing in and out of each turn, follows the heading when reversing and holds
still when stopped. Tune it in `pc_init_camera` (`src/game/camera.c`).

Zoom in and out, from 0.6 to 2 times the speed's zoom, with the mouse wheel,
<kbd>E</kbd> and <kbd>Q</kbd> (or the keypad's <kbd>+</kbd> and <kbd>-</kbd>),
or a gamepad's right stick.

The demo's car has an arcade tuning over `pc_init_handling`'s realistic one,
and each delivery vehicle its own numbers: see `src/game/van_table.c`.

## Tooling

- **graphify**: knowledge graph of the project, written to `graphify-out/`
  (not committed). Refresh it with `graphify update .`; exclusions live in
  `.graphifyignore`.
- **Sculta** (MCP server): 3D modeling and pre-rendering. Register it with
  `claude mcp add sculta -- npx -y -p sculta-3d sculta-mcp`.
