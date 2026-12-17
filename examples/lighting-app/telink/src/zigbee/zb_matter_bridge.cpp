/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zigbee ZCL -> Matter bridge (skeleton).
 */
#include "zb_matter_bridge.h"

#include <app-common/zap-generated/attributes/Accessors.h>
#include <app-common/zap-generated/ids/Clusters.h>
#include <app-common/zap-generated/ids/Commands.h>
#include <app/clusters/level-control/level-control.h>
#include <app/clusters/on-off-server/on-off-server.h>
#include <app/util/attribute-storage.h>
#include <app/util/attribute-table.h>
#include <lib/core/CHIPError.h>
#include <lib/core/Optional.h>
#include <lib/support/BitMask.h>
#include <lib/support/CHIPMem.h>
#include <lib/support/logging/CHIPLogging.h>
#include <platform/CHIPDeviceLayer.h>

namespace {

/* Must match kExampleEndpointId (AppTaskCommon.h) and the MA-dimmablelight
 * endpoint in lighting-app.zap. */
constexpr chip::EndpointId kMatterLightEndpoint = 1;

using chip::Protocols::InteractionModel::Status;

/* Decode the little-endian raw ZCL value for logging (up to 4 bytes). */
uint32_t DecodeValue(const zb_matter_attr_event_t & event)
{
    uint32_t value = 0;

    for (uint8_t i = 0; (i < event.value_len) && (i < sizeof(value)); i++)
    {
        value |= static_cast<uint32_t>(event.value[i]) << (8 * i);
    }

    return value;
}

/* Generic attribute write: the Matter data model (ZAP metadata) decides which
 * cluster/attribute exists and whether it may be updated, so no per-attribute
 * table is needed.
 *
 * The raw ZCL bytes are directly usable as the attribute-store representation:
 * both are little-endian and use the same null sentinels (e.g. 0xFF for an
 * uint8/enum8, 0xFFFF for an uint16). */
void ApplyAttribute(const zb_matter_attr_event_t & event)
{
    const EmberAfAttributeMetadata * metadata =
        emberAfLocateAttributeMetadata(kMatterLightEndpoint, event.cluster_id, event.attr_id);
    if (metadata == nullptr)
    {
        ChipLogError(Zcl, "zb->matter: cluster 0x%04x attr 0x%04x not supported on ep %u (0x%04x/ep%u)",
                     static_cast<unsigned>(event.cluster_id), static_cast<unsigned>(event.attr_id),
                     static_cast<unsigned>(kMatterLightEndpoint), static_cast<unsigned>(event.src_addr),
                     static_cast<unsigned>(event.src_ep));
        return;
    }

    /* Fixed-size scalar types only: variable-length types (strings, lists,
     * structs) never match the metadata size, and the event buffer is 8 bytes. */
    if (event.data_type != metadata->attributeType || event.value_len != metadata->size)
    {
        ChipLogError(Zcl, "zb->matter: cluster 0x%04x attr 0x%04x type/len 0x%02x/%u != Matter 0x%02x/%u (0x%04x/ep%u)",
                     static_cast<unsigned>(event.cluster_id), static_cast<unsigned>(event.attr_id),
                     static_cast<unsigned>(event.data_type), static_cast<unsigned>(event.value_len),
                     static_cast<unsigned>(metadata->attributeType), static_cast<unsigned>(metadata->size),
                     static_cast<unsigned>(event.src_addr), static_cast<unsigned>(event.src_ep));
        return;
    }

    /* Read-only attributes are owned by their cluster server (OnOff,
     * CurrentLevel, ...) and cannot be changed by a ZCL attribute write. */
    if (!metadata->IsWritable())
    {
        ChipLogError(Zcl, "zb->matter: cluster 0x%04x attr 0x%04x is read-only in Matter (0x%04x/ep%u)",
                     static_cast<unsigned>(event.cluster_id), static_cast<unsigned>(event.attr_id),
                     static_cast<unsigned>(event.src_addr), static_cast<unsigned>(event.src_ep));
        return;
    }

    /* The write path never modifies the input buffer, hence the const cast. It
     * still applies the Matter min/max constraints and marks the attribute
     * dirty for reporting. */
    Status status = emberAfWriteAttribute(
        chip::app::ConcreteAttributePath(kMatterLightEndpoint, event.cluster_id, event.attr_id),
        EmberAfWriteDataInput(const_cast<uint8_t *>(event.value), event.data_type));

    uint32_t value = DecodeValue(event);

    if (status == Status::Success)
    {
        ChipLogDetail(Zcl, "zb->matter: cluster 0x%04x attr 0x%04x = %u (0x%04x/ep%u)",
                      static_cast<unsigned>(event.cluster_id), static_cast<unsigned>(event.attr_id),
                      static_cast<unsigned>(value), static_cast<unsigned>(event.src_addr),
                      static_cast<unsigned>(event.src_ep));
        return;
    }

    ChipLogError(Zcl, "zb->matter: cluster 0x%04x attr 0x%04x = %u failed: 0x%02x (0x%04x/ep%u)",
                 static_cast<unsigned>(event.cluster_id), static_cast<unsigned>(event.attr_id),
                 static_cast<unsigned>(value), static_cast<unsigned>(status),
                 static_cast<unsigned>(event.src_addr), static_cast<unsigned>(event.src_ep));
}

chip::Protocols::InteractionModel::Status HandleOnWithRecallGlobalScene()
{
    using chip::Protocols::InteractionModel::Status;
    using namespace chip::app::Clusters;

    bool globalSceneControl = false;
    Status status = OnOff::Attributes::GlobalSceneControl::Get(kMatterLightEndpoint, &globalSceneControl);
    if (status != Status::Success)
    {
        return status;
    }

    /* Already recalled: the command has no effect. */
    if (globalSceneControl)
    {
        return Status::Success;
    }

    /* Zigbee has no Matter fabric and this endpoint has no Scenes cluster, so
     * there is no global scene to recall. */
    return OnOffServer::Instance().OnWithRecallGlobalScene(kMatterLightEndpoint, chip::NullOptional);
}

chip::Protocols::InteractionModel::Status HandleOnWithTimedOff(const zb_matter_onoff_cmd_event_t & event)
{
    using namespace chip::app::Clusters;

    /* The OnOff server implements the OnTime/OffWaitTime countdown and timer. */
    OnOff::Commands::OnWithTimedOff::DecodableType commandData;
    commandData.onOffControl.Set(OnOff::OnOffControlBitmap::kAcceptOnlyWhenOn, event.accept_only_when_on != 0);
    commandData.onTime      = event.on_time;
    commandData.offWaitTime = event.off_wait_time;

    return OnOffServer::Instance().OnWithTimedOff(kMatterLightEndpoint, commandData);
}

chip::Protocols::InteractionModel::Status HandleOffWithEffect(const zb_matter_onoff_cmd_event_t & event)
{
    using namespace chip::app::Clusters;

    OnOff::Commands::OffWithEffect::DecodableType commandData;
    commandData.effectIdentifier = static_cast<OnOff::EffectIdentifierEnum>(event.effect_id);
    commandData.effectVariant    = event.effect_variant;

    /* No Scenes cluster on this endpoint, so there is nothing to store. */
    return OnOffServer::Instance().OffWithEffect(kMatterLightEndpoint, chip::NullOptional, commandData);
}

chip::Protocols::InteractionModel::Status HandleOnOffCommand(chip::CommandId commandId)
{
    return OnOffServer::Instance().setOnOffValue(kMatterLightEndpoint, commandId, false);
}

void ApplyOnOffCommand(const zb_matter_onoff_cmd_event_t & event)
{
    using chip::Protocols::InteractionModel::Status;
    using namespace chip::app::Clusters;

    Status status     = Status::Failure;
    const char * name = "unknown";

    /* The event carries the ZCL OnOff command ID; Matter OnOff uses the same
     * IDs, so they can be matched directly. */
    switch (event.cmd)
    {
    case OnOff::Commands::On::Id:
        name   = "On";
        status = HandleOnOffCommand(OnOff::Commands::On::Id);
        break;
    case OnOff::Commands::Off::Id:
        name   = "Off";
        status = HandleOnOffCommand(OnOff::Commands::Off::Id);
        break;
    case OnOff::Commands::Toggle::Id:
        name   = "Toggle";
        status = HandleOnOffCommand(OnOff::Commands::Toggle::Id);
        break;
    case OnOff::Commands::OffWithEffect::Id:
        name   = "OffWithEffect";
        status = HandleOffWithEffect(event);
        break;
    case OnOff::Commands::OnWithRecallGlobalScene::Id:
        name   = "OnWithRecallGlobalScene";
        status = HandleOnWithRecallGlobalScene();
        break;
    case OnOff::Commands::OnWithTimedOff::Id:
        name   = "OnWithTimedOff";
        status = HandleOnWithTimedOff(event);
        break;
    default:
        return;
    }

    if (status == Status::Success)
    {
        ChipLogDetail(Zcl, "zb->matter: %s (0x%04x/ep%u)", name, static_cast<unsigned>(event.src_addr),
                      static_cast<unsigned>(event.src_ep));
        return;
    }

    ChipLogError(Zcl, "zb->matter: %s failed: 0x%02x (0x%04x/ep%u)", name, static_cast<unsigned>(status),
                 static_cast<unsigned>(event.src_addr), static_cast<unsigned>(event.src_ep));
}

chip::Protocols::InteractionModel::Status HandleMoveToLevel(const zb_matter_level_cmd_event_t & event, bool withOnOff)
{
    using namespace chip::app::Clusters;

    /* ZCL uses 0xFFFF for "no transition"; Matter treats 0 as immediate. */
    uint16_t transitionTime = (event.transition_time == 0xFFFF) ? 0 : event.transition_time;
    chip::BitMask<LevelControl::OptionsBitmap> optionsMask(LevelControl::OptionsBitmap::kExecuteIfOff);
    chip::BitMask<LevelControl::OptionsBitmap> optionsOverride(LevelControl::OptionsBitmap::kExecuteIfOff);

    /* The Zigbee layer already applied the ExecuteIfOff filtering; force the
     * Matter server to execute as well. */
    if (withOnOff)
    {
        LevelControl::Commands::MoveToLevelWithOnOff::DecodableType commandData;
        commandData.level           = event.level;
        commandData.transitionTime  = chip::app::DataModel::MakeNullable<uint16_t>(transitionTime);
        commandData.optionsMask     = optionsMask;
        commandData.optionsOverride = optionsOverride;

        /* Let the Matter server drive OnOff as well: it turns the light on
         * when the move starts upward and updates OnOff from the final level
         * when the transition ends. */
        return LevelControlServer::MoveToLevelWithOnOff(kMatterLightEndpoint, commandData);
    }

    LevelControl::Commands::MoveToLevel::DecodableType commandData;
    commandData.level           = event.level;
    commandData.transitionTime  = chip::app::DataModel::MakeNullable<uint16_t>(transitionTime);
    commandData.optionsMask     = optionsMask;
    commandData.optionsOverride = optionsOverride;

    return LevelControlServer::MoveToLevel(kMatterLightEndpoint, commandData);
}

chip::Protocols::InteractionModel::Status HandleMove(const zb_matter_level_cmd_event_t & event, bool withOnOff)
{
    using namespace chip::app::Clusters;

    /* MoveMode values match between ZCL and Matter (0 = up, 1 = down). ZCL
     * rate 0 means "use the default move rate", i.e. a null rate in Matter. */
    auto moveMode = static_cast<LevelControl::MoveModeEnum>(event.move_mode);
    chip::app::DataModel::Nullable<uint8_t> rate;
    if (event.rate != 0)
    {
        rate.SetNonNull(event.rate);
    }
    chip::BitMask<LevelControl::OptionsBitmap> optionsMask(LevelControl::OptionsBitmap::kExecuteIfOff);
    chip::BitMask<LevelControl::OptionsBitmap> optionsOverride(LevelControl::OptionsBitmap::kExecuteIfOff);

    if (withOnOff)
    {
        LevelControl::Commands::MoveWithOnOff::DecodableType commandData;
        commandData.moveMode        = moveMode;
        commandData.rate            = rate;
        commandData.optionsMask     = optionsMask;
        commandData.optionsOverride = optionsOverride;
        return LevelControlServer::MoveWithOnOff(kMatterLightEndpoint, commandData);
    }

    LevelControl::Commands::Move::DecodableType commandData;
    commandData.moveMode        = moveMode;
    commandData.rate            = rate;
    commandData.optionsMask     = optionsMask;
    commandData.optionsOverride = optionsOverride;
    return LevelControlServer::Move(kMatterLightEndpoint, commandData);
}

chip::Protocols::InteractionModel::Status HandleStep(const zb_matter_level_cmd_event_t & event, bool withOnOff)
{
    using namespace chip::app::Clusters;

    /* StepMode values match between ZCL and Matter (0 = up, 1 = down). A null
     * transition time lets the Matter server move as fast as it can. */
    auto stepMode = static_cast<LevelControl::StepModeEnum>(event.step_mode);
    chip::app::DataModel::Nullable<uint16_t> transitionTime;
    if (event.transition_time != 0xFFFF)
    {
        transitionTime.SetNonNull(event.transition_time);
    }
    chip::BitMask<LevelControl::OptionsBitmap> optionsMask(LevelControl::OptionsBitmap::kExecuteIfOff);
    chip::BitMask<LevelControl::OptionsBitmap> optionsOverride(LevelControl::OptionsBitmap::kExecuteIfOff);

    if (withOnOff)
    {
        LevelControl::Commands::StepWithOnOff::DecodableType commandData;
        commandData.stepMode        = stepMode;
        commandData.stepSize        = event.step_size;
        commandData.transitionTime  = transitionTime;
        commandData.optionsMask     = optionsMask;
        commandData.optionsOverride = optionsOverride;
        return LevelControlServer::StepWithOnOff(kMatterLightEndpoint, commandData);
    }

    LevelControl::Commands::Step::DecodableType commandData;
    commandData.stepMode        = stepMode;
    commandData.stepSize        = event.step_size;
    commandData.transitionTime  = transitionTime;
    commandData.optionsMask     = optionsMask;
    commandData.optionsOverride = optionsOverride;
    return LevelControlServer::Step(kMatterLightEndpoint, commandData);
}

chip::Protocols::InteractionModel::Status HandleStop(const zb_matter_level_cmd_event_t & event, bool withOnOff)
{
    using namespace chip::app::Clusters;

    chip::BitMask<LevelControl::OptionsBitmap> optionsMask(LevelControl::OptionsBitmap::kExecuteIfOff);
    chip::BitMask<LevelControl::OptionsBitmap> optionsOverride(LevelControl::OptionsBitmap::kExecuteIfOff);

    if (withOnOff)
    {
        LevelControl::Commands::StopWithOnOff::DecodableType commandData;
        commandData.optionsMask     = optionsMask;
        commandData.optionsOverride = optionsOverride;
        return LevelControlServer::StopWithOnOff(kMatterLightEndpoint, commandData);
    }

    LevelControl::Commands::Stop::DecodableType commandData;
    commandData.optionsMask     = optionsMask;
    commandData.optionsOverride = optionsOverride;
    return LevelControlServer::Stop(kMatterLightEndpoint, commandData);
}

void ApplyLevelCommand(const zb_matter_level_cmd_event_t & event)
{
    using chip::Protocols::InteractionModel::Status;
    using namespace chip::app::Clusters;

    Status status     = Status::Failure;
    const char * name = "unknown";

    switch (event.cmd)
    {
    case LevelControl::Commands::MoveToLevel::Id:
        name   = "MoveToLevel";
        status = HandleMoveToLevel(event, false);
        break;
    case LevelControl::Commands::MoveToLevelWithOnOff::Id:
        name   = "MoveToLevelWithOnOff";
        status = HandleMoveToLevel(event, true);
        break;
    case LevelControl::Commands::Move::Id:
        name   = "Move";
        status = HandleMove(event, false);
        break;
    case LevelControl::Commands::MoveWithOnOff::Id:
        name   = "MoveWithOnOff";
        status = HandleMove(event, true);
        break;
    case LevelControl::Commands::Step::Id:
        name   = "Step";
        status = HandleStep(event, false);
        break;
    case LevelControl::Commands::StepWithOnOff::Id:
        name   = "StepWithOnOff";
        status = HandleStep(event, true);
        break;
    case LevelControl::Commands::Stop::Id:
        name   = "Stop";
        status = HandleStop(event, false);
        break;
    case LevelControl::Commands::StopWithOnOff::Id:
        name   = "StopWithOnOff";
        status = HandleStop(event, true);
        break;
    default:
        return;
    }

    if (status == Status::Success)
    {
        ChipLogDetail(Zcl, "zb->matter: %s cmd=0x%02x level=%u time=%u (0x%04x/ep%u)", name,
                      static_cast<unsigned>(event.cmd), static_cast<unsigned>(event.level),
                      static_cast<unsigned>(event.transition_time), static_cast<unsigned>(event.src_addr),
                      static_cast<unsigned>(event.src_ep));
        return;
    }

    ChipLogError(Zcl, "zb->matter: %s cmd=0x%02x failed: 0x%02x (0x%04x/ep%u)", name,
                 static_cast<unsigned>(event.cmd), static_cast<unsigned>(status),
                 static_cast<unsigned>(event.src_addr), static_cast<unsigned>(event.src_ep));
}

template <typename Event, void (*Apply)(const Event &)>
void HandleEventWork(intptr_t arg)
{
    auto * event = reinterpret_cast<Event *>(arg);
    Apply(*event);
    chip::Platform::Delete(event);
}

/* Copy the event into CHIP heap and run Apply on the Matter task. */
template <typename Event, void (*Apply)(const Event &)>
int PostEvent(const Event * event, const char * what)
{
    if (event == nullptr)
    {
        return -1;
    }

    auto * copy = chip::Platform::New<Event>(*event);
    if (copy == nullptr)
    {
        ChipLogError(Zcl, "zb->matter: %s: out of memory", what);
        return -1;
    }

    CHIP_ERROR err = chip::DeviceLayer::PlatformMgr().ScheduleWork(HandleEventWork<Event, Apply>,
                                                                   reinterpret_cast<intptr_t>(copy));
    if (err != CHIP_NO_ERROR)
    {
        chip::Platform::Delete(copy);
        ChipLogError(Zcl, "zb->matter: %s: ScheduleWork failed: %d", what, static_cast<int>(err.AsInteger()));
        return -1;
    }

    return 0;
}

} // namespace

extern "C" int zb_matter_bridge_post_attr(const zb_matter_attr_event_t * event)
{
    return PostEvent<zb_matter_attr_event_t, ApplyAttribute>(event, "attribute");
}

extern "C" int zb_matter_bridge_post_onoff_cmd(const zb_matter_onoff_cmd_event_t * event)
{
    return PostEvent<zb_matter_onoff_cmd_event_t, ApplyOnOffCommand>(event, "OnOff command");
}

extern "C" int zb_matter_bridge_post_level_cmd(const zb_matter_level_cmd_event_t * event)
{
    return PostEvent<zb_matter_level_cmd_event_t, ApplyLevelCommand>(event, "Level command");
}
