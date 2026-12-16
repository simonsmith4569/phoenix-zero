#include "audio.h"
#include "platform.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    float freq;     /* Hz (0 = rest) */
    float duration; /* seconds */
} Note;

/*
 * Excerpt from "Romance de Amor" (Spanish Romance) — E minor
 * Iconic 1980 Phoenix Arcade opening melody (Matsushita MN6221AA chip)
 */
static const Note SONG_ROMANCE[] = {
    {493.88f, 0.16f}, /* B4 */
    {493.88f, 0.16f}, /* B4 */
    {493.88f, 0.16f}, /* B4 */
    {493.88f, 0.16f}, /* B4 */
    {440.00f, 0.16f}, /* A4 */
    {392.00f, 0.16f}, /* G4 */
    {392.00f, 0.16f}, /* G4 */
    {369.99f, 0.16f}, /* F#4 */
    {329.63f, 0.16f}, /* E4 */
    {329.63f, 0.16f}, /* E4 */
    {392.00f, 0.16f}, /* G4 */
    {493.88f, 0.16f}, /* B4 */
    {659.25f, 0.16f}, /* E5 */
    {659.25f, 0.16f}, /* E5 */
    {659.25f, 0.16f}, /* E5 */
    {659.25f, 0.16f}, /* E5 */
    {587.33f, 0.16f}, /* D5 */
    {523.25f, 0.16f}, /* C5 */
    {493.88f, 0.28f}, /* B4 */
    {440.00f, 0.28f}, /* A4 */
    {392.00f, 0.38f}, /* G4 */
    {0.0f,    0.0f}   /* end */
};

/*
 * Excerpt from Beethoven's "Fur Elise"
 * Iconic 1980 Phoenix Arcade stage/loop-clear fanfare (MN6221AA chip)
 */
static const Note SONG_FUR_ELISE[] = {
    {659.25f, 0.13f}, /* E5 */
    {622.25f, 0.13f}, /* D#5 */
    {659.25f, 0.13f}, /* E5 */
    {622.25f, 0.13f}, /* D#5 */
    {659.25f, 0.13f}, /* E5 */
    {493.88f, 0.13f}, /* B4 */
    {587.33f, 0.13f}, /* D5 */
    {523.25f, 0.13f}, /* C5 */
    {440.00f, 0.26f}, /* A4 */
    {0.0f,    0.08f},
    {261.63f, 0.13f}, /* C4 */
    {329.63f, 0.13f}, /* E4 */
    {440.00f, 0.13f}, /* A4 */
    {493.88f, 0.26f}, /* B4 */
    {0.0f,    0.08f},
    {329.63f, 0.13f}, /* E4 */
    {415.30f, 0.13f}, /* G#4 */
    {493.88f, 0.13f}, /* B4 */
    {523.25f, 0.34f}, /* C5 */
    {0.0f,    0.0f}   /* end */
};

static inline float xorshift_noise(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0) x = 0x12345678u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return ((float)(int32_t)x) * (1.0f / 2147483648.0f);
}

void audio_init(AudioEngine *ae) {
    memset(ae, 0, sizeof(*ae));
    for (int i = 0; i < MAX_SFX_VOICES; i++) {
        ae->voices[i].rng = 0x9E3779B9u * (uint32_t)(i + 1);
    }
}

void audio_play_sfx(AudioEngine *ae, SfxId id) {
    if (!ae || id == SFX_NONE) return;

    float dur = 0.12f;
    switch (id) {
        case SFX_LASER:              dur = 0.11f; break;
        case SFX_BIRD_KILL:          dur = 0.22f; break;
        case SFX_WING_CLIP:          dur = 0.09f; break;
        case SFX_EGG_HATCH:          dur = 0.16f; break;
        case SFX_DIVE_SQUAWK:        dur = 0.28f; break;
        case SFX_PLAYER_DIE:         dur = 0.72f; break;
        case SFX_MOTHERSHIP_HIT:     dur = 0.09f; break;
        case SFX_MOTHERSHIP_EXPLODE: dur = 1.60f; break;
        case SFX_EXTRA_LIFE:         dur = 0.48f; break;
        default: break;
    }

    int slot = -1;
    float oldest = -1.0f;
    for (int i = 0; i < MAX_SFX_VOICES; i++) {
        if (ae->voices[i].id == SFX_NONE) {
            slot = i;
            break;
        }
        if (ae->voices[i].time > oldest) {
            oldest = ae->voices[i].time;
            slot = i;
        }
    }
    if (slot < 0) slot = 0;

    ae->voices[slot].id = id;
    ae->voices[slot].time = 0.0f;
    ae->voices[slot].duration = dur;
    ae->voices[slot].phase = 0.0f;
}

