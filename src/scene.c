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

#include "assets.h"
#include "dma.h"
#include "scene.h"

#define PAGE_WINDOW 0x8000
#define TILE_BYTES  256
#define PALETTE_BYTES 512
#define TILES_PER_PAGE 63 /* 63 tiles = 16128 bytes, so a chunk fits in one 16 KB page */

typedef struct {
    char magic[4];
    uint16_t tiles;
    uint8_t cols;
    uint8_t rows;
} scene_header_t;

static uint8_t palette[PALETTE_BYTES];
static uint8_t layer_map[2][SCENE_COLS * SCENE_ROWS];

/* Read the tile set page by page and DMA each chunk to tile VRAM */
static zos_err_t load_tiles(zos_dev_t dev, uint16_t tiles) {
    uint8_t* window = (uint8_t*) PAGE_WINDOW;
    uint32_t original = zvb_dma_virt_to_phys(window);
    uint16_t first = 0;
    uint8_t page;
    zos_err_t err = palloc(&page);

    if (err != ERR_SUCCESS) return err;
    err = pmap(page, window);

    if (err == ERR_SUCCESS) {
        uint32_t source = zvb_dma_virt_to_phys(window);
        while (first < tiles && err == ERR_SUCCESS) {
            uint16_t count = tiles - first;
            if (count > TILES_PER_PAGE) count = TILES_PER_PAGE;
            err = asset_read(dev, window, count * TILE_BYTES);
            if (err != ERR_SUCCESS) break;
            dma_copy(source, VID_MEM_TILESET_ADDR + (uint32_t) first * TILE_BYTES, count * TILE_BYTES);
            first += count;
        }
    }

    map(window, original);
    pfree(page);
    return err;
}

zos_err_t scene_load(gfx_context* ctx, const char* path) {
    scene_header_t header;
    zos_dev_t dev = asset_open("scene.zsc", path);
    zos_err_t err;
    uint8_t layer, row;

    if (dev < 0) return (zos_err_t) -dev;

    err = asset_read(dev, &header, sizeof(header));
    if (err == ERR_SUCCESS
        && (memcmp(header.magic, "ZSC1", 4) != 0 || header.cols != SCENE_COLS || header.rows != SCENE_ROWS
            || header.tiles == 0 || header.tiles > SCENE_MAX_TILES)) {
        err = ERR_INVALID_PARAMETER;
    }
    if (err == ERR_SUCCESS) err = asset_read(dev, palette, PALETTE_BYTES);
    if (err == ERR_SUCCESS) err = asset_read(dev, layer_map, sizeof(layer_map));
    if (err == ERR_SUCCESS) err = load_tiles(dev, header.tiles);
    close(dev);
    if (err != ERR_SUCCESS) return err;

    err = gfx_palette_load(ctx, palette, PALETTE_BYTES, 0);
    if (err != GFX_SUCCESS) return err;
    for (layer = 0; layer < 2; layer++) {
        for (row = 0; row < SCENE_ROWS; row++) {
            err = gfx_tilemap_load(ctx, &layer_map[layer][row * SCENE_COLS], SCENE_COLS, layer, 0, row);
            if (err != GFX_SUCCESS) return err;
        }
    }
    return ERR_SUCCESS;
}
