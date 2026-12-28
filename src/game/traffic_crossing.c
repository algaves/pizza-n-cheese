/*
 * Both sides of the crossings: when people may start over one, and when a
 * vehicle may take a turn that drives over it. A crossing is one more conflict
 * of a junction's turns; who already passes goes on. PC_CROSSING_USE:
 *   on       people on it, counted again each step from where they are, so
 *            that nobody who runs off or is taken away is left behind in it;
 *   wanted   the step since which somebody has been waiting there, or 0;
 *   refused  steps that people have kept a vehicle from passing over it;
 *   closed   the step until which nobody new may start, or 0.
 */
#include <math.h>
#include <string.h>

#include "people_internal.h"

/* Steps of 1/120 s. */
#define COURTESY 120   /* waiting: then the traffic lets them over, */
#define COURTEOUS 600  /* but not for longer: something else stops them, */
#define AGAIN 1200     /* and it is tried again after so many */
#define REFUSED 600    /* of vehicles kept waiting, then it closes */
#define REFUSED_LIT 300 /* most of one green */
#define CLOSED 240     /* for a vehicle to pass, once it is empty */
#define CLOSED_LIT 3920 /* two whole cycles: that green comes back twice, for
                           who faces the vehicle may take the first */
#define CLOSED_SPLIT 4160 /* the same of a split road's, which are longer */
#define BLOCKED 120    /* standing on its turn: it does not start now */
/*
 * Of a green that the last on the crossing may still be on it: a red is 9 s,
 * and the slow ones need more for a street. The vehicles wait for them.
 */
#define LATE 180
/*
 * Of a red that who waits to turn may go before them: until the last are off
 * the crossing of its own road (LATE), and it has set off.
 */
#define FIRST 420
#define SOON 60        /* they go now if by then they would have no time */
#define STOOD 60       /* and how long it has stood then */
#define AT_LINE 40.0f  /* pixels from its nose to its turn */
#define LONG 1200      /* standing at its line: nobody starts before it, */
#define LONG_LIT 2400  /* or, with a light, once a cycle has gone by */
#define LAMP_STEPS 240 /* shorter than a green, not to miss one */

#define LEFT 16.0f     /* pixels off a crossing: not on it any more */
#define SPARE 1.0f     /* s, between a person and who stops for nobody */
#define TRUST 2.5f     /* s: at a red light they look no farther than that */
#define SLOW 15.0f     /* pixels/s: such a vehicle frightens nobody */
#define HALF_WIDTH 18.0f  /* pixels: of a vehicle, and half a WALK_STEP */

/* True if a turn, a track, drives over the crossing. */
static bool is_over(const PC_TRAFFIC_MAP *map, const PC_CROSSING *c, int turn)
{
    const PC_TRACK *track = &map->tracks[turn];

    return track->junction == c->junction && (c->turns >> track->turn & 1);
}

/* True if something that goes straight on will be over it within seconds. */
static bool is_coming(const PC_WALK_MAP *map, const PC_WALK *walk,
                      const PC_VEC2 center, const PC_VEC2 velocity,
                      float half_length, float seconds)
{
    const float speed = hypotf(velocity[0], velocity[1]);
    int i;

    for (i = 0; i < walk->count && speed > SLOW; i++) {
        const float *p = map->points[walk->first + i];
        const float dx = p[0] - center[0], dy = p[1] - center[1];
        const float ahead = (dx * velocity[0] + dy * velocity[1]) / speed;
        const float aside = (dx * velocity[1] - dy * velocity[0]) / speed;

        if (fabsf(aside) < HALF_WIDTH && ahead > -half_length &&
            ahead - half_length < seconds * speed) {
            return true;
        }
    }
    return false;
}

/* The player, and what is off its lane, keep to no stop line. */
static bool is_anyone_coming(const PC_WORLD *w, const PC_WALK *walk,
                             float seconds)
{
    int i;

    for (i = -1; i < w->traffic.count; i++) {
        const PC_HIT_REF ref = {i < 0 ? PC_HIT_CAR : PC_HIT_TRAFFIC,
                                (int16_t)(i < 0 ? 0 : i)};
        PC_WORLD_VEHICLE v;

        if ((i < 0 || w->traffic.cars[i].state != PC_TRAFFIC_DRIVING) &&
            pc_get_world_vehicle(w, ref, &v) &&
            is_coming(&w->people.map, walk, v.shape->center, v.velocity,
                      pc_fleet[v.kind].length / 2.0f, seconds)) {
            return true;
        }
    }
    return false;
}

