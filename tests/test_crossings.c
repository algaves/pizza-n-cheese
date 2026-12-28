/*
 * People and traffic at crossings, with people moved by hand: only the traffic
 * is stepped, not the people's own rules.
 */
#include <string.h>

#include "check.h"
#include "pc/timestep.h"
#include "pc/world.h"
#include "read_level.h"

#include "people_internal.h"

#define SECOND 120 /* steps */
#define CROSS 6.0f /* s that a person takes */
#define PACE 18.0f /* pixels/s */
#define LATE 1.5f  /* s into the green that the last may be on it */

static PC_LEVEL level;
static PC_ROAD_NETWORK network;
static PC_WORLD world;
static char text[PC_MAX_LEVEL_BYTES + 32];

static PC_TRAFFIC *const traffic = &world.traffic;
static PC_PEOPLE *const people = &world.people;

static void start(int cars)
{
    level.traffic_count = cars;
    pc_init_world(&world);
    CHECK(pc_apply_level(&world, &level, &network) == NULL);
    CHECK(traffic->count == cars);
    memset(people->all, 0, sizeof(people->all));
    people->count = 0;
}

static void step_traffic(void)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(&world);
    const float dt = (float)(PC_STEP_MS / 1000.0);

    _pc_drive_traffic(&world, &map, dt);
    _pc_step_bodies(&world, &map, dt);
}

/*
 * A turn over the crossing, from other lanes than those it crosses if it has
 * lights; or -1.
 */
static int find_turn(const PC_CROSSING *c)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    int i;

    for (i = map->lane_count; i < map->track_count; i++) {
        const PC_TRACK *t = &map->tracks[i];

        if (t->junction == c->junction && (c->turns >> t->turn & 1) &&
            (c->controller < 0 || map->tracks[t->from].phase != c->phase)) {
            return i;
        }
    }
    return -1;
}

/* The first crossing with, or without, lights that has such a turn. */
static int find_crossing(bool lit)
{
    int i;

    for (i = 0; i < people->map.crossing_count; i++) {
        const PC_CROSSING *c = &people->map.crossings[i];

        if ((c->controller >= 0) == lit && find_turn(c) >= 0) {
            return i;
        }
    }
    printf("no crossing to test\n");
    exit(EXIT_FAILURE);
}

static void place_person(int index, int crossing, float along,
                         PC_PERSON_STATE state)
{
    PC_PERSON *p = &people->all[index];
    PC_VEC2 way;

    *p = (PC_PERSON){0};
    p->alive = true;
    p->way = 1;
    p->walk = p->next = people->map.crossings[crossing].walk;
    p->state = (uint8_t)state;
    p->along = along;
    pc_get_walk_point(&people->map, p->walk, along, p->place, way);
    p->before[0] = p->place[0];
    p->before[1] = p->place[1];
}

static float get_length(int crossing)
{
    return people->map.walks[people->map.crossings[crossing].walk].length;
}

/* With lights: only when the lanes have red until they are almost over. */
static void test_lamps(void)
{
    const int c = find_crossing(true);
    const PC_CROSSING *crossing = &people->map.crossings[c];
    uint32_t step, i;
    int may = 0;

    traffic->cars[0].held_count = 0;
    for (step = 1; step < 40 * SECOND; step += 7) {
        traffic->step = step;
        /* As long as a green and both its reds: never. */
        CHECK(!_pc_may_walk(&world, c, 14.0f));
        if (_pc_may_walk(&world, c, CROSS)) {
            may++;
            for (i = 0; i <= (uint32_t)((CROSS - LATE) * SECOND); i++) {
                CHECK(pc_get_lamp(crossing->controller, crossing->phase,
                                  step + i) == PC_LAMP_RED);
            }
        }
    }
    CHECK(may > 0);
}

