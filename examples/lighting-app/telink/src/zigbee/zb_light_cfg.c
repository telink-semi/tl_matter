/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr entry point for the Telink Zigbee SDK sampleLight application.
 */
#include "zb_light_cfg.h"
#include "zb_light.h"
#include "zb_common.h"

#ifndef ZCL_BASIC_MFG_NAME
#define ZCL_BASIC_MFG_NAME      {6,'T','E','L','I','N','K'}
#endif

#ifndef ZCL_BASIC_MODEL_ID
#define ZCL_BASIC_MODEL_ID      {6,'T','L','7','2','1','x'}
#endif

#ifndef ZCL_BASIC_SW_BUILD_ID
#define ZCL_BASIC_SW_BUILD_ID   {10,'0','1','2','2','0','5','2','0','2','6'}
#endif

const u16 inClusterList[] = {
    ZCL_CLUSTER_GEN_BASIC,
    ZCL_CLUSTER_GEN_IDENTIFY,
    ZCL_CLUSTER_GEN_GROUPS,
    ZCL_CLUSTER_GEN_SCENES,
    ZCL_CLUSTER_GEN_ON_OFF,
    ZCL_CLUSTER_GEN_LEVEL_CONTROL,
};

#define IN_CLUSTER_NUM      (sizeof(inClusterList) / sizeof(inClusterList[0]))

const u16 outClusterList[] = {
    ZCL_CLUSTER_OTA,
};

#define OUT_CLUSTER_NUM     (sizeof(outClusterList) / sizeof(outClusterList[0]))

const af_simple_descriptor_t g_simpleDesc = {
    .app_profile_id        = HA_PROFILE_ID,
    .app_dev_id            = HA_DEV_DIMMABLE_LIGHT,
    .endpoint              = ZB_LIGHT_ENDPOINT,
    .app_dev_ver           = 1,
    .app_in_cluster_count  = IN_CLUSTER_NUM,
    .app_out_cluster_count = OUT_CLUSTER_NUM,
    .app_in_cluster_lst    = (u16 *)inClusterList,
    .app_out_cluster_lst   = (u16 *)outClusterList,
};

/* Basic */
zcl_basicAttr_t g_zcl_basicAttrs = {
    .zclVersion   = 0x03,
    .appVersion   = 0x00,
    .stackVersion = 0x02,
    .hwVersion    = 0x00,
    .manuName     = ZCL_BASIC_MFG_NAME,
    .modelId      = ZCL_BASIC_MODEL_ID,
    .powerSource  = POWER_SOURCE_MAINS_1_PHASE,
    .swBuildId    = ZCL_BASIC_SW_BUILD_ID,
    .deviceEnable = TRUE,
};

const zclAttrInfo_t basic_attrs[] = {
    {
        ZCL_ATTRID_BASIC_ZCL_VER,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ,
        (u8 *)&g_zcl_basicAttrs.zclVersion
    },
    {
        ZCL_ATTRID_BASIC_APP_VER,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ,
        (u8 *)&g_zcl_basicAttrs.appVersion
    },
    {
        ZCL_ATTRID_BASIC_STACK_VER,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ,
        (u8 *)&g_zcl_basicAttrs.stackVersion
    },
    {
        ZCL_ATTRID_BASIC_HW_VER,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ,
        (u8 *)&g_zcl_basicAttrs.hwVersion
    },
    {
        ZCL_ATTRID_BASIC_MFR_NAME,
        ZCL_DATA_TYPE_CHAR_STR,
        ACCESS_CONTROL_READ,
        (u8 *)g_zcl_basicAttrs.manuName
    },
    {
        ZCL_ATTRID_BASIC_MODEL_ID,
        ZCL_DATA_TYPE_CHAR_STR,
        ACCESS_CONTROL_READ,
        (u8 *)g_zcl_basicAttrs.modelId
    },
    {
        ZCL_ATTRID_BASIC_POWER_SOURCE,
        ZCL_DATA_TYPE_ENUM8,
        ACCESS_CONTROL_READ,
        (u8 *)&g_zcl_basicAttrs.powerSource
    },
    {
        ZCL_ATTRID_BASIC_DEV_ENABLED,
        ZCL_DATA_TYPE_BOOLEAN,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
        (u8 *)&g_zcl_basicAttrs.deviceEnable
    },
    {
        ZCL_ATTRID_BASIC_SW_BUILD_ID,
        ZCL_DATA_TYPE_CHAR_STR,
        ACCESS_CONTROL_READ,
        (u8 *)g_zcl_basicAttrs.swBuildId
    },
    {
        ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,
        ZCL_DATA_TYPE_UINT16,
        ACCESS_CONTROL_READ,
        (u8 *)&zcl_attr_global_clusterRevision
    },
};

/* On/Off */
zcl_onOffAttr_t g_zcl_onOffAttrs = {
    .onOff              = 0x00,
    .globalSceneControl = 1,
    .onTime             = 0x0000,
    .offWaitTime        = 0x0000,
    .startUpOnOff       = ZCL_START_UP_ONOFF_SET_ONOFF_TO_ON,
};

