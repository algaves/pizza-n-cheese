/* One SDL_mixer track per voice. */
#include <stdio.h>

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include "audio_internal.h"

#define FADE_MS 15
#define RAMP_MS 5

/* How a voice that has just started takes its target. */
#define AT_ONCE 1
#define FROM_SILENCE 2 /* a loop: what still sounds of the old one too */

/*
 * The track's own gain stays 1: the gain is applied here, in the mixer's
 * callback. The game thread writes target and start alone, both atomic; the
 * rest is the audio thread's.
 */
struct PC_VOICE {
    MIX_Track *track;
    SDL_AtomicU32 target; /* the bits of a float */
    SDL_AtomicInt start;  /* AT_ONCE, FROM_SILENCE or 0 */
    float gain, aim, step;
    int left; /* frames of the ramp */
};

static Uint32 get_bits(float value)
{
    Uint32 bits;

    SDL_memcpy(&bits, &value, sizeof bits);
    return bits;
}

static void SDLCALL apply_gain(void *userdata, MIX_Track *track,
                               const SDL_AudioSpec *spec, float *pcm,
                               int samples)
{
    PC_VOICE *voice = userdata;
    const int start = SDL_SetAtomicInt(&voice->start, 0);
    const Uint32 bits = SDL_GetAtomicU32(&voice->target);
    const int ramp = spec->freq * RAMP_MS / 1000;
    float target;
    int i = 0, c;

    (void)track;
    SDL_memcpy(&target, &bits, sizeof target);
    if (start != 0) {
        voice->gain = voice->aim = start == FROM_SILENCE ? 0.0f : target;
        voice->left = 0;
    }
    if (target != voice->aim) {
        voice->aim = target;
        voice->left = ramp > 0 ? ramp : 1;
        voice->step = (target - voice->gain) / (float)voice->left;
    }
    for (; i < samples && voice->left > 0; i += spec->channels) {
        voice->gain = --voice->left > 0 ? voice->gain + voice->step
                                        : voice->aim;
        for (c = 0; c < spec->channels; c++) {
            pcm[i + c] *= voice->gain;
        }
    }
    for (; i < samples && voice->gain != 1.0f; i++) {
        pcm[i] *= voice->gain;
    }
}

PC_VOICE *pc_create_voice(PC_AUDIO *audio)
{
    PC_VOICE *voice;

    if (audio == NULL) {
        return NULL;
    }

    voice = SDL_calloc(1, sizeof *voice);
    if (voice != NULL) {
        SDL_SetAtomicU32(&voice->target, get_bits(1.0f));
        voice->gain = voice->aim = 1.0f;
        voice->track = MIX_CreateTrack(audio->mixer);
    }
    if (voice == NULL || voice->track == NULL ||
        !MIX_SetTrackCookedCallback(voice->track, apply_gain, voice)) {
        fprintf(stderr, "Cannot create a voice: %s\n", SDL_GetError());
        if (voice != NULL) {
            MIX_DestroyTrack(voice->track);
        }
        SDL_free(voice);
        return NULL;
    }

    return voice;
}

void pc_destroy_voice(PC_VOICE *voice)
{
    if (voice == NULL) {
        return;
    }
    /* Waits for a callback that is running: none uses the voice after. */
    MIX_SetTrackCookedCallback(voice->track, NULL, NULL);
    MIX_DestroyTrack(voice->track);
    SDL_free(voice);
}

bool pc_play_voice(PC_VOICE *voice, PC_SAMPLE *sample, bool loop)
{
    SDL_PropertiesID options;
    bool playing;

    if (voice == NULL || sample == NULL) {
        return false;
    }

    SDL_SetAtomicInt(&voice->start, loop ? FROM_SILENCE : AT_ONCE);
    options = SDL_CreateProperties();
    playing =
        options != 0 &&
        SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER,
                              loop ? -1 : 0) &&
        SDL_SetNumberProperty(options,
                              MIX_PROP_PLAY_FADE_IN_MILLISECONDS_NUMBER,
                              loop ? FADE_MS : 0) &&
        MIX_SetTrackAudio(voice->track, sample->audio) &&
        MIX_PlayTrack(voice->track, options);
    if (!playing) {
        fprintf(stderr, "Cannot play a sound: %s\n", SDL_GetError());
    }
    SDL_DestroyProperties(options);

    return playing;
}

void pc_stop_voice(PC_VOICE *voice)
{
    if (voice != NULL) {
        const Sint64 frames = MIX_TrackMSToFrames(voice->track, FADE_MS);

        MIX_StopTrack(voice->track, frames > 0 ? frames : 0);
    }
}

void pc_set_voice_pitch(PC_VOICE *voice, float ratio)
{
    if (voice != NULL) {
        MIX_SetTrackFrequencyRatio(voice->track,
                                   SDL_clamp(ratio, 0.25f, 4.0f));
    }
}

bool pc_is_voice_playing(const PC_VOICE *voice)
{
    return voice != NULL && MIX_TrackPlaying(voice->track);
}

void pc_set_voice_gain(PC_VOICE *voice, float gain)
{
    if (voice != NULL) {
        SDL_SetAtomicU32(&voice->target, get_bits(SDL_max(gain, 0.0f)));
    }
}

void pc_set_voice_position(PC_VOICE *voice, const float position[3])
{
    if (voice == NULL) {
        return;
    }
    if (position == NULL) {
        MIX_SetTrack3DPosition(voice->track, NULL);
    } else {
        const MIX_Point3D point = {position[0], position[1], position[2]};

        MIX_SetTrack3DPosition(voice->track, &point);
    }
}