/* Not before one that has the turn and moves, nor what goes out of control. */
static void test_vehicles(void)
{
    const int c = find_crossing(false);
    const PC_CROSSING *crossing = &people->map.crossings[c];
    PC_TRAFFIC_CAR *car = &traffic->cars[0];
    PC_VEC2 at, way, across;

    traffic->step = 1000;
    car->held_count = 0;
    CHECK(_pc_may_walk(&world, c, CROSS));
    car->held_count = 1;
    car->held[0] = (uint16_t)find_turn(crossing);
    car->still = 0; /* also just given */
    CHECK(!_pc_may_walk(&world, c, CROSS));
    car->still = 3 * SECOND;
    CHECK(_pc_may_walk(&world, c, CROSS));
    car->held_count = 0;

    pc_get_walk_point(&people->map, crossing->walk, get_length(c) / 2.0f, at,
                      way);
    across[0] = -way[1];
    across[1] = way[0];
    at[0] -= 200.0f * across[0];
    at[1] -= 200.0f * across[1];
    _pc_stand_vehicle(&car->vehicle, car->kind, at, across);
    car->state = PC_TRAFFIC_KNOCKED;
    CHECK(_pc_may_walk(&world, c, CROSS));
    car->vehicle.velocity[0] = 100.0f / car->vehicle.ppu;
    CHECK(!_pc_may_walk(&world, c, CROSS));
    car->vehicle.velocity[0] = -100.0f / car->vehicle.ppu; /* away */
    CHECK(_pc_may_walk(&world, c, CROSS));
    car->vehicle.velocity[0] = 0.0f;
}

/* How many of the crossing's turns may be taken. */
static int count_clear(int crossing)
{
    const PC_CROSSING *c = &people->map.crossings[crossing];
    int i, count = 0;

    for (i = 0; i < PC_MAX_TURNS; i++) {
        count += (c->turns >> i & 1) &&
                 _pc_is_turn_clear(&world, c->junction, i);
    }
    return count;
}

static void step_to(uint32_t step)
{
    traffic->step = step;
    _pc_step_crossings(&world);
}

static void test_turns(bool lit)
{
    const int c = find_crossing(lit);
    const int turns = count_clear(c);
    int i;

    CHECK(turns > 0);
    place_person(0, c, get_length(c) / 2.0f, PC_PERSON_CROSSING);
    step_to(1000);
    CHECK(people->use[c].on == 1);
    CHECK(count_clear(c) == 0);
    /* Somebody who ran off does not hold it for ever. */
    people->all[0].place[0] += 300.0f;
    step_to(1001);
    CHECK(people->use[c].on == 0 && count_clear(c) == turns);
    /* Who goes back to a pavement is still on it, whatever its walk. */
    place_person(0, c, get_length(c) / 2.0f, PC_PERSON_RETURNING);
    for (i = 0; people->map.walks[i].crossing >= 0; i++) {
    }
    people->all[0].walk = people->all[0].next = (uint16_t)i;
    step_to(1002);
    CHECK(people->use[c].on == 1 && count_clear(c) == 0);
    people->all[0].alive = false;
    step_to(1003);

    _pc_enter_crossing(&world, c);
    CHECK(people->use[c].on == 1);
    _pc_leave_crossing(&world, c);
    _pc_leave_crossing(&world, c);
    CHECK(people->use[c].on == 0);

    /* Waiting: a courtesy where there are no lights, and not for ever. */
    place_person(0, c, 0.0f, PC_PERSON_WAITING);
    step_to(2000);
    CHECK(people->use[c].on == 0 && people->use[c].wanted == 2000);
    CHECK(count_clear(c) == turns);
    step_to(2000 + 2 * SECOND);
    CHECK(people->use[c].wanted == 2000);
    CHECK(count_clear(c) == (lit ? turns : 0));
    /* A vehicle that makes them wary does not make them wait anew. */
    people->all[0].state = PC_PERSON_WARY;
    step_to(2001 + 2 * SECOND);
    CHECK(people->use[c].on == 0 && people->use[c].wanted == 2000);
    people->all[0].state = PC_PERSON_WAITING;
    step_to(2000 + 10 * SECOND);
    CHECK(count_clear(c) == turns);
    people->all[0].alive = false;
    step_to(4000);
    CHECK(people->use[c].wanted == 0);
}

