# Collisions and damage
Plan against commit 8d5ae9c; siblings: `traffic.md`, `effects.md`.

## What the player sees
- Crashing dents, then wrecks, the part that was hit: front, rear, left or
  right. Zones mix: a wrecked nose with an intact tail.
- It works for the player's car and parked vehicles, and later for traffic. Both
  vehicles in a crash are damaged, the lighter one more.
- Cones, and touching a wall at walking pace, do no damage.
- A damaged engine loses power, but the player's car never stops completely. R
  repairs it (a stand-in until there is a garage).

Not in the first version: loose parts, glass, scrape marks, steering pulled by a
bent wheel, damage to buildings and props, changed colliders, crash sounds.

## Design
### 1. Impulse out of the solver
The solver has each point's accumulated `normal_impulse` and discards it. Add to
`contact.h` and `solver.c`:

```c
/* As pc_solve_contacts. impulses, unless NULL, gets each point's total normal
 * impulse in kg px/s; 0 for points that do not exist. */
void pc_solve_contacts_measured(PC_BODY *bodies, const PC_CONTACT *contacts,
                                int count, float pixels_per_meter,
                                float (*impulses)[2]);
```

`pc_solve_contacts` calls it with NULL: results stay bit-identical.

### 2. Strength of a hit
**Severity** is the change of velocity a hit gives a vehicle, in m/s:
`(impulse[0] + impulse[1]) / (own mass * pixels_per_meter)`. Head-on estimates at
speed v, 1200 kg, restitution 0.2 (off-centre hits give less):

| Against | Severity | Example |
|---|---|---|
| building | 1.2 v | 10 m/s: 12 |
| still vehicle of the same mass | 0.6 v | 15 m/s: 9 |
| cone, 50 kg | 0.05 v | 50 m/s: 2.4 |
| pushing at full throttle, per step | 0.04 | never damages |

`amount = max(0, severity - 2.5) / 20` is added to a zone, which holds 0 to 1:
dented from 0.2, wrecked from 0.6. A wall dents at about 20 km/h and wrecks at
about 43 km/h. These four numbers are the tuning.

### 3. Zones
As in the art, in the vehicle's frame (nose to +x, y down): `x > cut` front,
`x < -cut` rear, and between them `y < 0` left, `y > 0` right (Blender's left is
`y > 0`, as its y points up). `cut` is 6.75 px (36 texels) for the sedan and the
three delivery vehicles, from `cut_of` in `render_vehicle.py`; add it to
`PC_FLEET_VEHICLE`.

**A contact with two points is a segment:** share its amount by how much of its
length along x lies in each zone. Point by point would be wrong: a 15 px nose
hitting a door touches at x = +-7.5, front and rear, though 90% of it is door.
A segment under 1 px long in x, or a single point, goes to its middle's zone.

Use the pose from before solving, when the points were found: `w->bodies`,
`w->parked` and `loaded` hold it until `step_bodies` copies the results back.

### 4. Hits that last many steps
The boulder's velocity is reset every step and the wall is kinematic, so a pinned
car would take a full hit 120 times a second. Each zone keeps `burst`, the damage
given in the current burst. A hit adds only `max(0, amount - burst)`; after 0.25 s
without a damaging hit (`quiet`), `burst` returns to 0.

A crash is often several contacts, at once or a few steps apart (a side never lands
flat, a nose on two buildings), so severities are summed by zone for six steps from
the first, and the 2.5 m/s is subtracted once from their total. A steady push
is summed too, for that long.

