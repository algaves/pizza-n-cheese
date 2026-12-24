/* The mixer device and the sounds loaded into it. */
#include <stdio.h>

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include "audio_internal.h"

PC_AUDIO *pc_create_audio(void)
{
    PC_AUDIO *audio;

    if (!MIX_Init()) {
        fprintf(stderr, "No audio: %s\n", SDL_GetError());
        return NULL;
    }

    audio = SDL_malloc(sizeof *audio);
    if (audio != NULL) {
        audio->mixer =
            MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    }
    if (audio == NULL || audio->mixer == NULL) {
        fprintf(stderr, "No audio: %s\n", SDL_GetError());
        SDL_free(audio);
        MIX_Quit();
        return NULL;
    }

    return audio;
}

void pc_destroy_audio(PC_AUDIO *audio)
{
    if (audio == NULL) {
        return;
    }
    MIX_DestroyMixer(audio->mixer);
    SDL_free(audio);
    MIX_Quit();
}

void pc_set_audio_muted(PC_AUDIO *audio, bool muted)
{
    if (audio != NULL) {
        MIX_SetMixerGain(audio->mixer, muted ? 0.0f : 1.0f);
    }
}

/* Takes ownership of the MIX_Audio (NULL allowed: it failed to be made). */
static PC_SAMPLE *wrap_sample(MIX_Audio *loaded, const char *name)
{
    PC_SAMPLE *sample = loaded != NULL ? SDL_malloc(sizeof *sample) : NULL;

    if (sample == NULL) {
        fprintf(stderr, "Cannot load %s: %s\n", name, SDL_GetError());
        MIX_DestroyAudio(loaded);
        return NULL;
    }
    sample->audio = loaded;

    return sample;
}

PC_SAMPLE *pc_load_sample(PC_AUDIO *audio, const char *path)
{
    if (audio == NULL || path == NULL) {
        return NULL;
    }

    return wrap_sample(MIX_LoadAudio(audio->mixer, path, true), path);
}

PC_SAMPLE *pc_create_tone_sample(PC_AUDIO *audio, int hertz, float amplitude)
{
    if (audio == NULL) {
        return NULL;
    }

    return wrap_sample(
        MIX_CreateSineWaveAudio(audio->mixer, hertz, amplitude, -1), "a tone");
}

void pc_destroy_sample(PC_SAMPLE *sample)
{
    if (sample == NULL) {
        return;
    }
    MIX_DestroyAudio(sample->audio);
    SDL_free(sample);
}
