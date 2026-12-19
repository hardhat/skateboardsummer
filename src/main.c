#include <stdint.h>
#include <stdio.h>

#include <zos_errors.h>
#include <zos_sys.h>
#include <zos_vfs.h>
#include <zos_video.h>
#include <zgdk.h>
#include <zvb_gfx.h>
#include <zvb_sprite.h>

#include "assets.h"
#include "skater.h"

#define SPEED           2
#define TICKS_PER_FRAME 6

static gfx_context vctx;

/* Global so the emulator console can inspect them through the map file */
uint16_t skater_x = 136;
uint16_t skater_y = 80;
uint8_t skater_frame;
uint8_t skater_frame_count;
zos_err_t skater_error;

static void deinit(void) {
    skater_hide(&vctx);
    skater_deinit();
    ioctl(DEV_STDOUT, CMD_RESET_SCREEN, NULL);
}

static void fail(zos_err_t err, const char* message) {
    deinit();
    printf("Error[%d] %s\n", err, message);
    exit(err);
}

int main(int argc, char** argv) {
    zos_err_t err;
    uint16_t buttons;
    uint16_t ticks = 0;
    uint8_t facing_left = 0;
    const char* frame_file = NULL;

    if (argc > 1) frame_file = argv[1];

    // Use the SNES controller on port 1 when present, the keyboard otherwise
    err = input_init(true);
    if (err != ERR_SUCCESS) fail(err, "input");

    gfx_enable_screen(0);
    err = gfx_initialize(ZVB_CTRL_VID_MODE_GFX_320_8BIT, &vctx);
    if (err != GFX_SUCCESS) fail(err, "graphics");

    err = load_palette(&vctx);
    if (err != GFX_SUCCESS) fail(err, "palette");

    skater_frame_count = skater_init(frame_file, &skater_error);
    if (skater_frame_count == 0) {
        printf("Cannot load the frame table (%s)\n", frame_file ? frame_file : "skater.zfr, h:/bin/skater.zfr");
        fail(skater_error, "frame table");
    }

    gfx_enable_screen(1);

    while (true) {
        buttons = input_read();
        if (buttons & BUTTON_SELECT) break;

        if (buttons & BUTTON_LEFT) {
            skater_x -= SPEED;
            facing_left = 1;
        }
        if (buttons & BUTTON_RIGHT) {
            skater_x += SPEED;
            facing_left = 0;
        }
        if (buttons & BUTTON_UP)   skater_y -= SPEED;
        if (buttons & BUTTON_DOWN) skater_y += SPEED;

        // DMA the next frame into the hidden tile block during the active display
        skater_frame = (ticks / TICKS_PER_FRAME) % skater_frame_count;
        skater_stream(skater_frame);

        // then show it by swapping the sprites' tiles in vblank
        gfx_wait_vblank(&vctx);
        skater_present(&vctx, skater_x, skater_y, facing_left);
        gfx_wait_end_vblank(&vctx);
        ticks++;
    }

    deinit();
    return 0;
}
