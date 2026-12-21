// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef SKATE_SFX_H
#define SKATE_SFX_H

/*
 * One-shot effects on the tracker's fourth voice: the ZGDK sfx module
 * (zgdk/sound/sfx.h) ramps one voice through frequency-sweep segments while
 * the songs keep voices 1-3, so effects never cut music. Names carry the fx_
 * prefix because the ZGDK module owns sfx_* (as with bgm_* vs the tracker's
 * music_*).
 */

void fx_init(void);    /* after bgm_init, which resets the sound chip */
void fx_tick(void);    /* once per frame, only while the song ticks */
void fx_restore(void); /* the song screens muted the chip: bring back an fx */

void fx_start(void);   /* START pressed: a chirp up a fourth */
void fx_air(void);     /* the board leaves a lip: a short whoosh */
void fx_land(void);    /* a clean landing scores: two-note arpeggio */
void fx_bail(void);    /* a wipeout: a falling sawtooth */

#endif
