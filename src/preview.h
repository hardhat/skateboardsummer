// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef PREVIEW_H
#define PREVIEW_H

#include <stdint.h>

/*
 * Animation preview: Start toggles it. The skater stands on the floor and loops one
 * animation. L and R step through the animations, Left and Right turn the skater around,
 * Up and Down change the playback speed, and B pauses on the current frame.
 */
extern uint8_t preview_active;
extern uint8_t preview_facing_left;

/* Handle the input for one game frame and return the skater frame to show */
uint8_t preview_update(uint16_t buttons);

#endif
