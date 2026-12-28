# Gameplay: pizza delivery

Plan for the milestone "Gameplay: pizza delivery". The loop, the vans and the walking are built;
sections 6, 8 and 9 are the plan as it was. The numbers in sections 1 to 5 were tuned in #70 and
are those of the code. "Estimate" marks this plan's arithmetic. Second version: the
user decided that deliveries are counted, paid and timed, that pizzas are lost in crashes and in
the sea, that apartments and the beach order too, and that the player walks between delivery vans.

## 1. The loop

One state in `PC_WORLD.delivery.state`, stepped by `_pc_step_delivery` after `_pc_step_items`.

| State | The player | Leaves it when | To |
|---|---|---|---|
| `PC_JOB_NONE` | drives freely | the level has a pizzeria and an address | `TO_BASE` |
| `PC_JOB_TO_BASE` | has no pizzas; the guide points to the nearest pizzeria | on foot, he reaches its door when the pizzas are cooked | `LOADING` |
| `PC_JOB_LOADING` | has the pizzas, up to the van's capacity | he is over 60 px from the door: one order is drawn for each, and their clocks start | `DELIVERING` |
| `PC_JOB_DELIVERING` | the guide points to the open order with the least time left | an order is delivered (paid), runs out of time (closed, unpaid) or loses its pizza (section 4); with none open | `TO_BASE` |
| | has none aboard (the rest wait in a van that he left): the guide points to the nearest pizzeria | on foot, he reaches its door when the pizzas are cooked: the open orders are given up | `LOADING` |

- **Delivering:** for 1.5 s (`DROP_STEPS`) the van stands on the order's stop (under 3 km/h,
  nose, middle or tail over it, as `world_services.c` does), or the player on foot, pizza in hand,
  is within 14 px of the door (section 5). A beach order is delivered on foot only.
- Pizzas whose orders closed stay aboard, worth nothing, and are cleared by the next load.
- **Cooking:** pizzas take time. The ovens start on the next batch when a round is given out and at
  the start of the game; a batch is one van's worth, 4 s (`COOK_STEPS`) for each pizza, so the
  drive back counts. Until it is ready the pizzeria's door shows the oven, then a turning stack.
- **Taking them:** only on foot, at the door: all the pizzas at once, up to the van's capacity.

## 2. The delivery vehicles

| | `delivery_a` La Bola | `delivery_b` La Nonna | `delivery_c` La Caja | the pizza sedan |
|---|---|---|---|---|
| Pizzas | 3 | 5 | 8 | 2 |
| `mass` (kg) | 1200 | 1500 | 1800 | 1000 |
| `engine_force` (N) | 6000 | 6000 | 6300 | 6000 |
| Acceleration (Estimate, force / mass) | 5.0 m/s2 | 4.0 | 3.5 | 6.0 |
| `engine_power` (W), `drag` | 110000, 0.9 | 90000, 1.2 | 100000, 1.5 | 130000, 0.8 |
| Top speed (Estimate, power = drag v3 + rolling v) | 174 km/h | 148 | 142 | 193 |
| `friction`, `center_height` (m) | 1.0, 0.5 | 0.95, 0.5 | 0.9, 0.7 | 1.05, 0.45 |
| Tank at full throttle (s) | 300 | 420 | 240 | 300 |
| Damage taken (`armour`) | 1.0 | 0.7 | 1.0 | 1.2 |
| Paid for a pizza in time (`price`) | 14 | 11 | 10 | 16 |
| Pick it for | the steady choice, never far behind | rough driving: it forgives hits, so it keeps its pizzas | the most pay a trip, if driven gently and planned well | the fastest; the best pay a pizza, but fragile |

Which one earns the most was checked in #70 with a model of the drive (speeds by engine, drag and
curves over the lane graph, no traffic; the game's own draw and limits; 200 rounds a pizzeria, at
top cruising speeds of 50, 75 and 110 km/h: 12 cases). Driven without crashes the sedan earns the
most in 8 of them, La Bola in 3 and La Caja in 1 (the northern one at 50), by at most 5%. With one
crash every 90 s of driving, La Nonna wins them all at 8 m/s (its `armour` keeps every pizza); at
10 m/s La Bola wins 8 and La Caja 4. It is a model: play decides.

