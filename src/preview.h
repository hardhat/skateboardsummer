// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef PREVIEW_H
#define PREVIEW_H

#include <stdint.h>

/*
 * Animation preview: the skater stands on the floor and loops one animation.
 * L and R step through the animations, Left and Right turn the skater around,
 * Up and Down change the playback speed, and B pauses on the current frame.
 * The game module owns entering and leaving the preview.
 */
extern uint8_t preview_facing_left;

/* Restart the loop of the current animation (call on entry) */
void preview_reset(void);

/* Handle the input for one game frame and return the skater frame to show */
uint8_t preview_update(uint16_t buttons);

#endif