void audio_play_music(AudioEngine *ae, MusicId id) {
    if (!ae) return;
    ae->music_id = id;
    ae->music_note_idx = 0;
    ae->music_note_time = 0.0f;
    ae->music_phase = 0.0f;
}

void audio_stop_music(AudioEngine *ae) {
    if (!ae) return;
    ae->music_id = MUSIC_NONE;
}

void audio_set_shield_hum(AudioEngine *ae, bool active) {
    if (ae) ae->shield_hum_active = active;
}

void audio_set_mothership_drone(AudioEngine *ae, bool active) {
    if (ae) ae->mothership_drone_active = active;
}

void audio_toggle_mute(AudioEngine *ae) {
    if (ae) ae->muted = !ae->muted;
}

static float synth_voice(SfxVoice *v, float dt) {
    if (v->id == SFX_NONE) return 0.0f;
    float t = v->time;
    float u = t / v->duration;
    if (u >= 1.0f) {
        v->id = SFX_NONE;
        return 0.0f;
    }

    float out = 0.0f;
    float env = 1.0f - u;

    switch (v->id) {
        case SFX_LASER: {
            float freq = 1480.0f * expf(-2.6f * u) + 180.0f;
            v->phase += freq * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.35f) ? 1.0f : -1.0f;
            out = sq * env * 0.28f;
            break;
        }
        case SFX_BIRD_KILL: {
            float freq = 520.0f * (1.0f - 0.78f * u);
            v->phase += freq * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.5f) ? 1.0f : -1.0f;
            float nz = xorshift_noise(&v->rng);
            out = (sq * 0.45f + nz * 0.55f) * env * env * 0.40f;
            break;
        }
        case SFX_WING_CLIP: {
            float freq = 960.0f + 420.0f * (1.0f - u);
            v->phase += freq * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.25f) ? 1.0f : -1.0f;
            float nz = xorshift_noise(&v->rng);
            out = (sq * 0.7f + nz * 0.3f) * env * 0.28f;
            break;
        }
        case SFX_EGG_HATCH: {
            float freq = 340.0f + 680.0f * u + 120.0f * sinf(t * 95.0f);
            v->phase += freq * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.5f) ? 1.0f : -1.0f;
            out = sq * (1.0f - u * 0.6f) * 0.22f;
            break;
        }
        case SFX_DIVE_SQUAWK: {
            /* Signature eerie 1980 Phoenix alien bird squawk */
            float mod = sinf(t * 75.0f) * 260.0f;
            float freq = 980.0f - 480.0f * u + mod;
            v->phase += freq * dt;
            float tri = 1.0f - 4.0f * fabsf(fmodf(v->phase, 1.0f) - 0.5f);
            float sq = (fmodf(v->phase, 1.0f) < 0.4f) ? 1.0f : -1.0f;
            out = (tri * 0.6f + sq * 0.4f) * sinf(u * (float)M_PI) * 0.24f;
            break;
        }
        case SFX_PLAYER_DIE: {
            float freq = 220.0f * expf(-2.0f * u) + 45.0f;
            v->phase += freq * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.5f) ? 1.0f : -1.0f;
            float nz = xorshift_noise(&v->rng);
            float pulse = 0.65f + 0.35f * sinf(t * 48.0f);
            out = (nz * 0.75f + sq * 0.25f) * env * pulse * 0.52f;
            break;
        }
        case SFX_MOTHERSHIP_HIT: {
            float freq = 280.0f - 140.0f * u;
            v->phase += freq * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.5f) ? 1.0f : -1.0f;
            float nz = xorshift_noise(&v->rng);
            out = (sq * 0.6f + nz * 0.4f) * env * 0.32f;
            break;
        }
        case SFX_MOTHERSHIP_EXPLODE: {
            float burst = 0.55f + 0.45f * fabsf(sinf(t * 22.0f));
            float freq = 140.0f * (1.0f - 0.65f * u) + 40.0f * sinf(t * 35.0f);
            v->phase += freq * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.5f) ? 1.0f : -1.0f;
            float nz = xorshift_noise(&v->rng);
            out = (nz * 0.72f + sq * 0.28f) * env * burst * 0.58f;
            break;
        }
        case SFX_EXTRA_LIFE: {
            static const float notes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
            int idx = (int)(u * 4.0f);
            if (idx > 3) idx = 3;
            v->phase += notes[idx] * dt;
            float sq = (fmodf(v->phase, 1.0f) < 0.5f) ? 1.0f : -1.0f;
            out = sq * 0.28f;
            break;
        }
        default:
            break;
    }

    v->time += dt;
    return out;
}

