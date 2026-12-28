/*
 * What a step leaves in a world, as a hash for each part of it: named fields,
 * not the bytes of PC_WORLD, so that a run can be compared across a change of
 * its layout. All access to its members is here.
 */
#ifndef TESTS_WORLD_DIGEST_H
#define TESTS_WORLD_DIGEST_H

#include <stddef.h>
#include <stdint.h>

#include "pc/world.h"

typedef enum DIGEST_PART {
    DIGEST_CAR,
    DIGEST_WALKER,
    DIGEST_VIEW,
    DIGEST_DELIVERY,
    DIGEST_BODIES, /* the loose, the parked and the items */
    DIGEST_TRAFFIC,
    DIGEST_PEOPLE,
    DIGEST_BOATS,
    DIGEST_EVENTS,
    DIGEST_PARTS
} DIGEST_PART;

typedef struct DIGEST {
    uint64_t parts[DIGEST_PARTS];
} DIGEST;

/* FNV-1a. Only for members without padding. */
static void add_bytes(uint64_t *hash, const void *data, size_t size)
{
    const unsigned char *bytes = data;

    while (size-- > 0) {
        *hash = (*hash ^ *bytes++) * UINT64_C(1099511628211);
    }
}

#define ADD(hash, member) add_bytes((hash), &(member), sizeof(member))

static void add_polygon(uint64_t *hash, const PC_POLYGON *p)
{
    ADD(hash, p->center);
    ADD(hash, p->angle);
    add_bytes(hash, p->x, sizeof(p->x[0]) * (size_t)p->count);
    add_bytes(hash, p->y, sizeof(p->y[0]) * (size_t)p->count);
}

static void add_vehicle(uint64_t *hash, const PC_VEHICLE *v)
{
    ADD(hash, v->chassis.position);
    ADD(hash, v->chassis.angle);
    ADD(hash, v->steering.direction);
    ADD(hash, v->velocity);
    ADD(hash, v->angular_velocity);
    ADD(hash, v->knock);
    add_polygon(hash, &v->collider);
}

static void add_damage(uint64_t *hash, const PC_DAMAGE *d)
{
    ADD(hash, d->kind);
    ADD(hash, d->zones);
    ADD(hash, d->engine);
    ADD(hash, d->taken);
    ADD(hash, d->window);
    ADD(hash, d->burst);
    ADD(hash, d->quiet);
}

static void add_controls(uint64_t *hash, const PC_CONTROLS *c)
{
    ADD(hash, c->throttle);
    ADD(hash, c->steering);
    ADD(hash, c->handbrake);
}

static void add_person(uint64_t *hash, const PC_PERSON *p)
{
    ADD(hash, p->alive);
    ADD(hash, p->kind);
    ADD(hash, p->state);
    ADD(hash, p->move);
    ADD(hash, p->place);
    ADD(hash, p->before);
    ADD(hash, p->heading);
    ADD(hash, p->distance);
    ADD(hash, p->steps);
    ADD(hash, p->pushed);
    ADD(hash, p->random);
}

static void add_body(uint64_t *hash, const PC_BODY *b)
{
    add_polygon(hash, &b->shape);
    ADD(hash, b->velocity);
    ADD(hash, b->angular_velocity);
}

static void add_player(DIGEST *d, const PC_WORLD *w)
{
    uint64_t *hash = &d->parts[DIGEST_CAR];
    int i;

    add_vehicle(hash, &w->players[0].car);
    add_damage(hash, &w->players[0].car_damage);
    add_polygon(hash, &w->players[0].sensor);
    ADD(hash, w->players[0].handling.mass);
    ADD(hash, w->players[0].sensor_hit);
    ADD(hash, w->players[0].throttle);
    ADD(hash, w->players[0].fuel);
    ADD(hash, w->players[0].car_z);
    ADD(hash, w->players[0].car_vz);
    ADD(hash, w->players[0].touching);
    ADD(hash, w->players[0].sea_steps);
    ADD(hash, w->players[0].sunk);
    ADD(hash, w->players[0].sails);
    ADD(hash, w->players[0].sail_steps);
    ADD(hash, w->players[0].swapped);
    ADD(hash, w->crowded);
    for (i = 0; i < w->hit_count; i++) {
        ADD(hash, w->hits[i].a.type);
        ADD(hash, w->hits[i].a.index);
        ADD(hash, w->hits[i].b.type);
        ADD(hash, w->hits[i].b.index);
        ADD(hash, w->hits[i].point);
        ADD(hash, w->hits[i].severity);
    }

    hash = &d->parts[DIGEST_WALKER];
    add_person(hash, &w->players[0].walker.person);
    ADD(hash, w->players[0].walker.seat);
    ADD(hash, w->players[0].walker.start_steps);
    ADD(hash, w->players[0].walker.z);
    ADD(hash, w->players[0].walker.speed);
    ADD(hash, w->players[0].walker.phase);
    ADD(hash, w->players[0].walker.step);
    ADD(hash, w->players[0].walker.side);
    ADD(hash, w->players[0].walker.door);

    hash = &d->parts[DIGEST_VIEW];
    ADD(hash, w->players[0].view.position);
    ADD(hash, w->players[0].view.ahead);
    ADD(hash, w->players[0].view.angle);
    ADD(hash, w->players[0].view.spin);
    ADD(hash, w->players[0].view.zoom);
    ADD(hash, w->players[0].view.zoom_factor);
    ADD(hash, w->players[0].view.nearness);
}

