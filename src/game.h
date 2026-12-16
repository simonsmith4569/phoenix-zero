#ifndef PHOENIX_GAME_H
#define PHOENIX_GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "platform.h"
#include "gfx.h"
#include "audio.h"

/* Playfield occupies left 240x170; right 80x170 is the arcade cabinet HUD bezel */
#define PLAY_W 240
#define PLAY_H 170
#define HUD_X  240
#define HUD_W  80

#define PLAYER_Y        152.0f
#define PLAYER_SPEED    108.0f
#define SHIELD_DURATION 2.2f
#define SHIELD_COOLDOWN 5.0f

#define MAX_PLAYER_SHOTS 3
#define MAX_ENEMY_SHOTS  24
#define MAX_SMALL_BIRDS  16
#define MAX_GIANT_BIRDS  8
#define MAX_PARTICLES    96
#define MAX_POPUPS       16
#define NUM_STARS        54

/* Mothership tile grid: 21 columns x 8px = 168px wide */
#define BOSS_COLS        21
#define BOSS_TILE_W      8
#define BOSS_TILE_H      5
#define BOSS_HULL_ROWS   2
#define BOSS_BELT_SEGS   21

typedef enum {
    STATE_TITLE = 0,
    STATE_STAGE_INTRO,
    STATE_PLAYING,
    STATE_PLAYER_DEAD,
    STATE_STAGE_CLEAR,
    STATE_GAME_OVER,
} GameState;

typedef struct {
    float x, y;
    float vy;
    bool active;
} PlayerShot;

typedef struct {
    float x, y;
    float vx, vy;
    bool active;
    uint8_t color_type; /* 0 = cyan/white, 1 = yellow/red, 2 = mothership magenta */
} EnemyShot;

typedef enum {
    SBIRD_FORMATION = 0,
    SBIRD_DIVING,
    SBIRD_LURKING,
    SBIRD_RETURNING,
} SmallBirdMode;

typedef struct {
    bool active;
    int slot;            /* 0..15 */
    int row;             /* 0 (top) or 1 (bottom) */
    float x, y;
    float form_ox, form_oy;
    SmallBirdMode mode;
    float dive_t;
    float dive_dir;
    float start_x, start_y;
    float target_x;
    float shoot_cd;
    float anim_t;
} SmallBird;

typedef enum {
    GBIRD_EGG = 0,
    GBIRD_HATCHING,
    GBIRD_FLYING,
    GBIRD_REJUVENATING, /* Brief egg-flash when both wings are gone -> regrows! */
} GiantBirdState;

typedef struct {
    bool active;
    GiantBirdState state;
    float x, y;
    float vx, vy;
    float base_y;
    float phase;
    float hatch_timer;
    bool left_wing;
    bool right_wing;
    float left_regen_timer;
    float right_regen_timer;
    float rejuv_timer;
    float dive_timer;
    bool diving;
    float shoot_cd;
    float anim_t;
} GiantBird;

typedef struct {
    bool active;
    bool dying;
    float x, y;          /* Top-left of Mothership hull */
    float vx;
    float descend_speed;
    float belt_offset;   /* Smooth horizontal scroll of conveyor belt */
    float belt_speed;
    uint8_t hull[BOSS_HULL_ROWS][BOSS_COLS];   /* 1 = intact armor block */
    uint8_t belt[BOSS_BELT_SEGS];              /* 1 = intact rotating shield block */
    uint8_t upper_hull[BOSS_COLS];             /* Top canopy armor above belt */
    bool commander_alive;
    float shoot_cd;
    float escort_cd;
    float death_timer;
    float anim_t;
} Mothership;

typedef struct {
    bool active;
    float x, y;
    float vx, vy;
    float life, max_life;
    uint16_t color;
} Particle;

typedef struct {
    bool active;
    float x, y;
    char text[12];
    float timer;
    uint16_t color;
} ScorePopup;

typedef struct {
    float x, y;
    float speed;
    uint16_t color;
    uint8_t twinkle;
} Star;

typedef struct {
    GameState state;
    bool paused;
    bool show_help;

    uint32_t score;
    uint32_t high_score;
    int lives;
    int extra_life_stage; /* 0 -> 3000 pts, 1 -> 30000 pts, 2 -> done */

    int stage; /* 1..5 (repeating) */
    int loop;  /* 1, 2, 3... */

    float state_timer;
    float global_time;

    /* Player */
    float player_x;
    bool player_alive;
    float invuln_timer;
    float fire_cooldown;

    /* Faithful Deflector Shield */
    bool shield_active;
    float shield_timer;    /* remaining active time */
    float shield_cooldown; /* remaining 5s recharge time */

    /* Formation motion */
    float form_x;
    float form_dir;
    float form_phase;
    float dive_dispatch_cd;

    /* Entities */
    PlayerShot pshots[MAX_PLAYER_SHOTS];
    EnemyShot eshots[MAX_ENEMY_SHOTS];
    SmallBird sbirds[MAX_SMALL_BIRDS];
    GiantBird gbirds[MAX_GIANT_BIRDS];
    Mothership boss;
    Particle particles[MAX_PARTICLES];
    ScorePopup popups[MAX_POPUPS];
    Star stars[NUM_STARS];

    uint32_t rng;
    AudioEngine *audio;
} PhoenixGame;

void game_init(PhoenixGame *g, AudioEngine *audio, uint32_t initial_highscore);
void game_start_new(PhoenixGame *g);
void game_load_stage(PhoenixGame *g, int stage, int loop);
void game_update(PhoenixGame *g, const InputState *in, float dt);
void game_render(const PhoenixGame *g, Framebuffer *fb);

#endif /* PHOENIX_GAME_H */
