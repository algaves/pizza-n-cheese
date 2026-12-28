/* What a vehicle does about people: it stops for them, or slows down. */
#include <math.h>

#include "people_internal.h"

#define WIDER 6.0f      /* pixels beside it, for who is on the road */
#define BESIDE 10.0f    /* pixels: so near its path it only slows down, */
#define CAREFUL 40.0f   /* pixels/s: to this */
#define RUSHED 100.0f   /* pixels/s: the same with a siren */
#define KEPT 14.0f      /* pixels to a person, when stopped */
#define KEPT_TIME 0.3f  /* s of travel more, when moving */
#define SOON 0.5f       /* s: it also counts where they will be then, */
#define SOON_COUNT 2    /* and as long again */
#define NEAR 60.0f      /* pixels past its sight that they may come from */
#define STEPS_PER_S 120.0f

typedef struct LOOK {
    const _PC_PIECE *pieces;
    int count;
    float front, half_width, speed;
    float allowed; /* the slowest so far */
    float braking, careful;
} LOOK;

/*
 * How far along the path the point is, if it is ahead of the nose and nearer
 * to the path than room; or _PC_NO_HIT.
 */
static float find_on_path(const LOOK *look, const PC_VEC2 at, float room)
{
    int i;

    for (i = 0; i < look->count; i++) {
        const _PC_PIECE *p = &look->pieces[i];
        const float dx = at[0] - p->at[0], dy = at[1] - p->at[1];
        const float along = dx * p->way[0] + dy * p->way[1];

        /* A little past its end: pieces open at the outside of a curve. */
        if (along >= 0.0f && along <= p->length + 2.0f &&
            p->start + along >= look->front &&
            fabsf(dy * p->way[0] - dx * p->way[1]) < room) {
            return p->start + along;
        }
    }
    return _PC_NO_HIT;
}

/* Whoever is calm on a pavement stays there: a curb is no reason to stop. */
static bool is_on_road(const PC_PERSON *p)
{
    return p->state != PC_PERSON_WALKING && p->state != PC_PERSON_STANDING &&
           p->state != PC_PERSON_WAITING && p->state != PC_PERSON_WARY;
}

/* A bather is on the beach, below the bridges. */
static void look_at(LOOK *look, const PC_PERSON *p, bool player)
{
    /* The player walks wherever he likes. */
    const bool on_road = player || is_on_road(p);
    const float radius = pc_people[p->kind].radius;
    const float room =
        look->half_width + radius + (on_road ? WIDER : 0.0f);
    const float kept = look->front + radius + KEPT + KEPT_TIME * look->speed;
    float at = find_on_path(look, p->place, room);
    int i;

    for (i = 1; i <= SOON_COUNT && (player || p->state == PC_PERSON_CROSSING);
         i++) {
        const float steps = (float)i * SOON * STEPS_PER_S;
        const PC_VEC2 then = {
            p->place[0] + (p->place[0] - p->before[0]) * steps,
            p->place[1] + (p->place[1] - p->before[1]) * steps};

        at = fminf(at, find_on_path(look, then, room));
    }
    if (at < _PC_NO_HIT) {
        look->allowed =
            fminf(look->allowed,
                  _pc_get_firm_speed(look->braking, 0.0f, at - kept));
    } else if (on_road) {
        at = find_on_path(look, p->place,
                          look->half_width + radius + BESIDE);
        look->allowed = fminf(
            look->allowed, _pc_get_firm_speed(look->braking, look->careful,
                                              at - look->front));
    }
}

/* Slowly over a crossing without lights where somebody waits. */
static void look_at_waiting(LOOK *look, const PC_WORLD *w,
                            const PC_TRAFFIC_CAR *car)
{
    const PC_WALK_MAP *map = &w->people.map;
    const PC_TRAFFIC_MAP *tracks = &w->traffic.map;
    int i, k, n;

    for (i = 0; i < PC_MAX_ROUTE; i++) {
        const PC_TRACK *track = &tracks->tracks[car->route[i]];

        if (car->route[i] < tracks->lane_count) {
            continue;
        }
        for (k = map->junction_first[track->junction];
             k < map->junction_first[track->junction + 1]; k++) {
            const PC_CROSSING *c = &map->crossings[k];
            const PC_WALK *walk = &map->walks[c->walk];
            float at = _PC_NO_HIT;

            if (c->controller >= 0 || w->people.use[k].wanted == 0 ||
                (c->turns >> track->turn & 1) == 0) {
                continue;
            }
            for (n = 0; n < walk->count; n++) {
                at = fminf(at, find_on_path(look, map->points[walk->first + n],
                                            PC_WALK_STEP / 2.0f + 1.0f));
            }
            look->allowed =
                fminf(look->allowed,
                      _pc_get_braking_speed(CAREFUL, at - look->front));
        }
    }
}

float _pc_see_people(const PC_WORLD *w, int index, const _PC_PIECE *pieces,
                     int count)
{
    const PC_PLAYER *player = &w->players[0];
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[index];
    const float *eye = car->vehicle.collider.center;
    const PC_FLEET_VEHICLE *size = &pc_fleet[car->kind];
    LOOK look = {pieces,
                 count,
                 size->length / 2.0f,
                 size->width / 2.0f,
                 fabsf(car->vehicle.velocity[0]) * car->vehicle.ppu,
                 _PC_NO_HIT,
                 _pc_get_braking(car),
                 car->duty != PC_DUTY_NONE ? RUSHED : CAREFUL};
    const bool on_beach = w->people.beach.count > 0 &&
                          pc_get_height(&w->heights, eye[0], eye[1]) <
                              -w->heights.drop / 2.0f;
    int i;

    for (i = 0; i < PC_MAX_PEOPLE && w->people.wanted > 0; i++) {
        const PC_PERSON *p = &w->people.all[i];

        if (p->alive && (!pc_is_bather(p) || on_beach) &&
            fabsf(p->place[0] - eye[0]) < _PC_SIGHT + NEAR &&
            fabsf(p->place[1] - eye[1]) < _PC_SIGHT + NEAR) {
            look_at(&look, p, false);
        }
    }
    if (pc_is_on_foot(player)) {
        look_at(&look, &player->walker.person, true);
    }
    /* Off its lane, its path is not its route. */
    if (w->people.wanted > 0 && car->state == PC_TRAFFIC_DRIVING &&
        car->duty == PC_DUTY_NONE) {
        look_at_waiting(&look, w, car);
    }
    return look.allowed;
}

bool _pc_has_person_near(const PC_WORLD *w, const PC_VEC2 place, float reach)
{
    const PC_PLAYER *player = &w->players[0];
    int i;

    if (pc_is_on_foot(player) &&
        hypotf(player->walker.person.place[0] - place[0],
               player->walker.person.place[1] - place[1]) <= reach) {
        return true;
    }
    for (i = 0; i < PC_MAX_PEOPLE && w->people.wanted > 0; i++) {
        const PC_PERSON *p = &w->people.all[i];

        if (p->alive && hypotf(p->place[0] - place[0],
                               p->place[1] - place[1]) <= reach) {
            return true;
        }
    }
    return false;
}
