/* Walking, standing, waiting, crossing and being wary. */
#include <math.h>

#include "people_internal.h"

#define THINK 8          /* steps between two looks around, by index */
#define LEAD 3.0f        /* pixels that the place they walk to is ahead */
#define GAZE 7.0f        /* and farther, where they look */
#define OFF_WALK 24.0f   /* pixels from it: something moved them */
#define SET_OFF 45.0f    /* the same from where they stood, to the corner */
#define TURN 540.0f      /* degrees/s */
#define LOOK_AHEAD 10.0f /* pixels, for what stands on the pavement */
#define KEEP_OFF 15.0f   /* pixels/s: what is faster will be gone */
#define HASTE 1.15f      /* times their speed, on a crossing */
#define RED 8.0f         /* seconds that a light leaves them, with some to spare:
                            what takes longer at a walk they run across */
#define LATE 1.2f        /* times what it should take: they run */
#define UNEASY 60        /* steps since something came: then they are calm */
#define STEP_BACK 30     /* steps of walking back, when wary */
#define STOP 60          /* steps standing at a crossing before they look */
#define LOOKED 156       /* and before they may go */
#define GIVE_UP 960      /* and before they go another way */
#define STAND 240        /* steps standing for no reason: at least, */
#define STAND_MORE 360   /* and how many more at most */
#define PAUSES 6         /* one in so many corners */
#define QUEUE 4          /* waiting at a corner: others go another way */

void _pc_start_walk(PC_PERSON *p, int walk, int way, float along)
{
    p->walk = p->next = (uint16_t)walk;
    p->way = (int8_t)way;
    p->along = along;
    p->aside = _pc_get_lane_aside(p);
    p->blocked = 0;
}

static void start_from(const PC_WALK_MAP *map, PC_PERSON *p, int walk,
                       int corner)
{
    const bool forward = map->walks[walk].ends[0] == corner;

    _pc_start_walk(p, walk, forward ? 1 : -1,
                   forward ? 0.0f : map->walks[walk].length);
}

/* The way out of a corner along a walk. */
static void get_way_out(const PC_WALK_MAP *map, int walk, int corner,
                        PC_VEC2 way)
{
    const bool forward = map->walks[walk].ends[0] == corner;
    PC_VEC2 at;

    pc_get_walk_point(map, walk, forward ? 0.0f : map->walks[walk].length, at,
                      way);
    way[0] *= forward ? 1.0f : -1.0f;
    way[1] *= forward ? 1.0f : -1.0f;
}

static int get_corner(const PC_WALK_MAP *map, const PC_PERSON *p)
{
    return map->walks[p->walk].ends[p->way > 0 ? 1 : 0];
}

/* True if so many wait at a corner that they would stand on each other. */
static bool is_crowded(const PC_PEOPLE *people, int corner)
{
    int i, count = 0;

    for (i = 0; i < PC_MAX_PEOPLE; i++) {
        const PC_PERSON *p = &people->all[i];

        count += p->alive && p->state == PC_PERSON_WAITING &&
                 get_corner(&people->map, p) == corner;
    }
    return count >= QUEUE;
}

/*
 * The walk after p's, not avoided and, if it can be helped, no crossing where
 * many wait: half the times the straightest. Its own if there is no other.
 */
static int choose_next(const PC_PEOPLE *people, PC_PERSON *p, int corner,
                       int avoided)
{
    const PC_WALK_MAP *map = &people->map;
    const PC_CORNER *c = &map->corners[corner];
    const bool crowded = is_crowded(people, corner);
    const uint32_t chance = _pc_get_random(&p->random);
    int others[4], count = 0, best = p->walk, i;
    float straightest = -INFINITY;
    PC_VEC2 at, way, out;

    pc_get_walk_point(map, p->walk, p->along, at, way);
    for (i = 0; i < c->count; i++) {
        const int walk = c->walks[i];
        float straight;

        if (walk == p->walk || walk == avoided) {
            continue;
        }
        if (crowded && map->walks[walk].crossing >= 0) {
            continue;
        }
        get_way_out(map, walk, corner, out);
        straight = (way[0] * out[0] + way[1] * out[1]) * (float)p->way;
        others[count++] = walk;
        if (straight > straightest) {
            straightest = straight;
            best = walk;
        }
    }
    return count == 0 || chance % 2 == 0 ? best
                                         : others[chance / 2 % (uint32_t)count];
}