- There are four delivery vehicles. The fourth is the pizza sedan (#77): red with cream stripes,
  a spoiler and a slice on the roof, `delivery_d`. It was designed but has no atlases yet; the
  plain sedan in `art/retired/sedan/` is another car. It needs its kind in `pc_fleet`. Where this
  plan says "delivery van", the sedan counts too.
- The numbers are in `van_table.c`; the mass is `pc_fleet`'s, and `inertia` and the stiffnesses
  scale with it. `armour` multiplies the change of speed of a hit on the player's van, for its
  damage and for the pizzas it loses (section 4).

## 3. Delivery points

- **Buildings:** a base is a `pizzeria` (4 on the shipped level). An address is a `house`,
  `house_teal`, `house_ochre`, `villa`, `apartments`, `apartments_mint`, `apartments_blue`,
  `flats` or `flats_green` (293 there). `pc_get_stop` is the one place that says so.
- **The stop:** a rectangle before the door, out to a lane within 120 px (`MAX_WALK`) of the front
  wall. On a boulevard it reaches on across the median to the far lanes, so that no door needs a
  U-turn there. The door, where one on foot stands, is up to 28 px (`OUTSIDE`) from the wall, out from under
  the awning, but on the pavement: 4 px short of the kerb and at least 7 (`stop_door.c`). At a
  pizzeria the people keep 20 px off it where the pavement allows (`people_room.c`). Where
  something stands there, it moves along the wall or back toward it.
- **Never unreachable:** a building is kept only if a lane passes before it (a pizzeria, before
  any of its sides); `test_map` checks that every lane reaches every other. The shipped level has 4
  pizzerias, 256 addresses and 30 beach places. Measured over the lane graph, which never turns
  round, a drive is 1.6 times the straight line at the median and 4 times at the 99th in a hundred;
  turning round on streets, never on a boulevard, at most 3.3 times.
- **The beach:** the places are `PC_WORLD.people.beach.spots`, which exist already for the towels.
  A spot is kept for orders if he can walk in a straight line, at most 400 px (`BEACH_WALK`), from
  a lane to it and back, and it is 130 px from the last kept. The van stops above; the player
  walks down. About one order in five in reach is a beach's.
- **Found once, at load**, into `PC_WORLD.stops`: `PC_MAX_BASES` 8, `PC_MAX_ADDRESSES` 512,
  `PC_MAX_BEACH_ORDERS` 128; more is an error, as with every limit.
- **The draw:** on leaving the base, one place for each pizza, all different, between `NEAR` (600
  px) and `FAR` (3000 px) from that pizzeria in a straight line. With too few, `FAR` doubles; with
  fewer places than pizzas in the level, the load is capped.
- **Determinism:** `PC_DELIVERY.random`, its own generator (`_pc_get_random`), advanced only by
  the draw. `pc_init_world` gives it a constant; `pc_seed_delivery(w, seed)` lets the scene
  choose another before the first step, so the seed is one of the world's inputs.

## 4. Pay, time and loss

- **Time:** the orders are put in a round, nearest first from the base, then nearest from the
  last, in straight lines. Order i's limit is the drive along the lanes up to it (`delivery_drive.c`:
  px, never turning round) / `PACE` 115 px/s (46 km/h), plus `SPARE` 13 s for each order
  up to and with it, plus, for each beach up to and with it, the walk down and back at 48 px/s
  (`ON_SAND`) and 4 s (`BOARD`). All clocks start on leaving the base. A fuller van has longer
  last limits, never shorter first ones. While the limits were of the straight lines, whose drives
  are 1 to 5 times as long, the model above was late with up to 42% of the orders at 50 km/h, and
  now with at most 8% (at 75 km/h: 32% and 3%).
- **Pay:** the van's `price` for each pizza delivered in time (section 2), plus a tip of up to 5 by
  the share of the limit that was left, rounded down. `PC_DELIVERY.money` and `delivered`
  grow. Out of time, the order closes and pays nothing; only the fine below is ever charged.
- **Crashes:** each hit of `PC_WORLD.hits` on `PC_HIT_CAR` whose change of speed (times `armour`)
  is `LOSS_FROM` 6 m/s (22 km/h into a wall) or more loses one pizza, and one more for each 6 m/s
  above. A hit under it loses none; `damage.c`'s `HARMLESS` is 2.5. The order with the least time
  left closes with each pizza. Read the hits in the step, after `_pc_step_bodies`.
- **Sinking and the tow:** all pizzas and all orders are lost, and the state is `TO_BASE`. On a
  boat, or sailing with the `helm`, nothing is lost. `_pc_step_water` and `_pc_tow_player` tell
  the delivery themselves: `PC_WORLD.sunk` alone does not say which it was.
- **On foot:** knocked down by a vehicle, one of the pizzas in hand is lost, with its order.

