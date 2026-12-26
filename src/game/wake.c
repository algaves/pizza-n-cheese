/* What a boat does to the water: bow waves, the propeller's wake, spray. */
#include <string.h>

#include "tracks_internal.h"

#define DRIFT 0.45f /* 1/s, of a wave's points */

const PC_HULL pc_van_hull = {20.5f, -20.5f, -23.0f, 16.0f,
                             14.0f, 8.0f,   5.0f,   true};

/* How the craft goes: what its wake's rules are told in. */
typedef struct WAY {
    float v;       /* m/s */
    float planing; /* 0 to 1 */
    float turn;    /* -1 to 1; right is positive */
    float lasts;   /* of the foam: less in shallows and lakes */
    bool shallow;
} WAY;

/* A place of the hull, and a puff there going (vx, vy) in its axes, px/s. */
static PC_SPRAY_PUFF *emit(PC_TRACKS *t, const PC_WORLD *w,
                           const PC_CRAFT *c, PC_SPRAY_ROW row, float x,
                           float y, float vx, float vy, float from, float to,
                           float life)
{
    PC_VEC2 at;

    _pc_place(c, x, y, at);
    return _pc_add_spray(t, w, row, at[0], at[1],
                         c->axis[0] * vx - c->axis[1] * vy,
                         c->axis[1] * vx + c->axis[0] * vy, from, to, life);
}

/* A point a side every PC_WAVE_PIECE, drifting outwards: that makes the V. */
static void step_bow(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c,
                     const PC_HULL *hull, const WAY *way, int i)
{
    PC_WAKE *wake = &t->wake;
    const float side = i ? 1.0f : -1.0f;
    const float v = way->v;
    const float out = fminf(0.36f * v, 2.3f) * _PC_PPM;
    const float outer = 1.0f - 0.55f * way->turn * side;
    const float on = 0.12f * v * _PC_PPM;
    PC_WAVE_POINT point;
    PC_WAVE *wave;
    float along;

    if (v < 1.2f || c->f < 0.0f) {
        wake->begun[i] = false;
        return;
    }
    wake->moved[i] += v * _PC_PPM * _PC_STEP_S;
    if (wake->begun[i] && wake->moved[i] < PC_WAVE_PIECE) {
        return;
    }
    wake->moved[i] = 0.0f;
    _pc_place(c, _pc_mix(hull->stem - 2.0f, hull->shoulder_x, way->planing),
              side * _pc_mix(hull->nose, hull->shoulder_y, way->planing),
              point.at);
    point.velocity[0] = -c->axis[1] * side * out + on * c->axis[0];
    point.velocity[1] = c->axis[0] * side * out + on * c->axis[1];
    point.born = t->step;
    point.strength = _pc_clamp((v - 0.8f) / 3.0f, 0.25f, 1.0f) *
                     _pc_clamp(outer, 0.35f, 1.2f) *
                     (way->shallow ? 0.85f : 1.0f);
    if (wake->begun[i]) {
        wave = &t->waves[t->wave_count++ % PC_MAX_WAVES];
        memset(wave, 0, sizeof(*wave));
        wave->ends[0] = wake->last[i];
        wave->ends[1] = point;
        wave->side = (int8_t)side;
        wave->row = v < 3.2f || (wake->lake && v < 6.0f) ? PC_TRACK_RIPPLE
                                                         : PC_TRACK_FOAM;
        wake->column[i] = (uint8_t)((wake->column[i] + 1) % PC_TRACK_COLUMNS);
        wave->column = wake->column[i];
        wave->from = 3.0f + 3.0f * way->planing;
        wave->to = _pc_mix(7.0f, 11.0f, way->planing) *
                   _pc_clamp(outer, 0.7f, 1.3f);
        wave->life = way->lasts *
                     _pc_mix(1.5f, 2.6f, _pc_smooth(1.0f, 8.0f, v));
        wave->z = pc_get_height(&w->heights, point.at[0], point.at[1]);
        wave->top = pc_find_ramp(&w->heights, point.at[0], point.at[1],
                                 &along) != NULL;
    }
    wake->last[i] = point;
    wake->begun[i] = true;
}

