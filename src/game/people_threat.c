/* What moves near the people, and seeing it come. */
#include <math.h>
#include <string.h>

#include "boat_internal.h"
#include "people_internal.h"

#define MOVING 15.0f        /* pixels/s: slower scares nobody */
#define AHEAD 1.2f          /* seconds: whoever is in the way by then runs, */
#define HARD_BRAKING 45.0f  /* if it needs more pixels/s^2 than this to stop */
#define SOON 0.7f           /* seconds: whatever it needs. Traffic that brakes
                               for somebody is never as near as that */
#define FAR_AHEAD 2.4f      /* they are wary of this, */
#define SOFT_BRAKING 15.0f  /* if it needs more than this */
#define AT_ONCE 0.45f       /* seconds: traffic that keeps to its lane */
#define MARGIN 6.0f         /* pixels beside the path that are in it */
#define STEADY_MARGIN 1.0f  /* the same, of who follows a lane */
#define KEEP_ON 6.0f        /* and more for who is running already */
#define HEARD 2.0f          /* times all those seconds, with a siren */
#define BOATS 700.0f        /* pixels past the sight: all that reach bathers */
#define MOST_TURN 1.0f      /* radians that a path is bent at most */

static void add_mover(_PC_MOVERS *out, PC_HIT_CLASS type, int index,
                      const PC_POLYGON *shape, const PC_VEC2 velocity,
                      float spin)
{
    _PC_MOVER *m = &out->all[out->count++];
    int i;

    memset(m, 0, sizeof(*m)); /* its padding too: worlds are compared */
    m->ref.type = (uint8_t)type;
    m->ref.index = (int16_t)index;
    m->shape = shape;
    m->velocity[0] = velocity[0];
    m->velocity[1] = velocity[1];
    m->speed = hypotf(velocity[0], velocity[1]);
    m->spin = spin;
    for (i = 0; i < shape->count; i++) {
        m->reach = fmaxf(m->reach, hypotf(shape->x[i] - shape->center[0],
                                          shape->y[i] - shape->center[1]));
    }
}

static void add_vehicle(_PC_MOVERS *out, PC_HIT_CLASS type, int index,
                        const PC_VEHICLE *v)
{
    const float angle = v->collider.angle / _PC_DEGREES;
    const float c = cosf(angle) * v->ppu, s = sinf(angle) * v->ppu;
    const PC_VEC2 velocity = {v->velocity[0] * c - v->velocity[1] * s,
                              v->velocity[0] * s + v->velocity[1] * c};

    add_mover(out, type, index, &v->collider, velocity,
              (float)v->angular_velocity);
}

void _pc_find_movers(const PC_WORLD *w, _PC_MOVERS *out)
{
    const PC_PLAYER *p = &w->players[0];
    int i;

    out->count = 0;
    /* Else below the piers and the bridges that they walk on. */
    if (!pc_is_aboard(p) &&
        !pc_is_player_under_span(w, p)) {
        add_vehicle(out, PC_HIT_CAR, 0, &p->car);
    }
    for (i = 0; i < w->traffic.count; i++) {
        const PC_TRAFFIC_CAR *car = &w->traffic.cars[i];

        add_vehicle(out, PC_HIT_TRAFFIC, i, &car->vehicle);
        out->all[out->count - 1].steady = car->state == PC_TRAFFIC_DRIVING &&
                                          car->duty == PC_DUTY_NONE;
        out->all[out->count - 1].siren = car->duty != PC_DUTY_NONE;
    }
    for (i = 0; i < w->parked_count; i++) {
        add_mover(out, PC_HIT_PARKED, i, &w->parked[i].shape,
                  w->parked[i].velocity, w->parked[i].angular_velocity);
    }
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        add_mover(out, PC_HIT_PROP, i, &w->bodies[i].shape,
                  w->bodies[i].velocity, w->bodies[i].angular_velocity);
    }
}

void _pc_add_boat_movers(const PC_WORLD *w, _PC_MOVERS *out)
{
    const PC_PLAYER *p = &w->players[0];
    int i;

    for (i = 0; i < out->count; i++) {
        const float *at = out->all[i].shape->center;
        const PC_HIT_REF ref = out->all[i].ref;

        out->all[i].low = ref.type == PC_HIT_CAR
                              ? pc_is_player_low(w, &w->players[ref.index])
                              : pc_get_height(&w->heights, at[0], at[1]) <
                                    -w->heights.drop / 2.0f;
    }
    for (i = 0; i < w->boats.count; i++) {
        const PC_VEHICLE *v = &w->boats.items[i].vehicle;
        const float *at = v->collider.center;
        PC_VEC2 velocity;

        if (hypotf(at[0] - p->view.position[0], at[1] - p->view.position[1]) <
            pc_get_people_sight(&p->view) + BOATS) {
            pc_get_boat_velocity(v, velocity);
            add_mover(out, PC_HIT_BOAT, i, &v->collider, velocity,
                      (float)v->angular_velocity);
            out->all[out->count - 1].low = true;
        }
    }
}

