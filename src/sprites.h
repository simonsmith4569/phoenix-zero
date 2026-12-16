#ifndef PHOENIX_SPRITES_H
#define PHOENIX_SPRITES_H

/*
 * Faithful 1980 Amstar / Centuri PHOENIX Arcade Pixel-Art Sprites
 * Color indices:
 *   '.' = transparent
 *   '1'..'7' = per-entity arcade palette entries
 */

/* Player Ship (13x10) - Iconic white/cyan/red Phoenix fighter */
static const char *const SPR_PLAYER[10] = {
    "......1......",
    "......1......",
    ".....121.....",
    ".....131.....",
    "....12321....",
    "..1.11111.1..",
    "..112222211..",
    ".11211311211.",
    ".111..3..111.",
    ".3.3.....3.3.",
};

/* Mini Life Icon (9x7) */
static const char *const SPR_LIFE[7] = {
    "....1....",
    "...121...",
    "...131...",
    ".1.111.1.",
    "112222211",
    "11..3..11",
    "3.......3",
};

/* Small Bird Frame 0 (Wings Up, 13x9) - Wave 1 (Yellow) & Wave 2 (Red/Pink) & Escort */
static const char *const SPR_SMALL_BIRD_0[9] = {
    "11.........11",
    "121.......121",
    ".121.333.121.",
    "..123242321..",
    "...1222221...",
    "....32223....",
    ".....343.....",
    "....3...3....",
    "...3.....3...",
};

/* Small Bird Frame 1 (Wings Down, 13x9) */
static const char *const SPR_SMALL_BIRD_1[9] = {
    ".....333.....",
    "....32423....",
    "..112222211..",
    ".12222222221.",
    "121.32223.121",
    "11...343...11",
    "....3...3....",
    "...3.....3...",
    ".............",
};

/* Giant Phoenix Egg (9x10) - Waves 3 & 4 pre-hatch */
static const char *const SPR_EGG_0[10] = {
    "...111...",
    "..12221..",
    ".1233321.",
    "123222321",
    "122242221",
    "122444221",
    "123242321",
    ".1233321.",
    "..12221..",
    "...111...",
};

/* Cracking / Pulsing Egg (9x10) right before hatching */
static const char *const SPR_EGG_CRACK[10] = {
    "...111...",
    "..12.21..",
    ".123.321.",
    "12.444.21",
    "124454421",
    "12.444.21",
    "123.4.321",
    ".123.321.",
    "..12221..",
    "...111...",
};

/*
 * Giant Phoenix (Waves 3 Blue & 4 Pink) - Faithful 3-Part Destructible Sprite!
 * Left Wing (10x12) + Center Body (8x12) + Right Wing (10x12) = 28x12 total!
 * Wings can be shot off independently and regenerate if the body survives!
 */

/* Giant Phoenix Center Body (8x12) */
static const char *const SPR_GIANT_BODY_0[12] = {
    "..4444..",
    ".433334.",
    ".435354.",
    "..33433.",
    "..2222..",
    ".221122.",
    ".214412.",
    ".214412.",
    "..2112..",
    "..3223..",
    ".33..33.",
    ".4....4.",
};

static const char *const SPR_GIANT_BODY_1[12] = {
    "..4444..",
    ".435354.",
    ".4333334",
    "..34443.",
    "..2222..",
    ".221122.",
    ".215512.",
    ".214412.",
    "..2112..",
    ".332233.",
    ".4....4.",
    "........",
};

/* Giant Phoenix Left Wing Frame 0 (Wings Up, 10x12) - Right wing uses flip_x=true */
static const char *const SPR_GIANT_WING_0[12] = {
    "111.......",
    "12211.....",
    ".122211...",
    "..1232211.",
    "..12332221",
    "...1233221",
    "....122221",
    ".....11221",
    ".......111",
    "..........",
    "..........",
    "..........",
};

/* Giant Phoenix Left Wing Frame 1 (Wings Mid/Down, 10x12) */
static const char *const SPR_GIANT_WING_1[12] = {
    "..........",
    "..........",
    "....111111",
    "..11222221",
    ".122332221",
    "1223322211",
    "12222211..",
    "112211....",
    ".111......",
    "..........",
    "..........",
    "..........",
};

/* Mothership Alien Commander (14x11) inside central cockpit */
static const char *const SPR_BOSS_PILOT_0[11] = {
    "....111111....",
    "..1122222211..",
    ".122332233221.",
    ".123442244321.",
    "12222222222221",
    "12211111111221",
    ".122244442221.",
    "..1122222211..",
    "...12.22.21...",
    "..12..22..21..",
    ".11........11.",
};

static const char *const SPR_BOSS_PILOT_1[11] = {
    "....111111....",
    "..1122222211..",
    ".122442244221.",
    ".124332233421.",
    "12222222222221",
    "12214444441221",
    ".122211112221.",
    "..1122222211..",
    "..12..22..21..",
    ".12...22...21.",
    "11..........11",
};

/* Mothership Turret / Missile (3x6) */
static const char *const SPR_ENEMY_SHOT_0[6] = {
    ".1.",
    "121",
    ".2.",
    "121",
    ".1.",
    ".2.",
};

static const char *const SPR_ENEMY_SHOT_1[6] = {
    ".2.",
    ".1.",
    "121",
    ".2.",
    "121",
    ".1.",
};

#endif /* PHOENIX_SPRITES_H */
