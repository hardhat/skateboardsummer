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

#endif
