// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef RIDER_H
#define RIDER_H

#include <stdint.h>

/*
 * The skater's motion in the half-pipe. Positions and speeds are fixed point, in 1/64 of a
 * pixel (and of a pixel per frame), and the whole thing runs once per 60 Hz frame.
 *
 * Riding: the skater is a point on the pipe surface table (pipe_profile.h), `s` is its
 * distance along it and `v` its speed along it. Gravity pulls it along the slope, so it rolls
 * back and forth. Pumping on a transition adds speed. At a lip it leaves the pipe.
 * Flying: ordinary ballistic motion until the board meets the surface again.
 */
#define RIDER_RIDE 0
#define RIDER_AIR  1

/* Tricks, done in the air. Grabs hold their pose while A is held; spins run to completion. */
#define TRICK_NONE    0
#define TRICK_INDY    1 /* A + Down, or A alone */
#define TRICK_MELON   2 /* A + Left or Right */
#define TRICK_METHOD  3 /* A + Up */
#define TRICK_SPIN180 4 /* Y */
#define TRICK_SPIN360 5 /* Y + Up or Down */
#define TRICK_COUNT   6

/* Completed tricks are collected per air for the combo score; the list holds this many */
#define RIDER_COMBO_MAX 4

/* Why a landing failed, so the HUD popup can name it and teach the rules */
#define BAIL_MIDTRICK 0 /* the trick's animation had not finished */
#define BAIL_ANGLE    1 /* slammed into the near-vertical wall */
#define BAIL_FAKIE    2 /* landing facing the wrong way after an odd number of 180s */

/* Frame of the pump animation shown while standing, and the length of a pump in game frames */
#define RIDER_STAND_FRAME 7
#define RIDER_PUMP_FRAMES 24

typedef struct {
    uint8_t mode;        /* RIDER_RIDE or RIDER_AIR */
    uint8_t facing_left;
    uint8_t pump_tick;   /* 0 when not pumping, else counts 1..RIDER_PUMP_FRAMES */
    uint8_t frame;       /* skater animation frame to show */
    int16_t s;           /* riding: distance along the surface */
    int16_t v;           /* riding: speed along the surface */
    int16_t x, y;        /* flying: board position */
    int16_t vx, vy;      /* flying: velocity */
    int16_t draw_x;      /* where to draw the board, in pixels */
    int16_t draw_y;
    uint8_t trick;       /* TRICK_* in progress, or TRICK_NONE */
    uint8_t trick_tick;  /* game frames into the trick */
    uint8_t trick_done;  /* the trick's animation has finished (a grab may still be held) */
    uint8_t combo[RIDER_COMBO_MAX]; /* tricks completed during this air */
    uint8_t combo_n;     /* number of tricks in combo */
    uint8_t bail_tick;   /* 0 when riding normally, else counts through the bail */
    uint8_t air_tick;    /* game frames in the air, for the air animation */
    uint8_t landed_n;    /* set for one frame after a clean landing: size of the combo landed */
    uint8_t landed_height; /* height of that air above the lip, in pixels */
    uint8_t launched;    /* set for one frame when the board leaves a lip */
    uint8_t bailed;      /* set for one frame when a bail starts */
    uint8_t bail_reason; /* which BAIL_* check failed on that bail */
    int16_t peak_y;      /* highest board position this air, in 1/64 px */
    uint8_t trick_count; /* running totals since rider_init */
    uint8_t bail_count;
} rider_t;

extern rider_t rider;

void rider_init(void);

/* Advance one frame. `buttons` is the ZGDK input mask. */
void rider_update(uint16_t buttons);

#endif
