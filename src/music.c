// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

/*
 * Background music through ZGDK's tracker (zgdk/sound/tracker.h). The loader
 * parses the embedded ZMT bytes into pattern structs this module owns: each
 * pattern costs 772 bytes of RAM, and the song has BGM_PLAY_PATTERNS of them.
 * zmt_tick plays one step every tempo/4 frames; the tracker's global playhead
 * keeps advancing across music_play calls, so a full restart re-zeros it.
 */
#include <stdint.h>
#include <zgdk/sound/tracker.h>

#include "bgm_play.h"
#include "music.h"

static track_t play;
static pattern_t play_patterns[BGM_PLAY_PATTERNS];
static uint8_t playing;

void bgm_init(void) {
    uint8_t i;
    for (i = 0; i < BGM_PLAY_PATTERNS; i++) play.patterns[i] = &play_patterns[i];
    zmt_reset(VOL_75);
    zmt_rom_load(&play, bgm_play_zmt, BGM_PLAY_LEN);
    playing = 0;
}

void bgm_play(void) {
    zmt_track_reset(&play, 1);
    playing = 1;
}

void bgm_mute(void) {
    zmt_sound_off();
}

void bgm_tick(void) {
    if (playing) zmt_tick(&play, 1);
}
