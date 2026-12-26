/* One SDL_mixer track per voice. */
#include <stdio.h>

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include "audio_internal.h"

#define FADE_MS 15

PC_VOICE *pc_create_voice(PC_AUDIO *audio)
{
    PC_VOICE *voice;

    if (audio == NULL) {
        return NULL;
    }

    voice = SDL_malloc(sizeof *voice);
    if (voice != NULL) {
        voice->track = MIX_CreateTrack(audio->mixer);
    }
    if (voice == NULL || voice->track == NULL) {
        fprintf(stderr, "Cannot create a voice: %s\n", SDL_GetError());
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
        MIX_SetTrackGain(voice->track, gain);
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
