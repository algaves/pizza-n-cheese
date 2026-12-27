# Gameplay: pizza delivery

Plan for the milestone "Gameplay: pizza delivery". Nothing here is built yet. It comes after the
open work (#16, #18, #26, #28, #51, #59 to #62). "Proposal" marks numbers to tune; "Estimate"
marks this plan's arithmetic. Checked against `release/v0.0.1` at 2f4bb68.

## 1. The loop

One state in `PC_WORLD.delivery.state`, stepped by `_pc_step_delivery` after `_pc_step_items`.

| State | The player | Leaves it when | To |
|---|---|---|---|
| `PC_JOB_NONE` | drives freely | the level has a pizzeria and at least one address | `TO_BASE` |
| `PC_JOB_TO_BASE` | has no pizzas; the guide points to the nearest pizzeria | he stands on a pizzeria's stop | `LOADING` |
| `PC_JOB_LOADING` | stands there; one pizza every `LOAD_SECONDS` up to the van's capacity; may change van (section 2) | he leaves the stop with at least one pizza: one address is drawn for each pizza | `DELIVERING` |
| | | he leaves with none | `TO_BASE` |
| `PC_JOB_DELIVERING` | the guide points to the nearest open order | he stands on an order's stop for `DROP_SECONDS`: one pizza less, `delivered` one more | stays, or `TO_BASE` with none left |

- "Stands" is what the services use: under 3 km/h (`STANDING` in `world_services.c`), with his
  nose, middle or tail over the stop, on the land (not aboard, afloat or in the air).
- Choosing the vehicle is not a state of the world: the game starts in La Bola, and the van is
  changed while `LOADING` with no pizza aboard. The selection screen of #60 calls the same function.
- Sinking and the tow (`PC_WORLD.sunk`) change nothing in the first version: the pizzas stay.
- Proposals: `LOAD_SECONDS` 0.5, `DROP_SECONDS` 1.5.

## 2. The vans (proposals)

| | `delivery_a` La Bola | `delivery_b` La Nonna | `delivery_c` La Caja |
|---|---|---|---|
| Pizzas | 3 | 5 | 8 |
| `mass` (kg) | 1200 | 1500 | 1800 |
| `engine_force` (N) | 6000 | 6000 | 6300 |
| Acceleration (Estimate, force / mass) | 5.0 m/s2 | 4.0 | 3.5 |
| `engine_power` (W), `drag` | 110000, 0.9 | 90000, 1.2 | 100000, 1.5 |
| Top speed (Estimate, power = drag v3 + rolling v) | 174 km/h | 148 | 142 |
| `friction`, `center_height` (m) | 1.0, 0.5 | 0.95, 0.5 | 0.9, 0.7 |
| Tank at full throttle (s) | 300 | 420 | 240 |
| Damage taken (`armour`) | 1.0 | 0.7 | 1.0 |
| Pick it for | short, fast runs; the easiest to drive | long runs and rough driving: it forgives hits and seldom refuels | the most pizzas a trip, if you drive it gently |

- La Bola is today's van to the number, so nothing that is tuned or tested now changes.
- Where the numbers live now: `engine_force` and `engine_power` in `init_arcade_handling`
  (`world_init.c`); `friction`, `drag` and `center_height` in `pc_init_handling`; `mass` in
  `pc_fleet` (all three are 1200); the tank is `TANK_SECONDS` in `world_step.c`; damage has no
  number per vehicle (`FULL_DAMAGE` in `damage.c` is for all).
- New: `pc_vans[3]` (`pc/van.h`, `van_table.c`), one row a van with the fields above but mass.
  Mass goes in `pc_fleet`, which `pc_init_world` already reads; a heavier van also loses less
  speed in a crash, so it is hurt less with no new code. Scale `inertia` and the stiffnesses with
  the mass as `_pc_get_traffic_handling` does, so that only `friction` and `center_height` change
  how it corners. `armour` multiplies the change of speed given to `pc_add_damage` for
  `PC_HIT_CAR` in `world_hits.c` and `boat_hits.c`.
- `pc_set_player_van(PC_WORLD *, PC_FLEET_KIND)` builds the collider where the van stands
  (`_pc_stand_vehicle`), sets `handling` (arcade overrides, then the row) and `car_damage.kind`,
  and keeps the fuel's fraction and the damage.
- The player's kind is `car_damage.kind` already for the tow, the services and the items, but
  `PC_PLAYER_KIND` is written in `world_water.c` (`_pc_put_player`), `boat_board.c`,
  `boat_hits.c`, `world_traffic.c`, `draw_world.c`, `draw_shadows.c`, `draw_hull.c`,
  `draw_decks.c` and `vehicle_art_load.c`. Those must read the world's. The atlases of all three,
  with their dented and wrecked looks and shadows, are in `assets/sprites/`.

## 3. Delivery points

- **Which buildings:** a base is a building whose look is `pizzeria` (4 on the shipped level); an
  address is one whose look is `house`, `house_teal`, `house_ochre` or `villa` (66 + 56 + 43 + 5).
  One function says so, `pc_get_stop`, as `pc_get_service` does for garages.
- **The stop:** a rectangle before the door, like a forecourt (`middle`, `front`, `right`, `from`,
  `to`, `half_width`: reuse `PC_SERVICE`'s fields and `pc_get_service_offset`). `front` is the
  building's facing (angle 0 faces south). `from` is the wall. Walk along `front` from the wall up
  to `MAX_WALK` (proposal 60 px; the map tool sets fronts 21 px from the road's edge) with
  `pc_find_road`; `to` is that road's centreline, `half_width` half the building's width.
- **Never unreachable:** a building is kept only if a track point of a lane of
  `PC_TRAFFIC_MAP` lies in its stop. The traffic drives there, and `test_map` checks that every
  lane reaches every other, so the van can always get to it. A building with no such road is no
  address; a pizzeria with none is an error of `pc_apply_level` (fix it in `tools/map/places.py`).
  The player may also pull off the lane onto the 21 px before the wall.
- **Found once, at load:** `pc_apply_level` fills `PC_WORLD.stops` after the traffic map.
  `PC_MAX_BASES` 8, `PC_MAX_ADDRESSES` 256; more is an error, as with every other limit.
- **The draw:** on leaving the base, one address for each pizza, all different, from those between
  `NEAR` (proposal 600 px) and `FAR` (proposal 3000 px) from that pizzeria in a straight line. With
  too few in the ring, `FAR` doubles until there are enough; with fewer addresses than pizzas in
  the whole level, the load is capped at their number.
- **Determinism:** `PC_DELIVERY.random`, a generator of its own (`_pc_get_random`, as the
  traffic's and the events' have), advanced only by the draw. `pc_init_world` gives it a constant,
  so a test's two runs agree; `pc_seed_delivery(w, seed)` lets the scene choose another before the
  first step. The seed is then one of the world's inputs.

## 4. Integration

**`pc_game`, no SDL** (each file about 150 lines or less):

| File | What |
|---|---|
| `include/pc/delivery.h` | `PC_JOB_STATE`, `PC_STOP`, `PC_STOPS`, `PC_DELIVERY`, the limits, `pc_get_stop`, `pc_seed_delivery`, `pc_get_delivery_target` |
| `include/pc/van.h`, `van_table.c` | `PC_VAN`, `pc_vans`, `pc_set_player_van` |
| `stop_find.c` | which buildings, and a stop from a building and the road network |
| `world_stops.c` | `_pc_add_stops`, called by `pc_apply_level`: keeps those with a lane, tells of the limits |
| `delivery_orders.c` | the draw |
| `world_delivery.c` | `_pc_step_delivery`: the table of section 1 |

- `PC_WORLD` gains `PC_STOPS stops` (bases, then addresses) and `PC_DELIVERY delivery`: `state`,
  `pizzas`, `orders[PC_MAX_PIZZAS]` (indices of addresses, -1 when done), `base`, `standing`
  (steps on the stop), `delivered` (total), `random`, and `loaded` and `dropped`, true for the
  step in which it happened, for the scene (as `sunk` is). Plain data: a copy is a whole world.
- `pc_get_delivery_target(w, out)` gives the stop the guide points to (nearest base, or nearest
  open order), or false. The drawing and the tests both use it.
- **Level format:** no change. Stops come from the buildings and the roads.
- **Traffic:** no change. A van that stands on a lane makes the traffic queue and sound its horn
  (`horn_sound.c` does that today); the stops are short. Watch it at the pizzeria, where loading
  La Caja takes 4 s; if it annoys, the map tool gives pizzerias a forecourt like a garage's.
- **Items, fuel, services, damage:** unchanged but for `TANK_SECONDS` and `armour` above.

**`pc_demo`:**

- `draw_delivery.c`: a marker on the ground over the target's stop, drawn with the items (under
  the vehicles, never turned), and, when the target is out of sight, an arrow at the window's edge
  toward it with the distance in metres (9 px = 1 m) in the bitmap font. Window pixels, after the
  scene, like the instrument. This is the guide proposed for the first version: it needs no map.
- `draw_instrument.c`: pizzas aboard over capacity, beside the gauges. The counter under
  `shutter.png` stays closed until #27.
- `drive_scene.c`: keys 1, 2, 3 call `pc_set_player_van` while `LOADING` with no pizza (until
  #60's screen exists); it reads `loaded` and `dropped` in `step_scene` for a sound.

**Art** (each needs its entry in `DESIGN.md` first; until the files exist, the marker and arrow
are plain shapes through `pc_draw_geometry` and the count is text):

- `assets/icons/stop_base.png`, `stop_house.png` and shadows: the ground markers.
- `assets/hud/guide_base.png`, `guide_house.png`: the edge arrows. `assets/hud/pizza.png`: the
  count's icon, lit and unlit.
- One sound for a pizza loaded and one for a delivery (`art/audio/make_sounds.sh`).

**Tests:** `test_delivery` (`pc_game`). On the shipped level: every pizzeria has a stop; the
number of addresses, fixed in the test; every stop holds a lane's point and no building or prop
stands on that point; a van put on the base loads to its capacity and no more; orders are
different, within the ring, and the same on two runs with one seed, other with another; a van put
on each order in turn delivers all and the state returns to `TO_BASE`; moving through a stop
delivers nothing; a tow keeps the pizzas. `pc_set_player_van`: collider, mass and capacity of
each, place and damage kept. On a level with no pizzeria the state stays `NONE`. `test_scene`
draws a frame in each state on the CPU. `tests/city.txt` has neither pizzeria nor house: leave it.

## 5. Open decisions

1. **Time limit.** Recommend none that fails a delivery in the first version. Time each round
   (leaving the base to the last drop) and show it with #27 afterwards; a limit can then be set
   from measured times.
2. **Score or money.** Recommend only the count of pizzas delivered for now. Tips by time or by
   the van's state need decision 1 first.
3. **Pizzas lost in crashes, sinking or a tow.** Recommend not yet: it punishes before the driving
   and the guide are tuned. If wanted later, lose one a crash over the dented threshold.
4. **Flats, apartments and terraces as addresses.** The request says houses; houses and villas are
   170 places. Recommend houses and villas only, and add
   the other names to `pc_get_stop` if downtown feels empty.
5. **The guide.** Recommend marker and edge arrow. The hidden instrument with the map
   (`PC_INSTRUMENT.with_map`) could show the stops later, at the cost of its drawing on the CPU.
6. **Which base.** Recommend any of the four pizzerias, the guide pointing to the nearest.
7. **Seed.** Recommend the scene seeds from the clock at start, so each game differs, and the
   tests keep the constant. Alternative: always the same orders, good for comparing times.
8. **Order of the deliveries.** Recommend free: all orders open at once. A fixed order is simpler
   to read on screen but takes away the route planning that makes capacity matter.
9. **Changing van.** Recommend free at any pizzeria, when empty. Unlocking vans by deliveries made
   is an extra for after decision 2.
10. **The courier.** Recommend the timer on the stop now; the courier walking to the door
    (`person_courier_*` exist) after #16 and #62.

## 6. Issues, in order

1. **Deliver pizzas with La Bola.** Find the bases and addresses and their stops at load, run the
   loop of section 1 with a capacity of 3, and guide the player with a plain marker and an edge
   arrow. This is the first playable delivery.
   - Done when: the game starts pointing to a pizzeria; standing there loads 3 pizzas; three houses
     are marked, and standing before each delivers; the guide returns to the pizzeria.
   - `test_delivery` passes without the van checks; no warning; both renderers draw the guide.
   - Depends on: nothing in this milestone. May land as two pull requests: stops, then the loop.
2. **Give the three vans their numbers.** Add `pc_vans` and `pc_set_player_van`, the masses in
   `pc_fleet`, the tank and `armour`, and make everything that names `PC_PLAYER_KIND` read the
   world's kind. Capacity comes from the table.
   - Done when: a world set to each van drives, sinks, is towed, boards a boat and is drawn as that
     van; La Bola's traces and tests are unchanged; `test_delivery` checks each van.
   - Depends on: 1. Run `physics-reviewer` on it.
3. **Choose the van at the pizzeria.** Keys 1 to 3 while loading with no pizza aboard, and a line
   of text that says so.
   - Done when: the van changes in place, keeping fuel and damage; it cannot change with pizzas.
   - Depends on: 2. The selection screen itself belongs to #60 and replaces the keys.
4. **Show the pizzas on the instrument.** Pizzas aboard and capacity beside the gauges, and a
   sound for a load and for a delivery.
   - Done when: the count follows the world on both renderers and after a resize; silent with no
     file.
   - Depends on: 1; the pictures of 5 if they are there, else text. #27 is not part of it.
5. **Draw the guide's pictures.** Describe the markers, arrows and the pizza icon in `DESIGN.md`,
   make them, and use them in place of the plain shapes.
   - Done when: the files are in `assets/`, in the web preload, and drawn; no file, plain shapes.
   - Depends on: 1 and 4. For the art session.
6. **Tune the deliveries on the shipped map.** Play each van from each pizzeria; set `NEAR`, `FAR`,
   the times and section 2's table; have `tools/map/check_level.py` report pizzerias and houses
   with no stop.
   - Done when: each van has a run where it is the best choice; no address needs a U-turn on a
     boulevard to reach; the numbers in this plan match the code.
   - Depends on: 2 and 3.
7. **After the milestone's core, if decided:** delivery time (#27, decision 1), the courier at the
   door (decision 10, after #16 and #62), stops on the map (decision 5).
