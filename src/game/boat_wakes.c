/* The boats' hulls as their wakes see them, and who of them leaves one. */
#include <string.h>

#include "tracks_internal.h"

#define SEEN 700.0f  /* px from the camera's place */
#define UNDER_WAY 0.8f /* m/s */

/* From the waterlines in DESIGN.md. */
const PC_HULL pc_boat_hulls[PC_BOAT_KINDS] = {
    [PC_BOAT_PIZZA] = {19.3f, -18.0f, -21.0f, 16.8f, -2.0f, 8.3f, 1.5f, false},
    [PC_BOAT_SPEED] = {19.3f, -17.6f, -21.0f, 15.8f, -2.0f, 7.7f, 1.5f, false},
    [PC_BOAT_LAUNCH] = {19.3f, -21.6f, -17.0f, 14.8f, -1.0f, 7.4f, 1.5f,
                        false},
    [PC_BOAT_FISHING] = {19.3f, -20.7f, -18.0f, 17.0f, -1.0f, 8.5f, 1.5f,
                         false},
    [PC_BOAT_SAIL] = {19.1f, -21.2f, -21.0f, 14.6f, -1.0f, 7.3f, 1.5f, false},
    [PC_BOAT_PATROL] = {36.4f, -33.8f, -38.0f, 24.6f, -12.0f, 12.3f, 1.5f,
                        false},
    [PC_BOAT_TRAWLER] = {61.2f, -68.4f, -62.0f, 37.6f, -28.0f, 18.8f, 2.0f,
                         false},
    [PC_BOAT_CUTTER] = {74.3f, -81.9f, -76.0f, 37.2f, -34.0f, 18.6f, 2.0f,
                        false},
    [PC_BOAT_CARGO] = {87.3f, -95.4f, -88.0f, 52.4f, -4.0f, 26.2f, 3.0f,
                       false},
    [PC_BOAT_FERRY] = {67.5f, -73.8f, -68.0f, 50.8f, -3.0f, 25.4f, 3.0f,
                       false}};

void pc_get_boat_craft(const PC_BOAT *b, PC_CRAFT *c)
{
    const PC_VEHICLE *v = &b->vehicle;
    const float angle = v->collider.angle / 57.2957795f;

    c->at[0] = v->collider.center[0];
    c->at[1] = v->collider.center[1];
    c->axis[0] = cosf(angle);
    c->axis[1] = sinf(angle);
    c->f = v->velocity[0] * v->ppu / _PC_PPM;
    c->r = v->velocity[1] * v->ppu / _PC_PPM;
    c->yaw = (float)v->angular_velocity;
    c->length = pc_boats[b->kind].length;
    c->width = pc_boats[b->kind].width;
}

/* The nearest under way, as numbers from 1; 0 where there are no more. */
static void choose_boats(const PC_WORLD *w, int chosen[PC_WAKED_BOATS])
{
    const PC_PLAYER *p = &w->players[0];
    float nearest[PC_WAKED_BOATS] = {SEEN, SEEN};
    int i, k;

    memset(chosen, 0, PC_WAKED_BOATS * sizeof(chosen[0]));
    for (i = 0; i < w->boats.count; i++) {
        const PC_BOAT *b = &w->boats.items[i];
        const float *at = b->vehicle.collider.center;
        const float away = hypotf(at[0] - p->view.position[0],
                                  at[1] - p->view.position[1]);

        if (b->state != PC_BOAT_SAILING || away >= nearest[1] ||
            fabsf(b->vehicle.velocity[0]) * b->vehicle.ppu <
                UNDER_WAY * _PC_PPM) {
            continue;
        }
        k = away < nearest[0] ? 0 : 1;
        nearest[1] = k == 0 ? nearest[0] : away;
        chosen[1] = k == 0 ? chosen[0] : i + 1;
        if (k == 0) {
            nearest[0] = away;
            chosen[0] = i + 1;
        }
    }
}

void _pc_step_boat_wakes(PC_TRACKS *t, const PC_WORLD *w,
                         const PC_LEVEL *level,
                         const PC_ROAD_NETWORK *network)
{
    int chosen[PC_WAKED_BOATS];
    int i, slot;

    choose_boats(w, chosen);
    /* One keeps its memory while it is chosen; new ones take what is left. */
    for (slot = 0; slot < PC_WAKED_BOATS; slot++) {
        PC_BOAT_WAKE *g = &t->boats[slot];
        bool kept = false;

        for (i = 0; i < PC_WAKED_BOATS; i++) {
            if (g->boat > 0 && chosen[i] == g->boat) {
                chosen[i] = 0;
                kept = true;
            }
        }
        if (!kept) {
            memset(g, 0, sizeof(*g));
        }
    }
    for (slot = 0; slot < PC_WAKED_BOATS; slot++) {
        PC_BOAT_WAKE *g = &t->boats[slot];
        const PC_BOAT *b;
        PC_CRAFT c;

        for (i = 0; i < PC_WAKED_BOATS && g->boat == 0; i++) {
            g->boat = chosen[i];
            chosen[i] = 0;
        }
        if (g->boat == 0) {
            continue;
        }
        b = &w->boats.items[g->boat - 1];
        pc_get_boat_craft(b, &c);
        _pc_step_wake(t, &g->wake, w, level, network, &c,
                      &pc_boat_hulls[b->kind], b->controls.throttle);
    }
}