/* Those who keep a vehicle long let it pass, and it is their turn again. */
static void test_closed(bool lit)
{
    const int c = find_crossing(lit);
    PC_TRAFFIC_CAR *car = &traffic->cars[0];
    uint32_t step = 10000;
    int i;

    car->state = PC_TRAFFIC_DRIVING;
    car->arrived = 0;
    car->held_count = 1;
    car->held[0] = (uint16_t)find_turn(&people->map.crossings[c]);
    car->still = 3 * SECOND;
    place_person(0, c, get_length(c) / 2.0f, PC_PERSON_CROSSING);
    for (i = 0; i < 20 * SECOND && people->use[c].closed == 0; i++) {
        step_to(++step);
    }
    CHECK(i > 2 * SECOND && i <= 6 * SECOND);
    CHECK(!_pc_may_walk(&world, c, CROSS));
    people->all[0].alive = false;
    /* Another who waits does not stop it now. */
    place_person(1, c, 0.0f, PC_PERSON_WAITING);
    for (i = 0; i < 3 * SECOND / 2; i++) {
        step_to(++step);
        CHECK(people->use[c].closed != 0);
        CHECK(!_pc_may_walk(&world, c, CROSS));
        CHECK(count_clear(c) > 0);
    }
    car->still = 0; /* it passes */
    step_to(++step);
    CHECK(people->use[c].closed == 0);
    car->held_count = 0;
    people->all[1].alive = false;
    step_to(++step);
}

/* From the vehicle's nose to the person, and how far aside. */
static void get_gap(const PC_TRAFFIC_CAR *car, const PC_PERSON *p, float *gap,
                    float *aside)
{
    const PC_POLYGON *shape = &car->vehicle.collider;
    const float angle = shape->angle / _PC_DEGREES;
    const float dx = p->place[0] - shape->center[0];
    const float dy = p->place[1] - shape->center[1];

    *gap = dx * cosf(angle) + dy * sinf(angle) -
           pc_fleet[car->kind].length / 2.0f;
    *aside = fabsf(dy * cosf(angle) - dx * sinf(angle));
}

/* It stops short of somebody on the road, and goes on after. */
static void test_stop(void)
{
    PC_TRAFFIC_CAR *car = &traffic->cars[0];
    PC_PERSON *p = &people->all[0];
    _PC_PIECE pieces[_PC_MAX_PIECES];
    float gap, aside, moved = 0.0f, free_speed;
    int i, count;

    start(1);
    count = _pc_get_path(&traffic->map, car, _PC_SIGHT, pieces);
    free_speed = _pc_see_people(&world, 0, pieces, count);
    CHECK(free_speed == _PC_NO_HIT);
    for (i = 0; i < count - 1 && pieces[i].start < 200.0f; i++) {
    }
    place_person(0, find_crossing(false), 0.0f, PC_PERSON_CROSSING);
    p->place[0] = p->before[0] = pieces[i].at[0];
    p->place[1] = p->before[1] = pieces[i].at[1];
    CHECK(_pc_see_people(&world, 0, pieces, count) < 120.0f);
    CHECK(!_pc_is_place_open(&world, 0, p->place, pieces[i].way, 70.0f));
    for (i = 0; i < 20 * SECOND; i++) {
        step_traffic();
        get_gap(car, p, &gap, &aside);
        CHECK(gap > 8.0f || aside > 13.0f);
    }
    CHECK(car->still > 0);
    p->alive = false;
    for (i = 0; i < 30 * SECOND; i++) {
        step_traffic();
        moved += car->vehicle.velocity[0] * car->vehicle.ppu / (float)SECOND;
    }
    CHECK(moved > 300.0f);
}

/* Nobody stops for who waits on the pavement, wherever that is. */
static void test_pavement(void)
{
    const PC_TRAFFIC_MAP *map = &traffic->map;
    PC_TRAFFIC_CAR *car = &traffic->cars[0];
    _PC_PIECE pieces[_PC_MAX_PIECES];
    int c, end, i;

    start(1);
    for (c = 0; c < people->map.crossing_count; c++) {
        const PC_CROSSING *crossing = &people->map.crossings[c];
        const PC_WALK *walk = &people->map.walks[crossing->walk];

        for (end = 0; end < 2; end++) {
            place_person(0, c, (float)end * walk->length, PC_PERSON_WAITING);
            for (i = map->lane_count; i < map->track_count; i++) {
                const PC_TRACK *t = &map->tracks[i];
                int count;

                if (t->junction != crossing->junction) {
                    continue;
                }
                _pc_start_route(map, car, i, 0.0f);
                pc_get_track_point(map, i, 0.0f, car->vehicle.collider.center,
                                   pieces[0].way);
                count = _pc_get_path(map, car, t->length, pieces);
                CHECK(_pc_see_people(&world, 0, pieces, count) >= 40.0f);
            }
        }
    }
}

/* People who go to and fro over every crossing, all the time. */
static int longest_wait;

