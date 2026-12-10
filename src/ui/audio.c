#include "ui/audio.h"
#include <math.h>
#include <raylib.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#define SAMPLE_RATE 44100
#define STREAM_BUFFER_SAMPLES 1024
#define MAX_VOICES 12
#define TWO_PI 6.28318530718f

typedef struct {
    bool     active;
    SfxEvent type;
    float    timer;
    float    duration;
    float    phase;
    float    phase2;
} SfxVoice;

static AudioStream music_stream = {0};
static int16_t pcm_buffer[STREAM_BUFFER_SAMPLES];
static bool audio_ready = false;

static SfxVoice voices[MAX_VOICES];
static float music_phase_bass = 0.0f;
static float music_phase_arp  = 0.0f;
static float music_phase_pad  = 0.0f;
static float step_accum       = 0.0f;
static int   step_index       = 0;
static float kick_env         = 0.0f;
static float hat_env          = 0.0f;
static float arp_env          = 0.0f;

static int   current_mode     = 0; /* 0: menu/plan, 1: stealth, 2: lockdown */
static float master_gain      = 0.34f;
static uint32_t rng_state     = 0x12345678u;

static float fast_noise(void) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return ((float)((rng_state >> 9) & 0x7FFFFF) / 4194304.0f) - 1.0f;
}

static float midi_to_freq(int midi) {
    return 440.0f * powf(2.0f, ((float)midi - 69.0f) / 12.0f);
}

static float eval_voice(SfxVoice *v, float dt) {
    if (!v->active) return 0.0f;
    v->timer += dt;
    if (v->timer >= v->duration) {
        v->active = false;
        return 0.0f;
    }

    float t = v->timer / v->duration;
    float env = (1.0f - t) * (1.0f - t);
    float out = 0.0f;

    switch (v->type) {
        case SFX_DOOR: {
            float freq = 145.0f - 75.0f * t;
            v->phase += freq * dt;
            float thud = sinf(v->phase * TWO_PI) * env;
            float click = (t < 0.14f) ? fast_noise() * (1.0f - t / 0.14f) * 0.45f : 0.0f;
            out = (thud * 0.7f + click) * 0.55f;
            break;
        }
        case SFX_TAKEDOWN: {
            float freq = 110.0f * expf(-4.5f * t) + 38.0f;
            v->phase += freq * dt;
            float punch = sinf(v->phase * TWO_PI) * expf(-6.0f * t);
            float impact = fast_noise() * expf(-12.0f * t) * 0.5f;
            out = (punch + impact) * 0.75f;
            break;
        }
        case SFX_EMP: {
            float freq = 1480.0f * expf(-3.4f * t) + 95.0f;
            v->phase += freq * dt;
            v->phase2 += (freq * 1.505f) * dt;
            float zap = (sinf(v->phase * TWO_PI) + 0.5f * sinf(v->phase2 * TWO_PI)) * env;
            float static_n = fast_noise() * expf(-5.0f * t) * 0.35f;
            out = (zap * 0.65f + static_n) * 0.65f;
            break;
        }
        case SFX_DRILL: {
            float grind_freq = 135.0f + 45.0f * sinf(t * 48.0f);
            v->phase += grind_freq * dt;
            float saw = 2.0f * (v->phase - floorf(v->phase + 0.5f));
            float sparks = fast_noise() * 0.45f;
            out = (saw * 0.6f + sparks) * env * 0.52f;
            break;
        }
        case SFX_DECOY: {
            float pulse = (fmodf(t * 6.0f, 1.0f) < 0.45f) ? 1.0f : 0.1f;
            float freq = 920.0f + 180.0f * sinf(t * 36.0f);
            v->phase += freq * dt;
            out = sinf(v->phase * TWO_PI) * pulse * env * 0.48f;
            break;
        }
        case SFX_LOOT: {
            float freq = (t < 0.42f) ? 1046.5f : 1567.98f;
            v->phase += freq * dt;
            v->phase2 += (freq * 2.0f) * dt;
            float chime = sinf(v->phase * TWO_PI) * 0.75f + sinf(v->phase2 * TWO_PI) * 0.25f;
            out = chime * env * 0.55f;
            break;
        }
        case SFX_ALARM: {
            float siren = 660.0f + 240.0f * sinf(t * TWO_PI * 3.0f);
            v->phase += siren * dt;
            float sq = (sinf(v->phase * TWO_PI) >= 0.0f) ? 0.6f : -0.6f;
            out = sq * (1.0f - t * 0.4f) * 0.52f;
            break;
        }
        case SFX_VICTORY: {
            int notes[4] = {60, 64, 67, 72};
            int idx = (int)(t * 4.0f);
            if (idx > 3) idx = 3;
            float freq = midi_to_freq(notes[idx]);
            v->phase += freq * dt;
            v->phase2 += (freq * 0.5f) * dt;
            out = (sinf(v->phase * TWO_PI) * 0.7f + sinf(v->phase2 * TWO_PI) * 0.4f) * env * 0.65f;
            break;
        }
        default:
            break;
    }
    return out;
}

