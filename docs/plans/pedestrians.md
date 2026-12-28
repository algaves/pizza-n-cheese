# Pedestrians, traffic that reacts to them (#45) and emergency events (#46)

Design only. Supersedes #16. All of it is `pc_game` (no SDL) except drawing and loading (`pc_demo`).
A level without a `people` line has no people and must step **byte for byte as today**: every
existing test stays green untouched. Start after the solid posts (`.claude/worktrees/posts`) are
merged: the walk map steers around them.

## 1. Data and public header: `include/pc/people.h`

```c
#define PC_MAX_PEOPLE 192        /* alive at once, around the camera */
#define PC_MAX_CAST 10           /* kinds one level loads */
#define PC_MAX_WALKS 4096        /* pavement stretches and crossings */
#define PC_MAX_WALK_POINTS 32768 /* 16 px apart: 256 KiB */
#define PC_MAX_CORNERS 1280      /* 4 per junction */
#define PC_MAX_CROSSINGS 1280
#define PC_MAX_BUMPS 8           /* a step's, for sound and score later */

typedef enum PC_PERSON_KIND { PC_PERSON_STUDENT, ... 22 names of DESIGN.md ..., PC_PERSON_KINDS } PC_PERSON_KIND;
typedef enum PC_PERSON_ATLAS { PC_ATLAS_WALK, PC_ATLAS_RUN, PC_ATLAS_BEACH, PC_PERSON_ATLASES } PC_PERSON_ATLAS;
typedef enum PC_PERSON_MOVE {    /* what the picture shows; a state picks one */
    PC_MOVE_WALK, PC_MOVE_STAND, PC_MOVE_LOOK, PC_MOVE_LEAP, PC_MOVE_TUMBLE, PC_MOVE_RISE,
    PC_MOVE_RUN, /* later, no code change: */ PC_MOVE_TREAD, PC_MOVE_CRAWL, PC_MOVE_SIT, PC_MOVE_LIE,
    PC_PERSON_MOVES } PC_PERSON_MOVE;
typedef enum PC_PERSON_STATE { PC_PERSON_WALKING, PC_PERSON_STANDING, PC_PERSON_WAITING,
    PC_PERSON_CROSSING, PC_PERSON_WARY, PC_PERSON_FLEEING, PC_PERSON_LEAPING, PC_PERSON_FALLEN,
    PC_PERSON_RISING, PC_PERSON_RETURNING } PC_PERSON_STATE;

typedef struct PC_PERSON_LOOK {  /* pc_people[kind]: DESIGN.md's numbers */
    const char *name;            /* sprites/person_<name>[_run|_beach].png */
    float radius, walk_speed, walk_advance, run_speed, run_advance;
    uint8_t atlases;             /* bit per PC_PERSON_ATLAS that exists (medics: no run) */
} PC_PERSON_LOOK;
typedef struct PC_MOVE_FRAMES {  /* pc_person_moves[move] */
    uint8_t atlas, first, count; bool by_distance, loops;
    float seconds[6], travel[6]; /* per frame, when not by distance */
} PC_MOVE_FRAMES;
typedef struct PC_PERSON_FRAME { PC_PERSON_ATLAS atlas; int column; float lift; } PC_PERSON_FRAME;

typedef struct PC_PERSON {       /* 56 bytes */
    bool alive; uint8_t kind, state, move; int8_t way, flee_side;
    PC_VEC2 place, before;       /* this step's and the last: drawing blends them */
    float heading, distance;     /* degrees clockwise from east; px in this move */
    uint16_t walk, next; float along, aside; /* its stretch, the one after, lateral px */
    uint16_t steps, wary;        /* in this state; since the last threat */
    PC_HIT_REF threat; PC_VEC2 pushed; uint32_t random;
} PC_PERSON;

typedef struct PC_WALK { uint16_t first, count; uint16_t ends[2]; int16_t crossing; float length; } PC_WALK;
typedef struct PC_CORNER { PC_VEC2 at; uint8_t count; uint16_t walks[4]; } PC_CORNER;
typedef struct PC_CROSSING {     /* static part */
    uint16_t walk; int16_t junction, controller; int8_t phase; /* of the lanes it crosses */
    uint64_t turns;              /* the junction's turns that drive over it */
    uint16_t lanes[2], lane_count[2]; /* lanes that end at it / start after it */
} PC_CROSSING;
typedef struct PC_CROSSING_USE { uint8_t on; uint32_t wanted, refused, closed; } PC_CROSSING_USE;

typedef struct PC_WALK_MAP { const char *full; int walk_count, point_count, corner_count, crossing_count;
    PC_WALK walks[...]; PC_VEC2 points[...]; PC_CORNER corners[...]; PC_CROSSING crossings[...];
    uint16_t junction_first[PC_MAX_JUNCTIONS + 1]; } PC_WALK_MAP;   /* about 0.5 MiB */
typedef struct PC_PEOPLE { PC_WALK_MAP map; int wanted, count, cast_count; uint8_t cast[PC_MAX_CAST];
    PC_PERSON all[PC_MAX_PEOPLE]; PC_CROSSING_USE use[PC_MAX_CROSSINGS];
    int bump_count; struct { int16_t person; PC_HIT_REF by; float speed; } bumps[PC_MAX_BUMPS]; } PC_PEOPLE;

bool pc_build_walk_map(PC_WALK_MAP *map, const PC_ROAD_NETWORK *network, const PC_TRAFFIC_MAP *traffic);
void pc_get_walk_point(const PC_WALK_MAP *map, int walk, float along, PC_VEC2 point, PC_VEC2 way);
PC_PERSON_FRAME pc_get_person_frame(const PC_PERSON *p);   /* drawing derives the row from heading */
float pc_get_people_sight(const PC_CAMERA *view);           /* px: nothing appears or goes nearer */
```

