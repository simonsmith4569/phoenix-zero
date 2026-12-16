#include "game.h"
#include "sprites.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * Palettes matching 1980 Amstar / Centuri Phoenix Arcade ROM colors
 * ========================================================================== */
static const uint16_t PAL_PLAYER[8] = {
    0, COL_WHITE, COL_CYAN, COL_RED, COL_YELLOW, 0, 0, 0
};
static const uint16_t PAL_SBIRD_STAGE1[8] = {
    0, COL_YELLOW, COL_GOLD, COL_RED, COL_CYAN, 0, 0, 0
};
static const uint16_t PAL_SBIRD_STAGE2[8] = {
    0, COL_HOT_PINK, COL_MAGENTA, COL_YELLOW, COL_WHITE, 0, 0, 0
};
static const uint16_t PAL_EGG_BLUE[8] = {
    0, COL_CYAN, COL_SKY, COL_ROYAL_BLUE, COL_YELLOW, COL_WHITE, 0, 0
};
static const uint16_t PAL_EGG_PINK[8] = {
    0, COL_PINK, COL_MAGENTA, COL_HOT_PINK, COL_YELLOW, COL_WHITE, 0, 0
};
static const uint16_t PAL_GIANT_BLUE[8] = {
    0, COL_CYAN, COL_SKY, COL_ROYAL_BLUE, COL_YELLOW, COL_RED, 0, 0
};
static const uint16_t PAL_GIANT_PINK[8] = {
    0, COL_PINK, COL_HOT_PINK, COL_MAGENTA, COL_YELLOW, COL_CYAN, 0, 0
};
static const uint16_t PAL_BOSS_PILOT[8] = {
    0, COL_RED, COL_ORANGE, COL_YELLOW, COL_WHITE, 0, 0, 0
};
static const uint16_t PAL_ESHOT_CYAN[8] = {
    0, COL_CYAN, COL_WHITE, 0, 0, 0, 0, 0
};
static const uint16_t PAL_ESHOT_GOLD[8] = {
    0, COL_YELLOW, COL_RED, 0, 0, 0, 0, 0
};
static const uint16_t PAL_ESHOT_BOSS[8] = {
    0, COL_MAGENTA, COL_YELLOW, 0, 0, 0, 0, 0
};

/* ============================================================================
 * Helpers
 * ========================================================================== */
static uint32_t rng_next(PhoenixGame *g) {
    uint32_t x = g->rng;
    if (x == 0) x = 0xCAFEBABEu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

static float rng_float(PhoenixGame *g, float lo, float hi) {
    float u = (float)(rng_next(g) & 0xFFFFu) / 65535.0f;
    return lo + u * (hi - lo);
}

static void add_score(PhoenixGame *g, uint32_t pts, float px, float py, uint16_t col) {
    g->score += pts;
    if (g->score > g->high_score) {
        g->high_score = g->score;
    }

    /* Centuri standard DIP switch extra lives: 3,000 and 30,000 points */
    if ((g->extra_life_stage == 0 && g->score >= 3000) ||
        (g->extra_life_stage == 1 && g->score >= 30000)) {
        g->extra_life_stage++;
        if (g->lives < 6) g->lives++;
        audio_play_sfx(g->audio, SFX_EXTRA_LIFE);
        for (int i = 0; i < MAX_POPUPS; i++) {
            if (!g->popups[i].active) {
                g->popups[i].active = true;
                g->popups[i].x = g->player_x;
                g->popups[i].y = PLAYER_Y - 14.0f;
                snprintf(g->popups[i].text, sizeof(g->popups[i].text), "1UP!");
                g->popups[i].timer = 1.15f;
                g->popups[i].color = COL_LIME;
                break;
            }
        }
    }

    if (pts > 0) {
        for (int i = 0; i < MAX_POPUPS; i++) {
            if (!g->popups[i].active) {
                g->popups[i].active = true;
                g->popups[i].x = px;
                g->popups[i].y = py;
                snprintf(g->popups[i].text, sizeof(g->popups[i].text), "%u", pts);
                g->popups[i].timer = 0.72f;
                g->popups[i].color = col;
                break;
            }
        }
    }
}

static void spawn_explosion(PhoenixGame *g, float x, float y, int count, uint16_t c1, uint16_t c2, float speed_scale) {
    int spawned = 0;
    for (int i = 0; i < MAX_PARTICLES && spawned < count; i++) {
        if (!g->particles[i].active) {
            float angle = ((float)spawned / (float)count) * 2.0f * (float)M_PI + rng_float(g, -0.25f, 0.25f);
            float spd = rng_float(g, 22.0f, 72.0f) * speed_scale;
            g->particles[i].active = true;
            g->particles[i].x = x;
            g->particles[i].y = y;
            g->particles[i].vx = cosf(angle) * spd;
            g->particles[i].vy = sinf(angle) * spd;
            g->particles[i].max_life = rng_float(g, 0.28f, 0.62f);
            g->particles[i].life = g->particles[i].max_life;
            g->particles[i].color = (spawned & 1) ? c1 : c2;
            spawned++;
        }
    }
}

static void spawn_enemy_shot(PhoenixGame *g, float x, float y, float vx, float vy, uint8_t color_type) {
    for (int i = 0; i < MAX_ENEMY_SHOTS; i++) {
        if (!g->eshots[i].active) {
            g->eshots[i].active = true;
            g->eshots[i].x = x;
            g->eshots[i].y = y;
            g->eshots[i].vx = vx;
            g->eshots[i].vy = vy;
            g->eshots[i].color_type = color_type;
            return;
        }
    }
}

static void init_stars(PhoenixGame *g) {
    static const uint16_t star_cols[6] = {
        COL_WHITE, COL_CYAN, COL_YELLOW, COL_MAGENTA, COL_SKY, COL_ORANGE
    };
    for (int i = 0; i < NUM_STARS; i++) {
        g->stars[i].x = rng_float(g, 1.0f, (float)(PLAY_W - 2));
        g->stars[i].y = rng_float(g, 0.0f, (float)(PLAY_H - 1));
        g->stars[i].speed = rng_float(g, 14.0f, 44.0f);
        g->stars[i].color = star_cols[rng_next(g) % 6];
        g->stars[i].twinkle = (uint8_t)(rng_next(g) & 0xFFu);
    }
}

/* ============================================================================
 * Stage Setup (Faithful 5-Stage Phoenix Cycle)
 * ========================================================================== */
void game_load_stage(PhoenixGame *g, int stage, int loop) {
    g->stage = stage;
    g->loop = loop;

    memset(g->pshots, 0, sizeof(g->pshots));
    memset(g->eshots, 0, sizeof(g->eshots));
    memset(g->sbirds, 0, sizeof(g->sbirds));
    memset(g->gbirds, 0, sizeof(g->gbirds));
    memset(&g->boss, 0, sizeof(g->boss));

    g->form_x = PLAY_W * 0.5f;
    g->form_dir = 1.0f;
    g->form_phase = 0.0f;
    g->dive_dispatch_cd = 1.1f;

    float diff = 1.0f + (float)(loop - 1) * 0.22f;

    if (stage == 1 || stage == 2) {
        /* 16 small Phoenix fighters in classic 2-row arching formation */
        for (int i = 0; i < MAX_SMALL_BIRDS; i++) {
            int row = i / 8;
            int col = i % 8;
            float arch = sinf(((float)col / 7.0f) * (float)M_PI) * -9.0f;
            SmallBird *b = &g->sbirds[i];
            b->active = true;
            b->slot = i;
            b->row = row;
            b->form_ox = ((float)col - 3.5f) * 24.0f;
            b->form_oy = 26.0f + (float)row * 18.0f + arch;
            b->x = g->form_x + b->form_ox;
            b->y = b->form_oy - 28.0f; /* Fly in from top */
            b->mode = SBIRD_FORMATION;
            b->shoot_cd = rng_float(g, 2.0f, 6.4f) / diff;
            b->anim_t = rng_float(g, 0.0f, 1.0f);
        }
        audio_set_mothership_drone(g->audio, false);
    } else if (stage == 3 || stage == 4) {
        /* 8 pulsing alien eggs that veer back and forth before hatching into Giant Phoenixes */
        for (int i = 0; i < MAX_GIANT_BIRDS; i++) {
            GiantBird *gb = &g->gbirds[i];
            gb->active = true;
            gb->state = GBIRD_EGG;
            int row = i / 4;
            int col = i % 4;
            gb->x = 34.0f + (float)col * 56.0f + (row ? 16.0f : 0.0f);
            gb->base_y = 26.0f + (float)row * 26.0f;
            gb->y = gb->base_y;
            float spd = (stage == 4 ? 46.0f : 34.0f) * diff;
            gb->vx = ((i & 1) ? 1.0f : -1.0f) * spd;
            gb->vy = 0.0f;
            gb->phase = rng_float(g, 0.0f, 6.28f);
            /* Staggered hatching so player can snipe eggs before they all hatch! */
            gb->hatch_timer = (1.6f + (float)i * 0.42f) / (stage == 4 ? 1.25f : 1.0f);
            gb->left_wing = true;
            gb->right_wing = true;
            gb->dive_timer = rng_float(g, 2.2f, 5.0f) / diff;
            gb->shoot_cd = rng_float(g, 2.2f, 5.2f) / diff;
            gb->anim_t = rng_float(g, 0.0f, 1.0f);
        }
        audio_set_mothership_drone(g->audio, false);
    } else {
        /* Stage 5: THE ALIEN MOTHERSHIP BOSS! */
        Mothership *m = &g->boss;
        m->active = true;
        m->dying = false;
        m->x = (PLAY_W - BOSS_COLS * BOSS_TILE_W) * 0.5f;
        m->y = 14.0f;
        m->vx = 18.0f * diff;
        m->descend_speed = 2.0f + 0.55f * (float)(loop - 1);
        m->belt_offset = 0.0f;
        m->belt_speed = 26.0f * diff;
        m->commander_alive = true;
        m->shoot_cd = 0.9f;
        m->escort_cd = 1.4f;

        for (int c = 0; c < BOSS_COLS; c++) {
            /* Tapered fortress silhouette: full middle, stepped wings */
            m->upper_hull[c] = (c >= 2 && c <= BOSS_COLS - 3) ? 1 : 0;
            m->belt[c] = 1; /* Rotating conveyor belt starts intact */
            m->hull[0][c] = (c >= 1 && c <= BOSS_COLS - 2) ? 1 : 0;
            m->hull[1][c] = (c >= 3 && c <= BOSS_COLS - 4) ? 1 : 0;
        }
        /* Leave 2 small natural gaps in the rotating conveyor on Loop 1 for classic rhythm */
        m->belt[0] = 0;
        if (loop == 1) m->belt[10] = 0;

        /* Spawn initial 4 escort birds flanking the Mothership */
        for (int i = 0; i < 4; i++) {
            SmallBird *b = &g->sbirds[i];
            b->active = true;
            b->slot = i;
            b->row = 0;
            b->x = (i < 2) ? 18.0f + i * 18.0f : (float)(PLAY_W - 18) - (i - 2) * 18.0f;
            b->y = 54.0f + (float)(i & 1) * 14.0f;
            b->form_ox = b->x - PLAY_W * 0.5f;
            b->form_oy = b->y;
            b->mode = SBIRD_DIVING;
            b->start_x = b->x;
            b->start_y = b->y;
            b->target_x = g->player_x;
            b->dive_t = rng_float(g, 0.0f, 0.4f);
            b->dive_dir = (i < 2) ? 1.0f : -1.0f;
            b->shoot_cd = rng_float(g, 2.0f, 5.0f);
        }
        audio_set_mothership_drone(g->audio, true);
    }

    g->state = STATE_STAGE_INTRO;
    g->state_timer = (stage == 1 && loop == 1) ? 2.6f : 1.7f;
}

void game_init(PhoenixGame *g, AudioEngine *audio, uint32_t initial_highscore) {
    memset(g, 0, sizeof(*g));
    g->rng = 0x1980BEEFu;
    g->audio = audio;
    g->high_score = initial_highscore;
    g->state = STATE_TITLE;
    g->player_x = PLAY_W * 0.5f;
    g->player_alive = true;
    init_stars(g);
}

void game_start_new(PhoenixGame *g) {
    g->score = 0;
    g->lives = 3;
    g->extra_life_stage = 0;
    g->paused = false;
    g->show_help = false;
    g->player_x = PLAY_W * 0.5f;
    g->player_alive = true;
    g->invuln_timer = 1.2f;
    g->fire_cooldown = 0.0f;
    g->shield_active = false;
    g->shield_timer = 0.0f;
    g->shield_cooldown = 0.0f;
    memset(g->particles, 0, sizeof(g->particles));
    memset(g->popups, 0, sizeof(g->popups));

    game_load_stage(g, 1, 1);
    /* Iconic 1980 Phoenix Arcade opening music: "Romance de Amor" */
    audio_play_music(g->audio, MUSIC_ROMANCE);
}

/* ============================================================================
 * Player Damage & Death
 * ========================================================================== */
static void kill_player(PhoenixGame *g) {
    if (!g->player_alive || g->invuln_timer > 0.0f || g->shield_active) return;

    g->player_alive = false;
    g->shield_active = false;
    audio_set_shield_hum(g->audio, false);
    audio_play_sfx(g->audio, SFX_PLAYER_DIE);
    spawn_explosion(g, g->player_x, PLAYER_Y, 26, COL_WHITE, COL_ORANGE, 1.15f);
    spawn_explosion(g, g->player_x, PLAYER_Y, 14, COL_RED, COL_YELLOW, 0.75f);

    g->lives--;
    g->state = STATE_PLAYER_DEAD;
    g->state_timer = 1.9f;
}

/* ============================================================================
 * Update Subsystems
 * ========================================================================== */
static void update_stars_and_fx(PhoenixGame *g, float dt) {
    for (int i = 0; i < NUM_STARS; i++) {
        g->stars[i].y += g->stars[i].speed * dt;
        if (g->stars[i].y >= PLAY_H) {
            g->stars[i].y -= PLAY_H;
            g->stars[i].x = rng_float(g, 1.0f, (float)(PLAY_W - 2));
        }
        g->stars[i].twinkle += (uint8_t)(dt * 180.0f);
    }

    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!g->particles[i].active) continue;
        g->particles[i].x += g->particles[i].vx * dt;
        g->particles[i].y += g->particles[i].vy * dt;
        g->particles[i].vx *= (1.0f - 1.2f * dt);
        g->particles[i].vy *= (1.0f - 1.2f * dt);
        g->particles[i].life -= dt;
        if (g->particles[i].life <= 0.0f) g->particles[i].active = false;
    }

    for (int i = 0; i < MAX_POPUPS; i++) {
        if (!g->popups[i].active) continue;
        g->popups[i].y -= 10.0f * dt;
        g->popups[i].timer -= dt;
        if (g->popups[i].timer <= 0.0f) g->popups[i].active = false;
    }
}

