# Exhaust and engine smoke

Plan against commit 8d5ae9c; siblings: `damage.md`, `traffic.md`. "Measured" means timed with
throwaway code; how and with what limits is under "Cost". SDL facts were read in the source of
release-3.4.22, the version the project pins.

**As built** (numbers at the top of `src/game/smoke_emit.c`): exhaust lives 1 s, grows from 6 to 20 px, is
pushed at 45 px/s and is born aged by the square of speed / 120, because with the numbers below it hid
under the bumper and vanished when moving. A puff keeps the age it was born with, for its place and
for alpha 0. `pc_emit_*` take a `PC_WORLD_VEHICLE`. Engine
smoke drifts north east by some 10 px, or a standing car's hood was a flat disc; thick and black puff
every 10 steps, not 8; and two in five of the thick puffs are white, because the dark grey alone is
the asphalt's own colour. Measured (Release, CPU renderer, player and two parked engines black plus
full exhaust, 79 puffs): about 0.7 ms at 640 x 480 and 2.3 ms at 1920 x 1080.

## What the player sees
- Light puffs behind the car: a few when idling, more under throttle from a standstill, thinning
  out with speed and gone above 120 px/s (48 km/h).
- A damaged engine smokes from the hood, and the smoke trails behind a moving car. It worsens in
  three stages: thin and white, thick and dark grey, black.
- Damaged parked vehicles smoke too. Repairing stops new puffs; those in the air fade.

Not in the first version: fire, sparks, tire smoke, dust, wind, shadows of the smoke, smoke that
reacts to walls, sound.

## Design
### 1. How a puff is drawn: upright, tone and fade already in the picture
A puff is round, so it never needs to turn. It is drawn **upright on the screen**, from an atlas
whose rows are tones and whose columns are ages, each already faded. Nothing is tinted or faded
while drawing. On the software renderer this matters a lot. Measured, us per puff:

| Way to draw it (software renderer) | 16 px | 32 px | 64 px |
|---|---|---|---|
| today's textured triangles, with alpha | 20 | 74 | 300 |
| rectangle copy with an alpha modulation | 7 | 22 | 87 |
| **rectangle copy, no modulation** | 4 | 8 | 33 |

Copies were drawn a quarter wider than that size, so that they are scaled, with linear filtering.

Why, in SDL:
- Blended triangles go through `SDL_BlitTriangle_Slow` (`SDL_triangle.c`), with two 64-bit divisions
  per pixel to find the texel, and test every pixel of each triangle's bounding box.
- `SDL_RenderTexture` instead scales into a temporary surface and blends it. Without modulation the
  blend has SSE4.1, AVX2 and NEON versions; with any, it falls back to a general loop
  (`SDL_CalculateBlitA`).

**Trap: a puff must never be exactly the size of its cell.** SDL marks static textures for run-length
encoding. An equal-sized copy uses the encoded form and a scaled one the plain form, so mixing them
re-encodes the whole atlas each time. Measured: sizes of 63 and 65 px, 25 us per puff; 63, 64 and
65 px, **958 us**. So a 64 px puff is drawn 65 px wide.

New function in `pc/graphics.h`, in `graphics_draw.c`:
```c
/*
 * A square part of the texture, (u0, v0) to (u1, v1), centred at (x, y) and size wide in view
 * units, upright on the screen whatever the view's turn. Much cheaper than a sprite on the CPU.
 */
void pc_draw_upright_part(PC_GRAPHICS *g, const struct PC_TEXTURE *texture,
                          float x, float y, float size, float u0, float v0, float u1, float v1);
```
- It applies the view to the centre and the view's scale to the size, and skips what is off screen:
  SDL's software renderer does not (measured, 20 us each).
- **Software:** size and position rounded to whole pixels, one more pixel if the size equals the
  cell's, `SDL_RenderTexture`, then `flush_image`.
- **Accelerated:** `pc_draw_geometry` with the identity view, restoring the view afterwards. One call
  per puff is fine: SDL's OpenGL, GLES2, GPU, Vulkan, Direct3D and Metal renderers join consecutive
  geometry with the same texture into one draw.

It is an exception to two rules in `CLAUDE.md`, "everything goes through `pc_draw_geometry`" and "one
triangle per call". The second exists because rectangle copies are wrong for turned sprites and seam
between tiles; a puff is neither. Say so in both files. Do not use it for vehicles or ground.