/* True if a lane's light is that of the road which it crosses. */
static bool is_same_road(const PC_CROSSING *c, int phase)
{
    return phase == c->phase ||
           (c->phase == PC_PHASE_BOTH && phase != PC_PHASE_SIDE);
}

/* True if the lanes it crosses have red for so many steps, but for the last. */
static bool is_red_for(const PC_CROSSING *c, uint32_t step, uint32_t steps)
{
    uint32_t i;

    steps -= steps < LATE ? steps : LATE;
    for (i = 0; i < steps; i += LAMP_STEPS) {
        if (pc_get_lamp(c->controller, c->phase, step + i) != PC_LAMP_RED) {
            return false;
        }
    }
    return pc_get_lamp(c->controller, c->phase, step + steps) == PC_LAMP_RED;
}

/* Whatever turn of its lane it wants now: it changes its mind. */
static bool may_turn_over(const PC_TRAFFIC_MAP *map, const PC_CROSSING *c,
                          int lane)
{
    const PC_TRACK *track = &map->tracks[lane];
    int i;

    for (i = track->next; i < track->next + track->next_count; i++) {
        if (is_over(map, c, i)) {
            return true;
        }
    }
    return false;
}

/*
 * True if people wait for one that stands at its line and may turn over the
 * crossing: its green begins with their own, and once they are on it all that
 * green is lost. Only for the first of it, and while they have time left after.
 */
static bool is_let_first(const PC_WORLD *w, const PC_CROSSING *c,
                         uint32_t steps)
{
    const PC_TRAFFIC *t = &w->traffic;
    int i;

    if (t->step < FIRST ||
        pc_get_lamp(c->controller, c->phase, t->step - FIRST) == PC_LAMP_RED ||
        !is_red_for(c, t->step + SOON, steps)) {
        return false;
    }
    for (i = 0; i < t->count; i++) {
        const PC_TRAFFIC_CAR *car = &t->cars[i];
        _PC_REQUEST r;

        if (car->state == PC_TRAFFIC_DRIVING && car->stood > STOOD &&
            _pc_get_request(&t->map, car, &r) && r.lane == car->route[0] &&
            r.left < AT_LINE && !is_same_road(c, t->map.tracks[r.lane].phase) &&
            may_turn_over(&t->map, c, r.lane)) {
            return true;
        }
    }
    return false;
}

/*
 * True if one has stood long at its line and may turn over the crossing: its
 * way has two or three, of which one always has somebody on it.
 */
static bool is_kept_long(const PC_WORLD *w, const PC_CROSSING *c)
{
    const PC_TRAFFIC *t = &w->traffic;
    const int least = c->controller >= 0 ? LONG_LIT : LONG;
    int i;

    for (i = 0; i < t->count; i++) {
        const PC_TRAFFIC_CAR *car = &t->cars[i];

        if (car->still >= least && car->arrived != 0 &&
            car->state == PC_TRAFFIC_DRIVING &&
            car->route[0] < t->map.lane_count &&
            may_turn_over(&t->map, c, car->route[0])) {
            return true;
        }
    }
    return false;
}

bool _pc_may_walk(const PC_WORLD *w, int crossing, float seconds)
{
    const PC_TRAFFIC *t = &w->traffic;
    const PC_CROSSING *c = &w->people.map.crossings[crossing];
    const PC_CROSSING_USE *use = &w->people.use[crossing];
    float watched = seconds + SPARE;
    int i, k;

    if (use->closed > t->step || use->on == UINT8_MAX ||
        _pc_is_siren_coming(w, crossing)) {
        return false;
    }
    if (is_kept_long(w, c)) {
        return false;
    }
    if (c->controller >= 0) {
        const uint32_t steps = (uint32_t)(seconds * 120.0f);

        if (!is_red_for(c, t->step, steps) || is_let_first(w, c, steps)) {
            return false;
        }
        watched = fminf(watched, TRUST);
    }
    for (i = 0; i < t->count; i++) {
        const PC_TRAFFIC_CAR *car = &t->cars[i];

        /*
         * Without the turn it stops at its line, however near. One that just
         * got it stands too, but its count starts again then.
         */
        for (k = 0; k < car->held_count && car->still < BLOCKED; k++) {
            if (is_over(&t->map, c, car->held[k])) {
                return false;
            }
        }
    }
    return !is_anyone_coming(w, &w->people.map.walks[c->walk], watched);
}

