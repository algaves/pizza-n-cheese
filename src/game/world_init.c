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

void pc_init_world(PC_WORLD *w)
{
    PC_PLAYER *p = &w->players[0];
    static const float cones[PC_WORLD_CONES][2] = {
        {110.0f, -45.0f}, {160.0f, 45.0f}, {210.0f, -45.0f}, {260.0f, 45.0f}};
    const PC_FLEET_VEHICLE *player = &pc_fleet[PC_PLAYER_KIND];
    PC_POLYGON body;
    PC_VEC2 sensor_position = {50.0f, 0.0f};
    PC_VEC2 origin = {0.0f, 0.0f};
    int i;

    memset(w->players, 0, sizeof(w->players));
    w->player_count = 1;
    pc_init_rectangle_polygon(&body, player->length, player->width);
    pc_init_vehicle(&p->car, 1.2, 15.0, &body);
    _pc_get_player_handling(&p->handling, PC_PLAYER_KIND);
    /* The car starts at the origin, where chassis.position is. */
    pc_set_polygon_position(&p->car.collider, origin);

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
    p->delivery.random = 1;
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
    p->fuel = 1.0f;
    pc_init_damage(&p->car_damage, PC_PLAYER_KIND);
    memset(w->parked_damage, 0, sizeof(w->parked_damage));
    memset(w->hits, 0, sizeof(w->hits));
    w->hit_count = 0;
    w->crowded = 0;

    pc_init_rectangle_polygon(&p->sensor, 60.0f, 15.0f);
    pc_set_polygon_position(&p->sensor, sensor_position);

    w->outside = PC_TERRAIN_ASPHALT;
    _pc_init_tiles(w->tiles);
    pc_init_camera(&p->view, &p->car);
}
