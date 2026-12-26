/*
 * Sounds through SDL_mixer. Every function accepts NULL and then does
 * nothing, so a machine without an audio device needs no special cases.
 */
#ifndef PC_AUDIO_H
#define PC_AUDIO_H

#include <stdbool.h>

#include "pc/types.h"

typedef struct PC_AUDIO PC_AUDIO;
typedef struct PC_SAMPLE PC_SAMPLE; /* a loaded sound */
typedef struct PC_VOICE PC_VOICE;   /* one playing sound at a time */

/*
 * NULL without a usable device. Destroy voices and samples before it, and a
 * sample only after the voices playing it are stopped or destroyed.
 */
PC_AUDIO *pc_create_audio(void);
void pc_destroy_audio(PC_AUDIO *audio);
void pc_set_audio_muted(PC_AUDIO *audio, bool muted);

/* WAV, OGG, MP3 or FLAC; NULL on failure. */
PC_SAMPLE *pc_load_sample(PC_AUDIO *audio, const char *path);
/* An endless sine wave, for when there is no sound file. */
PC_SAMPLE *pc_create_tone_sample(PC_AUDIO *audio, int hertz, float amplitude);
void pc_destroy_sample(PC_SAMPLE *sample);

PC_VOICE *pc_create_voice(PC_AUDIO *audio);
void pc_destroy_voice(PC_VOICE *voice);
/* A loop fades in over 15 ms; a one-shot starts at once. */
bool pc_play_voice(PC_VOICE *voice, PC_SAMPLE *sample, bool loop);
void pc_stop_voice(PC_VOICE *voice); /* fades out over 15 ms */
void pc_set_voice_pitch(PC_VOICE *voice, float ratio); /* 1 is unchanged; clamped to 0.25 to 4 */
bool pc_is_voice_playing(const PC_VOICE *voice);       /* false for NULL */
/*
 * 1 is unchanged. A playing voice reaches it over 5 ms, so that a gain set
 * once a frame does not step; one that pc_play_voice starts has it at once.
 */
void pc_set_voice_gain(PC_VOICE *voice, float gain);
/*
 * Position relative to the listener, right handed: x right, y up, z toward
 * the listener's back. SDL_mixer attenuates with distance. NULL: not placed.
 */
void pc_set_voice_position(PC_VOICE *voice, const float position[3]);

/*
 * The listener-space position of a world pixel, for a listener at world pixel
 * `listener` looking down on a world shown rotated by angle_degrees (the
 * camera's angle): d = source - listener, rotated as by
 * pc_rotate_transform(angle_degrees in radians); then x = d.x /
 * pixels_per_unit, y = 0, z = d.y / pixels_per_unit (screen right is +x,
 * screen down is behind the listener). Pure math.
 */
void pc_get_listener_position(float position[3], const PC_VEC2 source,
                              const PC_VEC2 listener, float angle_degrees,
                              float pixels_per_unit);

#endif
