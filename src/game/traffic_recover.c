/* What a vehicle does off its track: it stops, comes back or stays there. */
#include <math.h>

#include "pc/collision.h"

#include "people_internal.h"
#include "world_internal.h"

/* A push that is not a hit counts too. In a turn it is 30 degrees off. */
#define SHOVED 12.0f        /* pixels off its track */
#define SHOVED_DUTY 20.0f   /* the same at a siren's speed, from line to line */
#define SPUN 45.0f          /* degrees */
#define CALM 10.0f          /* pixels/s: slower than this has stopped */
#define CALM_STEPS 60       /* for as long */
#define BACK_ON 5.0f        /* pixels, and degrees: it is on its track */
#define BACK_ANGLE 20.0f
#define LOST 1440           /* steps trying before it gives up */
#define RETRY 1200          /* steps until it tries again, */
#define RETRY_DUTY 240      /* sooner with a siren: who was before it has gone */
#define TURNED 0.5f         /* pixels that a degree of turning counts as */
#define SAME_WAY 150.0f     /* degrees it turns at most */
#define NEW_TRACK 20.0f     /* pixels nearer that another has to be */
#define FULL_LOCK 25.0f     /* degrees to where it goes, for all the steering */
#define REJOIN_SPEED 30.0f  /* pixels/s */
#define CHASE_BACK 80.0f    /* the same for police that chase the player */
#define HUNT_BACK 130.0f    /* and in the van */
#define REJOIN_AIM 45.0f    /* pixels ahead, at least */
#define AVOIDED 45.0f       /* pixels/s: slower ahead, it passes beside, */
#define ASIDE 40.0f         /* if it may go as fast so many degrees aside */
#define STRETCH 100.0f      /* pixels that it looks for walls at a time */
#define BLOCKED 60          /* steps standing before it backs away, */
#define FOR_PEOPLE 600      /* or so many, if it is for people, who move on */
#define REVERSE 180         /* and for how many */

/*
 * Steps standing on a turn that it may not drive: two that face each other
 * would stay so. The odd ones wait twice as long, so that one gives way.
 */
#define FACED 480
#define RESUME 600          /* steps of that by a van left there, and it drives, */
#define RESUME_ASIDE 40.0f  /* if no farther than this from its track */
#define PASSING 10.0f /* pixels aside: more than one that pulled over */
/*
 * On duty and between two lines it is nose to nose with someone, and cannot
 * move aside without rolling: it backs away sooner, and passes with more room.
 */
#define SQUEEZED 240
#define BETWEEN 2.0f /* pixels from both */
#define TOUCHING 12.0f /* pixels between two, nose to tail: neither can turn */
#define HUNTING 150 /* after the player it backs away from whatever stops it */

static void change_state(PC_TRAFFIC_CAR *car, PC_TRAFFIC_STATE state)
{
    car->state = state;
    car->state_steps = 0;
    car->reversing = 0;
}

/* Its way back: the nearest track, counting the turning, or its own. */
bool _pc_find_track(const PC_TRAFFIC_MAP *map, PC_TRAFFIC_CAR *car)
{
    const PC_POLYGON *shape = &car->vehicle.collider;
    const int own = car->route[0];
    float nearest = _PC_NO_HIT, along = 0.0f;
    int i, k, found = -1;

    for (i = 0; i < map->track_count; i++) {
        const PC_TRACK *track = &map->tracks[i];

        for (k = 0; k < track->count - 1; k++) {
            const PC_TRACK_POINT *p = &map->points[track->first + k];
            const float away =
                hypotf(p->x - shape->center[0], p->y - shape->center[1]) +
                (i == own ? 0.0f : NEW_TRACK);
            float turned;

            if (away >= nearest) {
                continue; /* most of them */
            }
            turned = fabsf(remainderf(
                shape->angle -
                    atan2f(p[1].y - p->y, p[1].x - p->x) * _PC_DEGREES,
                360.0f));
            if (turned < SAME_WAY && away + turned * TURNED < nearest) {
                nearest = away + turned * TURNED;
                found = i;
                along = (float)k * track->step;
            }
        }
    }
    if (found < 0) {
        return false;
    }
    if (found == own) {
        car->along = along;
    } else {
        _pc_start_route(map, car, found, along);
    }
    return true;
}

