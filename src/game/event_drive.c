/* How a vehicle on duty drives: its way, its speed and passing the others. */
#include <math.h>

#include "people_internal.h"

#define BOOST 1.6f          /* times the speed that the road allows, */
#define FUGITIVE_BOOST 1.5f
#define HUNTING_BOOST 3.0f  /* after the player, */
#define HUNTING_SPEED 350.0f /* pixels/s at most: to stop within its sight */
#define HUNTING_GRIP 1.4f   /* times SIDEWAYS and CHANGING */
#define SIDEWAYS 55.0f      /* pixels/s^2: no more than this in a curve */
#define CHANGING 35.0f      /* the same while it goes from line to line */
#define PASSING 120.0f      /* pixels/s beside those that stand */
#define HUNTING_PASS 190.0f /* the same after the player */
#define SQUEEZING 45.0f     /* pixels/s with less than TIGHT to them */
#define TIGHT 3.5f          /* pixels at each side */
#define PULL_OUT 25.0f      /* pixels/s: from behind one that stands */
#define BETTER 15.0f        /* pixels/s that passing has to gain */
#define SLOPE_OUT 0.25f     /* pixels aside for each one ahead, */
#define ROUND_FROM 12.0f    /* px of aim: more than pulling over */
#define SLOPE_ROUND 0.4f
#define SLOPE_BACK 0.12f    /* less until its tail is clear too */
#define FASTEST_ASIDE 30.0f /* pixels/s */

/* It keeps what it needs to pull out, but comes near the player. */
static const _PC_MANNER manner = {_PC_DUTY_BRAKING, 0.5f, 60.0f, 5.0f, 30.0f,
                                  0.2f, false, false};

static int find_number(const PC_WORLD *w, int index)
{
    const PC_EMERGENCY *now = &w->events.now;
    int n = 0;

    while (n < now->car_count && now->cars[n] != index) {
        n++;
    }
    return n < now->car_count ? n : -1;
}

void _pc_keep_way(PC_WORLD *w, int index)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    PC_EMERGENCY *now = &w->events.now;
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const int n = find_number(w, index);
    int p, i;

    if (n < 0 || now->at[n] < 0) {
        return;
    }
    p = now->at[n];
    if (p >= now->way_count || now->way[p] != car->route[0]) {
        for (p = 0; p < now->way_count && now->way[p] != car->route[0]; p++) {
        }
    }
    if (p == now->way_count) { /* something took it off: on at random */
        return;
    }
    now->at[n] = p;
    for (i = 1; i < PC_MAX_ROUTE; i++) {
        const PC_TRACK *before = &map->tracks[car->route[i - 1]];

        if (p + i < now->way_count) {
            car->route[i] = now->way[p + i];
        } else if (car->route[i] < before->next ||
                   car->route[i] >= before->next + before->next_count) {
            car->route[i] = _pc_choose_next(car, before);
        }
    }
}

void _pc_leave_way(PC_WORLD *w, int index)
{
    const int n = find_number(w, index);

    if (n >= 0) {
        w->events.now.at[n] = -1;
    }
}

/* What its way allows, without anything on it. */
static float get_free_speed(const PC_WORLD *w, int index,
                            const _PC_PIECE *pieces, int count)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const bool hunting = _pc_is_hunting(w, index);
    const float boost = hunting                          ? HUNTING_BOOST
                        : car->duty == PC_DUTY_FUGITIVE ? FUGITIVE_BOOST
                                                        : BOOST;
    /* It needs some of what the tires hold to change its line. */
    const float sideways =
        (fabsf(car->aim - car->aside) > 2.0f ? CHANGING : SIDEWAYS) *
        (hunting ? HUNTING_GRIP : 1.0f);
    const float braking = _pc_get_braking(w, index);
    float speed = hunting ? HUNTING_SPEED : _PC_DUTY_SPEED;
    int i;

    for (i = 0; i < count; i++) {
        const _PC_PIECE *p = &pieces[i];
        float own = p->speed * boost;

        if (i > 0) {
            const float *a = pieces[i - 1].way, *b = p->way;
            const float turn = fabsf(atan2f(a[0] * b[1] - a[1] * b[0],
                                            a[0] * b[0] + a[1] * b[1]));

            own = fminf(own,
                        sqrtf(sideways * p->length / fmaxf(turn, 1e-4f)));
        }
        speed = fminf(speed, _pc_get_firm_speed(braking, own, p->start));
    }
    return speed;
}

