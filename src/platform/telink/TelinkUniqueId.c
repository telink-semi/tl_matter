/*
 * Copyright (c) 2026 Telink Semiconductor (Shanghai) Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Device unique identifier for secure programming and for the chip ID
 * characteristic. The 16-byte value is composed from one of the eFuse
 * interfaces; which one is a build-time choice made in the SoC Kconfig
 * (soc/telink/common/Kconfig.telink_unique_id in tl_zephyr) so that MCUboot
 * and the application read the same bytes from eFuse.
 */

#include "TelinkUniqueId.h"

#include <string.h>

/*
 * eFuse interfaces available per SoC family:
 *
 *   B92                              chip ID, declared in sys.h
 *   TL321X / TL323X / TL521X         chip ID and IEEE address, declared in efuse.h
 *   B91, TL322X, TL721X, ...         neither
 *
 * Keep the list in sync with the Kconfig options; the helper still
 * compiles for the parts without an interface so that the source list in
 * BUILD.gn does not have to be conditional.
 */
#if defined(CONFIG_SOC_RISCV_TELINK_B92)
#include "sys.h"
#define TELINK_UNIQUE_ID_HAS_CHIP_ID 1
#define TELINK_UNIQUE_ID_HAS_IEEE_ADDR 0
#elif defined(CONFIG_SOC_RISCV_TELINK_TL321X) || defined(CONFIG_SOC_RISCV_TELINK_TL323X) || \
    defined(CONFIG_SOC_RISCV_TELINK_TL521X)
#include "efuse.h"
#define TELINK_UNIQUE_ID_HAS_CHIP_ID 1
#define TELINK_UNIQUE_ID_HAS_IEEE_ADDR 1
#else
#define TELINK_UNIQUE_ID_HAS_CHIP_ID 0
#define TELINK_UNIQUE_ID_HAS_IEEE_ADDR 0
#endif

#if defined(CONFIG_TELINK_UNIQUE_ID_SOURCE_IEEE_MAC) && !TELINK_UNIQUE_ID_HAS_IEEE_ADDR
#error "The selected SoC has no eFuse IEEE address; use the chip ID source"
#endif

int telink_unique_id_get(uint8_t * out, size_t out_len)
{
    if (out == NULL || out_len < TELINK_UNIQUE_ID_LEN)
    {
        return -1;
    }

    /* The unused upper half of the IEEE address variant stays 0x00. */
    memset(out, 0, TELINK_UNIQUE_ID_LEN);

#if defined(CONFIG_TELINK_UNIQUE_ID_SOURCE_IEEE_MAC)
    /*
     * TL323X convention: 8-byte eFuse IEEE address + 8 bytes of 0x00.
     * The TL323X eFuse chip ID area has no valid value, the address released
     * with the device is the only per-device identifier.
     */
    if (efuse_get_ieee_addr(out) != DRV_API_SUCCESS)
    {
        return -1;
    }
#elif defined(CONFIG_SOC_RISCV_TELINK_B92)
    /* The B9x interface reports success with a non-zero return value. */
    if (efuse_get_chip_id(out) == 0)
    {
        return -1;
    }
#elif TELINK_UNIQUE_ID_HAS_CHIP_ID
    /* 16-byte eFuse chip ID area, used as is. */
    if (efuse_get_chip_id(out) != DRV_API_SUCCESS)
    {
        return -1;
    }
#else
    /* No eFuse interface on this SoC: report the failure to the caller. */
    return -1;
#endif

    return 0;
}
