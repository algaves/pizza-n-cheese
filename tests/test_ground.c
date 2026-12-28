#include "pc/ground.h"

#include "check.h"
#include "pc/handling.h"
#include "pc/terrain.h"
#include "pc/vehicle.h"

#define DT (1.0f / 120.0f)
#define GRAVITY 9.81f

static PC_HANDLING handling;

static PC_VEHICLE new_car(void)
{
    PC_POLYGON body;
    PC_VEHICLE car;

    pc_init_rectangle_polygon(&body, 40.0f, 15.0f);
    pc_init_vehicle(&car, 1.2, 15.0, &body);

    return car;
}

/* m/s to world units per second */
static float to_units(const PC_VEHICLE *car, float speed)
{
    return speed * handling.pixels_per_meter / car->ppu;
}

static float forward_of(const PC_VEHICLE *car)
{
    return car->velocity[0] / to_units(car, 1.0f);
}

static float right_of(const PC_VEHICLE *car)
{
    return car->velocity[1] / to_units(car, 1.0f);
}

/* The same terrain under all wheels, through the sampling code. */
static PC_GROUND ground_of(PC_TERRAIN_TYPE type)
{
    const uint8_t tile = (uint8_t)type;
    const PC_TERRAIN_MAP map = {&tile, 1, 1, 2000.0f, -1000.0f, -1000.0f,
                                PC_TERRAIN_ASPHALT};
    const PC_VEHICLE car = new_car();
    PC_GROUND ground;

    pc_sample_ground(&ground, &car, &handling, &map);

    return ground;
}

static void drive(PC_VEHICLE *car, const PC_GROUND *ground, float throttle,
                  float steering, int steps)
{
    const PC_CONTROLS controls = {.throttle = throttle, .steering = steering};

    while (steps-- > 0) {
        pc_drive_vehicle_on(car, &handling, ground, &controls, DT);
    }
}

static float braking_distance(PC_TERRAIN_TYPE type, float speed)
{
    const PC_GROUND ground = ground_of(type);
    PC_VEHICLE car = new_car();
    float distance = 0.0f;
    int step;

    car.velocity[0] = to_units(&car, speed);
    /* Below 0.5 m/s the brake pedal becomes reverse gear. */
    for (step = 0; step < 120 * 60 && forward_of(&car) > 0.5f; step++) {
        drive(&car, &ground, -1.0f, 0.0f, 1);
        distance += forward_of(&car) * DT;
    }
    CHECK(forward_of(&car) <= 0.5f);

    return distance;
}

static void test_sampling(void)
{
    /* Ice for x < 0, sand from there on. */
    const uint8_t columns[] = {PC_TERRAIN_ICE, PC_TERRAIN_SAND};
    const PC_TERRAIN_MAP map = {columns, 2, 1, 1000.0f, -1000.0f, -500.0f,
                                PC_TERRAIN_ASPHALT};
    const PC_TERRAIN *ice = pc_get_terrain(PC_TERRAIN_ICE);
    const PC_TERRAIN *sand = pc_get_terrain(PC_TERRAIN_SAND);
    PC_VEC2 center = {0.0f, 0.0f};
    PC_VEC2 position = {0.0f, 0.0f};
    PC_VEHICLE car = new_car();
    PC_GROUND ground;

    pc_set_polygon_position(&car.collider, position);
    pc_sample_ground(&ground, &car, &handling, &map);
    CLOSE(ground.grip[0], sand->grip, 1e-6);
    CLOSE(ground.grip[1], ice->grip, 1e-6);
    CLOSE(ground.stiffness[0], sand->stiffness, 1e-6);
    CLOSE(ground.stiffness[1], ice->stiffness, 1e-6);
    CLOSE(ground.rolling[0], sand->rolling, 1e-6);
    CLOSE(ground.rolling[1], ice->rolling, 1e-6);
    CLOSE(ground.drag, 0.5 * (sand->drag + ice->drag), 1e-6);

    /* Facing the other way the axles swap. */
    pc_set_polygon_angle(&car.collider, 180.0f);
    pc_set_polygon_position(&car.collider, center);
    pc_sample_ground(&ground, &car, &handling, &map);
    CLOSE(ground.grip[0], ice->grip, 1e-6);
    CLOSE(ground.grip[1], sand->grip, 1e-6);

    /* Along the boundary each axle has a wheel on either side. */
    pc_set_polygon_angle(&car.collider, 90.0f);
    pc_set_polygon_position(&car.collider, center);
    pc_sample_ground(&ground, &car, &handling, &map);
    CLOSE(ground.grip[0], 0.5 * (sand->grip + ice->grip), 1e-6);
    CLOSE(ground.grip[1], 0.5 * (sand->grip + ice->grip), 1e-6);

    /* At 30 degrees the front axle is 1.2 m * 9 * cos 30 = 9.4 px ahead, just
     * past the boundary, with its wheels 3.4 px to each side of that. */
    pc_set_polygon_angle(&car.collider, 30.0f);
    position[0] = -9.0f;
    pc_set_polygon_position(&car.collider, position);
    pc_sample_ground(&ground, &car, &handling, &map);
    CLOSE(ground.grip[0], 0.5 * (sand->grip + ice->grip), 1e-6);
    CLOSE(ground.grip[1], ice->grip, 1e-6);

    /* No map is asphalt. */
    pc_sample_ground(&ground, &car, &handling, NULL);
    CLOSE(ground.grip[0], 1.0, 0.0);
    CLOSE(ground.stiffness[1], 1.0, 0.0);
    CLOSE(ground.rolling[0], 0.0, 0.0);
    CLOSE(ground.drag, 0.0, 0.0);
}