const zclAttrInfo_t onOff_attrTbl[] = {
    {
        ZCL_ATTRID_ONOFF,
        ZCL_DATA_TYPE_BOOLEAN,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
        (u8*)&g_zcl_onOffAttrs.onOff
    },
    {
        ZCL_ATTRID_GLOBAL_SCENE_CONTROL,
        ZCL_DATA_TYPE_BOOLEAN,
        ACCESS_CONTROL_READ,
        (u8*)&g_zcl_onOffAttrs.globalSceneControl
    },
    {
        ZCL_ATTRID_ON_TIME,
        ZCL_DATA_TYPE_UINT16,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
        (u8*)&g_zcl_onOffAttrs.onTime
    },
    {
        ZCL_ATTRID_OFF_WAIT_TIME,
        ZCL_DATA_TYPE_UINT16,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
        (u8*)&g_zcl_onOffAttrs.offWaitTime
    },
    {
        ZCL_ATTRID_START_UP_ONOFF,
        ZCL_DATA_TYPE_ENUM8,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
        (u8*)&g_zcl_onOffAttrs.startUpOnOff
    },
    {
        ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,
        ZCL_DATA_TYPE_UINT16,
        ACCESS_CONTROL_READ,
        (u8 *)&zcl_attr_global_clusterRevision
    },
};

/* Level */
zcl_levelAttr_t g_zcl_levelAttrs = {
    .curLevel            = ZCL_LEVEL_ATTR_MAX_LEVEL,
    .remainingTime       = 0,
    .options             = 0,
    .minLevel            = ZCL_LEVEL_ATTR_MIN_LEVEL,
    .maxLevel            = ZCL_LEVEL_ATTR_MAX_LEVEL,
    .startUpCurrentLevel = ZCL_START_UP_CURRENT_LEVEL_TO_PREVIOUS,
};

const zclAttrInfo_t level_attrTbl[] = {
    {
        ZCL_ATTRID_LEVEL_CURRENT_LEVEL,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
        (u8*)&g_zcl_levelAttrs.curLevel
    },
    {
        ZCL_ATTRID_LEVEL_REMAINING_TIME,
        ZCL_DATA_TYPE_UINT16,
        ACCESS_CONTROL_READ,
        (u8*)&g_zcl_levelAttrs.remainingTime
    },
    {
        ZCL_ATTRID_LEVEL_MIN_LEVEL,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ,
        (u8*)&g_zcl_levelAttrs.minLevel
    },
    {
        ZCL_ATTRID_LEVEL_MAX_LEVEL,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ,
        (u8*)&g_zcl_levelAttrs.maxLevel
    },
    {
        ZCL_ATTRID_LEVEL_OPTIONS,
        ZCL_DATA_TYPE_BITMAP8,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
        (u8*)&g_zcl_levelAttrs.options
    },
    {
        ZCL_ATTRID_LEVEL_START_UP_CURRENT_LEVEL,
        ZCL_DATA_TYPE_UINT8,
        ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
        (u8*)&g_zcl_levelAttrs.startUpCurrentLevel
    },
    {
        ZCL_ATTRID_GLOBAL_CLUSTER_REVISION,
        ZCL_DATA_TYPE_UINT16,
        ACCESS_CONTROL_READ,
        (u8 *)&zcl_attr_global_clusterRevision
    },
};

#define ZCL_BASIC_ATTR_NUM      (sizeof(basic_attrs) / sizeof(zclAttrInfo_t))
#define ZCL_ONOFF_ATTR_NUM      (sizeof(onOff_attrTbl) / sizeof(zclAttrInfo_t))
#define ZCL_LEVEL_ATTR_NUM      (sizeof(level_attrTbl) / sizeof(zclAttrInfo_t))

/**
 *  @brief Definition for simple light ZCL specific cluster
 */
const zcl_specClusterInfo_t g_clusterList[] = {
    {
        ZCL_CLUSTER_GEN_BASIC,
        MANUFACTURER_CODE_NONE,
        ZCL_BASIC_ATTR_NUM,
        basic_attrs,
        zcl_basic_register,
        zb_light_basic_cb,
    },
    {
        ZCL_CLUSTER_GEN_ON_OFF,
        MANUFACTURER_CODE_NONE,
        ZCL_ONOFF_ATTR_NUM,
        onOff_attrTbl,
        zcl_onOff_register,
        zb_light_onOff_cb,
    },
    {
        ZCL_CLUSTER_GEN_LEVEL_CONTROL,
        MANUFACTURER_CODE_NONE,
        ZCL_LEVEL_ATTR_NUM,
        level_attrTbl,
        zcl_level_register,
        zb_light_level_cb,
    },
};

u8 g_clusterListNum = sizeof(g_clusterList) / sizeof(g_clusterList[0]);
