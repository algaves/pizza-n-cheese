/*
 * The van that the player leaves on a lane: who comes behind it goes round, on
 * the side with room, or the queue would stand until he drives off.
 */
#include <math.h>

#include "people_internal.h"
#include "world_internal.h"

#define SEEN 280.0f /* px to its middle: from here on it goes round, also from
                       before a wide junction */
#define STOP_SHORT 70.0f /* px kept to it when there is no way past yet */
#define PULL_ROOM 55.0f  /* px to it, nose to tail, that pulling out takes */
#define ROOM 3.0f     /* px between the two, side by side */
#define PASSING 35.0f /* pixels/s, while going round */
#define GOING 25.0f   /* pixels/s that the other line must allow to start */
#define ASIDE 12.0f   /* px of aim from which it is going round */
#define OUT 10.0f     /* px aside: farther out, traffic_recover.c backs it */
#define AT_LINE 60.0f /* px to the lane's end: it waits at its line */
#define BOXED 480     /* steps standing behind it before it backs away */

static bool is_left(const PC_WORLD *w)
{
    return pc_is_on_foot(w) && !pc_is_afloat(w) &&
           pc_get_player_speed(w) < 3.0f;
}

/*
 * Pixels along the path to the van's middle, if it stands on it; then at is the
 * piece there.
 */
static float find_van(const PC_WORLD *w, const PC_TRAFFIC_CAR *car,
                      const _PC_PIECE *pieces, int count,
                      const _PC_PIECE **at)
{
    const float beside = (pc_fleet[car->kind].width +
                          pc_fleet[w->car_damage.kind].width) /
                             2.0f +
                         ROOM;
    int i;

    for (i = 0; i < count && pieces[i].start < SEEN; i++) {
        const _PC_PIECE *p = &pieces[i];
        const float dx = w->car.collider.center[0] - p->at[0];
        const float dy = w->car.collider.center[1] - p->at[1];
        const float along = dx * p->way[0] + dy * p->way[1];

        if (along >= 0.0f && along <= p->length &&
            fabsf(dy * p->way[0] - dx * p->way[1]) < beside) {
            *at = p;
            return p->start + along;
        }
    }
    return _PC_NO_HIT;
}

/* The speed that a line so far right of the track allows. */
static float look(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                  int count, float aside, float kept_player)
{
    const _PC_MANNER how = {_PC_BRAKING, 2.0f,  10.0f, kept_player,
                            10.0f,       0.3f,  false, false};
    _PC_PIECE moved[_PC_MAX_PIECES];
    int i;

    for (i = 0; i < count; i++) {
        moved[i] = pieces[i];
        moved[i].at[0] -= pieces[i].way[1] * aside;
        moved[i].at[1] += pieces[i].way[0] * aside;
    }
    return _pc_look_with(w, index, moved, count, &how);
}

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
static float choose_side(const PC_WORLD *w, int index, int lane,
                         const _PC_PIECE *there)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const float length = (pc_fleet[car->kind].length +
                          pc_fleet[w->car_damage.kind].length) /
                         2.0f;
    const float need = (pc_fleet[car->kind].width +
                        pc_fleet[w->car_damage.kind].width) /
                           2.0f +
                       ROOM;
    const float *van = w->car.collider.center;
    int side;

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

float _pc_look_past(PC_WORLD *w, int index, const _PC_PIECE *pieces, int count)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const float length = (pc_fleet[car->kind].length +
                          pc_fleet[w->car_damage.kind].length) /
                         2.0f;
    const float angle = car->vehicle.collider.angle / _PC_DEGREES;
    const float ahead =
        (w->car.collider.center[0] - car->vehicle.collider.center[0]) *
            cosf(angle) +
        (w->car.collider.center[1] - car->vehicle.collider.center[1]) *
            sinf(angle);
    const _PC_PIECE *there = NULL;
    float away = _PC_NO_HIT;

    if (!is_left(w) || (fabsf(car->aim) > ASIDE && ahead < -length - 6.0f)) {
        car->aim = 0.0f;
    } else if (fabsf(car->aim) <= ASIDE) {
        car->aim = 0.0f;
        away = find_van(w, car, pieces, count, &there);
        if (away > 0.0f && away < SEEN && away - length >= PULL_ROOM) {
            const int lane = find_lane(w, car, away);

            if (lane >= 0 && is_at_hand(w, car, lane)) {
                car->aim = choose_side(w, index, lane, there);
            }
        }
    }
    if (car->aim != 0.0f) {
        return fminf(PASSING,
                     fminf(look(w, index, pieces, count, car->aside, 3.0f),
                           look(w, index, pieces, count, car->aim, 3.0f)));
    }
    if (is_left(w) && fabsf(car->aside) > OUT) { /* still coming back */
        return look(w, index, pieces, count, car->aside, 10.0f);
    }
    return away < SEEN
               ? look(w, index, pieces, count, 0.0f, STOP_SHORT)
               : _pc_look_ahead(w, index, pieces, count);
}

bool _pc_is_by_left_van(const PC_WORLD *w, int index)
{
    const float *at = w->traffic.cars[index].vehicle.collider.center;

    return is_left(w) && hypotf(w->car.collider.center[0] - at[0],
                                w->car.collider.center[1] - at[1]) < SEEN;
}

bool _pc_is_boxed_in(const PC_WORLD *w, int index)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const _PC_MANNER close = {_PC_BRAKING, 2.0f, PULL_ROOM, PULL_ROOM,
                              PULL_ROOM,   0.0f, false,     false};
    const _PC_MANNER queued = {_PC_BRAKING, 2.0f, 20.0f, PULL_ROOM,
                               20.0f,       0.0f, false, false};
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const _PC_PIECE *there;
    int count;

    if (car->duty != PC_DUTY_NONE || car->stood <= BOXED || fabsf(car->aside) > OUT ||
        !is_left(w)) {
        return false;
    }
    count = _pc_get_path(&w->traffic.map, car, SEEN, pieces);
    if (find_van(w, car, pieces, count, &there) >= SEEN) {
        /* Or it is the queue behind it that leaves no room. */
        return hypotf(w->car.collider.center[0] -
                          car->vehicle.collider.center[0],
                      w->car.collider.center[1] -
                          car->vehicle.collider.center[1]) < 2.0f * SEEN &&
               _pc_look_with(w, index, pieces, count, &queued) <= 0.0f;
    }
    return _pc_look_with(w, index, pieces, count, &close) <= 0.0f;
}
