/*
 *    Copyright (c) 2022-2026 Project CHIP Authors
 *    All rights reserved.
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 */

#ifdef CONFIG_CHIP_OTA_REQUESTOR
#include <app/clusters/ota-requestor/BDXDownloader.h>
#include <app/clusters/ota-requestor/CodegenIntegration.h>
#include <app/clusters/ota-requestor/DefaultOTARequestor.h>
#include <app/clusters/ota-requestor/DefaultOTARequestorDriver.h>
#include <app/clusters/ota-requestor/DefaultOTARequestorStorage.h>
#include <platform/telink/OTAImageProcessorImpl.h>

using namespace chip;
using namespace chip::DeviceLayer;
#endif

#include <zephyr/dfu/mcuboot.h>
#include <zephyr/logging/log.h>

#ifdef CONFIG_TELINK_OTA_MULTI_IMAGE_TEST
#include <lib/support/CodeUtils.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/storage/stream_flash.h>
#include <zephyr/sys/crc.h>
#endif

LOG_MODULE_DECLARE(app, CONFIG_CHIP_APP_LOG_LEVEL);

#ifdef CONFIG_CHIP_OTA_REQUESTOR

namespace {

DefaultOTARequestorStorage sOTARequestorStorage;
DefaultOTARequestorDriver sOTARequestorDriver;
chip::BDXDownloader sBDXDownloader;
chip::DefaultOTARequestor sOTARequestor;
chip::DeviceLayer::OTAImageProcessorImpl sOTAImageProcessor;

#ifdef CONFIG_TELINK_OTA_MULTI_IMAGE_TEST
class TestExternalOTAImageHandler : public chip::DeviceLayer::ExternalOTAImageHandler
{
public:
    CHIP_ERROR Begin(uint32_t imageIndex, uint32_t imageSize) override
    {
        mSize    = imageSize;
        mBytes   = 0;
        mCrc     = 0;
        mHeadLen = 0;
        mTailLen = 0;
        LOG_INF("External OTA test: image %u, size %u", static_cast<unsigned>(imageIndex), static_cast<unsigned>(imageSize));

        if (imageIndex == 1u)
        {
            StartStore(imageSize);
        }
        return CHIP_NO_ERROR;
    }

    CHIP_ERROR Write(chip::ByteSpan data) override
    {
        VerifyOrReturnError(data.size() <= mSize - mBytes, CHIP_ERROR_INVALID_ARGUMENT);
        mCrc = crc32_ieee_update(mCrc, data.data(), data.size());

        if (mHeadLen > 0)
        {
            StoreRange(&mHeadStream, 0, mHeadLen, mBytes, data);
        }
        if (mTailLen > 0)
        {
            StoreRange(&mTailStream, mSize - mTailLen, mSize, mBytes, data);
        }

        mBytes += static_cast<uint32_t>(data.size());
        return CHIP_NO_ERROR;
    }

    CHIP_ERROR End() override
    {
        VerifyOrReturnError(mBytes == mSize, CHIP_ERROR_INVALID_ARGUMENT);

        if (mHeadLen > 0)
        {
            stream_flash_buffered_write(&mHeadStream, nullptr, 0, true);
        }
        if (mTailLen > 0)
        {
            stream_flash_buffered_write(&mTailStream, nullptr, 0, true);
        }
        LOG_INF("External OTA test: received %u bytes, CRC32 0x%08x", static_cast<unsigned>(mBytes), static_cast<unsigned>(mCrc));
        return CHIP_NO_ERROR;
    }

    CHIP_ERROR Apply() override
    {
        LOG_INF("External OTA test: apply");
        return CHIP_NO_ERROR;
    }

    void Abort() override { LOG_INF("External OTA test: abort"); }

private:
#if DT_NODE_EXISTS(DT_NODELABEL(zigbee_nvs_partition))
    static constexpr uint32_t kStoreOffset   = FIXED_PARTITION_OFFSET(zigbee_nvs_partition);
    static constexpr uint32_t kStoreCapacity = FIXED_PARTITION_SIZE(zigbee_nvs_partition);
#else
    static constexpr uint32_t kStoreOffset   = 0u;
    static constexpr uint32_t kStoreCapacity = 0u;
#endif

