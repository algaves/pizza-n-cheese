/* Hits of the world, and the damage they do. */
#include <string.h>

#include "check.h"
#include "pc/vehicle_body.h"
#include "pc/world.h"

#define STEPS_PER_S 120

static PC_WORLD w;
static PC_PLAYER *const player = &w.players[0];

/* Three buildings in a row to the east and a parked van, on plain paving. */
static void init_world(void)
{
    static PC_LEVEL level;
    static PC_ROAD_NETWORK network;
    static const PC_BUILDING row[3] = {
        {600.0f, 300.0f, 80.0f, 99.0f, 1, PC_BUILDING_PLAIN, 0.0f,
         NULL},
        {600.0f, 400.0f, 80.0f, 100.0f, 1, PC_BUILDING_PLAIN, 0.0f,
         NULL},
        {600.0f, 501.0f, 80.0f, 99.0f, 1, PC_BUILDING_PLAIN, 0.0f,
         NULL}};
    const PC_PARKED van = {-600.0f, 450.0f, 90.0f, PC_FLEET_DELIVERY_A};

    memset(&level, 0, sizeof(level));
    memcpy(level.buildings, row, sizeof(row));
    level.building_count = 3;
    level.parked[0] = van;
    level.parked_count = 1;
    pc_build_road_network(&network, &level);
    memset(&w, 0xA5, sizeof(w)); /* nothing may count on a zeroed world */
    pc_init_world(&w);
    pc_apply_level(&w, &level, &network);
}

/* angle is the shape's: 0 faces east, 90 south. speed is in m/s. */
static void place_car(float x, float y, float angle, float speed)
{
    PC_VEC2 position = {x, y};

    pc_set_polygon_position(&player->car.collider, position);
    pc_set_polygon_angle(&player->car.collider, angle);
    player->car.chassis.angle = -angle;
    player->car.chassis.position[0] = x / player->car.ppu;
    player->car.chassis.position[1] = y / player->car.ppu;
    player->car.velocity[0] =
        speed * player->handling.pixels_per_meter / player->car.ppu;
    player->car.velocity[1] = 0.0f;
    player->car.angular_velocity = 0.0f;
}

/* Steps until something is hit; false if nothing is in a second. */
static bool step_to_hit(float throttle)
{
    const PC_CONTROLS input = {.throttle = throttle};
    int i;

    for (i = 0; i < STEPS_PER_S; i++) {
        pc_step_world(&w, &(PC_INPUT){.controls = input});
        if (w.hit_count > 0) {
            return true;
        }
    }
    return false;
}

static void test_wall_hit(void)
{
    init_world();
    CHECK(w.hit_count == 0);
    place_car(560.0f, 450.0f, 0.0f, 10.0f);
    CHECK(step_to_hit(0.0f));
    CHECK(w.hit_count == 1);
    CHECK(w.hits[0].a.type == PC_HIT_BUILDING && w.hits[0].a.index == 1);
    CHECK(w.hits[0].b.type == PC_HIT_CAR && w.hits[0].b.index == 0);
    CHECK(w.hits[0].severity[0] == 0.0f);
    CLOSE(w.hits[0].severity[1], 12.0, 0.2); /* restitution 0.2 */
    CLOSE(w.hits[0].normal[0], -1.0, 1e-3);
    CLOSE(w.hits[0].point[0], 600.0, 1.0);
    CLOSE(w.hits[0].point[1], 450.0, 1.0);
    CHECK(w.hits[0].zone[0] == -1 && w.hits[0].zone[1] == PC_ZONE_FRONT);
}

