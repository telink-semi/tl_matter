/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zigbee ZCL -> Matter bridge (skeleton).
 *
 * Zigbee ZCL callbacks run in the Zigbee SDK task context. This interface
 * normalizes an attribute update and queues it to the Matter/CHIP task, where
 * it is applied through the Matter data model (OnOff server or ZAP-generated
 * attribute accessors).
 */
#ifndef ZB_MATTER_BRIDGE_H
#define ZB_MATTER_BRIDGE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZB_MATTER_ATTR_VALUE_MAX 8

/* Normalized ZCL attribute write. The bridge dispatches on the cluster and
 * attribute IDs and decodes value[] according to data_type. */
typedef struct {
    uint16_t cluster_id;
    uint16_t attr_id;
    uint8_t data_type; /* ZCL data type ID (same values as Matter attribute types) */
    uint8_t value_len;
    uint8_t value[ZB_MATTER_ATTR_VALUE_MAX]; /* little-endian raw ZCL value */
    uint16_t src_addr;
    uint8_t src_ep;
} zb_matter_attr_event_t;

/*
 * Queue an attribute update to the Matter task.
 * Safe to call from the Zigbee task. Returns 0 on success, -1 otherwise.
 */
int zb_matter_bridge_post_attr(const zb_matter_attr_event_t *event);

/* Normalized ZCL OnOff command.
 *
 * `cmd` is the ZCL OnOff command ID. Matter OnOff uses the same IDs, so the
 * bridge can reuse them directly:
 *   0x00 Off, 0x01 On, 0x02 Toggle,
 *   0x40 OffWithEffect, 0x41 OnWithRecallGlobalScene, 0x42 OnWithTimedOff.
 */
typedef struct {
    uint8_t cmd;
    uint8_t accept_only_when_on; /* OnWithTimedOff: OnOffControl bit 0 */
    uint16_t on_time;            /* OnWithTimedOff: 1/10 second units */
    uint16_t off_wait_time;      /* OnWithTimedOff: 1/10 second units */
    uint8_t effect_id;           /* OffWithEffect: EffectIdentifier */
    uint8_t effect_variant;      /* OffWithEffect: EffectVariant */
    uint16_t src_addr;
    uint8_t src_ep;
} zb_matter_onoff_cmd_event_t;

/*
 * Queue an OnOff command to the Matter task.
 * Safe to call from the Zigbee task. Returns 0 on success, -1 otherwise.
 */
int zb_matter_bridge_post_onoff_cmd(const zb_matter_onoff_cmd_event_t *event);

/* Normalized ZCL LevelControl command.
 *
 * `cmd` is the ZCL command ID; Matter LevelControl uses the same IDs:
 *   0x00 MoveToLevel, 0x01 Move, 0x02 Step, 0x03 Stop,
 *   0x04 MoveToLevelWithOnOff, 0x05 MoveWithOnOff,
 *   0x06 StepWithOnOff, 0x07 StopWithOnOff.
 */
typedef struct {
    uint8_t cmd;
    uint8_t level;            /* MoveToLevel: target level, 0..254 */
    uint16_t transition_time; /* MoveToLevel/Step: 1/10 second units; 0xFFFF = default */
    uint8_t move_mode;        /* Move: 0 = up, 1 = down (same as Matter MoveModeEnum) */
    uint8_t rate;             /* Move: units/second; 0 = use the default move rate */
    uint8_t step_mode;        /* Step: 0 = up, 1 = down (same as Matter StepModeEnum) */
    uint8_t step_size;        /* Step: number of level units */
    uint16_t src_addr;
    uint8_t src_ep;
} zb_matter_level_cmd_event_t;

/*
 * Queue a LevelControl command to the Matter task.
 * Safe to call from the Zigbee task. Returns 0 on success, -1 otherwise.
 */
int zb_matter_bridge_post_level_cmd(const zb_matter_level_cmd_event_t *event);

/*
 * Matter -> Zigbee attribute sync.
 *
 * Called from the Matter task (e.g. MatterPostAttributeChangeCallback) when a
 * Matter attribute changed, including changes caused by a Matter controller or
 * by another cluster server (e.g. LevelControl driving OnOff).
 *
 * The matching ZCL attribute is updated in place when the cluster/attribute
 * exists on the Zigbee endpoint and both sides use the same fixed-size scalar
 * type, so a Zigbee coordinator reads the same state. This covers OnOff,
 * GlobalSceneControl, OnTime/OffWaitTime, StartUpOnOff, CurrentLevel,
 * StartUpCurrentLevel and the other OnOff/LevelControl attributes.
 */
void zb_matter_bridge_on_matter_attr_changed(uint16_t cluster_id, uint16_t attr_id, uint8_t data_type,
                                             const uint8_t *value, uint16_t value_len);

/*
 * Matter -> Zigbee commissioning request.
 *
 * Called from the Matter task once the Matter/Thread network exists. On a
 * factory-new Zigbee device it fixes the BDB steering channel masks to the
 * given 802.15.4 channel (11..26, normally the Thread channel) and starts the
 * classic join procedure; a Zigbee device that already has a network keeps
 * using its stored channel.
 */
extern void zigbee_start_commissioning(uint8_t channel);

#ifdef __cplusplus
}
#endif

#endif /* ZB_MATTER_BRIDGE_H */
