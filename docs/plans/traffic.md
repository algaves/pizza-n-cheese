# Traffic and its AI

Plan against commit 8d5ae9c; siblings: `damage.md`, `effects.md`. "Measured" means timed or computed
with throwaway code against that commit, `-O2`, one desktop core.

## What the player sees
- About 40 vehicles drive around the whole city, on the right, one way where the arrows say. They
  follow curves, turn at junctions, queue and give way.
- They brake for whatever is in their way: the player, crates, parked vehicles.
- Hit one and it skids like the player's car, then stops, gets back on its lane (reversing if
  needed) and goes on, or stays there, broken down.
- No vehicle appears or vanishes in sight, in windows up to 16:9.

Traffic lights are in: see "Decisions" in `README.md`. Not in the first version: horns, lane changes, pedestrians, chases, parking.

## Design
### 1. Fixed population, no spawning around the player
The view can reach 816 px from the camera (16:9, lowest zoom) on a map of +-1120, so a spawn bubble
would pop or cover the map anyway. Vehicles are placed at start, by seed and lane
length, clear of other bodies and the player, and circulate for ever. The level
says how many: `traffic <count>`, 0 to `PC_MAX_TRAFFIC` (48); without it there are none, so existing
tests do not change. With 40, expect 2 or 3 in sight, about 8 zoomed out.

### 2. Each one is a real `PC_VEHICLE`
Driven through `PC_CONTROLS` with `pc_drive_vehicle_on`, colliding through `pc_load_vehicle_body`
and `pc_store_vehicle_body`, as the player's. Skids, terrain, knocks and damage need no second
model. Measured: 0.5 us per vehicle and step.
- Handling is `pc_init_handling`'s, not the demo's arcade overrides.
- Steering is pure pursuit: aim the rear axle at a point `26 + 0.25 * speed` px along the track.
  Measured with the real model: at 40 px/s it stays within 6.5 px on a 45 px corner; at 135 px/s
  within 0.5 px on a straight. A 30 px corner puts it 8 to 30 px off: too tight.
- **Trap:** below 0.5 m/s a negative throttle reverses. Hold a stop with the handbrake alone.

### 3. Tracks, built from the roads at load
A lane between two junctions, or one turn across a junction, is a **track**: a polyline with a point
every 16 px at most.
1. **Lanes.** Their centres must be those painted. Move the lane arithmetic of `bake_lanes.c`
   (median 16, edge 7, bay 22, one way across the full width) to a shared `road_lane.c` that both
   use. Lane 0 is the rightmost.
2. **Junctions.** Where two centrelines cross, with open ends first extended by half their width
   (the round end that is painted). Finds the shipped level's 27, T ends included.
3. **Cuts.** A lane stops 24 px before the crossing road's edge, which allows turns of 45 px. Cuts
   may fall past a road's last point: extend it straight.
4. **Turns** (an arc between two straights). Straight on keeps the lane. The rightmost lane also
   turns right, into the right half of the lanes there; the leftmost turns left, into the left half.
   Where a road ends, its right half of lanes turns right and the rest left; if only one
   way is open, all take it. A single or middle lane belongs to both halves. No U-turns.

Computed for the shipped level: 45 links, 152 lanes, 42,900 px of lane, 257 turns, at most 30 per
junction. **Every lane can reach every other**, without ever changing lane.

### 4. Data (`include/pc/traffic.h`)
```c
typedef struct PC_TRACK {
    uint16_t first, count;   /* into points */
    int16_t junction;        /* the one a turn crosses, or a lane ends at */
    uint8_t turn, next_count; /* a turn's bit in the junction */
    uint16_t next;           /* into nexts */
    float length, speed;     /* px, px/s */
    uint64_t conflicts;      /* turns of the same junction it may not share */
} PC_TRACK;
```
A `PC_TRAFFIC_CAR` has its `PC_VEHICLE`, `kind`, `state` (section 7), `route` (the current track and
the next 7), `along`, `target_speed`, `arrived` (the step it reached the stop line), `waited`,
`granted`, `relocated` and a random generator of its own, seeded by index. `PC_TRAFFIC_MAP` holds
the tracks (512), points (8192) and junctions. Both go **by value** in `PC_WORLD`, about 100 KB
more, since a copy of the world must stay complete and `pc_step_world` receives no road network. If
a limit is passed, building the map fails and there is no traffic.

