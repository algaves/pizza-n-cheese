#include "pc/world.h"

#include <math.h>

#include "pc/collision.h"
#include "pc/contact.h"
#include "pc/ground.h"
#include "pc/timestep.h"
#include "pc/vehicle_body.h"

#define MAP_ORIGIN (-PC_MAP_SIDE / 2 * PC_TILE_SIZE)
#define PATCH_SIDE 10  /* tiles */
#define PATCH_PITCH 14 /* tiles between patches; asphalt fills the gaps */

#define WALL_SPIN (-0.436332313f) /* rad/s: 25 degrees/s */

#define BOULDER_SPEED 60.0f /* pixels/s */
#define BOULDER_LANE 200.0f /* y it patrols along */
#define BOULDER_REACH 250.0f /* turns around at x = +-this */

/*
 * One square patch of each terrain around the start, at (column, row) patch
 * steps from the center. The center and the north east one stay asphalt.
 */
static void init_tiles(uint8_t *tiles)
{
    static const struct {
        int column, row;
        PC_TERRAIN_TYPE type;
    } patches[] = {
        {1, 0, PC_TERRAIN_DIRT},   {1, 1, PC_TERRAIN_GRAVEL},
        {0, 1, PC_TERRAIN_GRASS},  {-1, 1, PC_TERRAIN_SAND},
        {-1, 0, PC_TERRAIN_MUD},   {-1, -1, PC_TERRAIN_WATER},
        {0, -1, PC_TERRAIN_ICE},
    };
    const int first = (PC_MAP_SIDE - PATCH_SIDE) / 2;
    int i, column, row;

    for (i = 0; i < PC_MAP_SIDE * PC_MAP_SIDE; i++) {
        tiles[i] = PC_TERRAIN_ASPHALT;
    }
    for (i = 0; i < (int)(sizeof(patches) / sizeof(patches[0])); i++) {
        const int left = first + patches[i].column * PATCH_PITCH;
        const int top = first + patches[i].row * PATCH_PITCH;

        for (row = top; row < top + PATCH_SIDE; row++) {
            for (column = left; column < left + PATCH_SIDE; column++) {
                tiles[row * PC_MAP_SIDE + column] = (uint8_t)patches[i].type;
            }
        }
    }
}

PC_TERRAIN_MAP pc_get_world_map(const PC_WORLD *w)
{
    const PC_TERRAIN_MAP map = {w->tiles,     PC_MAP_SIDE, PC_MAP_SIDE,
                                PC_TILE_SIZE, MAP_ORIGIN,  MAP_ORIGIN};

    return map;
}

static void init_box(PC_BODY *body, PC_BODY_TYPE type, float side, float mass,
                     float x, float y)
{
    PC_POLYGON shape;
    PC_VEC2 position = {x, y};

    pc_init_rectangle_polygon(&shape, side, side);
    pc_set_polygon_position(&shape, position);
    pc_init_body(body, type, &shape, mass);
}

static void init_boulder(PC_BODY *body)
{
    PC_VEC2 points[8] = {{10, 0},  {24, 0},  {34, 10}, {34, 24},
                         {24, 34}, {10, 34}, {0, 24},  {0, 10}};
    PC_VEC2 center = {17, 17};
    PC_VEC2 position = {0.0f, BOULDER_LANE};
    PC_POLYGON shape;

    pc_init_polygon(&shape, points, 8, center);
    pc_set_polygon_position(&shape, position);
    pc_init_body(body, PC_BODY_DYNAMIC, &shape, 4000.0f);
}