/* At the end of its walk, and off the road: what now? */
static void go_on(PC_WORLD *w, PC_PERSON *p, int avoided)
{
    const PC_WALK_MAP *map = &w->people.map;
    const int corner = get_corner(map, p);
    int next;

    if (corner == PC_NO_CORNER) {
        _pc_start_walk(p, p->walk, -p->way, p->along);
        return;
    }
    next = choose_next(&w->people, p, corner, avoided);
    if (map->walks[next].crossing >= 0) { /* p stays on its walk until then */
        _pc_set_person_state(w, p, PC_PERSON_WAITING);
        p->next = (uint16_t)next;
        return;
    }
    _pc_set_person_state(w, p,
                         _pc_get_random(&p->random) % PAUSES == 0
                             ? PC_PERSON_STANDING
                             : PC_PERSON_WALKING);
    start_from(map, p, next, corner);
}

/*
 * A step toward a place that keeps just ahead on the walk: so it turns the
 * corners smoothly, and what moved it aside is not undone at once. True at the
 * end.
 */
static bool follow_walk(PC_WORLD *w, PC_PERSON *p, float speed, float dt)
{
    const PC_WALK_MAP *map = &w->people.map;
    const float end = p->way > 0 ? map->walks[p->walk].length : 0.0f;
    const float start = map->walks[p->walk].length - end;
    PC_VEC2 to, way;
    float dx, dy, left;

    pc_get_walk_point(map, p->walk, p->along, to, way);
    dx = to[0] - way[1] * p->aside - p->place[0];
    dy = to[1] + way[0] * p->aside - p->place[1];
    left = hypotf(dx, dy);
    if (left > (p->along == start ? SET_OFF : OFF_WALK)) {
        _pc_start_return(w, p);
        return false;
    }
    if (left < LEAD) {
        const float on = p->along + (float)p->way * 2.0f * speed * dt;

        p->along = p->way > 0 ? fminf(on, end) : fmaxf(on, end);
        p->blocked -= p->blocked > 0;
        if (p->blocked < _PC_BLOCKED) {
            p->blocked = 0;
        }
    } else if (++p->blocked == _PC_BLOCKED) {
        p->blocked = UINT8_MAX - 1; /* and for a while after it gets on */
    } else if (p->blocked == UINT8_MAX) {
        p->blocked--;
    }
    if (left > 0.01f) {
        const PC_VEC2 toward = {dx / left, dy / left};

        _pc_advance_person(p, toward, fminf(speed * dt, left));
        /* It looks farther than it steps, not to turn at every nudge. */
        dx += (float)p->way * way[0] * GAZE;
        dy += (float)p->way * way[1] * GAZE;
        _pc_turn_person(p, atan2f(dy, dx) * _PC_DEGREES, TURN * dt);
    }
    return p->along == end && left < 1.0f;
}

/* True if nothing stands on its walk, so far ahead and aside. */
static bool is_point_free(const PC_WORLD *w, const _PC_MOVERS *movers,
                          const PC_PERSON *p, float ahead, float aside,
                          bool among_all)
{
    const float radius = pc_people[p->kind].radius;
    PC_VEC2 at, way, push;
    float depth;

    pc_get_walk_point(&w->people.map, p->walk,
                      p->along + (float)p->way * ahead, at, way);
    at[0] -= way[1] * aside;
    at[1] += way[0] * aside;

    return _pc_find_overlap(movers, at, radius + 1.0f, KEEP_OFF, push,
                            &depth) == NULL &&
           (!among_all || _pc_is_free(w, movers, p, at));
}

