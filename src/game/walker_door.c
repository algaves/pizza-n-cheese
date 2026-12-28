/*
 * Where each delivery vehicle's doors are, and whether one has room:
 * DESIGN.md, "Getting in and out".
 */
#include <math.h>

#include "walker_internal.h"
#include "world_internal.h"

#define BESIDE 5.0f   /* px from the flank to the strip's middle, */
#define BEHIND 1.0f   /* from Stand back: with his radius, the design's 5 */
#define PILED 3.0f    /* px farther out with boxes, clear of the roof */
#define SPACING 3.0f  /* px between the places looked at */
#define NEAR 40.0f    /* px: traffic this near the driver's door, */
#define SOON 1.5f     /* s: now or then, is on his side */

void _pc_get_door_point(PC_FLEET_KIND kind, int side, int point, PC_VEC2 out)
{
    static const float points[PC_FLEET_KINDS][_PC_DOOR_POINTS][2] = {
        [PC_FLEET_DELIVERY_A] = {{-2.0f, -13.5f}, {1.5f, -12.5f},
                                 {2.5f, -10.5f}, {4.0f, -7.5f}, {6.5f, -2.8f}},
        [PC_FLEET_DELIVERY_B] = {{-8.0f, -12.0f}, {-4.5f, -11.0f},
                                 {-3.5f, -9.0f}, {-2.5f, -6.0f},
                                 {-1.6f, -1.3f}},
        [PC_FLEET_DELIVERY_C] = {{4.5f, -12.5f}, {7.0f, -11.5f},
                                 {7.5f, -9.5f}, {8.0f, -6.5f}, {8.5f, -1.8f}},
        [PC_FLEET_DELIVERY_D] = {{-7.0f, -12.5f}, {-3.5f, -11.5f},
                                 {-2.5f, -9.5f}, {-1.2f, -6.5f},
                                 {0.2f, -1.9f}}};

    out[0] = points[kind][point][0];
    out[1] = side == 0 ? points[kind][point][1] : -points[kind][point][1];
}

void _pc_get_stand(const PC_PLAYER *p, int side, int point, PC_VEC2 out)
{
    _pc_get_door_point((PC_FLEET_KIND)p->car_damage.kind, side, point, out);
    if (point == _PC_DOOR_STAND && p->walker.carrying) {
        out[1] += side == 0 ? -PILED : PILED;
    }
}

void _pc_place_beside(const float *center, float angle, const PC_VEC2 local,
                      PC_VEC2 out)
{
    const float c = cosf(angle / _PC_DEGREES), s = sinf(angle / _PC_DEGREES);

    out[0] = center[0] + c * local[0] - s * local[1];
    out[1] = center[1] + s * local[0] + c * local[1];
}

bool _pc_has_door_room(const PC_WORLD *w, const PC_PLAYER *p,
                       const _PC_MOVERS *movers, const PC_POLYGON *van,
                       PC_FLEET_KIND kind, int side)
{
    /* The front of each door's hinge. */
    static const float hinges[PC_FLEET_KINDS] = {
        [PC_FLEET_DELIVERY_A] = 8.6f, [PC_FLEET_DELIVERY_B] = 2.6f,
        [PC_FLEET_DELIVERY_C] = 12.0f, [PC_FLEET_DELIVERY_D] = 4.4f};
    const float y = (side == 0 ? -1.0f : 1.0f) *
                    (pc_fleet[kind].width / 2.0f + BESIDE);
    const float end = hinges[kind] - pc_people[p->walker.person.kind].radius;
    PC_VEC2 stand, local, at;
    float x;

    _pc_get_door_point(kind, side, _PC_DOOR_STAND, stand);
    if (p->walker.carrying) { /* where he will stand with the boxes */
        local[0] = stand[0];
        local[1] = stand[1] + (side == 0 ? -PILED : PILED);
        _pc_place_beside(van->center, van->angle, local, at);
        if (!_pc_can_walk(w, p, movers, van->center, at)) {
            return false;
        }
    }
    for (x = stand[0] - BEHIND;; x = fminf(x + SPACING, end)) {
        local[0] = x;
        local[1] = y;
        _pc_place_beside(van->center, van->angle, local, at);
        if (!_pc_can_walk(w, p, movers, van->center, at)) {
            return false;
        }
        if (x >= end) {
            return true;
        }
    }
}

static bool is_traffic_beside(const PC_WORLD *w, const PC_POLYGON *van,
                              PC_FLEET_KIND kind)
{
    const float c = cosf(van->angle / _PC_DEGREES);
    const float s = sinf(van->angle / _PC_DEGREES);
    PC_VEC2 stand, door;
    int i;

    _pc_get_door_point(kind, 0, _PC_DOOR_STAND, stand);
    _pc_place_beside(van->center, van->angle, stand, door);
    for (i = 0; i < w->traffic.count; i++) {
        const PC_VEHICLE *v = &w->traffic.cars[i].vehicle;
        const float *at = v->collider.center;
        const float way = v->collider.angle / _PC_DEGREES;
        const float ahead = v->velocity[0] * v->ppu * SOON;
        const float dx = door[0] - at[0], dy = door[1] - at[1];
        /* How far along the way it goes in that time it is nearest. */
        const float along = fminf(
            fmaxf(dx * cosf(way) + dy * sinf(way), 0.0f), fmaxf(ahead, 0.0f));
        const float x = at[0] + cosf(way) * along;
        const float y = at[1] + sinf(way) * along;

        /* On the driver's side of the van: its y < 0. */
        if (hypotf(door[0] - x, door[1] - y) < NEAR &&
            c * (y - van->center[1]) - s * (x - van->center[0]) <
                -pc_fleet[kind].width / 2.0f) {
            return true;
        }
    }
    return false;
}

int _pc_choose_door(const PC_WORLD *w, const PC_PLAYER *p,
                    const _PC_MOVERS *movers, const PC_POLYGON *van,
                    PC_FLEET_KIND kind, int first)
{
    int i;

    if (is_traffic_beside(w, van, kind)) {
        first = 1;
    }
    for (i = 0; i < 2; i++) {
        const int side = i == 0 ? first : 1 - first;

        if (_pc_has_door_room(w, p, movers, van, kind, side)) {
            return side;
        }
    }
    return -1;
}