static void update_player(PhoenixGame *g, const InputState *in, float dt) {
    if (!g->player_alive) return;

    if (g->invuln_timer > 0.0f) {
        g->invuln_timer -= dt;
        if (g->invuln_timer < 0.0f) g->invuln_timer = 0.0f;
    }

    /* Faithful Deflector Shield:
     * - Immobile while active (2.2s)
     * - Destroys touching diving birds and missiles
     * - 5.0s cooldown after dropping */
    if (g->shield_active) {
        g->shield_timer -= dt;
        if (g->shield_timer <= 0.0f) {
            g->shield_active = false;
            g->shield_timer = 0.0f;
            g->shield_cooldown = SHIELD_COOLDOWN;
            audio_set_shield_hum(g->audio, false);
        }
    } else {
        if (g->shield_cooldown > 0.0f) {
            g->shield_cooldown -= dt;
            if (g->shield_cooldown < 0.0f) g->shield_cooldown = 0.0f;
        }
        if (in->shield_pressed && g->shield_cooldown <= 0.0f) {
            g->shield_active = true;
            g->shield_timer = SHIELD_DURATION;
            audio_set_shield_hum(g->audio, true);
        }
    }

    /* Movement disabled while shield is active (100% authentic arcade rule!) */
    if (!g->shield_active) {
        if (in->left)  g->player_x -= PLAYER_SPEED * dt;
        if (in->right) g->player_x += PLAYER_SPEED * dt;
        if (g->player_x < 10.0f) g->player_x = 10.0f;
        if (g->player_x > PLAY_W - 11.0f) g->player_x = PLAY_W - 11.0f;
    }

    /* Laser Firing — Stage 2 has iconic "Fast Bullets" & multi-shot cadence! */
    if (g->fire_cooldown > 0.0f) g->fire_cooldown -= dt;

    int max_shots = (g->stage == 1) ? 1 : 2;
    float shot_speed = (g->stage == 2) ? 265.0f : 215.0f;
    float min_cd = (g->stage == 2) ? 0.14f : 0.19f;

    if ((in->fire_pressed || in->fire) && g->fire_cooldown <= 0.0f) {
        int active_cnt = 0;
        int free_slot = -1;
        for (int i = 0; i < MAX_PLAYER_SHOTS; i++) {
            if (g->pshots[i].active) active_cnt++;
            else if (free_slot < 0) free_slot = i;
        }
        if (active_cnt < max_shots && free_slot >= 0) {
            g->pshots[free_slot].active = true;
            g->pshots[free_slot].x = g->player_x;
            g->pshots[free_slot].y = PLAYER_Y - 7.0f;
            g->pshots[free_slot].vy = -shot_speed;
            g->fire_cooldown = min_cd;
            audio_play_sfx(g->audio, SFX_LASER);
        }
    }
}

