/*
 * The engine that is only heard: the world has no engine speed nor gear.
 * docs/plans/audio.md, "Virtual engine".
 */
#include "sound_internal.h"

#define IDLE_RPM 850.0f
#define WEAK_IDLE_RPM 700.0f /* of a dead one */
#define TOP_RPM 5400.0f
#define RISE 6000.0f         /* rpm a second */
#define FALL 3500.0f
#define SHIFT_FALL 9000.0f   /* while the gear changes */
#define SHIFT_SECONDS 0.35f
#define HUSH_SECONDS 0.12f   /* of the load, at the start of a change */
#define ROUGH_SECONDS 0.05f  /* a misfire */
#define REVERSE_RATIO 480.0f /* rpm per m/s */
#define SPUN 3.0f            /* m/s: faster back with no reverse, idle */

static const float ratio[5] = {0.0f, 480.0f, 270.0f, 180.0f, 125.0f};

static float get_weakness(float damage)
{
    return _pc_smooth(PC_WEAK_ENGINE_FROM, 1.0f, damage);
}

void pc_init_engine_sound(PC_ENGINE_SOUND *e, uint32_t seed)
{
    *e = (PC_ENGINE_SOUND){IDLE_RPM, 0.0f, IDLE_RPM, 0.0f, 0.0f, 1, seed};
}

/* Moving backwards fast without asking for it, as in a spin. */
static bool is_spun(float f, float throttle)
{
    return f < -SPUN && throttle >= 0.0f;
}

static void choose_gear(PC_ENGINE_SOUND *e, float f, float throttle)
{
    const float speed = fabsf(f);
    const int gear = e->gear;

    if (is_spun(f, throttle)) {
        return; /* the gear it had */
    }
    if (gear > 0 && (f < -0.3f || (speed < 0.3f && throttle < 0.0f))) {
        e->gear = -1;
    } else if (gear < 0 && f > -0.3f && throttle >= 0.0f) {
        e->gear = 1;
    } else if (e->shift <= 0.0f && gear > 0) {
        if (gear < 4 && e->rpm > _pc_mix(3000.0f, 4500.0f, e->load)) {
            e->gear++;
        } else if (gear > 1 && ratio[gear] * speed <
                                   _pc_mix(1300.0f, 2200.0f, e->load)) {
            e->gear--;
        }
    }
    if (e->gear != gear) {
        e->shift = SHIFT_SECONDS;
    }
}

void pc_step_engine_sound(PC_ENGINE_SOUND *e, float f, float throttle,
                          float grip, float damage, bool airborne)
{
    const float dt = _PC_STEP_S, speed = fabsf(f);
    const float weak = get_weakness(damage);
    const float idle = _pc_mix(IDLE_RPM, WEAK_IDLE_RPM, weak);
    const bool braking = throttle * f < 0.0f && speed > 0.5f;
    const float want = braking ? 0.0f : fabsf(throttle);

    e->load += (want - e->load) * dt / (want > e->load ? 0.06f : 0.12f);
    e->shift = fmaxf(e->shift - dt, 0.0f);
    e->rough = fmaxf(e->rough - dt, 0.0f);
    if (_pc_get_sound_random(&e->random) < 5.0f * weak * dt) {
        e->rough = ROUGH_SECONDS;
    }
    if (!airborne) {
        const float k = e->gear < 0 ? REVERSE_RATIO : ratio[e->gear];
        const bool low = e->gear == 1 || e->gear == -1;
        const float spin =
            low && fabsf(throttle) > 0.3f && !braking
                ? 4.0f * fabsf(throttle) / grip *
                      _pc_clamp(1.0f - speed / 5.0f, 0.0f, 1.0f)
                : 0.0f;
        const float launch = low ? _pc_mix(idle, 2400.0f, e->load) : idle;

        e->target = is_spun(f, throttle)
                        ? idle
                        : _pc_clamp(fmaxf(k * (speed + spin), launch), idle,
                                    TOP_RPM);
    }
    e->rpm += _pc_clamp(e->target - e->rpm,
                        -(e->shift > 0.0f ? SHIFT_FALL : FALL) * dt,
                        RISE * dt);
    choose_gear(e, f, throttle);
}

float pc_get_engine_load(const PC_ENGINE_SOUND *e)
{
    return e->shift > SHIFT_SECONDS - HUSH_SECONDS ? 0.3f * e->load : e->load;
}

