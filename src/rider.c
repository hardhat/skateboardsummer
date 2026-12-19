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

/* On a steep part the board is drawn this many pixels inward so the skater stays clear of the wall */
#define INWARD 10

#define S_MAX ((int16_t) ((PIPE_LEN - 1) * 64))
#define AIR_MIN_X ((int16_t) (PIPE_LEFT_WALL_X * 64))
#define AIR_MAX_X ((int16_t) (PIPE_RIGHT_WALL_X * 64))

/* Global so the emulator console can inspect it through the map file */
rider_t rider;

static uint16_t previous_buttons;

static int16_t sign(int16_t value) {
    return value > 0 ? 1 : (value < 0 ? -1 : 0);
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
        if ((int16_t) pipe_x[middle] <= x) low = middle;
        else high = middle - 1;
    }
    return low;
}

static void launch(uint16_t index, int16_t drift) {
    int32_t speed = rider.v;
    if (speed > LAUNCH_MAX) speed = LAUNCH_MAX;
    if (speed < -LAUNCH_MAX) speed = -LAUNCH_MAX;
    rider.vx = (int16_t) ((speed * pipe_tx[index]) >> 6) + drift;
    rider.vy = (int16_t) ((speed * pipe_ty[index]) >> 6);
    rider.x = (int16_t) (pipe_x[index] * 64);
    rider.y = (int16_t) (pipe_y[index] * 64);
    rider.mode = RIDER_AIR;
}

static void land(uint16_t index) {
    int32_t along = (int32_t) rider.vx * pipe_tx[index] + (int32_t) rider.vy * pipe_ty[index];
    rider.v = (int16_t) (along >> 6);
    rider.s = (int16_t) (index * 64);
    rider.mode = RIDER_RIDE;
}

static void ride(uint16_t buttons) {
    uint16_t index = (uint16_t) (rider.s >> 6);
    int16_t slope = pipe_ty[index];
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
    if ((buttons & BUTTON_RIGHT) && rider.vx < LEAN_MAX) rider.vx += LEAN_ACCEL;
    if ((buttons & BUTTON_LEFT) && rider.vx > -LEAN_MAX) rider.vx -= LEAN_ACCEL;

    rider.x += rider.vx;
    rider.y += rider.vy;
    if (rider.x < AIR_MIN_X) {
        rider.x = AIR_MIN_X;
        rider.vx = 0;
    } else if (rider.x > AIR_MAX_X) {
        rider.x = AIR_MAX_X;
        rider.vx = 0;
    }

    if (rider.vx > FACING_SPEED) rider.facing_left = 0;
    if (rider.vx < -FACING_SPEED) rider.facing_left = 1;

    if (rider.vy > 0) {
        column = rider.x >> 6;
        index = column_index(column);
        if ((rider.y >> 6) >= (int16_t) pipe_y[index]) land(index);
    }
}

/* Pumping: press B on a transition. The skater crouches, then extends, and the extension adds speed */
static void pump(uint16_t buttons) {
    uint16_t index = (uint16_t) (rider.s >> 6);
    int16_t slope = pipe_ty[index];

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
    rider.s = 2 * 64; /* drop in from the left lip */
    rider.v = 0;
    previous_buttons = 0;
    rider_update(0);
}

void rider_update(uint16_t buttons) {
    pump(buttons);
    if (rider.mode == RIDER_RIDE) ride(buttons);
    else fly(buttons);

    if (rider.mode == RIDER_RIDE) {
        uint16_t index = (uint16_t) (rider.s >> 6);
        int16_t inward = (int16_t) (((64 - absolute(pipe_tx[index])) * INWARD) >> 6);
        rider.draw_x = (int16_t) pipe_x[index] + (index < (PIPE_LEN >> 1) ? inward : -inward);
        rider.draw_y = pipe_y[index];
    } else {
        rider.draw_x = rider.x >> 6;
        rider.draw_y = rider.y >> 6;
    }

    rider.frame = SKATER_ANIM_PUMP_FIRST
                  + (rider.pump_tick ? (rider.pump_tick - 1) / TICKS_PER_ANIM_FRAME : RIDER_STAND_FRAME);
    previous_buttons = buttons;
}
