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
#define PASSING 35.0f /* pixels/s, while going round */
#define ASIDE 12.0f   /* px of aim from which it is going round */
#define OUT 10.0f     /* px aside: farther out, traffic_recover.c backs it */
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
                         _PC_PASS_ROOM;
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
    /* One on a call brings the line on which it passed others: too narrow. */
    const bool anew = car->duty != PC_DUTY_NONE && ahead > length + PULL_ROOM;
    const _PC_PIECE *there = NULL;
    float away = _PC_NO_HIT;

    if (!is_left(w) || (fabsf(car->aim) > ASIDE && ahead < -length - 6.0f)) {
        car->aim = 0.0f;
    } else if (anew || fabsf(car->aim) <= ASIDE) {
        car->aim = 0.0f;
        away = find_van(w, car, pieces, count, &there);
        if (away > 0.0f && away < SEEN && away - length >= PULL_ROOM) {
            car->aim = _pc_choose_pass_side(w, index, away, there);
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

bool _pc_may_go_round(const PC_WORLD *w, int index)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const int lane =
        car->route[0] < map->lane_count ? car->route[0] : car->route[1];

    return car->duty == PC_DUTY_NONE ||
           (car->duty == PC_DUTY_RESPONDER && _pc_is_by_left_van(w, index) &&
            _pc_get_pass(map, lane, -1) == 0.0f &&
            _pc_get_pass(map, lane, 1) == 0.0f);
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

    if (car->stood <= BOXED || fabsf(car->aside) > OUT || !is_left(w) ||
        !_pc_may_go_round(w, index)) {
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