static void test_parked_hit(void)
{
    const PC_HIT_REF car = {PC_HIT_CAR, 0}, wall = {PC_HIT_BUILDING, 0};
    const PC_HIT_REF none = {PC_HIT_PARKED, 1};
    PC_WORLD_VEHICLE v;

    init_world();
    place_car(-560.0f, 450.0f, 180.0f, 15.0f);
    CHECK(pc_get_world_vehicle(&w, car, &v));
    CLOSE(v.velocity[0], -15.0 * player->handling.pixels_per_meter, 0.01);
    CLOSE(v.velocity[1], 0.0, 0.01);
    CHECK(v.shape == &player->car.collider && v.damage == &player->car_damage);
    CHECK(step_to_hit(0.25f) && w.hit_count == 1);
    CHECK(w.hits[0].a.type == PC_HIT_PARKED && w.hits[0].a.index == 0);
    CHECK(w.hits[0].b.type == PC_HIT_CAR);
    CLOSE(w.hits[0].severity[0], 9.0, 0.3); /* both 1200 kg */
    CLOSE(w.hits[0].severity[1], w.hits[0].severity[0], 1e-3);

    CHECK(pc_get_world_vehicle(&w, w.hits[0].b, &v) && v.throttle == 0.25f);
    CHECK(v.kind == PC_PLAYER_KIND);
    CHECK(pc_get_world_vehicle(&w, w.hits[0].a, &v) && v.throttle == 0.0f);
    CHECK(v.kind == PC_FLEET_DELIVERY_A && v.velocity[0] < -10.0f);
    CHECK(!pc_get_world_vehicle(&w, wall, &v));
    CHECK(!pc_get_world_vehicle(&w, none, &v));
}

/* Driving freely, or leaning on a wall at full throttle, hits nothing. */
static void test_no_hits(void)
{
    int i;

    init_world();
    place_car(0.0f, 600.0f, 0.0f, 0.0f);
    CHECK(!step_to_hit(1.0f));
    place_car(580.0f, 450.0f, 0.0f, 0.0f);
    for (i = 0; i < 3; i++) {
        CHECK(!step_to_hit(1.0f));
    }
    CHECK(player->car.collider.center[0] < 582.0f);
}

static float get_total(const PC_DAMAGE *d)
{
    return d->zones[0] + d->zones[1] + d->zones[2] + d->zones[3];
}

/* Each side marks its own zone, whatever the heading. */
static void test_zones(void)
{
    static const struct {
        float x, y; /* the middle of the contact, vehicle's frame */
        bool along; /* the contact runs along the vehicle, or across it */
        PC_DAMAGE_ZONE zone;
    } hits[] = {{20.0f, 0.0f, false, PC_ZONE_FRONT},
                {-20.0f, 0.0f, false, PC_ZONE_REAR},
                {0.0f, -7.5f, true, PC_ZONE_LEFT},
                {0.0f, 7.5f, true, PC_ZONE_RIGHT}};
    int i, k;

    for (k = 0; k < 8; k++) {
        const float degrees = k * 50.0f - 170.0f;
        const float c = cosf(degrees * 3.14159265f / 180.0f);
        const float s = sinf(degrees * 3.14159265f / 180.0f);
        PC_VEC2 at = {-300.0f, 40.0f};
        PC_POLYGON shape;

        pc_init_rectangle_polygon(&shape, 40.0f, 15.0f);
        pc_set_polygon_position(&shape, at);
        pc_set_polygon_angle(&shape, degrees);
        for (i = 0; i < COUNT(hits); i++) {
            PC_VEC2 points[2];
            PC_DAMAGE d;
            int j;

            for (j = 0; j < 2; j++) {
                const float side = j == 0 ? -5.0f : 5.0f;
                const float x = hits[i].x + (hits[i].along ? side : 0.0f);
                const float y = hits[i].y + (hits[i].along ? 0.0f : side);

                points[j][0] = at[0] + c * x - s * y;
                points[j][1] = at[1] + s * x + c * y;
            }
            pc_init_damage(&d, PC_PLAYER_KIND);
            CHECK(pc_add_damage(&d, &shape, points[0], points[1],
                                12.5f) == hits[i].zone);
            CLOSE(d.zones[hits[i].zone], 0.5, 1e-4);
            CLOSE(get_total(&d), 0.5, 1e-4);
            CLOSE(d.engine, i == 0 ? 0.3 : 0.075, 1e-4);
            CHECK(pc_get_zone_look(&d, hits[i].zone) == PC_DENTED);
        }
    }
}

