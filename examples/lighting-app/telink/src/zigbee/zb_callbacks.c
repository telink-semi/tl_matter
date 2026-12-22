/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr entry point for the Telink Zigbee SDK sampleLight application.
 */
#include "zb_light.h"
#include "zb_light_cfg.h"
#include "zb_matter_bridge.h"
#include <string.h>

static ev_timer_event_t *rejoinBackoffTimerEvt = NULL;
static ev_timer_event_t *steerTimerEvt = NULL;

static s32 networkSteerStart(void *arg)
{
    if (zb_isDeviceFactoryNew()) {
        bdb_networkSteerStart();
    }

    steerTimerEvt = NULL;
    return -1;
}

static void classicJoinStart(void)
{
    printf("classic Join start\n");

    u16 jitter = 0;
    do {
        jitter = zb_random() % 0x0fff;
    } while(jitter == 0);

    if (!steerTimerEvt) {
        steerTimerEvt = TL_ZB_TIMER_SCHEDULE(networkSteerStart, NULL, jitter);
    }
}

static s32 rejoinBackoff(void *arg)
{
    static bool rejoinMode = REJOIN_SECURITY;

    if (zb_isDeviceFactoryNew() ||
        zb_isDeviceJoinedNwk()) {
        rejoinBackoffTimerEvt = NULL;
        return -1;
    }

    printf("rejoin mode = %d\n", rejoinMode);

    zb_rejoinSecModeSet(rejoinMode);
    zb_rejoinReq(zb_apsChannelMaskGet(), g_bdbAttrs.scanDuration);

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

void zigbee_start_commissioning(u8 channel)
{
    printf("zigbee start commissioning\n");

    if (zb_isDeviceFactoryNew()) {
        if ((channel >= 11) && (channel <= 26)) {
            g_bdbAttrs.primaryChannelSet   = (u32)1 << channel;
            g_bdbAttrs.secondaryChannelSet = (u32)1 << channel;
        } else {
            g_bdbAttrs.primaryChannelSet   = BDBC_TL_PRIMARY_CHANNEL_SET;
            g_bdbAttrs.secondaryChannelSet = BDBC_TL_SECONDARY_CHANNEL_SET;
        }
        classicJoinStart();
    }
}

void bdbInitCb(u8 status, u8 joinedNetwork)
{
    printf("bdbInitCb: status = %x, joined = %x\n",
            status, joinedNetwork);

    if (status == BDB_INIT_STATUS_SUCCESS) {
        if (joinedNetwork) {

        } else {
            //classicJoinStart();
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

/* Map a ZCL attribute write to the bridge event. The raw value is forwarded
 * together with its cluster/attribute IDs and ZCL data type; the Matter task
 * decodes it. */
static void zb_matter_bridge_attr_write(zclIncoming_t *pInMsg, u16 clusterId, u16 attrId, u8 dataType, u8 *attrData)
{
    zb_matter_attr_event_t event = { 0 };
    u16 valueLen = 0;

    if (attrData == NULL) {
        return;
    }

    valueLen = zcl_getAttrSize(dataType, attrData);
    if ((valueLen == 0) || (valueLen > sizeof(event.value))) {
        printf("zb->matter: drop attr 0x%04x type 0x%02x len %d\n",
               attrId, dataType, valueLen);
        return;
    }

    event.cluster_id = clusterId;
    event.attr_id = attrId;
    event.data_type = dataType;
    event.value_len = (u8)valueLen;
    memcpy(event.value, attrData, valueLen);

    event.src_addr = pInMsg->addrInfo.srcAddr;
    event.src_ep = pInMsg->addrInfo.srcEp;

    (void)zb_matter_bridge_post_attr(&event);
}

/* Apply the local ZCL OnOff side effects shared by On/Off/Toggle and the
 * Lighting-feature commands that end in an On state. */
static void zb_light_onoff_set_local(zcl_onOffAttr_t *pOnOff, bool onOff)
{
    if (onOff) {
        pOnOff->globalSceneControl = TRUE;
        pOnOff->onOff = ZCL_ONOFF_STATUS_ON;
        if (pOnOff->onTime == 0) {
            pOnOff->offWaitTime = 0;
        }
    } else {
        pOnOff->onOff = ZCL_ONOFF_STATUS_OFF;
        pOnOff->onTime = 0;
    }
}

/* Matter -> Zigbee attribute sync. Only the ZCL attribute state is updated;
 * the light itself is already driven by the Matter side. */
void zb_matter_bridge_on_matter_attr_changed(uint16_t cluster_id, uint16_t attr_id, uint8_t data_type,
                                             const uint8_t *value, uint16_t value_len)
{
    zclAttrInfo_t *attr = zcl_findAttribute(ZB_LIGHT_ENDPOINT, cluster_id, attr_id);
    u8 typeLen = zcl_getDataTypeLen(data_type);

    /* Fixed-size scalar types only; variable-length types are not bridged. */
    if ((attr == NULL) || (attr->data == NULL) || (typeLen == 0) || (value_len != typeLen)) {
        return;
    }

    if (attr->type != data_type) {
        printf("matter->zb: cluster %04x attr %04x type mismatch (matter %02x, zcl %02x)\n",
               cluster_id, attr_id, data_type, attr->type);
        return;
    }

    if (memcmp(attr->data, value, value_len) == 0) {
        /* Already in sync, e.g. the echo of a Zigbee-originated change. */
        return;
    }

    memcpy(attr->data, value, value_len);
    printf("matter->zb: cluster %04x attr %04x updated\n", cluster_id, attr_id);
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

    for (u8 i = 0; i < numAttr; i++) {
        zb_matter_bridge_attr_write(pInMsg, clusterId, attr[i].attrID,
                                    attr[i].dataType, attr[i].attrData);
    }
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
    printf("zb_light_basic_cb: ep = %d, cmdId = %x\n", pAddrInfo->dstEp, cmdId);

    return ZCL_STA_UNSUP_CLUSTER_COMMAND;
}

status_t zb_light_onOff_cb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload)
{
    printf("zb_light_onOff_cb: ep = %d, cmdId = %x\n", pAddrInfo->dstEp, cmdId);

    if (pAddrInfo->dstEp != ZB_LIGHT_ENDPOINT) {
        return ZCL_STA_SUCCESS;
    }

    zcl_onOffAttr_t *pOnOff = &g_zcl_onOffAttrs;
    zb_matter_onoff_cmd_event_t event = { 0 };
    bool post = true;

    event.cmd = cmdId;
    event.src_addr = pAddrInfo->srcAddr;
    event.src_ep = pAddrInfo->srcEp;

    switch (cmdId) {
        case ZCL_CMD_ONOFF_ON:
            zb_light_onoff_set_local(pOnOff, TRUE);
            break;

        case ZCL_CMD_ONOFF_OFF:
            zb_light_onoff_set_local(pOnOff, FALSE);
            break;

        case ZCL_CMD_ONOFF_TOGGLE:
            zb_light_onoff_set_local(pOnOff, !pOnOff->onOff);
            break;

        case ZCL_CMD_ON_WITH_RECALL_GLOBAL_SCENE:
            /* ZCL: only if GlobalSceneControl is FALSE; otherwise no effect. */
            if (pOnOff->globalSceneControl) {
                post = false;
            } else {
                zb_light_onoff_set_local(pOnOff, TRUE);
            }
            break;

        case ZCL_CMD_ON_WITH_TIMED_OFF: {
            zcl_onoff_onWithTimeOffCmd_t *pTimedOff = (zcl_onoff_onWithTimeOffCmd_t *)cmdPayload;
            bool acceptOnlyWhenOn = pTimedOff->onOffCtrl.bits.acceptOnlyWhenOn;
            bool wasOn = pOnOff->onOff;

            event.accept_only_when_on = acceptOnlyWhenOn ? 1 : 0;
            event.on_time = pTimedOff->onTime;
            event.off_wait_time = pTimedOff->offWaitTime;

            if (acceptOnlyWhenOn && !wasOn) {
                post = false;
                break;
            }

            if ((pOnOff->offWaitTime > 0) && !wasOn) {
                if (pTimedOff->offWaitTime < pOnOff->offWaitTime) {
                    pOnOff->offWaitTime = pTimedOff->offWaitTime;
                }
            } else {
                if (pTimedOff->onTime > pOnOff->onTime) {
                    pOnOff->onTime = pTimedOff->onTime;
                }
                pOnOff->offWaitTime = pTimedOff->offWaitTime;
                zb_light_onoff_set_local(pOnOff, TRUE);
            }
            break;
        }

        case ZCL_CMD_OFF_WITH_EFFECT: {
            zcl_onoff_offWithEffectCmd_t *pOffWithEffect =
                (zcl_onoff_offWithEffectCmd_t *)cmdPayload;

            /* Matter clears GlobalSceneControl here so a subsequent
             * OnWithRecallGlobalScene is not a no-op. */
            pOnOff->globalSceneControl = FALSE;
            zb_light_onoff_set_local(pOnOff, FALSE);

            event.effect_id = pOffWithEffect->effectId;
            event.effect_variant = pOffWithEffect->effectVariant;
            break;
        }

        default:
            return ZCL_STA_UNSUP_CLUSTER_COMMAND;
    }

    if (post) {
        (void)zb_matter_bridge_post_onoff_cmd(&event);
    }

    return ZCL_STA_SUCCESS;
}

status_t zb_light_level_cb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload)
{
    printf("zb_light_level_cb: ep = %d, cmdId = %x\n", pAddrInfo->dstEp, cmdId);

    if (pAddrInfo->dstEp != ZB_LIGHT_ENDPOINT) {
        return ZCL_STA_SUCCESS;
    }

    zcl_levelAttr_t *pLevel = &g_zcl_levelAttrs;
    zcl_level_cmdPayload_t *pCmd = (zcl_level_cmdPayload_t *)cmdPayload;
    bool withOnOff = (cmdId >= ZCL_CMD_LEVEL_MOVE_TO_LEVEL_WITH_ON_OFF) &&
                     (cmdId <= ZCL_CMD_LEVEL_STOP_WITH_ON_OFF);
    bool applyLevel = true;
    u8 newLevel = pLevel->curLevel;
    zb_matter_level_cmd_event_t event = { 0 };

    switch (cmdId) {
        case ZCL_CMD_LEVEL_MOVE_TO_LEVEL:
        case ZCL_CMD_LEVEL_MOVE_TO_LEVEL_WITH_ON_OFF:
            newLevel = pCmd->moveToLevel.level;
            event.transition_time = pCmd->moveToLevel.transitionTime;
            break;

        case ZCL_CMD_LEVEL_MOVE:
        case ZCL_CMD_LEVEL_MOVE_WITH_ON_OFF:
            /* The bridge applies transitions immediately, so Move goes
             * straight to the corresponding end stop. */
            newLevel = (pCmd->move.moveMode == LEVEL_MOVE_UP) ? pLevel->maxLevel : pLevel->minLevel;
            event.move_mode = pCmd->move.moveMode;
            event.rate = pCmd->move.rate;
            break;

        case ZCL_CMD_LEVEL_STEP:
        case ZCL_CMD_LEVEL_STEP_WITH_ON_OFF: {
            u8 stepSize = pCmd->step.stepSize;

            if (pCmd->step.stepMode == LEVEL_STEP_UP) {
                newLevel = ((u16)pLevel->curLevel + stepSize > pLevel->maxLevel) ?
                           pLevel->maxLevel : (u8)(pLevel->curLevel + stepSize);
            } else {
                newLevel = ((u16)pLevel->curLevel < (u16)pLevel->minLevel + stepSize) ?
                           pLevel->minLevel : (u8)(pLevel->curLevel - stepSize);
            }
            event.step_mode = pCmd->step.stepMode;
            event.step_size = stepSize;
            event.transition_time = pCmd->step.transitionTime;
            break;
        }

        case ZCL_CMD_LEVEL_STOP:
        case ZCL_CMD_LEVEL_STOP_WITH_ON_OFF:
            /* No local transition to stop, but Matter may still be running
             * one, so it is forwarded below. */
            applyLevel = false;
            break;

        default:
            return ZCL_STA_UNSUP_CLUSTER_COMMAND;
    }

    if (applyLevel) {
        if (newLevel < pLevel->minLevel) {
            newLevel = pLevel->minLevel;
        } else if (newLevel > pLevel->maxLevel) {
            newLevel = pLevel->maxLevel;
        }
        pLevel->curLevel = newLevel;
    }
    pLevel->remainingTime = 0;

    /* WithOnOff commands make Matter drive OnOff from the level result, so
     * only the local ZCL attribute is mirrored here. StopWithOnOff leaves
     * OnOff untouched. */
    if (withOnOff && applyLevel) {
        zb_light_onoff_set_local(&g_zcl_onOffAttrs, newLevel != pLevel->minLevel);
    }

    event.cmd = cmdId;
    event.level = newLevel;
    event.src_addr = pAddrInfo->srcAddr;
    event.src_ep = pAddrInfo->srcEp;

    (void)zb_matter_bridge_post_level_cmd(&event);

    return ZCL_STA_SUCCESS;
}