static void step_churn(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c,
                       const PC_HULL *hull, const WAY *way, float throttle)
{
    PC_WAKE *wake = &t->wake;
    const float s = _pc_smooth(0.8f, 6.0f, way->v);
    const float beam = hull->beam;
    float x, y, vx, vy, from, to, side;
    PC_SPRAY_PUFF *puff;

    wake->churned += way->v * _PC_PPM * _PC_STEP_S;
    if (way->v <= 0.8f) {
        if (fabsf(throttle) > 0.1f) { /* idling */
            wake->churned += 0.25f;
            if (wake->churned >= 7.0f) {
                wake->churned = 0.0f;
                emit(t, w, c, PC_SPRAY_CHURN, hull->propeller, 0.0f,
                     -14.0f * copysignf(1.0f, throttle), 0.0f, 6.0f, 14.0f,
                     1.1f);
            }
        }
        return;
    }
    if (wake->churned < _pc_mix(6.0f, 8.0f, way->planing)) {
        return;
    }
    wake->churned = 0.0f;
    wake->side = !wake->side;
    y = _pc_get_tracks_random(t) * beam * 0.12f;
    vx = -8.0f + 5.0f * _pc_get_tracks_random(t);
    vy = 5.0f * _pc_get_tracks_random(t);
    from = beam * _pc_mix(0.5f, 0.95f, s) *
           (1.0f + 0.15f * _pc_get_tracks_random(t));
    to = beam * _pc_mix(0.9f, 2.1f, s) * (1.0f + 0.25f * fabsf(way->turn)) *
         (1.0f + 0.12f * _pc_get_tracks_random(t));
    puff = emit(t, w, c, wake->side ? PC_SPRAY_CHURN : PC_SPRAY_CHURN_2,
                hull->propeller, y, vx, vy, from, to,
                way->lasts * _pc_mix(1.0f, 3.6f, s));
    puff->drag = 2.0f;
    puff->shown = 0.1f;
    if (way->shallow && wake->side) {
        emit(t, w, c, PC_SPRAY_SILT, hull->propeller, y, 0.0f, 0.0f,
             beam * 0.8f, beam * 1.9f, 2.2f);
    }
    if (way->v > (hull->van ? 1.2f : 3.5f)) { /* foam along the side */
        side = wake->side ? 1.0f : -1.0f;
        x = hull->van ? 14.0f * _pc_get_tracks_random(t) : -beam * 0.2f;
        emit(t, w, c, PC_SPRAY_FROTH, x, side * beam * 0.5f,
             0.3f * way->v * _PC_PPM, side * 10.0f, 5.0f, 11.0f, 0.55f);
    }
}

/* At the shoulders when planing, and from the stern that skids. */
static void step_spray(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c,
                       const PC_HULL *hull, const WAY *way)
{
    PC_WAKE *wake = &t->wake;
    const float turn = fabsf(way->turn);
    const bool skids = turn > 0.35f;
    float x, y, out, side;
    bool wide;

    wake->spray += (way->planing * 22.0f +
                    (skids ? 18.0f * turn * _pc_smooth(3.0f, 7.0f, way->v)
                           : 0.0f)) *
                   _PC_STEP_S;
    if (wake->spray < 1.0f) {
        return;
    }
    wake->spray -= 1.0f;
    wide = skids && _pc_get_tracks_random(t) > -0.2f;
    if (wide) {
        side = way->turn > 0.0f ? -1.0f : 1.0f;
    } else {
        wake->flip = !wake->flip;
        side = wake->flip ? 1.0f : -1.0f;
    }
    x = wide ? hull->stern + 3.0f : hull->shoulder_x;
    y = side * (wide ? hull->beam * 0.45f : hull->shoulder_y);
    out = (wide ? 30.0f : 26.0f) + 2.0f * way->v;
    emit(t, w, c, PC_SPRAY_SPLASH, x, y, 0.45f * way->v * _PC_PPM,
         side * out, 6.0f, wide ? 17.0f : 13.0f, 0.45f);
}

