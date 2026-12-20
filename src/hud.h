// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef HUD_H
#define HUD_H

#include <stdint.h>
#include <zvb_gfx.h>

/*
 * Text on layer 1 over the scene: the HUD font tiles, the ascii ranges mapped
 * onto them, and small printing helpers. Coordinates are tiles, the visible
 * screen is 20x15, text is uppercase, digits, space and ! - . : only.
 */
void hud_init(gfx_context* ctx);

/* Print at tile x,y on layer 1 (x is the left edge, text at most 20 wide) */
void hud_text(const char* text, uint8_t x, uint8_t y);

/* Print centered on the screen at row y */
void hud_text_centered(const char* text, uint8_t y);

/* Print a 16-bit number right-aligned ending at tile x (inclusive), zero padded */
void hud_u16(uint16_t value, uint8_t x, uint8_t y, uint8_t digits);

/* Blank one whole screen row (tile 0, transparent on layer 1) */
void hud_clear_row(uint8_t y);

/* Blank the whole layer 1 text area */
void hud_clear(void);

#endif
