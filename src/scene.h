// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef SCENE_H
#define SCENE_H

#include <stdint.h>
#include <zos_errors.h>
#include <zvb_gfx.h>

/* Tiles 238..255 belong to the skater's double buffer, the scene gets the rest */
#define SCENE_MAX_TILES 238
#define SCENE_COLS      20
#define SCENE_ROWS      15

/*
 * Load the palette, both tile maps and the tile set from scene.zsc (see tools/assets2zeal.py)
 * into the Video Board. A NULL path searches the default locations.
 */
zos_err_t scene_load(gfx_context* ctx, const char* path);

/* Re-upload the saved layer 1 tile map, to undo text or clears over the pipe */
void scene_restore_layer1(gfx_context* ctx);

/* Re-upload one saved layer 1 row */
void scene_restore_row(gfx_context* ctx, uint8_t row);

#endif
