// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <zgdk.h>

#include "pipe_profile.h"
#include "rider.h"
#include "skater_frames.h"

/* All in 1/64 pixel, per frame or per frame squared */
#define GRAVITY      5     /* about 0.08 px per frame squared */
#define MAX_SPEED    320   /* 5 px per frame: the best air then rises about 48 px, which fits on screen */
#define PUSH_ACCEL   2
#define PUSH_MAX     128   /* pushing with the d-pad only works up to 2 px per frame */
#define PUSH_SLOPE   20    /* pushing and pumping need to be on this flat (tangent y, 64 = vertical) */
#define PUMP_BOOST   32
#define LAUNCH_MAX   198   /* 3.1 px per frame off the lip: the highest air, 62 px, just fits on screen */
#define PUMP_AT      16    /* frame of the pump at which the legs extend and the boost applies */
#define PUMP_SLOPE   16    /* pumping only helps on the transitions, not on the flat */
#define LEAN_ACCEL   1
#define LEAN_MAX     64
#define DRIFT        32    /* sideways speed when leaving a lip, so the landing is on the transition */
#define FACING_SPEED 16
#define TICKS_PER_ANIM_FRAME 3
#define AIR_TICKS_PER_FRAME  6
#define BAIL_TICKS_PER_FRAME 4
#define BAIL_HOLD            30 /* game frames lying on the ground after the tumble */
#define BAIL_SPEED_KEPT      2  /* speed is divided by this on a bail */
#define LAND_TX_MIN          16 /* a landing where the tangent x is below this (64 = flat) is on the wall: bail */

/* On a steep part the board is drawn this many pixels inward so the skater stays clear of the wall */
#define INWARD 10

#define S_MAX ((int16_t) ((PIPE_LEN - 1) * 64))
#define AIR_MIN_X ((int16_t) (PIPE_LEFT_WALL_X * 64))
#define AIR_MAX_X ((int16_t) (PIPE_RIGHT_WALL_X * 64))

/* Global so the emulator console can inspect it through the map file */
rider_t rider;

static uint16_t previous_buttons;

typedef struct {
    uint8_t first;
    uint8_t count;
    uint8_t holds;      /* a grab: the last frame holds while A is held */
    uint8_t turns;      /* the skater faces the other way afterwards */
} trick_info_t;

static const trick_info_t tricks[TRICK_COUNT] = {
    {0, 0, 0, 0},
    {SKATER_ANIM_INDY_FIRST, SKATER_ANIM_INDY_COUNT, 1, 0},
    {SKATER_ANIM_MELON_FIRST, SKATER_ANIM_MELON_COUNT, 1, 0},
    {SKATER_ANIM_METHOD_FIRST, SKATER_ANIM_METHOD_COUNT, 1, 0},
    {SKATER_ANIM_SPIN180_FIRST, SKATER_ANIM_SPIN180_COUNT, 0, 1},
    {SKATER_ANIM_SPIN360_FIRST, SKATER_ANIM_SPIN360_COUNT, 0, 0},
};

static int16_t sign(int16_t value) {
    return value > 0 ? 1 : (value < 0 ? -1 : 0);
}

/* A completed trick joins this air's combo; extras beyond the list are dropped */
static void combo_add(uint8_t trick) {
    if (rider.combo_n < RIDER_COMBO_MAX) rider.combo[rider.combo_n++] = trick;
}

static int16_t absolute(int16_t value) {
    return value < 0 ? -value : value;
}

/* Index of the last table entry in the transitions and floor whose column is at or left of x */
static uint16_t column_index(int16_t x) {
    uint16_t low = PIPE_ARC_FIRST;
    uint16_t high = PIPE_ARC_LAST;
    while (low < high) {
        uint16_t middle = (low + high + 1) >> 1;
        if ((int16_t) pipe_x(middle) <= x) low = middle;
        else high = middle - 1;
    }
    return low;
}

static void launch(uint16_t index, int16_t drift) {
    int32_t speed = rider.v;
    if (speed > LAUNCH_MAX) speed = LAUNCH_MAX;
    if (speed < -LAUNCH_MAX) speed = -LAUNCH_MAX;
    rider.vx = (int16_t) ((speed * pipe_tx(index)) >> 6) + drift;
    rider.vy = (int16_t) ((speed * pipe_ty(index)) >> 6);
    rider.x = (int16_t) (pipe_x(index) * 64);
    rider.y = (int16_t) (pipe_y(index) * 64);
    rider.peak_y = rider.y;
    rider.air_tick = 0;
    rider.combo_n = 0;
    /* Face into the pipe; only a spin changes that while in the air */
    rider.facing_left = drift < 0;
    rider.mode = RIDER_AIR;
    rider.launched = 1;
}

