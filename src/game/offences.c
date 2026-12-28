/* What brings the police: the vehicles that he hits, and people knocked down. */
#include <math.h>

#include "people_internal.h"

#define WITHIN 3600    /* steps, 30 s: PC_OFFENCES in them call the police */
#define SAME_CRASH 240 /* steps without touching a vehicle, then it is another */
#define LEAST_SPEED 2.5f  /* m/s of his own into it: else it hit him */
#define LEAST_CHANGE 1.5f /* m/s of change of either: less is a touch */

static void add_offence(PC_WORLD *w)
{
    PC_WANTED *wanted = &w->events.wanted;
    const uint32_t step = w->traffic.step;
    int i, kept = 0;

    for (i = 0; i < wanted->offence_count; i++) {
        if (step - wanted->offences[i] <= WITHIN) {
            wanted->offences[kept++] = wanted->offences[i];
        }
    }
    wanted->offences[kept++] = step;
    wanted->offence_count = kept;
    wanted->last = step;
    if (kept < PC_OFFENCES) {
        return;
    }
    wanted->offence_count = 0;
    if (wanted->on) {
        wanted->police = PC_POLICE;
        return;
    }
    wanted->on = true;
    wanted->police = 1;
    wanted->away = -PC_POLICE_COMES;
    wanted->beside = 0;
    wanted->end = PC_WANTED_NOT;
}

/*
 * Its place among those that he hit lately; or that of the one longest ago,
 * with seen 0.
 */
static int find_victim(PC_WANTED *wanted, uint32_t step, PC_HIT_REF who)
{
    int i, oldest = 0;

    for (i = 0; i < PC_VICTIMS; i++) {
        if (wanted->victims[i].seen != 0 &&
            step - wanted->victims[i].seen <= SAME_CRASH &&
            wanted->victims[i].type == who.type &&
            wanted->victims[i].index == who.index) {
            return i;
        }
        if (wanted->victims[i].seen < wanted->victims[oldest].seen) {
            oldest = i;
        }
    }
    wanted->victims[oldest].type = who.type;
    wanted->victims[oldest].index = who.index;
    wanted->victims[oldest].seen = 0;

    return oldest;
}

/* A contact of his; before is his vehicle as it went into it. */
static void note_contact(PC_WORLD *w, const PC_HIT *hit, const PC_BODY *before)
{
    PC_WANTED *wanted = &w->events.wanted;
    const bool first = hit->a.type == PC_HIT_CAR;
    const PC_HIT_REF who = first ? hit->b : hit->a;
    const float speed = (before->velocity[0] * hit->normal[0] +
                         before->velocity[1] * hit->normal[1]) *
                        (first ? 1.0f : -1.0f) / w->handling.pixels_per_meter;
    int i;

    if (who.type != PC_HIT_PARKED && who.type != PC_HIT_TRAFFIC) {
        return;
    }
    /* They ram him and cut him off: or it would never end. */
    if (who.type == PC_HIT_TRAFFIC && _pc_is_hunting(w, who.index)) {
        return;
    }
    i = find_victim(wanted, w->traffic.step, who);
    if (wanted->victims[i].seen == 0) {
        if (speed < LEAST_SPEED ||
            fmaxf(hit->severity[0], hit->severity[1]) < LEAST_CHANGE) {
            return;
        }
        add_offence(w);
    }
    wanted->victims[i].seen = w->traffic.step;
}

void _pc_note_offences(PC_WORLD *w, const PC_VEHICLE *before)
{
    PC_BODY car;
    int i;

    if (!w->events.on || w->traffic.count == 0 || pc_is_on_foot(w) ||
        pc_is_aboard(w)) {
        return;
    }
    pc_load_vehicle_body(&car, before, &w->handling);
    for (i = 0; i < w->hit_count; i++) {
        if (w->hits[i].a.type == PC_HIT_CAR ||
            w->hits[i].b.type == PC_HIT_CAR) {
            note_contact(w, &w->hits[i], &car);
        }
    }
    if (w->touching) { /* also too lightly to be a hit */
        note_contact(w, &w->touch, &car);
    }
    for (i = 0; i < w->people.bump_count; i++) {
        if (w->people.bumps[i].by.type == PC_HIT_CAR) {
            add_offence(w);
        }
    }
}
