#include "pc/world.h"

#include <math.h>

#include "pc/collision.h"
#include "pc/contact.h"
#include "pc/ground.h"
#include "pc/timestep.h"
#include "pc/vehicle_body.h"

#include "world_internal.h"

#define BOULDER_SPEED 60.0f /* pixels/s */
#define BOULDER_REACH 250.0f /* turns around at x = +-this */
#define ZOOM_NOTCHES_PER_S 6.0f /* with the key or stick held */

/* Steps the loose bodies, then collides them and the car. */
static void step_bodies(PC_WORLD *w, const PC_TERRAIN_MAP *map, float dt)
{
    const float ppm = w->handling.pixels_per_meter;
    PC_BODY *boulder = &w->bodies[PC_WORLD_BOULDER];
    /* The loose bodies, the buildings near them, and the car last */
    PC_BODY scratch[PC_WORLD_BODY_COUNT + PC_MAX_BUILDINGS + 1];
    PC_BODY loaded;
    PC_CONTACT contacts[PC_MAX_CONTACTS];
    int i, count, near, total;

    if (boulder->shape.center[0] * w->patrol > BOULDER_REACH) {
        w->patrol = -w->patrol;
    }
    /* Back to its speed and lane every step, so it shoves what it meets. */
    boulder->velocity[0] = w->patrol * BOULDER_SPEED;
    boulder->velocity[1] = _PC_BOULDER_LANE - boulder->shape.center[1];

    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        PC_BODY *b = &w->bodies[i];

        pc_step_body(b,
                     pc_get_terrain(pc_get_terrain_at(map, b->shape.center[0],
                                                      b->shape.center[1])),
                     ppm, dt);
        scratch[i] = *b;
    }

    pc_load_vehicle_body(&loaded, &w->car, &w->handling);
    scratch[PC_WORLD_BODY_COUNT] = loaded; /* to seek buildings around it */
    near = _pc_find_near_buildings(w, scratch, PC_WORLD_BODY_COUNT + 1,
                                   scratch + PC_WORLD_BODY_COUNT + 1);
    /* The last building takes the car's place, and the car goes past them. */
    scratch[PC_WORLD_BODY_COUNT] = scratch[PC_WORLD_BODY_COUNT + near];
    total = PC_WORLD_BODY_COUNT + near + 1;
    scratch[total - 1] = loaded;
    count = pc_find_contacts(scratch, total, contacts, PC_MAX_CONTACTS);
    pc_solve_contacts(scratch, contacts, count, ppm);
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        w->bodies[i] = scratch[i];
    }
    pc_store_vehicle_body(&scratch[total - 1], &loaded, &w->car,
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
    for (i = 0; i < w->building_count; i++) {
        w->sensor_hit = w->sensor_hit ||
                        pc_collide_polygons(&w->sensor, &w->buildings[i].shape,
                                            move);
    }

    pc_zoom_camera(&w->view, input->zoom * ZOOM_NOTCHES_PER_S * dt);
    pc_update_camera(&w->view, &w->car, dt);
}