static void update_small_birds(PhoenixGame *g, float dt, bool is_boss_escort) {
    float diff = 1.0f + (float)(g->loop - 1) * 0.22f;
    float stage_spd = (g->stage == 2) ? 1.32f : 1.0f;

    /* Formation drift */
    g->form_phase += dt * 2.2f * stage_spd;
    g->form_x += g->form_dir * 26.0f * stage_spd * diff * dt;
    if (g->form_x > PLAY_W - 94.0f) { g->form_x = PLAY_W - 94.0f; g->form_dir = -1.0f; }
    if (g->form_x < 94.0f)          { g->form_x = 94.0f;          g->form_dir =  1.0f; }

    int alive_count = 0;
    int diving_count = 0;
    for (int i = 0; i < MAX_SMALL_BIRDS; i++) {
        if (g->sbirds[i].active) {
            alive_count++;
            if (g->sbirds[i].mode != SBIRD_FORMATION) diving_count++;
        }
    }

    /* Dispatch swooping divers (classic Phoenix: when <5 remain, aggressive ambush!) */
    int max_divers = is_boss_escort ? 4 : ((alive_count < 5) ? 4 : (g->stage == 2 ? 3 : 2));
    if (!is_boss_escort) {
        g->dive_dispatch_cd -= dt;
        if (g->dive_dispatch_cd <= 0.0f && diving_count < max_divers && alive_count > 0) {
            int candidates[MAX_SMALL_BIRDS];
            int ncand = 0;
            for (int i = 0; i < MAX_SMALL_BIRDS; i++) {
                if (g->sbirds[i].active && g->sbirds[i].mode == SBIRD_FORMATION) {
                    candidates[ncand++] = i;
                }
            }
            if (ncand > 0) {
                int pick = candidates[rng_next(g) % (uint32_t)ncand];
                SmallBird *b = &g->sbirds[pick];
                b->mode = SBIRD_DIVING;
                b->dive_t = 0.0f;
                b->start_x = b->x;
                b->start_y = b->y;
                b->target_x = g->player_x + rng_float(g, -22.0f, 22.0f);
                b->dive_dir = (b->x < g->player_x) ? 1.0f : -1.0f;
                audio_play_sfx(g->audio, SFX_DIVE_SQUAWK);
            }
            g->dive_dispatch_cd = rng_float(g, 0.75f, 1.75f) / (stage_spd * diff);
        }
    }

    for (int i = 0; i < MAX_SMALL_BIRDS; i++) {
        SmallBird *b = &g->sbirds[i];
        if (!b->active) continue;
        b->anim_t += dt * (b->mode == SBIRD_FORMATION ? 5.0f : 11.0f);

        float home_x = g->form_x + b->form_ox;
        float home_y = b->form_oy + sinf(g->form_phase + (float)b->slot * 0.55f) * 3.5f;

        if (b->mode == SBIRD_FORMATION) {
            /* Smoothly settle into formation */
            b->x += (home_x - b->x) * fminf(1.0f, dt * 6.0f);
            b->y += (home_y - b->y) * fminf(1.0f, dt * 4.5f);
        } else if (b->mode == SBIRD_DIVING) {
            b->dive_t += dt * (0.58f * stage_spd * diff);
            float t = b->dive_t;
            /* Swooping curved Phoenix dive toward player with sinusoidal weave */
            float swirl = sinf(t * (float)M_PI * 2.2f) * (28.0f * b->dive_dir);
            b->x = b->start_x + (b->target_x - b->start_x) * fminf(t * 1.1f, 1.0f) + swirl;
            b->y = b->start_y + sinf(t * (float)M_PI * 0.85f) * (PLAYER_Y - b->start_y + 6.0f);

            if (b->x < 8.0f) b->x = 8.0f;
            if (b->x > PLAY_W - 9.0f) b->x = PLAY_W - 9.0f;

            if (t >= 1.15f) {
                /* Classic Phoenix: last few birds lurk horizontally near bottom! */
                if (!is_boss_escort && alive_count < 5 && (rng_next(g) & 1u)) {
                    b->mode = SBIRD_LURKING;
                    b->dive_t = 0.0f;
                    b->dive_dir = (b->x < g->player_x) ? 1.0f : -1.0f;
                } else if (is_boss_escort) {
                    /* Escort birds loop back up around Mothership flanks */
                    b->start_x = b->x;
                    b->start_y = 48.0f + rng_float(g, 0.0f, 16.0f);
                    b->y = b->start_y;
                    b->target_x = g->player_x;
                    b->dive_t = 0.0f;
                    b->dive_dir = -b->dive_dir;
                } else {
                    b->mode = SBIRD_RETURNING;
                }
            }
        } else if (b->mode == SBIRD_LURKING) {
            /* Signature Phoenix bottom-lurker ambush near player! */
            b->dive_t += dt;
            b->x += b->dive_dir * (76.0f * diff) * dt;
            b->y = PLAYER_Y - 12.0f + sinf(b->dive_t * 10.0f) * 4.0f;
            if (b->x < 10.0f) { b->x = 10.0f; b->dive_dir = 1.0f; }
            if (b->x > PLAY_W - 11.0f) { b->x = PLAY_W - 11.0f; b->dive_dir = -1.0f; }
            if (b->dive_t > 2.2f) {
                b->mode = SBIRD_RETURNING;
            }
        } else if (b->mode == SBIRD_RETURNING) {
            float dx = home_x - b->x;
            float dy = home_y - b->y;
            float dist = sqrtf(dx * dx + dy * dy);
            float spd = 115.0f * diff;
            if (dist < 4.0f) {
                b->x = home_x;
                b->y = home_y;
                b->mode = SBIRD_FORMATION;
            } else {
                b->x += (dx / dist) * spd * dt;
                b->y += (dy / dist) * spd * dt;
            }
        }

        /* Bird firing */
        b->shoot_cd -= dt;
        if (b->shoot_cd <= 0.0f && b->y < PLAYER_Y - 22.0f && b->y > 8.0f) {
            float shot_vy = (g->stage == 2 ? 105.0f : 84.0f) * diff;
            float aim_vx = 0.0f;
            if (b->mode != SBIRD_FORMATION) {
                float dx = g->player_x - b->x;
                aim_vx = fmaxf(-38.0f, fminf(38.0f, dx * 0.35f));
            }
            spawn_enemy_shot(g, b->x, b->y + 5.0f, aim_vx, shot_vy, (g->stage == 2) ? 1 : 0);
            b->shoot_cd = rng_float(g, 3.0f, 7.6f) / (stage_spd * diff);
        }

        /* Player collision / Deflector Shield zap! */
        if (g->player_alive) {
            float dx = fabsf(b->x - g->player_x);
            float dy = fabsf(b->y - PLAYER_Y);
            if (g->shield_active && dx < 16.0f && dy < 15.0f) {
                /* Shield zaps diving bird! */
                b->active = false;
                uint32_t pts = (b->mode == SBIRD_FORMATION) ? 80u : 200u;
                add_score(g, pts, b->x, b->y, COL_CYAN);
                spawn_explosion(g, b->x, b->y, 14, COL_CYAN, COL_WHITE, 1.0f);
                audio_play_sfx(g->audio, SFX_BIRD_KILL);
                continue;
            } else if (!g->shield_active && dx < 9.0f && dy < 8.0f) {
                b->active = false;
                kill_player(g);
            }
        }
    }
}

