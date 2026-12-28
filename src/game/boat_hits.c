/*
 * The boats against each other and the player's car: solved apart from the rest,
 * which the water keeps away from them.
 */
#include <math.h>
#include <string.h>

#include "pc/van.h"
#include "pc/contact.h"
#include "pc/vehicle_body.h"

#include "boat_internal.h"

#define CAR PC_MAX_BOATS /* the player's car, after every boat */

static bool is_moving(const PC_WORLD *w, int i)
{
    return w->boats.items[i].state == PC_BOAT_SAILING;
}

/* Marks who has another in reach; the number of them. */
static int find_near(const PC_WORLD *w, bool near[CAR + 1])
{
    const PC_PLAYER *p = &w->players[0];
    const PC_BOATS *boats = &w->boats;
    const bool low = pc_is_player_low(w, p);
    int i, k, count = 0;

    memset(near, 0, (CAR + 1) * sizeof(near[0]));
    for (i = 0; i <= boats->count; i++) {
        const bool car = i == boats->count;
        const float *at = car ? p->car.collider.center
                              : boats->items[i].vehicle.collider.center;
        const float length =
            car ? (pc_is_aboard(p)
                       ? pc_boats[boats->items[p->aboard - 1].kind].length
                       : pc_fleet[p->car_damage.kind].length)
                : pc_boats[boats->items[i].kind].length;

        if (car ? !low : !is_moving(w, i)) {
            continue;
        }
        for (k = 0; k < boats->count; k++) {
            const float *other = boats->items[k].vehicle.collider.center;
            const float reach =
                (length + pc_boats[boats->items[k].kind].length) / 2.0f;

            if (k != i && k != p->aboard - 1 &&
                fabsf(at[0] - other[0]) < reach &&
                fabsf(at[1] - other[1]) < reach) {
                near[car ? CAR : i] = near[k] = true;
                count++;
            }
        }
    }
    return count;
}

static void load(PC_BODY *body, const PC_WORLD *w, int i)
{
    const PC_PLAYER *p = &w->players[0];
    PC_HANDLING handling;

    if (i == CAR) {
        pc_load_vehicle_body(body, &p->car, &p->handling);
    } else {
        const PC_BOAT *b = &w->boats.items[i];

        _pc_get_boat_handling(&handling, (PC_BOAT_KIND)b->kind);
        pc_load_vehicle_body(body, &b->vehicle, &handling);
        if (!is_moving(w, i)) { /* on its ropes, or at anchor */
            body->type = PC_BODY_STATIC;
            body->inverse_mass = body->inverse_inertia = 0.0f;
        }
    }
}

static void store(PC_WORLD *w, int i, const PC_BODY *solved,
                  const PC_BODY *loaded)
{
    PC_PLAYER *p = &w->players[0];
    PC_HANDLING handling;

    if (i == CAR) {
        pc_store_vehicle_body(solved, loaded, &p->car, &p->handling);
    } else if (is_moving(w, i)) {
        PC_BOAT *b = &w->boats.items[i];

        _pc_get_boat_handling(&handling, (PC_BOAT_KIND)b->kind);
        pc_store_vehicle_body(solved, loaded, &b->vehicle, &handling);
    }
}

static PC_HIT_REF get_ref(int i)
{
    PC_HIT_REF ref = {PC_HIT_BOAT, (int16_t)i};

    if (i == CAR) {
        ref.type = PC_HIT_CAR;
        ref.index = 0;
    }
    return ref;
}

/* After the others' hits of the step. Boats take no damage. */
static void record(PC_WORLD *w, const PC_CONTACT *k, const PC_BODY *bodies,
                   const int *which, float impulse)
{
    PC_PLAYER *p = &w->players[0];
    const int last = k->count - 1;
    const bool player = which[k->a] == CAR || which[k->b] == CAR;
    PC_HIT hit;

    memset(&hit, 0, sizeof(hit));
    hit.a = get_ref(which[k->a]);
    hit.b = get_ref(which[k->b]);
    hit.point[0] = (k->points[0][0] + k->points[last][0]) / 2.0f;
    hit.point[1] = (k->points[0][1] + k->points[last][1]) / 2.0f;
    hit.normal[0] = k->normal[0];
    hit.normal[1] = k->normal[1];
    hit.severity[0] = impulse * bodies[k->a].inverse_mass;
    hit.severity[1] = impulse * bodies[k->b].inverse_mass;
    hit.zone[0] = hit.zone[1] = -1;
    if (player && !p->touching) {
        p->touching = true;
        p->touch = hit;
    }
    if (fmaxf(hit.severity[0], hit.severity[1]) < PC_LEAST_HIT ||
        w->hit_count == PC_MAX_CONTACTS) {
        return;
    }
    if (player) {
        const int side = which[k->b] == CAR;

        hit.zone[side] = (int8_t)pc_add_damage(
            &p->car_damage, &p->car.collider, k->points[0], k->points[last],
            hit.severity[side] * pc_get_van(p->car_damage.kind)->armour);
    }
    w->hits[w->hit_count++] = hit;
}

void _pc_collide_boats(PC_WORLD *w)
{
    PC_BODY bodies[PC_MAX_BODIES], loaded[PC_MAX_BODIES];
    PC_CONTACT contacts[PC_MAX_CONTACTS];
    float impulses[PC_MAX_CONTACTS][2];
    int which[PC_MAX_BODIES];
    bool near[CAR + 1];
    int i, count = 0, found;

    if (find_near(w, near) == 0) {
        return;
    }
    for (i = CAR; i >= 0 && count < PC_MAX_BODIES; i--) { /* he comes first */
        if (near[i]) {
            load(&loaded[count], w, i);
            bodies[count] = loaded[count];
            which[count++] = i;
        }
    }
    found = pc_find_contacts(bodies, count, contacts, PC_MAX_CONTACTS);
    if (found == 0) {
        return;
    }
    pc_solve_contacts_measured(bodies, contacts, found, _PC_BOAT_PPM,
                               impulses);
    for (i = 0; i < found; i++) {
        record(w, &contacts[i], bodies, which,
               (impulses[i][0] + impulses[i][1]) / _PC_BOAT_PPM);
    }
    for (i = 0; i < count; i++) {
        store(w, which[i], &bodies[i], &loaded[i]);
    }
}