/* The same, both where it is and just ahead. */
static bool is_way_free(const PC_WORLD *w, const _PC_MOVERS *movers,
                        const PC_PERSON *p, float aside, bool among_all)
{
    return is_point_free(w, movers, p, 0.0f, aside, among_all) &&
           is_point_free(w, movers, p, LOOK_AHEAD, aside, among_all);
}

/*
 * Goes round what stands on the pavement and past who walks there, by a little.
 * Where a wall, a tree or a post is near, all that stands counts.
 */
static bool avoid(const PC_WORLD *w, const _PC_MOVERS *movers, int index,
                  PC_PERSON *p)
{
    float asides[_PC_ASIDES];
    PC_HIT_REF near;
    /*
     * Who gets no farther keeps to one line, whoever is there: two in each
     * other's way, or one beside a post, would change lines for ever.
     */
    const bool stubborn = p->blocked >= _PC_BLOCKED;
    const bool narrow =
        stubborn || _pc_find_obstacles(w, p->place, LOOK_AHEAD, &near, 1) != 0;
    int i, count;

    if (stubborn) {
        p->aside = _pc_fit_aside(&w->people.map, p->walk, p->along, p->aside);
        if (is_way_free(w, movers, p, p->aside, true)) {
            return true;
        }
    }
    count = _pc_choose_asides(w, index, asides);

    for (i = 0; i < count; i++) {
        if (is_way_free(w, movers, p, asides[i], narrow)) {
            p->aside = asides[i];
            return true;
        }
    }
    p->aside = 0.0f; /* the walk itself passes what always stands there */
    return is_way_free(w, movers, p, 0.0f, false);
}

/* A step to where it stands. True once it is there. */
static bool take_place(const PC_WORLD *w, PC_PERSON *p, float dt)
{
    const float step = pc_people[p->kind].walk_speed * dt;
    PC_VEC2 to, way;
    float left;

    pc_get_walk_point(&w->people.map, p->walk, p->along, to, way);
    to[0] -= way[1] * p->aside + p->place[0];
    to[1] += way[0] * p->aside - p->place[1];
    left = hypotf(to[0], to[1]);
    if (left < 1.0f) {
        return true;
    }
    way[0] = to[0] / left;
    way[1] = to[1] / left;
    _pc_set_person_move(p, PC_MOVE_WALK);
    _pc_advance_person(p, way, fminf(step, left));
    _pc_turn_person(p, atan2f(way[1], way[0]) * _PC_DEGREES, TURN * dt);

    return false;
}

/* How fast p goes over a crossing: a wide one is run, if it has lights. */
static float get_crossing_speed(const PC_WALK_MAP *map, const PC_PERSON *p,
                                const PC_WALK *walk)
{
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const float speed = look->walk_speed * HASTE;

    return map->crossings[walk->crossing].controller >= 0 &&
                   walk->length / speed > RED
               ? look->run_speed
               : speed;
}

static void wait_to_cross(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                          bool thinks, float dt)
{
    PC_PERSON *p = &w->people.all[index];
    const PC_WALK_MAP *map = &w->people.map;
    const PC_WALK *walk = &map->walks[p->next];
    const int corner = get_corner(map, p);
    const float speed = get_crossing_speed(map, p, walk);
    const float *at = map->corners[corner].at;
    const float away = hypotf(p->place[0] - at[0], p->place[1] - at[1]);
    PC_VEC2 way;

    if (p->steps == 1) {
        _pc_choose_stand(w, movers, index, p);
    }
    if (take_place(w, p, dt)) {
        get_way_out(map, p->next, corner, way);
        _pc_turn_person(p, atan2f(way[1], way[0]) * _PC_DEGREES, TURN * dt);
        _pc_set_person_move(p, p->steps >= STOP && p->steps < LOOKED
                                   ? PC_MOVE_LOOK
                                   : PC_MOVE_STAND);
    }
    if (!thinks || p->steps < LOOKED) {
        return;
    }
    if (_pc_may_walk(w, walk->crossing, (walk->length + away) / speed)) {
        start_from(map, p, p->next, corner);
        _pc_set_person_state(w, p, PC_PERSON_CROSSING);
    } else if (p->steps >= GIVE_UP) {
        go_on(w, p, p->next);
    }
}

