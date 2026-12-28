# Tyre tracks, wakes and sinking

What tyres leave on each ground, what a boat does to the water, and what is seen when a vehicle goes
down. Only a picture: it reads the world after each step and changes nothing in it. The art is final:
`assets/sprites/tracks.png` and `spray.png`, made by `art/render_effects.py` and described in
`DESIGN.md`, "Tracks and wakes". The rules below were run in a prototype against drives recorded from
`pc_drive_vehicle_on` with the demo's handling. "Measured" says how under "Cost".

World px, y down, 9 px = 1 m. Speeds in m/s unless said. `smooth(a, b, x)` is the smoothstep, 0 up to
a and 1 from b (it may run downwards); `mix(a, b, t)` is linear; `rnd` is -1 to 1.

## Technique
**Two kinds of thing, both in fixed rings of the scene, drawn over the ground each frame, by the same
code on both renderers:**

1. **Pieces of strip** (tracks, bow waves): a quad between two points, with its own width and alpha at
   each end, in `tracks.png`. Drawn with `pc_draw_geometry`. Two pieces that follow each other share
   the corners of their joint, so there is no seam and no overlap.
2. **Puffs** (what flies, foam, rings, bubbles): as the smoke's, place, size and column are functions
   of age. Drawn upright from `spray.png` with `pc_draw_upright_part`.

Measured on the software renderer, best of 3 runs, us each:

| | zoom 1.0 | 1.6 | 3.2 |
|---|---|---|---|
| **turned quad, 16 x 5 px** | 7.5 | 18 | 51 |
| the same with a vertex alpha | 5 to 8 | 11 to 17 | 55 |
| upright copy of a cell turned beforehand | 4.2 | 6.4 | 21 |
| one such cell for both wheels of an axle | 5.5 | 17 | 58 |
| puff, 16 px | 3.0 | 5.8 | 17 |
| puff, 40 px | 6.9 | 17 | 81 |
| stamp of 26 x 26 texels in a chunk's texture | 5, once | | |
| a whole chunk written again | 47 | | |

- **Turned quads win** although cells turned beforehand cost about half: those need some 8 MB made at
  load, jump between headings as the camera turns, and cannot join in a curve.
- **A vertex alpha costs nothing more** on a turned quad: SDL blends any transparent triangle with its
  slow, modulated loop. "The CPU cannot fade or tint" is true of upright copies only. So tracks fade by
  vertex alpha, puffs by atlas column, and a sinking vehicle is tinted by its vertices.
- **Stamping into the ground's textures** is free afterwards, but it cannot fade without a second copy
  of 81 chunks (85 MB), is lost when a chunk is dropped or still shows the overview, needs the
  neighbour's border too, and cannot touch the shared sea. Not used.

## Tuning
| | Value |
|---|---|
| `PIECE`, length of a piece of track | 12 px (a column of the atlas) |
| `WAVE_PIECE`, of a bow wave | 14 px |
| `PC_MAX_MARKS`, `PC_MAX_WAVES`, `PC_MAX_SPRAY` (rings) | 1024, 192, 256 |
| drawn at most on the CPU renderer | 48, 40, 96; half of each where a px is over 2 screen px |
| drawn at most on the GPU renderer | the whole ring |
| `WET_FOR`, `DIRTY_FOR` (road that a tyre marks) | 270 px, 180 px |
| `PC_SINK_STEPS` | **360** (3 s; it was 180), decided |
| steps in the sea after which the controls are ignored | **60**, decided |

**Limits.** Go through a ring from its newest entry back, count only what is alive and in sight, and stop
at the limit. Both layers of puffs share one limit. The last quarter of a limit that is full fades out:
pieces by their vertex alpha, puffs by showing an older column. A ring that is full does the same with
its oldest entries, so nothing vanishes at once.

Measured without limits, the most in sight: one van, 123 pieces and 37 puffs; a boat at 12 m/s, 39 waves
and 55 puffs; turning hard, 34 and 64; a sinking van, 34 pieces and 45 puffs. Four lines at 9 m/s lay 27
pieces a second, so after some 38 s of sliding without a pause the ring ends tracks before their life.

