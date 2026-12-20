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
 * Bounce buffer for loading into memory that is not mapped: a chunk is read into it, then
 * copied by DMA to its physical destination (a palloc'd page or video memory). The buffer
 * sits at a fixed address so it can never straddle a 16 KB page, which neither read() nor
 * the DMA allows. See asset_load_chunks.
 */
#define ASSET_CHUNK_BYTES 2304

/*
 * Read `bytes` from `dev` in chunks of at most ASSET_CHUNK_BYTES and DMA each chunk to the
 * physical address `destination` onwards.
 */
zos_err_t asset_load_chunks(zos_dev_t dev, uint32_t destination, uint16_t bytes);

/* Physical address of the page with the given palloc index */
#define PAGE_PHYSICAL(index) ((uint32_t) (index) << 14)

#endif