`PC_WORLD` gains `PC_PEOPLE people` (after `traffic`). People are a table like props: not nodes,
not `PC_BODY`s, never in the solver or in `_PC_SCRATCH`. Level: `people <count> [name ...]`
(`level_statement.c`); more than `PC_MAX_PEOPLE`/`PC_MAX_CAST`, or an unknown name, is a parse
error; no names means the default cast (student, sunhat, grower, parasol, kid, shopper, scarf,
postal_woman). Private: `src/game/people_internal.h`.

## 2. Pavements and crossings from the roads

Built in `pc_apply_level` **after the props** (they are placed last), reported through `full`.
- **Stretches:** for every road side, between consecutive cuts of `_pc_find_crossings`
  (`traffic_cross.c`), points every 16 px with `_pc_get_road_place(path, at, ±(half + out))`. `out`
  is the first of 10, 4, 24 px where `pc_get_level_spot` is land that is not road, building or water
  and `_pc_find_obstacles` finds nothing within 6 px (lamps stand at 5, tree pots at 13). No such
  place: the stretch is cut there (a dead end; walkers turn back). No pavement on bridges.
- **Corners:** where a junction's two stretches of one quadrant meet; same clearance rule.
- **Crossings:** one per arm that paints a zebra (`_pc_is_crossing`), straight across at its
  middle. A light alone is not enough: people over bare asphalt look lost. Move `ZEBRA_FROM/TO` from `bake_marks.c` to `level_internal.h` so paint and
  people agree, as `road_lane.c` does for lanes. A boulevard's crossing is two walks with a corner
  on the median. `turns` is found geometrically: a turn's points within its half width of the walk.
- Connectivity is not required (islands); `test_walk_map` records the shipped level's counts.

## 3. State machine (moves every step; thinks every 8, staggered by index, own `random`)

| State | Move | Leaves when |
|---|---|---|
| WALKING | walk, by distance | corner: picks the next walk (straight 50%), a crossing -> WAITING; 1 in 6 corners -> STANDING |
| STANDING | stand 2-5 s | time; never on a roadway |
| WAITING | stand, then look 0.8 s | may cross (section 5) -> CROSSING; after 8 s picks another way |
| CROSSING | walk at 1.15x; run if late | far corner -> WALKING |
| WARY | look, a step back from the curb | threat gone 0.5 s -> previous; worse -> FLEEING |
| FLEEING | run (walk frames faster if the kind has no run atlas) | safe for 1.5 s -> RETURNING; time to impact < 0.45 s -> LEAPING |
| LEAPING | 10, 11, 12: 18 px sideways in 0.47 s | -> FLEEING |
| FALLEN | 13, 14, 15: thrown 14 px along `pushed` | 1.82 s -> RISING |
| RISING | 12 for 0.15 s | -> FLEEING from whoever hit, at least 2 s |
| RETURNING | run, then walk, to the nearest walk point | on it -> WALKING |

Every state on a roadway ends by itself within 4 s moving to a pavement: nobody rests on a road.
Opposite walkers keep 2 px to their right (`aside`); people do not collide with each other. A body
or stopped vehicle on the pavement: slide `aside` up to 10 px, else turn back after 3 s.