static void update_giant_birds(PhoenixGame *g, float dt) {
    float diff = 1.0f + (float)(g->loop - 1) * 0.22f;
    float s4 = (g->stage == 4) ? 1.25f : 1.0f;

    for (int i = 0; i < MAX_GIANT_BIRDS; i++) {
        GiantBird *gb = &g->gbirds[i];
        if (!gb->active) continue;

        gb->anim_t += dt * (gb->diving ? 10.0f : 5.5f);
        gb->phase += dt * 2.6f * s4;

        if (gb->state == GBIRD_EGG) {
            /* Eggs veer back and forth across the upper screen */
            gb->x += gb->vx * dt;
            gb->y = gb->base_y + sinf(gb->phase) * 7.0f;
            if (gb->x < 14.0f) { gb->x = 14.0f; gb->vx = fabsf(gb->vx); }
            if (gb->x > PLAY_W - 15.0f) { gb->x = PLAY_W - 15.0f; gb->vx = -fabsf(gb->vx); }

            gb->hatch_timer -= dt;
            if (gb->hatch_timer <= 0.45f) {
                gb->state = GBIRD_HATCHING;
                audio_play_sfx(g->audio, SFX_EGG_HATCH);
            }
        } else if (gb->state == GBIRD_HATCHING) {
            gb->x += gb->vx * 0.4f * dt;
            gb->hatch_timer -= dt;
            if (gb->hatch_timer <= 0.0f) {
                gb->state = GBIRD_FLYING;
                gb->left_wing = true;
                gb->right_wing = true;
                spawn_explosion(g, gb->x, gb->y, 8, COL_YELLOW, COL_WHITE, 0.55f);
            }
        } else if (gb->state == GBIRD_REJUVENATING) {
            /* True to the Phoenix myth & 1980 arcade: wingless bird curls into glowing egg and regrows! */
            gb->rejuv_timer -= dt;
            gb->x += gb->vx * 0.5f * dt;
            if (gb->x < 16.0f) { gb->x = 16.0f; gb->vx = fabsf(gb->vx); }
            if (gb->x > PLAY_W - 17.0f) { gb->x = PLAY_W - 17.0f; gb->vx = -fabsf(gb->vx); }
            if (gb->rejuv_timer <= 0.0f) {
                gb->state = GBIRD_FLYING;
                gb->left_wing = true;
                gb->right_wing = true;
                gb->left_regen_timer = 0.0f;
                gb->right_regen_timer = 0.0f;
                audio_play_sfx(g->audio, SFX_EGG_HATCH);
            }
        } else {
            /* GBIRD_FLYING */
            /* Faithful Wing Regeneration! */
            if (!gb->left_wing) {
                gb->left_regen_timer -= dt;
                if (gb->left_regen_timer <= 0.0f) gb->left_wing = true;
            }
            if (!gb->right_wing) {
                gb->right_regen_timer -= dt;
                if (gb->right_regen_timer <= 0.0f) gb->right_wing = true;
            }
            if (!gb->left_wing && !gb->right_wing) {
                gb->state = GBIRD_REJUVENATING;
                gb->rejuv_timer = 1.45f / s4;
                gb->diving = false;
                continue;
            }

            /* Horizontal weaving & periodic swooping dives */
            if (!gb->diving) {
                gb->x += gb->vx * dt;
                gb->y += (gb->base_y + sinf(gb->phase) * 11.0f - gb->y) * fminf(1.0f, dt * 4.0f);
                if (gb->x < 18.0f) { gb->x = 18.0f; gb->vx = fabsf(gb->vx); }
                if (gb->x > PLAY_W - 19.0f) { gb->x = PLAY_W - 19.0f; gb->vx = -fabsf(gb->vx); }

                gb->dive_timer -= dt;
                if (gb->dive_timer <= 0.0f) {
                    gb->diving = true;
                    gb->vy = (54.0f * s4 * diff);
                    audio_play_sfx(g->audio, SFX_DIVE_SQUAWK);
                }
            } else {
                gb->x += gb->vx * 1.15f * dt;
                gb->y += gb->vy * dt;
                if (gb->x < 16.0f) { gb->x = 16.0f; gb->vx = fabsf(gb->vx); }
                if (gb->x > PLAY_W - 17.0f) { gb->x = PLAY_W - 17.0f; gb->vx = -fabsf(gb->vx); }
                if (gb->y > PLAYER_Y - 14.0f) {
                    gb->vy = -fabsf(gb->vy) * 1.15f; /* Swoop back up! */
                }
                if (gb->vy < 0.0f && gb->y <= gb->base_y) {
                    gb->diving = false;
                    gb->dive_timer = rng_float(g, 2.2f, 4.8f) / (s4 * diff);
                }
            }

            /* Giant Phoenix energy fire */
            gb->shoot_cd -= dt;
            if (gb->shoot_cd <= 0.0f && gb->y < PLAYER_Y - 20.0f) {
                float shot_vy = 92.0f * s4 * diff;
                float aim_vx = fmaxf(-28.0f, fminf(28.0f, (g->player_x - gb->x) * 0.22f));
                spawn_enemy_shot(g, gb->x, gb->y + 7.0f, aim_vx, shot_vy, (g->stage == 4) ? 1 : 0);
                gb->shoot_cd = rng_float(g, 2.6f, 5.8f) / (s4 * diff);
            }
        }

        /* Player collision / Deflector Shield zap */
        if (g->player_alive) {
            float half_w = (gb->state == GBIRD_FLYING) ? 12.0f : 6.0f;
            float dx = fabsf(gb->x - g->player_x);
            float dy = fabsf(gb->y - PLAYER_Y);
            if (g->shield_active && dx < (half_w + 10.0f) && dy < 15.0f) {
                gb->active = false;
                uint32_t pts = (gb->state == GBIRD_FLYING) ? 400u : 100u;
                add_score(g, pts, gb->x, gb->y, COL_CYAN);
                spawn_explosion(g, gb->x, gb->y, 18, COL_CYAN, COL_YELLOW, 1.1f);
                audio_play_sfx(g->audio, SFX_BIRD_KILL);
            } else if (!g->shield_active && dx < (half_w + 2.0f) && dy < 9.0f) {
                kill_player(g);
            }
        }
    }
}

static void update_mothership(PhoenixGame *g, float dt) {
    Mothership *m = &g->boss;
    if (!m->active) return;

    m->anim_t += dt;

    if (m->dying) {
        m->death_timer -= dt;
        /* Multi-burst dramatic arcade Mothership explosion! */
        if (((int)(m->death_timer * 20.0f) % 2) == 0 && rng_next(g) % 3 == 0) {
            float ex = m->x + rng_float(g, 8.0f, (float)(BOSS_COLS * BOSS_TILE_W - 8));
            float ey = m->y + rng_float(g, 2.0f, 34.0f);
            spawn_explosion(g, ex, ey, 10, COL_YELLOW, COL_RED, 1.25f);
        }
        if (m->death_timer <= 0.0f) {
            m->active = false;
            audio_set_mothership_drone(g->audio, false);
            g->state = STATE_STAGE_CLEAR;
            g->state_timer = 3.2f;
            /* Iconic Beethoven "Fur Elise" fanfare upon defeating the Mothership! */
            audio_play_music(g->audio, MUSIC_FUR_ELISE);
        }
        return;
    }

    float boss_w = (float)(BOSS_COLS * BOSS_TILE_W);
    /* Horizontal sway + relentless slow descent toward player! */
    m->x += m->vx * dt;
    if (m->x < 6.0f) { m->x = 6.0f; m->vx = fabsf(m->vx); }
    if (m->x + boss_w > PLAY_W - 6.0f) { m->x = PLAY_W - 6.0f - boss_w; m->vx = -fabsf(m->vx); }

    m->y += m->descend_speed * dt;

    /* Rotating purple/cyan conveyor shield belt */
    m->belt_offset += m->belt_speed * dt;
    float belt_wrap = (float)(BOSS_BELT_SEGS * BOSS_TILE_W);
    if (m->belt_offset >= belt_wrap) m->belt_offset -= belt_wrap;

    /* Crush check if Mothership reaches the player! */
    float hull_bottom = m->y + 34.0f;
    if (g->player_alive && hull_bottom >= PLAYER_Y - 5.0f) {
        /* Push Mothership back slightly after crushing player so respawn is fair */
        m->y -= 26.0f;
        if (m->y < 14.0f) m->y = 14.0f;
        g->shield_active = false;
        audio_set_shield_hum(g->audio, false);
        kill_player(g);
    }

    /* Mothership Turret Missiles */
    m->shoot_cd -= dt;
    if (m->shoot_cd <= 0.0f) {
        int col = (int)(rng_next(g) % BOSS_COLS);
        float sx = m->x + (float)col * BOSS_TILE_W + 4.0f;
        float sy = m->y + 33.0f;
        float diff = 1.0f + (float)(g->loop - 1) * 0.2f;
        spawn_enemy_shot(g, sx, sy, 0.0f, 96.0f * diff, 2);
        m->shoot_cd = rng_float(g, 0.45f, 1.05f) / diff;
    }

    /* Respawn Escort Small Birds periodically */
    m->escort_cd -= dt;
    if (m->escort_cd <= 0.0f) {
        int active_escorts = 0;
        int free_slot = -1;
        for (int i = 0; i < 6; i++) {
            if (g->sbirds[i].active) active_escorts++;
            else if (free_slot < 0) free_slot = i;
        }
        if (active_escorts < 4 && free_slot >= 0) {
            SmallBird *b = &g->sbirds[free_slot];
            bool from_left = (rng_next(g) & 1u) != 0;
            b->active = true;
            b->slot = free_slot;
            b->row = 0;
            b->x = from_left ? 14.0f : (float)(PLAY_W - 14);
            b->y = fminf(m->y + 38.0f, 96.0f);
            b->start_x = b->x;
            b->start_y = b->y;
            b->target_x = g->player_x;
            b->mode = SBIRD_DIVING;
            b->dive_t = 0.0f;
            b->dive_dir = from_left ? 1.0f : -1.0f;
            b->shoot_cd = rng_float(g, 1.8f, 4.4f);
            audio_play_sfx(g->audio, SFX_DIVE_SQUAWK);
        }
        m->escort_cd = 2.8f;
    }

    /* Update active escort birds */
    update_small_birds(g, dt, true);
}

