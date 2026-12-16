#define _POSIX_C_SOURCE 200809L

#include "platform.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* ============================================================================
 * Signal handling for clean APPLaunch termination
 * ========================================================================== */
static volatile sig_atomic_t g_sig_quit = 0;

static void handle_signal(int sig) {
    (void)sig;
    g_sig_quit = 1;
}

/* ============================================================================
 * Framebuffer (/dev/fb0) state
 * ========================================================================== */
static int g_fb_fd = -1;
static uint8_t *g_fb_mem = NULL;
static size_t g_fb_size = 0;
static struct fb_fix_screeninfo g_finfo;
static struct fb_var_screeninfo g_vinfo;
static bool g_headless = false;

/* ============================================================================
 * evdev Keyboard state (tca8418 + USB keyboards)
 * ========================================================================== */
#define MAX_EVDEV_FDS 8
static int g_evdev_fds[MAX_EVDEV_FDS];
static int g_evdev_count = 0;
static bool g_key_down[KEY_MAX];
static bool g_prev_fire = false;
static bool g_prev_shield = false;
static bool g_prev_start = false;
static bool g_prev_pause = false;
static bool g_prev_mute = false;
static bool g_prev_help = false;
static bool g_prev_esc = false;

/* ============================================================================
 * Dynamic ALSA (dlopen libasound.so.2) Audio Thread
 * ========================================================================== */
typedef struct _snd_pcm snd_pcm_t;
typedef unsigned long snd_pcm_uframes_t;
typedef long snd_pcm_sframes_t;

/* Standard ALSA ABI constants (stable across all Linux/Debian ALSA 1.x releases) */
#define ALSA_STREAM_PLAYBACK         0
#define ALSA_FORMAT_S16_LE           2
#define ALSA_ACCESS_RW_INTERLEAVED   3

typedef int (*fn_snd_pcm_open)(snd_pcm_t **, const char *, int, int);
typedef int (*fn_snd_pcm_set_params)(snd_pcm_t *, int, int, unsigned int, unsigned int, int, unsigned int);
typedef snd_pcm_sframes_t (*fn_snd_pcm_writei)(snd_pcm_t *, const void *, snd_pcm_uframes_t);
typedef int (*fn_snd_pcm_recover)(snd_pcm_t *, int, int);
typedef int (*fn_snd_pcm_close)(snd_pcm_t *);

static void *g_alsa_dl = NULL;
static snd_pcm_t *g_pcm = NULL;
static fn_snd_pcm_open p_snd_pcm_open = NULL;
static fn_snd_pcm_set_params p_snd_pcm_set_params = NULL;
static fn_snd_pcm_writei p_snd_pcm_writei = NULL;
static fn_snd_pcm_recover p_snd_pcm_recover = NULL;
static fn_snd_pcm_close p_snd_pcm_close = NULL;

static pthread_t g_audio_thread;
static volatile bool g_audio_running = false;
static AudioRenderFn g_audio_cb = NULL;
static void *g_audio_ud = NULL;

/* ============================================================================
 * evdev Discovery
 * ========================================================================== */
static bool evdev_has_key(int fd, int key) {
    unsigned char bits[(KEY_MAX / 8) + 1];
    memset(bits, 0, sizeof(bits));
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(bits)), bits) < 0) {
        return false;
    }
    return (bits[key / 8] & (1u << (key % 8))) != 0;
}