**As built** (#51): the pavement's clear room beside each walk point is measured with the map
(`walk_room.c`). Each person has one of four lanes in it, changes it for who comes or stands
there, and goes no faster than whoever is close before him; who waits or stands takes a free place
first, in rows, also on the corner's other pavements (`people_room.c`). They only choose:
on a narrow pavement the ways can all be the same.
**And** (#45): whoever goes somewhere is moved a little off the others in each step, never off
the pavement (`people_apart.c`); who stands stays. Who
gets no farther along its walk for 0.75 s keeps to one line for a while and is not pushed
(`_PC_BLOCKED`): two in each other's way used to change lines together, for ever. They stand away from the curb and clear of the
corner itself, where all pass, and at most four wait at a corner: others go another way. The
room beside a walk is up to 14 px, 3 px off the road, and 5 more near a corner. Who runs from
something that is past, or slow, runs along its pavement or back to it (`find_refuge`), not away
over the road.

## 4. Nobody is run over, and seeing a car come

**Guarantee (`people_push.c`, the last thing in `pc_step_world`, against the final poses):** every
person within 40 px of a vehicle (player, traffic, parked) or loose body is moved out of its
collider along the shortest way, widened by the person's radius. If that puts them in a building,
tree or post, try 16 places round the hull, nearest first, free of everything; if none, the vehicle
still wins and `PC_WORLD.crowded++`. Pushed with a relative speed of 20 px/s or more -> FALLEN and a
bump is recorded; slower -> shoved, FLEEING. A person has no health, no state that ends them and is
only removed beyond the cull radius. At 120 Hz the fastest car moves 3 px a step against a 4 px
radius: no tunnelling. Invariant tested after every step: no person's circle overlaps a vehicle.
People are drawn under vehicles, so this is also what keeps them visible.

**Prediction (`people_threat.c`, every step, box reject first: 192 x 49 pairs):** for a vehicle
faster than 15 px/s take its world velocity `u` (so a slide counts) and a second sample turned by
its yaw rate. `t = p.u/|u|^2` clamped to 0..1.2 s, `miss = |p - u t|`. It is a threat if `miss <
half width + radius + 6` and the braking it would need, `v^2 / 2 gap`, is over 45 px/s^2 (5 m/s^2):
traffic braking normally for a crossing scares nobody, the player bearing down does. Twice the
horizon with a smaller need -> WARY. Flee across the path to the nearer side ("turn to where it
leaps", DESIGN.md), unless a wall is within 20 px there; keep the side until blocked, re-aim every
4 steps: a player who steers after them makes them turn again, and the leap covers the last 0.45 s.

## 5. Traffic that adapts, without breaking the junctions

1. **Sees people** (`traffic_people.c`, called from `_pc_look_ahead`): a person on its path, widened
   6 px, is stopped for 14 px short; one within 10 px of the path on a roadway, or WAITING at an
   unsignalled crossing, caps it at 40 px/s. Also in REJOINING and while reversing.
2. **Crossings are conflicts, like turns.** `_pc_is_way_open` refuses a turn whose `turns` bit is in
   a crossing with `on > 0`, or wanted for over 1 s at an unsignalled one (courtesy). So a vehicle
   waits **before its stop line**, never on the junction for an exit crossing. One that already holds
   a turn keeps it; only rule 1 stops it, as for a wreck.
3. **People take a crossing** only if: with a light, the lamp of the crossed lanes is red now and
   still not green when they would arrive (`pc_get_lamp` at a later step); without, no vehicle
   reaches it within the crossing time + 1 s except those standing; and nobody **moving** holds a
   turn in `turns`. Turning traffic on green therefore yields to people on the parallel crossing.
4. **Deadlock guards:** signalled crossings are bounded by the cycle. Unsignalled: once `on > 0`
   for 5 s and a vehicle was `refused`, the crossing is `closed` to new people until one vehicle
   passes or 2 s. A person never stands on a road (section 3), so a holder is blocked for seconds,
   under `GIVE_UP`. `still`, `CHANGE_MIND`, `PATIENCE` and relocation keep working unchanged;
   `_pc_is_place_open` also refuses a place within 30 px of a person. Verify as CLAUDE.md asks:
   48 vehicles and 192 people for three minutes, every vehicle passes junctions, no contacts.
   **As built** (#51): with a light the crossing closes after 300 steps of keeping a vehicle, and
   people let one that stands at its line, to turn over it, go first at the start of their red. Not over
   an avenue (over 200 px), whose walk needs the whole red: there a vehicle may lose one green, not two. Before one
   that has stood 10 s at its line (20 s with a light) nobody starts, on any crossing that its lane
   turns over: its way has two or three, and they were hardly ever empty at once.
5. **Manners:** a per-car temper from its own `random` (speed 0.9-1.1, courtesy delay); a short horn
   (`horn_sound.c` already serves the traffic kept waiting) for a person who delays it over 3 s.

## 6. Density, spawning, budgets, atlases

- **Sight** = `620 / zoom` px from the camera (covers 21:9; the world cannot know the window).
  Spawn in `sight + 60 .. sight + 260`, biased ahead of a moving player like traffic; cull past
  `sight + 420`. Both always out of sight: no pop, no blend jump. At rest about 20-25 are in view.
- Spawn (`people_spawn.c`): up to 2 a step while `count < wanted`, on a walk point over 40 px from
  any vehicle and not on a crossing; kind from the cast by the slot's `random`.
- **CPU:** about 10k cheap pair tests a step, 24 thinkers a step, obstacle queries only for those
  off their walk. Draw: GPU one quad per shadow and per person, batched per atlas; CPU one
  `pc_draw_upright_part` each, no shadow, no tint. No draw cap (limits are never silent drops).
- **Memory:** world +0.6 MiB. Textures per cast kind: walk 4 MB (leap and tumble are in it) + run
  2 MB. Default cast 48 MB, the cap 60 MB; `person_art_load.c` loads only the cast at scene load
  (never mid-game), warns past 64 MB. `_beach` (12.3 MB each) is **not loaded** in this issue.
- **Web:** `cmake/web-assets.cmake` preloads only the cast's `person_*` files, read from the
  `people` line of `level.txt` as it reads the building table, plus `person_shadow.png`.

## 7. Emergency events (#46)

`include/pc/events.h`, `PC_WORLD.events`: `PC_EVENTS { uint32_t next_step, random; PC_EVENT now; }`,
`PC_EVENT { kind (NONE, AMBULANCE, FIRE, CHASE); int cars[3]; uint32_t began; uint16_t meet; }`.
Level line `events on` (absent: none, so old tests do not change).
- **Vehicles are traffic slots on duty.** An event borrows 1-3 cars that are out of sight (the
  relocation rules) and sets `PC_TRAFFIC_CAR.duty` (NONE, RESPONDER, FUGITIVE, PURSUER) and kind.
  Solver, damage, recovery, sound and drawing then work unchanged. It gives them back, repaired
  and repainted as citizens, once past the cull radius. One event at a time, every 60-150 s from
  its own `random`; no fitting route: try again in 5 s.
- **Cutting across the player:** take the junction the player's lane leads to (the next, or the one
  after if he would arrive in under 6 s); breadth-first over tracks from each lane 1000-1600 px
  away; choose a route that enters it from a **crossing** road and arrives when he does at 1.6x
  the lane speeds, then goes on at least 1600 px. A standing player gets one that passes his street.
- **Right of way (`event_way.c`):** a responder within 250 px of a junction pre-empts it: nobody is
  given a conflicting turn; it goes on red but enters only when no holder is on a conflicting turn,
  else slows to 40%. Cars ahead in its lane and oncoming within 300 px pull 6 px to the curb and
  stop; lanes are too narrow to pass inside, so the responder drives offset one lane to the left
  while that lane is clear in its sense. Blocked anyway: it queues with the siren; out of sight
  for 20 s: the event ends. People: a siren doubles the threat horizon, and nobody starts a
  crossing on its route within 400 px.
- **Chase:** a citizen kind as FUGITIVE (1.5x, reckless: runs reds when its sense is clear) and 1-2
  PURSUERs following 60-90 px behind on its route. Ends out of sight, or with the fugitive STUCK:
  the police stop behind it, beacons on for 20 s, and all leave by relocation.
- **As built** (it differs from the above): the lanes are 38 to 50 px wide, so a responder passes half way to the
  lane on its left, between those that pulled over and the oncoming ones; where there is no such room (parking on
  both sides, one lane, a boulevard's inner lane) who waits before it goes on, also at a red. A junction is kept for it
  from 450 px, for every turn but those from its own lane. After 4 s standing nobody waits for it, so that what
  blocks it can move. Fast, it steers at its line farther ahead and without the correction that the others have
  (`BACK`), which made it swing off the road (#51); it slows to change its line and where there is little room beside.
  Nose to nose with someone between two lines it backs away after 2 s. A fugitive who has not got 60 px away in 5 s,
  back and forth or standing, with the police near, is caught. One that found no way back tries again after 2 s, not 10. It meets the player at any junction 6 to 20 s ahead of him, the one where both arrive most
  nearly at once (within 2 s, and 1 s more after each failed try). Who stands gets one over the nearest junction. The
  lights are `<name>_lights_a.png` and `_b.png`, atlases as the body's, not `beacon.png`. Police cars of one chase blink by
  turns. The per-car temper and the horn for people were left out.
- **After the player (#153):** three offences within 30 s (a vehicle hit by his own speed, a person knocked down)
  bring a police car from out of sight, three more a second one. They follow the lanes to him and leave them near him.
  He escapes after 15 s with none within 600 px, or pays a fine of 30 once he has stood beside one for 2 s. No other
  event runs meanwhile. The numbers are at the top of `offences.c`, `wanted.c` and `pursuit_drive.c`.
- **More aggressive (#172):** after the van a police car accelerates faster than every delivery vehicle, takes curves
  faster, and from 160 px rams him again and again, some 40 px/s faster than he, cuts him off and slows before him
  (`pursuit_ram.c`). It does not push one who stands or lets go of the pedals. A scripted driver who flees for 150 s
  from 48 places in each of the four vehicles got away 103 times of 192 (145 before),
  and was caught 66 (25 before).
- **Art:** in `assets/sprites/` (`police*`, `fire_engine*`; format in `DESIGN.md`, "Vehicles"), with their rows in
  `pc_fleet`. Only one cell of a lights atlas is loaded; none are drawn on a wreck, or on a dented ambulance.
- **Audio needed:** seamless loops `siren_ambulance.ogg`, `siren_fire.ogg`, `siren_police.ogg` and
  `horn_fire.ogg`, from `art/audio/make_sounds.sh`; at most 2 of the 24 voices (`siren_sound.c`).

## 8. Tests (all `pc_game`, `CHECK`, no device)

- `walk_map`: city and shipped level: points on land, clear of buildings, trees, posts and roads;
  counts; every crossing's `turns` non-empty; each limit passed is told.
- `people`: two runs equal; no `people` line -> a world identical to one built without this code
  path; calm people never on a roadway outside CROSSING; nobody starts on the lanes' green; spawn
  and cull only beyond `pc_get_people_sight`; frames against DESIGN.md's table; every cast file there.
- `flee`: a car at 5 speeds and 8 angles, swerving after them, reversing, pinning one to a wall:
  the invariant after every step; straight at 100 px/s from 150 px the person is clear on arrival;
  a hit gives columns 13, 14, 15, 12, then running, then WALKING again within 8 s; count never drops.
- `crossings`: no turn taken over an occupied crossing, no person entering under a moving holder,
  nobody waits over 20 s, `closed` lets vehicles through; `junctions` and `map` rerun with 192 people.
- `events`: start and end beyond sight, the responder reaches the meeting junction within 2 s of the
  player, no contact with yielding traffic in a 3 minute run, determinism, an event while stuck ends.
- `scene`: draws people on the CPU renderer; upright copies equal people in sight.

## 9. Packages (in order; P2, P3 and P1b run in parallel after P1a)

| Package | Model | Owns (nobody else edits) |
|---|---|---|
| **P1a Foundation** | Sonnet | `pc/people.h`, `people_internal.h`, `walk_map.c`, `walk_corner.c`, `walk_cross.c`, `walk_point.c`, `people_table.c`, `people_frame.c`; edits `world.h`, `world_level.c`, `level_statement.c`, `level.h`, `bake_marks.c`, `level_internal.h`, `CMakeLists.txt`; `test_walk_map.c`. Lands **every** later file as a listed stub with its prototype, so no later package touches CMake or the shared headers |
| **P1b Picture** (same owner, after P1a) | Sonnet | `person_art_load.c`, `draw_people.c`, `draw_people_shadows.c`, the `drive_scene*.c` hooks, `cmake/web-assets.cmake`, `test_scene.c`, CLAUDE.md and DESIGN.md notes |
| **P2 People** | Sonnet, Opus review | `people_step.c`, `people_walk.c`, `people_spawn.c`, `people_threat.c`, `people_flee.c`, `people_fall.c`, `people_push.c`, one line in `world_step.c`; `test_people.c`, `test_flee.c` |
| **P3 Traffic** | Opus | `traffic_people.c`, `traffic_crossing.c` (both sides of the crossing protocol; P2 only calls `_pc_may_walk`, `_pc_enter_crossing`, `_pc_leave_crossing`), edits `traffic_sense.c`, `traffic_way.c`, `traffic_yield.c`, `traffic_recover.c`, `world_traffic.c`; `test_crossings.c`, `test_junctions.c`, `test_map.c` |
| **P4 Events (#46)**, after P3 | Opus for `event_way.c`, Sonnet rest | `pc/events.h`, `events.c`, `event_route.c`, `event_way.c`, `event_chase.c`, `siren_sound.c`, `draw_beacons.c`, `fleet.c` rows; then edits the traffic files P3 has released; `test_events.c` |

Each: `build-verifier` before done, `physics-reviewer` not needed (no solver change), `graphify update .`.

## 10. Open questions, with the default taken

1. Districts for the cast (DESIGN.md's "Where")? The level has no district names. **Default:** one
   cast per level; a `district` line later.
2. Beach, parks, sitting, swimming, couriers at doors? The beach is in section 11. **Default:** not in #45; the move and atlas
   tables already hold them, so it is data plus one `people_idle.c` later.
3. Jaywalking mid-block? **Default:** no; only crossings.
4. Crossings on a T's through road (no zebra painted)? **Default:** none, with a light or without.
5. The player's car in the air over a person (`car_z`)? **Default:** it still pushes; height ignored.
6. Texture memory, 48 MB for eight kinds, is a lot on the web. **Default:** keep full size as
   DESIGN.md says; if the page struggles, cut the default cast to 6 before halving pictures.
7. Do parked vehicles and loose bodies knock people down? **Default:** yes, by the same push rule.
8. A score or penalty for bumps? **Default:** none; `bumps` is only recorded.
9. People's voices or footsteps? **Default:** none: there are no files.
10. May the responder actually hit the player? **Default:** it brakes for him as traffic does, at
    half the kept distance: a near miss by design, a crash if he pulls out.
11. Fire engine longer than 62 px? **Default:** ask art for a short pumper.

## 11. The beach (#35), as built

- **Who:** the kinds with a beach atlas (`pc_is_bather`) live on the sand and in the shallows and
  never leave them; all others never go there. `PC_PEOPLE.cast` has the walkers first. Without a
  bather in the cast nothing changes, not one random number.
- **Where** (`people_beach.c`): `PC_BEACH` has the places for towels, found at load on a grid of 44
  px: level sand 20 px around, so no ramp nor the 60 px before its foot, no road, nothing under a
  pier or a bridge, 24 px from what stands, and a straight way to water they can swim in. 65% of
  the places have a bather, always the same ones, once they are near but out of sight, at most `MOST`
  (72) in all (`people_places.c`); walkers whom nobody sees give up their slot to them. A towel lies there as long as its owner is alive.
- **What they do:** `SUNNING` (stand, crouch, 15, 14, then 10 or 12, and back: `people_bathe.c`),
  `ROAMING` (on foot to the water, running one time in three, along the beach, or home) and
  `SWIMMING` (treading, then laps along the beach: `people_swim.c`). They step into the swimming
  pictures 8 px from the water's edge and keep 12 px to the deep sea. `swimmer`, in his ring, stands
  by his place and drifts. They find their way by looking 9 px ahead, round the towels of others.
- **Never run over:** `_pc_is_free` asks `_pc_is_beach` for a bather. The circle of who sits is
  9 px and of who lies or swims 17. Who lies sits up when something comes, and crouches 0.15 s before
  running. In the water nobody tumbles: they are pushed aside. Boats are movers for them alone, and
  nothing above the walls scares them. Traffic up there does not see them.
- **Drawn** at their own height, between the sand and the walls, with their towels and shadows; on a
  ramp, where only flight takes them, with the others.
- **Apart:** two in the water keep 22 px, half of each one's length. Round what is in the way they
  keep to one side (`round`), and after half a second without a way on they go elsewhere
  (`blocked`). Nobody stays at a place with a hull within 25 px: they go for a swim.
- **The cooks and couriers** appear within 170 px of a pizzeria, a market or a bakery cafe
  (`PC_PEOPLE.kitchens`), and then walk on as everybody.
- **The cast** is in `tools/map/build_level.py`. Memory: a walker 6.3 MB (a courier's `_free` pictures,
  6.3 more, are not loaded), `swimmer` 9.4, the others in swimwear 19.1. The shipped ten take 92 MB.
- **Left:** splashes, foam and ripple rings, couriers who go to a door and back with free hands,
  cooks who stay by their kitchen.