static void render_audio_samples(int16_t *dst, int sample_count) {
    const float dt = 1.0f / (float)SAMPLE_RATE;

    /* Escala menor de Mi (E2, G2, A2, B2, D3, E3, G3, B3) */
    static const int stealth_bass[16] = {40, 40, 43, 40, 45, 45, 43, 47, 40, 40, 43, 40, 47, 45, 43, 38};
    static const int stealth_arp[16]  = {64, 67, 71, 67, 64, 69, 71, 74, 64, 67, 71, 76, 74, 71, 67, 62};
    static const int loud_bass[16]    = {40, 52, 40, 52, 43, 55, 45, 57, 40, 52, 40, 52, 47, 59, 45, 57};
    static const int loud_arp[16]     = {76, 71, 67, 76, 79, 76, 71, 79, 81, 79, 76, 71, 83, 79, 76, 74};

    float bpm = (current_mode == 2) ? 138.0f : ((current_mode == 1) ? 96.0f : 84.0f);
    float sixteenth_sec = 60.0f / (bpm * 4.0f);

    for (int i = 0; i < sample_count; ++i) {
        step_accum += dt;
        if (step_accum >= sixteenth_sec) {
            step_accum -= sixteenth_sec;
            step_index = (step_index + 1) & 15;

            if (current_mode == 2) {
                if ((step_index % 4) == 0) kick_env = 1.0f;
                if ((step_index % 2) == 1) hat_env = 0.65f;
                arp_env = 0.85f;
            } else if (current_mode == 1) {
                if (step_index == 0 || step_index == 10) kick_env = 0.65f;
                if ((step_index % 4) == 2) hat_env = 0.32f;
                if ((step_index % 2) == 0) arp_env = 0.45f;
            } else {
                if (step_index == 0 || step_index == 8) kick_env = 0.45f;
                if ((step_index % 4) == 0) arp_env = 0.40f;
            }
        }

        int bass_midi = (current_mode == 2) ? loud_bass[step_index] : stealth_bass[step_index];
        int arp_midi  = (current_mode == 2) ? loud_arp[step_index]  : stealth_arp[step_index];

        float bass_freq = midi_to_freq(bass_midi);
        float arp_freq  = midi_to_freq(arp_midi);
        float pad_freq  = midi_to_freq(52); /* E3 drone */

        music_phase_bass += bass_freq * dt;
        if (music_phase_bass >= 1.0f) music_phase_bass -= 1.0f;

        music_phase_arp += arp_freq * dt;
        if (music_phase_arp >= 1.0f) music_phase_arp -= 1.0f;

        music_phase_pad += pad_freq * dt;
        if (music_phase_pad >= 1.0f) music_phase_pad -= 1.0f;

        /* Bajo calido (seno + armonico suave) */
        float bass_wave = sinf(music_phase_bass * TWO_PI) * 0.75f +
                          sinf(music_phase_bass * TWO_PI * 2.0f) * 0.20f;
        float bass_level = (current_mode == 2) ? 0.34f : 0.24f;

        /* Arpegio tactico */
        float tri = 1.0f - 4.0f * fabsf(roundf(music_phase_arp - 0.25f) - (music_phase_arp - 0.25f));
        float arp_wave = tri * arp_env * ((current_mode == 2) ? 0.20f : 0.13f);

        /* Pad ambiental oscuro */
        float pad_wave = sinf(music_phase_pad * TWO_PI) * 0.08f;

        /* Bombo y hi-hat */
        float kick_freq = 44.0f + 115.0f * kick_env * kick_env;
        float kick_wave = sinf(kick_freq * step_accum * TWO_PI) * kick_env * 0.42f;
        float hat_wave  = fast_noise() * hat_env * 0.16f;

        kick_env *= expf(-16.0f * dt);
        hat_env  *= expf(-38.0f * dt);
        arp_env  *= expf(-9.5f * dt);

        float music_mix = bass_wave * bass_level + arp_wave + pad_wave + kick_wave + hat_wave;

        float sfx_mix = 0.0f;
        for (int v = 0; v < MAX_VOICES; ++v) {
            if (voices[v].active) {
                sfx_mix += eval_voice(&voices[v], dt);
            }
        }

        float total = (music_mix * master_gain) + (sfx_mix * 0.72f);
        /* Soft clipper tanh para evitar distorsion */
        total = tanhf(total);

        dst[i] = (int16_t)(total * 32000.0f);
    }
}

