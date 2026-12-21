// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

/*
 * Effects are ZGDK sfx segment lists (zgdk/sound/sfx.h): each segment ramps
 * one voice linearly between two frequencies over a number of game frames.
 * bgm_init runs zmt_reset, which is the chip reset the ZGDK convention wants
 * before sfx_init, so fx_init picks the fourth voice right after it.
 */
#include <zgdk/sound/sfx.h>

#include "sfx.h"

/* a chirp up a fourth, G to C */
static const sfx_seg fx_start_seg[] = {
    SFX_SEG(WAV_TRIANGLE, 392, 523, 6),
    SFX_SEG(WAV_TRIANGLE, 523, 523, 4),
    SFX_END,
};

/* off the coping: a rising air swing that falls back. A saw sweep because the
 * emulator's noise model is inaccurate; for real hardware the noise version
 * below is the airier one, just swap the waveforms back.
 *   SFX_SEG(WAV_NOISE, 300, 2400, 8), SFX_SEG(WAV_NOISE, 2400, 800, 8) */
static const sfx_seg fx_air_seg[] = {
    SFX_SEG(WAV_SAWTOOTH, 500, 1800, 6),
    SFX_SEG(WAV_SAWTOOTH, 1800, 700, 8),
    SFX_END,
};

/* landing credit: E5 then A5, short and bright */
static const sfx_seg fx_land_seg[] = {
    SFX_SEG(WAV_SQUARE, 659, 659, 5),
    SFX_SEG(WAV_SQUARE, 880, 880, 7),
    SFX_END,
};

/* the wipeout: a saw falling off a ledge */
static const sfx_seg fx_bail_seg[] = {
    SFX_SEG(WAV_SAWTOOTH, 520, 60, 22),
    SFX_END,
};

/* VOL_100: the songs drive with their bass at VOL_100 too, and the tracker
 * leaves the effect voice completely untouched on empty steps, so the effects
 * can sit at full level without ever fighting the music. */
void fx_init(void) {
    sfx_init(VOICE3, VOL_100);
}

void fx_tick(void) {
    sfx_tick();
}

void fx_restore(void) {
    sfx_restore();
}

void fx_start(void) { sfx_play(fx_start_seg); }
void fx_air(void) { sfx_play(fx_air_seg); }
void fx_land(void) { sfx_play(fx_land_seg); }
void fx_bail(void) { sfx_play(fx_bail_seg); }
