#include "game.h"
#include "audio.h"
#include "gfx.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void step_game(PhoenixGame *g, InputState *in, int frames) {
    for (int i = 0; i < frames; i++) {
        game_update(g, in, 1.0f / 60.0f);
        /* Clear one-shot edge triggers after first frame */
        in->fire_pressed = false;
        in->shield_pressed = false;
        in->start_pressed = false;
        in->pause_pressed = false;
        in->mute_pressed = false;
        in->help_pressed = false;
        in->esc_pressed = false;
    }
}

int main(void) {
    AudioEngine audio;
    audio_init(&audio);

    PhoenixGame g;
    game_init(&g, &audio, 5000u);

    static Framebuffer fb;
    InputState in;
    memset(&in, 0, sizeof(in));

    /* 1. Title Screen render check */
    assert(g.state == STATE_TITLE);
    game_render(&g, &fb);
    gfx_save_ppm(&fb, "build/test/shot_title.ppm");

    /* 2. Start Game -> Stage 1 + Romance de Amor music */
    in.start_pressed = true;
    step_game(&g, &in, 2);
    assert(g.stage == 1 && g.loop == 1);
    assert(audio.music_id == MUSIC_ROMANCE);

    /* Verify Audio Synthesizer outputs valid non-silent PCM */
    int16_t pcm[1024];
    audio_render(pcm, 1024, &audio);
    int peak = 0;
    for (int i = 0; i < 1024; i++) {
        int a = pcm[i] < 0 ? -pcm[i] : pcm[i];
        if (a > peak) peak = a;
    }
    assert(peak > 500);
    printf("[PASS] Title start + Romance de Amor PCM synthesis (peak=%d)\n", peak);

    /* Advance past Stage 1 intro */
    step_game(&g, &in, 180);
    assert(g.state == STATE_PLAYING);
    game_render(&g, &fb);
    gfx_save_ppm(&fb, "build/test/shot_stage1.ppm");

    /* 3. Verify Deflector Shield immobility, projectile zapping, duration, and 5s cooldown */
    g.invuln_timer = 10.0f;
    float x0 = g.player_x;
    in.shield_pressed = true;
    in.right = true;
    step_game(&g, &in, 30);
    assert(g.shield_active);
    assert(fabsf(g.player_x - x0) < 0.01f); /* Authentic: immobile while shield active! */

    /* Drop an enemy shot right onto active shield -> must be vaporized without hurting player */
    g.eshots[0].active = true;
    g.eshots[0].x = g.player_x;
    g.eshots[0].y = PLAYER_Y - 8.0f;
    g.eshots[0].vx = 0.0f;
    g.eshots[0].vy = 90.0f;
    step_game(&g, &in, 2);
    assert(!g.eshots[0].active && g.player_alive);

    in.right = false;
    step_game(&g, &in, 130); /* Past 2.2s duration */
    assert(!g.shield_active);
    assert(g.shield_cooldown > 4.0f);
    /* Verify shield cannot reactivate during cooldown */
    in.shield_pressed = true;
    step_game(&g, &in, 2);
    assert(!g.shield_active);
    /* Verify movement works again once shield drops */
    in.right = true;
    step_game(&g, &in, 20);
    assert(g.player_x > x0 + 10.0f);
    in.right = false;
    printf("[PASS] Deflector Shield immobility, shot vaporize, duration, and 5s cooldown\n");

    /* 4. Stage 3: Eggs -> Hatching -> Wing Shear -> Wing Regeneration -> Body Kill */
    game_load_stage(&g, 3, 1);
    step_game(&g, &in, 110); /* Past intro */
    assert(g.state == STATE_PLAYING);

    /* Let first egg hatch into Giant Blue Phoenix */
    step_game(&g, &in, 140);
    int hatched_idx = -1;
    for (int i = 0; i < MAX_GIANT_BIRDS; i++) {
        if (g.gbirds[i].active && g.gbirds[i].state == GBIRD_FLYING) {
            hatched_idx = i;
            break;
        }
    }
    assert(hatched_idx >= 0);

    /* Place a player laser right onto its LEFT WING and verify wing shears off without killing body! */
    GiantBird *gb = &g.gbirds[hatched_idx];
    assert(gb->left_wing && gb->right_wing);
    g.pshots[0].active = true;
    g.pshots[0].x = gb->x - 9.0f;
    g.pshots[0].y = gb->y + 2.0f;
    g.pshots[0].vy = -215.0f;
    step_game(&g, &in, 1);
    assert(gb->active);        /* Body survived! */
    assert(!gb->left_wing);    /* Left wing sheared off! */
    assert(gb->right_wing);
    game_render(&g, &fb);
    gfx_save_ppm(&fb, "build/test/shot_stage3_giant.ppm");

    /* Wait 4 seconds -> verify left wing regenerates! */
    gb->diving = false;
    g.invuln_timer = 10.0f;
    step_game(&g, &in, 250);
    assert(gb->active && gb->left_wing);
    printf("[PASS] Stage 3 Giant Phoenix egg hatch, left wing shear, and wing regeneration\n");

    /* 5. Stage 5: Mothership Boss Battle (Hull -> Rotating Conveyor -> Commander -> Fur Elise -> Loop 2!) */
    game_load_stage(&g, 5, 1);
    step_game(&g, &in, 120);
    assert(g.state == STATE_PLAYING && g.boss.active && g.boss.commander_alive);
    assert(audio.mothership_drone_active);

    float start_boss_y = g.boss.y;
    float start_belt = g.boss.belt_offset;
    g.invuln_timer = 15.0f;
    step_game(&g, &in, 60);
    assert(g.boss.y > start_boss_y);        /* Relentless descent verified */
    assert(g.boss.belt_offset != start_belt); /* Conveyor belt rotating verified */
    game_render(&g, &fb);
    gfx_save_ppm(&fb, "build/test/shot_stage5_boss.ppm");

    /* Shoot directly into the central commander cockpit */
    float boss_cx = g.boss.x + (BOSS_COLS * BOSS_TILE_W) * 0.5f;
    g.pshots[0].active = true;
    g.pshots[0].x = boss_cx;
    g.pshots[0].y = g.boss.y + 12.0f;
    g.pshots[0].vy = -215.0f;
    step_game(&g, &in, 1);
    assert(!g.boss.commander_alive && g.boss.dying);
    assert(g.score >= 1000u);

    /* Wait for explosion sequence -> Fur Elise -> Loop 2 Stage 1 */
    step_game(&g, &in, 130);
    assert(g.state == STATE_STAGE_CLEAR);
    assert(audio.music_id == MUSIC_FUR_ELISE);

    step_game(&g, &in, 210);
    assert(g.stage == 1 && g.loop == 2);
    printf("[PASS] Stage 5 Mothership descent, conveyor, commander kill, Fur Elise, and Loop 2 advance!\n");

    printf("ALL FAITHFUL PHOENIX TESTS PASSED!\n");
    return 0;
}