static void add_delivery(uint64_t *hash, const PC_DELIVERY *job)
{
    int i;

    ADD(hash, job->state);
    ADD(hash, job->base);
    ADD(hash, job->pizzas);
    for (i = 0; i < job->order_count; i++) {
        ADD(hash, job->orders[i].address);
        ADD(hash, job->orders[i].beach);
        ADD(hash, job->orders[i].open);
        ADD(hash, job->orders[i].limit);
        ADD(hash, job->orders[i].left);
    }
    ADD(hash, job->drop_steps);
    ADD(hash, job->delivered);
    ADD(hash, job->money);
    ADD(hash, job->oven_age);
    ADD(hash, job->random);
    ADD(hash, job->loaded);
    ADD(hash, job->dropped);
    ADD(hash, job->late);
    ADD(hash, job->lost);
    ADD(hash, job->tossed);
    ADD(hash, job->rang);
    ADD(hash, job->horn);
    for (i = 0; i < PC_MAX_PIZZAS; i++) {
        ADD(hash, job->tosses[i].age);
        ADD(hash, job->tosses[i].steps);
    }
}

static void add_others(DIGEST *d, const PC_WORLD *w)
{
    uint64_t *hash = &d->parts[DIGEST_BODIES];
    int i;

    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        add_body(hash, &w->bodies[i]);
    }
    for (i = 0; i < w->parked_count; i++) {
        add_body(hash, &w->parked[i]);
        add_damage(hash, &w->parked_damage[i]);
        ADD(hash, w->parked_fuel[i]);
        ADD(hash, w->parked_pizzas[i]);
    }
    for (i = 0; i < w->item_count; i++) {
        ADD(hash, w->items[i].wait);
    }

    hash = &d->parts[DIGEST_TRAFFIC];
    ADD(hash, w->traffic.step);
    for (i = 0; i < w->traffic.count; i++) {
        const PC_TRAFFIC_CAR *car = &w->traffic.cars[i];

        add_vehicle(hash, &car->vehicle);
        add_controls(hash, &car->controls);
        add_damage(hash, &w->traffic_damage[i]);
        ADD(hash, car->duty);
        ADD(hash, car->route);
        ADD(hash, car->along);
        ADD(hash, car->state);
        ADD(hash, car->random);
    }

    hash = &d->parts[DIGEST_PEOPLE];
    for (i = 0; i < w->people.count; i++) {
        add_person(hash, &w->people.all[i]);
    }

    hash = &d->parts[DIGEST_BOATS];
    ADD(hash, w->players[0].aboard);
    for (i = 0; i < w->boats.count; i++) {
        add_vehicle(hash, &w->boats.items[i].vehicle);
        add_controls(hash, &w->boats.items[i].controls);
        ADD(hash, w->boats.items[i].state);
        ADD(hash, w->boats.items[i].along);
    }

    hash = &d->parts[DIGEST_EVENTS];
    ADD(hash, w->events.next_step);
    ADD(hash, w->events.random);
    ADD(hash, w->events.now.kind);
    ADD(hash, w->events.now.car_count);
    ADD(hash, w->players[0].wanted.on);
    ADD(hash, w->players[0].wanted.offence_count);
    ADD(hash, w->players[0].wanted.police);
    ADD(hash, w->players[0].wanted.off_lane);
    ADD(hash, w->players[0].wanted.fine);
}

static inline void digest_world(DIGEST *d, const PC_WORLD *w)
{
    int i;

    for (i = 0; i < DIGEST_PARTS; i++) {
        d->parts[i] = UINT64_C(14695981039346656037);
    }
    add_player(d, w);
    add_delivery(&d->parts[DIGEST_DELIVERY], &w->players[0].delivery);
    add_others(d, w);
}

#endif