static float synth_music(AudioEngine *ae, float dt) {
    if (ae->music_id == MUSIC_NONE) return 0.0f;
    const Note *song = (ae->music_id == MUSIC_ROMANCE) ? SONG_ROMANCE : SONG_FUR_ELISE;
    Note n = song[ae->music_note_idx];
    if (n.duration <= 0.0f) {
        ae->music_id = MUSIC_NONE;
        return 0.0f;
    }

    float out = 0.0f;
    if (n.freq > 0.0f) {
        ae->music_phase += n.freq * dt;
        float u = ae->music_note_time / n.duration;
        /* MN6221AA music-box chime timbre: soft square + octave overtone with exponential decay */
        float env = expf(-3.2f * u);
        float p1 = fmodf(ae->music_phase, 1.0f);
        float p2 = fmodf(ae->music_phase * 2.0f, 1.0f);
        float sq1 = (p1 < 0.5f) ? 1.0f : -1.0f;
        float sq2 = (p2 < 0.5f) ? 1.0f : -1.0f;
        out = (sq1 * 0.72f + sq2 * 0.28f) * env * 0.24f;
    }

    ae->music_note_time += dt;
    if (ae->music_note_time >= n.duration) {
        ae->music_note_time -= n.duration;
        ae->music_note_idx++;
    }
    return out;
}

void audio_render(int16_t *out_samples, int num_frames, void *userdata) {
    AudioEngine *ae = (AudioEngine *)userdata;
    if (!ae || ae->muted) {
        memset(out_samples, 0, (size_t)num_frames * sizeof(int16_t));
        return;
    }

    const float dt = 1.0f / (float)AUDIO_SAMPLE_RATE;

    for (int i = 0; i < num_frames; i++) {
        float mix = 0.0f;

        mix += synth_music(ae, dt);

        for (int v = 0; v < MAX_SFX_VOICES; v++) {
            if (ae->voices[v].id != SFX_NONE) {
                mix += synth_voice(&ae->voices[v], dt);
            }
        }

        if (ae->shield_hum_active) {
            ae->shield_phase += 1.0f * dt;
            float f = 220.0f + 130.0f * sinf(ae->shield_phase * 58.0f);
            float w = sinf(ae->shield_phase * f * 2.0f * (float)M_PI);
            mix += w * 0.18f;
        }

        if (ae->mothership_drone_active) {
            ae->drone_lfo += dt;
            float f = 78.0f + 14.0f * sinf(ae->drone_lfo * 7.5f);
            ae->drone_phase += f * dt;
            float pulse = (fmodf(ae->drone_phase, 1.0f) < 0.35f) ? 1.0f : -1.0f;
            float gate = 0.45f + 0.55f * fabsf(sinf(ae->drone_lfo * 4.2f));
            mix += pulse * gate * 0.11f;
        }

        /* Soft clip to avoid harsh digital distortion on the 1W speaker */
        if (mix > 0.95f) mix = 0.95f;
        if (mix < -0.95f) mix = -0.95f;
        out_samples[i] = (int16_t)(mix * 28000.0f);
    }
}