static void update_projectiles(PhoenixGame *g, float dt) {
    /* Player Lasers */
    for (int i = 0; i < MAX_PLAYER_SHOTS; i++) {
        PlayerShot *s = &g->pshots[i];
        if (!s->active) continue;
        s->y += s->vy * dt;
        if (s->y < -4.0f) {
            s->active = false;
            continue;
        }

        /* Hit Small Birds (Stages 1, 2, or Stage 5 Escorts) */
        for (int b = 0; b < MAX_SMALL_BIRDS && s->active; b++) {
            SmallBird *sb = &g->sbirds[b];
            if (!sb->active) continue;
            if (fabsf(s->x - sb->x) <= 7.5f && fabsf(s->y - sb->y) <= 6.5f) {
                s->active = false;
                sb->active = false;
                uint32_t pts = 40u;
                if (sb->mode != SBIRD_FORMATION) pts = 200u;
                else if (sb->row == 0) pts = 80u;
                else pts = 40u;
                add_score(g, pts, sb->x, sb->y, (pts >= 200u) ? COL_YELLOW : COL_WHITE);
                spawn_explosion(g, sb->x, sb->y, 14,
                                (g->stage == 2) ? COL_MAGENTA : COL_YELLOW, COL_RED, 1.0f);
                audio_play_sfx(g->audio, SFX_BIRD_KILL);
            }
        }

        /* Hit Giant Phoenixes / Eggs (Stages 3 & 4) — FAITHFUL 3-PART HITBOX! */
        for (int b = 0; b < MAX_GIANT_BIRDS && s->active; b++) {
            GiantBird *gb = &g->gbirds[b];
            if (!gb->active) continue;

            if (gb->state == GBIRD_EGG || gb->state == GBIRD_HATCHING || gb->state == GBIRD_REJUVENATING) {
                if (fabsf(s->x - gb->x) <= 6.5f && fabsf(s->y - gb->y) <= 7.0f) {
                    s->active = false;
                    gb->active = false;
                    uint32_t pts = (gb->state == GBIRD_EGG) ? 50u : 100u;
                    add_score(g, pts, gb->x, gb->y, COL_CYAN);
                    spawn_explosion(g, gb->x, gb->y, 14, COL_WHITE, COL_YELLOW, 0.9f);
                    audio_play_sfx(g->audio, SFX_BIRD_KILL);
                }
            } else {
                /* Flying Giant Phoenix: Center Body = KILL, Left/Right Wing = SHEAR WING! */
                float dx = s->x - gb->x;
                float dy = fabsf(s->y - gb->y);
                if (dy <= 7.5f) {
                    if (fabsf(dx) <= 4.5f) {
                        /* Direct hit on CENTER BODY -> Destroy Giant Phoenix! */
                        s->active = false;
                        gb->active = false;
                        uint32_t pts = gb->diving ? (gb->y > 105.0f ? 800u : 400u) : 200u;
                        add_score(g, pts, gb->x, gb->y, COL_GOLD);
                        spawn_explosion(g, gb->x, gb->y, 22,
                                        (g->stage == 4) ? COL_PINK : COL_CYAN, COL_YELLOW, 1.2f);
                        audio_play_sfx(g->audio, SFX_BIRD_KILL);
                    } else if (dx < -4.5f && dx >= -15.0f && gb->left_wing) {
                        /* Shot off LEFT WING! (will regenerate if body survives!) */
                        s->active = false;
                        gb->left_wing = false;
                        gb->left_regen_timer = (g->stage == 4) ? 2.8f : 3.6f;
                        add_score(g, 50u, gb->x - 9.0f, gb->y, COL_SKY);
                        spawn_explosion(g, gb->x - 9.0f, gb->y, 8, COL_WHITE, COL_CYAN, 0.7f);
                        audio_play_sfx(g->audio, SFX_WING_CLIP);
                    } else if (dx > 4.5f && dx <= 15.0f && gb->right_wing) {
                        /* Shot off RIGHT WING! */
                        s->active = false;
                        gb->right_wing = false;
                        gb->right_regen_timer = (g->stage == 4) ? 2.8f : 3.6f;
                        add_score(g, 50u, gb->x + 9.0f, gb->y, COL_SKY);
                        spawn_explosion(g, gb->x + 9.0f, gb->y, 8, COL_WHITE, COL_CYAN, 0.7f);
                        audio_play_sfx(g->audio, SFX_WING_CLIP);
                    }
                }
            }
        }

        /* Hit Mothership (Stage 5) — Outer Hull -> Rotating Conveyor Belt -> Alien Commander! */
        if (s->active && g->boss.active && !g->boss.dying) {
            Mothership *m = &g->boss;
            float rx = s->x - m->x;
            float ry = s->y - m->y;
            float boss_w = (float)(BOSS_COLS * BOSS_TILE_W);

            if (rx >= 0.0f && rx < boss_w && ry >= 0.0f && ry < 35.0f) {
                int col = (int)(rx / BOSS_TILE_W);
                if (col < 0) col = 0;
                if (col >= BOSS_COLS) col = BOSS_COLS - 1;

                /* Layer 1 (Bottommost): Outer Armored Hull Rows (y: 24..34) */
                if (ry >= 29.0f && ry < 34.0f && m->hull[1][col]) {
                    m->hull[1][col] = 0;
                    s->active = false;
                    add_score(g, 20u, s->x, s->y, COL_LIME);
                    spawn_explosion(g, s->x, s->y, 6, COL_GREEN, COL_YELLOW, 0.65f);
                    audio_play_sfx(g->audio, SFX_MOTHERSHIP_HIT);
                } else if (ry >= 24.0f && ry < 29.0f && m->hull[0][col]) {
                    m->hull[0][col] = 0;
                    s->active = false;
                    add_score(g, 20u, s->x, s->y, COL_LIME);
                    spawn_explosion(g, s->x, s->y, 6, COL_ORANGE, COL_YELLOW, 0.65f);
                    audio_play_sfx(g->audio, SFX_MOTHERSHIP_HIT);
                }
                /* Layer 2 (Middle): Rotating Purple/Cyan Conveyor Shield Belt (y: 18..23) */
                else if (ry >= 18.0f && ry < 24.0f) {
                    float belt_wrap = (float)(BOSS_BELT_SEGS * BOSS_TILE_W);
                    float bx = fmodf(rx + m->belt_offset, belt_wrap);
                    if (bx < 0.0f) bx += belt_wrap;
                    int seg = (int)(bx / BOSS_TILE_W) % BOSS_BELT_SEGS;
                    if (m->belt[seg]) {
                        m->belt[seg] = 0;
                        s->active = false;
                        add_score(g, 40u, s->x, s->y, COL_MAGENTA);
                        spawn_explosion(g, s->x, s->y, 7, COL_MAGENTA, COL_CYAN, 0.7f);
                        audio_play_sfx(g->audio, SFX_MOTHERSHIP_HIT);
                    }
                }
                /* Layer 3 (Core): Alien Commander in Central Cockpit (x: center +/- 9, y: 6..17) */
                else if (ry >= 5.0f && ry < 18.0f) {
                    float cx = boss_w * 0.5f;
                    if (fabsf(rx - cx) <= 9.0f && m->commander_alive) {
                        /* DIRECT HIT ON THE MOTHERSHIP COMMANDER!! */
                        s->active = false;
                        m->commander_alive = false;
                        m->dying = true;
                        m->death_timer = 2.0f;

                        /* Clear remaining escort birds & enemy shots */
                        for (int k = 0; k < MAX_SMALL_BIRDS; k++) g->sbirds[k].active = false;
                        for (int k = 0; k < MAX_ENEMY_SHOTS; k++) g->eshots[k].active = false;

                        /* Authentic 1,000 - 9,000 point Mothership bonus (higher if killed high!) */
                        uint32_t bonus = 1000u + (uint32_t)fmaxf(0.0f, (110.0f - m->y) * 50.0f);
                        bonus = (bonus / 500u) * 500u + (uint32_t)(g->loop - 1) * 1000u;
                        if (bonus > 9000u) bonus = 9000u;
                        add_score(g, bonus, m->x + cx, m->y + 12.0f, COL_YELLOW);
                        spawn_explosion(g, m->x + cx, m->y + 12.0f, 34, COL_WHITE, COL_RED, 1.5f);
                        audio_play_sfx(g->audio, SFX_MOTHERSHIP_EXPLODE);
                    } else if (m->upper_hull[col]) {
                        /* Hit side upper armor canopy (absorbs shot) */
                        s->active = false;
                        spawn_explosion(g, s->x, s->y, 4, COL_RED, COL_ORANGE, 0.5f);
                        audio_play_sfx(g->audio, SFX_MOTHERSHIP_HIT);
                    }
                }
            }
        }
    }

    /* Enemy Projectiles */
    for (int i = 0; i < MAX_ENEMY_SHOTS; i++) {
        EnemyShot *e = &g->eshots[i];
        if (!e->active) continue;
        e->x += e->vx * dt;
        e->y += e->vy * dt;
        if (e->y > PLAY_H + 4.0f || e->x < -4.0f || e->x > PLAY_W + 4.0f) {
            e->active = false;
            continue;
        }
        if (g->player_alive) {
            float dx = fabsf(e->x - g->player_x);
            float dy = fabsf(e->y - PLAYER_Y);
            if (g->shield_active && dx < 14.0f && dy < 14.0f) {
                /* Shield vaporizes incoming enemy shot! */
                e->active = false;
                spawn_explosion(g, e->x, e->y, 5, COL_CYAN, COL_WHITE, 0.55f);
            } else if (!g->shield_active && dx < 6.5f && dy < 6.0f) {
                e->active = false;
                kill_player(g);
            }
        }
    }
}

