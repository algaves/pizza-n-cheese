/* What tyres leave: each wheel's slip and the pieces it lays. */
#include <string.h>

#include "tracks_internal.h"

#define FRONT_AXLE 1.2f /* m from the middle, as the physics' wheels */
#define REAR_AXLE 1.4f
#define HALF_TRACK 0.75f
#define GRAVITY 9.81f

/* A mark's row, strength, width (1 is 8 px) and life in s. */
typedef struct LOOK {
    int row;
    float strength, width, life;
} LOOK;

/* What a ground takes: rolling (strength 0: nothing) and slipping. */
typedef struct GROUND {
    LOOK roll, slip;
    float from, to, least; /* m/s of slip, and the strength at from */
} GROUND;

#define NONE {0, 0, 0, 0}
#define RUBBER {PC_TRACK_RUBBER, 1, 1.1f, 40}

static const GROUND grounds[_PC_TYRE_GROUNDS] = {
    [_PC_HARD] = {NONE, RUBBER, 1.5f, 6, 0.35f},
    [_PC_PLANKS] = {NONE, {PC_TRACK_RUBBER, 0.4f, 0.9f, 10}, 2, 7, 0.15f},
    [_PC_SANDY] = {{PC_TRACK_SAND, 0.8f, 1, 30},
                   {PC_TRACK_SAND_DEEP, 1, 1.25f, 45}, 1, 4, 0.7f},
    [_PC_GRASSY] = {{PC_TRACK_GRASS, 0.75f, 1, 15},
                    {PC_TRACK_TORN, 1, 1.2f, 40}, 1.2f, 4, 0.6f},
    [_PC_CROP] = {{PC_TRACK_GRASS, 1, 1.3f, 30},
                  {PC_TRACK_TORN, 1, 1.3f, 40}, 1.2f, 4, 0.6f},
    [_PC_EARTH] = {{PC_TRACK_DIRT, 0.6f, 1, 25},
                   {PC_TRACK_DIRT, 1, 1.3f, 40}, 1.2f, 5, 0.7f},
    [_PC_MUDDY] = {{PC_TRACK_MUD, 0.9f, 1.1f, 40},
                   {PC_TRACK_MUD, 1, 1.45f, 60}, 1, 4, 0.9f},
    [_PC_STONY] = {{PC_TRACK_GRAVEL, 0.6f, 1, 20},
                   {PC_TRACK_GRAVEL, 1, 1.35f, 40}, 1.2f, 4, 0.7f},
    [_PC_ICY] = {{PC_TRACK_ICE, 0.45f, 0.8f, 20},
                 {PC_TRACK_ICE, 1, 1.1f, 40}, 0.6f, 3, 0.6f},
    [_PC_WATERY] = {NONE, NONE, 1.5f, 6, 0},
};

void _pc_get_slip_range(_PC_TYRE_GROUND ground, float *from, float *to)
{
    *from = grounds[ground].from;
    *to = grounds[ground].to;
}