### 2. Data (`include/pc/smoke.h`, `pc_game`, no SDL)
```c
#define PC_MAX_PUFFS 128

typedef enum PC_SMOKE_TONE { PC_SMOKE_EXHAUST, PC_SMOKE_THIN, PC_SMOKE_THICK,
                             PC_SMOKE_BLACK, PC_SMOKE_TONES } PC_SMOKE_TONE; /* atlas rows */
typedef struct PC_PUFF {
    PC_VEC2 origin, velocity;  /* px and px/s, at birth */
    float age, life, from, to; /* s (life 0: never used); px wide at birth and at the end */
    uint8_t tone;
} PC_PUFF;
typedef struct PC_SMOKE {
    PC_PUFF puffs[PC_MAX_PUFFS]; /* a ring: a new one replaces the oldest */
    int next;
    uint32_t step, random;
} PC_SMOKE;

void pc_init_smoke(PC_SMOKE *s);
void pc_step_smoke(PC_SMOKE *s, float dt);  /* ages them; call it before emitting */
/* source: a different number per vehicle, so that they do not puff in unison. */
void pc_emit_exhaust(PC_SMOKE *s, int source, const PC_VEC2 at, const PC_VEC2 velocity,
                     float throttle);
void pc_emit_engine_smoke(PC_SMOKE *s, int source, const PC_VEC2 at, const PC_VEC2 velocity,
                          float engine);
/* False if there is nothing to draw. column is 0 to 15. */
bool pc_get_puff(const PC_SMOKE *s, int index, float alpha, PC_VEC2 at, float *size, int *column);
```
- **It is only a picture:** `PC_DRIVE_SCENE` holds it, not `PC_WORLD`, and puffs are not nodes.
- **A puff's place is a formula of its age:** `origin + velocity * (1 - exp(-3 t)) / 3`. A step only
  adds `dt` to `age`; drawing uses `age - (1 - alpha) * dt`, which blends place, size and column at
  once. A negative age is not drawn. Expired puffs are not cleared, so alpha 0 still repeats the
  step before, unless the ring has reused the slot.
- Random spread comes from `random`, seeded in `pc_init_smoke`, which `init_scene` calls.

### 3. When puffs are born
A puff is born when `(step + source * 5) % period == 0`: no timer per vehicle. These numbers are the
tuning.

| | Exhaust | Thin | Thick | Black |
|---|---|---|---|---|
| from `engine` | - | 0.35 | 0.7 | 1 |
| period, steps | 12 idle to 6 at full throttle | 16 | 8 | 8 |
| life, s | 0.8 | 1.2 | 1.6 | 1.6 |
| width, px | 5 to 15 | 7 to 24 | 9 to 32 | 9 to 32 |

- **Exhaust** starts at the tail, `(-length / 2, width / 4)` from `pc_fleet` in the vehicle's frame,
  pushed backwards at 25 px/s. It is born already aged by `life * speed / 120`, so it thins out with
  speed instead of stopping suddenly. The sedan has no modelled exhaust pipe to match.
- **Engine smoke** keeps 30% of the vehicle's velocity. At speed the period would leave separate
  dots (at 270 px/s, one every 18 px), so it is also capped to one puff per 8 px travelled, and life
  falls to half at 270 px/s. That bounds one engine to about 30 puffs.
- Vehicles more than 900 px from `view.position` emit nothing (the view reaches 816 px).

### 4. Layers
Two node kinds, both drawing from the same ring by tone.
- `_PC_DRIVE_EXHAUST` after `_PC_DRIVE_SHADOWS`: on the ground, under every body and vehicle.
- `_PC_DRIVE_ENGINE_SMOKE` between `_PC_DRIVE_SPRITE` and `_PC_DRIVE_BUILDINGS`: over vehicles, under
  roofs.

### 5. Files
New: `src/game/smoke.c` (`pc_game`: ring, birth, place at an age) and `src/game/draw_smoke.c`
(`pc_demo`: who emits, drawing a layer). Changed: `graphics_draw.c` (`pc_hardware`),
`drive_scene.c`, `draw_world.c` and `drive_scene_load.c` (`pc_demo`: step, nodes, texture).

In `step_scene`, right after `pc_step_world`: `pc_step_smoke`, then emit for each vehicle. That is
where the throttle is known (`PC_CONTROLS`; the world does not store it). The player's velocity in
px/s comes from `pc_load_vehicle_body`. The atlas is optional: without the file there is no smoke.

