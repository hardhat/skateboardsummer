// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#ifndef DMA_H
#define DMA_H

#include <stdint.h>

/*
 * Copy `length` bytes between physical addresses with one Video Board DMA transfer, which
 * halts the Z80 meanwhile. Neither side may cross a 16 KB page that is not physically
 * contiguous, so callers keep each transfer inside one page.
 */
void dma_copy(uint32_t source, uint32_t destination, uint16_t length);

#endif