    void StartStore(uint32_t imageSize)
    {
        if (kStoreCapacity == 0u)
        {
            LOG_WRN("External OTA test: partition not available, image not stored");
            return;
        }

        const struct device * dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_flash_controller));
        if (!device_is_ready(dev) || flash_erase(dev, kStoreOffset, kStoreCapacity) != 0)
        {
            LOG_ERR("External OTA test: store not available, image not stored");
            return;
        }

        const uint32_t half = kStoreCapacity / 2u;
        mHeadLen            = (imageSize < half) ? imageSize : half;
        mTailLen            = (imageSize > mHeadLen) ? (kStoreCapacity - mHeadLen) : 0u;

        if (stream_flash_init(&mHeadStream, dev, mHeadBuf, sizeof(mHeadBuf), kStoreOffset, mHeadLen, nullptr) != 0 ||
            (mTailLen > 0 && stream_flash_init(&mTailStream, dev, mTailBuf, sizeof(mTailBuf), kStoreOffset + mHeadLen, mTailLen,
                                               nullptr) != 0))
        {
            LOG_ERR("External OTA test: stream_flash_init failed, image not stored");
            mHeadLen = 0;
            mTailLen = 0;
            return;
        }

        LOG_INF("External OTA test: store head %u @0x%08x, tail %u @0x%08x", static_cast<unsigned>(mHeadLen),
                static_cast<unsigned>(kStoreOffset), static_cast<unsigned>(mTailLen),
                static_cast<unsigned>(kStoreOffset + mHeadLen));
    }

    void StoreRange(struct stream_flash_ctx * stream, uint32_t rangeStart, uint32_t rangeEnd, uint32_t chunkStart,
                    chip::ByteSpan data)
    {
        const uint32_t chunkEnd = chunkStart + static_cast<uint32_t>(data.size());
        const uint32_t from     = (chunkStart > rangeStart) ? chunkStart : rangeStart;
        const uint32_t to       = (chunkEnd < rangeEnd) ? chunkEnd : rangeEnd;
        if (from >= to)
        {
            return;
        }

        if (stream_flash_buffered_write(stream, data.data() + (from - chunkStart), to - from, false) != 0)
        {
            LOG_ERR("External OTA test: store failed");
        }
    }

    struct stream_flash_ctx mHeadStream;
    struct stream_flash_ctx mTailStream;
    uint8_t mHeadBuf[256];
    uint8_t mTailBuf[256];
    uint32_t mSize    = 0;
    uint32_t mBytes   = 0;
    uint32_t mCrc     = 0;
    uint32_t mHeadLen = 0;
    uint32_t mTailLen = 0;
};

TestExternalOTAImageHandler sExternalOTAImageHandler;
#endif
} // namespace

void InitBasicOTARequestor()
{
    VerifyOrReturn(GetRequestorInstance() == nullptr);

#ifdef CONFIG_TELINK_OTA_MULTI_IMAGE_TEST
    OTAImageProcessorImpl::SetExternalImageHandler(&sExternalOTAImageHandler);
#endif
    sOTAImageProcessor.SetOTADownloader(&sBDXDownloader);
    sBDXDownloader.SetImageProcessorDelegate(&sOTAImageProcessor);
    sOTARequestorStorage.Init(Server::GetInstance().GetPersistentStorage());
    LogErrorOnFailure(sOTARequestor.Init(Server::GetInstance(), sOTARequestorStorage, sOTARequestorDriver, sBDXDownloader,
                                         GetOTARequestorAttributes(), GetDefaultOTARequestorEventGenerator()));
    chip::SetRequestorInstance(&sOTARequestor);
    sOTARequestorDriver.Init(&sOTARequestor, &sOTAImageProcessor);
}

#endif

void OtaConfirmNewImage()
{
    if (mcuboot_swap_type() == BOOT_SWAP_TYPE_REVERT)
    {
        int img_confirmation = boot_write_img_confirmed();
        if (img_confirmation)
        {
            LOG_ERR("Image not confirmed %d. Will be reverted!", img_confirmation);
        }
        else
        {
            LOG_INF("Image confirmed");
        }
    }
}