void pc_init_world(PC_WORLD *w)
{
    static const float cones[PC_WORLD_CONES][2] = {
        {110.0f, -45.0f}, {160.0f, 45.0f}, {210.0f, -45.0f}, {260.0f, 45.0f}};
    PC_POLYGON body;
    PC_VEC2 sensor_position = {50.0f, 0.0f};
    PC_VEC2 origin = {0.0f, 0.0f};
    int i;

    pc_init_rectangle_polygon(&body, 40.0f, 15.0f);
    pc_init_vehicle(&w->car, 1.2, 15.0, &body);
    pc_init_handling(&w->handling);
    /* The car starts at the origin, where chassis.position is. */
    pc_set_polygon_position(&w->car.collider, origin);

    /* In the north east asphalt patch. */
    init_box(&w->bodies[PC_WORLD_WALL], PC_BODY_KINEMATIC, 240.0f, 0.0f,
             560.0f, -560.0f);
    w->bodies[PC_WORLD_WALL].angular_velocity = WALL_SPIN;
    for (i = 0; i < PC_WORLD_CONES; i++) {
        init_box(&w->bodies[PC_WORLD_CONE + i], PC_BODY_DYNAMIC, 10.0f, 50.0f,
                 cones[i][0], cones[i][1]);
    }
    init_box(&w->bodies[PC_WORLD_CRATE], PC_BODY_DYNAMIC, 32.0f, 200.0f,
             -120.0f, -100.0f);
    init_box(&w->bodies[PC_WORLD_HEAVY_CRATE], PC_BODY_DYNAMIC, 56.0f,
             3000.0f, 120.0f, -130.0f);
    init_boulder(&w->bodies[PC_WORLD_BOULDER]);
    w->patrol = 1.0f;

    pc_init_rectangle_polygon(&w->sensor, 60.0f, 15.0f);
    pc_set_polygon_position(&w->sensor, sensor_position);
    w->sensor_hit = false;

    init_tiles(w->tiles);
    pc_init_camera(&w->view, &w->car);
}

/* Steps the loose bodies, then collides them and the car. */
static void step_bodies(PC_WORLD *w, const PC_TERRAIN_MAP *map, float dt)
{
    const float ppm = w->handling.pixels_per_meter;
    PC_BODY *boulder = &w->bodies[PC_WORLD_BOULDER];
    PC_BODY scratch[PC_WORLD_BODY_COUNT + 1]; /* the car goes last */
    PC_BODY loaded;
    PC_CONTACT contacts[PC_MAX_CONTACTS];
    int i, count;

    if (boulder->shape.center[0] * w->patrol > BOULDER_REACH) {
        w->patrol = -w->patrol;
    }
    /* Back to its speed and lane every step, so it shoves what it meets. */
    boulder->velocity[0] = w->patrol * BOULDER_SPEED;
    boulder->velocity[1] = BOULDER_LANE - boulder->shape.center[1];

    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        PC_BODY *b = &w->bodies[i];

        pc_step_body(b,
                     pc_get_terrain(pc_get_terrain_at(map, b->shape.center[0],
                                                      b->shape.center[1])),
                     ppm, dt);
        scratch[i] = *b;
    }

    pc_load_vehicle_body(&loaded, &w->car, &w->handling);
    scratch[PC_WORLD_BODY_COUNT] = loaded;
    count = pc_find_contacts(scratch, PC_WORLD_BODY_COUNT + 1, contacts,
                             PC_MAX_CONTACTS);
    pc_solve_contacts(scratch, contacts, count, ppm);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        w->bodies[i] = scratch[i];
    }
    pc_store_vehicle_body(&scratch[PC_WORLD_BODY_COUNT], &loaded, &w->car,
                          &w->handling);
}

void pc_step_world(PC_WORLD *w, const PC_CONTROLS *input)
{
    const float dt = (float)(PC_STEP_MS / 1000.0);
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    PC_POLYGON *car = &w->car.collider;
    PC_GROUND ground;
    PC_VEC2 moved, move;
    int i;

    moved[0] = -car->center[0];
    moved[1] = -car->center[1];

    pc_sample_ground(&ground, &w->car, &w->handling, &map);
    pc_drive_vehicle_on(&w->car, &w->handling, &ground, input, dt);
    step_bodies(w, &map, dt);

    moved[0] += car->center[0];
    moved[1] += car->center[1];
    pc_translate_polygon(&w->sensor, moved);
    pc_rotate_polygon(&w->sensor, w->sensor.angle - car->angle, car->center);

    w->sensor_hit = false;
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        w->sensor_hit = w->sensor_hit ||
                        pc_collide_polygons(&w->sensor, &w->bodies[i].shape,
                                            move);
    }

    pc_update_camera(&w->view, &w->car, dt);
}