static bool stage_enemies_cleared(const PhoenixGame *g) {
    if (g->stage == 1 || g->stage == 2) {
        for (int i = 0; i < MAX_SMALL_BIRDS; i++) {
            if (g->sbirds[i].active) return false;
        }
        return true;
    } else if (g->stage == 3 || g->stage == 4) {
        for (int i = 0; i < MAX_GIANT_BIRDS; i++) {
            if (g->gbirds[i].active) return false;
        }
        return true;
    }
    return false; /* Stage 5 transitions via Mothership death_timer */
}

/* ============================================================================
 * Main Tick
 * ========================================================================== */
void game_update(PhoenixGame *g, const InputState *in, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    g->global_time += dt;

    if (in->mute_pressed) {
        audio_toggle_mute(g->audio);
    }
    if (in->help_pressed) {
        g->show_help = !g->show_help;
    }
    if (g->show_help) {
        if (in->esc_pressed || in->start_pressed) g->show_help = false;
        return;
    }

    if (g->state == STATE_PLAYING || g->state == STATE_STAGE_INTRO) {
        if (in->pause_pressed) {
            g->paused = !g->paused;
            audio_set_shield_hum(g->audio, g->paused ? false : g->shield_active);
            audio_set_mothership_drone(g->audio, g->paused ? false : (g->stage == 5 && g->boss.active && !g->boss.dying));
        }
        if (g->paused) {
            if (in->esc_pressed) {
                g->paused = false;
                audio_set_shield_hum(g->audio, false);
                audio_set_mothership_drone(g->audio, false);
                g->state = STATE_TITLE;
            }
            return;
        }
    }

    update_stars_and_fx(g, dt);

    switch (g->state) {
        case STATE_TITLE:
            if (in->start_pressed || in->fire_pressed) {
                game_start_new(g);
            }
            break;

        case STATE_STAGE_INTRO:
            update_player(g, in, dt);
            g->state_timer -= dt;
            if (g->state_timer <= 0.0f) {
                g->state = STATE_PLAYING;
            }
            break;

        case STATE_PLAYING:
            update_player(g, in, dt);
            if (g->stage == 1 || g->stage == 2) {
                update_small_birds(g, dt, false);
            } else if (g->stage == 3 || g->stage == 4) {
                update_giant_birds(g, dt);
            } else {
                update_mothership(g, dt);
            }
            update_projectiles(g, dt);

            if (g->state == STATE_PLAYING && stage_enemies_cleared(g)) {
                g->state = STATE_STAGE_CLEAR;
                g->state_timer = 1.65f;
                g->shield_active = false;
                audio_set_shield_hum(g->audio, false);
            }
            break;

        case STATE_PLAYER_DEAD:
            g->state_timer -= dt;
            /* Keep enemy shots drifting out cleanly */
            for (int i = 0; i < MAX_ENEMY_SHOTS; i++) {
                if (g->eshots[i].active) {
                    g->eshots[i].y += g->eshots[i].vy * dt;
                    if (g->eshots[i].y > PLAY_H + 4.0f) g->eshots[i].active = false;
                }
            }
            if (g->state_timer <= 0.0f) {
                if (g->lives <= 0) {
                    g->state = STATE_GAME_OVER;
                    g->state_timer = 0.0f;
                    audio_set_mothership_drone(g->audio, false);
                    platform_save_highscore(g->high_score);
                } else {
                    g->player_x = PLAY_W * 0.5f;
                    g->player_alive = true;
                    g->invuln_timer = 2.0f;
                    g->shield_cooldown = 0.0f;
                    memset(g->eshots, 0, sizeof(g->eshots));
                    g->state = STATE_PLAYING;
                }
            }
            break;

        case STATE_STAGE_CLEAR:
            g->state_timer -= dt;
            if (g->state_timer <= 0.0f) {
                int next_stage = g->stage + 1;
                int next_loop = g->loop;
                if (next_stage > 5) {
                    next_stage = 1;
                    next_loop++;
                }
                g->shield_cooldown = 0.0f;
                game_load_stage(g, next_stage, next_loop);
            }
            break;

        case STATE_GAME_OVER:
            g->state_timer += dt;
            if (g->state_timer > 0.6f && (in->start_pressed || in->fire_pressed)) {
                game_start_new(g);
            } else if (in->esc_pressed) {
                g->state = STATE_TITLE;
            }
            break;
    }
}

/* ============================================================================
 * Renderer (Crisp 320x170 RGB565 Arcade Display)
 * ========================================================================== */
static void render_mothership(const PhoenixGame *g, Framebuffer *fb) {
    const Mothership *m = &g->boss;
    if (!m->active) return;

    int bx = (int)m->x;
    int by = (int)m->y;
    int boss_w = BOSS_COLS * BOSS_TILE_W;

    /* Upper fortress crown & cockpit canopy */
    for (int c = 0; c < BOSS_COLS; c++) {
        if (!m->upper_hull[c]) continue;
        int tx = bx + c * BOSS_TILE_W;
        /* Central cockpit alcove is open around the Alien Commander */
        if (c >= 9 && c <= 11) {
            gfx_rect(fb, tx, by + 1, BOSS_TILE_W, 4, COL_RED);
            gfx_hline(fb, tx, by, BOSS_TILE_W, COL_YELLOW);
        } else {
            uint16_t col = ((c & 1) == 0) ? COL_ROYAL_BLUE : COL_BLUE;
            gfx_rect(fb, tx, by + 4, BOSS_TILE_W - 1, 13, col);
            gfx_hline(fb, tx, by + 4, BOSS_TILE_W - 1, COL_CYAN);
            gfx_rect(fb, tx + 2, by + 8, 3, 3, COL_YELLOW);
        }
    }

    /* Cockpit interior frame + Alien Commander! */
    int cx = bx + boss_w / 2;
    gfx_rect(fb, cx - 10, by + 5, 20, 13, COL_DEEP_BLUE);
    if (m->commander_alive) {
        int frame = ((int)(m->anim_t * 5.0f)) & 1;
        gfx_sprite_ascii(fb, cx - 7, by + 6,
                         frame ? SPR_BOSS_PILOT_1 : SPR_BOSS_PILOT_0,
                         14, 11, PAL_BOSS_PILOT, false);
    }

    /* Rotating Purple/Cyan Energy Conveyor Shield Belt (y + 18..23) */
    int belt_y = by + 18;
    gfx_hline(fb, bx + 4, belt_y - 1, boss_w - 8, COL_DARK_GRAY);
    gfx_hline(fb, bx + 4, belt_y + 5, boss_w - 8, COL_DARK_GRAY);

    float belt_wrap = (float)(BOSS_BELT_SEGS * BOSS_TILE_W);
    for (int px = 0; px < boss_w; px++) {
        float sx = fmodf((float)px + m->belt_offset, belt_wrap);
        if (sx < 0.0f) sx += belt_wrap;
        int seg = ((int)(sx / BOSS_TILE_W)) % BOSS_BELT_SEGS;
        int local_x = ((int)sx) % BOSS_TILE_W;
        if (m->belt[seg] && local_x < BOSS_TILE_W - 1) {
            uint16_t c_top = (seg & 1) ? COL_MAGENTA : COL_PURPLE;
            uint16_t c_mid = (local_x == 3) ? COL_WHITE : COL_CYAN;
            gfx_pixel(fb, bx + px, belt_y + 0, c_top);
            gfx_pixel(fb, bx + px, belt_y + 1, c_mid);
            gfx_pixel(fb, bx + px, belt_y + 2, c_top);
            gfx_pixel(fb, bx + px, belt_y + 3, c_mid);
            gfx_pixel(fb, bx + px, belt_y + 4, c_top);
        }
    }

    /* Bottom Destructible Armored Hull (2 rows: y + 24..33) */
    for (int r = 0; r < BOSS_HULL_ROWS; r++) {
        for (int c = 0; c < BOSS_COLS; c++) {
            if (!m->hull[r][c]) continue;
            int tx = bx + c * BOSS_TILE_W;
            int ty = by + 24 + r * BOSS_TILE_H;
            uint16_t fill = (r == 0) ? COL_ORANGE : COL_GREEN;
            uint16_t hi   = (r == 0) ? COL_YELLOW : COL_LIME;
            gfx_rect(fb, tx, ty, BOSS_TILE_W - 1, BOSS_TILE_H - 1, fill);
            gfx_hline(fb, tx, ty, BOSS_TILE_W - 1, hi);
        }
    }
}