void _pc_enter_crossing(PC_WORLD *w, int crossing)
{
    PC_CROSSING_USE *use = &w->people.use[crossing];

    use->on += use->on < UINT8_MAX;
}

void _pc_leave_crossing(PC_WORLD *w, int crossing)
{
    PC_CROSSING_USE *use = &w->people.use[crossing];

    use->on -= use->on > 0;
}

/* Pixels from a point to a walk, or INFINITY if it is clearly off it. */
static float get_walk_distance(const PC_WALK_MAP *map, const PC_WALK *walk,
                               const PC_VEC2 at)
{
    const float *first = map->points[walk->first];
    const float reach = walk->length + LEFT;
    float nearest = INFINITY;
    int i;

    if (fabsf(at[0] - first[0]) > reach || fabsf(at[1] - first[1]) > reach) {
        return INFINITY;
    }

    for (i = 0; i + 1 < walk->count; i++) {
        const float *a = map->points[walk->first + i];
        const float *b = map->points[walk->first + i + 1];
        const float dx = b[0] - a[0], dy = b[1] - a[1];
        const float t = ((at[0] - a[0]) * dx + (at[1] - a[1]) * dy) /
                        fmaxf(dx * dx + dy * dy, 1e-6f);
        const float in = fminf(fmaxf(t, 0.0f), 1.0f);

        nearest = fminf(nearest, hypotf(at[0] - a[0] - in * dx,
                                        at[1] - a[1] - in * dy));
    }
    return nearest;
}

/*
 * The crossing that p, who is not calm on a pavement, is on, or -1. Who has
 * left its walk, and runs or goes back, is on whichever it is nearest to.
 */
static int find_crossing(const PC_WALK_MAP *map, const PC_PERSON *p)
{
    float nearest = LEFT;
    int i, found = -1;

    if (p->state == PC_PERSON_CROSSING) {
        const PC_WALK *walk = &map->walks[p->walk];

        i = walk->crossing;
        /* At its start it may still come from where it stood. */
        return i >= 0 && (p->along == (p->way > 0 ? 0.0f : walk->length) ||
                          get_walk_distance(map, walk, p->place) < LEFT)
                   ? i
                   : -1;
    }
    for (i = 0; i < map->crossing_count; i++) {
        const float distance = get_walk_distance(
            map, &map->walks[map->crossings[i].walk], p->place);

        if (distance < nearest) {
            nearest = distance;
            found = i;
        }
    }
    return found;
}

static int get_crossing(const PC_WALK_MAP *map, int walk)
{
    return walk < map->walk_count ? map->walks[walk].crossing : -1;
}

/* Who is on each crossing, and where somebody waits. */
static void count_people(PC_PEOPLE *people, uint32_t step)
{
    const PC_WALK_MAP *map = &people->map;
    bool waits[PC_MAX_CROSSINGS] = {false};
    int i;

    for (i = 0; i < map->crossing_count; i++) {
        people->use[i].on = 0;
    }
    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        const PC_PERSON *p = &people->all[i];
        int c;

        if (!p->alive) {
            continue;
        }
        /*
         * On the pavement, also at the end of a crossing that is behind it.
         * One that a vehicle made wary has not stopped waiting.
         */
        if (p->state == PC_PERSON_WALKING || p->state == PC_PERSON_STANDING ||
            p->state == PC_PERSON_WAITING || p->state == PC_PERSON_WARY) {
            c = get_crossing(map, p->next);
            if (c >= 0) {
                waits[c] = true;
            }
        } else {
            c = find_crossing(map, p);
            if (c >= 0 && people->use[c].on < UINT8_MAX) {
                people->use[c].on++;
            }
        }
    }
    for (i = 0; i < map->crossing_count; i++) {
        PC_CROSSING_USE *use = &people->use[i];

        use->wanted = !waits[i] ? 0 : use->wanted == 0 ? step : use->wanted;
    }
}