static _PC_TYRE_GROUND get_ground(const PC_LEVEL *level,
                                  const PC_ROAD_NETWORK *network, float x,
                                  float y)
{
    static const _PC_TYRE_GROUND by_terrain[PC_TERRAIN_COUNT] = {
        _PC_HARD, _PC_EARTH, _PC_STONY, _PC_GRASSY, _PC_SANDY,
        _PC_MUDDY, _PC_WATERY, _PC_ICY, _PC_WATERY};
    PC_SPOT spot;

    pc_get_level_spot(&spot, level, network, x, y);
    if (spot.surface == PC_SURFACE_PLANKS && !spot.bridge &&
        spot.terrain == PC_TERRAIN_ASPHALT) {
        return _PC_PLANKS;
    }
    if (spot.terrain != PC_TERRAIN_ASPHALT &&
        (spot.surface == PC_SURFACE_CROP ||
         spot.surface == PC_SURFACE_WHEAT)) {
        return _PC_CROP;
    }
    return by_terrain[spot.terrain];
}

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
    LOOK look = NONE;

    if (k->slip.strength > 0.0f && slip > k->from) {
        const float hot = _pc_smooth(k->from, k->to, slip);

        look = k->slip;
        look.strength *= _pc_mix(k->least, 1.0f, hot);
        look.width *= _pc_mix(0.8f, 1.0f, hot);
    } else if (k->roll.strength > 0.0f && own) {
        look = k->roll;
    } else if ((w->ground == _PC_HARD || w->ground == _PC_PLANKS) && own) {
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
    const bool hard = w->ground == _PC_HARD || w->ground == _PC_PLANKS;

    if (w->ground == _PC_WATERY) {
        w->wet = PC_WET_FOR;
        w->dirty = 0.0f;
    } else {
        w->wet = fmaxf(w->wet - moved, 0.0f);
    }
    if (w->ground == _PC_MUDDY || (w->ground == _PC_EARTH && w->wet > 0.0f)) {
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
    const PC_HANDLING *h = &w->handling;
    const float v = hypotf(c->f, c->r);
    const bool braking = throttle * c->f < 0.0f && fabsf(c->f) > 0.5f;
    int i;

    memset(under, 0, sizeof(*under));
    under->ground = _PC_HARD;
    under->slip = -1.0f;
    for (i = quiet ? 2 : 0; i < 4; i++) {
        PC_WHEEL *one = &g->wheel[i];
        const bool front = i < 2;
        const float side = i % 2 ? 1.0f : -1.0f;
        const float ax = front ? FRONT_AXLE : -REAR_AXLE;
        const float ay = side * HALF_TRACK;
        const float d = front ? wheel : 0.0f;
        /* The contact patch over the ground, and in the wheel's axes. */
        const float px = c->f - c->yaw * ay, py = c->r + c->yaw * ax;
        const float along = px * cosf(d) + py * sinf(d);
        const float across = -px * sinf(d) + py * cosf(d);
        const float grip = pc_get_terrain(
            one->ground == _PC_WATERY ? PC_TERRAIN_WATER
            : one->ground == _PC_ICY ? PC_TERRAIN_ICE
            : one->ground == _PC_SANDY ? PC_TERRAIN_SAND
            : one->ground == _PC_MUDDY ? PC_TERRAIN_MUD
            : one->ground == _PC_STONY ? PC_TERRAIN_GRAVEL
            : one->ground == _PC_GRASSY ? PC_TERRAIN_GRASS
            : one->ground == _PC_EARTH || one->ground == _PC_CROP
                ? PC_TERRAIN_DIRT : PC_TERRAIN_ASPHALT)->grip;
        const float sideways = v > 1.0f ? across : 0.0f;
        float slide = 0.0f, slip, moved = 0.0f;
        PC_VEC2 at;
        bool full, own;
        LOOK look;

        _pc_place(c, ax * _PC_PPM, ay * _PC_PPM, at);
        if (braking) {
            slide = along * _pc_smooth(0.75f, 1.0f,
                                       h->brake_force * fabsf(throttle) /
                                           (h->mass * GRAVITY * h->friction *
                                            grip));
        }
        if (handbrake && !front) {
            slide = along;
        }
        if (!braking && !front && fabsf(throttle) > 0.3f && !handbrake) {
            slide = -copysignf(4.0f, throttle) * fabsf(throttle) / grip *
                    _pc_clamp(1.0f - fabsf(c->f) / 5.0f, 0.0f, 1.0f);
        }
        slip = hypotf(slide, sideways);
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
            one->ground = (uint8_t)get_ground(level, network, at[0], at[1]);
            one->moved = 0.0f;
        }
        soil(one, moved);
        /* A front wheel that rolls straight goes where the rear one does. */
        own = !front || (!quiet && (fabsf(wheel) >= 0.07f ||
                                    fabsf(c->r - REAR_AXLE * c->yaw) >= 0.5f));
        look = choose(one, slip, own && !quiet);
        lay(t, w, one, at[0], at[1], &look, full);
        if (front) {
            under->front_wet =
                under->front_wet || one->ground == _PC_WATERY;
            continue;
        }
        if (slip >= under->slip) {
            under->slip = slip;
            under->ground = (_PC_TYRE_GROUND)one->ground;
        }
        under->push[0] += 0.5f * (slide * c->axis[0] - sideways * c->axis[1]);
        under->push[1] += 0.5f * (slide * c->axis[1] + sideways * c->axis[0]);
    }
    if (under->front_wet) {
        under->ground = _PC_WATERY;
    }
}