/* A nose into a door, wider than the middle zone, is almost all door. */
static void test_side_hit(void)
{
    const PC_DAMAGE *van = &w.parked_damage[0];

    init_world(); /* the van heads south: its left is east */
    place_car(-560.0f, 450.0f, 180.0f, 15.0f);
    CHECK(step_to_hit(0.0f));
    CHECK(w.hits[0].zone[0] == PC_ZONE_LEFT);
    CHECK(w.hits[0].zone[1] == PC_ZONE_FRONT);
    CHECK(van->zones[PC_ZONE_LEFT] > 0.25f);
    CHECK(van->zones[PC_ZONE_LEFT] > 0.8f * get_total(van));
    CHECK(van->zones[PC_ZONE_FRONT] > 0.0f && van->zones[PC_ZONE_REAR] > 0.0f);
    CLOSE(get_total(&player->car_damage),
          player->car_damage.zones[PC_ZONE_FRONT], 1e-5);
}

static void test_weight(void)
{
    init_world();
    w.parked[0].mass = 2400.0f;
    w.parked[0].inverse_mass /= 2.0f;
    w.parked[0].inverse_inertia /= 2.0f;
    place_car(-560.0f, 450.0f, 180.0f, 15.0f);
    CHECK(step_to_hit(0.0f));
    CLOSE(w.hits[0].severity[1], 2.0 * w.hits[0].severity[0], 1e-3);
    CHECK(get_total(&player->car_damage) >
          2.0f * get_total(&w.parked_damage[0]));
    CHECK(get_total(&w.parked_damage[0]) > 0.0f);
}

/* Speeds at which a wall starts to show, and to wreck. */
static void test_fragility(void)
{
    static const struct {
        float speed; /* km/h */
        PC_DAMAGE_LOOK look;
    } crashes[] = {{6.0f, PC_INTACT},
                   {17.0f, PC_INTACT},
                   {23.0f, PC_DENTED},
                   {40.0f, PC_DENTED},
                   {46.0f, PC_WRECKED}};
    int i;

    for (i = 0; i < COUNT(crashes); i++) {
        init_world();
        place_car(570.0f, 450.0f, 0.0f, crashes[i].speed / 3.6f);
        CHECK(step_to_hit(0.0f));
        CHECK(pc_get_zone_look(&player->car_damage, PC_ZONE_FRONT) ==
              crashes[i].look);
        CHECK(i > 0 || get_total(&player->car_damage) == 0.0f);
    }
}

/* A crash is judged whole, whether its contacts are one or several. */
static void test_split_crash(void)
{
    const PC_VEC2 nose = {20.0f, 0.0f}, tail = {-20.0f, 0.0f};
    PC_VEC2 center = {0.0f, 0.0f};
    PC_POLYGON shape;
    PC_DAMAGE d;
    int i;

    pc_init_rectangle_polygon(&shape, 40.0f, 15.0f);
    pc_set_polygon_position(&shape, center);
    pc_init_damage(&d, PC_PLAYER_KIND);
    pc_add_damage(&d, &shape, nose, nose, 4.5f);
    for (i = 0; i < 3; i++) {
        pc_step_damage(&d, 1.0f / STEPS_PER_S);
    }
    pc_add_damage(&d, &shape, tail, tail, 2.0f);
    pc_add_damage(&d, &shape, tail, tail, 2.0f);
    /* 8.5 m/s in all */
    CLOSE(d.zones[PC_ZONE_FRONT], 0.3 * 4.5 / 8.5, 1e-4);
    CLOSE(d.zones[PC_ZONE_REAR], 0.3 * 4.0 / 8.5, 1e-4);
}

static float crash_sideways(float gap, float speed)
{
    const PC_CONTROLS input = {.throttle = 0.0f};
    int i;

    init_world();
    /* At no gap its side is on the wall. */
    place_car(600.0f - pc_fleet[PC_PLAYER_KIND].width / 2.0f - gap, 450.0f,
              90.0f, 0.0f);
    player->car.velocity[1] =
        -speed * player->handling.pixels_per_meter / player->car.ppu;
    for (i = 0; i < STEPS_PER_S / 2; i++) {
        pc_step_world(&w, &(PC_INPUT){.controls = input});
    }
    return get_total(&player->car_damage);
}