**From the van** (issue #149, over what is said above of a van that stands on a stop): a press of the horn inside the mark's circle throws the box to the door or to the beach's towel, without stopping. One box a press, the order with the least time left first. On foot the door still works as before.

- **Fine:** caught by the police after hitting too much, the player pays 30, or what he has (`wanted.c`; `pedestrians.md`, section 7).

## 5. On foot

The van stays `PC_WORLD.car`: standing, solved, damaged and fuelled as now, with no controls.
The player is `PC_WORLD.walker`, a `PC_PERSON` (a courier's kind) plus `seat` and `z`, so that the
people's states, frames and drawing serve him: not a body, never in the solver, as they are.

| | Rule |
|---|---|
| Key | F and the gamepad's top button, one request, `PC_INPUT.seat`. In the van: a boat in reach boards it, as now; else he gets out. On foot: a delivery van in reach, he gets in. |
| Getting out | Under 3 km/h, on the land, not aboard, afloat or in the air. He stands beside the driver's door (left, `y < 0`), or the other side if that is not free; with neither, nothing happens. He carries all the pizzas aboard: the picture shows a taller stack the more there are (1, 2 or 3, 4 or more), and `_free` with none. |
| Getting in | Within `REACH` 24 px of the side of his van, or of a parked delivery vehicle. No other vehicle. The pizzas in hand go aboard, as many as fit. |
| Another van | The parked one and `PC_WORLD.car` change places: `pc_set_player_van` for its kind, and his old van takes its slot of `PC_WORLD.parked`, so the count never changes. Fuel and damage stay with each van, and the pizzas that the player carries come along; those that do not fit stay in the old van: `parked_damage` has the damage; new `parked_fuel[]` and `parked_pizzas[]` the rest. Orders stay open while their pizzas wait in a van left behind, until their time is out or, with none aboard, the next load is taken. |
| Where the vans stand | `parked delivery_*` lines beside each pizzeria, written by `tools/map` (the shipped level has nine, a pair by each pizzeria and a third by the first, and one by the start; 14 parked in all, of `PC_MAX_PARKED` 16). A van is left where he gets out. |
| Controls | He walks (18 px/s) the way held on the screen, and runs while Shift or the pad's lower or right button is held (with boxes 96 px/s the woman and 76 the man; free 108 and 92). No handbrake, horn or items. |
| Camera | `pc_update_camera` follows a stand-in `PC_VEHICLE` at his place and heading, nearer by 1.5; it does not turn while he is on foot, so that a key is always the same way on the screen; in the van it turns again. `pc_get_player_place` gives the walker or the van, for the guide, the sound's listener and the people's sight. |
| Collisions | Moved out of buildings, props, rails, vehicles and people after his step, with the people's own search (`_pc_is_free`, `_pc_find_obstacles`). |
| Vehicles | The traffic stops and slows for him as for people (`traffic_people.c` looks at one more). A vehicle that still hits him knocks him down (the people's fall and rise), and he loses one pizza. People walk around him as around each other; they do not flee him. |
| Heights | He is at the land's height where he stands (`pc_get_height`). A step up or down of at most `CLIMB` 30 px (a beach's wall, some 24) is passed; a higher one, such as a sea wall, stops him. Ramps, mounds and piers as land. |
| Water | The shallows (`PC_SHALLOWS`) slow him to a walk; the deep sea stops him like a wall. He never swims or sinks. |
| Delivering | With a pizza in hand, within 14 px of an order's door or beach spot, for 1.5 s. |

- **The engine:** it stops when the player gets out and starts when they get in, with its sound.
  Getting in takes 1 s (`PC_START_STEPS`) before the vehicle answers the controls. It needs
  a sound for the start and one for the stop (`art/audio/make_sounds.sh`), and `engine_sound.c`
  silent while the walker is on foot.
- **#62 (doors, getting in and out):** done. The two middle seats of `walker.seat` last some
  1.35 s out and 1.6 s in, with the door's and the person's frames (`walker_sequence.c`), and the
  controls are ignored meanwhile.
- **Art that exists:** `person_courier_man`, `_woman`, with `_free` and `_run`. The shipped
  level's cast is full (`PC_MAX_CAST` 10) and has no courier: load the player's apart from it.
- **A van left on a lane** is gone round (`traffic_pass.c`): over the other lane or else by the
  curb, decided on its lane, on the turn into it or at the line before that; who stood too near
  behind it backs away first, and one knocked beside it drives on from where it is. Measured over
  10 minutes at 18 stops: without this the queue stood for as long as the van did. With it the
  queue does not grow (at most 5 vehicles stand over 30 s at once). Where there is little room
  beside the van fewer get by, and the others take another way. One case stayed stuck: on a
  one-way lane a fire engine on a call waited behind the van for all of 30 minutes, with the player
  beside it: it is 22 px wide and there is no room. Once he is far away it is moved like any other
  that stands for a minute.

## 6. Integration

**`pc_game`, no SDL** (each file about 150 lines or less):

| File | What |
|---|---|
| `include/pc/delivery.h` | `PC_JOB_STATE`, `PC_STOP`, `PC_STOPS`, `PC_ORDER`, `PC_DELIVERY`, limits, `pc_get_stop`, `pc_seed_delivery`, `pc_get_delivery_target` |
| `include/pc/van.h`, `van_table.c` | `PC_VAN`, `pc_get_van`, `pc_set_player_van` |
| `stop_find.c`, `world_stops.c` | which buildings and their stops; filled by `pc_apply_level` |
| `stop_beach.c` | which beach spots take orders |
| `delivery_orders.c`, `delivery_round.c` | the draw; the round and its limits |
| `world_delivery.c`, `delivery_pay.c`, `delivery_loss.c` | the loop; pay and expiry; crashes, sea and tow |
| `include/pc/walker.h`, `walker_step.c`, `walker_block.c`, `walker_seat.c`, `walker_hit.c` | moving; walls, heights and water; in, out and the swap; knocked down |

- `PC_WORLD` gains `stops`, `delivery` (`state`, `pizzas`, `orders[PC_MAX_PIZZAS]` each with
  place, `limit` and `left` in steps, `money`, `delivered`, `random`, and `loaded`, `dropped`,
  `lost`, `late` for the step in which they happen, as `sunk` is), `walker`,
  `parked_fuel` and `parked_pizzas`. Plain data: a copy is a whole world.
- **Level format:** no new words; the map tool writes more `parked` lines. **Traffic:** only
  `traffic_people.c`. **Items, fuel, services:** the van's alone; unchanged but for the tank.

**`pc_demo`:**

- `draw_delivery.c`: a marker on the ground at the target, drawn with the items, and an arrow at
  the window's edge when it is out of sight, with the distance in metres. A closed order's goes.
- `draw_instrument.c`: pizzas aboard and capacity, the money, and (#27) the time left of the
  guide's order on the counter under `shutter.png`, red in its last 10 s.
- `draw_people.c` draws the walker as one more person; `drive_scene.c` notes F as `PC_INPUT.seat`.

**Art** (each in `DESIGN.md` first; until then plain shapes and the bitmap font): ground markers
for base, door and beach; edge arrows; pizza and money icons; sounds for a load, a delivery, a
lost pizza and an order out of time.

**Tests** (`test_delivery`, `test_walker`, `pc_game`): on the shipped level every pizzeria has a
stop, and the numbers of addresses and beach orders are fixed in the test; each stop holds a
lane's point; a van loads to its capacity; orders differ, lie in the ring, and agree on two runs
with one seed; limits grow along the round; pay in time, none late; a hard hit loses one pizza
and a soft one none; the sea and the tow lose all; the walker stops at buildings, sea walls and
deep water, passes a beach's wall, reaches every beach order from its lane, gets in only delivery
vans, and a swap keeps each van's fuel, damage and pizzas; traffic stops for him. `test_scene`
draws a frame in each state on the CPU.

## 7. Open decisions

1. **Does `boat_pizza` count as a delivery vehicle?** The user names four delivery vehicles: the
   sedan and the three vans. Today any boat that is not a ship is boarded
   with the van, which stays the vehicle and keeps its pizzas, and the walker cannot board.
   Recommend that for this milestone, and deliveries from the pizza boat to piers and beaches as
   a later one.
2. **A lost or late pizza costs nothing but its pay.** Recommend so: money that can fall needs a
   meaning for zero. Alternative: charge the pizza's cost.
3. **What money is for.** Nothing yet. Recommend a total that is shown; unlocking vans or paying
   for fuel and repairs once the numbers are tuned.
4. **The end of a game.** None: rounds go on. Recommend adding a shift (a fixed time, or a number
   of rounds) with #60's menus, where a result can be shown.
5. **Terraces, hotels and offices as addresses.** Recommend not yet.
6. **Vans away from the pizzerias.** Recommend only beside them at first; elsewhere they would
   need a marker to be found.
7. **Seed:** recommend from the clock at the start; the tests keep the constant.
8. **Guide:** recommend marker and edge arrow; the hidden instrument with the map later.

## 8. Issues, in order

The order to work in is section 9's, which replaces this one.

1. **#65 Deliver pizzas with La Bola** (existing; body changes). Addresses are also apartments
   and flats, deliveries are counted, and the pizzas are taken from an icon at the pizzeria. Still no time, pay, loss or walking.
   - Done when: as now, plus "apartments and flats are marked too" and "the count of delivered
     pizzas is shown as text". Depends on nothing.
2. **Pay each delivery and give it a time limit** (new). The round, the limits, pay, tips and
   orders that close, shown as text.
   - Done when: every order has a limit that grows along the round; one in time pays and tips; a
     late one closes unpaid; the guide follows the least time left. Depends on #65.
3. **#27 Show the delivery time on the instrument** (existing; add to the milestone). Its "done
   when" holds; add "it shows the guide's order, red in its last 10 s". Depends on 2.
4. **Lose pizzas in crashes, in the sea and on the tow** (new).
   - Done when: a hit of 6 m/s loses one pizza and its order; a soft one none; sinking and the
     tow lose all; a boat and the helm lose none. Depends on #65.
5. **#66 Give each delivery van its own numbers** (existing; unchanged, plus "`armour` also
   counts for lost pizzas"). Depends on #65; 4 if it is in.
6. **Walk: get out of the van and back in** (new). Section 5 without the other vans and the beach.
   - Done when: F puts the courier beside the door and back in; he walks, runs, stops at walls,
     buildings and deep water; the traffic stops for him and a hit knocks him down; a pizza
     carried to a door delivers; boats board as before. Depends on #65; #16 merged.
7. **#67, new title "Get into another delivery van"** (existing; body replaced). Parked delivery
   vans beside each pizzeria; on foot, F by one makes it the player's and leaves the old one
   parked, each with its fuel, damage and pizzas. The keys 1 to 3 are dropped; #60's screen may
   choose the first van.
   - Done when: each van can be taken and driven with its numbers; no other vehicle can; a swap
     and back keeps both vans' state. Depends on #66 and 6.
8. **Deliver to the beach** (new). Beach spots as orders, on foot only, with their marker.
   - Done when: beach orders appear among the others; each is reached on foot from its lane; the
     extra time is given. Depends on 2 and 6.
9. **#62 Animate the doors, and the player getting in and out** (existing; outside the milestone
   or last in it). Add: "the sequence is `walker.seat`'s two middle states". Depends on 6.
10. **#68, new title "Show the pizzas and the money on the instrument"** (existing; adds the
    money, and sounds for a lost pizza and a late order). Depends on 2 and 4.
11. **#69 Draw the delivery markers, arrows and icons** (existing; adds the beach marker and the
    money icon). Depends on 8 and 10.
