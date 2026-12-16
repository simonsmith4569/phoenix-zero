#ifndef PHOENIX_PLATFORM_H
#define PHOENIX_PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 170

#define AUDIO_SAMPLE_RATE 22050

/* Real-time arcade input state (level-triggered held + edge-triggered pressed) */
typedef struct {
    bool left;
    bool right;
    bool fire;
    bool shield;
    bool start;
    bool pause;
    bool mute;
    bool help;
    bool esc;

    bool fire_pressed;
    bool shield_pressed;
    bool start_pressed;
    bool pause_pressed;
    bool mute_pressed;
    bool help_pressed;
    bool esc_pressed;

    /* Hold ESC for >= 0.8s anywhere to exit cleanly to APPLaunch HOME */
    float esc_hold_sec;
    bool quit_requested;
} InputState;

typedef void (*AudioRenderFn)(int16_t *samples, int num_frames, void *userdata);

typedef struct {
    const char *fb_device;
    const char *input_device;
    bool enable_audio;
    bool headless;
} PlatformConfig;

/* Lifecycle */
bool platform_init(const PlatformConfig *cfg);
void platform_shutdown(void);

/* Display: blits 320x170 RGB565 backbuffer to /dev/fb0 */
void platform_present(const uint16_t *fb_rgb565);

/* Input: polls evdev devices (tca8418 + USB keyboards), updates held & edge flags */
void platform_poll_input(InputState *in, float dt);

/* Audio: starts/stops real-time ALSA audio thread (loaded via dlopen libasound.so.2) */
bool platform_audio_start(AudioRenderFn fn, void *userdata);
void platform_audio_stop(void);

/* Timing */
double platform_now_sec(void);
void platform_sleep_sec(double sec);

/* High score persistence (~/.local/share/phoenix-zero/highscore.dat) */
uint32_t platform_load_highscore(void);
void platform_save_highscore(uint32_t score);

#endif /* PHOENIX_PLATFORM_H */