static void open_input_devices(const char *explicit_dev) {
    g_evdev_count = 0;

    if (explicit_dev && explicit_dev[0]) {
        int fd = open(explicit_dev, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) {
            g_evdev_fds[g_evdev_count++] = fd;
        }
        return;
    }

    const char *env_dev = getenv("APP_KEY_INPUT_DEVICE");
    if (env_dev && env_dev[0]) {
        int fd = open(env_dev, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) {
            g_evdev_fds[g_evdev_count++] = fd;
            return;
        }
    }

    for (int i = 0; i < 16 && g_evdev_count < MAX_EVDEV_FDS; i++) {
        char path[64];
        snprintf(path, sizeof(path), "/dev/input/event%d", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;

        /* Match Cardputer Zero's tca8418 matrix keyboard or any attached USB keyboard */
        if (evdev_has_key(fd, KEY_ENTER) || evdev_has_key(fd, KEY_SPACE) ||
            evdev_has_key(fd, KEY_Z) || evdev_has_key(fd, KEY_ESC)) {
            g_evdev_fds[g_evdev_count++] = fd;
        } else {
            close(fd);
        }
    }
}

/* ============================================================================
 * Lifecycle
 * ========================================================================== */
bool platform_init(const PlatformConfig *cfg) {
    g_headless = cfg ? cfg->headless : false;
    memset(g_key_down, 0, sizeof(g_key_down));

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    if (g_headless) {
        return true;
    }

    const char *fb_path = (cfg && cfg->fb_device && cfg->fb_device[0])
                        ? cfg->fb_device : "/dev/fb0";

    g_fb_fd = open(fb_path, O_RDWR);
    if (g_fb_fd < 0) {
        fprintf(stderr, "phoenix-zero: failed to open framebuffer %s: %s\n",
                fb_path, strerror(errno));
        return false;
    }

    if (ioctl(g_fb_fd, FBIOGET_FSCREENINFO, &g_finfo) < 0 ||
        ioctl(g_fb_fd, FBIOGET_VSCREENINFO, &g_vinfo) < 0) {
        fprintf(stderr, "phoenix-zero: failed to query fb info: %s\n", strerror(errno));
        close(g_fb_fd);
        g_fb_fd = -1;
        return false;
    }

    g_fb_size = g_finfo.smem_len;
    g_fb_mem = (uint8_t *)mmap(NULL, g_fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, g_fb_fd, 0);
    if (g_fb_mem == MAP_FAILED) {
        fprintf(stderr, "phoenix-zero: mmap fb failed: %s\n", strerror(errno));
        g_fb_mem = NULL;
        close(g_fb_fd);
        g_fb_fd = -1;
        return false;
    }

    open_input_devices(cfg ? cfg->input_device : NULL);
    return true;
}

void platform_shutdown(void) {
    platform_audio_stop();

    for (int i = 0; i < g_evdev_count; i++) {
        if (g_evdev_fds[i] >= 0) close(g_evdev_fds[i]);
    }
    g_evdev_count = 0;

    if (g_fb_mem) {
        /* Clear screen cleanly before returning control to APPLaunch */
        memset(g_fb_mem, 0, g_fb_size);
        munmap(g_fb_mem, g_fb_size);
        g_fb_mem = NULL;
    }
    if (g_fb_fd >= 0) {
        close(g_fb_fd);
        g_fb_fd = -1;
    }
}

/* ============================================================================
 * Display Blit (320x170 RGB565 native + 32bpp fallback)
 * ========================================================================== */
void platform_present(const uint16_t *fb_rgb565) {
    if (g_headless || !g_fb_mem || !fb_rgb565) return;

    int copy_w = (int)g_vinfo.xres < SCREEN_W ? (int)g_vinfo.xres : SCREEN_W;
    int copy_h = (int)g_vinfo.yres < SCREEN_H ? (int)g_vinfo.yres : SCREEN_H;
    int bpp = (int)g_vinfo.bits_per_pixel;
    int stride = (int)g_finfo.line_length;
    size_t base_off = (size_t)g_vinfo.yoffset * (size_t)stride +
                      (size_t)g_vinfo.xoffset * (size_t)(bpp / 8);

    if (bpp == 16) {
        /* Fast path: Cardputer Zero native 320x170 ST7789V RGB565 */
        if (stride == SCREEN_W * 2 && copy_w == SCREEN_W && base_off == 0) {
            memcpy(g_fb_mem, fb_rgb565, (size_t)(copy_w * copy_h * 2));
        } else {
            for (int y = 0; y < copy_h; y++) {
                memcpy(g_fb_mem + base_off + (size_t)y * (size_t)stride,
                       &fb_rgb565[y * SCREEN_W], (size_t)(copy_w * 2));
            }
        }
    } else if (bpp == 32) {
        /* Fallback for 32bpp XRGB8888 framebuffers */
        for (int y = 0; y < copy_h; y++) {
            uint32_t *dst = (uint32_t *)(g_fb_mem + base_off + (size_t)y * (size_t)stride);
            const uint16_t *src = &fb_rgb565[y * SCREEN_W];
            for (int x = 0; x < copy_w; x++) {
                uint16_t p = src[x];
                uint32_t r = ((p >> 11) & 0x1Fu) * 255u / 31u;
                uint32_t g = ((p >> 5) & 0x3Fu) * 255u / 63u;
                uint32_t b = (p & 0x1Fu) * 255u / 31u;
                dst[x] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
            }
        }
    }
}

/* ============================================================================
 * evdev Input Polling
 * ========================================================================== */
void platform_poll_input(InputState *in, float dt) {
    if (!in) return;

    struct input_event ev;
    for (int i = 0; i < g_evdev_count; i++) {
        int fd = g_evdev_fds[i];
        while (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_KEY && ev.code < KEY_MAX) {
                if (ev.value == 1) g_key_down[ev.code] = true;
                else if (ev.value == 0) g_key_down[ev.code] = false;
            }
        }
    }

    /* Cardputer Zero ergonomic key mapping (all presets active simultaneously!):
     *   Left  : Z, A, LEFT arrow
     *   Right : C, D, RIGHT arrow
     *   Fire  : SPACE, J, F, UP arrow
     *   Shield: K, ENTER, X, S, SHIFT, DOWN arrow
     *   Pause : P, TAB
     *   Mute  : M
     *   Help  : H, HELP (FN+H)
     *   Exit  : Hold ESC (>= 0.8s)
     */
    in->left   = g_key_down[KEY_Z] || g_key_down[KEY_A] || g_key_down[KEY_LEFT];
    in->right  = g_key_down[KEY_C] || g_key_down[KEY_D] || g_key_down[KEY_RIGHT];
    in->fire   = g_key_down[KEY_SPACE] || g_key_down[KEY_J] || g_key_down[KEY_F] || g_key_down[KEY_UP];
    in->shield = g_key_down[KEY_K] || g_key_down[KEY_ENTER] || g_key_down[KEY_KPENTER] ||
                 g_key_down[KEY_X] || g_key_down[KEY_S] ||
                 g_key_down[KEY_LEFTSHIFT] || g_key_down[KEY_RIGHTSHIFT] || g_key_down[KEY_DOWN];
    in->start  = g_key_down[KEY_ENTER] || g_key_down[KEY_KPENTER] || g_key_down[KEY_SPACE];
    in->pause  = g_key_down[KEY_P] || g_key_down[KEY_TAB];
    in->mute   = g_key_down[KEY_M];
    in->help   = g_key_down[KEY_H] || g_key_down[KEY_HELP];
    in->esc    = g_key_down[KEY_ESC];

    in->fire_pressed   = in->fire   && !g_prev_fire;
    in->shield_pressed = in->shield && !g_prev_shield;
    in->start_pressed  = in->start  && !g_prev_start;
    in->pause_pressed  = in->pause  && !g_prev_pause;
    in->mute_pressed   = in->mute   && !g_prev_mute;
    in->help_pressed   = in->help   && !g_prev_help;
    in->esc_pressed    = in->esc    && !g_prev_esc;

    g_prev_fire   = in->fire;
    g_prev_shield = in->shield;
    g_prev_start  = in->start;
    g_prev_pause  = in->pause;
    g_prev_mute   = in->mute;
    g_prev_help   = in->help;
    g_prev_esc    = in->esc;

    if (in->esc) {
        in->esc_hold_sec += dt;
    } else {
        in->esc_hold_sec = 0.0f;
    }

    in->quit_requested = (g_sig_quit != 0) || (in->esc_hold_sec >= 0.85f);
}

