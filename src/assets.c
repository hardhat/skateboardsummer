// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <zos_errors.h>
#include <zos_vfs.h>
#include <zvb_dma.h>

#include "assets.h"
#include "dma.h"

#define HOST_BIN_DIR "h:/bin/"

zos_dev_t asset_open(const char* name, const char* path) {
    char host_path[32];
    zos_dev_t dev;
    uint8_t i = 0;
    const char* dir = HOST_BIN_DIR;

    if (path) return open(path, O_RDONLY);

    dev = open(name, O_RDONLY);
    if (dev >= 0) return dev;

    while (*dir) host_path[i++] = *dir++;
    while (*name && i < sizeof(host_path) - 1) host_path[i++] = *name++;
    host_path[i] = 0;
    return open(host_path, O_RDONLY);
}

zos_err_t asset_read(zos_dev_t dev, void* buffer, uint16_t bytes) {
    uint8_t* p = (uint8_t*) buffer;
    while (bytes) {
        uint16_t size = bytes;
        zos_err_t err = read(dev, p, &size);
        if (err != ERR_SUCCESS) return err;
        if (size == 0) return ERR_FAILURE;
        p += size;
        bytes -= size;
    }
    return ERR_SUCCESS;
}

/*
 * The program occupies 0x4000 upwards and the stack grows down from 0xFFFF, so the scratch
 * page lives in between at a fixed address; see the comment in assets.h.
 */
uint8_t __at(ASSET_SCRATCH_ADDR) asset_scratch[ASSET_SCRATCH_BYTES];

zos_err_t asset_load_chunks(zos_dev_t dev, uint32_t destination, uint16_t bytes) {
    uint32_t source = zvb_dma_virt_to_phys(asset_scratch);
    while (bytes) {
        uint16_t chunk = bytes < ASSET_CHUNK_BYTES ? bytes : ASSET_CHUNK_BYTES;
        zos_err_t err = asset_read(dev, asset_scratch, chunk);
        if (err != ERR_SUCCESS) return err;
        dma_copy(source, destination, chunk);
        destination += chunk;
        bytes -= chunk;
    }
    return ERR_SUCCESS;
}
