/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr entry point for the Telink Zigbee SDK sampleLight application.
 */
#ifndef ZB_LIGHT_H
#define ZB_LIGHT_H

#include "zcl_include.h"

void bdbInitCb(u8 status, u8 joinedNetwork);
void bdbCommissioningCb(u8 status, void *arg);
void bdbIdentifyCb(u8 endpoint, u16 srcAddr, u16 identifyTime);

void leaveIndHandler(nlme_leave_ind_t *pLeaveInd);
void leaveCnfHandler(nlme_leave_cnf_t *pLeaveCnf);
bool panidConflictIndicateHandler(u16 newPanId);
void nwkStatusIndHandler(zdo_nwk_status_ind_t *pNwkStatusInd);

void zclFoundationMsgHandler(zclIncoming_t *pInHdlrMsg);

status_t zb_light_basic_cb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);
status_t zb_light_onOff_cb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);
status_t zb_light_level_cb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);

/* Set by the Matter/Thread side after it has picked the fixed channel. */
extern volatile bool g_zigbee_channel_ready;
extern volatile u8 g_zigbee_channel;

/* Called from the OT/Matter side. Posts the Zigbee start to the zb_pump
 * task queue; the actual BDB call runs in app_proc() context. */
void zigbee_start_on_channel(u8 channel);


#endif /* ZB_LIGHT_H */