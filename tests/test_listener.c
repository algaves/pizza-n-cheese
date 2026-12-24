#include "check.h"
#include "pc/audio.h"

/*
 * The test links SDL (through pc_hardware) but does not see its headers, so
 * the one function it needs is declared here.
 */
bool SDL_SetHint(const char *name, const char *value);

static void check_position(float x, float y, float angle, float ppu,
                           float want_x, float want_z)
{
    const PC_VEC2 listener = {100.0f, 50.0f};
    const PC_VEC2 source = {100.0f + x, 50.0f + y};
    float position[3] = {9.0f, 9.0f, 9.0f};

    pc_get_listener_position(position, source, listener, angle, ppu);
    CLOSE(position[0], want_x, 1e-4);
    CLOSE(position[1], 0.0f, 0.0);
    CLOSE(position[2], want_z, 1e-4);
}

static void test_null_safety(void)
{
    const float position[3] = {1.0f, 0.0f, 0.0f};

    CHECK(pc_load_sample(NULL, "missing.wav") == NULL);
    CHECK(pc_create_tone_sample(NULL, 440, 0.5f) == NULL);
    CHECK(pc_create_voice(NULL) == NULL);
    CHECK(!pc_play_voice(NULL, NULL, true));
    pc_set_audio_muted(NULL, true);
    pc_stop_voice(NULL);
    pc_set_voice_gain(NULL, 0.5f);
    pc_set_voice_position(NULL, position);
    pc_destroy_voice(NULL);
    pc_destroy_sample(NULL);
    pc_destroy_audio(NULL);
}

static void test_playback(void)
{
    const float position[3] = {1.0f, 0.0f, -1.0f};
    PC_AUDIO *audio;
    PC_SAMPLE *tone;
    PC_VOICE *voice;

    SDL_SetHint("SDL_AUDIO_DRIVER", "dummy");
    audio = pc_create_audio();
    tone = pc_create_tone_sample(audio, 440, 0.5f);
    voice = pc_create_voice(audio);
    CHECK(audio != NULL);
    CHECK(tone != NULL);
    CHECK(voice != NULL);

    CHECK(pc_load_sample(audio, "missing.wav") == NULL);
    CHECK(!pc_play_voice(voice, NULL, false));
    CHECK(pc_play_voice(voice, tone, false));
    CHECK(pc_play_voice(voice, tone, true));
    pc_set_voice_gain(voice, 0.5f);
    pc_set_voice_position(voice, position);
    pc_set_audio_muted(audio, true);
    pc_set_audio_muted(audio, false);
    pc_stop_voice(voice);

    pc_destroy_voice(voice);
    pc_destroy_sample(tone);
    pc_destroy_audio(audio);
}

int main(void)
{
    check_position(20.0f, 40.0f, 0.0f, 10.0f, 2.0f, 4.0f);
    check_position(20.0f, 40.0f, 90.0f, 10.0f, -4.0f, 2.0f);
    check_position(20.0f, 40.0f, -90.0f, 10.0f, 4.0f, -2.0f);
    test_null_safety();
    test_playback();

    return report();
}