static void start_bail(uint8_t reason) {
    rider.bail_tick = 1;
    rider.bailed = 1;
    rider.bail_reason = reason;
    rider.bail_count++;
    rider.v /= BAIL_SPEED_KEPT;
    rider.combo_n = 0; /* a bail loses the tricks of that air */
}

static void land(uint16_t index) {
    int32_t along = (int32_t) rider.vx * pipe_tx(index) + (int32_t) rider.vy * pipe_ty(index);
    int16_t height = PIPE_LIP_Y - (rider.peak_y >> 6);
    /* Landing where the surface is all but vertical is a slam into the wall, and landing
     * facing against the direction of travel (an unpaired 180) is a fakie: both wipe out */
    uint8_t bad_angle = absolute(pipe_tx(index)) < LAND_TX_MIN;
    uint8_t fakie = (along > 0 && rider.facing_left) || (along < 0 && !rider.facing_left);
    rider.v = (int16_t) (along >> 6);
    rider.s = (int16_t) (index * 64);
    rider.mode = RIDER_RIDE;

    if (rider.trick != TRICK_NONE && !rider.trick_done) {
        /* Still mid-trick, the animation has not played through */
        start_bail(BAIL_MIDTRICK);
    } else if (bad_angle || fakie) {
        start_bail(fakie ? BAIL_FAKIE : BAIL_ANGLE);
    } else {
        /* A held grab that has played through joins the combo now */
        if (rider.trick != TRICK_NONE) combo_add(rider.trick);
        if (rider.combo_n) {
            /* The combo list stays readable this frame: landed_n is the one-frame credit event */
            rider.landed_n = rider.combo_n;
            rider.landed_height = height < 0 ? 0 : (uint8_t) height;
            if (rider.trick_count <= 255 - rider.combo_n) rider.trick_count += rider.combo_n;
        }
    }
    rider.trick = TRICK_NONE;
}

static void ride(uint16_t buttons) {
    uint16_t index = (uint16_t) (rider.s >> 6);
    int16_t slope = pipe_ty(index);
    int16_t flat = absolute(slope) < PUSH_SLOPE;

    rider.v += (int16_t) ((slope * GRAVITY + 32) >> 6);

    if (flat && !rider.pump_tick) {
        if ((buttons & BUTTON_RIGHT) && rider.v < PUSH_MAX) rider.v += PUSH_ACCEL;
        if ((buttons & BUTTON_LEFT) && rider.v > -PUSH_MAX) rider.v -= PUSH_ACCEL;
    }

    /* Rolling resistance, symmetric around zero */
    rider.v -= rider.v >= 0 ? (rider.v >> 9) : -((-rider.v) >> 9);

    if (rider.v > MAX_SPEED) rider.v = MAX_SPEED;
    if (rider.v < -MAX_SPEED) rider.v = -MAX_SPEED;

    rider.s += rider.v;

    if (rider.s <= 0) {
        if (rider.v < 0) {
            launch(0, DRIFT);
            return;
        }
        rider.s = 0;
    } else if (rider.s >= S_MAX) {
        if (rider.v > 0) {
            launch(PIPE_LEN - 1, -DRIFT);
            return;
        }
        rider.s = S_MAX;
    }

    if (rider.v > FACING_SPEED) rider.facing_left = 0;
    if (rider.v < -FACING_SPEED) rider.facing_left = 1;
}

static void fly(uint16_t buttons) {
    int16_t column, index;

    rider.vy += GRAVITY;
    rider.air_tick++;
    if ((buttons & BUTTON_RIGHT) && rider.vx < LEAN_MAX) rider.vx += LEAN_ACCEL;
    if ((buttons & BUTTON_LEFT) && rider.vx > -LEAN_MAX) rider.vx -= LEAN_ACCEL;

    rider.x += rider.vx;
    rider.y += rider.vy;
    if (rider.y < rider.peak_y) rider.peak_y = rider.y;
    if (rider.x < AIR_MIN_X) {
        rider.x = AIR_MIN_X;
        rider.vx = 0;
    } else if (rider.x > AIR_MAX_X) {
        rider.x = AIR_MAX_X;
        rider.vx = 0;
    }

    if (rider.vy > 0) {
        column = rider.x >> 6;
        index = column_index(column);
        if ((rider.y >> 6) >= (int16_t) pipe_y(index)) land(index);
    }
}