/* ============================================================================
 * ALSA Audio Thread
 * ========================================================================== */
static void *audio_thread_main(void *arg) {
    (void)arg;
    int16_t buf[512];
    while (g_audio_running) {
        if (g_audio_cb) {
            g_audio_cb(buf, 512, g_audio_ud);
        } else {
            memset(buf, 0, sizeof(buf));
        }
        snd_pcm_sframes_t written = p_snd_pcm_writei(g_pcm, buf, 512);
        if (written < 0) {
            p_snd_pcm_recover(g_pcm, (int)written, 1);
        }
    }
    return NULL;
}

bool platform_audio_start(AudioRenderFn fn, void *userdata) {
    if (g_headless || !fn) return false;

    g_alsa_dl = dlopen("libasound.so.2", RTLD_LAZY);
    if (!g_alsa_dl) return false;

    void *sym = NULL;
    sym = dlsym(g_alsa_dl, "snd_pcm_open");       memcpy(&p_snd_pcm_open, &sym, sizeof(sym));
    sym = dlsym(g_alsa_dl, "snd_pcm_set_params"); memcpy(&p_snd_pcm_set_params, &sym, sizeof(sym));
    sym = dlsym(g_alsa_dl, "snd_pcm_writei");     memcpy(&p_snd_pcm_writei, &sym, sizeof(sym));
    sym = dlsym(g_alsa_dl, "snd_pcm_recover");    memcpy(&p_snd_pcm_recover, &sym, sizeof(sym));
    sym = dlsym(g_alsa_dl, "snd_pcm_close");      memcpy(&p_snd_pcm_close, &sym, sizeof(sym));

    if (!p_snd_pcm_open || !p_snd_pcm_set_params || !p_snd_pcm_writei ||
        !p_snd_pcm_recover || !p_snd_pcm_close) {
        dlclose(g_alsa_dl);
        g_alsa_dl = NULL;
        return false;
    }

    static const char *const DEVICES[3] = {"default", "plughw:0,0", "sysdefault"};
    int err = -1;
    for (int i = 0; i < 3; i++) {
        err = p_snd_pcm_open(&g_pcm, DEVICES[i], ALSA_STREAM_PLAYBACK, 0);
        if (err == 0) break;
    }
    if (err < 0 || !g_pcm) {
        dlclose(g_alsa_dl);
        g_alsa_dl = NULL;
        return false;
    }

    /* 22050 Hz, 16-bit signed mono, soft resample enabled, 30ms target latency */
    if (p_snd_pcm_set_params(g_pcm, ALSA_FORMAT_S16_LE, ALSA_ACCESS_RW_INTERLEAVED,
                             1, AUDIO_SAMPLE_RATE, 1, 30000) < 0) {
        p_snd_pcm_close(g_pcm);
        g_pcm = NULL;
        dlclose(g_alsa_dl);
        g_alsa_dl = NULL;
        return false;
    }

    g_audio_cb = fn;
    g_audio_ud = userdata;
    g_audio_running = true;
    if (pthread_create(&g_audio_thread, NULL, audio_thread_main, NULL) != 0) {
        g_audio_running = false;
        p_snd_pcm_close(g_pcm);
        g_pcm = NULL;
        dlclose(g_alsa_dl);
        g_alsa_dl = NULL;
        return false;
    }

    return true;
}