## Data (`include/pc/tracks.h`, `pc_game`, no SDL)
```c
typedef struct PC_MARK {      /* a piece of track */
    PC_VEC2 at[2], side[2];   /* its ends, and a unit vector across at each */
    float width[2], strength[2]; /* px drawn, 0 to 1 */
    uint32_t born;            /* the step */
    float life;               /* s; 0: none */
    uint8_t row, column;      /* of tracks.png; column 0 to 3 */
} PC_MARK;
typedef struct PC_WAVE_POINT { PC_VEC2 at, velocity; uint32_t born; float strength; } PC_WAVE_POINT;
typedef struct PC_WAVE { PC_WAVE_POINT ends[2]; float from, to, life; int8_t side; uint8_t row, column, boat; } PC_WAVE;
typedef struct PC_SPRAY_PUFF {
    PC_VEC2 at, velocity;     /* px, px/s, at birth */
    float from, to, life, drag, shown, angle; /* shown: how old it looks at birth, 0 to 1 */
    uint32_t born;
    uint8_t row, boat; bool over; /* boat: whose, 0 none; over the vehicles */
} PC_SPRAY_PUFF;
```
Each vehicle that leaves tracks keeps a `PC_WHEELS`: per wheel the open mark (index or -1), its last
place, the px since its last piece, the ground under it, `wet` and `dirty` px left; and the counters of
the spray. Each boat keeps a `PC_WAKE`: the last wave point of each side, px since, counters. All of it
lives in `PC_DRIVE_SCENE`, beside `smoke`, with a random generator as the smoke's: the same drive gives
the same picture. Ages come from the step, so nothing is aged in a loop.

- **Puff:** `t = (step - born - (1 - alpha)) / 120`; none if `t < 0` or `t >= life`. Place
  `at + velocity * (1 - exp(-drag t)) / drag`, drag 5 unless said. `u = shown + (1 - shown) t / life`;
  size `mix(from, to, 1 - (1 - u)^2)`; column `min((int)(u * 12), 11)`.
- **Mark:** alpha at an end = `strength * (1 - smooth(.45, 1, t / life))`, times the fade of the ring's
  or the limit's end. The cell is 8 px wide at width 1.
- **Wave:** each end drifts by `velocity * (1 - exp(-.45 t)) / .45` with its own t, has width
  `mix(from, to, t / life)` and alpha `strength * smooth(1, .35, t / life) * smooth(0, .08, t)`. It ends
  when its newer end reaches `life`. The top of the cell (v = 0) is the crest: put it outside.

## A. Tyres
### Slip
After `pc_step_world`, per wheel: `ax` = 1.2 (front) or -1.4, `ay` = -0.75 or 0.75 m, place as in
`ground.h`. With f, r the car's velocity in m/s (`velocity * ppu / pixels_per_meter`), w its yaw rate
and d the wheel's angle (rear: 0):
```
px = f - w ay;  py = r + w ax;  along = px cos d + py sin d;  across = -px sin d + py cos d
braking = throttle * f < 0 and |f| > .5
slide = along * smooth(.75, 1, 11000 |throttle| / (11772 grip))   if braking
      = along                                                     rear, with the handbrake
      = -sign(throttle) 4 |throttle| / grip * clamp(1 - |f| / 5) rear, |throttle| > .3, neither of those
slip  = hypot(slide, across), across only above 1 m/s
```
11000 is `brake_force`, 11772 the weight in N times `friction`: take both from `PC_HANDLING`. `grip` is
the terrain's. The world keeps the throttle but not the handbrake: `step_scene` passes its `input`.
Seen in the recorded drives: ordinary turns stay under 1.2 m/s of slip, full braking on asphalt gives
about .83 of the speed, handbrake slides give 5 to 8. A start at full throttle leaves a short chirp of
rubber on asphalt; cruising and gentle throttle leave none.