### 5. Who does what, each step
1. **Think**, each vehicle every 8 steps (15 Hz), by index: gap ahead, right of way, target speed.
2. **Drive**, every step: steering and throttle to `pc_drive_vehicle_on`.
3. **Solve** with everything else, then store back.
4. **React**: read `vehicle.knock`, the damage, and change state.

All in index order, with no clock or window size, so the same inputs give the same world.

**Speed.** The least of: the track's limit (street 90, avenue 120, boulevard 135, turns 40
px/s at 45 px of radius, 55 from 60 px); braking in time for the next track; and `sqrt(ahead_speed^2 + 2 * 27 * gap)` for
what is ahead, stopping 10 px short. 27 px/s2 is 3 m/s2; panic braking, up to 9 m/s2, when that is not
enough.

**What is ahead.** The vehicle's width plus 2 px each side, swept along its route for up to 340 px
(braking from 135 px/s). Circles discard most bodies; for the rest, project their corners on the
track, because circles would see oncoming cars (23 px apart on the parking streets) as obstacles.
The player also counts where he will be in 0.4 and 0.8 s.

### 6. Junctions
A vehicle needs a **grant** for its turn before passing the stop line, given if:
- no granted turn there conflicts. Two turns conflict if their centres pass within 18 px,
  or 26 px if either bends, except from the same lane, where one follows the other;
- no vehicle that has waited longer, and could go, wants a conflicting turn;
- the exit lane has room for it, counting those already granted into it;
- nothing foreign (the player, a crate, a vehicle without a grant) is on the turn. A vehicle that
  resumes on a turn takes its grant back first, before those at the stop line.

**Short links (built otherwise):** one turn is granted at a time. The level was changed so that every
lane is at least 42 px, which holds a vehicle, and grants for whole chains starved the long queues.
The first plan was: 8 of the 45 are under 64 px (42 and 52 px, beside the boulevard and the one way
avenue) and cannot hold a vehicle clear of both junctions. The grant must cover, all or nothing,
every turn up to the next lane of 64 px or more: at most 3 in this level.

A grant ends when the tail leaves the turn, and **at once if the vehicle is knocked, stuck or
relocated**; the others then see it as an obstacle, so a crash never locks a junction. Lights can
come later over the same conflicts.

### 7. Knocked off the lane
Built with these changes: 45 degrees instead of 20 count as pushed off, since its middle is 25 off the
track's straight pieces in a turn; the way back is the nearest track counting how much it has to
turn; a stuck vehicle tries again after 10 s; one that has stood for a minute is relocated.

| State | Does | Leaves when |
|---|---|---|
| driving | follows its route | `knock` was set by a hit, or shoved over 12 px or 20 degrees off its track (a steady push sets no `knock`): knocked |
| knocked | handbrake, wheels straight | under 10 px/s for 0.5 s: driving if within 6 px and 15 degrees of its track, else rejoining |
| rejoining | 30 px/s to the nearest lane heading within 60 degrees; if the way is blocked, by buildings too, or the lane is behind, reverses 1.5 s on the opposite lock | within 6 px: driving. After 12 s: stuck |
| stuck | stands, handbrake on | relocated |

- **Relocation:** a stuck vehicle, or one blocked for 20 s, moves to a free lane start once both
  places are over 900 px from `view.position`. It arrives repaired. Set `PC_NODE_NEW` on its node,
  or its picture smears across the map for a step.
- **A blocked lane** (the player parks there, a crate is pushed in): they queue. Going around is
  step 7.
- Broken down (`engine >= 1` in `damage.md`) goes to stuck from any state.

### 8. Solver
- **Contacts.** 25 vehicles piled together made 72 contacts, over the limit of 64. The search drops
  the last ones, and the player's car is last. Raise `PC_MAX_CONTACTS` to 128. It also sizes
  `damage.md`'s `hits`.
- **Search.** `pc_find_contacts` works out both circles for every pair. Compute each body's once per
  call: same pairs, order and results. Measured: 114 bodies, from 174 to 61 us.
- **Buildings.** Seek them only around loose bodies, the player and traffic that is not driving: a
  vehicle on its lane never touches a wall. That keeps the search at about 90 bodies.
  `PC_MAX_BODIES` (32) is unused.
- Scratch order: loose, parked, traffic, buildings, player.

