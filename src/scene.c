// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <string.h>
#include <zos_errors.h>
#include <zos_vfs.h>
#include <zvb_hardware.h>

#include "assets.h"
#include "scene.h"

#define TILE_BYTES    256
#define PALETTE_BYTES 512

typedef struct {
    char magic[4];
    uint16_t tiles;
    uint8_t cols;
    uint8_t rows;
} scene_header_t;

static uint8_t palette[PALETTE_BYTES];
static uint8_t layer_map[2][SCENE_COLS * SCENE_ROWS];

/* Stream the tile set into tile VRAM through the bounce buffer, 9 tiles at a time */
static zos_err_t load_tiles(zos_dev_t dev, uint16_t tiles) {
    return asset_load_chunks(dev, VID_MEM_TILESET_ADDR, tiles * TILE_BYTES);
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

void scene_restore_layer1(gfx_context* ctx) {
    uint8_t row;
    for (row = 0; row < SCENE_ROWS; row++) {
        gfx_tilemap_load(ctx, &layer_map[1][row * SCENE_COLS], SCENE_COLS, 1, 0, row);
    }
}

void scene_restore_row(gfx_context* ctx, uint8_t row) {
    if (row < SCENE_ROWS) {
        gfx_tilemap_load(ctx, &layer_map[1][row * SCENE_COLS], SCENE_COLS, 1, 0, row);
    }
}