static void cross(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                  bool thinks, float dt)
{
    PC_PERSON *p = &w->people.all[index];
    const PC_PERSON_LOOK *look = &pc_people[p->kind];
    const PC_WALK *walk = &w->people.map.walks[p->walk];
    const float speed = get_crossing_speed(&w->people.map, p, walk);
    const bool runs = speed >= look->run_speed || p->wary < UNEASY ||
                      (float)p->steps * dt > walk->length / speed * LATE;

    if (thinks && !avoid(w, movers, index, p)) {
        _pc_start_return(w, p); /* round it, to either side */
        return;
    }
    _pc_set_person_move(p, runs ? PC_MOVE_RUN : PC_MOVE_WALK);
    if (follow_walk(w, p, runs ? look->run_speed : speed, dt)) {
        go_on(w, p, p->walk);
    }
}

void _pc_walk_person(PC_WORLD *w, const _PC_MOVERS *movers, int index,
                     float dt)
{
    const PC_WALK *walks = w->people.map.walks;
    PC_PERSON *p = &w->people.all[index];
    const bool thinks = ((uint32_t)index + w->traffic.step) % THINK == 0;
    const float speed = pc_people[p->kind].walk_speed;

    switch (p->state) {
    case PC_PERSON_WAITING:
        wait_to_cross(w, movers, index, thinks, dt);
        break;
    case PC_PERSON_CROSSING:
        cross(w, movers, index, thinks, dt);
        break;
    case PC_PERSON_STANDING:
        if (p->steps == 1) {
            _pc_choose_stand(w, movers, index, p);
        }
        if (take_place(w, p, dt)) {
            _pc_set_person_move(p, PC_MOVE_STAND);
        }
        /* random does not change while it stands. */
        if (p->steps >= STAND + (p->random >> 16) % STAND_MORE) {
            _pc_set_person_state(w, p, PC_PERSON_WALKING);
        }
        break;
    case PC_PERSON_WARY:
        if (p->wary >= UNEASY) {
            /* Only who was waiting has a crossing next: it still asks. */
            _pc_set_person_state(w, p,
                                 walks[p->next].crossing >= 0
                                     ? PC_PERSON_WAITING
                                     : PC_PERSON_WALKING);
        } else if (p->steps < STEP_BACK) {
            const PC_VEC2 to = {p->place[0] + p->pushed[0] * speed * dt,
                                p->place[1] + p->pushed[1] * speed * dt};

            if (_pc_is_free(w, movers, p, to) &&
                _pc_is_on_walk(&w->people.map, p, to)) {
                _pc_advance_person(p, p->pushed, speed * dt);
            }
        }
        break;
    default:
        if (thinks) {
            p->pace = _pc_get_pace(w, index);
        }
        if (thinks && !avoid(w, movers, index, p)) {
            if (walks[p->walk].crossing >= 0 ||
                !is_point_free(w, movers, p, 0.0f, p->aside, false)) {
                /* Never back over a road; and under a hull no way is free. */
                _pc_start_return(w, p);
                break;
            }
            /* It stands a while before it, and goes back. */
            _pc_start_walk(p, p->walk, -p->way, p->along);
            _pc_set_person_state(w, p, PC_PERSON_STANDING);
        } else if (follow_walk(w, p, p->pace > 0 ? (float)p->pace : speed, dt)) {
            go_on(w, p, p->walk);
        }
        break;
    }
}
