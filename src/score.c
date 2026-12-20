// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include "score.h"

/* First guesses, to be tuned with a real controller */
static const uint16_t base_value[TRICK_COUNT] = {0, 100, 150, 200, 250, 400};
static const char* const trick_names[TRICK_COUNT] = {"", "INDY", "MELON", "METHOD", "SPIN 180", "SPIN 360"};

uint16_t score_total;
uint16_t score_attempt;
uint8_t score_tricks;
uint8_t score_bails;
uint8_t score_best_trick;
uint16_t score_best_value;

/* Times each trick has landed this attempt: every repeat after the first scores half */
static uint8_t repeats[TRICK_COUNT];

void score_start_attempt(void) {
    uint8_t trick;
    score_attempt = 0;
    score_tricks = 0;
    score_bails = 0;
    score_best_trick = TRICK_NONE;
    score_best_value = 0;
    for (trick = 0; trick < TRICK_COUNT; trick++) repeats[trick] = 0;
}

static uint16_t saturating_add(uint16_t a, uint32_t b) {
    uint32_t sum = (uint32_t) a + b;
    return sum > 0xFFFF ? 0xFFFF : (uint16_t) sum;
}

uint16_t score_landed(const uint8_t* combo, uint8_t n, uint8_t height) {
    uint16_t points = 0;
    uint8_t i;

    for (i = 0; i < n; i++) {
        uint8_t trick = combo[i];
        uint32_t value = base_value[trick];
        uint8_t repeat;

        if (height > 64) height = 64;
        value += (value * height) >> 5; /* up to just under 3x at the top of the pipe */

        repeat = repeats[trick];
        if (repeat > 3) repeat = 3;
        repeats[trick]++;
        value >>= repeat;

        if (value > score_best_value) {
            score_best_value = (uint16_t) value;
            score_best_trick = trick;
        }
        points = saturating_add(points, value);
    }

    /* The combo multiplier: how many tricks the air held, up to 4 */
    points = saturating_add(0, (uint32_t) points * (n > RIDER_COMBO_MAX ? RIDER_COMBO_MAX : n));

    score_attempt = saturating_add(score_attempt, points);
    score_total = saturating_add(score_total, points);
    if (score_tricks <= 255 - n) score_tricks += n;
    return points;
}

void score_bail(void) {
    if (score_bails < 255) score_bails++;
}

const char* score_trick_name(uint8_t trick) {
    return trick < TRICK_COUNT ? trick_names[trick] : trick_names[0];
}