/* A side never lands quite flat: its ends touch some steps apart. */
static void test_sideways(void)
{
    float last = 0.0f;
    int gap, i;

    for (i = 9; i <= 12; i++) {
        const float total = crash_sideways(12.5f, (float)i);

        CHECK(total > 0.2f && total >= last);
        last = total;
    }
    /* The solver takes a bit less speed off it in two contacts than in one. */
    for (gap = 1; gap <= 15; gap += 2) {
        last = 0.0f;
        for (i = 0; i <= 6; i++) {
            const float total = crash_sideways((float)gap, 9.0f + i * 0.5f);

            CHECK(total > 0.85f * last);
            last = total;
        }
    }
}

/* Half of the nose on each of two touching buildings is one wall's hit. */
static void test_seam(void)
{
    float nose[2];
    int k;

    for (k = 0; k < 2; k++) {
        init_world();
        if (k == 1) {
            PC_VEC2 below = {640.0f, 500.0f};

            /* They were 400 to 500 and 501 to 600: now they meet at 450. */
            pc_set_polygon_position(&w.buildings[1].shape, below);
            below[1] = 400.5f;
            pc_set_polygon_position(&w.buildings[0].shape, below);
            pc_index_world(&w);
        }
        place_car(570.0f, 450.0f, 0.0f, 10.0f);
        CHECK(step_to_hit(0.0f) && w.hit_count == k + 1);
        nose[k] = player->car_damage.zones[PC_ZONE_FRONT];
    }
    CHECK(nose[0] > 0.4f);
    CLOSE(nose[1], nose[0], 0.02);
}

static void test_cone(void)
{
    PC_VEC2 position = {0.0f, 600.0f};

    init_world();
    pc_set_polygon_position(&w.bodies[PC_WORLD_CONE].shape, position);
    place_car(-60.0f, 600.0f, 0.0f, 45.0f);
    CHECK(step_to_hit(1.0f));
    CHECK(w.hits[0].a.type == PC_HIT_PROP &&
          w.hits[0].a.index == PC_WORLD_CONE);
    CHECK(w.hits[0].zone[0] == -1 && w.hits[0].zone[1] == PC_ZONE_FRONT);
    CHECK(get_total(&player->car_damage) == 0.0f);
}

/* The boulder gets its speed back every step, and grinds the car on a wall. */
static void test_pinned(void)
{
    const PC_CONTROLS input = {.throttle = 0.0f};
    PC_VEC2 position = {62.0f, 200.0f};
    float after = 0.0f;
    int i, hits = 0;

    init_world();
    pc_set_polygon_position(&w.buildings[0].shape, position);
    pc_index_world(&w);
    place_car(-2.0f, 200.0f, 0.0f, 0.0f);
    position[0] = -45.0f;
    pc_set_polygon_position(&w.bodies[PC_WORLD_BOULDER].shape, position);
    /* 160 kg: at its own weight it wrecks the car whole at once. */
    w.bodies[PC_WORLD_BOULDER].inverse_mass *= 25.0f;
    w.bodies[PC_WORLD_BOULDER].inverse_inertia *= 25.0f;
    for (i = 0; i < 5 * STEPS_PER_S; i++) {
        pc_step_world(&w, &(PC_INPUT){.controls = input});
        hits += w.hit_count > 0;
        if (i == STEPS_PER_S / 2) {
            after = get_total(&player->car_damage);
        }
    }
    CHECK(hits > 100); /* it was pinned */
    CHECK(after > 0.1f && after < 1.0f);
    CLOSE(get_total(&player->car_damage), after, 0.05);
}

