// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef SKATER_H
#define SKATER_H

#include <stdint.h>
#include <zos_errors.h>
#include <zvb_gfx.h>

/*
 * The skater is 48x48 px: 3 columns of 3 tiles. Each column is drawn with a
 * 16x32 sprite (tile, tile+1) and a 16x16 sprite (tile+2), so a frame is stored
 * column by column, and its 9 tiles are contiguous in RAM and in tile VRAM.
 * tools/assets2zeal.py writes the frame table (.zfr) in this layout.
 */
#define SKATER_COLS        3
#define SKATER_ROWS        3
#define SKATER_TILES       9
#define SKATER_TILE_BYTES  256
#define SKATER_FRAME_BYTES (SKATER_TILES * SKATER_TILE_BYTES)
#define SKATER_SPRITES     6

/* Painted extent of the art inside the 48x48 frame, measured from assets/skater */
#define SKATER_FEET_Y   46
#define SKATER_CENTER_X 24

/*
 * The frame table lives in 16KB RAM pages allocated from the OS. Seven frames
 * fit in a page (16128 bytes), so a frame never crosses a page and is always
 * a single contiguous DMA transfer.
 */
#define SKATER_FRAMES_PER_PAGE 7
#define SKATER_MAX_PAGES       15

/* Two blocks of 9 tiles at the top of the tile set: one is displayed while DMA fills the other */
#define SKATER_BLOCK_A_TILE 238
#define SKATER_BLOCK_B_TILE 247

/*
 * Read the frame table (skater.zfr) into newly allocated RAM pages. A NULL path searches
 * the default locations (see asset_open). Returns the frame count, or 0 with the reason in *error.
 */
uint8_t skater_init(const char* path, zos_err_t* error);
void skater_deinit(void);

/* DMA a frame from the frame table into the hidden tile block, as a single transfer */
void skater_stream(uint8_t frame);

/* Point the sprites at the block just streamed, then swap the blocks (call in vblank) */
gfx_error skater_present(gfx_context* ctx, uint16_t x, uint16_t y, uint8_t facing_left);

void skater_hide(gfx_context* ctx);

#endif
