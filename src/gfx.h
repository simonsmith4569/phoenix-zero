#ifndef PHOENIX_GFX_H
#define PHOENIX_GFX_H

#include <stdint.h>
#include <stdbool.h>
#include "platform.h"

/* RGB888 -> RGB565 (little-endian ST7789V / Linux fbdev native format) */
static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

/* Classic 1980 Phoenix Arcade Palette (RGB565) */
#define COL_BLACK      0x0000u
#define COL_WHITE      0xFFFFu
#define COL_RED        0xF800u
#define COL_BRIGHT_RED 0xFA08u
#define COL_ORANGE     0xFC00u
#define COL_GOLD       0xFEA0u
#define COL_YELLOW     0xFFE0u
#define COL_LIME       0x87E0u
#define COL_GREEN      0x07E0u
#define COL_DARK_GREEN 0x0400u
#define COL_CYAN       0x07FFu
#define COL_SKY        0x3DDFu
#define COL_BLUE       0x001Fu
#define COL_ROYAL_BLUE 0x22DFu
#define COL_DEEP_BLUE  0x0846u
#define COL_PURPLE     0x901Fu
#define COL_MAGENTA    0xF81Fu
#define COL_PINK       0xF99Fu
#define COL_HOT_PINK   0xF898u
#define COL_GRAY       0x8410u
#define COL_DARK_GRAY  0x3186u
#define COL_PANEL_BG   0x0823u
#define COL_PANEL_LINE 0x2148u

typedef struct {
    uint16_t pixels[SCREEN_W * SCREEN_H];
} Framebuffer;

void gfx_clear(Framebuffer *fb, uint16_t color);
void gfx_pixel(Framebuffer *fb, int x, int y, uint16_t color);
void gfx_rect(Framebuffer *fb, int x, int y, int w, int h, uint16_t color);
void gfx_rect_outline(Framebuffer *fb, int x, int y, int w, int h, uint16_t color);
void gfx_hline(Framebuffer *fb, int x, int y, int len, uint16_t color);
void gfx_vline(Framebuffer *fb, int x, int y, int len, uint16_t color);
void gfx_circle_outline(Framebuffer *fb, int cx, int cy, int r, uint16_t color);

/* 5x7 crisp arcade pixel font */
void gfx_text(Framebuffer *fb, int x, int y, const char *str, uint16_t color, int scale);
void gfx_text_centered(Framebuffer *fb, int cx, int y, const char *str, uint16_t color, int scale);
void gfx_num(Framebuffer *fb, int x, int y, uint32_t val, int digits, uint16_t color, int scale);

/* Multi-color indexed sprite blitter ('.' = transparent, '1'..'7' = palette[idx]) */
void gfx_sprite_ascii(Framebuffer *fb, int x, int y,
                      const char *const *rows, int w, int h,
                      const uint16_t palette[8], bool flip_x);

/* Save framebuffer as PPM image (used for automated visual verification / screenshots) */
bool gfx_save_ppm(const Framebuffer *fb, const char *path);

#endif /* PHOENIX_GFX_H */