/* True if one right before it tries to go back to its lane, and cannot. */
static bool is_wedging(const PC_WORLD *w, int index)
{
    const PC_TRAFFIC *t = &w->traffic;
    const PC_TRAFFIC_CAR *car = &t->cars[index];
    const PC_POLYGON *own = &car->vehicle.collider;
    const float angle = own->angle / _PC_DEGREES;
    int i;

    for (i = 0; i < t->count; i++) {
        const PC_TRAFFIC_CAR *other = &t->cars[i];
        const float dx = other->vehicle.collider.center[0] - own->center[0];
        const float dy = other->vehicle.collider.center[1] - own->center[1];

        if (other->state == PC_TRAFFIC_REJOINING &&
            other->state_steps > FACED &&
            dx * cosf(angle) + dy * sinf(angle) > 0.0f &&
            hypotf(dx, dy) < (pc_fleet[car->kind].length +
                              pc_fleet[other->kind].length) / 2.0f + TOUCHING) {
            return true;
        }
    }
    return false;
}

/*
 * True if one that drives has stood where it is in the way: on a turn, or
 * passing others when one came against it. Who is on duty is also given turns
 * that the player blocks, so what it holds does not count.
 */
static bool must_back_away(const PC_WORLD *w, int index)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const bool turning = car->route[0] >= w->traffic.map.lane_count;

    if (_pc_is_halted(w, index)) {
        return false;
    }
    if (_pc_is_hunting(w, index) && car->stood > HUNTING) {
        return true;
    }
    if (car->stood > FACED && (fabsf(car->aside) > PASSING ||
                               (turning && car->duty != PC_DUTY_NONE))) {
        return true;
    }
    if (!turning && car->duty != PC_DUTY_NONE && car->stood > SQUEEZED &&
        fabsf(car->aside) > BETWEEN &&
        fabsf(car->aim - car->aside) > BETWEEN) {
        return true;
    }
    if (_pc_is_boxed_in(w, index) ||
        (car->stood > FACED && is_wedging(w, index))) {
        return true;
    }
    return turning && car->held_count == 0 &&
           car->still > FACED + index % 2 * FACED;
}

/*
 * True if a siren stands on the line where it passes who waits in its lane:
 * going back into the lane it would turn into them, again each time it reverses.
 */
static bool is_on_pass(const PC_TRAFFIC_MAP *map, const PC_TRAFFIC_CAR *car,
                       float offset)
{
    float line;

    if (car->duty != PC_DUTY_RESPONDER || car->route[0] >= map->lane_count) {
        return false;
    }
    line = _pc_get_pass(map, car->route[0], -1);

    return line != 0.0f && fabsf(offset - line) < BACK_ON;
}

