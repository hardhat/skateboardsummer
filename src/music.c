// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

/*
 * Background music through ZGDK's tracker (zgdk/sound/tracker.h).
 *
 * A song is a ZMT file read whole through the scratch page at 0xE000 and then
 * copied into song_store: the scratch page is reused by later asset loads, so
 * the parsed song must not point there - song_store is ordinary program RAM
 * and the parsed song keeps its byte pointers there. A decoded pattern costs
 * 768 bytes of RAM, far
 * too much to hold every pattern of a 60 s song, so the module keeps a pool of
 * BGM_POOL_SLOTS pattern structs and points track.patterns[] at them. After
 * every tick it decodes from the song bytes the pattern the arrangement moves
 * to next (one step at a time, zmt_pattern_rom_load) into a slot holding a
 * pattern that stopped playing: the prefetch has a whole section, seconds, of
 * margin. zmt_pattern_rom_load inits the struct first, so slots are safe to
 * hand to another pattern.
 *
 * The tracker keeps its playhead in module globals shared by every track, and
 * zmt_track_reset calls zmt_pattern_reset on all of track.patterns[], so the
 * song load aliases every pattern index at a pool slot up front; the aliases
 * are fixed to real contents by ensure_pattern before a pattern can play.
 */
#include <stdint.h>
#include <zgdk/sound/tracker.h>

#include "assets.h"
#include "music.h"

#define BGM_POOL_SLOTS 4
#define NO_SLOT        0xFF

static track_t song;
static pattern_t pool[BGM_POOL_SLOTS];
static uint8_t slot_owner[BGM_POOL_SLOTS]; /* the pattern index living in each slot */
static uint16_t pattern_pos[NUM_PATTERNS]; /* each pattern's offset in the song bytes */
static uint8_t loaded;                     /* the song bytes parsed, patterns pending */
static uint8_t playing;

/* The song bytes live here, not in the 0xE000 scratch page: the scratch page
 * is reused by every later asset load (sprite pages keep reloading through
 * it), while the parsed song keeps byte pointers into its source until the
 * next song replaces it. */
#define BGM_SONG_MAX 3072
static uint8_t song_store[BGM_SONG_MAX];

/* Walk one pattern's bitmaps the way zmt_pattern_rom_load reads them, without
 * writing anything, to find where the next pattern starts in the song bytes. */
static uint8_t* skip_pattern(uint8_t* p) {
    uint8_t vbits = *p++, v, j, cells;
    uint32_t sbits;
    for (v = 0; v < NUM_VOICES; v++) {
        if (!(vbits & (1 << v))) continue;
        sbits = (uint32_t) p[0] | ((uint32_t) p[1] << 8)
              | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
        p += 4;
        for (j = 0; j < STEPS_PER_PATTERN; j++) {
            if (!(sbits & (1UL << j))) continue;
            cells = (uint8_t) (*p++ & 0x0F); /* one byte per set cell: note, wave, fx1, fx2 */
            p += (cells & 1) + ((cells >> 1) & 1) + ((cells >> 2) & 1) + ((cells >> 3) & 1);
        }
    }
    return p;
}

static uint8_t bgm_load(uint8_t* zmt, uint16_t len) {
    uint8_t* p = zmt;
    uint8_t i;
    if (len < 18 || p[0] != 'Z' || p[1] != 'M' || p[2] != 'T' || p[3] != 0) return 0;
    zmt_track_init(&song);
    for (i = 0; i < TRACKER_TITLE_LEN; i++) song.title[i] = (char) p[4 + i];
    song.tempo = p[16];
    song.current_tempo = p[16];
    song.pattern_count = p[17];
    if (song.pattern_count == 0 || song.pattern_count > NUM_PATTERNS) return 0;
    p += 18;
    zmt_arrangement_rom_load(song.arrangement, &p);
    for (i = 0; i < song.pattern_count; i++) {
        pattern_pos[i] = (uint16_t) (p - zmt);
        p = skip_pattern(p);
        if (p > zmt + len) return 0; /* truncated song */
    }
    for (i = 0; i < BGM_POOL_SLOTS; i++) slot_owner[i] = NO_SLOT;
    for (i = 0; i < song.pattern_count; i++) song.patterns[i] = &pool[i % BGM_POOL_SLOTS];
    loaded = 1;
    return 1;
}

static uint8_t bgm_copy(uint8_t* zmt, uint16_t len) {
    uint16_t i;
    if (!len || len > BGM_SONG_MAX) return 0;
    for (i = 0; i < len; i++) song_store[i] = zmt[i];
    return bgm_load(song_store, len);
}

zos_err_t bgm_load_file(const char* name) {
    zos_dev_t dev = asset_open(name, 0);
    uint16_t n = 0;
    if (dev < 0) return (zos_err_t) dev;
    while (n < ASSET_SCRATCH_BYTES) {
        uint16_t want = ASSET_SCRATCH_BYTES - n;
        zos_err_t err = read(dev, &asset_scratch[n], &want);
        if (err != ERR_SUCCESS) { close(dev); return err; }
        if (want == 0) break; /* EOF */
        n += want;
    }
    close(dev);
    return bgm_copy(asset_scratch, n) ? ERR_SUCCESS : ERR_FAILURE;
}

/* Make sure pool slot contents back track.patterns[idx], decoding from the song
 * bytes into the slot whose pattern stopped playing if none holds it yet. */
static void ensure_pattern(uint8_t idx) {
    uint8_t i, slot = BGM_POOL_SLOTS;
    uint8_t now = zmt_track_get_pattern(&song);
    if (idx >= song.pattern_count) return;
    for (i = 0; i < BGM_POOL_SLOTS; i++) {
        if (slot_owner[i] == idx) { song.patterns[idx] = &pool[i]; return; }
    }
    for (i = 0; i < BGM_POOL_SLOTS; i++)
        if (slot_owner[i] == NO_SLOT) { slot = i; break; }
    if (slot == BGM_POOL_SLOTS) /* evict: the pool is bigger than any live pair */
        for (i = 0; i < BGM_POOL_SLOTS; i++)
            if (slot_owner[i] != now) { slot = i; break; }
    if (slot == BGM_POOL_SLOTS) return;
    {
        uint8_t* p = song_store + pattern_pos[idx];
        zmt_pattern_rom_load(&pool[slot], &p);
        slot_owner[slot] = idx;
        song.patterns[idx] = &pool[slot];
    }
}

/* The pattern the tracker will select at the end of the current arrangement
 * cell: the next cell, or the first one again when the list runs out. */
static uint8_t next_cell_pattern(void) {
    uint8_t nx = zmt_track_get_arrangement(&song) + 1;
    if (nx >= NUM_ARRANGEMENTS || song.arrangement[nx].pattern_index >= song.pattern_count)
        return song.arrangement[0].pattern_index;
    return song.arrangement[nx].pattern_index;
}

void bgm_init(void) {
    zmt_reset(VOL_75);
}

void bgm_play(void) {
    if (!loaded) return;
    zmt_track_reset(&song, 1);
    ensure_pattern(zmt_track_get_pattern(&song));
    ensure_pattern(next_cell_pattern());
    playing = 1;
}

void bgm_mute(void) {
    zmt_sound_off();
}

void bgm_tick(void) {
    if (!playing) return;
    zmt_tick(&song, 1);
    /* the pattern just entered was prefetched as `next` during the last
     * section; re-check it, then look ahead to the following one */
    ensure_pattern(zmt_track_get_pattern(&song));
    ensure_pattern(next_cell_pattern());
}
