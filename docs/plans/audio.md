# Sound of the vehicles

What is heard of the engines, the tyres, the bodywork, the horns and the water, and how the game plays it
(issue #31). The 79 files in `assets/sounds/` are done, made by `art/audio/make_sounds.sh`; the code is written
(`pc/vehicle_sound.h`), but for the deliveries' 17 (see "Deliveries").
The user chose their character by ear, from three, in a mixed demo: do not retune it while integrating.
"Measured" says how; "expected" is a judgement. Code is cited by name, checked on 2026-12-26.

`smooth(a, b, x)` is the smoothstep, 0 up to a and 1 from b; `mix(a, b, t)` is linear; `dt` = 1/120 s;
speeds in m/s, 9 px = 1 m. dB are gains: `10^(dB / 20)`.

## Character
Real things, rounder and warmer than life, and a little exaggerated. The van's is a tired four-cylinder
engine behind a soft muffler: low, even, without a metallic edge, never tiring, for it is always heard.
The tyres are the expressive voice: a low squeal of rubber, with a slight bounce in its pitch. Crashes are
short and heavy: large, dull sheets of metal with a hollow knock of plastic. No beeps, no cartoon effects.
**The ground is neither paper nor under water** (the user, of the first two tries). No steady hiss: the brightness
comes and goes with each contact, over 1 kHz it falls by some 4 to 6 dB an octave, and no stone is a clean tone.

| Family | Character | Kinds (`pc/fleet.h`) and pitch trim |
|---|---|---|
| `van` | small petrol four, some tick at idle | DELIVERY_A 1.00, _B 0.94, _C 1.06 |
| `car` | smoother and quieter petrol four | HATCHBACK 1.10, FAMILIAR 1.00, WAGON 0.95 |
| `diesel` | low, knocking, slow | SUV 1.05, MINIVAN 1.00, AMBULANCE 0.88 |

Families go by kind, as every kind weighs the same (`pc_fleet`, `level_parked.c`). Parked vehicles have no
engine. An ambulance that is not on duty has no siren: it drives as any traffic, so it would lie.

## Files
OGG Vorbis, mono, 32 kHz. Loops are at -20 LUFS, one-shots peak near -2 dBFS and start 2 ms in. A loop
joins without a gap when it is repeated whole. "Made at" is the speed at which its pitch is 1.

| File | What | Length | Made at |
|---|---|---|---|
| `engine_van_idle` | loop: idle | 3.4 s | 850 rpm |
| `engine_van_low`, `_mid`, `_high`, `_top` | loops: pulling | 2.0 s | 1250, 1850, 2700, 3900 rpm |
| `engine_van_off_low`, `_off_high` | loops: throttle closed | 2.0 s | 1900, 3600 rpm |
| `engine_car`, `engine_diesel` | loops: traffic | 2.1 s | 1800, 1500 rpm |
| `engine_rattle` | loop: loose metal of a damaged engine | 1.7 s | - |
| `tyre_roll` | loop: rolling on hard ground | 2.5 s | 15 m/s |
| `tyre_squeal` | loop: rubber on hard ground | 2.5 s | - |
| `tyre_gravel_1..3` | loops: stones that knock and roll, from darker to brighter | 2.3 s | - |
| `tyre_dirt_1..3` | loops: dull clods and crumbs (earth, sand), from darker to brighter | 2.3 s | - |
| `tyre_soft` | loop: turf torn in strokes, squelch (grass, mud) | 2.4 s | - |
| `tyre_splash` | loop: wheels in shallow water, swash and gurgle | 2.6 s | - |
| `scrape` | loop: bodywork along something hard | 2.0 s | 5 m/s |
| `crash_light_1..3` | tap, bumper knock | 0.35 s | |
| `crash_medium_1..3` | crunch of sheet metal | 0.7 s | |
| `crash_heavy_1..2` | deep crunch, thump, pieces falling | 1.2 s | |
| `thud_wall_1..2` | dull hit on masonry | 0.4 s | |
| `thud_tree_1..2` | knock on wood, then leaves | 0.8 s | |
| `knock_prop_1..2` | hollow plastic or wood | 0.3 s | |
| `glass_1..2` | glass breaking and falling | 0.9 s | |
| `fall_ground_1..2` | a vehicle comes down on its wheels on hard ground | 0.5 s | |
| `fall_sand_1..2` | the same on sand | 0.55 s | |
| `fall_water_light_1..2` | something falls or drives into the water, small splash | 1.1 s | |
| `fall_water_heavy_1..3` | slap, thump, gulp, the sheet of water and its drops coming down | 1.8 s | |
| `wake` | loop: water along a hull, slaps and gurgles | 3.0 s | - |
| `sink_bubbles` | loop: air that leaves what goes down | 2.6 s | - |
| `horn_van_1`, `_2`, `_3` | loops: friendly pair of trumpets; small and nasal; old, round and deep | 1.2 s | 392 + 494, 554 + 659, 294 + 370 Hz |
| `horn_car`, `horn_diesel` | loops: ordinary cars; the big ones, deeper | 1.2 s | 420 + 500, 277 + 330 Hz |
| `horn_boat` | loop: low and short | 1.2 s | 165 + 208 Hz |
| `horn_fire` | loop: the fire engine's air horn, long and brassy | 1.2 s | 208 + 311 Hz |
| `siren_police` | loop: a wail, quickly up and slowly down | 4.0 s | 560 to 1120 Hz |
| `siren_ambulance` | loop: two trumpets by turns, 0.5 s each | 2.0 s | 466, 622 Hz |
| `siren_fire` | loop: a drum that a motor turns, low and breathy, winding up and running down | 5.0 s | 230 to 440 Hz |
| `sea_open`, `sea_shore` | loops: open sea; small waves on a shore | 8.7, 11.3 s | - |
| `engine_start_a` to `_d` | starter, first burn, a flare that fades into the idle loop; one for each delivery vehicle | 1.2 to 1.5 s | |
| `engine_stop_a` to `_d` | the last burns, the pistons that slow down, two knocks as it rocks | 0.9 to 1.2 s | |
| `door_open`, `door_close` | handle, latch and panel; the thump of a door of sheet metal | 0.6, 0.5 s | |
| `pizza_load` | three boxes stacked, then the counter's bell | 1.35 s | |
| `pizza_deliver_1..2` | a box handed over, then coins | 1.15 s | |
| `pizza_lost_1..2` | a box tumbles over its corners and the pizza lands on its face | 0.75 s | |
| `pizza_lost_sea` | boxes flop on the water and gulp | 1.2 s | |
| `pizza_late` | a kitchen timer: two ticks and a small muffled bell that runs down | 1.2 s | |
| `doorbell` | the chime of a house, two notes down: for a pizza handed over at a door | 1.2 s | |
| `hand_bell` | a brass hand bell, swung: for a pizza handed over on the beach | 1.1 s | |
| `pizza_toss` | the whoosh of a box thrown from the van | 0.4 s | |

**Size:** 1106 kB in all; the limit is 1150 kB, as the web page preloads them (`cmake/web-assets.cmake` packs
the directory with no change). Decoded, 130 s: at most 16.6 MB.

## Virtual engine
The world has no engine speed nor gear. This is a model for the sound only, one per vehicle that is heard;
it writes nothing to the world. `f` is the forward speed and `throttle` comes from `pc_get_world_vehicle`.
State: `rpm` (850), `gear` (1; -1, 1 to 4), `load`, `shift` and `rough` (seconds left).
```
braking = throttle * f < 0 and |f| > 0.5                    (as pc_get_tyre_slip)
want    = braking ? 0 : |throttle|
load   += (want - load) * dt / (want > load ? 0.06 : 0.12)
spin    = gear 1 or -1, |throttle| > .3, not braking: 4 |throttle| / grip * clamp(1 - |f| / 5, 0, 1); else 0
k       = 480, 270, 180, 125 rpm per m/s in gears 1 to 4; 480 in reverse
launch  = gear 1 or -1 ? mix(850, 2400, load) : 850         (the clutch slips)
target  = clamp(max(k * (|f| + spin), launch), 850, 5400)
rpm    += clamp(target - rpm, (shift > 0 ? -9000 : -3500) dt, 6000 dt)
up   when shift <= 0, gear < 4 and rpm > mix(3000, 4500, load)
down when shift <= 0, gear > 1 and k * |f| < mix(1300, 2200, load)
reverse when f < -0.3, or |f| < 0.3 and throttle < 0;  back to 1 when f > -0.3 and throttle >= 0
spun    = f < -3 and throttle >= 0: target = idle and no change of gear
```
- `grip` is the terrain's under the rear axle. A change of gear sets `shift = 0.35`; the load *heard* is
  times 0.3 for its first 0.12 s. Full-load up-shifts land at 2530, 3000 and 3125 rpm, above the 2200 of
  the down-shift, so it cannot chatter.
- Off the ground (below) the wheels turn free: keep `target` where it was.

### The player's van: seven loops, always playing
Pitch = `trim * rpm / made at`. Gains, with `on = mix(0.40, 1, load heard)`:
```
x1 = smooth(950, 1150, rpm)   x2 = smooth(1400, 1650, rpm)   x3 = smooth(2050, 2450, rpm)
x4 = smooth(2950, 3550, rpm)  split = smooth(2350, 2850, rpm)
idle = 0.71 sqrt(1 - x1)              low  = on sqrt(x1 (1 - x2))
mid  = on sqrt(x1 x2 (1 - x3))        high = on sqrt(x1 x2 x3 (1 - x4))
top  = on sqrt(x1 x2 x3 x4)
off  = 0.63 (1 - smooth(0.05, 0.3, load heard)) smooth(1500, 1900, rpm)
off_low = off sqrt(1 - split)         off_high = off sqrt(split)
```
- All seven times -6 dB. At rest only the idle is heard; coasting is the load loops at 40% plus the closed ones.
- Loaded loops are then stretched by 0.76 to 1.38 only. With fewer loops their pipes would shift audibly,
  and a clamped pitch would leave two loops out of tune with each other.
- Equal-power gains are right: neighbours measured -0.13 to 0.34 of correlation, and add up within
  -0.6 to +1.3 dB (measured on the realistic set, of the same models).
- The mixer cuts each rate to whole hertz, so loops drift apart slowly; out of phase the level changes by
  -1.6 to +0.8 dB (measured), so nothing has to be kept in step.

### Damage, sea, traffic
With `d` = `PC_DAMAGE.engine` and `w = smooth(PC_WEAK_ENGINE_FROM, 1, d)`:
- The idle speed, 850 above, falls to `mix(850, 700, w)`, and every pitch is times `1 - 0.05 w`.
- Misfires: each step, with chance `5 w dt`, `rough = 0.05 s`; while it lasts gain times 0.45, pitch times
  0.96. A random generator of its own for each vehicle: the same drive sounds the same.
- `engine_rattle`: `-8 dB * smooth(PC_THIN_SMOKE_FROM, 1, d) * mix(0.5, 1, load)`, pitch
  `mix(0.9, 1.2, rpm / 5400)`. It starts with the smoke. A dead engine keeps 40% of its power
  (`pc_apply_damage`), so the van never falls silent.
- **In the sea** the engine and tyres are times `1 - sea_steps / PC_SINK_STEPS`. On `PC_WORLD.sunk`: loops
  to 0, engine to its first state, waiting crashes dropped. With `PC_WORLD.sails` nothing sinks, so neither.
- **Traffic:** the same model with one loop at -9 dB `* mix(0.5, 1, load)`: `engine_car`, `engine_diesel`, or
  `engine_van_mid` for a delivery van. Pitch clamped to 0.55 to 1.65: one loop cannot do more, and it is only
  heard in passing. Misfires, but no closed loops and no rattle. `PC_TRAFFIC_STUCK`: no engine.
- An empty tank (`PC_WORLD.fuel`) does nothing yet (issue 2).

## Tyres
The slip is the tracks' own: `pc_get_tyre_slip` (`pc/tyre_slip.h`), so a mark and a screech start in the
same step. Run it after `pc_step_tracks`, which has already looked for the ground:
```
g = &tracks->wheels[0];  _pc_make_craft(w, &v, car yaw, &c)            (tracks_internal.h)
PC_TYRE_MOTION m = {c.f, c.r, c.yaw, steering.direction in radians, w->throttle, handbrake}
for i in 0..3: pc_get_tyre_slip(&s, &w->handling, &m, i < 2, i % 2 ? 1 : -1, g->wheel[i].ground)
```
- `handbrake` is the step's `input->handbrake`, and false from `PC_SEA_CONTROL_STEPS` in the sea, as in
  `step_player` (`tracks_vehicles.c`). The world does not keep it.
- Take the wheel of the largest `slip`, and its ground. `pc_get_tyre_ground` reads the level: never call it
  each step. If `!g->wheel[0].placed` the van is off the ground or was put elsewhere: no tyre sound.
- `rule = &pc_slip_rules[ground]`; `hot = smooth(rule->from, rule->to, slip)`; `pace = smooth(1.5, 10, speed)`.

| `PC_TYRE_*` | Slip loop | Slip gain | Slip pitch | Rolling |
|---|---|---|---|---|
| HARD | `tyre_squeal` | -8 dB | `clamp(.85 + .035 slip, .85, 1.3)` | `tyre_roll` |
| PLANKS | `tyre_squeal` | -12 dB | the same | `tyre_roll` |
| GRAVEL | `tyre_gravel_*` | -8 dB | `mix(.9, 1.15, hot)` | same loop, -18 dB |
| EARTH | `tyre_dirt_*` | -11 dB | `mix(.9, 1.1, hot)` | same loop, -22 dB |
| SAND | `tyre_dirt_*` | -13 dB | `mix(.7, .85, hot)` | same loop, -24 dB |
| GRASS, CROP | `tyre_soft` | -11 dB | `mix(.9, 1.1, hot)` | same loop, -24 dB |
| MUD | `tyre_soft` | -9 dB | `mix(.65, .85, hot)` | same loop, -20 dB |
| ICE | `tyre_roll` | -14 dB | `mix(1.4, 1.6, hot)` | `tyre_roll` |
| WATER | `tyre_splash` | - | `mix(.8, 1.2, pace)` | same loop, -10 dB |
```
slip voice = max(slip gain * (slip > from ? mix(least, 1, hot) : 0), rolling gain * pace)
roll voice = -16 dB * smooth(1.5, 25, speed) on HARD, PLANKS and ICE, else 0; pitch clamp(.6 + speed / 37, .6, 1.5)
```
- On HARD and PLANKS the slip gain is also times `smooth(1.5, 10, speed + slip)`, and the pitch times 0.92
  when braking: locked wheels sound lower than a slide. Ordinary turns stay under 1.2 m/s of slip and are
  silent; the handbrake gives 5 to 8 (`tracks.md`). A full-throttle start gives a short screech by itself.
- When the ground changes the loop, the voice goes to 0 in 30 ms, changes sample, and comes back.
- `tyre_gravel_*` and `tyre_dirt_*`: one of the three each time the wheels come onto that ground, in that same change
  of sample. `_2` the first time of all, then at random, but never the last one used (EARTH and SAND share the
  memory). It stays while the wheels are on that ground: slip and rolling do not change
  it, nor does leaving it for under 0.5 s, or an edge would shuffle them. All three have the same
  loudness, so the gains are the same. The traffic's voice picks its own.
- A van that sails (`w->sails && tracks->wheels[0].wet`) has no tyre sound at all: `wake` plays instead (below).
- **Traffic:** one voice for the louder of `tracks->wheels[1]` and `[2]`, the two vehicles that leave marks
  (`vehicle - 1` is the traffic's index, 0 nobody), rear wheels only, slip loop only.

## Hits
Read `PC_WORLD.hits` in `step_scene`, right after `pc_step_world`. Heard: those with `PC_HIT_CAR` on a side,
and any other within 600 px of the camera. `s` is the largest severity of the sides that are vehicles.
```
s < 0.5 (only a loose body flew): knock_prop alone
light 0.5 <= s < 2.5     medium 2.5 <= s < 7     heavy s >= 7
gain = class level + mix(-6, 0, place of s in its class) dB;  pitch 0.92 to 1.08 at random
never the variant that played last
```
Class levels: light -12, medium -6, heavy 0 dB; the player's hits get up to 5 dB more, fading to none
from 0.5 to 7 m/s. 2.5 m/s is what `damage.c` calls harmless: a light hit
leaves no dent. The other side (`PC_HIT_CLASS`) adds a second one-shot at the same moment, 6 dB under the class:

| Other side | Base | Layer |
|---|---|---|
| CAR, PARKED, TRAFFIC | `crash_<class>` | `glass`, -8 dB, if heavy |
| BUILDING, RAIL, PROP boulder or heavy crate | `crash_<class>`, 4 dB less | `thud_wall`; `glass` if heavy |
| TREE | `crash_<class>`, 6 dB less | `thud_tree` |
| PROP cone or crate | `crash_light`, only from 2.5 m/s | `knock_prop` |

`glass` also plays once when `pc_get_zone_look` of a zone of the player's van first says `PC_WRECKED`.

Against machine-gun repeats, per pair of `PC_HIT_REF` (a table of 16, the oldest reused):
- A pair's first hit sounds at once. Then it is silent for 0.3 s, but for one hit of over twice the severity
  that sounded. It opens again after 0.15 s without hits.
- One new crash at most every 4 steps, and three crash voices: a new one takes the quietest if it is louder.

### Scraping: what the world must add
A steady scrape changes speed by less than `PC_LEAST_HIT` a step, so it is not in `hits`. Measured with
`pc_step_world`, the van leaning along a wall for 600 steps: it touches in 504 to 510 of them, and 7 to 12 are hits.
The contacts are already in `_pc_record_hits` (`world_hits.c`), which drops the weak ones. Keep one:
```c
/* PC_WORLD, after hits: what the player's car touches, however lightly. */
bool touching; /* in the last step */
PC_HIT touch;  /* the contact along which it moves fastest; severity as measured */
```
In the loop, before the `PC_LEAST_HIT` test: if `c->a` or `c->b` is `s->player`, `init_hit` a local hit and
keep it if its speed along the contact is the largest; set `touching = false` where `hit_count = 0`. It costs
nothing that is not done already, and changes no other result.
- `t` = the speed between both sides across `normal` (velocities by `pc_get_world_vehicle`; 0 for what stands).
- `scrape` plays while `touching` and `t > 1`, and 0.15 s more: gain `-10 dB * smooth(1, 10, t)`, pitch
  `clamp(.7 + t / 16, .7, 1.4)`. Not against a cone, a crate or a tree.

## Horns
`PC_CONTROLS.horn`, a new bool, last: **the H key and pressing the left stick**; both are free. It is held, not
toggled: a tap or a long note.

| Kind (`pc/fleet.h`) | Look | File | Pitch |
|---|---|---|---|
| DELIVERY_A, La Bola (the player's) | round van, red and cream | `horn_van_1` | 1.00 |
| DELIVERY_B, La Nonna | 1930s van, green with cream fenders | `horn_van_3`, deep | 1.00 |
| DELIVERY_C, La Caja | small box truck, turquoise | `horn_van_2`, nasal | 1.00 |
| HATCHBACK, FAMILIAR, WAGON | ordinary cars | `horn_car` | 1.04, 1.00, 0.96 |
| SUV, MINIVAN, AMBULANCE | the big ones | `horn_diesel` | 1.03, 1.00, 0.97 |
| a boat that is driven | - | `horn_boat` | 1.00 |

- **A horn is a steady loop.** On the press: set gain, pitch and sample, `pc_play_voice(voice, sample, true)`, which
  must fade in 15 ms. On the release `pc_stop_voice`, which fades out 15 ms. The gain does not pass the 50 ms
  one-pole of the other loops: a horn starts at once. It sounds at least 0.14 s, however short the tap.
- The player's: -3 dB, not placed. It works standing, in the air and in the water, until `PC_WORLD.sunk` stops it.
- `pc_combine_controls` joins it with "or", `pc_map_gamepad` copies `PC_GAMEPAD_STATE.horn` (new, last).
  `keyboard.c` reads `SDL_SCANCODE_H`; `gamepad.c` `SDL_GAMEPAD_BUTTON_LEFT_STICK`, or button 3 of a joystick
  without a mapping. `pc_step_world` ignores it.
- With `-Wextra` every `PC_CONTROLS` and `PC_GAMEPAD_STATE` written by position with all its members needs one more
  value (`{0}` does not): `grep -rnE "PC_(CONTROLS|GAMEPAD_STATE) .*= \{" src tests`. Some 35 lines, all but two in tests.

**The traffic's** is a rule of the sound alone: it reads the world and changes nothing in it, so the same inputs
still give the same traffic. Every 8 steps, for the vehicles within 500 px of the player, one is kept waiting by
him when all of this is true:
```
state is PC_TRAFFIC_DRIVING and still >= 360                                    (3 s)
the player's middle, in its axes, is 0 to (both lengths / 2 + 60 px) ahead and under 14 px to a side
the player goes slower than 1 m/s
route[0] is a lane (< map.lane_count) with _pc_get_lane_lamp not PC_LAMP_RED, or it is a turn
```
- Then one tap of 0.14 s; if he is still there 5 s later, two taps 0.25 s apart; 6 s later one of 0.6 s; then nothing
  from it for 30 s. Each wait is times 0.8 to 1.3 at random, from the mix's own generator. If he moves, it starts again.
- One traffic horn at a time and 3 s between two of them, whoever they are. -4 dB, placed as any traffic sound.
- Vehicles behind it do not join in: the player is not what stops them.

## Sirens
For the emergency events (`docs/plans/pedestrians.md`, 7), in `siren_sound.c`: it reads the world and changes nothing.

| Vehicle on duty | File | Gain |
|---|---|---|
| ambulance (RESPONDER) | `siren_ambulance` | 0 dB |
| fire engine (RESPONDER) | `siren_fire`; `horn_fire` over it | +2 dB; +2 dB |
| police (PURSUER) | `siren_police`; the second car's at pitch 0.96, so that they do not beat as one | 0 dB; -3 dB |

- **When:** from the start of the event until its vehicle is given back. It goes on while it queues; it stops when the
  vehicle is `PC_TRAFFIC_STUCK` or in the sea, and when the police stand behind a stuck fugitive (the beacons stay on).
- **Two voices**, loops as the traffic's engines: two police cars, or the fire engine and its horn. An event begins
  1000 to 1600 px away, where a siren may already be heard: fade it in over 1.5 s, and out over 0.5 s. The fire
  engine's may run down instead: pitch to 0.4 in 2 s as it fades.
- **Distance** from the camera, instead of the traffic's rule, for a siren must warn:
  `(250 / max(250, px))^0.7 * smooth(1700, 1100, px)`; the horn too. Placed as any traffic sound, which costs 3 dB.
- **Pitch** by its approach, `1 + closing speed / 340` (m/s), held in 0.9 to 1.1: it falls as it passes. Optional.
- **The air horn** is a horn (15 ms in and out, no one-pole): two blasts of 0.35 s, 0.25 s apart, when it asks for a
  junction or something stands in its way, and one of 1.2 s if it still does 4 s later. Never within 4 s of the last.

Measured from the files, with these gains, as the best third of an octave over the player's engine, at rest and
pulling: at 250 px 20 to 22 and 14 to 17 dB, at 800 px 13 to 15 and 7 to 10, at 1300 px 7 to 10 and 2 to 4. Near, a
siren's level is 5 to 7 dB over the engine at rest, and 2 to 4 dB over it at full throttle. Expected, not heard: that
this warns without tiring.

## Falls and landings
Only the player's car falls. `_pc_step_fall` reports nothing, but `car_vz` tells it, so the world needs no change.
Kept by the sound: `aloft`, `vz` (the last step's `car_vz`) and `low`, steps since it was last airborne.
```
if _pc_is_airborne(w): aloft = true, low = 0
jump = (w->car_vz - vz) / 9                                                     (m/s)
if aloft and jump > 1: it lands, at `jump` m/s;  aloft = _pc_is_airborne(w)
else if aloft and not airborne and ++low > 30: aloft = false                    (came down gently)
vz = w->car_vz;   after w->sunk: aloft = false, vz = 0
```
- `_pc_is_airborne` ends 2 px over the ground, some steps **before** it touches: do not take its end for the landing.
  Measured with `pc_step_world` on a square island: off a sea wall the count of the sea starts 4 steps before the
  landing, which comes at 8.8 m/s; off the wall above a beach it is 7 to 8 m/s; a fast climb off a ramp lands at
  6.6; down a ramp, slow or fast, nothing lands.
- The terrain under its middle says what it falls on:

| Under it | Sound | Gain |
|---|---|---|
| SEA, WATER | `fall_water_heavy` from 5 m/s, else `fall_water_light` | `mix(-8, -2, smooth(1, 9, jump))` dB |
| SAND | `fall_sand` | `mix(-16, -4, smooth(1, 9, jump))` dB |
| anything else | `fall_ground` | the same |

- A jump of over 6 m/s on hard ground also plays `crash_light` at -14 dB: the body shakes.
- **Into the water without a fall**: `fall_water_light`, at `mix(-14, -5, smooth(1, 12, speed))` dB, in the step
  in which the tracks throw their splash: in `step_shore`, or when `tracks->sinking[0].count` leaves 0. From 14 m/s
  it is the heavy one, 3 dB lower. Not while `aloft`: the sea counts from 2 px over it, and the landing follows.
- One sound of water every 0.5 s, the first. For the traffic only the plunge (`sinking[1 + i].count` leaves 0):
  `fall_water_light`, -8 dB, placed. All of these use the crash voices; the player's come before others' crashes.

## On and in the water
One voice for `wake` and `sink_bubbles`: what sails does not sink. It changes sample as the tyres do. `v` is
the speed in m/s, forward and aside, `p` = `pc_get_sink_progress(&tracks->sinking[0])`.

| When | Sample | Gain | Pitch |
|---|---|---|---|
| `w->sails && tracks->wheels[0].wet` | `wake` | `mix(-18, -6, smooth(.8, 8, v)) dB * smooth(.3, 1.5, v)`, and at least -22 dB with the throttle over 0.1 | `mix(.85, 1.2, smooth(1, 15, v))` |
| `sinking[0].count > 0` | `sink_bubbles` | `-9 dB * smooth(.08, .35, p) * (1 - smooth(.85, 1, p))` | `mix(1.05, .85, p)` |

- In a hard turn `wake` is up to 2 dB louder: `2 smooth(.35, 1, |turn|)`, `turn` as in `wake.c`.
- The engine keeps its rules: it sails on it, and drowns with `sea_steps`. Driving out in time, the count falls
  six times as fast as it rose, and the bubbles with it. `sunk` puts both at 0.
- A boat that is driven has `wake` by the same row, with its own `v`.

**Sea and shore** are heard from where the camera looks, not placed, always playing. Every 8 steps, from
`w->view.position`, take `s`, the px inland of the waterline: `PC_COAST.shore` of the four corners that
`pc_get_bare_cell` gives, mixed by the place in the cell (it is cut at +-260). Not `pc_get_level_spot`, which is dear,
nor `pc_get_height_cell`, for which a pier is land.
```
sea_shore = -17 dB * (1 - smooth(60, 250, s))   if s > 0,  -17 dB * (1 - smooth(60, 220, -s)) else
sea_open  = -20 dB * (1 - smooth(-160, 140, s))
```
- With no beach there (`PC_COAST.beach` under 12) the shore is a sea wall: 3 dB less, pitch 0.9.
- Both through a 0.5 s one-pole, for the camera jumps after sinking. With `heights.drop` 0 there is no sea: both at 0.
- They are far under the engine: at rest beside the water the idle is at -9 dB. They should be noticed when it stops.

## Deliveries
For `docs/plans/gameplay.md`; `seat_sound.c` and `pizza_sound.c`. One-shots, not placed (they are the player's), pitch 1 but
where it is said. They read the world and change nothing in it: `loaded`, `dropped`, `lost` and `late` of
`PC_WORLD.delivery` are set for one step, and `walker.seat` tells the doors and the engine. The doors have a voice of their own.
With a door that moves (`walker.doors`), they are heard as `walker.door` leaves and reaches closed, and the engine
starts as the door begins to close.

| When | File | Gain | Loudest 0.4 s |
|---|---|---|---|
| a door opens (getting in or out) | `door_open` | -5 dB | -30 |
| it closes | `door_close` | -6 dB | -29 |
| the player is in, the door closed: the start of `START_SECONDS` | `engine_start_<a..d>` by kind | -9 dB; `_d` -10 | -26 |
| he begins to get out | `engine_stop_<a..d>` | -12 dB; `_d` -13 | -33 |
| the pizzas come aboard (`loaded`) | `pizza_load`, once, however many | -6 dB | -25 |
| an order is paid (`dropped`) | `pizza_deliver_*`, never the last one | -6 dB | -25 |
| pizzas lost in a crash, or a knock on foot (`lost`) | `pizza_lost_*`, 0.25 s after the crash, once, however many | -5 dB | -25 |
| all lost in the sea | `pizza_lost_sea`, 1 s after the plunge's splash | -12 dB | -24 |
| an order runs out of time (`late`) | `pizza_late` | -10 dB | -24 |

"Loudest 0.4 s" is the momentary loudness in LUFS with that gain, measured; the idle is at -29 and the engine at
full load at -26. Over 700 Hz, where the engine has little, loading, delivering and being late are 8 to 12 dB over
it at full load, and a pizza lost in a crash 3 to 6 dB. The boxes in the sea are level with the bubbles there.
- **The start and the loops:** the first burn comes at `burn` = 0.56, 0.72, 0.62, 0.44 s for a, b, c, d. Until then
  the seven loops are at 0. From `burn + 0.30` to `burn + 0.74` the file fades out by itself and the loops come in,
  times `sqrt(smooth(burn + 0.30, burn + 0.74, t))`, with
  `rpm = 850 + (top - 850) exp(-(t - burn - 0.16) / fall)`, `top` 1650, 1450, 1700, 1800 and `fall` 0.22, 0.26, 0.22,
  0.24. If the throttle is pressed at 1.0 s the model above takes over from that rpm; the ramp goes on.
- **The stop:** the loops go to 0 in 60 ms, without the 50 ms one-pole, as the file starts with burns of its own.
- The files of a, b and c are made at the vans' trims (1.00, 0.94, 1.06), so play them at pitch 1. `_d` is of the
  `car` family; the sedan's idle is then the van's seven loops, as there is no other set.
- `door_open` and `door_close` have no variants: pitch 0.96 to 1.04 at random.
- Until the doors are animated (no steps to get in or out), in seconds from the change of seat: getting out,
  the stop at 0, `door_open` at 0.5, `door_close` at 1.1; getting in, `door_open` at 0, `door_close` at 0.2 and
  the start at 0.4, so that the first burn comes about as the van answers.
- With both a loss and an expiry in a step, only the loss. A tow, which loses all, has no sound: the view is cut.
- **Voices:** two more, one for the engine and the doors and one for the pizzas, so that a crash does not take
  them; a new sound in either replaces the last. The stop must not be cut: the door that opens waits 0.5 s for it.
- `PC_SOUND` gets the 17 names after the last one, and `test_vehicle_sound` counts 77 files in place of 60.

## Mixing
29 voices, created once at load:

| Voices | Use | Placed |
|---|---|---|
| 7 + 1 | the player's engine and `engine_rattle` | no |
| 2 + 1 | the player's tyres (roll, slip) and `scrape` | no |
| 3 | crashes, falls, splashes; a layer takes a voice too | at `PC_HIT.point`; the player's own no |
| 1 | `wake` or `sink_bubbles` | no |
| 2 | `sea_open`, `sea_shore` | no |
| 1 + 1 | horns: the player's, the traffic's | no, yes |
| 4 + 1 | engines of the 4 nearest traffic vehicles within 700 px, and the traffic's tyres | yes |
| 2 | sirens of the vehicles on duty; the second also the fire engine's air horn | yes |
| 1 | the boulder's hum, as today | yes |
| 1 + 1 | the engine's start, stop and the doors; the pizzas | no |

- **Priority:** the player's loops are never taken. Crashes: his before others', then the louder. Traffic
  engines: the nearest, chosen every 8 steps; a vehicle keeps its voice until another is 60 px nearer, and a
  voice changes hands through 0 (40 ms down, 40 ms up).
- **Ducking:** a heavy crash of the player, or a fall into the water from 5 m/s, lowers his engine
  and tyres by 4 dB, back in 0.4 s.
- **Master:** 0 dB. The demo, played at 0 dB without its limit, peaks at 0.25 before the heavy crash and 0.78
  in it (measured). The demo that was chosen is 3 dB louder, with a soft limit above 0.65.
- **Place:** the mixer pans by the angle around the listener and ignores height, so a car under the camera
  would jump between the ears. Do not give it the real place: with `p` from `pc_get_listener_position` at
  80 px a unit, set the position to `(p.x, 0, -4)` divided by its length, and put the distance in the gain:
  `1 / max(1, length of p) * smooth(700, 500, px)`. The player's own crashes are not placed and do not fade.
- **Clicks:** every loop's gain passes a 50 ms one-pole; one-shots start at their gain. A voice
  reaches a new gain over 5 ms (`voice.c`). Loops start once at
  load, at gain 0, and are not stopped while the scene runs; only the horns start and stop.
- **When:** the model and the hits run in `step_scene`; the numbers go to the voices once a frame, at the top
  of `_pc_draw_drive_scene` (`draw_world.c`).
- **Mute** is still `pc_set_audio_muted`; the model runs on. **No device:** everything is NULL and every call
  does nothing. A missing file is a NULL sample: that sound alone is absent.

## Code
`pc/audio.h` gets two functions, both accepting NULL (`src/hardware/voice.c`):
```c
void pc_set_voice_pitch(PC_VOICE *voice, float ratio); /* 1 is unchanged; clamped to 0.25 to 4 */
bool pc_is_voice_playing(const PC_VOICE *voice);       /* false for NULL */
```
They wrap `MIX_SetTrackFrequencyRatio` and `MIX_TrackPlaying`. `pc_stop_voice` fades 15 ms inside
(`MIX_StopTrack` takes the fade in frames: `MIX_TrackMSToFrames`), and `pc_play_voice` fades a loop in over 15 ms
(`MIX_PROP_PLAY_FADE_IN_MILLISECONDS_NUMBER`), never a one-shot: its start is what one hears of it.

`include/pc/vehicle_sound.h` (new, no SDL): `PC_ENGINE_SOUND`, the engine's state; `PC_SOUND_SLOT {int
sample; float gain, pitch; bool placed; PC_VEC2 at;}`; `PC_SOUND_MIX`, with the 21 loop slots, a queue of 8
one-shots, the table of pairs and its random state. It lives in `PC_DRIVE_SCENE` beside `smoke` and `tracks`,
not in `PC_WORLD`: sound is a picture of the world.

| File | Target | Does |
|---|---|---|
| `src/game/engine_sound.c` | `pc_game` | speed, gears, load, misfires, the loops' gains |
| `src/game/tyre_sound.c` | `pc_game` | the table of grounds, slip and rolling |
| `src/game/crash_sound.c` | `pc_game` | classes, layers, pairs, limits, scraping |
| `src/game/horn_sound.c` | `pc_game` | which horn, the shortest tap, when the traffic uses it |
| `src/game/water_sound.c` | `pc_game` | landings, splashes, wake, bubbles, sea and shore |
| `src/game/sound_mix.c` | `pc_game` | who gets a voice, smoothing, ducking, distance |
| `src/game/drive_scene_sound.c` | `pc_demo` | loads samples and voices, sends the mix to them, unloads |

Also in `pc_game`, split from those for their length: `traffic_sound.c` (the traffic's engines), `tyre_voice.c`
(the table of grounds and the variants), `scrape_sound.c`, `sea_sound.c` (wake, bubbles, sea and shore),
`sound_pairs.c`, `sound_shots.c` (variants and crash voices) and `sound_table.c` (names, lengths, horns).

Where the rules above left something open: shallows and then the deep are one entry into the water; a heavy hit
is loudest from 14 m/s; `knock_prop` below 0.5 m/s plays at -18 dB.

Only `drive_scene_sound.c` includes `pc/audio.h`. The numbers to tune are at the top of each file. In `step_scene` the order
is `pc_step_world`, `pc_step_tracks`, then the sound. A device reset loads again in the middle of a scene:
load must start the loops, as it does the boulder's.

**Tests:** `tests/test_vehicle_sound.c`, with `pc_game`, needs no device:
- at rest the idle is 0.71 and the rest 0; rpm stays in 700 to 5400; the player's loaded pitches in 0.75 to
  1.40 (times trim and damage); `(idle / 0.71)^2 + (low^2 + mid^2 + high^2 + top^2) / on^2` is 1 within 1%;
- a full-throttle run takes gears 1 to 4 in order, never two changes in 0.35 s; no gain moves over 20% of full
  scale in a step; the same drive twice gives the same mix;
- a dead engine still sounds, `PC_TRAFFIC_STUCK` does not, `sunk` resets;
- on each ground, slip under `from` is silent and over it is not;
- a pair that hits six steps running is one sound; classes change at 2.5 and 7; 128 hits in a step give one
  sound in 4 steps; at most 4 traffic engines, the nearest;
- a tap of one step sounds 0.14 s; each kind has its horn; a vehicle behind a standing player waits 3 s, taps, then
  repeats twice at most; at a red light, or with the player gone, none does; never two at once; the traffic is the
  same with the sound's step and without it;
- off a wall into the sea: one heavy splash and no light one, and then bubbles until `sunk`; off a wall onto sand,
  `fall_sand`; gently down a ramp, nothing; driving into the sea, one light splash;
- a van that sails has `wake` and no tyres; far inland the sea and the shore are at 0, and always so without `sea`;
- a van leaning along a wall is `touching` in most steps and scrapes; standing against it, it does not.

`test_scene` already runs the demo without audio. When it is done, correct the lines that say that there are no
sound files in `CLAUDE.md` and that the hum is the only sound in `README.md`.

## Making the files again
`art/audio/make_sounds.sh` needs gcc, ffmpeg with libvorbis and a configured build (for SDL_mixer's
`stb_vorbis.h`). It works in `build-sounds/`, checks every file as decoded, writes `report.txt` and `demo.wav`,
and copies to `assets/sounds/` only if every check passes. It takes two or three minutes.

| In `art/audio/` | |
|---|---|
| `character.h` | the character: how far each model is from a real thing. Tune this first |
| `engine.c` | a four-stroke engine: burns, pipes, muffler, intake, valves, block. Table of the families |
| `tyres.c` | stick-slip squeal; stones, clods, bubbles; rolling, scrape and rattle |
| `noise.h` | what those are made of: contacts, handfuls of them, bubbles, swells, the wheel arch |
| `crash.c` | blows on sheet metal, torn noise, thud, falling pieces, glass, wood, landings. Table of the blows |
| `water.c` | sea, shore, wake, bubbles, and what falls into the water |
| `siren.c` | one note that goes up and down, by turns or with the drum's speed. Table of the sirens |
| `engines.h` | the table of the families, for `engine.c` and `start.c` |
| `start.c` | an engine that starts or stops: a crank whose speed changes, the starter's whine. Table of the four |
| `delivery.c` | boxes, coins, bells, latches and doors, and the events made of them |
| `horn.c` | two notes at once, each a buzz coloured by its trumpet. Table of the horns |
| `synth.h` | filters, pipes, ringing modes, slow curves, levels, WAV |
| `check.c` | the measures and their limits |
| `demo.c` | a drive of 20.5 s mixed by the rules above, to listen without the game |

- **Loops are rings:** events, noise and slow curves repeat with the loop, and the filters go round it several
  times, so the end leads into the start. The coding still leaves a small step there, different for each start
  of the ring: the script tries up to eight and keeps the best.
- **32 kHz** because SDL's resampler does not filter when a sound is played faster (read, not tested): the
  content ends at 14.4 kHz, so nothing folds back up to a pitch of 1.65.
- **Between paper and under water** (`check grain`, for the ground's loops, `scrape`, the water, the sea and the shore): the user refused a first set
  as dry paper and a second one as under water, so each measure has two limits. The level over 2.5 kHz in the
  quietest fifth of the 10 ms pieces is 17 to 32 dB under the whole; clicks under 5 ms over 2 kHz are 6 to 21 dB
  under what rings from 150 to 900 Hz; and 1.5 to 18% of the energy is over 2 kHz.
- `tyres <file> gravel|dirt <s> A|B|C` makes the three steps, `_1` to `_3`. The user approved them all: he heard
  them and the present grass, rolling, scrape and water in one recording, with the engine and alone.
- The horns: both notes within 1% of the table, a level within 3 dB, 12 to 75% of the energy over 1 kHz. The sea and
  the shore: no repeat of the level inside the loop. The script fails over 1150 kB.
- The sirens: their lowest and highest notes within 4% of the table, and at most 20% of the energy from 2 to 5 kHz.
- **Checks** (all pass, on the decoded OGG): peak, clipping, DC, loudness, the join against the 99.9% worst
  place of the same loop, firing frequency within 2%, repeats in the level, tone of the squeal, onset and decay
  of the crashes, ringing like a bell, energy above 150 Hz for small speakers, difference between variants, and
  no sample lost by the coding. Limits are judgements: there was no recording to compare with.
- Two runs give the same bytes with the same gcc and ffmpeg. Other versions may not: listen again then.
- ffmpeg's `showspectrumpic` draws frequencies too high (1000 Hz near 1300): read them from `check`.

## Risks
1. **Not yet heard in the game**, only in the demo, which has the van, the asphalt, one light crash and one heavy
   one. It has no medium crash, traffic, loose ground, scrape, rattle, tree or prop: hear those first. Expected weakest: `scrape`, and ice, which borrows `tyre_roll`.
2. **Steps in the gain:** no ramp was seen in SDL_mixer's mixing, so at 30 fps a gain moves every 33 ms. If it
   is heard on the CPU renderer, send the values each step.
3. **Web:** what 25 resampled tracks cost there was not measured. Too much: 2 traffic engines and 2 crashes, and
   stop the van's loops that are at 0.
4. **Bouncing off a coast wall from below** (`put_back` in `world_fall.c`) is silent: no contact is reported. If missed,
   the world must say so, as with `touch`.
5. Joining was tested with the mixer's decoder and the demo's own mixing, not with SDL_mixer running.
6. **The horns, the falls and the water** were heard by the user alone and in a mix made by a script, not in the game.
   Their levels and distances are expected, not tried. 1150 kB leaves some 44 kB for more.
7. **The sirens and the air horn** were heard by nobody when they were made, and their events are not written yet.
8. **The deliveries' sounds** were heard by nobody when they were made. Their gains come from measures, and the join of
   the start and the idle was tried in a mix made by a script, not in the game.