### 9. Files
All in `pc_game`, no SDL: `road_lane.c`; `traffic_map.c` (lanes), `traffic_cross.c` (junctions),
`traffic_turn.c` (turns, conflicts), `traffic_sense.c`, `traffic_yield.c`, `traffic_drive.c`,
`traffic_recover.c`; `world_traffic.c` (placing, relocating, the step's order); `world_bodies.c`
(`step_bodies`, out of `world_step.c`). `pc_demo` gets a node kind after the parked one. The
sensor also sees traffic.

## Interface with damage
As `damage.md` asks: real mass, dynamic when hit, one `PC_DAMAGE` per vehicle in
`PC_WORLD.traffic_damage[PC_MAX_TRAFFIC]`, `pc_init_damage` when placed or relocated,
`PC_HIT_TRAFFIC` with the traffic index, and `pc_apply_damage` on a copy of the handling. Until it
exists, traffic uses only `knock` and nothing breaks down. Whichever plan is built second adds
`PC_HIT_TRAFFIC`.

## Cost
- **Simulation**, 48 vehicles: driving 25 us, search about 50 us, a big pile 60 to 80 us more;
  thinking not measured, expected under 10 us. About 0.2 ms per 60 fps frame in all, some 4 times
  that in Debug. The web is scalar and slower, not measured; its stack is already 1 MB.
- **GPU:** two quads per vehicle, negligible.
- **CPU renderer: this is the real limit.** Measured per vehicle at 640 x 480, body plus shadow:
  0.34 + 0.51 ms at zoom 1.0 (fast), 0.69 + 1.31 ms at 1.6 (still), 0.015 ms off screen. Three in
  sight cost 2.5 to 6 ms of a 16.7 ms frame, a jam of ten at a standstill 20 ms: too many. It grows
  with the window. So skip what is beyond the view's `radius`, and give traffic the loose bodies'
  plain polygon shadow on this renderer (time it first).
- **Memory:** a full atlas with its copies is 11 MB, a shadow 3.5 MB. Traffic pictures ship at
  **half size**, 2.7 MB each. `vehicle_art.c` must then take the cell's size from the fleet table
  instead of the texture's width, as `damage.md`'s atlases also need.

## Art needed
A kind without a picture looks like the player's red sedan. All are straight alpha, 8 x 8 cells,
already tinted, named `assets/sprites/<name>.png`, framed as in `art/render_vehicle.py`; shadows are
`<name>_shadow.png` at 2 texels per px.

| Picture | State | Atlas (half size) |
|---|---|---|
| sedan in 3 colours that are not red, each a new fleet kind | rendered: tint and reduce | 1024 x 512 each |
| `pickup` (collider 48 x 17), `police` (42 x 16), `ambulance` (50 x 19) | modelled, to render | 1216 x 608, 1088 x 544, 1280 x 640, and shadows |
| `delivery_a`, `delivery_b` | not in `assets/` yet | as already planned, and shadows |

First need: the sedan's colours. Later: an ordinary hatchback, and traffic lights if chosen. Without
`_dented` and `_wrecked` pictures a kind always looks intact.

## Steps
Each leaves the game working. `physics-reviewer` after 2 and 3, `build-verifier` and `graphify
update .` after all; the documents change in the step that affects them.
1. **Tracks.** Lane helper, map, nothing visible. `test_bake` unchanged. New `test_traffic_map`: on
   the shipped level, 27 junctions; every point of a lane on its road, off medians, bays and
   buildings; every lane has a next; all reach all; no turn under 45 px of radius; conflicts
   symmetric.
2. **Solver.** Limit 128, radii once, buildings by need. `test_contacts`: same contacts in the same
   order; a pile of 25 keeps the player's.
3. **Vehicles that follow lanes and each other**, level statement, nodes, culling, with a low count
   and no right of way yet. New `test_traffic`: within 7 px of the track; no contact in a queue; a
   stop does not creep back; two runs give the same world.
4. **Junctions.** Soak of 10 simulated minutes with 48 vehicles, no player: no contacts, none still
   for over 60 s, no two conflicting grants, short links never blocked. Then raise the shipped count
   to 40.
5. **Knocks.** Hit at several angles: back on a lane or stuck within 20 s; its grant is released;
   relocation only beyond 900 px and without a smeared picture.
6. **Damage and art**, as each arrives.
7. **Going around** what blocks a lane for 6 s: up to one lane aside at 30 px/s, only if that way is
   clear, oncoming vehicles included. Test: a parked crate is passed.

## Open questions
1. Answered: traffic lights, see `README.md`.
2. How dense: 40 vehicles, or fewer and calmer? One line of the level.
3. May broken down traffic come back repaired, out of sight? Planned: yes.
4. Should police and ambulance be ordinary traffic, or wait for a role? Planned: rare, no sirens.
5. Is the plain shadow for traffic on the CPU renderer acceptable? Planned: yes.