static void test_braking(void)
{
    const float speed = 50.0f / 3.6f;
    const float asphalt = braking_distance(PC_TERRAIN_ASPHALT, speed);
    const float grass = braking_distance(PC_TERRAIN_GRASS, speed);
    const float mud = braking_distance(PC_TERRAIN_MUD, speed);
    const float ice = braking_distance(PC_TERRAIN_ICE, speed);

    CHECK(ice > 2.0f * mud);
    CHECK(mud > grass);
    CHECK(grass > 1.3f * asphalt);
}

static void test_starts(void)
{
    PC_GROUND front_sand = ground_of(PC_TERRAIN_SAND);
    const PC_GROUND ice = ground_of(PC_TERRAIN_ICE);
    PC_VEHICLE car;
    int type;

    for (type = 0; type < PC_TERRAIN_COUNT; type++) {
        const PC_GROUND ground = ground_of((PC_TERRAIN_TYPE)type);

        car = new_car();
        drive(&car, &ground, 1.0f, 0.0f, 240);
        CHECK(forward_of(&car) > 0.5f);

        car = new_car();
        drive(&car, &ground, -1.0f, 0.0f, 240);
        CHECK(forward_of(&car) < -0.5f);
    }

    /* The worst mix: the driven axle on ice, the other one in sand. */
    front_sand.grip[1] = ice.grip[1];
    front_sand.stiffness[1] = ice.stiffness[1];
    front_sand.rolling[1] = ice.rolling[1];
    car = new_car();
    drive(&car, &front_sand, 1.0f, 0.0f, 240);
    CHECK(forward_of(&car) > 0.05f);
    car = new_car();
    drive(&car, &front_sand, -1.0f, 0.0f, 240);
    CHECK(forward_of(&car) < -0.05f);
}

/* Sideways speed left after sliding for some steps. */
static float slide(PC_TERRAIN_TYPE type, float forward, float right, int steps)
{
    const PC_GROUND ground = ground_of(type);
    PC_VEHICLE car = new_car();

    car.velocity[0] = to_units(&car, forward);
    car.velocity[1] = to_units(&car, right);
    drive(&car, &ground, 0.0f, 0.0f, steps);

    return right_of(&car);
}

static void test_ice_slide(void)
{
    const PC_GROUND ice = ground_of(PC_TERRAIN_ICE);
    const float most = ice.grip[0] * GRAVITY * DT;
    PC_VEHICLE car = new_car();
    int step;

    /* At speed, and at walking pace where the blend takes over. */
    CHECK(slide(PC_TERRAIN_ICE, 15.0f, 2.0f, 12) > 1.7f);
    CHECK(slide(PC_TERRAIN_ASPHALT, 15.0f, 2.0f, 12) < 1.4f);
    CHECK(slide(PC_TERRAIN_ICE, 0.0f, 1.0f, 12) > 0.85f);
    CHECK(fabsf(slide(PC_TERRAIN_ASPHALT, 0.0f, 1.0f, 12)) < 0.05f);

    /* Never more than the grip in a step, and it does come to rest. */
    car.velocity[1] = to_units(&car, 1.0f);
    for (step = 0; step < 240; step++) {
        const float before = right_of(&car);

        drive(&car, &ice, 0.0f, 0.0f, 1);
        CHECK(fabsf(right_of(&car) - before) <= most * 1.01f);
    }
    CLOSE(right_of(&car), 0.0, 1e-3);
    CLOSE(car.angular_velocity, 0.0, 1e-3);
}

static void test_knock(void)
{
    PC_VEHICLE car = new_car();
    PC_VEHICLE hit;

    car.velocity[1] = to_units(&car, 2.0f);
    hit = car;
    hit.knock = 0.1f;

    drive(&car, NULL, 0.0f, 0.0f, 6);
    drive(&hit, NULL, 0.0f, 0.0f, 6);
    CHECK(fabsf(right_of(&car)) < 0.1f);
    CHECK(right_of(&hit) > 1.0f);
    CLOSE(hit.knock, 0.05, 1e-5);

    /* It ends at zero and the car settles. */
    drive(&hit, NULL, 0.0f, 0.0f, 60);
    CLOSE(hit.knock, 0.0, 0.0);
    CLOSE(right_of(&hit), 0.0, 1e-3);
}

static void test_analog(void)
{
    PC_VEHICLE half = new_car();
    PC_VEHICLE full = new_car();

    drive(&half, NULL, 0.5f, 0.0f, 120);
    drive(&full, NULL, 1.0f, 0.0f, 120);
    CHECK(forward_of(&half) > 1.0f);
    CHECK(forward_of(&half) < 0.6f * forward_of(&full));

    /* Half the brake too, and half the wheel. */
    half = full;
    drive(&half, NULL, -0.5f, 0.0f, 24);
    drive(&full, NULL, -1.0f, 0.0f, 24);
    CHECK(forward_of(&half) > forward_of(&full) + 0.5f);

    half = new_car();
    drive(&half, NULL, 0.0f, 0.5f, 120);
    CLOSE(half.steering.direction, 0.5 * handling.max_wheel_angle, 1e-3);
}

int main(void)
{
    pc_init_handling(&handling);

    test_sampling();
    test_braking();
    test_starts();
    test_ice_slide();
    test_knock();
    test_analog();

    return report();
}
