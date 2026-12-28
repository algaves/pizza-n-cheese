/*
 * The sound's devices: loads the samples and the voices, and sends the mix to
 * them once a frame.
 */
#include <math.h>
#include <stdio.h>

#include "pc/system.h"

#include "drive_scene_internal.h"

#define EAR 80.0f    /* px a unit of the listener's space */
#define DEPTH -4.0f  /* units: under it, the pan does not jump */
#define BOULDER_GAIN 0.4f

/* What each loop voice plays when it starts, silent. */
static int get_first_sample(int slot)
{
    if (slot < PC_LOOP_RATTLE) {
        return PC_SOUND_ENGINE_IDLE + slot - PC_LOOP_ENGINE;
    }
    switch (slot) {
    case PC_LOOP_RATTLE:
        return PC_SOUND_ENGINE_RATTLE;
    case PC_LOOP_ROLL:
        return PC_SOUND_TYRE_ROLL;
    case PC_LOOP_SLIP:
    case PC_LOOP_TRAFFIC_TYRES:
        return PC_SOUND_TYRE_SQUEAL;
    case PC_LOOP_SCRAPE:
        return PC_SOUND_SCRAPE;
    case PC_LOOP_WATER:
        return PC_SOUND_WAKE;
    case PC_LOOP_SEA_SHORE:
        return PC_SOUND_SEA_SHORE;
    case PC_LOOP_SEA_OPEN:
        return PC_SOUND_SEA_OPEN;
    case PC_LOOP_HORN:
    case PC_LOOP_TRAFFIC_HORN:
    case PC_LOOP_SIREN:
    case PC_LOOP_SIREN + 1:
        return -1; /* they start and stop */
    default:
        return PC_SOUND_ENGINE_CAR;
    }
}

void _pc_start_sound(PC_DRIVE_SCENE *scene)
{
    PC_SOUND_DEVICE *d = &scene->speakers;
    int i;

    for (i = 0; i < PC_SOUND_LOOPS; i++) {
        const int sample = get_first_sample(i);

        d->playing[i] = sample;
        d->starts[i] = scene->sound.loops[i].starts;
        d->sounding[i] = false;
        if (sample >= 0) {
            pc_set_voice_gain(d->loops[i], 0.0f);
            pc_play_voice(d->loops[i], d->samples[sample], true);
        }
    }
}

void _pc_load_sound(PC_DRIVE_SCENE *scene, PC_AUDIO *audio)
{
    PC_SOUND_DEVICE *d = &scene->speakers;
    char path[1024], name[64];
    int i;

    for (i = 0; audio != NULL && i < PC_SOUNDS; i++) {
        snprintf(name, sizeof(name), "sounds/%s.ogg",
                 pc_get_sound_name((PC_SOUND)i));
        if (pc_get_asset_path(path, sizeof(path), name)) {
            d->samples[i] = pc_load_sample(audio, path);
        }
    }
    for (i = 0; i < PC_SOUND_LOOPS; i++) {
        d->loops[i] = pc_create_voice(audio);
    }
    for (i = 0; i < PC_SHOT_VOICES; i++) {
        d->shots[i] = pc_create_voice(audio);
    }
    _pc_start_sound(scene);
}

void _pc_stop_sound(PC_DRIVE_SCENE *scene)
{
    int i;

    for (i = 0; i < PC_SOUND_LOOPS; i++) {
        pc_stop_voice(scene->speakers.loops[i]);
    }
    for (i = 0; i < PC_SHOT_VOICES; i++) {
        pc_stop_voice(scene->speakers.shots[i]);
    }
}

void _pc_unload_sound(PC_DRIVE_SCENE *scene)
{
    PC_SOUND_DEVICE *d = &scene->speakers;
    int i;

    for (i = 0; i < PC_SOUND_LOOPS; i++) {
        pc_destroy_voice(d->loops[i]);
        d->loops[i] = NULL;
    }
    for (i = 0; i < PC_SHOT_VOICES; i++) {
        pc_destroy_voice(d->shots[i]);
        d->shots[i] = NULL;
    }
    for (i = 0; i < PC_SOUNDS; i++) {
        pc_destroy_sample(d->samples[i]);
        d->samples[i] = NULL;
    }
}