### What it leaves
| Ground | Rolling: row, strength, width, life | Slipping: the same | from, to | least |
|---|---|---|---|---|
| hard: asphalt, paving, concrete, quay, runway, lot | none (wet or dirty, below) | rubber 1, 1.1, 40 s | 1.5, 6 | .35 |
| planks | none | rubber .4, .9, 10 s | 2, 7 | .15 |
| sand, bunker | sand .8, 1, 30 s | sand_deep 1, 1.25, 45 s | 1, 4 | .7 |
| grass, meadow, fairway, green | grass .75, 1, 15 s | torn 1, 1.2, 40 s | 1.2, 4 | .6 |
| crop, wheat | grass 1, 1.3, 30 s | torn 1, 1.3, 40 s | 1.2, 4 | .6 |
| dirt | dirt .6, 1, 25 s | dirt 1, 1.3, 40 s | 1.2, 5 | .7 |
| mud | mud .9, 1.1, 40 s | mud 1, 1.45, 60 s | 1, 4 | .9 |
| gravel | gravel .6, 1, 20 s | gravel 1, 1.35, 40 s | 1.2, 4 | .7 |
| ice | ice .45, .8, 20 s | ice 1, 1.1, 40 s | .6, 3 | .6 |
| water, shallows, sea | none | none | 1.5, 6 | - |

- **Slipping** from `slip > from`, with `hot = smooth(from, to, slip)`: strength times
  `mix(least, 1, hot)`, width times `mix(.8, 1, hot)`. So more slip is wider and darker.
- **Two lines or four:** the rear wheels always. A front wheel only when it slips past `from`, or
  |wheel angle| > 4 degrees, or the rear axle moves sideways over 0.5 m/s: otherwise its line is the
  rear one's. Straight gives two, a turn four that part, a slide four crossing ones, and a reverse
  goes over the same two and parts at the first steering.
- **Ground:** `pc_get_level_spot` at the wheel, once every 12 px that it moves (4.3 us measured on the
  shipped level), not the tile grid, which knows no planks nor crops. `terrain` gives the row, except
  `surface` planks, crop and wheat. It is never called per step.
- **Laying:** a piece begins when a wheel without one has something to leave. Its second end follows
  the wheel each step (place, side, strength, width) and is closed at 12 px; the next one begins at the
  same corners if it is of the same row. A new row begins at 40% of its strength, and with nothing to
  follow the last end gets strength 0. A column more for each piece, so that the tread goes on.
- **Jumps:** a wheel that moved over 20 px in a step was put there: drop its open piece.
- **Wet:** in water a tyre has `wet = 270`, less each px it rolls out of it. On hard ground without
  slip: row wet, strength `.9 sqrt(wet / 270)`, 6 s. **Dirty:** 180 from mud, and from dirt when wet;
  water washes it off; row dirty, strength `sqrt(dirty / 180)`, 20 s. Wet goes first.

### What flies
From the wheel that slips most; the sides take turns. A counter grows by
`(rolling smooth(1.5, 10, speed) + slipping * heat) / 120` and gives a puff at each whole number;
`heat = smooth(from, to, slip)` of the rear axle.

| Ground | Row | A second rolling, slipping | px from, to | life |
|---|---|---|---|---|
| hard | smoke, heat from 3 to 8 m/s | 0, 22 | 8, 26 | .9 s |
| sand | sand | 10, 40 | 8, 20 | .45 |
| grass; crop | grass | 0, 28; 5, 28 | 8, 20 | .5 |
| dirt | earth, and dust | 0, 26, and 9, 16 | 8, 20, and 9, 28 | .5, and 1 |
| mud | earth | 6, 32 | 8, 22 | .5 |
| gravel | stones | 4, 30 | 7, 20 | .45 |
| ice | powder | 0, 26 | 8, 20 | .55 |
| water | splash, at a front or a rear wheel | 16, 24 | 8, 22 | .5 |
| planks | none | | | |

- With `strong = max(heat, .7 pace)`, pace being the smooth above: size at birth times
  `mix(.8, 1.1, strong)`, at the end `mix(.65, 1.15, strong)`; life `* (1 + .15 rnd)`.
- **Velocity** = 0.45 of the rear contact patches' mean velocity over the ground
  (`slide` forwards, `across` sideways, in px/s), plus 8 px/s outwards (water: 12 + 4 v), plus 14 rnd
  each way. So wheel spin throws backwards, locked wheels forwards, and a slide to its outside.
- **In water** also: under 1.5 m/s a ring every 70 steps at the middle (22 to 52 px, 1.8 s); faster, a
  froth every 16 steps 13 px behind it (12 to 20 px, .9 s).