## What it needs from the damage system
All of it is already in `damage.md`:
- `const PC_DAMAGE *pc_get_damage(const PC_WORLD *, PC_HIT_REF)`, for the player and each parked
  vehicle, and its `engine`: 0 sound to 1 dead. It must be current after `pc_step_world`, never fall
  except when repaired, and be able to reach exactly 1, or black never shows.
- `pc_get_engine_point(damage, shape, out)`: where the smoke comes out, in world px.

`damage.md` leaves the thresholds to this plan. No events or hit points are needed.

**Traffic**, later: the same calls with its own source numbers, engine smoke first. Exhaust needs each
vehicle's throttle, and a jam might use up the 128 puffs.

## Cost
Measured on the scene at rest, with 39 puffs: the player's exhaust and thick engine smoke, both at
their fullest. Milliseconds per frame on the software renderer:

| Window | Whole frame, no smoke | Smoke as planned | Smoke with triangles |
|---|---|---|---|
| 640 x 480 | 15.2 | **0.35** | 3.2 |
| 1920 x 1080 | 80 | **1.3** | 14 |
| 1920 x 1080, smoke at player's zoom 2 | - | 4.7 | 61 |

- **A full ring** (128) would be about 1.1 ms and 4.3 ms in the first two cases.
- **How:** processor time, one core of an i7-8700, SDL and game optimized, drawing into an image, on a
  busy machine: trust the ratios more than the milliseconds. Debug, the default build, not measured.
- **GPU:** not measured; at most two draw calls and 128 quads. **Simulation:** 128 additions a step.
- **Web:** it uses the GPU by default. With the CPU renderer it would use SDL's plain C blend; not
  measured. **Memory:** 1 MB of texture.

## Art needed
One file, `assets/sprites/smoke.png`: 1024 x 256, RGBA, straight alpha, 16 columns by 4 rows of 64 px
cells.
- **Columns** are age, left to right. The puff keeps about the same size in the cell (the game makes
  it grow) while it breaks up and fades. Column 0 is already visible, 15 almost gone. Neighbouring
  columns must look alike: each lasts 50 to 100 ms.
- **Rows** and peak opacity: exhaust, light grey, 35%; thin, near white, 45%; thick, dark grey about
  `#484848`, 60%; black, `#1C1C1C`, 75%.
- **No light direction:** puffs stay upright on a screen that turns, so a lit side would turn with it.
- Soft shapes, no fine detail: there are no mipmaps, and exhaust is drawn at 8 to 24 px.
- At least 2 transparent texels around each cell. **Transparent texels carry the row's colour, not
  black,** or filtering leaves a dark rim.
- Made by a script in `art/`, with the format added to `DESIGN.md`.

Code need not wait: discs broken up with `pc_get_noise` were good enough in the prototype. Two
lessons from it, seen only on asphalt with the car almost still: **mid grey disappears on asphalt**,
hence white, then dark; and fading too early makes the plume look short.

## Steps
Each leaves the game working. `build-verifier` and `graphify update .` after each; documents change in
the step that affects them.
1. **`pc_draw_upright_part`.** `test_draw`: right place and size under a turned and scaled view,
   upright, transparent texels leave the background, a puff cut by the edge is right, and one asked
   at the cell's size comes out a pixel wider. Update `CLAUDE.md` and `graphics.h`.
2. **Exhaust**, with a placeholder atlas. New `test_smoke` (`pc_game`): two runs are identical; the
   ring never overflows and replaces the oldest; puffs expire; alpha 0 equals the previous step; more
   at full throttle than idle; none above 120 px/s. `test_scene`: puffs come out behind the car at
   several headings; without the atlas the scene loads and draws nothing extra.
3. **Engine smoke**, after steps 3 and 5 of `damage.md`. `test_smoke`: nothing below 0.35, the right
   tone at each threshold, no gap over 8 px at 270 px/s. `test_scene`: a damaged parked vehicle
   smokes, a repaired one stops.
4. **Final atlas and tuning.** No code. Look at it on asphalt, paving, grass and sand, standing and at
   full speed, with both renderers and at 1080p.

## Open questions
1. Should every car show exhaust, as planned, or only old ones such as the delivery fleet?
2. Should a dead engine burn? Planned: no, black smoke only. Fire needs its own art.
3. May thick smoke hide part of the car? Planned: yes, the hood, almost wholly when black.
4. Should a wrecked parked vehicle smoke for ever? Planned: yes, until repaired.
