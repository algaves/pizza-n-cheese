#include <string.h>

#include "pc/world.h"

#include "world_internal.h"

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
    PC_VEC2 position = {0.0f, _PC_BOULDER_LANE};
    PC_POLYGON shape;

    pc_init_polygon(&shape, points, 8, center);
    pc_set_polygon_position(&shape, position);
    pc_init_body(body, PC_BODY_DYNAMIC, &shape, 4000.0f);
}

/*
 * The demo's arcade feel over the realistic defaults: sharper steering, more
 * push, and a handbrake that slides sooner.
 */
static void init_arcade_handling(PC_HANDLING *h)
{
    pc_init_handling(h);
    h->steer_rate = 220.0f;
    h->steer_return = 400.0f;
    h->steer_falloff = 18.0f;
    h->engine_force = 6000.0f; /* more spins the car in any turn */
    h->engine_power = 110000.0f;
    h->handbrake_grip = 0.4f;
}

void pc_init_world(PC_WORLD *w)
{
    static const float cones[PC_WORLD_CONES][2] = {
        {110.0f, -45.0f}, {160.0f, 45.0f}, {210.0f, -45.0f}, {260.0f, 45.0f}};
    const PC_FLEET_VEHICLE *player = &pc_fleet[PC_PLAYER_KIND];
    PC_POLYGON body;
    PC_VEC2 sensor_position = {50.0f, 0.0f};
    PC_VEC2 origin = {0.0f, 0.0f};
    int i;

    pc_init_rectangle_polygon(&body, player->length, player->width);
    pc_init_vehicle(&w->car, 1.2, 15.0, &body);
    init_arcade_handling(&w->handling);
    w->handling.mass = player->mass;
    /* The car starts at the origin, where chassis.position is. */
    pc_set_polygon_position(&w->car.collider, origin);

    for (i = 0; i < PC_WORLD_CONES; i++) {
        init_box(&w->bodies[PC_WORLD_CONE + i], PC_BODY_DYNAMIC, 10.0f, 50.0f,
                 cones[i][0], cones[i][1]);
    }
    init_box(&w->bodies[PC_WORLD_CRATE], PC_BODY_DYNAMIC, 32.0f, 200.0f,
             -120.0f, -100.0f);
    init_box(&w->bodies[PC_WORLD_HEAVY_CRATE], PC_BODY_DYNAMIC, 56.0f,
             3000.0f, 120.0f, -130.0f);
    init_boulder(&w->bodies[PC_WORLD_BOULDER]);
    w->building_count = w->rail_count = w->service_count = 0;
    w->item_count = 0;
    memset(&w->stops, 0, sizeof(w->stops));
    memset(&w->delivery, 0, sizeof(w->delivery));
    w->delivery.random = 1;
    memset(w->items, 0, sizeof(w->items));
    w->props.count = w->props.on_road = 0;
    w->parked_count = 0;
    memset(&w->traffic, 0, sizeof(w->traffic));
    memset(&w->people, 0, sizeof(w->people));
    memset(&w->events, 0, sizeof(w->events));
    memset(&w->boats, 0, sizeof(w->boats));
    pc_index_world(w);
    memset(w->traffic_damage, 0, sizeof(w->traffic_damage));
    w->patrol = 1.0f;
    w->throttle = 0.0f;
    w->fuel = 1.0f;
    pc_init_damage(&w->car_damage, PC_PLAYER_KIND);
    memset(w->parked_damage, 0, sizeof(w->parked_damage));
    memset(w->hits, 0, sizeof(w->hits));
    w->hit_count = 0;
    w->crowded = 0;

    pc_init_rectangle_polygon(&w->sensor, 60.0f, 15.0f);
    pc_set_polygon_position(&w->sensor, sensor_position);
    w->sensor_hit = false;

    w->outside = PC_TERRAIN_ASPHALT;
    w->sea_steps = 0;
    w->sunk = false;
    w->sails = false;
    w->sail_steps = 0;
    _pc_init_tiles(w->tiles);
    pc_init_camera(&w->view, &w->car);
}
