/* What vehicles throw up. */
#include "tracks_internal.h"

/* A ground's puffs: per second rolling and slipping, px and s. */
typedef struct SPRAY {
    PC_SPRAY_ROW row;
    float rolling, slipping, from, to, life;
} SPRAY;

static const SPRAY sprays[PC_TYRE_GROUNDS] = {
    [PC_TYRE_HARD] = {PC_SPRAY_SMOKE, 0, 22, 8, 26, 0.9f},
    [PC_TYRE_SAND] = {PC_SPRAY_SAND, 10, 40, 8, 20, 0.45f},
    [PC_TYRE_GRASS] = {PC_SPRAY_GRASS, 0, 28, 8, 20, 0.5f},
    [PC_TYRE_CROP] = {PC_SPRAY_GRASS, 5, 28, 8, 20, 0.5f},
    [PC_TYRE_EARTH] = {PC_SPRAY_EARTH, 0, 26, 8, 20, 0.5f},
    [PC_TYRE_MUD] = {PC_SPRAY_EARTH, 6, 32, 8, 22, 0.5f},
    [PC_TYRE_GRAVEL] = {PC_SPRAY_STONES, 4, 30, 7, 20, 0.45f},
    [PC_TYRE_ICE] = {PC_SPRAY_POWDER, 0, 26, 8, 20, 0.55f},
    [PC_TYRE_WATER] = {PC_SPRAY_SPLASH, 16, 24, 8, 22, 0.5f},
};
/* Dirt throws dust too. */
static const SPRAY dust = {PC_SPRAY_DUST, 9, 16, 9, 28, 1.0f};

void _pc_make_craft(const PC_WORLD *w, const PC_WORLD_VEHICLE *v, float yaw,
                    PC_CRAFT *c)
{
    const float angle = v->shape->angle * 3.14159265358979323846f / 180.0f;

    (void)w;
    c->at[0] = v->shape->center[0];
    c->at[1] = v->shape->center[1];
    c->axis[0] = cosf(angle);
    c->axis[1] = sinf(angle);
    c->f = (v->velocity[0] * c->axis[0] + v->velocity[1] * c->axis[1]) /
           _PC_PPM;
    c->r = (v->velocity[1] * c->axis[0] - v->velocity[0] * c->axis[1]) /
           _PC_PPM;
    c->yaw = yaw;
    c->length = pc_fleet[v->kind].length;
    c->width = pc_fleet[v->kind].width;
}

static void throw_one(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c,
                      PC_WHEELS *g, const _PC_UNDER *under, const SPRAY *e,
                      float *due)
{
    const float v = hypotf(c->f, c->r);
    const float pace = _pc_smooth(1.5f, 10.0f, v);
    const bool splash = e->row == PC_SPRAY_SPLASH;
    float from, to, heat, strong, side, out, x, y, vx, vy, life;
    PC_VEC2 at;

    from = pc_slip_rules[under->ground].from;
    to = pc_slip_rules[under->ground].to;
    if (under->ground == PC_TYRE_HARD) { /* smoke comes later than rubber */
        from = 3.0f;
        to = 8.0f;
    }
    heat = _pc_smooth(from, to, under->slip);
    *due += (e->rolling * pace + e->slipping * heat) * _PC_STEP_S;
    if (*due < 1.0f) {
        return;
    }
    *due -= 1.0f;
    g->side = !g->side;
    side = g->side ? 1.0f : -1.0f;
    strong = fmaxf(heat, pace * 0.7f);
    x = splash && under->front_wet && (t->step & 1) ? 1.2f : -1.4f;
    _pc_place(c, x * _PC_PPM, side * 0.8f * _PC_PPM, at);
    out = side * (splash ? 12.0f + 4.0f * v : 8.0f);
    vx = 0.45f * under->push[0] * _PC_PPM - c->axis[1] * out +
         14.0f * _pc_get_tracks_random(t);
    vy = 0.45f * under->push[1] * _PC_PPM + c->axis[0] * out +
         14.0f * _pc_get_tracks_random(t);
    y = e->to * _pc_mix(0.65f, 1.15f, strong);
    life = e->life * (1.0f + 0.15f * _pc_get_tracks_random(t));
    _pc_add_spray(t, w, e->row, at[0], at[1], vx, vy,
                  e->from * _pc_mix(0.8f, 1.1f, strong), y, life);
}