static void walk_all(int count)
{
    int i;

    for (i = 0; i < count; i++) {
        PC_PERSON *p = &people->all[i];
        const int c = people->map.walks[p->walk].crossing;
        const float length = people->map.walks[p->walk].length;
        PC_VEC2 way;

        p->before[0] = p->place[0];
        p->before[1] = p->place[1];
        if (p->state == PC_PERSON_WAITING) {
            p->steps++;
            longest_wait = p->steps > longest_wait ? p->steps : longest_wait;
            if (_pc_may_walk(&world, c, length / PACE)) {
                p->state = PC_PERSON_CROSSING;
                p->steps = 0;
                _pc_enter_crossing(&world, c);
            }
            continue;
        }
        p->along += (float)p->way * PACE / (float)SECOND;
        if (p->along <= 0.0f || p->along >= length) {
            p->along = fminf(fmaxf(p->along, 0.0f), length);
            p->way = (int8_t)-p->way;
            p->state = PC_PERSON_WAITING;
            _pc_leave_crossing(&world, c);
        }
        pc_get_walk_point(&people->map, p->walk, p->along, p->place, way);
    }
}

/* Every turn given in this step: nobody was on its crossings. */
static void check_grants(const int *held_before)
{
    int i, k, c;

    for (i = 0; i < traffic->count; i++) {
        const PC_TRAFFIC_CAR *car = &traffic->cars[i];

        for (k = held_before[i]; k < car->held_count; k++) {
            const PC_TRACK *t = &traffic->map.tracks[car->held[k]];

            for (c = people->map.junction_first[t->junction];
                 c < people->map.junction_first[t->junction + 1]; c++) {
                CHECK(car->route[0] == car->held[k] ||
                      !(people->map.crossings[c].turns >> t->turn & 1) ||
                      people->use[c].on == 0);
            }
        }
    }
}

/* Far more than there will be: still everyone gets on. */
static void test_flow(void)
{
    static float moved[PC_MAX_TRAFFIC];
    int held[PC_MAX_TRAFFIC];
    int i, k, count = 0, hits = 0, longest = 0;

    start(PC_MAX_TRAFFIC);
    for (i = 0; i < people->map.crossing_count; i++) {
        /* An avenue's red is too short to walk over it. */
        if (people->map.crossings[i].controller >= 0 &&
            get_length(i) / PACE > 9.0f) {
            continue;
        }
        for (k = 0; k < 2 && count < PC_MAX_PEOPLE; k++) {
            place_person(count, i, k == 0 ? 0.0f : get_length(i),
                         PC_PERSON_WAITING);
            people->all[count++].way = k == 0 ? 1 : -1;
        }
    }
    CHECK(count > 0);
    for (i = 0; i < 180 * SECOND; i++) {
        for (k = 0; k < traffic->count; k++) {
            held[k] = traffic->cars[k].held_count;
        }
        step_traffic();
        check_grants(held);
        walk_all(count);
        for (k = 0; k < world.hit_count; k++) {
            hits += world.hits[k].a.type == PC_HIT_TRAFFIC ||
                    world.hits[k].b.type == PC_HIT_TRAFFIC;
        }
        for (k = 0; k < traffic->count; k++) {
            const PC_TRAFFIC_CAR *car = &traffic->cars[k];

            moved[k] += fabsf(car->vehicle.velocity[0]) * car->vehicle.ppu /
                        (float)SECOND;
            longest = car->still > longest ? car->still : longest;
        }
    }
    printf("%d hits, at most %d s standing, %d s waiting to walk\n", hits,
           longest / SECOND, longest_wait / SECOND);
    CHECK(hits == 0);
    CHECK(longest < 60 * SECOND);
    CHECK(longest_wait < 60 * SECOND); /* they do not try elsewhere here */
    for (k = 0; k < traffic->count; k++) {
        CHECK(moved[k] > 180.0f * 5.0f);
    }
}

int main(void)
{
    char error[128] = "";

    snprintf(text, sizeof(text), "%s\npeople 192\n",
             read_level_text(PC_LEVEL_FILE));
    CHECK(pc_parse_level(&level, text, error, sizeof(error)));
    CHECK(pc_build_road_network(&network, &level));
    start(1);
    test_lamps();
    test_vehicles();
    test_turns(true);
    test_turns(false);
    test_closed(true);
    test_closed(false);
    test_stop();
    test_pavement();
    test_flow();

    return report();
}
