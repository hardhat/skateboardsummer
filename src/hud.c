// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <string.h>
#include <zgdk.h>

#include "hud.h"
#include "hud_font.h"
#include "scene.h"

static gfx_context* ctx;

void hud_init(gfx_context* context) {
    ctx = context;
    // The font strip order from tools/make_font.py, four contiguous ascii ranges
    ascii_map(' ', 2, (uint8_t) HUD_FONT_FIRST_TILE);
    ascii_map('-', 2, (uint8_t) (HUD_FONT_FIRST_TILE + 2));
    ascii_map('0', 11, (uint8_t) (HUD_FONT_FIRST_TILE + 4));
    ascii_map('A', 26, (uint8_t) (HUD_FONT_FIRST_TILE + 15));
}

void hud_text(const char* text, uint8_t x, uint8_t y) {
    hud_tilemap_put_s_layer(ctx, text, 1, x, y);
}

void hud_text_centered(const char* text, uint8_t y) {
    hud_text(text, (SCENE_COLS - (uint8_t) strlen(text)) / 2, y);
}

void hud_u16(uint16_t value, uint8_t x, uint8_t y, uint8_t digits) {
    char text[6];
    uint8_t i = digits;
    text[i] = '\0';
    do {
        text[--i] = '0' + value % 10;
        value /= 10;
    } while (i && value);
    while (i) text[--i] = '0';
    hud_text(text, x - digits + 1, y);
}

void hud_clear_row(uint8_t y) {
    /* Re-upload the scene's own row: clearing text must not erase the pipe */
    scene_restore_row(ctx, y);
}

void hud_clear(void) {
    scene_restore_layer1(ctx);
}
