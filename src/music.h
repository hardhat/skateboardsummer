// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef SKATE_MUSIC_H
#define SKATE_MUSIC_H

/*
 * Background music: ZMT tracks written by tools/make_music.py and played by
 * ZGDK's tracker. Songs use voices 1 to 3 (lead, bass, noise drums); voice 4
 * stays free for sound effects. The one song's bytes live in the program, so
 * the title and the runs start it without touching storage. The bgm_ names
 * keep clear of ZGDK's old music module, which <zgdk.h> already declares.
 */

/* Load the song and reset the sound chip (once, after the gfx init) */
void bgm_init(void);

/* Restart the song from the top; the arrangement wraps around forever */
void bgm_play(void);

/* Silence the chip while the sequencer is frozen (pause, preview, the blocking
 * high score entry): a held note would otherwise ring on until the next step */
void bgm_mute(void);

/* Advance the sequencer by one game frame */
void bgm_tick(void);

#endif /* SKATE_MUSIC_H */