void pc_get_engine_gains(const PC_ENGINE_SOUND *e, float gains[PC_VAN_LOOPS])
{
    const float rpm = e->rpm, load = pc_get_engine_load(e);
    const float on = _pc_mix(0.40f, 1.0f, load);
    const float x1 = _pc_smooth(950.0f, 1150.0f, rpm);
    const float x2 = _pc_smooth(1400.0f, 1650.0f, rpm);
    const float x3 = _pc_smooth(2050.0f, 2450.0f, rpm);
    const float x4 = _pc_smooth(2950.0f, 3550.0f, rpm);
    const float split = _pc_smooth(2350.0f, 2850.0f, rpm);
    const float off = 0.63f * (1.0f - _pc_smooth(0.05f, 0.3f, load)) *
                      _pc_smooth(1500.0f, 1900.0f, rpm);

    gains[0] = 0.71f * sqrtf(1.0f - x1);
    gains[1] = on * sqrtf(x1 * (1.0f - x2));
    gains[2] = on * sqrtf(x1 * x2 * (1.0f - x3));
    gains[3] = on * sqrtf(x1 * x2 * x3 * (1.0f - x4));
    gains[4] = on * sqrtf(x1 * x2 * x3 * x4);
    gains[5] = off * sqrtf(1.0f - split);
    gains[6] = off * sqrtf(split);
}

float pc_get_engine_detune(const PC_ENGINE_SOUND *e, float damage)
{
    return (1.0f - 0.05f * get_weakness(damage)) *
           (e->rough > 0.0f ? 0.96f : 1.0f);
}

float pc_get_engine_misfire(const PC_ENGINE_SOUND *e)
{
    return e->rough > 0.0f ? 0.45f : 1.0f;
}

void _pc_step_player_engine(PC_SOUND_MIX *m, const PC_WORLD *w, float quiet)
{
    const PC_PLAYER *p = &w->players[0];
    static const float made_at[PC_VAN_LOOPS] = {850.0f,  1250.0f, 1850.0f,
                                                2700.0f, 3900.0f, 1900.0f,
                                                3600.0f};
    static const float trims[PC_FLEET_KINDS] = {
        [PC_FLEET_DELIVERY_A] = 1.00f, [PC_FLEET_DELIVERY_B] = 0.94f,
        [PC_FLEET_DELIVERY_C] = 1.06f, [PC_FLEET_HATCHBACK] = 1.10f,
        [PC_FLEET_FAMILIAR] = 1.00f,   [PC_FLEET_WAGON] = 0.95f,
        [PC_FLEET_SUV] = 1.05f,        [PC_FLEET_MINIVAN] = 1.00f,
        [PC_FLEET_AMBULANCE] = 0.88f,  [PC_FLEET_POLICE] = 1.05f,
        [PC_FLEET_FIRE_ENGINE] = 0.80f, [PC_FLEET_DELIVERY_D] = 1.10f};
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    /* A boat's is another: sound, and lower. */
    const float damage =
        pc_is_aboard(p) ? 0.0f : p->car_damage.engine;
    PC_ENGINE_SOUND *e = &m->engine;
    PC_WORLD_VEHICLE v;
    float gains[PC_VAN_LOOPS], f, r, detune, level, rattle;
    int i;

    if (!pc_get_world_vehicle(w, car, &v)) {
        return;
    }
    if (pc_is_on_foot(p)) { /* it is off: no revs, the loops soon silent */
        e->rpm = e->target = e->load = 0.0f;
        /* The seven and the rattle, which follows them. */
        for (i = PC_LOOP_ENGINE; i <= PC_LOOP_RATTLE; i++) {
            const int sample = i == PC_LOOP_RATTLE ? PC_SOUND_ENGINE_RATTLE
                                                   : PC_SOUND_ENGINE_IDLE + i;

            /* No one-pole: the gain it has is the one it is given. */
            m->levels[i].gain = _pc_get_stop_gain(m, m->levels[i].gain);
            _pc_set_loop(m, i, sample, m->levels[i].gain, m->loops[i].pitch,
                         0.0f);
        }
        return;
    }
    _pc_get_motion(&v, &f, &r);
    pc_step_engine_sound(e, f, v.throttle, _pc_get_rear_grip(w, v.shape),
                         damage, _pc_is_airborne(w, p));
    level = quiet * _pc_get_start_gain(m, w, e);
    pc_get_engine_gains(e, gains);
    detune = pc_get_engine_detune(e, damage) * trims[v.kind] *
             (pc_is_aboard(p) ? 0.8f : 1.0f);
    level *= pc_get_engine_misfire(e);
    for (i = 0; i < PC_VAN_LOOPS; i++) {
        _pc_set_loop(m, PC_LOOP_ENGINE + i, PC_SOUND_ENGINE_IDLE + i,
                     gains[i] * _pc_gain(-6.0f) * level,
                     detune * e->rpm / made_at[i], 0.0f);
    }
    rattle = _pc_gain(-8.0f) *
             _pc_smooth(PC_THIN_SMOKE_FROM, 1.0f, damage) *
             _pc_mix(0.5f, 1.0f, pc_get_engine_load(e));
    _pc_set_loop(m, PC_LOOP_RATTLE, PC_SOUND_ENGINE_RATTLE, rattle * level,
                 _pc_mix(0.9f, 1.2f, e->rpm / TOP_RPM), 0.0f);
}
