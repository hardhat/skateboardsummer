#include <stdint.h>
#include <stdio.h>

#include <zos_errors.h>
#include <zos_sys.h>
#include <zos_vfs.h>
#include <zos_video.h>
#include <zgdk.h>
#include <zvb_gfx.h>
#include <zvb_sprite.h>

#include "pipe_profile.h"
#include "scene.h"
#include "skater.h"

#define SPEED           2
#define TICKS_PER_FRAME 6

/* Sprite coordinates are offset by 16 from the screen */
#define SPRITE_OFFSET 16

/* For now the skater only slides along the flat floor */
#define FLOOR_LEFT  (PIPE_LEFT_CX)
#define FLOOR_RIGHT (PIPE_RIGHT_CX)

static gfx_context vctx;

/* Global so the emulator console can inspect them through the map file */
uint16_t skater_center_x = 160;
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

    while (true) {
        buttons = input_read();
        if (buttons & BUTTON_SELECT) break;

        if (buttons & BUTTON_LEFT) {
            if (skater_center_x > FLOOR_LEFT + SPEED) skater_center_x -= SPEED;
            facing_left = 1;
        }
        if (buttons & BUTTON_RIGHT) {
            if (skater_center_x < FLOOR_RIGHT - SPEED) skater_center_x += SPEED;
            facing_left = 0;
        }

        // DMA the next frame into the hidden tile block during the active display
        skater_frame = (ticks / TICKS_PER_FRAME) % skater_frame_count;
        skater_stream(skater_frame);

        // then show it by swapping the sprites' tiles in vblank
        gfx_wait_vblank(&vctx);
        skater_present(&vctx, skater_center_x - SKATER_CENTER_X + SPRITE_OFFSET,
                       PIPE_FLOOR_Y - SKATER_FEET_Y + SPRITE_OFFSET, facing_left);
        gfx_wait_end_vblank(&vctx);
        ticks++;
    }

    deinit();
    return 0;
}
