/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr entry point for the Telink Zigbee SDK sampleLight application.
 */
#include "zb_light.h"

extern volatile bool g_zigbee_channel_ready;
extern volatile u8 g_zigbee_channel;


static ev_timer_event_t *rejoinBackoffTimerEvt = NULL;
static ev_timer_event_t *steerTimerEvt = NULL;

static s32 sampleLight_bdbNetworkSteerStart(void *arg)
{
    (void)arg;

    if (g_zigbee_channel_ready && zb_isDeviceFactoryNew()) {
        bdb_networkSteerStart();
    }

    steerTimerEvt = NULL;
    return -1;
}


static void classicJoinStart(void)
{
    if (!g_zigbee_channel_ready) {
        return;
    }

    printf("classic Join start\n");

    u16 jitter = 0;
    do {
        jitter = zb_random() % 0x0fff;
    } while(jitter == 0);

    if (!steerTimerEvt) {
        steerTimerEvt = TL_ZB_TIMER_SCHEDULE(sampleLight_bdbNetworkSteerStart, NULL, jitter);
    }
}

static s32 rejoinBackoff(void *arg)
{
    (void)arg;

    if (!g_zigbee_channel_ready) {
        rejoinBackoffTimerEvt = NULL;
        return -1;
    }

    static bool rejoinMode = REJOIN_SECURITY;

    if (zb_isDeviceFactoryNew() ||
        zb_isDeviceJoinedNwk()) {
        rejoinBackoffTimerEvt = NULL;
        return -1;
    }

    printf("rejoin mode = %d\n", rejoinMode);

    zb_rejoinSecModeSet(rejoinMode);
    zb_rejoinReq((u32)1 << g_zigbee_channel, g_bdbAttrs.scanDuration);

    if (!ss_securityModeIsDistributed()) {
        rejoinMode = !rejoinMode;
    }

    return 0;
}

static void rejoinTimerStart(void)
{
    printf("rejoin timer start\n");

    if (!rejoinBackoffTimerEvt) {
        rejoinBackoffTimerEvt = TL_ZB_TIMER_SCHEDULE(rejoinBackoff, NULL, 60 * 1000);
    }
}

void bdbInitCb(u8 status, u8 joinedNetwork)
{
    printf("bdbInitCb: status = %x, joined = %x\n",
            status, joinedNetwork);

    if (status == BDB_INIT_STATUS_SUCCESS) {
        if (joinedNetwork) {

        } else {
            classicJoinStart();
        }
    } else {

    }
}

void bdbCommissioningCb(u8 status, void *arg)
{
    printf("bdbCommCb: status = %x\n", status);

    switch (status) {
        case BDB_COMMISSION_STA_SUCCESS:
            break;
        case BDB_COMMISSION_STA_IN_PROGRESS:
            break;
        case BDB_COMMISSION_STA_NOT_AA_CAPABLE:
            break;
        case BDB_COMMISSION_STA_NO_NETWORK:
        case BDB_COMMISSION_STA_TCLK_EX_FAILURE:
        case BDB_COMMISSION_STA_TARGET_FAILURE:
            classicJoinStart();
            break;
        case BDB_COMMISSION_STA_FORMATION_FAILURE:
            break;
        case BDB_COMMISSION_STA_NO_IDENTIFY_QUERY_RESPONSE:
            break;
        case BDB_COMMISSION_STA_BINDING_TABLE_FULL:
            break;
        case BDB_COMMISSION_STA_NO_SCAN_RESPONSE:
            break;
        case BDB_COMMISSION_STA_NOT_PERMITTED:
            break;
        case BDB_COMMISSION_STA_REJOIN_FAILURE:
        case BDB_LOSS_CONNECTIVITY:
            rejoinTimerStart();
            break;
        case BDB_COMMISSION_STA_FORMATION_DONE:
            break;
        default:
            break;
    }
}

void bdbIdentifyCb(u8 endpoint, u16 srcAddr, u16 identifyTime)
{
    printf("bdbIdentifyCb: \n");
}

void leaveIndHandler(nlme_leave_ind_t *pLeaveInd)
{
    printf("leave_ind: \n");
}

void leaveCnfHandler(nlme_leave_cnf_t *pLeaveCnf)
{
    printf("leave_cnf: \n");
}

bool panidConflictIndicateHandler(u16 newPanId)
{
    return false;
}

void nwkStatusIndHandler(zdo_nwk_status_ind_t *pNwkStatusInd)
{
    // printf("nwk_status_ind: addr = %x, status = %x\n",
    //         pNwkStatusInd->shortAddr, pNwkStatusInd->status);

    if (pNwkStatusInd->status == NWK_COMMAND_STATUS_BAD_FRAME_COUNTER) {
        tl_zb_normal_neighbor_entry_t *nbe = nwk_neTblGetByShortAddr(pNwkStatusInd->shortAddr);
        if (nbe) {
            // printf("curFC = %d, rcvFC = %d, failCnt = %d\n",
            //         nbe->incomingFrameCnt, nbe->receivedFrameCnt, nbe->frameCounterFailCnt);
            if ((nbe->frameCounterFailCnt >= 10) && (nbe->receivedFrameCnt < nbe->incomingFrameCnt)) {
                nbe->incomingFrameCnt = 0;
            }
        }
    } else if (pNwkStatusInd->status == NWK_COMMAND_STATUS_BAD_KEY_SEQUENCE_NUMBER) {
        #if 0
        if (!ss_securityModeIsDistributed()) {
            zb_rejoinSecModeSet(REJOIN_INSECURITY);
        } else {
            zb_rejoinSecModeSet(REJOIN_SECURITY);
        }
        zb_rejoinReq(zb_apsChannelMaskGet(), g_bdbAttrs.scanDuration);
        #endif
    }
}

