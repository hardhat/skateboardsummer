// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <zgdk.h>

#include "preview.h"
#include "skater_frames.h"

typedef struct {
    uint8_t first;
    uint8_t count;
} animation_t;

static const animation_t animations[] = {
    {SKATER_ANIM_PUMP_FIRST, SKATER_ANIM_PUMP_COUNT},
    {SKATER_ANIM_AIR_FIRST, SKATER_ANIM_AIR_COUNT},
    {SKATER_ANIM_INDY_FIRST, SKATER_ANIM_INDY_COUNT},
    {SKATER_ANIM_MELON_FIRST, SKATER_ANIM_MELON_COUNT},
    {SKATER_ANIM_METHOD_FIRST, SKATER_ANIM_METHOD_COUNT},
    {SKATER_ANIM_SPIN180_FIRST, SKATER_ANIM_SPIN180_COUNT},
    {SKATER_ANIM_SPIN360_FIRST, SKATER_ANIM_SPIN360_COUNT},
    {SKATER_ANIM_BAIL_FIRST, SKATER_ANIM_BAIL_COUNT},
};
#define ANIMATION_COUNT (sizeof(animations) / sizeof(animations[0]))

uint8_t preview_active;
uint8_t preview_animation;
uint8_t preview_facing_left;
uint8_t preview_ticks_per_frame = 6;

static uint8_t step;
static uint8_t tick;
static uint8_t paused;
static uint16_t previous;

uint8_t preview_update(uint16_t buttons) {
    uint16_t pressed = buttons & ~previous;
    previous = buttons;

    if (pressed & BUTTON_START) {
        preview_active = !preview_active;
        step = 0;
        tick = 0;
    }
    if (!preview_active) return 0;

    if (pressed & BUTTON_R) {
        preview_animation = (preview_animation + 1) % ANIMATION_COUNT;
        step = 0;
    }
    if (pressed & BUTTON_L) {
        preview_animation = (preview_animation + ANIMATION_COUNT - 1) % ANIMATION_COUNT;
        step = 0;
    }
    if (pressed & BUTTON_LEFT) preview_facing_left = 1;
    if (pressed & BUTTON_RIGHT) preview_facing_left = 0;
    if ((pressed & BUTTON_UP) && preview_ticks_per_frame > 1) preview_ticks_per_frame--;
    if ((pressed & BUTTON_DOWN) && preview_ticks_per_frame < 30) preview_ticks_per_frame++;
    if (pressed & BUTTON_B) paused = !paused;

    if (!paused && ++tick >= preview_ticks_per_frame) {
        tick = 0;
        step = (step + 1) % animations[preview_animation].count;
    }
    return animations[preview_animation].first + step;
}
