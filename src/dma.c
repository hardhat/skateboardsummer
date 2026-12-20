// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <string.h>
#include <zvb_dma.h>
#include <zvb_hardware.h>

#include "dma.h"

#define PAGE_SIZE 0x4000

static uint8_t descriptor_storage[2 * sizeof(zvb_dma_descriptor_t)];

/* A descriptor must not straddle a 16KB page, as the DMA reads it by physical address */
static zvb_dma_descriptor_t* page_safe_descriptor(void) {
    uint8_t* storage = descriptor_storage;
    uint16_t page_left = PAGE_SIZE - ((uintptr_t) storage & (PAGE_SIZE - 1));
    if (page_left < sizeof(zvb_dma_descriptor_t)) storage += page_left;
    return (zvb_dma_descriptor_t*) storage;
}

void dma_copy(uint32_t source, uint32_t destination, uint16_t length) {
    zvb_dma_descriptor_t* desc = page_safe_descriptor();
    uint8_t bank = zvb_config_dev_idx;

    memset(desc, 0, sizeof(*desc));
    desc->flags.raw = DMA_DESC_LAST;
    desc->length = length;
    zvb_dma_set_read(desc, source);
    zvb_dma_set_write(desc, destination);
    zvb_dma_start_transfer(desc);
    zvb_config_dev_idx = bank;
}
