/* The engines of the nearest traffic: one loop each. */
#include "sound_internal.h"

#define REACH 700.0f /* px from where the camera looks */
#define NEARER 60.0f /* before a voice changes hands */
#define CHOOSE_STEPS 8
#define FADE_SECONDS 0.04f

/* How far it is, if its engine may be heard; else negative. */
static float get_away(const PC_WORLD *w, int i)
{
    const PC_PLAYER *p = &w->players[0];
    const float *at = w->traffic.cars[i].vehicle.collider.center;
    const float away =
        hypotf(at[0] - p->view.position[0], at[1] - p->view.position[1]);

    return w->traffic.cars[i].state == PC_TRAFFIC_STUCK || away > REACH ? -1.0f
                                                                        : away;
}

/* The nearest of those without a voice, or -1. */
static int find_nearest(const PC_SOUND_MIX *m, const PC_WORLD *w, float *away)
{
    int best = -1, i, k;

    for (i = 0; i < w->traffic.count; i++) {
        const float a = get_away(w, i);

        for (k = 0; k < PC_TRAFFIC_ENGINES && m->traffic[k].wanted != i + 1;
             k++) {
        }
        if (a >= 0.0f && k == PC_TRAFFIC_ENGINES && (best < 0 || a < *away)) {
            best = i;
            *away = a;
        }
    }
    return best;
}

static void choose(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    int i, k;

    for (k = 0; k < PC_TRAFFIC_ENGINES; k++) {
        int *wanted = &m->traffic[k].wanted;

        if (*wanted > 0 && (*wanted > w->traffic.count ||
                            get_away(w, *wanted - 1) < 0.0f)) {
            *wanted = 0;
        }
    }
    for (i = 0; i < PC_TRAFFIC_ENGINES; i++) {
        float away = 0.0f, farthest = -1.0f;
        const int next = find_nearest(m, w, &away);
        int give = -1;

        if (next < 0) {
            return;
        }
        for (k = 0; k < PC_TRAFFIC_ENGINES; k++) {
            if (m->traffic[k].wanted == 0) {
                give = k;
                break;
            }
            if (get_away(w, m->traffic[k].wanted - 1) > farthest) {
                farthest = get_away(w, m->traffic[k].wanted - 1);
                give = k;
            }
        }
        if (m->traffic[give].wanted > 0 && away > farthest - NEARER) {
            return;
        }
        m->traffic[give].wanted = next + 1;
    }
}

/* A new one starts in the gear and at the speed it has. */
static void start(PC_ENGINE_SOUND *e, const PC_WORLD *w, int i)
{
    const PC_HIT_REF ref = {PC_HIT_TRAFFIC, (int16_t)i};
    PC_WORLD_VEHICLE v;
    float f, r;
    int k;

    pc_init_engine_sound(e, (uint32_t)i * 2654435761u + 1u);
    if (!pc_get_world_vehicle(w, ref, &v)) {
        return;
    }
    _pc_get_motion(&v, &f, &r);
    e->load = fabsf(v.throttle);
    for (k = 0; k < 240; k++) { /* 2 s of it, as it goes now */
        pc_step_engine_sound(e, f, v.throttle, 1.0f, 0.0f, false);
    }
}

static void step_voice(PC_SOUND_MIX *m, const PC_WORLD *w, int k)
{
    static const struct {
        PC_SOUND sound;
        float made_at, trim;
    } families[PC_FLEET_KINDS] = {
        [PC_FLEET_DELIVERY_A] = {PC_SOUND_ENGINE_MID, 1850.0f, 1.00f},
        [PC_FLEET_DELIVERY_B] = {PC_SOUND_ENGINE_MID, 1850.0f, 0.94f},
        [PC_FLEET_DELIVERY_C] = {PC_SOUND_ENGINE_MID, 1850.0f, 1.06f},
        [PC_FLEET_HATCHBACK] = {PC_SOUND_ENGINE_CAR, 1800.0f, 1.10f},
        [PC_FLEET_FAMILIAR] = {PC_SOUND_ENGINE_CAR, 1800.0f, 1.00f},
        [PC_FLEET_WAGON] = {PC_SOUND_ENGINE_CAR, 1800.0f, 0.95f},
        [PC_FLEET_SUV] = {PC_SOUND_ENGINE_DIESEL, 1500.0f, 1.05f},
        [PC_FLEET_MINIVAN] = {PC_SOUND_ENGINE_DIESEL, 1500.0f, 1.00f},
        [PC_FLEET_AMBULANCE] = {PC_SOUND_ENGINE_DIESEL, 1500.0f, 0.88f},
        [PC_FLEET_POLICE] = {PC_SOUND_ENGINE_CAR, 1800.0f, 1.05f},
        [PC_FLEET_FIRE_ENGINE] = {PC_SOUND_ENGINE_DIESEL, 1500.0f, 0.80f},
        [PC_FLEET_DELIVERY_D] = {PC_SOUND_ENGINE_CAR, 1800.0f, 1.08f},
    };
    const int slot = PC_LOOP_TRAFFIC_ENGINE + k;
    PC_TRAFFIC_ENGINE *t = &m->traffic[k];
    PC_SOUND_SLOT *out = &m->loops[slot];
    PC_HIT_REF ref = {PC_HIT_TRAFFIC, 0};
    PC_WORLD_VEHICLE v;
    float f, r, damage, gain;

    if (t->vehicle != t->wanted) {
        t->fade -= _PC_STEP_S / FADE_SECONDS;
        if (t->vehicle == 0 || t->fade <= 0.0f) {
            t->fade = 0.0f;
            t->vehicle = t->wanted;
            m->levels[slot].gain = 0.0f;
            if (t->vehicle > 0) {
                start(&t->engine, w, t->vehicle - 1);
            }
        }
    } else {
        t->fade = fminf(t->fade + _PC_STEP_S / FADE_SECONDS, 1.0f);
    }
    ref.index = (int16_t)(t->vehicle - 1);
    if (t->vehicle == 0 || !pc_get_world_vehicle(w, ref, &v)) {
        out->gain = 0.0f;
        return;
    }
    _pc_get_motion(&v, &f, &r);
    damage = v.damage->engine;
    pc_step_engine_sound(&t->engine, f, v.throttle,
                         _pc_get_rear_grip(w, v.shape), damage, false);
    gain = _pc_gain(-9.0f) *
           _pc_mix(0.5f, 1.0f, pc_get_engine_load(&t->engine)) *
           pc_get_engine_misfire(&t->engine) *
           _pc_get_distance_gain(w, v.shape->center);
    _pc_set_loop(m, slot, families[v.kind].sound, gain,
                 _pc_clamp(families[v.kind].trim *
                               pc_get_engine_detune(&t->engine, damage) *
                               t->engine.rpm / families[v.kind].made_at,
                           0.55f, 1.65f),
                 0.0f);
    out->gain *= t->fade;
    _pc_place_loop(m, slot, v.shape->center);
}

void _pc_step_traffic_engines(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    int k;

    if (m->step % CHOOSE_STEPS == 0) {
        choose(m, w);
    }
    for (k = 0; k < PC_TRAFFIC_ENGINES; k++) {
        step_voice(m, w, k);
    }
}