12. **#70 Tune the deliveries on the shipped map** (existing; adds `PACE`, `SPARE`, the pay,
    `LOSS_FROM`, the walker's speeds, and "a van left on a lane does not lock the traffic").
    Depends on all the others but #62 and #69.
13. **Pizzas take time to cook** (new). The ovens of section 1.
    - Done when: the icon appears only when the batch is cooked; a player who is slow to come back
      does not wait. Depends on #65.
14. **#77 Finish the pizza sedan** (new). Its model into `art/`, damage looks and atlases.
    - Done when: it is drawn in the game, damaged too. For the art session; #66 gives it its
      numbers.

## 9. Work list

**Decided** (the owner, confirmed): the game starts with the player on
foot, who must get in, and gets out to collect the pizzas; boxes do not slow the player; the
courier, a woman by default or a man, is chosen when the game opens; doors move by themselves,
and the passenger's is used when traffic is in the way; while cooking there are both the oven and
a COOK sign. Where sections 1, 5 and 7 differ, these hold. So walking comes right after the first
delivery, and driving over the pizza icon is only a step on the way.

| Phase | Engine | Art, at the same time |
|---|---|---|
| 1. Pending | #51, #26 | #59, #16, #77, then #60 and #61 |
| 2. First delivery | #65, then #74 (with the engine's sounds) | box stacks and getting-in poses, #78, oven and COOK sign |
| 3. Rules | #72, #27, #73, #76, #66, #67 | #69, test stills of the doors and then the doors |
| 4. Complete | #75, #68, #62, #79 | the sedan's doors, fixes |
| 5. Close | #70, #28, #18, unit tests, pull request into `main` | last review |

- #65 starts when #51 and #26 are done, without waiting for art: plain shapes serve.
- What does wait for art: #62 the doors; the sedan in #66 and #67, #77; #79, #60.
- #78 (the spinning boxes) is the one pizza pickup: no separate pizza picture is needed for it.
- #49 stays postponed. #28 comes last, since a measurement before the gameplay goes stale.
- Unit tests run in phase 5, so the issues that ask for a passing test close then.