### 5. Data (`include/pc/damage.h`)
```c
typedef enum PC_DAMAGE_ZONE { PC_ZONE_FRONT, PC_ZONE_REAR, PC_ZONE_LEFT,
                              PC_ZONE_RIGHT, PC_DAMAGE_ZONES } PC_DAMAGE_ZONE;
typedef enum PC_DAMAGE_LOOK { PC_INTACT, PC_DENTED, PC_WRECKED,
                              PC_LOOKS } PC_DAMAGE_LOOK;
typedef struct PC_DAMAGE {
    PC_FLEET_KIND kind;            /* for cut and the engine's place */
    float zones[PC_DAMAGE_ZONES];  /* 0 intact to 1 */
    float engine;                  /* 0 sound to 1 dead */
    float burst[PC_DAMAGE_ZONES], quiet[PC_DAMAGE_ZONES];
} PC_DAMAGE;

typedef enum PC_HIT_CLASS { PC_HIT_CAR, PC_HIT_PARKED, PC_HIT_TRAFFIC,
                            PC_HIT_PROP, PC_HIT_BUILDING } PC_HIT_CLASS;
typedef struct PC_HIT_REF { uint8_t type; int16_t index; } PC_HIT_REF;
typedef struct PC_HIT {   /* one per contact, not per vehicle */
    PC_HIT_REF a, b;
    PC_VEC2 point;        /* world px, middle of the contact */
    PC_VEC2 normal;       /* unit, from a toward b */
    float severity[2];    /* m/s, for a and b; 0 for what cannot move */
    int8_t zone[2];       /* most affected zone; -1 if not a vehicle */
} PC_HIT;
```

`PC_WORLD` gains `hits[PC_MAX_CONTACTS]`, `hit_count`, `car_damage` and
`parked_damage[PC_MAX_PARKED]`: under 5 KB of plain data, no pointers. `engine`
rises by 0.6 of the damage added to the front and 0.15 of the other zones', and
keeps rising when a zone is already full.

### 6. Files and order
- `pc_physics`: `solver.c`, the measured solve.
- `pc_game`: `src/game/damage.c`, zones, amounts, engine and effect on handling;
  `src/game/world_hits.c`, scratch index to `PC_HIT_REF`, fills `hits`.
- `pc_demo`: `src/game/draw_damage.c`, mixed cells.

`step_bodies`: step, find contacts, measured solve, **record hits and damage**,
copy back. Scratch indices are not identities (a building takes the car's slot and
the car goes last); only `world_hits.c` translates them. The buildings there are
copies, so `_pc_find_near_buildings` must also return each one's index.

### 7. Effect on driving
`pc_apply_damage(&effective, &w->handling, &w->car_damage)` fills a copy used only
by that step's `pc_drive_vehicle_on`; `w->handling` never changes. `engine_force`
and `engine_power` keep their full value up to `engine` 0.3, then fall linearly to
40% at 1. Mass, inertia, grip and collider stay the same.

### 8. Drawing
Not patches over an intact cell: the wrecked outline is smaller, and the intact
one would show. Not four rectangles: the left/right line ends mid-edge on the
front and rear ones, and the CPU's whole-pixel vertices can crack there. Instead,
one grid of 4 x 3 shared vertices (x: ends and +-cut; y: sides and 0), six quads,
with one `pc_draw_geometry` call per look present. Inset texture coordinates half
a texel only at the cell's outer edge. If all zones look the same, draw today's
single quad.

`PC_VEHICLE_ART.levels` gains a look dimension and `_pc_draw_vehicle` a
`const PC_DAMAGE *`. A missing look falls back to the next milder one, so the game
runs without the new art. Heading frame, `MAX_SHARP` and shadow do not change.

## Interface
- `w->hits[0 .. hit_count)`: this step's contacts where a side's severity is at
  least 0.5 m/s, damaging or not. **Read it in `step_scene` right after
  `pc_step_world`, never while drawing**: a frame may run several steps or none.
  It is not a `PC_EVENT`, which has no point and which `pc_game` does not link.
- `const PC_DAMAGE *pc_get_damage(const PC_WORLD *, PC_HIT_REF)`, NULL if the ref
  is not a vehicle; `PC_DAMAGE_LOOK pc_get_zone_look(const PC_DAMAGE *, zone)`;
  `void pc_init_damage(PC_DAMAGE *, PC_FLEET_KIND)`, which also repairs.

