#include "platform.h"
#include "gfx.h"
#include "audio.h"
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    printf("PHOENIX ZERO — Faithful 1980 Arcade Phoenix for M5Stack Cardputer Zero\n"
           "Usage: %s [options]\n"
           "  --fb <device>      Framebuffer device (default: /dev/fb0)\n"
           "  --input <device>   Linux evdev input device (default: auto-scan)\n"
           "  --no-audio         Disable ALSA audio output\n"
           "  --help             Show this help message\n", prog);
}

int main(int argc, char **argv) {
    PlatformConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.fb_device = "/dev/fb0";
    cfg.input_device = NULL;
    cfg.enable_audio = true;
    cfg.headless = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--fb") == 0 && i + 1 < argc) {
            cfg.fb_device = argv[++i];
        } else if (strcmp(argv[i], "--input") == 0 && i + 1 < argc) {
            cfg.input_device = argv[++i];
        } else if (strcmp(argv[i], "--no-audio") == 0) {
            cfg.enable_audio = false;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        }
    }

    if (!platform_init(&cfg)) {
        return 1;
    }

    AudioEngine audio;
    audio_init(&audio);
    if (cfg.enable_audio) {
        platform_audio_start(audio_render, &audio);
    }

    static Framebuffer fb;
    PhoenixGame game;
    uint32_t hi = platform_load_highscore();
    game_init(&game, &audio, hi);

    InputState in;
    memset(&in, 0, sizeof(in));

    const double target_dt = 1.0 / 60.0;
    double prev_t = platform_now_sec();

    while (true) {
        double now = platform_now_sec();
        float dt = (float)(now - prev_t);
        prev_t = now;
        if (dt < 0.001f) dt = 0.001f;
        if (dt > 0.05f)  dt = 0.05f;

        platform_poll_input(&in, dt);

        /* Clean exit on Hold-ESC anywhere, or quick ESC on Title screen */
        if (in.quit_requested) break;
        if (game.state == STATE_TITLE && !game.show_help && in.esc_pressed) break;

        game_update(&game, &in, dt);
        game_render(&game, &fb);
        platform_present(fb.pixels);

        double elapsed = platform_now_sec() - now;
        if (elapsed < target_dt) {
            platform_sleep_sec(target_dt - elapsed);
        }
    }

    platform_save_highscore(game.high_score);
    platform_shutdown();
    return 0;
}