/*
 * What a vehicle and a turn that it holds, or asks for at its line, do to the
 * crossings: people have kept it, or it passes and they may go on.
 */
static void count_vehicle(PC_WORLD *w, const PC_TRAFFIC_CAR *car, int turn,
                          bool held, bool *kept)
{
    PC_PEOPLE *people = &w->people;
    const PC_TRAFFIC_MAP *map = &w->traffic.map;
    const PC_TRACK *track = &map->tracks[turn];
    const int junction = track->junction;
    int i;

    for (i = people->map.junction_first[junction];
         i < people->map.junction_first[junction + 1]; i++) {
        const PC_CROSSING *c = &people->map.crossings[i];
        PC_CROSSING_USE *use = &people->use[i];

        /*
         * People start at the red of the lanes they cross, and are over it
         * until those have green: only who turns into it can wait for ever.
         */
        if (!is_over(map, c, turn) ||
            (c->controller >= 0 &&
             is_same_road(c, map->tracks[track->from].phase))) {
            continue;
        }
        if (held && car->still == 0) {
            use->refused = use->closed = 0;
        } else if (use->on > 0) {
            kept[i] = true;
        }
    }
}

void _pc_step_crossings(PC_WORLD *w)
{
    PC_TRAFFIC *t = &w->traffic;
    PC_PEOPLE *people = &w->people;
    bool kept[PC_MAX_CROSSINGS] = {false};
    int i, k;

    if (people->wanted == 0 || people->map.crossing_count == 0) {
        return;
    }
    count_people(people, t->step);
    for (i = 0; i < t->count; i++) {
        const PC_TRAFFIC_CAR *car = &t->cars[i];
        _PC_REQUEST r;

        for (k = 0; k < car->held_count; k++) {
            count_vehicle(w, car, car->held[k], true, kept);
        }
        if (car->arrived != 0 && _pc_get_request(&t->map, car, &r) &&
            r.lane >= 0 && _pc_get_lane_lamp(t, r.lane) == PC_LAMP_GREEN) {
            count_vehicle(w, car, r.turn, false, kept);
        }
    }
    for (i = 0; i < people->map.crossing_count; i++) {
        const bool lit = people->map.crossings[i].controller >= 0;
        const int phase = people->map.crossings[i].phase;
        PC_CROSSING_USE *use = &people->use[i];

        use->refused += kept[i]; /* once, however many they are */
        if (use->refused >= (lit ? REFUSED_LIT : REFUSED)) {
            use->refused = 0;
            use->closed = t->step + (!lit                    ? CLOSED
                                     : phase >= PC_PHASE_SIDE ? CLOSED_SPLIT
                                                             : CLOSED_LIT);
        } else if (use->closed > t->step && !lit && use->on > 0) {
            use->closed = t->step + CLOSED; /* counted from when it is empty */
        } else if (use->closed <= t->step) {
            use->closed = 0;
        }
    }
}

/* turn is the track's bit in the junction, as in PC_CROSSING.turns. */
bool _pc_is_turn_clear(const PC_WORLD *w, int junction, int turn)
{
    const PC_PEOPLE *people = &w->people;
    const uint32_t step = w->traffic.step;
    int i;

    if (people->wanted == 0) {
        return true;
    }
    for (i = people->map.junction_first[junction];
         i < people->map.junction_first[junction + 1]; i++) {
        const PC_CROSSING *c = &people->map.crossings[i];
        const PC_CROSSING_USE *use = &people->use[i];
        const uint32_t waited =
            use->wanted != 0 ? (step - use->wanted) % AGAIN : 0;

        if ((c->turns >> turn & 1) == 0) {
            continue;
        }
        if (use->on > 0 || (c->controller < 0 && use->closed <= step &&
                            waited > COURTESY && waited < COURTEOUS)) {
            return false;
        }
    }
    return true;
}
