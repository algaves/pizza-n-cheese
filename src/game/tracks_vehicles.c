/*
 * Who leaves tracks: the player, and of the traffic the two nearest that are
 * off their lane; normal traffic would leave nothing.
 */
#include <string.h>

#include "tracks_internal.h"

#define OUT_OF_SIGHT 600.0f /* px from the camera's place */
#define RADIANS (3.14159265358979323846f / 180.0f)

/* Off the ground, as after a wall: nothing is under the tyres. */
static void lift(PC_WHEELS *g)
{
    int i;

    for (i = 0; i < 4; i++) {
        g->wheel[i].open = 0;
        g->wheel[i].placed = false;
    }
}

/* The water that a vehicle enters, or, sailing, leaves too. */
static void step_shore(PC_TRACKS *t, const PC_WORLD *w, PC_WHEELS *g,
                       const PC_CRAFT *c)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_TERRAIN_TYPE under =
        pc_get_world_terrain(w, c->at[0], c->at[1], pc_is_player_low(w, p));
    const bool wet =
        under == PC_TERRAIN_WATER || under == PC_TERRAIN_SEA;

    if ((p->sails ? wet != g->wet
                  : wet && !g->wet && under == PC_TERRAIN_WATER) &&
        hypotf(c->f, c->r) > 1.0f) {
        _pc_splash(t, w, c, false, 1.0f);
    }
    g->wet = wet;
}

static void step_player(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                        const PC_ROAD_NETWORK *network,
                        const PC_CONTROLS *input)
{
    const PC_PLAYER *p = &w->players[0];
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    PC_WHEELS *g = &t->wheels[0];
    PC_WORLD_VEHICLE v;
    PC_CRAFT c;
    _PC_UNDER under;
    bool handbrake;

    if (!pc_get_world_vehicle(w, car, &v)) {
        return;
    }
    if (t->aboard != p->aboard) { /* no wave from the one to the other */
        t->aboard = p->aboard;
        t->wake.begun[0] = t->wake.begun[1] = false;
    }
    if (pc_is_aboard(p)) {
        const PC_BOAT *b = &w->boats.items[p->aboard - 1];

        lift(g);
        g->wet = true;
        pc_get_boat_craft(b, &c);
        _pc_step_wake(t, &t->wake, w, level, network, &c,
                      &pc_boat_hulls[b->kind], p->throttle);
        return;
    }
    if (p->sunk || (w->heights.drop > 0.0f &&
                    p->car_z > pc_get_world_height(w, v.shape->center[0],
                                                   v.shape->center[1],
                                                   pc_is_player_low(w, p)) +
                                   2.0f)) {
        lift(g);
        t->wake.begun[0] = t->wake.begun[1] = false;
        return;
    }
    _pc_make_craft(w, &v, (float)p->car.angular_velocity, &c);
    handbrake = input->handbrake && p->sea_steps < PC_SEA_CONTROL_STEPS;
    step_shore(t, w, g, &c);
    _pc_step_tyres(t, w, level, network, &c, g,
                   (float)p->car.steering.direction * RADIANS, p->throttle,
                   handbrake, false, &under);
    if (p->sails && g->wet) { /* a boat: no spray from its wheels */
        pc_step_wake(t, w, level, network, &c, &pc_van_hull, p->throttle);
        return;
    }
    t->wake.begun[0] = t->wake.begun[1] = false;
    if (t->sinking[0].count < 12) { /* the sea takes over */
        _pc_emit_spray(t, w, &c, g, &under);
    }
}

/* The two nearest of the traffic that are off their lane. */
static void choose_traffic(const PC_WORLD *w, int chosen[2])
{
    const float *eye = w->players[0].view.position;
    float nearest[2] = {OUT_OF_SIGHT, OUT_OF_SIGHT};
    int i;

    chosen[0] = chosen[1] = -1;
    for (i = 0; i < w->traffic.count; i++) {
        const float *at = w->traffic.cars[i].vehicle.collider.center;
        const float away = hypotf(at[0] - eye[0], at[1] - eye[1]);

        if (w->traffic.cars[i].state == PC_TRAFFIC_DRIVING) {
            continue;
        }
        if (away < nearest[0]) {
            nearest[1] = nearest[0];
            chosen[1] = chosen[0];
            nearest[0] = away;
            chosen[0] = i;
        } else if (away < nearest[1]) {
            nearest[1] = away;
            chosen[1] = i;
        }
    }
}

void _pc_step_vehicles(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                       const PC_ROAD_NETWORK *network,
                       const PC_CONTROLS *input)
{
    int chosen[2];
    int slot, i;

    step_player(t, w, level, network, input);
    choose_traffic(w, chosen);
    for (slot = 1; slot < PC_MAX_TRACKED; slot++) {
        PC_WHEELS *g = &t->wheels[slot];
        PC_HIT_REF ref = {PC_HIT_TRAFFIC, 0};
        const PC_TRAFFIC_CAR *car;
        PC_WORLD_VEHICLE v;
        PC_CRAFT c;
        _PC_UNDER under;

        /* A vehicle keeps its memory while it is one of the two. */
        for (i = 0; i < 2; i++) {
            if (g->vehicle > 0 && chosen[i] == g->vehicle - 1) {
                break;
            }
        }
        if (i == 2) {
            for (i = 0; i < 2; i++) {
                if (chosen[i] >= 0 &&
                    t->wheels[3 - slot].vehicle != chosen[i] + 1) {
                    break;
                }
            }
            memset(g, 0, sizeof(*g));
            if (i == 2) {
                continue;
            }
            g->vehicle = chosen[i] + 1;
        }
        ref.index = (int16_t)(g->vehicle - 1);
        car = &w->traffic.cars[ref.index];
        if (!pc_get_world_vehicle(w, ref, &v)) {
            continue;
        }
        _pc_make_craft(w, &v, (float)car->vehicle.angular_velocity, &c);
        _pc_step_tyres(t, w, level, network, &c, g,
                       (float)car->vehicle.steering.direction * RADIANS,
                       v.throttle, false, true, &under);
    }
}
