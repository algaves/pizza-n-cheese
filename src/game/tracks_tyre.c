/* What tyres leave: each wheel's slip and the pieces it lays. */
#include <string.h>

#include "tracks_internal.h"

/* A mark's row, strength, width (1 is 8 px) and life in s. */
typedef struct LOOK {
    int row;
    float strength, width, life;
} LOOK;

/* What a ground takes: rolling (strength 0: nothing) and slipping. */
typedef struct GROUND {
    LOOK roll, slip;
} GROUND;

#define NONE {0, 0, 0, 0}
#define RUBBER {PC_TRACK_RUBBER, 1, 1.1f, 40}

/* Their slips are pc_slip_rules'. */
static const GROUND grounds[PC_TYRE_GROUNDS] = {
    [PC_TYRE_HARD] = {NONE, RUBBER},
    [PC_TYRE_PLANKS] = {NONE, {PC_TRACK_RUBBER, 0.4f, 0.9f, 10}},
    [PC_TYRE_SAND] = {{PC_TRACK_SAND, 0.8f, 1, 30},
                      {PC_TRACK_SAND_DEEP, 1, 1.25f, 45}},
    [PC_TYRE_GRASS] = {{PC_TRACK_GRASS, 0.75f, 1, 15},
                       {PC_TRACK_TORN, 1, 1.2f, 40}},
    [PC_TYRE_CROP] = {{PC_TRACK_GRASS, 1, 1.3f, 30},
                      {PC_TRACK_TORN, 1, 1.3f, 40}},
    [PC_TYRE_EARTH] = {{PC_TRACK_DIRT, 0.6f, 1, 25},
                       {PC_TRACK_DIRT, 1, 1.3f, 40}},
    [PC_TYRE_MUD] = {{PC_TRACK_MUD, 0.9f, 1.1f, 40},
                     {PC_TRACK_MUD, 1, 1.45f, 60}},
    [PC_TYRE_GRAVEL] = {{PC_TRACK_GRAVEL, 0.6f, 1, 20},
                        {PC_TRACK_GRAVEL, 1, 1.35f, 40}},
    [PC_TYRE_ICE] = {{PC_TRACK_ICE, 0.45f, 0.8f, 20},
                     {PC_TRACK_ICE, 1, 1.1f, 40}},
    [PC_TYRE_WATER] = {NONE, NONE},
};

/* The piece that a wheel is laying, or NULL: the ring may have come round. */
static PC_MARK *get_open(PC_TRACKS *t, const PC_WHEEL *w)
{
    return w->open == 0 || t->mark_count - w->open >= PC_MAX_MARKS
               ? NULL
               : &t->marks[(w->open - 1) % PC_MAX_MARKS];
}

static void set_end(const PC_WORLD *world, PC_MARK *m, int end, float x,
                    float y)
{
    float along;

    m->at[end][0] = x;
    m->at[end][1] = y;
    m->z[end] = pc_get_height(&world->heights, x, y);
    m->top = m->top || pc_find_ramp(&world->heights, x, y, &along) != NULL;
}

/*
 * The piece begun follows the wheel, and is closed each PC_PIECE px; full
 * says that this step closes it. A look of strength 0 leaves nothing.
 */
static void lay(PC_TRACKS *t, const PC_WORLD *world, PC_WHEEL *w, float x,
                float y, const LOOK *look, bool full)
{
    PC_MARK *m = get_open(t, w);
    const bool some = look->strength > 0.0f;
    const bool same = m != NULL && some && m->row == look->row;
    PC_MARK before;

    memset(&before, 0, sizeof(before));
    if (m != NULL) {
        const float dx = x - m->at[0][0], dy = y - m->at[0][1];
        const float length = hypotf(dx, dy);

        if (length > 0.5f) {
            set_end(world, m, 1, x, y);
            m->side[1][0] = -dy / length;
            m->side[1][1] = dx / length;
            if (!m->joined) {
                m->side[0][0] = m->side[1][0];
                m->side[0][1] = m->side[1][1];
            }
        }
        if (same) {
            m->strength[1] = look->strength;
            m->width[1] = look->width;
        }
        if (!full && some) {
            return; /* another kind waits for the piece to end */
        }
        if (!some) {
            m->strength[1] = 0.0f; /* it thins out where nothing follows */
        }
        before = *m;
        w->open = 0;
    }
    if (!some) {
        return;
    }
    w->column = (uint8_t)((w->column + 1) % PC_TRACK_COLUMNS);
    w->moved = 0.0f;
    m = &t->marks[t->mark_count % PC_MAX_MARKS];
    memset(m, 0, sizeof(*m));
    w->open = ++t->mark_count;
    set_end(world, m, 0, x, y);
    set_end(world, m, 1, x, y);
    m->joined = same;
    if (same) {
        m->side[0][0] = before.side[1][0];
        m->side[0][1] = before.side[1][1];
    }
    m->strength[0] = same ? before.strength[1]
                     : before.life > 0.0f ? 0.4f * look->strength : 0.0f;
    m->strength[1] = look->strength;
    m->width[0] = same ? before.width[1] : look->width;
    m->width[1] = look->width;
    m->born = t->step;
    m->life = look->life;
    m->row = (uint8_t)look->row;
    m->column = w->column;
}

