# Damage, traffic and effects together

Review of `damage.md`, `traffic.md` and `effects.md` against commit 8e1a3f6. Where they disagree
with this file, this file is the proposal. "Estimate" marks this review's arithmetic.

The sound of the vehicles has its own plan, `audio.md` (issues #31 and #39), which is in the game.

The big map with sea, islands and bridges has its own plan, `map.md`, with its stages, limits and
level format. It comes after the steps done below, and changes three things said here: see "The big
map".

## Where the plans collide, and what to do

1. **`step_bodies` is rewritten twice.** Damage adds the measured solve and `world_hits.c`, which
   translates scratch indices; traffic moves the function to `world_bodies.c` and changes the
   scratch order. Do traffic's move and order first (loose, parked, traffic, buildings, player),
   with the offsets in one private struct in `world_internal.h` that `world_hits.c` reads. Declare
   `PC_HIT_TRAFFIC` from the start, unused, so neither plan "adds it second".
2. **Contact limit.** Damage leaves "pass less or raise it" open; traffic raises `PC_MAX_CONTACTS`
   to 128. Take 128, and traffic's buildings-by-need, in the same early step. `hits` follows it.
3. **One fleet table, three wishes.** Damage adds `cut`; traffic needs the cell size there and real
   masses; damage's "the lighter one gets more" needs masses too. Change `PC_FLEET_VEHICLE` once:
   `mass`, `cut`, `cell_width`, `cell_height`. Build the player's car from `pc_fleet[PC_FLEET_SEDAN]`.
4. **Sedan colours as fleet kinds** (traffic) multiply everything keyed by kind: `cut`, collider and
   three looks each. Keep `PC_FLEET_KIND` as the model and add a paint index that only picks the
   file, `<name>[_<paint>][_<look>].png`. `PC_DAMAGE.kind` stays the model.
5. **`vehicle_art.c` is changed by both** (look dimension, cell size from the table, half-size
   atlases). One step, before either needs it, with `_pc_draw_vehicle` taking `const PC_DAMAGE *`
   (NULL: intact).
6. **Who knows a vehicle.** Effects needs place, velocity, throttle, kind and damage of the player,
   parked and traffic vehicles, held in three different arrays. Add one accessor in `pc_game`,
   `bool pc_get_world_vehicle(const PC_WORLD *, PC_HIT_REF, PC_WORLD_VEHICLE *out)` (shape, velocity
   in px/s, throttle, kind, damage), used by smoke, drawing and the sensor. `PC_TRAFFIC_CAR` must
   keep its last `PC_CONTROLS` for it; the player's throttle is stored in `PC_WORLD` likewise.
   The smoke `source` is the ref's flat number: 0 player, then parked, then traffic.
7. **State ownership.** Agreed by all three and correct: damage and traffic are plain data in
   `PC_WORLD` (deterministic, copied with it); smoke is in `PC_DRIVE_SCENE` and may depend on the
   camera; `hits` is read in `step_scene`, never while drawing. Keep `traffic_damage[]` beside
   `parked_damage[]`, not inside `PC_TRAFFIC_CAR`.
8. **`engine == 1` means two things:** 40% power for the player (damage), broken down for traffic.
   Keep both, but put the rule in one place: `pc_apply_damage` is the same for all, and only
   `traffic_recover.c` reads `engine >= 1` as stuck. Thresholds 0.3 (power), 0.35, 0.7, 1 (smoke)
   belong in `damage.h` as named constants, since two plans tune them.
9. **Puff ring.** 128 puffs, about 16 per exhaust and 30 per engine: the player plus three smoking
   parked vehicles already overflow it, before any traffic, and the ring would cut the player's own
   smoke. Emit by distance to the camera instead: engine smoke for the 3 nearest smoking vehicles,
   exhaust for the player and for traffic only while the ring is under half full.
10. **Draw order.** No conflict; fix the enum once: terrain, shadows, exhaust, body, parked,
    traffic, car, sensor, sprite, engine smoke, buildings. Nodes: 30 today, 80 with all three (48
    traffic, 2 smoke layers), of `PC_MAX_NODES` 512. Puffs and shadows are not nodes.
11. **CPU renderer, all together.** Effects measured a 15.2 ms frame at 640 x 480 before any
    feature; traffic budgets 2.5 to 6 ms for three vehicles in sight, smoke 0.35 to 1.1 ms, and
    damage turns 2 triangles into 12 calls per mixed vehicle. That is over 16.7 ms on the plans' own
    numbers, and 1080p is already 80 ms. The timestep is fixed, so the game stays correct, only
    slower to draw. Measure once, in one harness, before step 9; on this renderer use the plain
    shadow for traffic, cull by `radius`, and draw a mixed vehicle with its worst look whole.
12. **Memory and download.** Each plan counts only its own pictures. All wishes together: 10 skins
    (7 models, 3 paints) in 3 looks, about 150 MB of textures and a web site of about 35 MB, from
    9.3 MB today (estimates). First version: damage looks for the sedan and the delivery fleet only,
    traffic skins intact and at half size, about 20 MB on the web. Decide the rest in question 7.

## Claims checked

Wrong or incomplete:
- **"The view reaches 816 px"** (effects, traffic) holds only up to 16:9. The window is resizable:
  2560 x 1080 reaches 1029 px and a short, wide window far more. The 900 px rule for relocation
  and emission must stay fixed (the world may not read the window), so pop-in is possible on wide
  windows. Traffic says "up to 16:9"; effects states it as absolute.
- **"`pc_find_contacts` works out both circles for every pair"** (traffic): `a`'s is computed once
  per row already, only `b`'s per pair. The fix is still worth it; the gain was measured, not this.
- **"Under 5 KB"** of world data (damage): about 8 KB with 128 contacts and 48 traffic vehicles.
- **"The lighter one more"** (damage): every vehicle weighs 1200 kg today (`world_parked.c`,
  `pc_init_handling`), so its test needs point 3 first.

Confirmed in the code: `normal_impulse` is accumulated and discarded (`solver_internal.h`); the
limit drops building against player contacts first; `PC_MAX_BODIES` is unused; `pc_game` does not
link `pc_entity`, so `hits` cannot be a `PC_EVENT`; negative throttle below 0.5 m/s reverses
(`pedals.c`); traffic's default handling and the player's arcade one share 9 px/m and 1200 kg, so
one solver call fits both; 816 px at 1920 x 1080; atlases are 2048 x 1024 and 11 MB with copies;
R is free and reaches the scene. Not checked: every timing, the 27 junctions and 257 turns, the
seam measurements, SDL's internals.

## Roadmap

The current work list, by phase for art and engine, is section 9 of `gameplay.md`. What follows is the
earlier roadmap of damage, effects and traffic.

After it comes multiplayer (split screen, LAN and internet): `multiplayer.md`.

Done: 1 to 8 and 10 to 14.

Each step leaves the game working and is one commit. `physics-reviewer` after 2 to 5 and 11,
`build-verifier` and `graphify update .` after each.

| # | Step | From |
|---|---|---|
| 1 | Fleet table (mass, cut, cell size), player from it; `vehicle_art.c` takes cell size, look and paint | new |
| 2 | `world_bodies.c`, scratch layout, 128 contacts, radii once, buildings by need | traffic 2 |
| 3 | Measured solve | damage 1 |
| 4 | Hits, with `PC_HIT_TRAFFIC` declared, and `pc_get_world_vehicle` | damage 2 |
| 5 | Zones, amounts, bursts | damage 3 |
| 6 | `pc_draw_upright_part` | effects 1 |
| 7 | Exhaust, player only, placeholder atlas | effects 2 |
| 8 | Damage drawing, then engine power and R | damage 4, 5 |
| 9 | CPU renderer measurement of 1 to 8 in one harness; set the rules of point 11 | new |
| 10 | Engine smoke, with the emission budget of point 9 | effects 3 |
| 11 | Tracks and `road_lane.c` | traffic 1 |
| 12 | Vehicles on lanes, with damage, node kind, culling, plain shadow on CPU | traffic 3 |
| 13 | Junctions and the soak test, then 40 vehicles | traffic 4 |
| 14 | Knocks, broken down, relocation; traffic smoke | traffic 5, 6 |
| 15 | Art as it arrives. In: smoke atlas, delivery looks, the citizens' cars and their colours, ambulance. The red sedan is retired | all |
| 16 | Going around a blocked lane | traffic 7 |
| 17 | The new traffic signal, trees and street lamps, placed by rules (done) | `DESIGN.md` |
| 18 | The big map: E1 to E9 and L1 to L5 | `map.md` 11 |

Steps 6, 7 and 11 depend on nothing before them and can run in parallel with 2 to 5.

### The big map

`map.md` replaces what this file and `traffic.md` say of three things, once its stages are built:
- **Traffic** is 48 vehicles kept around the camera (`map.md` 7), not a fixed 40 over the whole
  city. The rule that none appears within 900 px of the camera stays.
- **Statics** are found through one index by cell (`map.md` 8), buildings, trees, posts and rails
  alike, also by a vehicle that seeks its lane.
- **The CPU renderer's budget** of point 11 is shared with the ground baked while driving: 30 fps is
  what the map is held to (`map.md` 9 and 10). Its stage E1 is the measurement of step 9.

## Decisions (from the user)

- The CPU renderer targets 60 fps and must also play correctly at 30 fps.
- The player's car keeps at least 40% power; R repairs it.
- 40 traffic vehicles, with **traffic lights**, on today's city; 48 near the player on the big map.
  Vehicles and lights are sprites.

### Traffic lights (adds to traffic.md step 4)

- A fixed cycle counted in steps and held in `PC_WORLD`: green, amber, all red.
- Lights go on junctions with an avenue or boulevard; small ones stay first come, first served.
- The grants stay underneath: a vehicle enters with a green, a conflict-free grant and room at
  the exit. Junctions joined by short links share one controller.
- At amber a vehicle stops only if it can brake in time.
- One drawing layer, over vehicles and under buildings; poles stand on the kerb, not solid yet.
  Sprites: `sprites/traffic_signal*.png`, see "Traffic signal" in `DESIGN.md`.
- Tests: crossing approaches never green together; nobody enters on red; poles clear of roads and
  buildings.

## Questions before coding (answered above where they overlap)

1. **CPU renderer's target?** Default: 60 fps at 640 x 480 with three vehicles in sight; larger
   windows are best effort. Decides points 11 and 9. (traffic 5 is part of it: plain shadows, yes.)
2. **Can the player's car break down?** Default: no, 40% power. Traffic does break down.
3. **What repairs?** Default: R for the player; traffic comes back repaired out of sight; parked
   vehicles only with R or a restart, so a wrecked one smokes until then.
4. **Fragility:** a wall wrecks the nose at 43 km/h, dents at 20. Default: keep, tune after step 8.
5. **Traffic density and junctions:** 40 vehicles, with traffic lights.
6. **Who shows exhaust?** Default: the player always, traffic when the ring has room.
7. **Picture budget:** which skins get dented and wrecked looks? Default: sedan and delivery fleet;
   traffic paints and new models intact only, all at half size; no full-size damage for the player.
   A smoking traffic car then looks intact: acceptable for a first version?
8. **Smoke over the car:** may black smoke hide the hood, and should a dead engine burn? Default:
   yes; no fire.
9. **Police and ambulance:** default rare ordinary traffic, no sirens.
10. **Wide windows:** accept pop-in beyond 16:9, or limit the zoom there? Default: accept.