static void zclReadRspCmd(zclIncoming_t *pInMsg)
{
    zclReadRspCmd_t *pReadRspCmd = (zclReadRspCmd_t *)pInMsg->attrCmd;
    apsdeDataInd_t *pApsdeInd = (apsdeDataInd_t *)pInMsg->msg;
    u16 clusterId = pApsdeInd->indInfo.cluster_id;

    printf("zclReadRspCmd: clusterId = %x\n", clusterId);
    (void)pReadRspCmd;
    (void)clusterId;
}

static void zclWriteReqCmd(zclIncoming_t *pInMsg)
{
    zclWriteCmd_t *pWriteReqCmd = (zclWriteCmd_t *)pInMsg->attrCmd;
    apsdeDataInd_t *pApsdeInd = (apsdeDataInd_t *)pInMsg->msg;
    u16 clusterId = pApsdeInd->indInfo.cluster_id;
    u8 numAttr = pWriteReqCmd->numAttr;
    zclWriteRec_t *attr = pWriteReqCmd->attrList;

    printf("zclWriteReqCmd: clusterId = %x, numAttr = %d\n", clusterId, numAttr);
}

static void zclWriteRspCmd(zclIncoming_t *pInMsg)
{
    zclWriteRspCmd_t *pWriteRspCmd = (zclWriteRspCmd_t *)pInMsg->attrCmd;
    apsdeDataInd_t *pApsdeInd = (apsdeDataInd_t *)pInMsg->msg;
    u16 clusterId = pApsdeInd->indInfo.cluster_id;

    printf("zclWriteRspCmd: clusterId = %x\n", clusterId);
    (void)pWriteRspCmd;
    (void)clusterId;
}

static void zclCfgReportCmd(zclIncoming_t *pInMsg)
{
    zclCfgReportCmd_t *pCfgReportCmd = (zclCfgReportCmd_t *)pInMsg->attrCmd;
    apsdeDataInd_t *pApsdeInd = (apsdeDataInd_t *)pInMsg->msg;
    u16 clusterId = pApsdeInd->indInfo.cluster_id;

    printf("zclCfgReportCmd: clusterId = %x\n", clusterId);
    (void)pCfgReportCmd;
    (void)clusterId;
}

static void zclCfgReportRspCmd(zclIncoming_t *pInMsg)
{
    zclCfgReportRspCmd_t *pCfgReportRspCmd = (zclCfgReportRspCmd_t *)pInMsg->attrCmd;
    apsdeDataInd_t *pApsdeInd = (apsdeDataInd_t *)pInMsg->msg;
    u16 clusterId = pApsdeInd->indInfo.cluster_id;

    printf("zclCfgReportRspCmd: clusterId = %x\n", clusterId);
    (void)pCfgReportRspCmd;
    (void)clusterId;
}

static void zclReportCmd(zclIncoming_t *pInMsg)
{
    zclReportCmd_t *pReportCmd = (zclReportCmd_t *)pInMsg->attrCmd;
    apsdeDataInd_t *pApsdeInd = (apsdeDataInd_t *)pInMsg->msg;
    u16 clusterId = pApsdeInd->indInfo.cluster_id;

    printf("zclReportCmd: clusterId = %x\n", clusterId);
    (void)pReportCmd;
    (void)clusterId;
}

static void zclDfltRspCmd(zclIncoming_t *pInMsg)
{
    zclDefaultRspCmd_t *pDftRspCmd = (zclDefaultRspCmd_t *)pInMsg->attrCmd;
    apsdeDataInd_t *pApsdeInd = (apsdeDataInd_t *)pInMsg->msg;
    u16 clusterId = pApsdeInd->indInfo.cluster_id;

    printf("zclDfltRspCmd: clusterId = %x\n", clusterId);
    (void)pDftRspCmd;
    (void)clusterId;
}

void zclFoundationMsgHandler(zclIncoming_t *pInHdlrMsg)
{
    printf("zclFoundationMsgHandler: cmd = %x\n", pInHdlrMsg->hdr.cmd);

    switch (pInHdlrMsg->hdr.cmd) {
        case ZCL_CMD_READ_RSP:
            zclReadRspCmd(pInHdlrMsg);
            break;
        case ZCL_CMD_WRITE:
        case ZCL_CMD_WRITE_NO_RSP:
            zclWriteReqCmd(pInHdlrMsg);
            break;
        case ZCL_CMD_WRITE_RSP:
            zclWriteRspCmd(pInHdlrMsg);
            break;
        case ZCL_CMD_CONFIG_REPORT:
            zclCfgReportCmd(pInHdlrMsg);
            break;
        case ZCL_CMD_CONFIG_REPORT_RSP:
            zclCfgReportRspCmd(pInHdlrMsg);
            break;
        case ZCL_CMD_REPORT:
            zclReportCmd(pInHdlrMsg);
            break;
        case ZCL_CMD_DEFAULT_RSP:
            zclDfltRspCmd(pInHdlrMsg);
            break;
        default:
            break;
    }
}

status_t zb_light_basic_cb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload)
{
    printf("zb_light_basic_cb: cmdId = %x\n", cmdId);

    return ZCL_STA_UNSUP_CLUSTER_COMMAND;
}
