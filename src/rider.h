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
} rider_t;

extern rider_t rider;

void rider_init(void);

/* Advance one frame. `buttons` is the ZGDK input mask. */
void rider_update(uint16_t buttons);

#endif
