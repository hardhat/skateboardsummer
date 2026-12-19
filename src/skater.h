#ifndef SKATER_H
#define SKATER_H

#include <stdint.h>
#include <zos_errors.h>
#include <zvb_gfx.h>

/*
 * The skater is 48x48 px: 3 columns of 3 tiles. Each column is drawn with a
 * 16x32 sprite (tile, tile+1) and a 16x16 sprite (tile+2), so a frame is stored
 * column by column, and its 9 tiles are contiguous in RAM and in tile VRAM.
 * tools/frames2zeal.py writes the frame table (.zfr) in this layout.
 */
#define SKATER_COLS        3
#define SKATER_ROWS        3
#define SKATER_TILES       9
#define SKATER_TILE_BYTES  256
#define SKATER_FRAME_BYTES (SKATER_TILES * SKATER_TILE_BYTES)
#define SKATER_SPRITES     6

/*
 * The frame table lives in 16KB RAM pages allocated from the OS. Seven frames
 * fit in a page (16128 bytes), so a frame never crosses a page and is always
 * a single contiguous DMA transfer.
 */
#define SKATER_FRAMES_PER_PAGE 7
#define SKATER_MAX_PAGES       15

/* Default frame table locations, tried in order: the current directory, then the host filesystem's bin/ */
#define SKATER_FRAME_FILE_1 "skater.zfr"
#define SKATER_FRAME_FILE_2 "h:/bin/skater.zfr"

/*
 * Read the frame table (.zfr) into newly allocated RAM pages. A NULL path searches
 * the default locations. Returns the frame count, or 0 with the reason in *error.
 */
uint8_t skater_init(const char* path, zos_err_t* error);
void skater_deinit(void);

/* DMA a frame from the frame table into the hidden tile block, as a single transfer */
void skater_stream(uint8_t frame);

/* Point the sprites at the block just streamed, then swap the blocks (call in vblank) */
gfx_error skater_present(gfx_context* ctx, uint16_t x, uint16_t y, uint8_t facing_left);

void skater_hide(gfx_context* ctx);

#endif