void ui_audio_init(void) {
    if (audio_ready) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;

    SetAudioStreamBufferSizeDefault(STREAM_BUFFER_SAMPLES);
    music_stream = LoadAudioStream(SAMPLE_RATE, 16, 1);
    if (music_stream.buffer != NULL) {
        PlayAudioStream(music_stream);
        audio_ready = true;
    }
}

void ui_audio_update(const WorldState *world, float dt) {
    (void)dt;
    if (!audio_ready) return;

    if (world != NULL) {
        if (world->mode == SIM_RUNNING || world->mode == SIM_REPLAY) {
            current_mode = (world->heat == HEAT_LOCKDOWN) ? 2 : 1;
        } else {
            current_mode = 0;
        }
    }

    while (IsAudioStreamProcessed(music_stream)) {
        render_audio_samples(pcm_buffer, STREAM_BUFFER_SAMPLES);
        UpdateAudioStream(music_stream, pcm_buffer, STREAM_BUFFER_SAMPLES);
    }
}

void ui_audio_play_sfx(SfxEvent ev) {
    if (!audio_ready || ev == SFX_NONE) return;

    float dur = 0.25f;
    switch (ev) {
        case SFX_DOOR:     dur = 0.22f; break;
        case SFX_TAKEDOWN: dur = 0.34f; break;
        case SFX_EMP:      dur = 0.55f; break;
        case SFX_DRILL:    dur = 0.48f; break;
        case SFX_DECOY:    dur = 0.65f; break;
        case SFX_LOOT:     dur = 0.38f; break;
        case SFX_ALARM:    dur = 0.90f; break;
        case SFX_VICTORY:  dur = 1.15f; break;
        default:           dur = 0.25f; break;
    }

    int slot = 0;
    for (int i = 0; i < MAX_VOICES; ++i) {
        if (!voices[i].active) {
            slot = i;
            break;
        }
    }

    voices[slot] = (SfxVoice){
        .active   = true,
        .type     = ev,
        .timer    = 0.0f,
        .duration = dur,
        .phase    = 0.0f,
        .phase2   = 0.0f
    };
}

void ui_audio_shutdown(void) {
    if (!audio_ready) return;
    StopAudioStream(music_stream);
    UnloadAudioStream(music_stream);
    CloseAudioDevice();
    audio_ready = false;
}