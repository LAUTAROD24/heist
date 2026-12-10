#include "ui/audio.h"
#include <math.h>
#include <raylib.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static Sound g_sounds[9];
static bool  g_audio_ready = false;

static Sound synth_tone(float freq_start, float freq_end, float duration, float volume, bool noise) {
    const int sample_rate = 22050;
    int sample_count = (int)((float)sample_rate * duration);
    short *data = (short *)malloc((size_t)sample_count * sizeof(short));
    if (!data) return (Sound){0};

    float phase = 0.0f;
    for (int i = 0; i < sample_count; ++i) {
        float t = (float)i / (float)sample_count;
        float freq = freq_start + (freq_end - freq_start) * t;
        phase += (2.0f * (float)M_PI * freq) / (float)sample_rate;

        float env = (1.0f - t);
        if (t < 0.05f) env *= (t / 0.05f);

        float val = sinf(phase);
        if (noise) {
            float rnd = ((float)(rand() % 2000) / 1000.0f) - 1.0f;
            val = 0.45f * val + 0.55f * rnd;
        }
        data[i] = (short)(val * env * volume * 32000.0f);
    }

    Wave wave = {
        .frameCount = (unsigned int)sample_count,
        .sampleRate = (unsigned int)sample_rate,
        .sampleSize = 16,
        .channels   = 1,
        .data       = data
    };
    Sound s = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return s;
}

void ui_audio_init(void) {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;

    g_sounds[SFX_DOOR]     = synth_tone(210.0f, 140.0f, 0.11f, 0.35f, false);
    g_sounds[SFX_DECOY]    = synth_tone(880.0f, 520.0f, 0.16f, 0.40f, false);
    g_sounds[SFX_EMP]      = synth_tone(420.0f, 75.0f,  0.38f, 0.50f, true);
    g_sounds[SFX_TAKEDOWN] = synth_tone(150.0f, 55.0f,  0.18f, 0.55f, true);
    g_sounds[SFX_DRILL]    = synth_tone(130.0f, 240.0f, 0.32f, 0.45f, true);
    g_sounds[SFX_LOOT]     = synth_tone(920.0f, 1380.0f, 0.22f, 0.45f, false);
    g_sounds[SFX_ALARM]    = synth_tone(640.0f, 440.0f, 0.45f, 0.50f, false);
    g_sounds[SFX_VICTORY]  = synth_tone(523.0f, 1046.0f, 0.45f, 0.50f, false);
    g_audio_ready = true;
}

void ui_audio_play_sfx(SfxEvent ev) {
    if (!g_audio_ready || ev <= SFX_NONE || ev > SFX_VICTORY) return;
    PlaySound(g_sounds[ev]);
}

void ui_audio_shutdown(void) {
    if (!g_audio_ready) return;
    for (int i = 1; i <= SFX_VICTORY; ++i) {
        UnloadSound(g_sounds[i]);
    }
    CloseAudioDevice();
    g_audio_ready = false;
}