static void render_hud(const PhoenixGame *g, Framebuffer *fb) {
    /* Right-side Arcade Cabinet Bezel Panel (x = 240..319, 80x170) */
    gfx_rect(fb, HUD_X, 0, HUD_W, SCREEN_H, COL_PANEL_BG);
    gfx_vline(fb, HUD_X, 0, SCREEN_H, COL_PANEL_LINE);
    gfx_vline(fb, HUD_X + 1, 0, SCREEN_H, COL_ROYAL_BLUE);

    int cx = HUD_X + HUD_W / 2;

    /* Mini Arcade Marquee Title */
    gfx_text_centered(fb, cx, 5, "PHOENIX", COL_GOLD, 1);
    gfx_hline(fb, HUD_X + 6, 15, HUD_W - 12, COL_RED);

    /* 1UP Score */
    gfx_text_centered(fb, cx, 20, "1UP", COL_CYAN, 1);
    gfx_num(fb, HUD_X + 22, 30, g->score, 6, COL_WHITE, 1);

    /* High Score */
    gfx_text_centered(fb, cx, 43, "HI-SCORE", COL_ORANGE, 1);
    gfx_num(fb, HUD_X + 22, 53, g->high_score, 6, COL_YELLOW, 1);

    /* Stage & Loop */
    gfx_hline(fb, HUD_X + 6, 65, HUD_W - 12, COL_PANEL_LINE);
    char sbuf[32];
    snprintf(sbuf, sizeof(sbuf), "STG %d-%d", g->loop > 0 ? g->loop : 1, g->stage > 0 ? g->stage : 1);
    gfx_text_centered(fb, cx, 70, sbuf, COL_LIME, 1);

    /* Deflector Shield Status & Charge Bar */
    gfx_text_centered(fb, cx, 84, "SHIELD", COL_SKY, 1);
    int bar_x = HUD_X + 8;
    int bar_y = 94;
    int bar_w = HUD_W - 16;
    gfx_rect_outline(fb, bar_x, bar_y, bar_w, 8, COL_GRAY);

    if (g->shield_active) {
        float frac = g->shield_timer / SHIELD_DURATION;
        int fill = (int)((bar_w - 2) * frac);
        uint16_t col = (((int)(g->global_time * 16.0f)) & 1) ? COL_WHITE : COL_CYAN;
        gfx_rect(fb, bar_x + 1, bar_y + 1, fill, 6, col);
        gfx_text_centered(fb, cx, 105, "ACTIVE!", COL_CYAN, 1);
    } else if (g->shield_cooldown > 0.0f) {
        float frac = 1.0f - (g->shield_cooldown / SHIELD_COOLDOWN);
        int fill = (int)((bar_w - 2) * frac);
        gfx_rect(fb, bar_x + 1, bar_y + 1, fill, 6, COL_ORANGE);
        gfx_text_centered(fb, cx, 105, "CHARGE", COL_ORANGE, 1);
    } else {
        gfx_rect(fb, bar_x + 1, bar_y + 1, bar_w - 2, 6, COL_GREEN);
        gfx_text_centered(fb, cx, 105, "READY", COL_LIME, 1);
    }

    /* Remaining Lives Icons */
    gfx_hline(fb, HUD_X + 6, 116, HUD_W - 12, COL_PANEL_LINE);
    gfx_text_centered(fb, cx, 120, "SHIPS", COL_GRAY, 1);
    int show_lives = g->lives > 0 ? g->lives - 1 : 0;
    if (show_lives > 5) show_lives = 5;
    int start_x = cx - (show_lives * 12) / 2;
    for (int i = 0; i < show_lives; i++) {
        gfx_sprite_ascii(fb, start_x + i * 12, 130, SPR_LIFE, 9, 7, PAL_PLAYER, false);
    }

    /* Compact Cardputer Zero Key Hints */
    gfx_hline(fb, HUD_X + 6, 141, HUD_W - 12, COL_PANEL_LINE);
    gfx_text(fb, HUD_X + 5, 145, "Z/C:MOVE", COL_GRAY, 1);
    gfx_text(fb, HUD_X + 5, 153, "SPC:FIRE", COL_GRAY, 1);
    gfx_text(fb, HUD_X + 5, 161, g->audio && g->audio->muted ? "M:MUTE*" : "K:SHLD H:?", COL_GRAY, 1);
}

static void render_title(const PhoenixGame *g, Framebuffer *fb) {
    int cx = PLAY_W / 2;

    /* Fiery Arcade PHOENIX Logo */
    gfx_text_centered(fb, cx + 1, 13, "PHOENIX", COL_RED, 3);
    gfx_text_centered(fb, cx,     12, "PHOENIX", COL_GOLD, 3);
    gfx_text_centered(fb, cx,     37, "1980 ARCADE EDITION", COL_CYAN, 1);

    /* Animated Giant Phoenix Centerpiece */
    int wing_f = ((int)(g->global_time * 5.0f)) & 1;
    int py = 50 + (int)(sinf(g->global_time * 3.0f) * 3.0f);
    gfx_sprite_ascii(fb, cx - 14, py, wing_f ? SPR_GIANT_WING_1 : SPR_GIANT_WING_0, 10, 12, PAL_GIANT_BLUE, false);
    gfx_sprite_ascii(fb, cx - 4,  py, wing_f ? SPR_GIANT_BODY_1 : SPR_GIANT_BODY_0, 8,  12, PAL_GIANT_BLUE, false);
    gfx_sprite_ascii(fb, cx + 4,  py, wing_f ? SPR_GIANT_WING_1 : SPR_GIANT_WING_0, 10, 12, PAL_GIANT_BLUE, true);

    /* Classic Arcade Score Advance Table */
    gfx_text_centered(fb, cx, 71, "- SCORE TABLE -", COL_YELLOW, 1);

    gfx_sprite_ascii(fb, 34, 83, wing_f ? SPR_SMALL_BIRD_1 : SPR_SMALL_BIRD_0, 13, 9, PAL_SBIRD_STAGE1, false);
    gfx_text(fb, 54, 84, "BIRD .... 20-200", COL_WHITE, 1);

    gfx_sprite_ascii(fb, 36, 96, SPR_EGG_0, 9, 10, PAL_EGG_PINK, false);
    gfx_text(fb, 54, 98, "EGG ..... 50-100", COL_PINK, 1);

    gfx_sprite_ascii(fb, 36, 110, SPR_GIANT_BODY_0, 8, 12, PAL_GIANT_PINK, false);
    gfx_text(fb, 54, 112, "PHOENIX . 200-800", COL_CYAN, 1);

    gfx_sprite_ascii(fb, 33, 125, SPR_BOSS_PILOT_0, 14, 11, PAL_BOSS_PILOT, false);
    gfx_text(fb, 54, 127, "BOSS ... 1000-9000", COL_ORANGE, 1);

    if ((((int)(g->global_time * 2.5f)) & 1) == 0) {
        gfx_text_centered(fb, cx, 146, "PRESS SPACE / ENTER", COL_LIME, 1);
    }
    gfx_text_centered(fb, cx, 158, "H:KEYS  HOLD ESC:EXIT", COL_GRAY, 1);
}

static void render_help_overlay(Framebuffer *fb) {
    gfx_rect(fb, 16, 14, 288, 142, COL_PANEL_BG);
    gfx_rect_outline(fb, 16, 14, 288, 142, COL_CYAN);
    gfx_text_centered(fb, 160, 22, "CARDPUTER ZERO CONTROLS", COL_GOLD, 1);
    gfx_hline(fb, 26, 33, 268, COL_PANEL_LINE);

    gfx_text(fb, 28, 40,  "MOVE LEFT  : Z  /  A  /  LEFT", COL_WHITE, 1);
    gfx_text(fb, 28, 52,  "MOVE RIGHT : C  /  D  /  RIGHT", COL_WHITE, 1);
    gfx_text(fb, 28, 64,  "FIRE LASER : SPACE / J / F / UP", COL_YELLOW, 1);
    gfx_text(fb, 28, 76,  "SHIELD     : K / ENTER / X / DOWN", COL_CYAN, 1);
    gfx_text(fb, 28, 92,  "PAUSE : P / TAB     MUTE : M", COL_LIME, 1);
    gfx_text(fb, 28, 104, "QUIT TO HOME : HOLD ESC (1 SEC)", COL_ORANGE, 1);
    gfx_hline(fb, 26, 118, 268, COL_PANEL_LINE);
    gfx_text_centered(fb, 160, 124, "SHIELD ZAPS BIRDS & SHOTS (5S CD)", COL_SKY, 1);
    gfx_text_centered(fb, 160, 138, "PRESS H OR ENTER TO RESUME", COL_GRAY, 1);
}

