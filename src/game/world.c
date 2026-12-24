#include "pc/world.h"

#include <stddef.h>

#include "pc/collision.h"
#include "pc/response.h"
#include "pc/timestep.h"

void pc_init_world(PC_WORLD *w)
{
    PC_POLYGON body;
    PC_VEC2 obstacle_position = {100.0f, 100.0f};
    PC_VEC2 wall_position = {350.0f, 250.0f};
    PC_VEC2 sensor_position = {50.0f, 0.0f};
    PC_VEC2 origin = {0.0f, 0.0f};

    pc_init_rectangle_polygon(&body, 40.0f, 15.0f);
    pc_init_vehicle(&w->car, 1.2, 15.0, &body);
    pc_init_handling(&w->handling);
    /* The car starts at the origin, where chassis.position is. */
    pc_set_polygon_position(&w->car.collider, origin);

    pc_init_rectangle_polygon(&w->obstacle, 80.0f, 80.0f);
    pc_set_polygon_position(&w->obstacle, obstacle_position);

    pc_init_rectangle_polygon(&w->wall, 120.0f, 120.0f);
    pc_set_polygon_position(&w->wall, wall_position);
    pc_scale_polygon(&w->wall, 2.0f, 2.0f);

    pc_init_rectangle_polygon(&w->sensor, 60.0f, 15.0f);
    pc_set_polygon_position(&w->sensor, sensor_position);

    w->sensor_hit = false;
    w->sprite_position[0] = 0.0f;
    w->sprite_position[1] = 0.0f;
    pc_init_camera(&w->view, &w->car);
}

void pc_step_world(PC_WORLD *w, const PC_CONTROLS *input)
{
    PC_POLYGON *car = &w->car.collider;
    PC_VEC2 moved, move;

    moved[0] = -car->center[0];
    moved[1] = -car->center[1];

    pc_drive_vehicle(&w->car, &w->handling,
                     (input->throttle > 0.0f) - (input->throttle < 0.0f),
                     input->handbrake,
                     (input->steering > 0.0f) - (input->steering < 0.0f),
                     (float)(PC_STEP_MS / 1000.0));
    pc_rotate_polygon(&w->wall, (float)(0.025 * PC_STEP_MS), NULL);

    if (pc_collide_polygons(car, &w->obstacle, move)) {
        pc_shove_vehicle(&w->car, &w->obstacle, move);
    }
    if (pc_collide_polygons(car, &w->wall, move)) {
        pc_collide_vehicle_wall(&w->car, move, 0.2f);
    }

    w->sprite_position[0] = car->center[0];
    w->sprite_position[1] = car->center[1];

    moved[0] += car->center[0];
    moved[1] += car->center[1];
    pc_translate_polygon(&w->sensor, moved);
    pc_rotate_polygon(&w->sensor, w->sensor.angle - car->angle, car->center);

    w->sensor_hit = pc_collide_polygons(&w->sensor, &w->obstacle, move) ||
                    pc_collide_polygons(&w->sensor, &w->wall, move);

    pc_update_camera(&w->view, &w->car, (float)(PC_STEP_MS / 1000.0));
}
