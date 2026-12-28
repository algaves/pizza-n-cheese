/* What a police car needs to go straight at the player: land, and no wall. */
#include <math.h>

#include "pc/collision.h"

#include "people_internal.h"

#define STRETCH 100.0f /* pixels of the line looked over at a time */
#define SIDE_ROOM 3.0f /* pixels beside it */
#define RAM 40.0f      /* pixels/s, if he goes so fast: */
#define FLEEING 60.0f
#define LOW 4.0f       /* pixels under the land: no way for it */

void _pc_get_player_motion(const PC_WORLD *w, PC_VEC2 at, PC_VEC2 going)
{
    PC_BODY car;

    pc_get_player_place(w, at);
    going[0] = going[1] = 0.0f;
    if (!pc_is_on_foot(w)) {
        pc_load_vehicle_body(&car, &w->car, &w->handling);
        going[0] = car.velocity[0];
        going[1] = car.velocity[1];
    }
}

bool _pc_is_hunting(const PC_WORLD *w, int index)
{
    return w->events.wanted.on &&
           w->traffic.cars[index].duty == PC_DUTY_PURSUER &&
           !pc_is_on_foot(w) && _pc_is_in_reach(w);
}

float _pc_get_ram(const PC_WORLD *w)
{
    const float his = fabsf(pc_get_player_speed(w)) / 3.6f *
                      w->handling.pixels_per_meter;

    return w->throttle == 0.0f ? 0.0f : RAM * fminf(his / FLEEING, 1.0f);
}

/* True if the land goes on all the way: only his car has a height. */
static bool is_land(const PC_WORLD *w, const PC_VEC2 from, const PC_VEC2 to)
{
    const int count =
        1 + (int)(hypotf(to[0] - from[0], to[1] - from[1]) / 20.0f);
    int i;

    for (i = 0; i <= count; i++) {
        const float t = (float)i / (float)count;

        if (pc_get_world_height(w, from[0] + (to[0] - from[0]) * t,
                                from[1] + (to[1] - from[1]) * t,
                                false) < -LOW) {
            return false;
        }
    }
    return true;
}

/* True if no wall is between it and him; it goes round posts and trees. */
static bool is_line_clear(const PC_WORLD *w, const PC_TRAFFIC_CAR *car,
                          const PC_VEC2 to)
{
    const float *from = car->vehicle.collider.center;
    const float dx = to[0] - from[0], dy = to[1] - from[1];
    const float length = fmaxf(hypotf(dx, dy), 1.0f);
    const float width = pc_fleet[car->kind].width + 2.0f * SIDE_ROOM;
    PC_VEC2 middle = {from[0] + dx / 2.0f, from[1] + dy / 2.0f};
    PC_HIT_REF refs[_PC_MAX_OBSTACLES];
    PC_POLYGON strip;
    float s;
    int i;

    pc_init_rectangle_polygon(&strip, length, width);
    pc_set_polygon_position(&strip, middle);
    pc_set_polygon_angle(&strip, atan2f(dy, dx) * _PC_DEGREES);
    for (s = STRETCH / 2.0f; s < length + STRETCH / 2.0f; s += STRETCH) {
        const PC_VEC2 at = {from[0] + dx * s / length,
                            from[1] + dy * s / length};
        const int count = _pc_find_obstacles(
            w, at, (STRETCH + width) / 2.0f, refs, _PC_MAX_OBSTACLES);

        for (i = 0; i < count; i++) {
            PC_BODY body;
            PC_VEC2 push;

            if (refs[i].type == PC_HIT_TREE || refs[i].type == PC_HIT_LAMP ||
                refs[i].type == PC_HIT_LIGHT) {
                continue;
            }
            _pc_get_obstacle(w, refs[i], &body);
            if (pc_collide_polygons(&strip, &body.shape, push)) {
                return false;
            }
        }
    }
    return true;
}

bool _pc_is_line_open(const PC_WORLD *w, const PC_TRAFFIC_CAR *car,
                      const PC_VEC2 to)
{
    return is_land(w, car->vehicle.collider.center, to) &&
           is_line_clear(w, car, to);
}