/* What m is to p if it goes on, turned by so many radians. */
static _PC_ALARM judge(const _PC_MOVER *m, const PC_PERSON *p, float turn,
                       _PC_THREAT *out)
{
    const bool on_pavement = p->state == PC_PERSON_WALKING ||
                             p->state == PC_PERSON_STANDING ||
                             p->state == PC_PERSON_WAITING ||
                             p->state == PC_PERSON_WARY;
    const float radius = _pc_get_person_radius(p);
    const float heard = m->siren ? HEARD : 1.0f;
    const float angle = atan2f(m->velocity[1], m->velocity[0]) + turn;
    const float c = cosf(angle), s = sinf(angle);
    const float dx = p->place[0] - m->shape->center[0];
    const float dy = p->place[1] - m->shape->center[1];
    float nose = 0.0f, half = 0.0f, gap, braking;
    int i;

    /* As it lies across its path: it may slide, or go backwards. */
    for (i = 0; i < m->shape->count; i++) {
        const float x = m->shape->x[i] - m->shape->center[0];
        const float y = m->shape->y[i] - m->shape->center[1];

        nose = fmaxf(nose, x * c + y * s);
        half = fmaxf(half, fabsf(y * c - x * s));
    }
    out->ref = m->ref;
    out->heading = angle * _PC_DEGREES;
    out->side = dy * c - dx * s;
    out->room = half + radius;
    out->beside = !m->steady ? 0
                  : dy * m->velocity[0] - dx * m->velocity[1] < 0.0f ? -1
                                                                     : 1;
    gap = dx * c + dy * s - nose - radius;
    if (gap < -nose - radius ||
        fabsf(out->side) >=
            out->room + (m->steady ? STEADY_MARGIN : MARGIN) +
                (p->state == PC_PERSON_FLEEING ? KEEP_ON : 0.0f)) {
        return _PC_CALM;
    }
    gap = fmaxf(gap, 0.0f);
    out->seconds = gap / m->speed;
    braking = m->speed * m->speed / (2.0f * fmaxf(gap, 1.0f));
    if (m->steady && on_pavement) { /* it will not leave the road */
        return out->seconds < AT_ONCE ? _PC_RUN : _PC_CALM;
    }
    if (out->seconds < SOON ||
        (out->seconds < AHEAD * heard && braking > HARD_BRAKING)) {
        return _PC_RUN;
    }
    return !m->steady && out->seconds < FAR_AHEAD * heard &&
                   braking > SOFT_BRAKING
               ? _PC_BEWARE
               : _PC_CALM;
}

_PC_ALARM _pc_find_threat(const _PC_MOVERS *movers, const PC_PERSON *p,
                          _PC_THREAT *out)
{
    _PC_ALARM worst = _PC_CALM;
    int i, k;

    for (i = 0; i < movers->count; i++) {
        const _PC_MOVER *m = &movers->all[i];
        const float dx = fabsf(p->place[0] - m->shape->center[0]);
        const float dy = fabsf(p->place[1] - m->shape->center[1]);
        const float far = m->speed * FAR_AHEAD * (m->siren ? HEARD : 1.0f) +
                          m->reach + 20.0f;
        float turn;

        if ((pc_is_bather(p) && !m->low) || m->speed < MOVING || dx > far || dy > far) {
            continue;
        }
        /* The chord of the arc it is on, as far as p. */
        turn = m->spin * fminf(hypotf(dx, dy) / m->speed, AHEAD) / 2.0f;
        turn = fminf(fmaxf(turn, -MOST_TURN), MOST_TURN);
        /* Straight on too, but for who is known to turn. */
        for (k = m->steady ? 1 : 0; k < 2; k++) {
            _PC_THREAT found;
            const _PC_ALARM alarm = judge(m, p, k == 0 ? 0.0f : turn, &found);

            if (alarm > worst || (alarm == worst && alarm != _PC_CALM &&
                                  found.seconds < out->seconds)) {
                worst = alarm;
                *out = found;
            }
        }
    }
    return worst;
}
