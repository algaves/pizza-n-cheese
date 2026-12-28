/* The line on which the traffic goes round the van that was left. */
#include <math.h>

#include "people_internal.h"
#include "world_internal.h"

#define GOING 25.0f   /* pixels/s that the other line must allow to start */
#define AT_LINE 60.0f /* px to the lane's end: it waits at its line */

/* The lane, of those on its way, that is so many pixels ahead; or -1. */
static int find_lane(const PC_WORLD *w, const PC_TRAFFIC_CAR *car, float away)
{
    float start = -car->along;
    int i;

    for (i = 0; i < PC_MAX_ROUTE; i++) {
        start += w->traffic.map.tracks[car->route[i]].length;
        if (away <= start) {
            return car->route[i] < w->traffic.map.lane_count ? car->route[i]
                                                             : -1;
        }
    }
    return -1;
}

/*
 * True if it may start on its line past there: on that lane, on the turn into
 * it, or at the line before that turn. Farther back it would look along the
 * other line of streets where it has nothing to go round.
 */
static bool is_at_hand(const PC_WORLD *w, const PC_TRAFFIC_CAR *car, int lane)
{
    const PC_TRACK *own = &w->traffic.map.tracks[car->route[0]];

    if (car->route[0] >= w->traffic.map.lane_count) {
        return car->route[1] == lane;
    }
    return car->route[0] == lane ||
           (car->route[2] == lane && own->length - car->along < AT_LINE);
}

/* The line past it: over the other lane, or else by the curb; or 0. */
float _pc_choose_pass_side(const PC_WORLD *w, int index, float away,
                           const _PC_PIECE *there)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const float length = (pc_fleet[car->kind].length +
                          pc_fleet[p->car_damage.kind].length) /
                         2.0f;
    const float need = (pc_fleet[car->kind].width +
                        pc_fleet[p->car_damage.kind].width) /
                           2.0f +
                       _PC_PASS_ROOM;
    const float *van = p->car.collider.center;
    const int lane = find_lane(w, car, away);
    int side;

    if (lane < 0 || !is_at_hand(w, car, lane)) {
        return 0.0f;
    }

    for (side = -1; side <= 1; side += 2) {
        const float pass =
            fabsf(_pc_get_pass(&w->traffic.map, lane, side));
        const float aside = (float)side * fmaxf(pass, need);
        /* Beside it and a length past: walls, trees and who comes. */
        _PC_PIECE past = *there;

        past.at[0] = van[0] - past.way[0] * length - past.way[1] * aside;
        past.at[1] = van[1] - past.way[1] * length + past.way[0] * aside;
        past.start = 0.0f;
        past.length = 2.0f * length;
        if (_pc_look_along(w, index, &past) >= GOING) {
            return aside;
        }
    }
    return 0.0f;
}
