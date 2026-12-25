/* Hits of the world, and the damage they do. */
#include <string.h>

#include "check.h"
#include "pc/vehicle_body.h"
#include "pc/world.h"

#define STEPS_PER_S 120

static PC_WORLD w;

/* Three buildings in a row to the east and a parked van, on plain paving. */
static void init_world(void)
{
    static PC_LEVEL level;
    static PC_ROAD_NETWORK network;
    static const PC_BUILDING row[3] = {
        {600.0f, 300.0f, 80.0f, 99.0f, 1, PC_BUILDING_PLAIN},
        {600.0f, 400.0f, 80.0f, 100.0f, 1, PC_BUILDING_PLAIN},
        {600.0f, 501.0f, 80.0f, 99.0f, 1, PC_BUILDING_PLAIN}};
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

    pc_set_polygon_position(&w.car.collider, position);
    pc_set_polygon_angle(&w.car.collider, angle);
    w.car.chassis.angle = -angle;
    w.car.chassis.position[0] = x / w.car.ppu;
    w.car.chassis.position[1] = y / w.car.ppu;
    w.car.velocity[0] = speed * w.handling.pixels_per_meter / w.car.ppu;
    w.car.velocity[1] = 0.0f;
    w.car.angular_velocity = 0.0f;
}

/* Steps until something is hit; false if nothing is in a second. */
static bool step_to_hit(float throttle)
{
    const PC_CONTROLS input = {throttle, 0.0f, false, 0.0f};
    int i;

    for (i = 0; i < STEPS_PER_S; i++) {
        pc_step_world(&w, &input);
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
}

static void test_parked_hit(void)
{
    const PC_HIT_REF car = {PC_HIT_CAR, 0}, wall = {PC_HIT_BUILDING, 0};
    const PC_HIT_REF none = {PC_HIT_PARKED, 1};
    PC_WORLD_VEHICLE v;

    init_world();
    place_car(-560.0f, 450.0f, 180.0f, 15.0f);
    CHECK(pc_get_world_vehicle(&w, car, &v));
    CLOSE(v.velocity[0], -15.0 * w.handling.pixels_per_meter, 0.01);
    CLOSE(v.velocity[1], 0.0, 0.01);
    CHECK(v.shape == &w.car.collider && v.damage == &w.car_damage);
    CHECK(step_to_hit(0.25f) && w.hit_count == 1);
    CHECK(w.hits[0].a.type == PC_HIT_PARKED && w.hits[0].a.index == 0);
    CHECK(w.hits[0].b.type == PC_HIT_CAR);
    CLOSE(w.hits[0].severity[0], 9.0, 0.3); /* both 1200 kg */
    CLOSE(w.hits[0].severity[1], w.hits[0].severity[0], 1e-3);

    CHECK(pc_get_world_vehicle(&w, w.hits[0].b, &v) && v.throttle == 0.25f);
    CHECK(v.kind == PC_FLEET_SEDAN);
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
    CHECK(w.car.collider.center[0] < 582.0f);
}

int main(void)
{
    test_wall_hit();
    test_parked_hit();
    test_no_hits();

    return report();
}
