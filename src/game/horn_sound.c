/*
 * The player's horn, and when the traffic that he keeps waiting uses its own.
 * A rule of the sound alone: it reads the world. docs/plans/audio.md, "Horns".
 */
#include "sound_internal.h"

#define SHORTEST 17      /* steps: 0.14 s, however short the tap */
#define THINK_STEPS 8
#define NEAR 500.0f      /* px from the player */
#define WAITING 360      /* steps standing before the first tap */
#define AHEAD 60.0f      /* px, beyond both half lengths */
#define ASIDE 14.0f
#define SLOW 1.0f        /* m/s */
#define TAP 17           /* steps */
#define TAPS_APART 30    /* 0.25 s */
#define LONG_TAP 72      /* 0.6 s */
#define BETWEEN 360      /* 3 s between two horns of the traffic */

static const int waits[3] = {600, 720, 3600}; /* 5, 6 and 30 s */

void _pc_step_horn(PC_SOUND_MIX *m, const PC_WORLD *w,
                   const PC_CONTROLS *input)
{
    const PC_PLAYER *p = &w->players[0];
    PC_SOUND_SLOT *slot = &m->loops[PC_LOOP_HORN];
    float pitch;
    PC_SOUND sound = pc_get_horn(p->car_damage.kind, &pitch);

    if (pc_is_aboard(p)) {
        sound = PC_SOUND_HORN_BOAT;
        pitch = 1.0f;
    }
    if (input->horn && !m->horn_down) {
        m->horn_hold = SHORTEST;
    }
    m->horn_down = input->horn;
    if (p->sunk) { /* held on, it stays quiet until let go */
        m->horn_hold = 0;
        m->horn_mute = true;
    }
    m->horn_mute = m->horn_mute && input->horn;
    if (!m->horn_mute && (input->horn || m->horn_hold > 0)) {
        slot->starts += !slot->on;
        slot->on = true;
    } else {
        slot->on = false;
    }
    m->horn_hold -= m->horn_hold > 0;
    slot->sample = sound;
    slot->pitch = pitch;
    slot->gain = _pc_gain(-3.0f);
}

/* Whether the player keeps vehicle i waiting. */
static bool is_kept(const PC_WORLD *w, int i)
{
    const PC_PLAYER *player = &w->players[0];
    const PC_TRAFFIC_CAR *car = &w->traffic.cars[i];
    const PC_POLYGON *p = &car->vehicle.collider;
    const float angle = p->angle * 3.14159265f / 180.0f;
    const float dx = player->car.collider.center[0] - p->center[0];
    const float dy = player->car.collider.center[1] - p->center[1];
    const float ahead = dx * cosf(angle) + dy * sinf(angle);
    const float aside = -dx * sinf(angle) + dy * cosf(angle);
    const float reach = (pc_fleet[car->kind].length +
                         pc_fleet[player->car_damage.kind].length) / 2.0f +
                        AHEAD;

    return !_pc_is_above_player(w, player, p->center) &&
           hypotf(dx, dy) <= NEAR && car->state == PC_TRAFFIC_DRIVING &&
           car->still >= WAITING && ahead >= 0.0f && ahead <= reach &&
           fabsf(aside) < ASIDE && pc_get_player_speed(player) < 3.6f * SLOW &&
           (car->route[0] >= w->traffic.map.lane_count ||
            _pc_get_lane_lamp(&w->traffic, car->route[0]) != PC_LAMP_RED);
}

/* Vehicle i starts its next pattern, and says how long until the one after. */
static void honk(PC_SOUND_MIX *m, int i)
{
    PC_HORN_WAIT *wait = &m->waits[i];
    const int stage = wait->stage % 3;

    m->honker = i + 1;
    m->taps = stage == 1 ? 2 : 1;
    m->tap_length = stage == 2 ? LONG_TAP : TAP;
    m->tap_on = m->tap_length;
    m->tap_off = 0;
    m->loops[PC_LOOP_TRAFFIC_HORN].starts++;
    wait->stage = stage + 1;
    wait->steps = (int)((float)waits[stage] *
                        _pc_mix(0.8f, 1.3f, _pc_get_sound_random(&m->random)));
}

static void think(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    int i;

    for (i = 0; i < w->traffic.count; i++) {
        PC_HORN_WAIT *wait = &m->waits[i];

        if (!is_kept(w, i)) {
            *wait = (PC_HORN_WAIT){0, 0};
        } else if (wait->steps <= 0 && m->honker == 0 && m->horn_gap <= 0) {
            honk(m, i);
        }
    }
}

/* The taps of the one that is sounding. */
static void sound(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    PC_SOUND_SLOT *slot = &m->loops[PC_LOOP_TRAFFIC_HORN];
    const int i = m->honker - 1;
    const PC_TRAFFIC_CAR *car;
    float pitch;

    slot->on = false;
    if (m->honker == 0) {
        m->horn_gap -= m->horn_gap > 0;
        return;
    }
    car = &w->traffic.cars[i];
    slot->sample = pc_get_horn(car->kind, &pitch);
    slot->pitch = pitch;
    slot->gain = _pc_gain(-4.0f) *
                 _pc_get_distance_gain(w, car->vehicle.collider.center);
    _pc_place_loop(m, PC_LOOP_TRAFFIC_HORN, car->vehicle.collider.center);
    if (m->tap_on > 0) {
        m->tap_on--;
        slot->on = true;
    } else if (m->taps > 1) {
        if (++m->tap_off >= TAPS_APART) {
            m->taps--;
            m->tap_on = m->tap_length;
            slot->starts++;
        }
    } else {
        m->honker = 0;
        m->horn_gap = BETWEEN;
    }
}

void _pc_step_traffic_horn(PC_SOUND_MIX *m, const PC_WORLD *w)
{
    int i;

    for (i = 0; i < w->traffic.count; i++) {
        m->waits[i].steps -= m->waits[i].steps > 0;
    }
    if (w->players[0].sunk || m->honker > w->traffic.count) {
        m->honker = 0;
    }
    if (m->step % THINK_STEPS == 0) {
        think(m, w);
    }
    sound(m, w);
}
