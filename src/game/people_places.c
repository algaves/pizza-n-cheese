/* Who belongs where: the bathers on the beaches, the cooks by the kitchens. */
#include <math.h>
#include <string.h>

#include "people_internal.h"

#define NEAREST 60.0f   /* pixels past the sight where bathers appear, */
#define FARTHEST 260.0f /* at most */
#define MOST 72         /* bathers at once */
#define TAKEN 65        /* of a hundred places for a towel, always the same */
#define ROOM 40.0f      /* pixels to any vehicle or boat */
#define ELBOW_ROOM 24.0f /* and to any other in the water */
#define KITCHEN 170.0f  /* pixels from its middle */

bool _pc_is_kind_at_home(const PC_WORLD *w, int kind, const PC_VEC2 at)
{
    int i;

    if (kind != PC_PERSON_CHEF_MAN && kind != PC_PERSON_CHEF_WOMAN &&
        kind != PC_PERSON_COURIER_MAN && kind != PC_PERSON_COURIER_WOMAN) {
        return true;
    }
    for (i = 0; i < w->people.kitchen_count; i++) {
        if (hypotf(w->people.kitchens[i][0] - at[0],
                   w->people.kitchens[i][1] - at[1]) < KITCHEN) {
            return true;
        }
    }
    return false;
}

static float get_distance(const PC_WORLD *w, const PC_VEC2 at)
{
    const PC_PLAYER *p = &w->players[0];

    return hypotf(at[0] - p->view.position[0], at[1] - p->view.position[1]);
}

/*
 * True if p, or if it is a walker one in its place, may have this spot; then it
 * is there, busy with something.
 */
static bool place_bather(PC_WORLD *w, const _PC_MOVERS *movers, PC_PERSON *p,
                         int spot, float nearest)
{
    PC_PEOPLE *people = &w->people;
    const PC_BEACH_SPOT *s = &people->beach.spots[spot];
    uint32_t random = p->random;
    PC_VEC2 push;
    float depth;
    int i;

    if (_pc_find_overlap(movers, s->at, ROOM, INFINITY, push, &depth) !=
        NULL) {
        return false;
    }
    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        const PC_PERSON *q = &people->all[i];

        if (q->alive && pc_is_bather(q) && q->spot == spot) {
            return false;
        }
    }
    if (p->alive) {
        _pc_set_person_state(w, p, PC_PERSON_WALKING); /* off a crossing */
        people->count--;
    }
    memset(p, 0, sizeof(*p)); /* its padding too: worlds are compared */
    p->kind = people->cast[people->walker_count +
                           (int)(_pc_get_random(&random) %
                                 (uint32_t)(people->cast_count -
                                            people->walker_count))];
    p->random = random;
    p->spot = (uint16_t)spot;
    p->heading = s->heading;
    p->way = 1;
    p->wary = UINT16_MAX;
    p->place[0] = s->at[0] + s->way[0] * s->out;
    p->place[1] = s->at[1] + s->way[1] * s->out;
    if (_pc_get_random(&p->random) % 3 == 0 &&
        get_distance(w, p->place) >= nearest &&
        !_pc_has_person_near(w, p->place, ELBOW_ROOM) &&
        _pc_is_free(w, movers, p, p->place)) {
        _pc_start_swim(w, p);
    } else {
        p->place[0] = s->at[0];
        p->place[1] = s->at[1];
        _pc_lay_bather(w, p);
    }
    p->before[0] = p->place[0];
    p->before[1] = p->place[1];
    p->alive = true;
    people->count++;

    return true;
}

/* A walker whom nobody sees, or NULL. */
static PC_PERSON *find_walker(PC_WORLD *w, float sight)
{
    int i;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        PC_PERSON *p = &w->people.all[i];

        if (p->alive && !pc_is_bather(p) &&
            get_distance(w, p->place) > sight + NEAREST) {
            return p;
        }
    }
    return NULL;
}

/*
 * Each place has its bather or never has one, so that a beach is full when the
 * player comes to it, whatever he comes from.
 */
void _pc_spawn_bathers(PC_WORLD *w, const _PC_MOVERS *movers, bool cut)
{
    PC_PEOPLE *people = &w->people;
    const float sight = pc_get_people_sight(&w->players[0].view);
    const float nearest = cut ? 0.0f : sight + NEAREST;
    int count = 0, slot = 0, i;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        count += people->all[i].alive && pc_is_bather(&people->all[i]);
    }
    for (i = 0; i < people->beach.count && count < MOST; i++) {
        const float away = get_distance(w, people->beach.spots[i].at);
        PC_PERSON *p;

        if ((uint32_t)i * 2654435761u % 100u >= TAKEN || away < nearest ||
            away > sight + FARTHEST) {
            continue;
        }
        while (slot < PC_MAX_PEOPLE && people->all[slot].alive) {
            slot++;
        }
        p = slot < PC_MAX_PEOPLE && people->count < people->wanted
                ? &people->all[slot]
                : find_walker(w, sight);
        if (p == NULL) {
            return;
        }
        count += place_bather(w, movers, p, i, nearest);
    }
}