void pc_step_wake(PC_TRACKS *t, const PC_WORLD *w, const PC_LEVEL *level,
                  const PC_ROAD_NETWORK *network, const PC_CRAFT *c,
                  const PC_HULL *hull, float throttle)
{
    const PC_TERRAIN_MAP map = pc_get_world_map(w);
    WAY way;
    int i;

    if (t->step % 30 == 0) { /* a lake, or the shallows of the sea */
        PC_SPOT spot;

        pc_get_level_spot(&spot, level, network, c->at[0], c->at[1]);
        t->wake.lake = spot.surface == PC_SURFACE_WATER;
    }
    way.v = fabsf(c->f);
    way.planing = _pc_smooth(5.0f, 9.0f, way.v);
    way.turn = _pc_clamp(c->yaw * way.v / 6.0f, -1.0f, 1.0f);
    way.shallow = !t->wake.lake && pc_get_terrain_at(&map, c->at[0],
                                                     c->at[1]) ==
                                       PC_TERRAIN_WATER;
    way.lasts = t->wake.lake ? 0.6f : way.shallow ? 0.7f : 1.0f;
    for (i = 0; i < 2; i++) {
        step_bow(t, w, c, hull, &way, i);
    }
    step_churn(t, w, c, hull, &way, throttle);
    step_spray(t, w, c, hull, &way);
}

/* Where an end of a wave is now; its age in s. */
static float place_end(const PC_TRACKS *t, const PC_WAVE_POINT *p,
                       PC_VEC2 out)
{
    const float age = (float)(t->step - p->born) * _PC_STEP_S;
    const float k = (1.0f - expf(-DRIFT * age)) / DRIFT;

    out[0] = p->at[0] + p->velocity[0] * k;
    out[1] = p->at[1] + p->velocity[1] * k;
    return age;
}

bool pc_get_wave(const PC_TRACKS *t, int index, PC_QUAD *out)
{
    const PC_WAVE *wave = &t->waves[index];
    float dx, dy, length;
    int i;

    memset(out, 0, sizeof(*out));
    for (i = 0; i < 2; i++) {
        const float age = place_end(t, &wave->ends[i], out->at[i]);

        if (i == 1 && age >= wave->life) {
            return false;
        }
        out->width[i] = _pc_mix(wave->from, wave->to,
                                _pc_clamp(age / wave->life, 0.0f, 1.0f));
        out->strength[i] = wave->ends[i].strength *
                           _pc_smooth(1.0f, 0.35f, age / wave->life) *
                           _pc_smooth(0.0f, 0.08f, age);
        out->z[i] = wave->z;
    }
    dx = out->at[1][0] - out->at[0][0];
    dy = out->at[1][1] - out->at[0][1];
    length = hypotf(dx, dy);
    if (length <= 0.0f) {
        return false;
    }
    /* The crest of the picture, its top, outwards. */
    for (i = 0; i < 2; i++) {
        out->side[i][0] = (float)wave->side * dy / length;
        out->side[i][1] = -(float)wave->side * dx / length;
    }
    out->row = wave->row;
    out->column = wave->column;
    out->top = wave->top;
    return true;
}

void _pc_keep_waves_wet(PC_TRACKS *t, const PC_WORLD *w)
{
    int i;

    for (i = (int)(t->step % 8); i < PC_MAX_WAVES; i += 8) {
        PC_WAVE *wave = &t->waves[i];
        PC_VEC2 at;
        float age;

        if (wave->life <= 0.0f || wave->ashore) {
            continue;
        }
        age = place_end(t, &wave->ends[0], at);
        if (!_pc_is_wet(w, at[0], at[1])) {
            wave->life = fminf(wave->life, age + 0.25f);
            wave->ashore = true;
        }
    }
}
