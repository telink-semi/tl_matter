/*
 * Copyright (c) 2026 Telink Semiconductor (Shanghai) Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Length of the device unique identifier, in bytes. */
#define TELINK_UNIQUE_ID_LEN 16

/**
 * Fill @p out with the 16-byte device unique identifier.
 *
 * The source is selected at build time with the TELINK_UNIQUE_ID_SOURCE Kconfig
 * choice in the SoC Kconfig (soc/telink/common/Kconfig.telink_unique_id in
 * tl_zephyr), which MCUboot uses as well:
 *
 *   - CHIP_ID:  the 16 bytes stored in the eFuse chip ID area
 *               (efuse_get_chip_id()). Default on B92 and TL521X.
 *   - IEEE_MAC: the 8-byte eFuse IEEE address (efuse_get_ieee_addr())
 *               followed by eight 0x00 bytes. Default on TL323X.
 *
 * The factory tool that encrypts the DAC private key must be given exactly
 * the same 16 bytes for the device, see scripts/tools/telink/readme.md.
 *
 * @param out      destination buffer, at least TELINK_UNIQUE_ID_LEN bytes
 * @param out_len  size of @p out
 *
 * @return 0 on success, -1 if @p out is too small or the eFuse read fails
 */
int telink_unique_id_get(uint8_t * out, size_t out_len);

#ifdef __cplusplus
}
#endif
