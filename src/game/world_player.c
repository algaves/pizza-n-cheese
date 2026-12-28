/* What a step does to each player alone, before and after what all share. */
#include <math.h>

#include "pc/collision.h"
#include "pc/ground.h"
#include "pc/van.h"

#include "boat_internal.h"
#include "walker_internal.h"
#include "world_internal.h"

#define ZOOM_NOTCHES_PER_S 6.0f /* with the key or stick held */
#define SENSOR_REACH 40.0f /* farther than its corners from its center */

void _pc_start_player(PC_WORLD *w, PC_PLAYER *p, const PC_INPUT *input,
                      const PC_TERRAIN_MAP *map, _PC_TURN *turn, float dt)
{
    const PC_POLYGON *car = &p->car.collider;
    PC_GROUND ground;
    PC_HANDLING handling; /* as the damage leaves it */
    PC_TERRAIN_TYPE under;
    bool spanned;

    turn->controls = input->controls;
    _pc_use_input(w, p, input);
    if (p->walker.start_steps > 0 || pc_is_on_foot(p)) {
        p->walker.start_steps -= p->walker.start_steps > 0;
        turn->controls.throttle = turn->controls.steering = 0.0f;
        turn->controls.handbrake = true;
    }
    /* Half sunk it cannot drive out; the zoom is the camera's. */
    if (p->sea_steps >= PC_SEA_CONTROL_STEPS) {
        turn->controls.throttle = turn->controls.steering = 0.0f;
        turn->controls.handbrake = false;
    }
    if (!pc_is_aboard(p)) { /* a boat burns none */
        _pc_limit_empty(p, &turn->controls);
    }
    turn->from[0] = car->center[0];
    turn->from[1] = car->center[1];
    _pc_use_seat(w, p, input->seat);
    p->delivery.loaded = p->delivery.dropped = p->delivery.rang = false;
    p->delivery.tossed = false;
    p->delivery.late = p->delivery.lost = false;
    turn->kept = p->car_damage;
    turn->before = p->car;

    pc_apply_damage(&handling, &p->handling, &p->car_damage);
    pc_sample_ground(&ground, &p->car, &handling, map);
    /* Under a clear span it is not on the asphalt that the tiles have there. */
    spanned = pc_is_player_low(w, p) &&
              pc_has_span(&w->heights, car->center[0], car->center[1]);
    under = pc_get_world_terrain(w, car->center[0], car->center[1], spanned);
    /* The sea all but stops a car: what sails goes as in the shallows. */
    if (spanned || (p->sails && under == PC_TERRAIN_SEA)) {
        const PC_TERRAIN *t =
            pc_get_terrain(p->sails && under == PC_TERRAIN_SEA
                               ? PC_TERRAIN_WATER
                               : under);

        ground = (PC_GROUND){{t->grip, t->grip},
                             {t->stiffness, t->stiffness},
                             {t->rolling, t->rolling},
                             t->drag};
    }
    if (pc_is_aboard(p)) {
        const int kind = w->boats.items[p->aboard - 1].kind;

        _pc_drive_boat(&p->car, (PC_BOAT_KIND)kind, &turn->controls, dt);
    } else {
        if (!_pc_is_airborne(w, p)) {
            pc_drive_vehicle_on(&p->car, &handling, &ground, &turn->controls,
                                dt);
        }
        _pc_step_fall(w, p, &handling, dt, &turn->before);
    }
    p->throttle = turn->controls.throttle;
    if (!pc_is_aboard(p)) { /* a boat has its own */
        const float tank = pc_get_van(p->car_damage.kind)->tank_seconds;

        p->fuel =
            fmaxf(p->fuel - fabsf(turn->controls.throttle) * dt / tank, 0.0f);
    }
}

/* What is ahead of his car. */
static void sense(const PC_WORLD *w, PC_PLAYER *p)
{
    PC_HIT_REF refs[_PC_MAX_OBSTACLES];
    PC_VEC2 move;
    int i, count;

    p->sensor_hit = false;
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        p->sensor_hit = p->sensor_hit ||
                        pc_collide_polygons(&p->sensor, &w->bodies[i].shape,
                                            move);
    }
    for (i = 0; i < w->parked_count; i++) {
        p->sensor_hit = p->sensor_hit ||
                        pc_collide_polygons(&p->sensor, &w->parked[i].shape,
                                            move);
    }
    for (i = 0; i < w->traffic.count; i++) {
        p->sensor_hit =
            p->sensor_hit ||
            (pc_collide_polygons(&p->sensor,
                                 &w->traffic.cars[i].vehicle.collider, move) &&
             !_pc_is_above_player(
                 w, p, w->traffic.cars[i].vehicle.collider.center));
    }
    count = _pc_find_obstacles(w, p->sensor.center, SENSOR_REACH, refs,
                               _PC_MAX_OBSTACLES);
    for (i = 0; i < count && !p->sensor_hit; i++) {
        PC_BODY body;

        _pc_get_obstacle(w, refs[i], &body);
        p->sensor_hit = pc_collide_polygons(&p->sensor, &body.shape, move) &&
                        !_pc_is_above_player(w, p, body.shape.center);
    }
}

void _pc_finish_player(PC_WORLD *w, PC_PLAYER *p, const PC_INPUT *input,
                       const _PC_TURN *turn, float dt)
{
    const PC_POLYGON *car = &p->car.collider;
    PC_VEC2 moved;

    if (pc_is_aboard(p)) {
        p->car_damage = turn->kept;
    }
    _pc_step_water(w, p); /* before the sensor follows the car */
    _pc_step_services(w, p, dt);
    if (!pc_is_on_foot(p)) { /* they are the van's */
        _pc_step_items(w, p);
    }
    _pc_step_walker(w, p, &input->controls, dt);
    _pc_step_delivery(w, p, input->controls.horn);

    moved[0] = car->center[0] - turn->from[0];
    moved[1] = car->center[1] - turn->from[1];
    pc_translate_polygon(&p->sensor, moved);
    pc_rotate_polygon(&p->sensor, p->sensor.angle - car->angle, car->center);

    sense(w, p);

    pc_zoom_camera(&p->view, input->controls.zoom * ZOOM_NOTCHES_PER_S * dt);
    _pc_update_view(p, dt);
}