void _pc_update_state(PC_WORLD *w, int index, float offset, float turned)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_VEHICLE *v = &car->vehicle;
    const float speed = hypotf(v->velocity[0], v->velocity[1]) * v->ppu;

    car->state_steps++;
    if (w->traffic_damage[index].engine >= 1.0f || car->sea_steps > 0) {
        if (car->state != PC_TRAFFIC_STUCK) {
            change_state(car, PC_TRAFFIC_STUCK);
        }
    } else if (car->state == PC_TRAFFIC_STUCK) {
        if (car->state_steps >
            (car->duty == PC_DUTY_NONE ? RETRY : RETRY_DUTY)) { /* repaired, or the way may be free */
            change_state(car, PC_TRAFFIC_KNOCKED);
        }
    } else if (car->state == PC_TRAFFIC_KNOCKED) {
        if (speed > CALM) { /* it may stay touching what it hit */
            car->state_steps = 0;
        } else if (car->state_steps > CALM_STEPS) {
            change_state(car, _pc_find_track(&w->traffic.map, car)
                                  ? PC_TRAFFIC_REJOINING
                                  : PC_TRAFFIC_STUCK);
        }
    } else if (car->state == PC_TRAFFIC_DRIVING) {
        const float most =
            car->duty == PC_DUTY_NONE ? SHOVED : SHOVED_DUTY;

        if (v->knock > 0.0f || fabsf(offset) > most ||
            fabsf(turned) > SPUN) {
            change_state(car, PC_TRAFFIC_KNOCKED);
        } else if (must_back_away(w, index)) {
            change_state(car, PC_TRAFFIC_REJOINING);
            car->reversing = REVERSE;
        }
    } else if (car->state == PC_TRAFFIC_CHASING) {
        if (car->duty != PC_DUTY_PURSUER) { /* it is over */
            car->homing = false;
            change_state(car, PC_TRAFFIC_KNOCKED);
        } else if (!car->homing && car->reversing == 0 &&
                   fabsf(offset) < 2.0f * BACK_ON &&
                   fabsf(turned) < BACK_ANGLE) {
            change_state(car, PC_TRAFFIC_DRIVING);
        }
    } else if (speed > 2.0f * REJOIN_SPEED) { /* hit again */
        change_state(car, PC_TRAFFIC_KNOCKED);
    } else if (car->reversing == 0 && fabsf(offset) < BACK_ON && fabsf(turned) < BACK_ANGLE) {
        change_state(car, PC_TRAFFIC_DRIVING);
    } else if (car->state_steps > REVERSE && car->reversing == 0 &&
               fabsf(turned) < BACK_ANGLE &&
               is_on_pass(&w->traffic.map, car, offset)) {
        change_state(car, PC_TRAFFIC_DRIVING);
        car->aside = car->aim = offset;
    } else if (car->state_steps > RESUME && car->reversing == 0 &&
               fabsf(turned) < BACK_ANGLE && fabsf(offset) < RESUME_ASIDE &&
               _pc_is_by_left_van(w, index)) {
        /* Knocked while going round it: its way back runs into the van. */
        change_state(car, PC_TRAFFIC_DRIVING);
        car->aside = car->aim = offset;
    } else if (car->state_steps > LOST) {
        change_state(car, PC_TRAFFIC_STUCK);
    }
    if (car->state != PC_TRAFFIC_DRIVING) {
        /* The others now see it as an obstacle: it locks no junction. */
        _pc_release_all(car);
        car->aside = car->aim = 0.0f;
    }
}

/*
 * True if the shape is on the piece itself, from its start plus from. The sweep
 * takes the box around the shape, which for a building askew is far wider.
 */
static bool covers(const _PC_PIECE *piece, float from, float width,
                   const PC_POLYGON *shape)
{
    const float middle = (from + piece->length) / 2.0f;
    PC_VEC2 at = {piece->at[0] + piece->way[0] * middle,
                  piece->at[1] + piece->way[1] * middle};
    PC_POLYGON strip;
    PC_VEC2 mpv;

    pc_init_rectangle_polygon(&strip, piece->length - from, width);
    pc_set_polygon_position(&strip, at);
    pc_set_polygon_angle(&strip,
                         atan2f(piece->way[1], piece->way[0]) * _PC_DEGREES);
    return pc_collide_polygons(&strip, shape, mpv);
}

float _pc_look_along(const PC_WORLD *w, int index, const _PC_PIECE *piece)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    const float half = size->length / 2.0f;
    const float braking =
        _pc_is_hunting(w, index) ? _pc_get_braking(w, index) : _PC_BRAKING;
    float speed = _pc_look_ahead(w, index, piece, 1), from;
    PC_HIT_REF refs[_PC_MAX_OBSTACLES];
    int i;

    /* By stretches: around a long piece there may be more than refs holds. */
    for (from = 0.0f; from < piece->length; from += STRETCH) {
        const PC_VEC2 middle = {
            piece->at[0] + piece->way[0] * (from + STRETCH / 2.0f),
            piece->at[1] + piece->way[1] * (from + STRETCH / 2.0f)};
        const int count =
            _pc_find_obstacles(w, middle, (STRETCH + size->width) / 2.0f,
                               refs, _PC_MAX_OBSTACLES);

        for (i = 0; i < count; i++) {
            const _PC_PIECE *hit = NULL;
            PC_BODY body;
            float at;

            _pc_get_obstacle(w, refs[i], &body);
            at = _pc_sweep_path(piece, 1, half, size->width / 2.0f,
                                &body.shape, &hit);
            if (hit != NULL && covers(piece, half, size->width, &body.shape)) {
                speed = fminf(speed,
                              _pc_get_firm_speed(braking, 0.0f,
                                                 at - half - 4.0f));
            }
        }
    }
    return speed;
}