**Effects.** Engine smoke follows `engine`; its thresholds are the effects plan's
(suggested: thin 0.35, thick 0.7, black 1). `pc_get_engine_point(const PC_DAMAGE *,
const PC_POLYGON *, PC_VEC2 out)` gives the place in world px, on the axis 0.35 of
the length ahead of the centre. Sparks and dust come from `hits`, one per contact,
using the larger severity. Scraping along a wall is mostly too weak to be reported.

**Traffic.** Keep a `PC_DAMAGE` per vehicle, call `pc_init_damage` on spawn, and add
`PC_HIT_TRAFFIC` to `world_hits.c` and `pc_get_damage`.

- To be damaged, a vehicle must be a dynamic body with its real mass when it is
  hit. A kinematic one has severity 0 and hits others like a building.
- React by finding its own ref in `hits`; `engine >= 1` means broken down.
- **Limit:** `pc_find_contacts` stops at 64 contacts in index order and the
  player's car is last, so a crowded step loses the player's contacts first. Pass
  the solver only what is near, or raise the limit.

## Cost
- **Simulation:** negligible. **GPU:** up to 3 draw calls per vehicle, not 1.
- **CPU renderer:** the same pixels, in 12 triangles instead of 2 when mixed.
- **Memory:** a 2048 x 1024 atlas with its reduced copies is 11 MB; three looks of
  four kinds would be 130 MB. So **dented and wrecked ship at half size**, 2.7 MB
  each, 22 MB for eight. A damaged vehicle is drawn wholly from half size or
  smaller, so its zones match; only big windows show it slightly softer.
  The web build downloads an estimated 4 to 6 MB more.

## Art needed
`assets/sprites/<name>_dented.png` and `<name>_wrecked.png`, already tinted
(`art/atlas/` is not committed and the game does not tint), straight alpha, 8 x 8
cells framed as `<name>.png`, at half size: 1024 x 512 for sedan and `delivery_c`,
1088 x 544 for `delivery_a` and `delivery_b`. Reduce with alpha weighting.

The sedan's states are rendered: tint and reduce. `delivery_c` lacked only
`wrecked` when this was written, and `delivery_a` and `_b` all states and shadows.

Seams measured on the sedan's untinted atlases, 3 headings, largest channel
difference of 255: left/right axis at most 4; front and rear cuts mean 2 (dented)
and 3 to 6 (wrecked), worst 36 and 101. Good enough to start; art should check
the wrecked front cut once tinted.

## Steps
Each leaves the game working. `physics-reviewer` after 1 to 3; `build-verifier`
and `graphify update .` after all; docs in the step that changes them.

1. **Measured solve.** `test_contacts`: bit-identical to `pc_solve_contacts`; a box
   against a wall reports mass times its change of speed.
2. **Hits.** New `test_damage` (`pc_game`): a crash gives the car's ref and the
   right building, also with several near; none when driving freely or leaning.
3. **Damage.** Each side marks its zone at several headings, left at `y < 0`; a
   T-bone gives the door over 80%; a cone does nothing; the lighter vehicle gets
   more; pinned by the boulder for 5 s counts once; two hits 1 s apart add up.
4. **Drawing**, with the sedan's atlases. `test_scene`, software renderer: an
   undamaged car is pixel-identical to today; mixed cells have no gaps along the
   cuts at several angles; a missing atlas falls back.
5. **Engine and R.** Undamaged, the car's trace is identical; at `engine` 1 it
   still drives, slower; R restores everything.
6. **Delivery atlases** as art delivers them. No code.

## Open questions
1. Can the player's car break down completely? Planned: no, it keeps 40% power.
2. What repairs it in the real game: a garage, deliveries, time? Planned: R, free.
3. Is wrecking the nose at 43 km/h against a wall the right fragility?
4. Should the player's sedan alone have full-size damage atlases, sharper at
   1080p, for about 17 MB more memory? Planned: no.