static void test_bursts(void)
{
    const float dt = 1.0f / STEPS_PER_S;
    const PC_VEC2 nose = {20.0f, 0.0f};
    PC_POLYGON shape;
    PC_VEC2 origin = {0.0f, 0.0f};
    PC_DAMAGE d;
    int i;

    pc_init_rectangle_polygon(&shape, 40.0f, 15.0f);
    pc_set_polygon_position(&shape, origin);
    pc_init_damage(&d, PC_PLAYER_KIND);
    /* Five seconds of the same push, and a stronger moment in it. */
    for (i = 0; i < 5 * STEPS_PER_S; i++) {
        pc_step_damage(&d, dt);
        pc_add_damage(&d, &shape, nose, nose, i == 300 ? 2.0f : 1.0f);
    }
    CLOSE(d.zones[PC_ZONE_FRONT], 0.225, 1e-4); /* six steps of it */
    /* A second later it is another hit. */
    for (i = 0; i < STEPS_PER_S; i++) {
        pc_step_damage(&d, dt);
    }
    pc_add_damage(&d, &shape, nose, nose, 6.5f);
    CLOSE(d.zones[PC_ZONE_FRONT], 0.425, 1e-4);
    /* A full zone stays full, but the engine goes on suffering. */
    for (i = 0; i < 4; i++) {
        pc_step_damage(&d, 1.0f);
        pc_add_damage(&d, &shape, nose, nose, 12.5f);
    }
    CHECK(d.zones[PC_ZONE_FRONT] == 1.0f && d.engine == 1.0f);
    CHECK(pc_get_zone_look(&d, PC_ZONE_FRONT) == PC_WRECKED);
    CHECK(pc_get_zone_look(&d, PC_ZONE_REAR) == PC_INTACT);
}

/* How far it gets from a standstill in three seconds, in pixels. */
static float drive_away(float engine)
{
    const PC_CONTROLS input = {.throttle = 1.0f};
    int i;

    place_car(-300.0f, 700.0f, 0.0f, 0.0f);
    player->car.knock = 0.0f;
    player->car_damage.engine = engine;
    for (i = 0; i < 3 * STEPS_PER_S; i++) {
        pc_step_world(&w, &(PC_INPUT){.controls = input});
    }
    return player->car.collider.center[0] + 300.0f;
}

/* A dead engine still drives, slower, on any terrain. */
static void test_engine(void)
{
    PC_HANDLING h, weak;
    PC_DAMAGE d;
    float sound;
    int terrain;

    pc_init_handling(&h);
    pc_init_damage(&d, PC_PLAYER_KIND);
    d.engine = PC_WEAK_ENGINE_FROM;
    pc_apply_damage(&weak, &h, &d);
    CHECK(memcmp(&weak, &h, sizeof(h)) == 0);
    d.engine = 1.0f;
    pc_apply_damage(&weak, &h, &d);
    CLOSE(weak.engine_force, 0.4 * h.engine_force, 0.01);
    CLOSE(weak.engine_power, 0.4 * h.engine_power, 0.1);
    CHECK(weak.brake_force == h.brake_force && weak.mass == h.mass);

    init_world();
    sound = drive_away(0.0f);
    CHECK(sound > 100.0f);
    CHECK(drive_away(PC_WEAK_ENGINE_FROM) == sound);
    CHECK(drive_away(1.0f) < 0.6f * sound);
    for (terrain = 0; terrain < PC_TERRAIN_COUNT; terrain++) {
        memset(w.tiles, terrain, sizeof(w.tiles));
        CHECK(drive_away(1.0f) > 5.0f);
    }
}

static void test_repair(void)
{
    PC_DAMAGE intact;

    init_world();
    place_car(-560.0f, 450.0f, 180.0f, 25.0f);
    CHECK(step_to_hit(0.0f));
    CHECK(get_total(&player->car_damage) > 0.0f);
    CHECK(get_total(&w.parked_damage[0]) > 0.0f);
    pc_repair_world(&w);
    pc_init_damage(&intact, PC_PLAYER_KIND);
    CHECK(memcmp(&player->car_damage, &intact, sizeof(intact)) == 0);
    pc_init_damage(&intact, PC_FLEET_DELIVERY_A);
    CHECK(memcmp(&w.parked_damage[0], &intact, sizeof(intact)) == 0);
}

int main(void)
{
    test_wall_hit();
    test_parked_hit();
    test_no_hits();
    test_zones();
    test_side_hit();
    test_weight();
    test_fragility();
    test_split_crash();
    test_sideways();
    test_seam();
    test_cone();
    test_pinned();
    test_bursts();
    test_engine();
    test_repair();

    return report();
}