/* The steering that passes beside what is ahead, or the one it had. */
static float find_way(const PC_WORLD *w, int index, const _PC_PIECE *ahead,
                      float steering)
{
    const float first = steering < 0.0f ? -1.0f : 1.0f; /* the way it goes */
    int i;

    for (i = 0; i < 2; i++) {
        const float side = i == 0 ? first : -first;
        const float c = cosf(ASIDE / _PC_DEGREES);
        const float s = sinf(ASIDE / _PC_DEGREES) * side;
        _PC_PIECE piece = *ahead;

        piece.way[0] = ahead->way[0] * c - ahead->way[1] * s;
        piece.way[1] = ahead->way[1] * c + ahead->way[0] * s;
        if (_pc_look_along(w, index, &piece) >= AVOIDED) {
            return side;
        }
    }
    return steering;
}

void _pc_rejoin(PC_WORLD *w, int index, float offset, PC_CONTROLS *controls)
{
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const float aim = fmaxf(REJOIN_AIM, 1.5f * fabsf(offset));
    _PC_PIECE pieces[_PC_MAX_PIECES];
    const int count = _pc_get_path(&w->traffic.map, car, aim, pieces);
    const _PC_PIECE *last = &pieces[count - 1];
    const PC_VEC2 to = {last->at[0] + last->way[0] * (aim - last->start),
                        last->at[1] + last->way[1] * (aim - last->start)};

    _pc_drive_toward(
        w, index, to, aim,
        car->state != PC_TRAFFIC_CHASING ? REJOIN_SPEED
        : _pc_is_hunting(w, index)       ? HUNT_BACK
                                         : CHASE_BACK,
        controls);
}

void _pc_drive_toward(PC_WORLD *w, int index, const PC_VEC2 to, float reach,
                      float most, PC_CONTROLS *controls)
{
    PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const float *center = car->vehicle.collider.center;
    const float angle = car->vehicle.collider.angle / _PC_DEGREES;
    _PC_PIECE ahead = {0}, behind;
    float speed;
    const float dx = to[0] - center[0], dy = to[1] - center[1];
    const float bearing =
        remainderf(atan2f(dy, dx) - angle, 2.0f * 3.14159265f) * _PC_DEGREES;

    controls->steering = fminf(fmaxf(bearing / FULL_LOCK, -1.0f), 1.0f);

    ahead.at[0] = center[0];
    ahead.at[1] = center[1];
    ahead.way[0] = cosf(angle);
    ahead.way[1] = sinf(angle);
    ahead.length = reach;
    behind = ahead;
    behind.way[0] = -ahead.way[0];
    behind.way[1] = -ahead.way[1];
    if (car->reversing == 0 && car->still > BLOCKED &&
        (car->still > FOR_PEOPLE ||
         _pc_see_people(w, index, &ahead, 1) > CALM)) {
        car->reversing = REVERSE;
    }
    if (car->reversing > 0) {
        if (--car->reversing == 0) {
            car->still = car->stood = 0; /* time to try forward again */
        }
        controls->steering = controls->steering > 0.0f ? -1.0f : 1.0f;
        car->target_speed =
            -fminf(REJOIN_SPEED, _pc_look_along(w, index, &behind));
        return;
    }
    speed = _pc_look_along(w, index, &ahead);
    /* Round what does not move; behind vehicles it waits, but in a chase. */
    if (speed < AVOIDED && (car->state == PC_TRAFFIC_CHASING ||
                            speed < _pc_look_ahead(w, index, &ahead, 1))) {
        controls->steering = find_way(w, index, &ahead, controls->steering);
    }
    car->target_speed = fminf(most, speed);
}
