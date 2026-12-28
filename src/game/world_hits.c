/* The solved contacts as hits between things of the world, and their damage. */
#include <math.h>
#include <string.h>

#include "pc/van.h"
#include "world_internal.h"

/* The one place that knows what each slot of the scratch bodies holds. */
static PC_HIT_REF get_ref(const _PC_SCRATCH *s, int i)
{
    PC_HIT_REF ref = {PC_HIT_PROP, (int16_t)i};

    if (i == s->player) {
        ref.type = PC_HIT_CAR;
        ref.index = 0;
    } else if (i >= s->obstacles) {
        ref = s->obstacle_refs[i - s->obstacles];
    } else if (i >= s->traffic) {
        ref.type = PC_HIT_TRAFFIC;
        ref.index = (int16_t)(i - s->traffic);
    } else if (i >= s->parked) {
        ref.type = PC_HIT_PARKED;
        ref.index = (int16_t)(i - s->parked);
    }
    return ref;
}

static void init_hit(PC_HIT *hit, const _PC_SCRATCH *s, const PC_CONTACT *c)
{
    const int last = c->count - 1;

    hit->a = get_ref(s, c->a);
    hit->b = get_ref(s, c->b);
    hit->point[0] = (c->points[0][0] + c->points[last][0]) / 2.0f;
    hit->point[1] = (c->points[0][1] + c->points[last][1]) / 2.0f;
    hit->normal[0] = c->normal[0];
    hit->normal[1] = c->normal[1];
}

/* The most hit zone, or -1 if ref is not a vehicle. */
static int8_t damage(PC_WORLD *w, PC_HIT_REF ref, const PC_CONTACT *c,
                     float severity)
{
    const float *from = c->points[0];
    const float *to = c->points[c->count - 1];

    /* The world still has the poses that the contacts were found with. */
    if (ref.type == PC_HIT_CAR) {
        PC_PLAYER *p = &w->players[ref.index];

        return (int8_t)pc_add_damage(
            &p->car_damage, &p->car.collider, from, to,
            severity * pc_get_van(p->car_damage.kind)->armour);
    }
    if (ref.type == PC_HIT_PARKED) {
        return (int8_t)pc_add_damage(&w->parked_damage[ref.index],
                                     &w->parked[ref.index].shape, from, to,
                                     severity);
    }
    if (ref.type == PC_HIT_TRAFFIC) {
        return (int8_t)pc_add_damage(
            &w->traffic_damage[ref.index],
            &w->traffic.cars[ref.index].vehicle.collider, from, to, severity);
    }
    return -1;
}

static void step_damage(PC_WORLD *w, float dt)
{
    int i;

    for (i = 0; i < w->player_count; i++) {
        pc_step_damage(&w->players[i].car_damage, dt);
    }
    for (i = 0; i < w->parked_count; i++) {
        pc_step_damage(&w->parked_damage[i], dt);
    }
    for (i = 0; i < w->traffic.count; i++) {
        pc_step_damage(&w->traffic_damage[i], dt);
    }
}

/* Keeps the player's contact that he slides along fastest. */
static void note_touch(PC_WORLD *w, const _PC_SCRATCH *s,
                       const PC_CONTACT *c, float a, float b,
                       float *fastest)
{
    PC_PLAYER *p = &w->players[0];
    const PC_BODY *first = &s->bodies[c->a], *second = &s->bodies[c->b];
    const float along = fabsf(
        (first->velocity[0] - second->velocity[0]) * c->normal[1] -
        (first->velocity[1] - second->velocity[1]) * c->normal[0]);
    PC_HIT hit;

    if (p->touching && along <= *fastest) {
        return;
    }
    memset(&hit, 0, sizeof(hit)); /* its padding too: worlds are compared */
    init_hit(&hit, s, c);
    hit.severity[0] = a;
    hit.severity[1] = b;
    hit.zone[0] = hit.zone[1] = -1;
    p->touching = true;
    p->touch = hit;
    *fastest = along;
}

void _pc_record_hits(PC_WORLD *w, const _PC_SCRATCH *s,
                     const PC_CONTACT *contacts, float (*impulses)[2],
                     int count, float dt)
{
    PC_PLAYER *p = &w->players[0];
    float fastest = 0.0f;
    int i;

    step_damage(w, dt);
    w->hit_count = 0;
    p->touching = false;
    for (i = 0; i < count; i++) {
        const PC_CONTACT *c = &contacts[i];
        const float impulse = (impulses[i][0] + impulses[i][1]) /
                              p->handling.pixels_per_meter;
        const float a = impulse * s->bodies[c->a].inverse_mass;
        const float b = impulse * s->bodies[c->b].inverse_mass;

        if (c->a == s->player || c->b == s->player) {
            note_touch(w, s, c, a, b, &fastest);
        }
        if (fmaxf(a, b) >= PC_LEAST_HIT) {
            PC_HIT *hit = &w->hits[w->hit_count++];

            init_hit(hit, s, c);
            hit->severity[0] = a;
            hit->severity[1] = b;
            hit->zone[0] = damage(w, hit->a, c, a);
            hit->zone[1] = damage(w, hit->b, c, b);
        }
    }
}
