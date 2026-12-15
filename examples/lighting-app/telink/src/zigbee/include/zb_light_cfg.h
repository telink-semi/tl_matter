/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr entry point for the Telink Zigbee SDK sampleLight application.
 */
#ifndef ZB_LIGHT_CFG_H
#define ZB_LIGHT_CFG_H

#include "zcl_include.h"

#define ZB_LIGHT_ENDPOINT   0x01

/**
 *  @brief Defined for basic cluster attributes
 */
typedef struct {
    u8 zclVersion;
    u8 appVersion;
    u8 stackVersion;
    u8 hwVersion;
    u8 manuName[ZCL_BASIC_MAX_LENGTH];
    u8 modelId[ZCL_BASIC_MAX_LENGTH];
    u8 swBuildId[ZCL_BASIC_MAX_LENGTH];
    u8 powerSource;
    u8 deviceEnable;
} zcl_basicAttr_t;

extern const af_simple_descriptor_t g_simpleDesc;
extern const zcl_specClusterInfo_t g_clusterList[];
extern u8 g_clusterListNum;
/* Attributes */
extern zcl_basicAttr_t g_zcl_basicAttrs;

#endif /* ZB_LIGHT_CFG_H */