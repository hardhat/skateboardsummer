// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <stdlib.h>

#include <zos_errors.h>
#include <zos_sys.h>
#include <zos_vfs.h>
#include <zos_video.h>
#include <zgdk.h>
#include <zvb_gfx.h>
#include <zvb_sprite.h>

#include "game.h"
#include "scene.h"
#include "skater.h"

/* Global so the emulator console can inspect it through the map file */
uint8_t skater_frame_count;
zos_err_t skater_error;

static void deinit(void) {
    skater_deinit();
    ioctl(DEV_STDOUT, CMD_RESET_SCREEN, NULL);
}

static void print(const char* text) {
    uint16_t size = 0;
    while (text[size]) size++;
    write(DEV_STDOUT, text, &size);
}

/* printf would cost 2.6 KB of the 16 KB program page, so errors are written by hand */
static void fail(zos_err_t err, const char* message) {
    char code[] = "Error 00: ";
    deinit();
    code[6] = '0' + err / 10;
    code[7] = '0' + err % 10;
    print(code);
    print(message);
    print("\n");
    exit(err);
}

int main(int argc, char** argv) {
    zos_err_t err;
    gfx_context vctx;
    const char* scene_file = NULL;
    const char* skater_file = NULL;

    // Optional overrides: scene.zsc then skater.zfr
    if (argc > 1) scene_file = argv[1];
    if (argc > 2) skater_file = argv[2];

    // Use the SNES controller on port 1 when present, the keyboard otherwise
    err = input_init(true);
    if (err != ERR_SUCCESS) fail(err, "input");

    gfx_enable_screen(0);
    err = gfx_initialize(ZVB_CTRL_VID_MODE_GFX_320_8BIT, &vctx);
    if (err != GFX_SUCCESS) fail(err, "graphics");

    err = scene_load(&vctx, scene_file);
    if (err != ERR_SUCCESS) fail(err, "scene.zsc");

    skater_frame_count = skater_init(skater_file, &skater_error);
    if (skater_frame_count == 0) fail(skater_error, "skater.zfr");

    gfx_enable_screen(1);
    game_run(&vctx);

    deinit();
    return 0;
}