### Traffic
The player's vehicle gets all of it. Of the traffic, only the two nearest in sight whose state is not
`PC_TRAFFIC_DRIVING` (hit, pushed, coming back): rear wheels only, slipping rows only, no spray. Normal traffic brakes gently and stays on roads, so it would leave nothing. Same for both
renderers. Parked vehicles: none.

## B. Boats
Everything is in terms of a hull: `stem`, `stern`, `propeller` along x, `beam`, and the shoulder, where
the hull is widest. From the boats' outlines (px, all on the waterline):

| | stem | stern | propeller | shoulder | beam |
|---|---|---|---|---|---|
| boat_speed | 19.3 | -17.6 | -21 | -2, 7.7 | 15.8 |
| boat_pizza | 19.3 | -18 | -21 | -2, 8.3 | 16.8 |
| boat_fishing | 19.3 | -20.7 | -18 | -1, 8.5 | 17 |
| boat_launch | 19.3 | -21.6 | -17 | -1, 7.4 | 14.8 |
| boat_sail (no churn) | 19.1 | -21.2 | none | -1, 7.3 | 14.6 |
| boat_ski | 13.1 | -14.4 | -15 | -1, 4.5 | 9.2 |
| a delivery van, under the water power-up | 20.5 | -20.5 | -23 | 14, 8 | 16 |

Ships stand still: only the standing ripples.

`v` = |forward| in m/s, `planing = smooth(5, 9, v)`, `turn = clamp(w v / 6, -1, 1)` (right is positive),
`lasts` = 1 in the open sea, .7 in shallows, .6 in a lake. A lake is `surface == PC_SURFACE_WATER`,
shallows the other spots of `PC_TERRAIN_WATER`.

1. **Standing (v < 1.2):** the hull's outline spreads: two outlines half a turn apart,
   `t = fract(step / 312 + 0.37 number + 0 or .5)`, moved out by `1 + 8 t` px along the waterline's
   normals, in pieces of row ripple 5 px wide, alpha
   `1.1 sin(pi min(1.6 t, .5 + t / 2)) (1 - t)`. No memory: any moored boat may have it. 11 points a hull
   are enough. On the CPU renderer the two nearest boats only, on the GPU all in sight.
2. **Idling (v <= .8, |throttle| > .1):** a churn of 6 to 14 px, 1.1 s, every 28 steps, pushed 14 px/s
   away from the propeller.
