/*
 * The water along a hull or closing over one, and the sea and the shore.
 * docs/plans/audio.md, "On and in the water".
 */
#include "sound_internal.h"

#define LOOK_STEPS 8
#define SEA_POLE 0.5f /* s: the camera jumps after sinking */
#define NO_BEACH 12.0f

void _pc_step_water_loop(PC_SOUND_MIX *m, const PC_WORLD *w,
                         const PC_TRACKS *t)
{
    const PC_PLAYER *player = &w->players[0];
    const PC_HIT_REF car = {PC_HIT_CAR, 0};
    PC_SOUND sample = m->loops[PC_LOOP_WATER].sample == PC_SOUND_BUBBLES
                          ? PC_SOUND_BUBBLES
                          : PC_SOUND_WAKE;
    float gain = 0.0f, pitch = m->loops[PC_LOOP_WATER].pitch;
    PC_WORLD_VEHICLE v;

    if (pc_is_afloat(player) && t->wheels[0].wet &&
        pc_get_world_vehicle(w, car, &v)) {
        float f, r, speed, turn;

        _pc_get_motion(&v, &f, &r);
        speed = hypotf(f, r);
        turn =
            _pc_clamp((float)player->car.angular_velocity * speed / 6.0f,
                      -1.0f, 1.0f);
        sample = PC_SOUND_WAKE;
        gain = _pc_gain(_pc_mix(-18.0f, -6.0f,
                                _pc_smooth(0.8f, 8.0f, speed))) *
               _pc_smooth(0.3f, 1.5f, speed);
        if (fabsf(v.throttle) > 0.1f) {
            gain = fmaxf(gain, _pc_gain(-22.0f));
        }
        gain *= _pc_gain(2.0f * _pc_smooth(0.35f, 1.0f, fabsf(turn)));
        pitch = _pc_mix(0.85f, 1.2f, _pc_smooth(1.0f, 15.0f, speed));
    } else if (t->sinking[0].count > 0) {
        const float p = pc_get_sink_progress(&t->sinking[0]);

        sample = PC_SOUND_BUBBLES;
        gain = _pc_gain(-9.0f) * _pc_smooth(0.08f, 0.35f, p) *
               (1.0f - _pc_smooth(0.85f, 1.0f, p));
        pitch = _pc_mix(1.05f, 0.85f, p);
    }
    _pc_set_loop(m, PC_LOOP_WATER, sample, gain, pitch, 0.03f);
}

/* How loud the sea and the shore are where the camera looks. */
static void look(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    const PC_PLAYER *p = &w->players[0];
    const float x =
        (p->view.position[0] - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float y =
        (p->view.position[1] - PC_HEIGHT_ORIGIN) / PC_HEIGHT_CELL;
    const float u = x - floorf(x), v = y - floorf(y);
    PC_COAST c[4]; /* clockwise from the north west */
    float s, beach, wall;

    m->shore = m->open = 0.0f;
    m->shore_pitch = 1.0f;
    if (w->heights.drop <= 0.0f) {
        return;
    }
    pc_get_bare_cell(&w->heights, (int)floorf(x), (int)floorf(y), c);
    s = _pc_mix(_pc_mix(c[0].shore, c[1].shore, u),
                _pc_mix(c[3].shore, c[2].shore, u), v);
    beach = _pc_mix(_pc_mix(c[0].beach, c[1].beach, u),
                    _pc_mix(c[3].beach, c[2].beach, u), v);
    wall = beach < NO_BEACH ? -3.0f : 0.0f;
    m->shore_pitch = beach < NO_BEACH ? 0.9f : 1.0f;
    m->shore = _pc_gain(-17.0f + wall) *
               (1.0f - (s > 0.0f ? _pc_smooth(60.0f, 250.0f, s)
                                 : _pc_smooth(60.0f, 220.0f, -s)));
    m->open = _pc_gain(-20.0f) * (1.0f - _pc_smooth(-160.0f, 140.0f, s));
}

static void set_sea(PC_SOUND_MIX *m, int slot, PC_SOUND sample, float gain,
                    float pitch)
{
    PC_SOUND_LEVEL *level = &m->levels[slot];

    level->gain += (gain - level->gain) * _PC_STEP_S / SEA_POLE;
    m->loops[slot].sample = sample;
    m->loops[slot].gain = level->gain;
    m->loops[slot].pitch = pitch;
}

void _pc_step_sea(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    if (m->step % LOOK_STEPS == 1) {
        look(m, w);
    }
    set_sea(m, PC_LOOP_SEA_SHORE, PC_SOUND_SEA_SHORE, m->shore,
            m->shore_pitch);
    set_sea(m, PC_LOOP_SEA_OPEN, PC_SOUND_SEA_OPEN, m->open, 1.0f);
}
