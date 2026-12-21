// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <string.h>
#include <zgdk.h>

#include "game.h"
#include "hud.h"
#include "music.h"
#include "pipe_profile.h"
#include "preview.h"
#include "rider.h"
#include "score.h"
#include "scene.h"
#include "skater.h"
#include "skater_frames.h"

/* Sprite coordinates are offset by 16 from the screen */
#define SPRITE_OFFSET   16
#define ATTEMPT_FRAMES  (60 * 60)  /* 60 seconds per attempt */
#define ATTEMPTS        3
#define POPUP_FRAMES    90

enum { ST_TITLE, ST_PLAY, ST_PAUSE, ST_PREVIEW, ST_JUDGES, ST_TABLE };

/* Globals so the emulator console can watch the flow through the map file */
uint8_t dbg_state;
uint16_t dbg_time_left;
uint16_t dbg_frames;   /* bumps once per game loop: proves the loop is alive */
zos_err_t dbg_song_err; /* last bgm_load_file result (title at boot, run song on START) */

static gfx_context* ctx;
static uint8_t state;
static uint8_t attempt;
static uint8_t preview_return;
static uint16_t time_left;
static uint16_t shown_total;    /* last HUD values drawn, to avoid rewriting every frame */
static uint16_t shown_seconds;
static uint8_t popup_frames;    /* game frames the trick popup stays up */
static uint8_t preview_frame;
static char line[21];

static const highscore_t default_scores[HISCORES_COUNT] = {
    {{'A', 'A', 'A'}, 1500}, {{'Z', 'Z', 'Z'}, 1200}, {{'M', 'N', 'N'}, 950},
    {{'J', 'O', 'E'}, 700},  {{'A', 'C', 'E'}, 500},  {{'T', 'N', 'Y'}, 300},
    {{' ', ' ', ' '}, 200},  {{' ', ' ', ' '}, 100},  {{' ', ' ', ' '}, 0},
    {{' ', ' ', ' '}, 0},
};
static hiscore_config_t hiscore_cfg = {
    NULL, SCENE_COLS, SCENE_ROWS, 1, 0, default_scores, "h:/skate.hsc"
};

/* Append value in decimal to p, return the new end. The caller keeps line[] in bounds. */
static char* fmt(char* p, uint16_t value) {
    char digits[6];
    uint8_t n = 0;
    do digits[n++] = '0' + value % 10, value /= 10; while (value);
    while (n) *p++ = digits[--n];
    *p = '\0';
    return p;
}

static char* copy(char* p, const char* text) {
    while (*text) *p++ = *text++;
    *p = '\0';
    return p;
}

static void show_title(void) {
    hud_clear();
    hud_text_centered("SKATEBOARD", 2);
    hud_text_centered("SUMMER", 3);
    hud_text_centered("PRESS START", 9);
    hud_text_centered("B: ANIMATION PREVIEW", 13);
    hud_text_centered("SELECT QUIT", 14);
    dbg_song_err = bgm_load_file("title.zmt"); /* every way back to the title brings its song back */
    bgm_play();
}

static void update_hud(void) {
    uint16_t seconds = time_left / 60;
    if (seconds != shown_seconds) {
        hud_u16(seconds, 19, 0, 2);
        shown_seconds = seconds;
    }
    if (score_total != shown_total) {
        hud_u16(score_total, 10, 0, 5);
        shown_total = score_total;
    }
}

static void start_attempt(void) {
    score_start_attempt();
    rider_init();
    time_left = ATTEMPT_FRAMES;
    shown_total = 0xFFFF;
    shown_seconds = 0xFFFF;
    popup_frames = 0;
    hud_clear();
    hud_text("SCORE 00000  TIME 60", 0, 0);
    line[0] = 'T'; line[1] = 'R'; line[2] = 'Y'; line[3] = ' ';
    line[4] = '0' + attempt;
    line[5] = '/'; line[6] = '0' + ATTEMPTS; line[7] = '\0';
    hud_text(line, 0, 1);
}

static void show_popup(const char* name, uint16_t points) {
    char* p = copy(line, name);
    *p++ = ' ';
    fmt(p, points);
    hud_text_centered(line, 2);
    popup_frames = POPUP_FRAMES;
}

static void show_judges(void) {
    char* p;
    hud_clear();
    p = copy(line, "ATTEMPT ");
    fmt(p, attempt);
    hud_text_centered(line, 4);
    p = copy(line, "SCORE ");
    fmt(p, score_attempt);
    hud_text_centered(line, 6);
    p = copy(line, "TRICKS ");
    p = fmt(p, score_tricks);
    p = copy(p, " BAILS ");
    fmt(p, score_bails);
    hud_text_centered(line, 7);
    p = copy(line, "BEST ");
    p = copy(p, score_trick_name(score_best_trick));
    *p++ = ' ';
    fmt(p, score_best_value);
    hud_text_centered(line, 8);
    hud_text_centered("PRESS START", 12);
}

/* One 60 second attempt: ride, score the events rider_update reports, run the timer */
static void play_update(uint16_t buttons, uint16_t pressed) {
    uint8_t i, best;

    if (pressed & BUTTON_SELECT) {
        state = ST_TITLE;
        show_title();
        return;
    }
    if (pressed & BUTTON_START) {
        state = ST_PAUSE;
        bgm_mute();
        hud_text_centered("PAUSED", 7);
        return;
    }

    rider_update(buttons);

    if (rider.landed_n) {
        uint16_t points = score_landed(rider.combo, rider.landed_n, rider.landed_height);
        best = rider.combo[0];
        for (i = 1; i < rider.landed_n; i++) {
            if (rider.combo[i] > best) best = rider.combo[i];
        }
        show_popup(score_trick_name(best), points);
    } else if (rider.bailed) {
        score_bail();
        show_popup(rider.bail_reason == BAIL_FAKIE ? "FAKIE!"
                 : rider.bail_reason == BAIL_ANGLE ? "SLAM!" : "BAIL", 0);
    }

    if (time_left) time_left--;
    update_hud();

    if (popup_frames && !--popup_frames) hud_clear_row(2);

    /* The attempt ends when the clock runs out and the skater is back on the board */
    if (!time_left && rider.mode == RIDER_RIDE && !rider.bail_tick) {
        state = ST_JUDGES;
        show_judges();
    }
}

