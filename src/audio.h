#ifndef PHOENIX_AUDIO_H
#define PHOENIX_AUDIO_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SFX_NONE = 0,
    SFX_LASER,
    SFX_BIRD_KILL,
    SFX_WING_CLIP,
    SFX_EGG_HATCH,
    SFX_DIVE_SQUAWK,
    SFX_PLAYER_DIE,
    SFX_MOTHERSHIP_HIT,
    SFX_MOTHERSHIP_EXPLODE,
    SFX_EXTRA_LIFE,
} SfxId;

typedef enum {
    MUSIC_NONE = 0,
    MUSIC_ROMANCE,    /* "Romance de Amor" - Game Start / Wave 1 Intro */
    MUSIC_FUR_ELISE,  /* Beethoven's "Fur Elise" - Mothership Defeated / Loop Clear */
} MusicId;

#define MAX_SFX_VOICES 8

typedef struct {
    SfxId id;
    float time;
    float duration;
    float phase;
    uint32_t rng;
} SfxVoice;

typedef struct {
    bool muted;
    bool shield_hum_active;
    bool mothership_drone_active;
    float shield_phase;
    float drone_phase;
    float drone_lfo;

    MusicId music_id;
    int music_note_idx;
    float music_note_time;
    float music_phase;

    SfxVoice voices[MAX_SFX_VOICES];
} AudioEngine;

void audio_init(AudioEngine *ae);
void audio_play_sfx(AudioEngine *ae, SfxId id);
void audio_play_music(AudioEngine *ae, MusicId id);
void audio_stop_music(AudioEngine *ae);
void audio_set_shield_hum(AudioEngine *ae, bool active);
void audio_set_mothership_drone(AudioEngine *ae, bool active);
void audio_toggle_mute(AudioEngine *ae);

/* Thread-safe enough for single-producer/consumer atomic flags; renders 16-bit mono PCM */
void audio_render(int16_t *out_samples, int num_frames, void *userdata);

#endif /* PHOENIX_AUDIO_H */
