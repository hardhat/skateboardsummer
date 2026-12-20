// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

#include <stdint.h>
#include <zos_errors.h>
#include <zos_vfs.h>

#include "assets.h"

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
