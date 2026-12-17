/*
 *
 *    Copyright (c) 2026 Project CHIP Authors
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

#include "MusicLightController.h"

#include "MicCapture.h"
#include "PWMManager.h"

#include <cstdint>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(music_light, LOG_LEVEL_INF);

namespace MusicLight {

Controller & Controller::GetInstance()
{
    static Controller instance;
    return instance;
}

int Controller::Init()
{
    mic_capture_init(OnMicFrame);
    return 0;
}

void Controller::Start()
{
    if (mRunning)
    {
        return;
    }

    mLevel         = 0;
    mDcOffsetValid = false;
    mRunning       = true;

    mic_capture_start();
    LOG_INF("Music light started");
}

void Controller::Stop()
{
    if (!mRunning)
    {
        return;
    }

    mRunning = false;
    mic_capture_stop();

    ApplyLevel(0);

    LOG_INF("Music light stopped");
}

void Controller::OnMicFrame(const int16_t * pcm, size_t len)
{
    GetInstance().ProcessFrame(pcm, len);
}

void Controller::ProcessFrame(const int16_t * pcm, size_t len)
{
    if (!mRunning)
    {
        return;
    }

    const uint32_t level = ChunkToLevel(pcm, len);

    /* Instant attack so the light reacts on the very first frame,
     * smooth release only to avoid flicker on decay. */
    if (level >= mLevel)
    {
        mLevel = level;
    }
    else
    {
        mLevel = (level + mLevel * 3) / 4;
    }

    ApplyLevel(mLevel);
}

uint32_t Controller::ChunkToLevel(const int16_t * pcm, size_t len)
{
    /* DC offset tracked with a slow EMA instead of the per-block mean: one
     * 16 ms block is shorter than a single 30-60 Hz bass period, so the
     * block mean swings with the bass waveform itself and subtracting it
     * eats the bass. The EMA's ~1 s time constant is far below any audible 
     * frequency, so real codec offsets and slow drift are still removed. */

    int32_t sum = 0;
    for (size_t i = 0; i < len; i++)
    {
        sum += pcm[i];
    }
    const int32_t blockMean = sum / static_cast<int32_t>(len);

    if (!mDcOffsetValid)
    {
        mDcOffset      = blockMean;
        mDcOffsetValid = true;
    }
    else
    {
        mDcOffset += (blockMean - mDcOffset) / 64; /* ~1s @ 62.5 fps */
    }

    /* Mean of the sample magnitude over the DC-corrected samples: a plain
     * arithmetic mean of the signed PCM stays near zero whatever the
     * volume is, so the offset removal comes first. */
    uint64_t accMag = 0;
    for (size_t i = 0; i < len; i++)
    {
        const int32_t sample = static_cast<int32_t>(pcm[i]) - mDcOffset;
        const uint32_t mag = static_cast<uint32_t>((sample < 0) ? -sample : sample);
        accMag += mag;
    }
    const uint32_t level = static_cast<uint32_t>(accMag / len);

    if (level <= mVoiceMinLevel)
    {
        return 0;
    }
    if (level >= mVoiceMaxLevel)
    {
        return 100;
    }
    return 1 + (((level - mVoiceMinLevel) * 99u) / (mVoiceMaxLevel - mVoiceMinLevel));
}

void Controller::ApplyLevel(uint32_t level)
{
    const uint32_t pwm_val = MIN(level, 100U) * 10U;

    PwmManager::getInstance().setPwm(PwmManager::EAppPwm_Red, pwm_val);
    PwmManager::getInstance().setPwm(PwmManager::EAppPwm_Green, pwm_val);
    PwmManager::getInstance().setPwm(PwmManager::EAppPwm_Blue, pwm_val);
}

} // namespace MusicLight