/* Tricks: A with a direction starts a grab, Y a spin, once the skater is in the air */
static void trick(uint16_t buttons) {
    uint16_t pressed = buttons & ~previous_buttons;
    const trick_info_t* info;

    if (rider.mode != RIDER_AIR) return;

    if (rider.trick == TRICK_NONE) {
        if (pressed & BUTTON_A) {
            if (buttons & BUTTON_UP) rider.trick = TRICK_METHOD;
            else if (buttons & (BUTTON_LEFT | BUTTON_RIGHT)) rider.trick = TRICK_MELON;
            else rider.trick = TRICK_INDY;
        } else if (pressed & BUTTON_Y) {
            rider.trick = (buttons & (BUTTON_UP | BUTTON_DOWN)) ? TRICK_SPIN360 : TRICK_SPIN180;
        }
        if (rider.trick == TRICK_NONE) return;
        rider.trick_tick = 0;
        rider.trick_done = 0;
    }

    info = &tricks[rider.trick];
    if (rider.trick_tick < info->count * TICKS_PER_ANIM_FRAME) {
        rider.trick_tick++;
        return;
    }

    /* The animation has played through: a grab keeps its pose while A is held */
    rider.trick_done = 1;
    if (info->holds && (buttons & BUTTON_A)) return;

    if (info->turns) rider.facing_left = !rider.facing_left;
    combo_add(rider.trick);
    rider.trick = TRICK_NONE;
}

/* Which skater frame to show this game frame */
static uint8_t choose_frame(void) {
    if (rider.bail_tick) {
        uint8_t step = (rider.bail_tick - 1) / BAIL_TICKS_PER_FRAME;
        if (step >= SKATER_ANIM_BAIL_COUNT) step = SKATER_ANIM_BAIL_COUNT - 1;
        return SKATER_ANIM_BAIL_FIRST + step;
    }
    if (rider.mode == RIDER_AIR) {
        if (rider.trick != TRICK_NONE) {
            const trick_info_t* info = &tricks[rider.trick];
            uint8_t step = rider.trick_tick / TICKS_PER_ANIM_FRAME;
            if (step >= info->count) step = info->count - 1;
            return info->first + step;
        }
        return SKATER_ANIM_AIR_FIRST + (rider.air_tick / AIR_TICKS_PER_FRAME) % SKATER_ANIM_AIR_COUNT;
    }
    return SKATER_ANIM_PUMP_FIRST
           + (rider.pump_tick ? (rider.pump_tick - 1) / TICKS_PER_ANIM_FRAME : RIDER_STAND_FRAME);
}

/* While bailed the skater slides to a stop and nothing else responds */
static void bail(void) {
    if (!rider.bail_tick) return;
    if (++rider.bail_tick > SKATER_ANIM_BAIL_COUNT * BAIL_TICKS_PER_FRAME + BAIL_HOLD) {
        rider.bail_tick = 0;
    }
}

/* Pumping: press B on a transition. The skater crouches, then extends, and the extension adds speed */
static void pump(uint16_t buttons) {
    uint16_t index = (uint16_t) (rider.s >> 6);
    int16_t slope = pipe_ty(index);

    if (rider.mode == RIDER_AIR) {
        rider.pump_tick = 0;
        return;
    }
    if (!rider.pump_tick && (buttons & BUTTON_B) && !(previous_buttons & BUTTON_B)) rider.pump_tick = 1;
    if (!rider.pump_tick) return;

    if (rider.pump_tick == PUMP_AT && absolute(slope) >= PUMP_SLOPE) {
        int16_t direction = sign(rider.v);
        if (direction == 0) direction = sign(slope);
        if (absolute(rider.v) < MAX_SPEED - PUMP_BOOST) rider.v += direction * PUMP_BOOST;
    }
    if (++rider.pump_tick > RIDER_PUMP_FRAMES) rider.pump_tick = 0;
}

void rider_init(void) {
    rider.mode = RIDER_RIDE;
    rider.facing_left = 0;
    rider.pump_tick = 0;
    rider.trick = TRICK_NONE;
    rider.combo_n = 0;
    rider.bail_tick = 0;
    rider.bail_reason = 0;
    rider.trick_count = 0;
    rider.bail_count = 0;
    rider.s = 2 * 64; /* drop in from the left lip */
    rider.v = 0;
    previous_buttons = 0;
    rider_update(0);
}

void rider_update(uint16_t buttons) {
    /* One-frame events from the previous update */
    rider.landed_n = 0;
    rider.bailed = 0;

    /* A bailed skater ignores the controls until back on the board */
    if (rider.bail_tick) buttons = 0;

    bail();
    pump(buttons);
    trick(buttons);
    if (rider.mode == RIDER_RIDE) ride(buttons);
    else fly(buttons);

    if (rider.mode == RIDER_RIDE) {
        uint16_t index = (uint16_t) (rider.s >> 6);
        int16_t inward = (int16_t) (((64 - absolute(pipe_tx(index))) * INWARD) >> 6);
        rider.draw_x = (int16_t) pipe_x(index) + (index < (PIPE_LEN >> 1) ? inward : -inward);
        rider.draw_y = pipe_y(index);
    } else {
        rider.draw_x = rider.x >> 6;
        rider.draw_y = rider.y >> 6;
    }

    rider.frame = choose_frame();
    previous_buttons = buttons;
}
