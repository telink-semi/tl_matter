/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Application-owned Zigbee configuration entry point.
 *
 * The vendor stack includes "app_cfg.h" from proj/tl_common.h. The
 * application owns this configuration; for now it reuses the Telink
 * sampleLight defaults, but application-specific settings can replace this
 * content without touching the hal_telink module.
 */
#ifndef APP_CFG_H
#define APP_CFG_H

#define ZCL_ON_OFF_SUPPORT      1
#define ZCL_LEVEL_CTRL_SUPPORT  1

#include "stack_cfg.h"

typedef enum {
    EV_POLL_ED_DETECT,
    EV_POLL_HCI,
    EV_POLL_IDLE,
    EV_POLL_MAX,
} ev_poll_e;

#endif /* APP_CFG_H */
