#include <stdio.h>
#include <zvb_gfx.h>
#include "assets.h"

gfx_error load_palette(gfx_context* ctx) {
    const size_t palette_size = &_palette_end - &_palette_start;
    return gfx_palette_load(ctx, &_palette_start, palette_size, 0);
}

void __assets__(void) __naked {
    __asm__(
        "__palette_start:\n"
        "    .incbin \"assets/skater.ztp\"\n"
        "__palette_end:\n");
}
