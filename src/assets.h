// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef ASSETS_H
#define ASSETS_H

#include <stdint.h>
#include <zos_errors.h>
#include <zos_vfs.h>

/*
 * Open a generated asset: the given path if any, else `name` in the current directory,
 * else `h:/bin/name` (the emulator's host folder). Returns a device, or negative error.
 */
zos_dev_t asset_open(const char* name, const char* path);

/* read() may return fewer bytes than asked: keep going until `bytes` have been read */
zos_err_t asset_read(zos_dev_t dev, void* buffer, uint16_t bytes);

/*
 * Scratch page at 0xE000, between the program below it and the stack above it.
 * It starts life as the bounce buffer for loading into memory that is not
 * mapped: a chunk is read into it, then copied by DMA to its physical
 * destination (a palloc'd page or video memory). The buffer sits at a fixed
 * address so it can never straddle a 16 KB page, which neither read() nor the
 * DMA allows. Only the boot load uses it, so src/music.c reuses the whole page
 * afterwards to hold the ZMT bytes of the current song. The linker does not
 * check absolute placements against the program, so the program must stay
 * below ASSET_SCRATCH_ADDR (watch s__HEAP in the map file).
 */
#define ASSET_SCRATCH_ADDR 0xE000
#define ASSET_SCRATCH_BYTES 4096
#define ASSET_CHUNK_BYTES 2304
extern uint8_t __at(ASSET_SCRATCH_ADDR) asset_scratch[ASSET_SCRATCH_BYTES];

/*
 * Read `bytes` from `dev` in chunks of at most ASSET_CHUNK_BYTES and DMA each chunk to the
 * physical address `destination` onwards.
 */
zos_err_t asset_load_chunks(zos_dev_t dev, uint32_t destination, uint16_t bytes);

/* Physical address of the page with the given palloc index */
#define PAGE_PHYSICAL(index) ((uint32_t) (index) << 14)

#endif
