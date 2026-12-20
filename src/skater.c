// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <string.h>
#include <zos_errors.h>
#include <zos_sys.h>
#include <zos_vfs.h>
#include <zvb_dma.h>
#include <zvb_hardware.h>
#include <zvb_sprite.h>

#include "assets.h"
#include "dma.h"
#include "skater.h"

typedef struct {
    char magic[4];
    uint16_t count;
    uint8_t cols;
    uint8_t rows;
} frame_table_header_t;

static uint8_t page_index[SKATER_MAX_PAGES];
static uint32_t page_phys[SKATER_MAX_PAGES];
static uint8_t page_count;
static gfx_sprite sprites[SKATER_SPRITES];
static uint8_t hidden_block; /* 0 = A, 1 = B */

static uint8_t block_tile(uint8_t block) {
    return block ? SKATER_BLOCK_B_TILE : SKATER_BLOCK_A_TILE;
}

/*
 * Read the frames into newly allocated pages. The pages are never mapped: each frame is read
 * into the bounce buffer and DMAed to the page's physical address, which is also where the
 * frame DMA reads from later.
 */
static zos_err_t load_pages(zos_dev_t dev, uint8_t frames) {
    while (frames) {
        uint8_t p = page_count;
        uint8_t in_page = frames < SKATER_FRAMES_PER_PAGE ? frames : SKATER_FRAMES_PER_PAGE;
        zos_err_t err = palloc(&page_index[p]);
        if (err != ERR_SUCCESS) return err;

        page_count++;
        page_phys[p] = PAGE_PHYSICAL(page_index[p]);
        err = asset_load_chunks(dev, page_phys[p], (uint16_t) in_page * SKATER_FRAME_BYTES);
        if (err != ERR_SUCCESS) return err;
        frames -= in_page;
    }
    return ERR_SUCCESS;
}

uint8_t skater_init(const char* path, zos_err_t* error) {
    frame_table_header_t header;
    zos_err_t err;
    zos_dev_t dev = asset_open("skater.zfr", path);

    hidden_block = 1;
    if (dev < 0) {
        *error = (zos_err_t) -dev;
        return 0;
    }

    err = asset_read(dev, &header, sizeof(header));
    if (err == ERR_SUCCESS
        && (memcmp(header.magic, "ZFR1", 4) != 0
            || header.cols != SKATER_COLS || header.rows != SKATER_ROWS
            || header.count == 0 || header.count > SKATER_MAX_PAGES * SKATER_FRAMES_PER_PAGE)) {
        err = ERR_INVALID_PARAMETER;
    }
    if (err == ERR_SUCCESS) {
        err = load_pages(dev, (uint8_t) header.count);
    }
    close(dev);

    if (err != ERR_SUCCESS) {
        *error = err;
        skater_deinit();
        return 0;
    }
    return (uint8_t) header.count;
}

void skater_deinit(void) {
    uint8_t p;
    for (p = 0; p < page_count; p++) {
        pfree(page_index[p]);
    }
    page_count = 0;
}

void skater_stream(uint8_t frame) {
    uint32_t src = page_phys[frame / SKATER_FRAMES_PER_PAGE]
                   + (uint16_t) (frame % SKATER_FRAMES_PER_PAGE) * SKATER_FRAME_BYTES;
    uint32_t dst = VID_MEM_TILESET_ADDR + (uint32_t) block_tile(hidden_block) * SKATER_TILE_BYTES;

    dma_copy(src, dst, SKATER_FRAME_BYTES);
}


gfx_error skater_present(gfx_context* ctx, uint16_t x, uint16_t y, uint8_t facing_left) {
    uint8_t col;
    uint8_t tile = block_tile(hidden_block);
    gfx_sprite* s = sprites;

    for (col = 0; col < SKATER_COLS; col++) {
        /* Mirroring flips each 16 px tile, so a left-facing skater also reverses the columns */
        uint16_t sx = x + 16 * (facing_left ? SKATER_COLS - 1 - col : col);
        uint8_t flags = facing_left ? SPRITE_FLIP_X : SPRITE_NONE;

        s->x = sx;
        s->y = y;
        s->tile = tile + col * 3;
        s->flags = flags;
        s->options = SPRITE_OPTION_32PX;
        s++;

        s->x = sx;
        s->y = y + 32;
        s->tile = tile + col * 3 + 2;
        s->flags = flags;
        s->options = SPRITE_OPTION_NONE;
        s++;
    }

    hidden_block ^= 1;
    return gfx_sprite_render_array(ctx, 0, sprites, SKATER_SPRITES);
}

void skater_hide(gfx_context* ctx) {
    uint8_t i;
    for (i = 0; i < SKATER_SPRITES; i++) {
        gfx_sprite_set_y(ctx, i, 0);
    }
}
