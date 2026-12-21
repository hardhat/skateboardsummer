// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef SKATE_MUSIC_H
#define SKATE_MUSIC_H

#include <zos_errors.h>

/*
 * Background music: ZMT songs written by tools/make_music.py, loaded from the
 * h:/bin/ folder into the scratch page (assets.h) and played by ZGDK's
 * tracker, four decoded patterns at a time with the rest decoded on demand
 * from the song bytes. Songs use voices 1 to 3 (lead, bass, noise drums);
 * voice 4 stays free for sound effects. The bgm_ names keep clear of ZGDK's
 * old music module, which <zgdk.h> already declares.
 */

/* Reset the sound chip (once, after the gfx init) */
void bgm_init(void);

/* Read a song file into the scratch page and get ready to play it. Until
 * bgm_play is called the sequencer stays silent; a failed load leaves the
 * previous song's bytes alone. */
zos_err_t bgm_load_file(const char* name);

/* Restart the loaded song from the top; the arrangement wraps around forever */
void bgm_play(void);

/* Silence the chip while the sequencer is frozen (pause, preview, the blocking
 * high score entry): a held note would otherwise ring on until the next step */
void bgm_mute(void);

/* Advance the sequencer by one game frame */
void bgm_tick(void);

#endif /* SKATE_MUSIC_H */
