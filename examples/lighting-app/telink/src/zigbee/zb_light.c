/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr entry point for the Telink Zigbee SDK sampleLight application.
 */
#include "zb_light_cfg.h"
#include "zb_light.h"
#include "stack_cfg.h"

const zdo_appIndCb_t appCbLst = {
    bdb_zdoStartDevCnf,                 //start device cnf cb
    NULL,                               //reset cnf cb
    NULL,                               //device announce indication cb
    leaveIndHandler,                    //leave ind cb
    leaveCnfHandler,                    //leave cnf cb
    panidConflictIndicateHandler,       //nwk panid conflict ind cb
    NULL,                               //permit join ind cb
    NULL,                               //nlme sync cnf cb
    NULL,                               //tc join ind cb
    NULL,                               //tc detects that the frame counter is near limit
    NULL,                               //end device negotiate cnf cb
    nwkStatusIndHandler,                //nwk status ind cb
};

bdb_appCb_t g_bdbCb = {
    bdbInitCb,
    bdbCommissioningCb,
    bdbIdentifyCb,
    NULL
};

bdb_commissionSetting_t g_bdbCommissionSetting = {
    .linkKey.tcLinkKey.keyType          = SS_GLOBAL_LINK_KEY,
    .linkKey.tcLinkKey.key              = (u8 *)tcLinkKeyCentralDefault,         //can use unique link key stored in NV
    .linkKey.distributeLinkKey.keyType  = MASTER_KEY,
    .linkKey.distributeLinkKey.key      = (u8 *)linkKeyDistributedMaster,        //use linkKeyDistributedCertification before testing
    .linkKey.touchLinkKey.keyType       = MASTER_KEY,
    .linkKey.touchLinkKey.key           = (u8 *)touchLinkKeyMaster,              //use touchLinkKeyCertification before testing
    .touchlinkEnable                    = 0,                                     /* disable touch-link */
    .touchlinkChannel                   = DEFAULT_CHANNEL,                       /* touch-link default operation channel for target */
    .touchlinkLqiThreshold              = 0xA0,                                  /* threshold for touch-link scan req/resp command */
};

static void zb_stack_init(void)
{
    /* Initialize ZB stack */
    zb_init();

    /* Register stack CB */
    zb_zdoCbRegister((zdo_appIndCb_t *)&appCbLst);
}

static void zcl_layer_init(void)
{
    /* Register Incoming ZCL Foundation command/response messages */
    zcl_init(zclFoundationMsgHandler);
    /* Initialize or restore attributes, this must before 'zcl_register()' */
    zcl_reportingTabInit();
    /* Register ZCL specific cluster information */
    zcl_register(ZB_LIGHT_ENDPOINT, g_clusterListNum, (zcl_specClusterInfo_t *)g_clusterList);
}

static void zb_exception(void)
{
    printf("exception...\n");
    // SYSTEM_RESET();
    while(1);
}

void user_init(bool isRetention)
{
    (void)isRetention;

    /* Register except handler for test */
    sys_exceptHandlerRegister(zb_exception);

    /* Initialize Zigbee Stack */
    zb_stack_init();

    /* Register endPoint */
    af_endpointRegister(ZB_LIGHT_ENDPOINT, (af_simple_descriptor_t *)&g_simpleDesc, zcl_rx_handler, NULL);

    /* Initialize ZCL layer */
    zcl_layer_init();

    /* Initialize BDB */
    bdb_init((af_simple_descriptor_t *)&g_simpleDesc, &g_bdbCommissionSetting, &g_bdbCb, 1);
}