/* The speed that what is ahead leaves, on a line so far right of its track. */
static float look_aside(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                        int count, float aside, const _PC_MANNER *how)
{
    _PC_PIECE moved[_PC_MAX_PIECES];
    int i;

    for (i = 0; i < count; i++) {
        moved[i] = pieces[i];
        moved[i].at[0] -= pieces[i].way[1] * aside;
        moved[i].at[1] += pieces[i].way[0] * aside;
    }
    return _pc_look_with(w, index, moved, count, how);
}

/* Which line it takes: its lane's middle if that is free, or beside it. */
static float choose_line(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                         int count, float free_speed)
{
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const int lane =
        car->route[0] < map->lane_count ? car->route[0] : car->route[1];
    _PC_MANNER how = manner;
    float best, line = 0.0f;
    int side;

    /* Those on duty go in a row; and beside one, it has not passed it yet. */
    how.blind = how.beside = true;
    best = look_aside(w, index, pieces, count, 0.0f, &how);
    if (best >= free_speed) {
        return 0.0f;
    }
    for (side = -1; side <= 1; side += 2) {
        const float pass = _pc_get_pass(map, lane, side);
        float speed;

        if (pass == 0.0f) {
            continue;
        }
        speed = look_aside(w, index, pieces, count, pass, &how) +
                (car->aim == pass ? BETTER : -BETTER);
        if (speed > best) {
            best = speed;
            line = pass;
        }
    }
    return line;
}

float _pc_choose_duty_speed(PC_WORLD *w, int index)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const int count = _pc_get_path(
        &w->traffic.map, car, _pc_get_sight(w, index), pieces);
    const float free_speed = get_free_speed(w, index, pieces, count);
    float speed = look_aside(w, index, pieces, count, car->aside, &manner);

    car->aim = choose_line(w, index, pieces, count, free_speed);
    if (car->aim != car->aside) {
        _PC_MANNER close = manner;
        float slowly;

        /* It has to roll to get out from behind who stands. */
        close.kept = close.kept_player = close.kept_duty = 4.0f;
        slowly = fminf(PULL_OUT, look_aside(w, index, pieces, count,
                                            car->aside, &close));
        speed = fminf(fmaxf(speed, slowly),
                      look_aside(w, index, pieces, count, car->aim, &manner));
    }
    if (fabsf(car->aside) > 2.0f || fabsf(car->aim) > 2.0f) {
        _PC_MANNER wide = manner;

        speed = fminf(speed,
                      _pc_is_hunting(w, index) ? HUNTING_PASS : PASSING);
        /* Slowly where it is narrow: they may move aside too. */
        wide.side = TIGHT;
        wide.kept = wide.kept_player = wide.kept_duty = 0.0f;
        speed = fminf(speed, fmaxf(look_aside(w, index, pieces, count,
                                              car->aside, &wide),
                                   SQUEEZING));
    }
    return fminf(speed, free_speed);
}

float _pc_get_aside(const PC_TRAFFIC_CAR *car, float seconds)
{
    const float speed = fmaxf(car->vehicle.velocity[0] * car->vehicle.ppu, 0.0f);
    /* One that goes round a van that was left has less road to do it in. */
    const float slope =
        fabsf(car->aim) < fabsf(car->aside) ? SLOPE_BACK
        : car->duty == PC_DUTY_NONE && fabsf(car->aim) > ROUND_FROM
            ? SLOPE_ROUND
                                            : SLOPE_OUT;
    const float most = fminf(speed * slope, FASTEST_ASIDE) * seconds;

    return car->aside + fminf(fmaxf(car->aim - car->aside, -most), most);
}
