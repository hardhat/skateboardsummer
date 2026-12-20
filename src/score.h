// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef SCORE_H
#define SCORE_H

#include <stdint.h>
#include "rider.h"

/*
 * Points for landed tricks: base value x height x combo multiplier, halved for
 * every repeat of the same trick within an attempt. All 16 bit, saturating, so
 * the total fits the high score table.
 */
extern uint16_t score_total;    /* across all attempts */
extern uint16_t score_attempt;  /* the attempt being ridden */
extern uint8_t score_tricks;    /* landed this attempt */
extern uint8_t score_bails;
extern uint8_t score_best_trick; /* highest scoring single trick this attempt */
extern uint16_t score_best_value;

/* Zero the attempt's numbers (call before each attempt) */
void score_start_attempt(void);

/* Credit a landed combo (rider.combo[0..n), air height above the lip in px);
 * returns the points the air scored. */
uint16_t score_landed(const uint8_t* combo, uint8_t n, uint8_t height);

/* Note a bail: no points, only the judges' count. The air's combo is already lost. */
void score_bail(void);

/* Display name for a TRICK_* id, e.g. "SPIN 360" */
const char* score_trick_name(uint8_t trick);

#endif