/* What a wheel leaves: own says that its line is not the rear one's. */
static LOOK choose(const PC_WHEEL *w, float slip, bool own)
{
    const GROUND *k = &grounds[w->ground];
    const PC_SLIP_RULE *rule = &pc_slip_rules[w->ground];
    LOOK look = NONE;

    if (k->slip.strength > 0.0f && slip > rule->from) {
        const float hot = _pc_smooth(rule->from, rule->to, slip);

        look = k->slip;
        look.strength *= _pc_mix(rule->least, 1.0f, hot);
        look.width *= _pc_mix(0.8f, 1.0f, hot);
    } else if (k->roll.strength > 0.0f && own) {
        look = k->roll;
    } else if ((w->ground == PC_TYRE_HARD || w->ground == PC_TYRE_PLANKS) && own) {
        if (w->wet > 0.0f) {
            look = (LOOK){PC_TRACK_WET, 0.9f * sqrtf(w->wet / PC_WET_FOR), 1,
                          6};
        } else if (w->dirty > 0.0f) {
            look = (LOOK){PC_TRACK_DIRTY, sqrtf(w->dirty / PC_DIRTY_FOR), 1,
                          20};
        }
    }
    return look;
}

/* Water and mud stay on the tyre for some road. */
static void soil(PC_WHEEL *w, float moved)
{
    const bool hard = w->ground == PC_TYRE_HARD || w->ground == PC_TYRE_PLANKS;

    if (w->ground == PC_TYRE_WATER) {
        w->wet = PC_WET_FOR;
        w->dirty = 0.0f;
    } else {
        w->wet = fmaxf(w->wet - moved, 0.0f);
    }
    if (w->ground == PC_TYRE_MUD || (w->ground == PC_TYRE_EARTH && w->wet > 0.0f)) {
        w->dirty = PC_DIRTY_FOR;
    } else if (hard) {
        w->dirty = fmaxf(w->dirty - moved, 0.0f);
    }
}

void _pc_step_tyres(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                    const PC_ROAD_NETWORK *network, const PC_CRAFT *c,
                    PC_WHEELS *g, float wheel, float throttle, bool handbrake,
                    bool quiet, _PC_UNDER *under)
{
    const PC_TYRE_MOTION motion = {c->f,     c->r,     c->yaw,
                                   wheel,    throttle, handbrake};
    int i;

    memset(under, 0, sizeof(*under));
    under->ground = PC_TYRE_HARD;
    under->slip = -1.0f;
    for (i = quiet ? 2 : 0; i < 4; i++) {
        PC_WHEEL *one = &g->wheel[i];
        const bool front = i < 2;
        const int side = i % 2 ? 1 : -1;
        const float ax = front ? PC_FRONT_AXLE : -PC_REAR_AXLE;
        const float ay = (float)side * PC_HALF_TRACK;
        PC_TYRE_SLIP s;
        float moved = 0.0f;
        PC_VEC2 at;
        bool full, own;
        LOOK look;

        _pc_place(c, ax * _PC_PPM, ay * _PC_PPM, at);
        pc_get_tyre_slip(&s, &w->handling, &motion, front, side,
                         (PC_TYRE_GROUND)one->ground);
        if (one->placed) {
            moved = hypotf(at[0] - one->last[0], at[1] - one->last[1]);
        }
        if (!one->placed || moved > _PC_JUMP) { /* it was put there */
            one->open = 0;
            one->moved = PC_PIECE;
            moved = 0.0f;
        }
        one->placed = true;
        one->last[0] = at[0];
        one->last[1] = at[1];
        one->moved += moved;
        full = one->moved >= PC_PIECE;
        if (full) { /* a look at the ground is dear: once a piece */
            one->ground = (uint8_t)pc_get_tyre_ground(level, network,
                                                      at[0], at[1]);
            one->moved = 0.0f;
        }
        soil(one, moved);
        /* A front wheel that rolls straight goes where the rear one does. */
        own = !front || (!quiet && (fabsf(wheel) >= 0.07f ||
                                    fabsf(c->r - PC_REAR_AXLE * c->yaw) >= 0.5f));
        look = choose(one, s.slip, own && !quiet);
        lay(t, w, one, at[0], at[1], &look, full);
        if (front) {
            under->front_wet =
                under->front_wet || one->ground == PC_TYRE_WATER;
            continue;
        }
        if (s.slip >= under->slip) {
            under->slip = s.slip;
            under->ground = (PC_TYRE_GROUND)one->ground;
        }
        under->push[0] +=
            0.5f * (s.slide * c->axis[0] - s.across * c->axis[1]);
        under->push[1] +=
            0.5f * (s.slide * c->axis[1] + s.across * c->axis[0]);
    }
    if (under->front_wet) {
        under->ground = PC_TYRE_WATER;
    }
}