/*
 * The mixer pans by the angle around the listener and ignores height: the
 * place gives the side alone, and the mix's gain the distance.
 */
static void place(PC_VOICE *voice, const PC_DRIVE_SCENE *scene, bool placed,
                  const PC_VEC2 at)
{
    const PC_CAMERA *view = &scene->world.players[0].view;
    float p[3], length;

    if (!placed) {
        pc_set_voice_position(voice, NULL);
        return;
    }
    pc_get_listener_position(p, at, view->position, view->angle, EAR);
    length = hypotf(p[0], DEPTH);
    p[0] /= length;
    p[1] = 0.0f;
    p[2] = DEPTH / length;
    pc_set_voice_position(voice, p);
}

/* The gains of engines and of all else, silent while a window is open. */
static void get_volumes(const PC_DRIVE_SCENE *scene, float *engines,
                        float *effects)
{
    const PC_MENU *menu = &scene->menu;
    const float master = _pc_is_window_open(scene)
                             ? 0.0f
                             : (10 - menu->quieter[0]) / 10.0f;

    *engines = master * (10 - menu->quieter[1]) / 10.0f;
    *effects = master * (10 - menu->quieter[2]) / 10.0f;
}

static bool is_engine_loop(int i)
{
    return i < PC_LOOP_ROLL ||
           (i >= PC_LOOP_TRAFFIC_ENGINE && i < PC_LOOP_TRAFFIC_TYRES);
}

void _pc_send_sound(PC_DRIVE_SCENE *scene)
{
    float engines, effects;
    PC_SOUND_DEVICE *d = &scene->speakers;
    PC_SOUND_MIX *m = &scene->sound;
    int i;

    get_volumes(scene, &engines, &effects);
    pc_set_voice_gain(scene->boulder_voice, BOULDER_GAIN * effects);
    for (i = 0; _pc_is_window_open(scene) && i < PC_SHOT_VOICES; i++) {
        pc_set_voice_gain(d->shots[i], 0.0f); /* those already playing */
    }
    for (i = 0; i < PC_SOUND_LOOPS; i++) {
        const PC_SOUND_SLOT *slot = &m->loops[i];
        PC_VOICE *voice = d->loops[i];
        const bool horn =
            i == PC_LOOP_HORN || i == PC_LOOP_TRAFFIC_HORN ||
            (i >= PC_LOOP_SIREN && slot->sample == PC_SOUND_HORN_FIRE);
        bool start;

        if (slot->sample < 0) {
            continue;
        }
        /* A missing file is silent: not the voice's last sound. */
        pc_set_voice_gain(voice, d->samples[slot->sample] != NULL
                                     ? slot->gain * (is_engine_loop(i)
                                                         ? engines
                                                         : effects)
                                     : 0.0f);
        pc_set_voice_pitch(voice, slot->pitch);
        place(voice, scene, slot->placed, slot->at);
        start = horn ? slot->starts != d->starts[i]
                     : slot->sample != d->playing[i];
        if (start) {
            pc_play_voice(voice, d->samples[slot->sample], true);
            d->playing[i] = slot->sample;
            d->starts[i] = slot->starts;
            d->sounding[i] = true;
        }
        /* Once: told again, it would fade out from the start again. */
        if (horn && !slot->on && d->sounding[i]) {
            pc_stop_voice(voice);
            d->sounding[i] = false;
            d->playing[i] = -1; /* a siren on the same voice starts again */
        }
    }
    for (i = 0; i < m->shot_count; i++) {
        const PC_SOUND_SHOT *shot = &m->shots[i];
        PC_VOICE *voice = d->shots[shot->voice];

        if (d->samples[shot->sample] == NULL ||
            _pc_is_window_open(scene)) {
            continue;
        }
        pc_set_voice_gain(voice,
                          shot->gain * (shot->sample >= PC_SOUND_ENGINE_START &&
                                                shot->sample < PC_SOUND_DOOR_OPEN
                                            ? engines
                                            : effects));
        pc_set_voice_pitch(voice, shot->pitch);
        place(voice, scene, shot->placed, shot->at);
        pc_play_voice(voice, d->samples[shot->sample], false);
    }
    m->shot_count = 0;
}