void game_render(const PhoenixGame *g, Framebuffer *fb) {
    gfx_clear(fb, COL_BLACK);

    /* Colorful scrolling 1980 arcade starfield */
    for (int i = 0; i < NUM_STARS; i++) {
        if ((g->stars[i].twinkle & 0x38u) != 0) {
            gfx_pixel(fb, (int)g->stars[i].x, (int)g->stars[i].y, g->stars[i].color);
        }
    }

    if (g->state == STATE_TITLE) {
        render_title(g, fb);
        render_hud(g, fb);
        if (g->show_help) render_help_overlay(fb);
        return;
    }

    /* Mothership (Stage 5) */
    if (g->stage == 5) {
        render_mothership(g, fb);
    }

    /* Small Birds (Stages 1, 2 & Stage 5 Escorts) */
    const uint16_t *sb_pal = (g->stage == 2) ? PAL_SBIRD_STAGE2 : PAL_SBIRD_STAGE1;
    for (int i = 0; i < MAX_SMALL_BIRDS; i++) {
        const SmallBird *b = &g->sbirds[i];
        if (!b->active) continue;
        int f = ((int)b->anim_t) & 1;
        gfx_sprite_ascii(fb, (int)b->x - 6, (int)b->y - 4,
                         f ? SPR_SMALL_BIRD_1 : SPR_SMALL_BIRD_0,
                         13, 9, sb_pal, false);
    }

    /* Giant Phoenixes & Eggs (Stages 3 & 4) */
    const uint16_t *egg_pal = (g->stage == 4) ? PAL_EGG_PINK : PAL_EGG_BLUE;
    const uint16_t *gb_pal  = (g->stage == 4) ? PAL_GIANT_PINK : PAL_GIANT_BLUE;
    for (int i = 0; i < MAX_GIANT_BIRDS; i++) {
        const GiantBird *gb = &g->gbirds[i];
        if (!gb->active) continue;
        int gx = (int)gb->x;
        int gy = (int)gb->y;

        if (gb->state == GBIRD_EGG) {
            gfx_sprite_ascii(fb, gx - 4, gy - 5, SPR_EGG_0, 9, 10, egg_pal, false);
        } else if (gb->state == GBIRD_HATCHING || gb->state == GBIRD_REJUVENATING) {
            int flash = ((int)(g->global_time * 16.0f)) & 1;
            gfx_sprite_ascii(fb, gx - 4, gy - 5,
                             flash ? SPR_EGG_CRACK : SPR_EGG_0,
                             9, 10, egg_pal, false);
        } else {
            int f = ((int)gb->anim_t) & 1;
            if (gb->left_wing) {
                gfx_sprite_ascii(fb, gx - 14, gy - 6,
                                 f ? SPR_GIANT_WING_1 : SPR_GIANT_WING_0,
                                 10, 12, gb_pal, false);
            }
            gfx_sprite_ascii(fb, gx - 4, gy - 6,
                             f ? SPR_GIANT_BODY_1 : SPR_GIANT_BODY_0,
                             8, 12, gb_pal, false);
            if (gb->right_wing) {
                gfx_sprite_ascii(fb, gx + 4, gy - 6,
                                 f ? SPR_GIANT_WING_1 : SPR_GIANT_WING_0,
                                 10, 12, gb_pal, true);
            }
        }
    }

    /* Player Laser Bolts */
    for (int i = 0; i < MAX_PLAYER_SHOTS; i++) {
        if (!g->pshots[i].active) continue;
        int sx = (int)g->pshots[i].x;
        int sy = (int)g->pshots[i].y;
        gfx_rect(fb, sx, sy - 4, 2, 7, COL_WHITE);
        gfx_pixel(fb, sx, sy - 5, COL_CYAN);
        gfx_pixel(fb, sx + 1, sy - 5, COL_YELLOW);
    }

    /* Enemy Shots */
    int shot_f = ((int)(g->global_time * 14.0f)) & 1;
    for (int i = 0; i < MAX_ENEMY_SHOTS; i++) {
        const EnemyShot *e = &g->eshots[i];
        if (!e->active) continue;
        const uint16_t *epal = (e->color_type == 2) ? PAL_ESHOT_BOSS
                             : (e->color_type == 1) ? PAL_ESHOT_GOLD : PAL_ESHOT_CYAN;
        gfx_sprite_ascii(fb, (int)e->x - 1, (int)e->y - 3,
                         shot_f ? SPR_ENEMY_SHOT_1 : SPR_ENEMY_SHOT_0,
                         3, 6, epal, false);
    }

    /* Player Ship + Animated Deflector Shield */
    if (g->player_alive) {
        bool blink_hide = (g->invuln_timer > 0.0f) && (((int)(g->invuln_timer * 18.0f)) & 1);
        if (!blink_hide) {
            gfx_sprite_ascii(fb, (int)g->player_x - 6, (int)PLAYER_Y - 5,
                             SPR_PLAYER, 13, 10, PAL_PLAYER, false);
        }
        if (g->shield_active) {
            bool warn = g->shield_timer < 0.55f;
            int flick = ((int)(g->global_time * (warn ? 28.0f : 14.0f))) & 1;
            uint16_t c1 = flick ? COL_WHITE : COL_CYAN;
            uint16_t c2 = flick ? COL_SKY : COL_ROYAL_BLUE;
            gfx_circle_outline(fb, (int)g->player_x, (int)PLAYER_Y, 12, c1);
            gfx_circle_outline(fb, (int)g->player_x, (int)PLAYER_Y, 10, c2);
        }
    }

    /* Radial Arcade Particle Explosions */
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &g->particles[i];
        if (!p->active) continue;
        int px = (int)p->x;
        int py = (int)p->y;
        if (p->life > p->max_life * 0.45f) {
            gfx_rect(fb, px, py, 2, 2, p->color);
        } else {
            gfx_pixel(fb, px, py, p->color);
        }
    }

    /* Floating Point Popups (Authentic arcade feature!) */
    for (int i = 0; i < MAX_POPUPS; i++) {
        const ScorePopup *sp = &g->popups[i];
        if (!sp->active) continue;
        gfx_text_centered(fb, (int)sp->x, (int)sp->y, sp->text, sp->color, 1);
    }

    /* Stage Intro / Clear / Pause / Game Over Banners */
    int cx = PLAY_W / 2;
    if (g->state == STATE_STAGE_INTRO) {
        static const char *const STAGE_NAMES[5] = {
            "STAGE 1 - PHOENIX SQUAD",
            "STAGE 2 - FAST ATTACK",
            "STAGE 3 - GIANT EGGS",
            "STAGE 4 - CRIMSON BIRDS",
            "STAGE 5 - MOTHERSHIP!"
        };
        gfx_rect(fb, 20, 72, 200, 30, COL_PANEL_BG);
        gfx_rect_outline(fb, 20, 72, 200, 30, COL_GOLD);
        gfx_text_centered(fb, cx, 78, STAGE_NAMES[(g->stage - 1) % 5], COL_YELLOW, 1);
        char lbuf[24];
        snprintf(lbuf, sizeof(lbuf), "LOOP %d  -  GET READY!", g->loop);
        gfx_text_centered(fb, cx, 90, lbuf, COL_CYAN, 1);
    } else if (g->state == STATE_STAGE_CLEAR && g->stage == 5) {
        gfx_rect(fb, 24, 70, 192, 30, COL_PANEL_BG);
        gfx_rect_outline(fb, 24, 70, 192, 30, COL_LIME);
        gfx_text_centered(fb, cx, 76, "MOTHERSHIP DESTROYED!", COL_YELLOW, 1);
        gfx_text_centered(fb, cx, 88, "ADVANCING TO NEXT LOOP", COL_LIME, 1);
    } else if (g->state == STATE_GAME_OVER) {
        gfx_rect(fb, 34, 62, 172, 46, COL_PANEL_BG);
        gfx_rect_outline(fb, 34, 62, 172, 46, COL_RED);
        gfx_text_centered(fb, cx, 70, "GAME OVER", COL_RED, 2);
        gfx_text_centered(fb, cx, 92, "SPACE:RETRY   ESC:MENU", COL_WHITE, 1);
    }

    if (g->paused) {
        gfx_rect(fb, 46, 66, 148, 38, COL_PANEL_BG);
        gfx_rect_outline(fb, 46, 66, 148, 38, COL_YELLOW);
        gfx_text_centered(fb, cx, 74, "PAUSED", COL_YELLOW, 2);
        gfx_text_centered(fb, cx, 94, "P:RESUME  ESC:TITLE", COL_GRAY, 1);
    }

    render_hud(g, fb);

    if (g->show_help) {
        render_help_overlay(fb);
    }
}
