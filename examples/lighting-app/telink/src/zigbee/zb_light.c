/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr entry point for the Telink Zigbee SDK sampleLight application.
 */
#include "zb_light_cfg.h"
#include "zb_light.h"
#include <stdint.h>
#include "app.h"
#include "stack_cfg.h"
#include "zb_task_queue.h"

#ifdef CONFIG_IEEE802154_TLX_BLE_COEXIST
/* zigbee_radio.c: runs app_proc() inside the 802.15.4 slot granted by BLE */
extern void zigbee_pump_start(void);
/* ieee802154_tlx.c: seeds the channel restored at every 802.15.4 window */
extern void tlx_prepare_802154_channel(uint16_t channel);
#endif

volatile bool g_zigbee_channel_ready;
volatile u8 g_zigbee_channel;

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

/*
 * Entry point used by main(): initialize the Zigbee SDK task queue and, when
 * BLE shares the radio, let the pump run app_proc() only inside the 802.15.4
 * slot granted by the BLE link layer.
 */
void zigbee_app_start(void)
{
    app_init(SYSTEM_BOOT);

#ifdef CONFIG_IEEE802154_TLX_BLE_COEXIST
    /* Each BLE -> 802.15.4 window re-initializes the shared RF and only gets
     * its channel back from the 802.15.4 driver's current_channel. Seed it
     * with Zigbee's channel so the stack can receive before Thread is
     * started (otherwise it stays on the RF reset frequency).
     */
    if (zb_isDeviceFactoryNew()) {
        tlx_prepare_802154_channel(DEFAULT_CHANNEL);
    } else {
        tlx_prepare_802154_channel(rf_getChannel());
    }
    zigbee_pump_start();
#endif
}

static void zigbee_start_task(void *arg)
{
    u8 ch = (u8)(uintptr_t)arg;

    if ((ch < 11) || (ch > 26)) {
        printf("zigbee: invalid channel %u\n", ch);
        return;
    }

    g_zigbee_channel = ch;
    g_zigbee_channel_ready = true;

    if (zb_isDeviceJoinedNwk()) {
        if (rf_getChannel() == ch) {
            printf("zigbee: already joined on channel %u\n", ch);
            return;
        }
        printf("zigbee: joined on channel %u, expected %u (leave/rejoin not implemented)\n",
               rf_getChannel(), ch);
        return;
    }

    /* Single-channel BDB commissioning: primary|secondary both carry the
     * fixed channel; bdb_offnetworkSteer() applies the BDBC masks. */
    g_bdbAttrs.primaryChannelSet   = (u32)1 << ch;
    g_bdbAttrs.secondaryChannelSet = (u32)1 << ch;

    printf("zigbee: start steering on channel %u\n", ch);
    (void)bdb_networkSteerStart();
}

void zigbee_start_on_channel(u8 channel)
{
    if ((channel < 11) || (channel > 26)) {
        return;
    }

    /* Run BDB from app_proc() on zb_pump, not from the Matter event thread. */
    (void)TL_SCHEDULE_TASK(zigbee_start_task, (void *)(uintptr_t)channel);
}