void platform_audio_stop(void) {
    if (g_audio_running) {
        g_audio_running = false;
        pthread_join(g_audio_thread, NULL);
    }
    if (g_pcm && p_snd_pcm_close) {
        p_snd_pcm_close(g_pcm);
        g_pcm = NULL;
    }
    if (g_alsa_dl) {
        dlclose(g_alsa_dl);
        g_alsa_dl = NULL;
    }
}

/* ============================================================================
 * Timing
 * ========================================================================== */
double platform_now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void platform_sleep_sec(double sec) {
    if (sec <= 0.0) return;
    struct timespec ts;
    ts.tv_sec = (time_t)sec;
    ts.tv_nsec = (long)((sec - (double)ts.tv_sec) * 1e9);
    nanosleep(&ts, NULL);
}

/* ============================================================================
 * High Score Persistence
 * ========================================================================== */
static bool get_highscore_path(char *out, size_t out_sz) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return false;
    char dir1[256], dir2[256], dir3[256];
    snprintf(dir1, sizeof(dir1), "%s/.local", home);
    snprintf(dir2, sizeof(dir2), "%s/.local/share", home);
    snprintf(dir3, sizeof(dir3), "%s/.local/share/phoenix-zero", home);
    mkdir(dir1, 0755);
    mkdir(dir2, 0755);
    mkdir(dir3, 0755);
    snprintf(out, out_sz, "%s/highscore.dat", dir3);
    return true;
}

uint32_t platform_load_highscore(void) {
    char path[320];
    if (!get_highscore_path(path, sizeof(path))) return 5000u;
    FILE *f = fopen(path, "r");
    if (!f) return 5000u;
    unsigned int val = 5000u;
    if (fscanf(f, "%u", &val) != 1) val = 5000u;
    fclose(f);
    return (uint32_t)val;
}

void platform_save_highscore(uint32_t score) {
    char path[320];
    if (!get_highscore_path(path, sizeof(path))) return;
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%u\n", score);
    fclose(f);
}
