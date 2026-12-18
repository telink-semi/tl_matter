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

#if defined(__cplusplus)
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/* 16 bit / 16 kHz A-MIC capture through the Telink audio codec.
 *
 * The codec DMA endlessly refills a ring buffer of two 256-sample blocks
 * (driver chain mode, no CPU involved). A write pointer (DMA) and a read
 * pointer (application) walk the ring; the DMA raises its transfer-complete
 * interrupt at every completed 16 ms block, and the block is handed to the
 * registered callback on the system workqueue while the DMA keeps filling
 * the other half of the ring. */

/* Called on the system workqueue with the 256 samples of the block that
 * was completed last. */
typedef void (*mic_capture_callback_t)(const int16_t * pcm, size_t len);

/* Register the frame delivery callback. The audio hardware stays powered
 * down until mic_capture_start() and is powered down again by
 * mic_capture_stop(). */
void mic_capture_init(mic_capture_callback_t callback);

/* Start / stop the periodic frame delivery. */
void mic_capture_start(void);
void mic_capture_stop(void);

#if defined(__cplusplus)
}
#endif
