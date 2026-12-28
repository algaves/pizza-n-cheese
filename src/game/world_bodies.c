/* The step of everything that collides. */
#include "pc/contact.h"

#include "world_internal.h"

#define BOULDER_SPEED 60.0f  /* pixels/s */
#define BOULDER_REACH 250.0f /* turns around at x = +-this */

/* Back to its speed and lane every step, so it shoves what it meets. */
static void drive_boulder(PC_WORLD *w)
{
    PC_BODY *boulder = &w->bodies[PC_WORLD_BOULDER];

    if (boulder->shape.center[0] * w->patrol > BOULDER_REACH) {
        w->patrol = -w->patrol;
    }
    boulder->velocity[0] = w->patrol * BOULDER_SPEED;
    boulder->velocity[1] = _PC_BOULDER_LANE - boulder->shape.center[1];
}

static void step_body(PC_BODY *b, const PC_TERRAIN_MAP *map, float ppm,
                      float dt)
{
    pc_step_body(b,
                 pc_get_terrain(pc_get_terrain_at(map, b->shape.center[0],
                                                  b->shape.center[1])),
                 ppm, dt);
}

void _pc_step_bodies(PC_WORLD *w, const PC_TERRAIN_MAP *map, float dt)
{
    PC_PLAYER *p = &w->players[0];
    const float ppm = p->handling.pixels_per_meter;
    _PC_SCRATCH s;
    PC_BODY loaded, traffic[PC_MAX_TRAFFIC];
    PC_HANDLING handling;
    PC_CONTACT contacts[PC_MAX_CONTACTS];
    float impulses[PC_MAX_CONTACTS][2];
    int i, count;

    drive_boulder(w);
    s.parked = PC_WORLD_BODY_COUNT;
    s.traffic = s.parked + w->parked_count;
    s.obstacles = s.traffic + w->traffic.count;
    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        step_body(&w->bodies[i], map, ppm, dt);
        s.bodies[i] = w->bodies[i];
    }
    for (i = 0; i < w->parked_count; i++) {
        step_body(&w->parked[i], map, ppm, dt);
        s.bodies[s.parked + i] = w->parked[i];
    }
    for (i = 0; i < w->traffic.count; i++) {
        const PC_TRAFFIC_CAR *car = &w->traffic.cars[i];

        _pc_get_traffic_handling(&handling, car->kind);
        pc_load_vehicle_body(&traffic[i], &car->vehicle, &handling);
        s.bodies[s.traffic + i] = traffic[i];
    }
    pc_load_vehicle_body(&loaded, &p->car, &p->handling);
    _pc_add_near_obstacles(w, &loaded, &s);
    s.bodies[s.player] = loaded;

    count = pc_find_contacts(s.bodies, s.player + 1, contacts,
                             PC_MAX_CONTACTS);
    w->crowded += s.full || count == PC_MAX_CONTACTS;
    count = _pc_drop_contacts_above(w, &s, contacts, count);
    pc_solve_contacts_measured(s.bodies, contacts, count, ppm, impulses);
    _pc_record_hits(w, &s, contacts, impulses, count, dt);

    for (i = 0; i < PC_WORLD_BODY_COUNT; i++) {
        w->bodies[i] = s.bodies[i];
    }
    for (i = 0; i < w->parked_count; i++) {
        w->parked[i] = s.bodies[s.parked + i];
    }
    for (i = 0; i < w->traffic.count; i++) {
        PC_TRAFFIC_CAR *car = &w->traffic.cars[i];

        _pc_get_traffic_handling(&handling, car->kind);
        pc_store_vehicle_body(&s.bodies[s.traffic + i], &traffic[i],
                              &car->vehicle, &handling);
    }
    pc_store_vehicle_body(&s.bodies[s.player], &loaded, &p->car,
                          &p->handling);
}
