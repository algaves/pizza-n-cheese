/*
 * What audio.c shares with voice.c: the insides of the audio types. SDL_mixer
 * types are named by their struct tags, so no SDL header is needed here.
 */
#ifndef PC_AUDIO_PRIVATE_H
#define PC_AUDIO_PRIVATE_H

#include "pc/audio.h"

struct PC_AUDIO {
    struct MIX_Mixer *mixer;
};

struct PC_SAMPLE {
    struct MIX_Audio *audio;
};

struct PC_VOICE {
    struct MIX_Track *track;
};

#endif