3. **Bow waves (v > 1.2, going forward):** a point a side every 14 px. It starts at
   x `mix(stem - 2, shoulder x, planing)`, y `side * mix(1.5, shoulder y, planing)` (a van's blunt nose: 5, not 1.5), and drifts
   outwards at `min(.36 v, 2.3)` m/s, carried forward at .12 v. That alone makes the V: 20 degrees a side
   when slow, narrower when planing, as the real one. Strength
   `clamp((v - .8) / 3, .25, 1) * clamp(outer, .35, 1.2)`, .85 of it in shallows, with
   `outer = 1 - .55 turn side`: the outside of a turn is high, the inside low. Width from
   `3 + 3 planing` to `mix(7, 11, planing) * clamp(outer, .7, 1.3)`; life
   `lasts * mix(1.5, 2.6, smooth(1, 8, v))`. Row ripple under 3.2 m/s (in lakes under 6), then foam.
4. **The propeller's wake (v > .8):** a churn (its two rows in turn) every `mix(6, 8, planing)` px, with
   `s = smooth(.8, 6, v)`: from `beam mix(.5, .95, s)` to `beam mix(.9, 2.1, s) (1 + .25 |turn|)`,
   life `lasts * mix(1, 3.6, s)`, drag 2, shown .1, pushed 8 px/s back. Sizes vary by 15% and 12%. It
   widens and breaks into a net of foam by itself. In shallows every second one brings a silt, .8 to 1.9
   beams, 2.2 s. From 3.5 m/s each also brings a froth at the hull's side, 5 to 11 px, .55 s.
5. **Spray:** `22 planing` splashes a second at the shoulders, in turn, 6 to 13 px, .45 s, out at
   26 + 2 v px/s and carried at .45 v. With |turn| > .35, `18 |turn| smooth(3, 7, v)` a second more, most
   at the stern's outer corner, 6 to 17 px: the stern skids.
6. **Reverse:** no bow waves; the churn stays, and boats slow down in it.

**Ashore and piers:** piers and bridges are painted in the ground, so nothing can go under them. An
eighth of the waves and of the foam puffs (churn to silt) looks each step at the terrain of `PC_WORLD` at
its middle and at one of the four points `(+-.3, +-.3)` of its size, in turn. If that is not water or
sea, a puff skips to the last quarter of its life, once,
and a wave ends .25 s later. **Vehicles' middles on a bridge are not in the
water**, so a wheel never splashes there.

**How many:** on the CPU renderer one full wake, the player's boat or else the nearest that moves, and bow
waves only for the next one; the others none. On the GPU full wakes for the player and the two nearest,
none for boats farther away. The rings are filled alike on both, for the player and the two
nearest; the renderer only chooses what it draws, by its limits of puffs and waves (no boat's number is kept). The
standing ripples do not use the rings.

### The van that sails: the water power-up
While the power-up is active a delivery van (`PC_FLEET_DELIVERY_A`, `_B`, `_C`) whose middle is over water or
sea sails. **It looks just as on land**: no floats, no motor, no picture of its own, the same size. It is a
boat to the rules B, with the hull above, and counts as the player's boat; it leaves no tracks nor wheel
spray, and never sinks. One outline does for the three vans, a px or less off each picture:
```
-20.8,-5  -18.8,-7.7  -10,-8.1  0,-8  9,-8  15.5,-7.5  19,-5.3  20.9,-1.9
20.9,1.9  19,5.3  15.5,7.5  9,8  0,8  -10,8.1  -18.8,7.7  -20.8,5
```
- **The wake** begins behind the middle of the rear bumper, half under it, so that no gap shows. The bow
  waves leave the front corners. The froth at the side (rule 4) begins at 1.2 m/s, not 3.5, and is born at
  x `14 rnd`, so that foam runs back along the whole body.
- **Where the body meets the water:** a line of foam hugs the outline, 16 pieces of row foam, one from each
  point to the next, under the shadow and the van. The crest (v = 0) is outwards, the inner edge hides under
  the body. No memory. At point i, with n its normal, ahead = `max(n.x, 0)` (in reverse `max(-n.x, 0)`),
  `pace = smooth(1, 8, v)` and `beat = sin(step / 24 + 2.4 i)`:
  - width `w = (4.5 + pace (1.5 + 2.5 ahead)) (1 + .18 beat)`: it swells in front with speed;
  - middle `w / 2 - 1.8` px out from the point, along n;
  - alpha `mix(.45, .9, pace) (1 + .25 beat)`, at most 1, and **0 if the point is not over water or
    sea** in the terrain grid: the sea closes round the van as it drives in. Column `i & 3`.

  Standing, the ripples of rule 1 spread around it too. Neither counts in the limits.
- **Its shadow:** `wet` = how many of the 16 points are over water, 0 to 1. The ground shadow is drawn at
  alpha `1 - .5 wet` and `2 wet` px nearer the van in x and in y (north west). On water it is half as strong
  and barely shows, and it returns by itself at the shore.
- **In and out:** its middle passing between land and water, either way, is a **shore splash**, as for any
  vehicle that enters shallow water: `n = 3 + .6 v` splashes along the sides from the leading end, 8 + .4 v
  to 14 + .8 v px, .5 + .025 v s, out at `14 + 3 v` px/s and carried at .55 of its velocity; a ring of 1.2 to
  2.4 widths over the water, .6 of a length ahead of it, or behind it when coming out. Ashore its wheels are
  wet: 270 px of wet tracks on hard ground, and dark dirty ones after dirt.
- **If the power-up ends at sea** the van is any vehicle again: the plunge of C begins in that step, with
  p at 0, and the line of foam stops under its splashes.

## C. Sinking
**The moment**, with `p = steps in the sea / PC_SINK_STEPS`:

| p | What is seen |
|---|---|
| 0 | the plunge: `3 + 1.3 v` splashes (at most 18) **over** the vehicle, 8 + .4 v to 14 + 1.1 v px; two froths at the front, 16 to 26 + 1.5 v px, 1.3 s, shown .15; splashes go out at 14 + 5 v px/s, carried at .55 of its velocity; a ring of 1.2 to 2.4 widths + 3 v |
| 0 to .12 | its shadow on the ground fades away; no more tyre spray from step 12 |
| .06 to .84 | it goes down nose first: water closes from the nose to the tail |
| .40 to .95 | bubbles, every 10 steps, 13 to 20 px, .9 s, over it, closer in as it sinks |
| .64 | pizza vans only (`PC_FLEET_DELIVERY_A`, `_B`, `_C`): a pizza box comes up, 17 px, 3.6 s, drifts at 5 px/s, soaks and sinks. It lies at an angle: draw it with `pc_draw_sprite_part` |
| .82 | the water shuts: a churn of 20 to 40 px and a wide ring, 14 to 72 px, 1.7 s |
| .84 | the vehicle is no longer drawn; the last ripple and the box are alone |
| 1 | as today: the view cuts to the road |

**Under water, for every vehicle and without new pictures.** The vehicle's own cell is drawn in four
strips across, five cuts at `u` = 0 (nose), .25, .5, .75, 1 (tail). At each cut
`dip = smooth(.06 + .18 u, .60 + .24 u, p)`, and then:
- vertex colour `(mix(1, .35, k), mix(1, .66, k), mix(1, .78, k))` with `k = smooth(0, .6, dip)`: the
  water takes the red first;
- vertex alpha `1 - smooth(.45, 1, dip)`;
- half the width times `1 - .16 dip`, and x times `1 - .10 dip`, less `.03 dip` lengths: it shrinks away.

**One technique for both renderers.** Vehicles are already turned, blended triangles, which cost the
same tinted: measured at 93 x 48 screen px, 0.30 to 0.33 ms white, 0.32 to 0.34 tinted, 0.35 to 0.54 in
four strips (four blended calls). Patches of water over the car, the other candidate, cost more and hide it.
Use the whole look (the worst zone's) while it sinks, also on the GPU, not the mixed one.

At the waterline, where dip is .45, every 16 steps until p .8: a froth over the vehicle, 13 to 22 px, .7
s, shown .4, at a random place across it; and one beside a random place of its sides, 10 to 18 px, .8 s,
shown .3.

**Why 3 s:** in the 1.5 s of today the water shuts at 1.2 s and the box shows for .5 s. Everything is
in terms of p, so it works at any value. **Decided, both for the game:** `PC_SINK_STEPS` is 360,
and from 60 steps in the sea the throttle, the steering and the handbrake are ignored until the vehicle is
out of it or has come back on the road, so that a half sunk van does not drive out.

**Driving out in time:** do not use `sea_steps` itself, which falls to 0 at once. The scene keeps a count
for each vehicle that rises by 1 a step in the sea and falls by 6 out of it, and p comes from that. At 0
the plunge can happen again. If the vehicle was moved over 20 px in the step (`sunk`, relocated), it is 0.

**Traffic** that falls in: the same, without the box unless it is a pizza van, and half the splashes;
the two nearest at most, others are only tinted. It is moved away once `sea_steps` reaches
`PC_SINK_STEPS` even in sight, by then it is not drawn. Its foam lives in the ring, so it stays when the
vehicle is gone. **Lakes** (`PC_TERRAIN_WATER`) sink nothing: only A's splashes.

## Order of drawing
Two new node kinds, `_PC_DRIVE_TRACKS` and `_PC_DRIVE_SPRAY`; the rest as in `drive_scene_internal.h`:
1. terrain, then the water's glints and laps
2. **tracks**: bow waves, standing ripples, tyre tracks, then the sailing van's line of foam
3. shadows (a sinking vehicle's with its alpha, a sailing van's by `wet`), exhaust
4. **spray**: puffs with `over` false, oldest first
5. bodies, parked, traffic, boats, the player
6. puffs with `over` true, just before the engine smoke

Wakes are over the sea and under every boat. Piers are part of the terrain: see above.

## Cost
Measured with a program of its own (SDL 3.4.22, Release, software renderer into an image, thread CPU
time, machine at a load of about 40; best of 5 runs, of 3 for the last two columns), drawing the fullest
frame of each recorded drive with the shipped pictures, within the CPU limits. "Near" is the camera of a
standing vehicle with the player's zoom at 2: 3.2 screen px a px, limits halved.

| ms, CPU renderer | 640 x 480 | the same, near | 1440 x 1080 |
|---|---|---|---|
| asphalt, concrete, paving: braking and sliding | .8 to 1.0 | 1.9 to 2.9 | 3.8 to 5.0 |
| sand, crop | .8 to 1.1 | 2.5 to 2.6 | 3.5 to 5.0 |
| grass, gravel | 1.0 to 1.3 | 2.1 to 2.8 | 5.0 to 6.2 |
| dirt (the dearest: earth and dust) | 1.2 to 1.4 | 3.2 to 3.8 | 5.4 to 6.0 |
| mud, ice, planks | .6 to 1.0 | 1.6 to 3.0 | 3.0 to 4.8 |
| across a lake; wet tracks | .35; .6 | 1.6; 1.4 | 1.6; 3.0 |
| a boat at 4 m/s; at 12 m/s; turning hard | .3; .95; 1.0 | 1.3; 1.6; 2.7 | 1.5; 4.3; 5.9 |
| the plunge and the sinking, without the vehicle | .6 | 1.7 | 2.6 |
| moored, foam only; its ripples (estimate) | .02; .1 | .05 | .06 |
| a sailing van: standing, foam and ripples; under way; at the shore | .45; .8; .8 to 1.0 | under way 2.8; 3.2 | under way 3.8; 4.5 |

- **It is tight.** In the worst slide on dirt this takes 1.4 ms, and engine smoke (.7) and the water's
  sprites (.3 to .5) come on top: together over the 1 to 2 ms spare. Driving and ordinary turns cost far
  less. Near, and in a window over 640 x 480, the worst frames are over it by themselves. **To save more,
  lower the limit of 48 first**, and scale the limits by the window's area if a large one must hold 30.
- Without the limit of 48 pieces mud cost up to 2.2 ms. A second full wake would add up to 1 ms.
- **GPU:** at most four calls. Submitting the fullest frame without limits took .01 to .04 ms with SDL's
  GPU renderer, .03 to .19 with GLES and .3 to 1.2 with Vulkan, offscreen; a full ring of 1024 pieces .4,
  .8 and 3.6. The time on the card itself was not measured, nor which card answered. Fill one buffer
  per texture and ring.
- **Memory:** 3.1 MB of textures; the rings are about 100 KB.
- **A step:** four wheels and two boats, some arithmetic; a spot lookup each 12 px a wheel.

## Files
- `pc_game`: `tracks.c` (rings, places at an age), `tracks_tyre.c` (slip and laying), `spray_emit.c`
  (what flies, plunge), `wake.c` (boats), `sink.c` (p, dip, cuts).
- `pc_demo`: `draw_tracks.c` (both layers, limits, loading), and `_pc_draw_vehicle` takes an optional
  list of cuts. Without a picture its part is not drawn.
- Changed: `drive_scene.c` (after `_pc_step_smoke`), `draw_world.c`, `draw_shadows.c`, `world.h`.

## Tests
- `test_tracks` (`pc_game`): two runs of a drive give the same rings; cruising straight on
  asphalt leaves nothing, full braking does, a normal turn at 10 m/s does not; sand gives two lines straight and four
  in a turn; joints share corners; a jump lays no long piece (none over 16 px); wet tracks end after 270
  px; a full ring replaces the oldest.
- `test_wake`: more waves outside a turn; none on land or past a pier after 8 steps; a planing V is
  narrower than a slow one; no churn for a sailing boat; standing boats use no ring; `wet` goes from 0
  to 1 as a van drives in, and its foam has no strength at a point on land or on a pier.
- `test_sink`: dip grows from the nose, is 1 everywhere at p .84; the box once, and only for pizza vans;
  a car that drives out comes back whole within 60 steps; after 60 steps the controls do
  nothing; nothing sinks in a lake, nor a delivery van under the power-up; when it ends at sea, p begins at 0.
- `test_scene`: with and without the pictures; each layer in its order; no upright part drawn at 64 px;
  the CPU limits hold, and halve near.
- By eye, both renderers: zoom 1.0 and 1.6, the camera turning, dark tracks on asphalt.

## Steps
1. Rings, tyre tracks and their layer. 2. Spray. 3. Sinking, with `PC_SINK_STEPS`. 4. Standing ripples
of the moored boats. 5. Wakes, when boats move. 6. The van that sails, with the water
power-up.
