// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef GAME_H
#define GAME_H

#include <zvb_gfx.h>

/*
 * The run structure around the rider: title, three 60 second attempts with a HUD,
 * judges' scores, the high score table, plus pause and the animation preview.
 * Returns when the player quits.
 */
void game_run(gfx_context* ctx);

#endif