/* The attempt's score is posted; START rides the next attempt, or ends the run */
static void judges_update(uint16_t pressed) {
    int8_t rank;

    if (pressed & BUTTON_SELECT) {
        state = ST_TITLE;
        show_title();
    }
    if (!(pressed & BUTTON_START)) return;

    if (attempt < ATTEMPTS) {
        attempt++;
        start_attempt();
        state = ST_PLAY;
        return;
    }

    hud_clear();
    hud_text_centered("FINAL SCORE", 5);
    fmt(copy(line, ""), score_total);
    hud_text_centered(line, 6);
    bgm_mute(); /* hiscore_add blocks in its own loop: stop any held note first */
    rank = hiscore_add(score_total);
    input_flush();
    if (rank >= 0) {
        state = ST_TITLE;
        attempt = 1;
        show_title();
    } else {
        hiscore_show();
        hud_text_centered("PRESS START", 14);
        state = ST_TABLE;
    }
}

void game_run(gfx_context* context) {
    uint16_t buttons, pressed, previous = 0;
    uint8_t frame, facing;
    int16_t sprite_x, sprite_y;

    ctx = context;
    hud_init(ctx);
    hiscore_cfg.context = ctx;
    hiscore_init(&hiscore_cfg);
    bgm_init();

    state = ST_TITLE;
    attempt = 1;
    score_total = 0;
    show_title(); /* loads and starts the title song */

    while (true) {
        dbg_frames++;
        buttons = input_read();
        pressed = buttons & ~previous;
        previous = buttons;
        dbg_state = state;
        dbg_time_left = time_left;

        /* Pause and the preview freeze the song, every other screen advances it.
         * Tick before the switch: the frame that enters a silent state must not
         * play one more step after the mute. */
        if (state != ST_PAUSE && state != ST_PREVIEW) bgm_tick();

        switch (state) {
            case ST_TITLE:
                if (pressed & BUTTON_SELECT) {
                    bgm_mute();
                    return;
                }
                if (pressed & BUTTON_B) {
                    preview_return = ST_TITLE;
                    preview_reset();
                    bgm_mute();
                    hud_clear();
                    state = ST_PREVIEW;
                }
                if (pressed & BUTTON_START) {
                    score_total = 0;
                    attempt = 1;
                    start_attempt();
                    dbg_song_err = bgm_load_file("play.zmt"); /* the run gets the surf riff */
                    bgm_play();
                    state = ST_PLAY;
                }
                break;

            case ST_PLAY:
                play_update(buttons, pressed);
                break;

            case ST_PAUSE:
                if (pressed & BUTTON_SELECT) {
                    state = ST_TITLE;
                    attempt = 1;
                    show_title();
                }
                if (pressed & BUTTON_B) {
                    preview_return = ST_PAUSE;
                    preview_reset();
                    bgm_mute();
                    hud_clear();
                    state = ST_PREVIEW;
                }
                if (pressed & BUTTON_START) {
                    hud_clear_row(7);
                    state = ST_PLAY;
                }
                break;

            case ST_PREVIEW:
                preview_frame = preview_update(buttons);
                if (pressed & BUTTON_START) {
                    if (preview_return == ST_TITLE) show_title();
                    else hud_text_centered("PAUSED", 7);
                    state = preview_return;
                }
                break;

            case ST_JUDGES:
                judges_update(pressed);
                break;

            case ST_TABLE:
                if (pressed & BUTTON_START) {
                    hiscore_hide();
                    state = ST_TITLE;
                    attempt = 1;
                    show_title();
                }
                break;
        }

        /* Where the skater stands depends on the state */
        if (state == ST_PLAY || state == ST_PAUSE) {
            frame = rider.frame;
            facing = rider.facing_left;
            sprite_x = rider.draw_x - SKATER_CENTER_X + SPRITE_OFFSET;
            sprite_y = rider.draw_y - SKATER_FEET_Y + SPRITE_OFFSET;
            if (sprite_y < 0) sprite_y = 0; /* sprites cannot go above the top of the screen */
        } else if (state == ST_PREVIEW) {
            frame = preview_frame;
            facing = preview_facing_left;
            sprite_x = 160 - SKATER_CENTER_X + SPRITE_OFFSET;
            sprite_y = PIPE_FLOOR_Y - SKATER_FEET_Y + SPRITE_OFFSET;
        } else {
            frame = SKATER_ANIM_PUMP_FIRST + RIDER_STAND_FRAME;
            facing = 0;
            sprite_x = 160 - SKATER_CENTER_X + SPRITE_OFFSET;
            sprite_y = PIPE_FLOOR_Y - SKATER_FEET_Y + SPRITE_OFFSET;
        }

        /* DMA the animation frame into the hidden tile block during the active display */
        skater_stream(frame);

        /* then show it by swapping the sprites' tiles in vblank */
        gfx_wait_vblank(ctx);
        skater_present(ctx, sprite_x, sprite_y, facing);
        gfx_wait_end_vblank(ctx);
    }
}