void _pc_emit_spray(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c,
                    PC_WHEELS *g, const _PC_UNDER *under)
{
    const SPRAY *e = &sprays[under->ground];
    PC_VEC2 at;

    if (e->rolling == 0.0f && e->slipping == 0.0f) {
        return; /* planks */
    }
    throw_one(t, w, c, g, under, e, &g->due);
    if (under->ground == PC_TYRE_EARTH) {
        throw_one(t, w, c, g, under, &dust, &g->dust);
    }
    if (under->ground != PC_TYRE_WATER) {
        return;
    }
    g->rings++;
    if (hypotf(c->f, c->r) < 1.5f ? g->rings < 70 : g->rings < 16) {
        return;
    }
    g->rings = 0;
    if (hypotf(c->f, c->r) < 1.5f) {
        _pc_add_spray(t, w, PC_SPRAY_RING, c->at[0], c->at[1], 0.0f, 0.0f,
                      22.0f, 52.0f, 1.8f);
    } else {
        _pc_place(c, -13.0f, 0.0f, at);
        _pc_add_spray(t, w, PC_SPRAY_FROTH, at[0], at[1], 0.0f, 0.0f, 12.0f,
                      20.0f, 0.9f);
    }
}

void _pc_splash(PC_TRACKS *t, const PC_WORLD *w, const PC_CRAFT *c, bool deep,
                float share)
{
    const float v = hypotf(c->f, c->r);
    const float vx = (c->f * c->axis[0] - c->r * c->axis[1]) * _PC_PPM;
    const float vy = (c->f * c->axis[1] + c->r * c->axis[0]) * _PC_PPM;
    const float way = c->f < 0.0f ? -1.0f : 1.0f;
    const int n = (int)(share * _pc_clamp(3.0f + (deep ? 1.3f : 0.6f) * v,
                                          3.0f, 18.0f) + 0.5f);
    PC_VEC2 at, ahead;
    float away = 0.0f;
    int i, e;

    for (i = 0; i < n; i++) {
        const float side = i % 2 ? 1.0f : -1.0f;
        const float out = side * (14.0f + (deep ? 5.0f : 3.0f) * v) *
                          (0.7f + 0.3f * _pc_get_tracks_random(t));
        PC_SPRAY_PUFF *p;

        _pc_place(c, way * c->length * (0.5f - 0.42f * (float)i / (float)n),
                  side * c->width * (i < 2 ? 0.25f : 0.5f), at);
        p = _pc_add_spray(t, w, PC_SPRAY_SPLASH, at[0], at[1],
                          0.55f * vx - c->axis[1] * out,
                          0.55f * vy + c->axis[0] * out, 8.0f + 0.4f * v,
                          14.0f + (deep ? 1.1f : 0.8f) * v, 0.5f + 0.025f * v);
        p->over = deep;
    }
    for (e = -1; deep && e <= 1; e += 2) {
        _pc_place(c, c->length * 0.25f, (float)e * c->width * 0.4f, at);
        _pc_add_spray(t, w, PC_SPRAY_FROTH, at[0], at[1],
                      0.3f * vx - c->axis[1] * (float)e * 12.0f,
                      0.3f * vy + c->axis[0] * (float)e * 12.0f, 16.0f,
                      26.0f + 1.5f * v, 1.3f)->shown = 0.15f;
    }
    if (!deep) { /* the ring is over the water: ahead going in */
        _pc_place(c, c->length * 0.5f, 0.0f, ahead);
        away = c->length * 0.6f * (_pc_is_wet(w, ahead[0], ahead[1],
                                            pc_is_player_low(w, &w->players[0]))
                                     ? 1.0f
                                     : -1.0f);
    }
    _pc_place(c, away, 0.0f, at);
    _pc_add_spray(t, w, PC_SPRAY_RING, at[0], at[1], 0.2f * vx, 0.2f * vy,
                  c->width * 1.2f, c->width * 2.4f + (deep ? 3.0f : 1.0f) * v,
                  1.6f);
}
