/*
 *    Copyright (c) 2026 Project CHIP Authors
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace MusicLight {

class Controller
{
public:
    static Controller & GetInstance();

    int Init();
    void Start();
    void Stop();
    bool IsRunning() const { return mRunning; }
private:
    Controller() = default;

    /* Frame delivery callback, runs on the system workqueue. */
    static void OnMicFrame(const int16_t * pcm, size_t len);
    void ProcessFrame(const int16_t * pcm, size_t len);
    uint32_t ChunkToLevel(const int16_t * pcm, size_t len);
    void ApplyLevel(uint32_t level);

    volatile bool mRunning = false;
    uint32_t mLevel        = 0;
    int32_t mDcOffset      = 0;
    bool mDcOffsetValid    = false;
    uint32_t mVoiceMinLevel = 100U;
    uint32_t mVoiceMaxLevel = 2000U;
};

} // namespace MusicLight
