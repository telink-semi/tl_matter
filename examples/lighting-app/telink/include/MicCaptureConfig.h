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

#define MIC_AMIC_BIAS_PIN GPIO_PB1           /* bias supply pin of the electret AMIC */
#define MIC_PGA_GAIN CODEC_IN_A_GAIN_45P2_DB /* analog gain, retune to the mic sensitivity on the board */

/* IRQ numbers of the DMA transfer-complete line: IRQ_DMA is the raw PLIC
 * source used by the Telink primitives, ZEPHYR_MIC_DMA_IRQ is the level-2
 * offset form required by Zephyr's IRQ_CONNECT / irq_disable. */
#define MIC_DMA_IRQ IRQ_DMA
#define ZEPHYR_MIC_DMA_IRQ (MIC_DMA_IRQ + CONFIG_2ND_LVL_ISR_TBL_OFFSET)

/* One processing block: 256 samples = 16 ms @ 16 kHz. The DMA ring buffer
 * holds exactly two blocks: the application consumes the oldest complete
 * block while the DMA is already refilling the other one. */
#define MIC_BLOCK_SAMPLES 256u
#define MIC_RING_SAMPLES (2u * MIC_BLOCK_SAMPLES)
#define MIC_RING_MASK (MIC_RING_SAMPLES - 1u)
#define MIC_BLOCK_BYTES (MIC_BLOCK_SAMPLES * 2u) /* one 16 ms DMA chain element, in bytes */

/* DMA destination ring, must stay 4-byte aligned. */
static int16_t sMicRing[MIC_RING_SAMPLES] __attribute__((aligned(4)));
static mic_capture_callback_t sMicCallback = NULL;
static uint16_t sMicReadIndex;  /* consumer pointer, in samples */
static size_t sMicPendingStart; /* block start handed to the workqueue */

/* RX stream: AMIC -> codec ADC -> FIFO0 -> DMA0, writing into sMicRing. */
static audio_codec_stream0_input_t sMicStream = {
    .input_src     = AMIC_STREAM0_MONO_L,
    .sample_rate   = AUDIO_16K,
    .data_width    = CODEC_BIT_16_DATA,
    .fifo_chn      = FIFO0,
    .dma_num       = DMA0,
    .data_buf      = sMicRing,
    .data_buf_size = sizeof(sMicRing),
};

/* Loopback verification only: route the captured PCM back out through the
 * SDM pins (PC4-PC7) so the captured audio can be listened to. */
#if CONFIG_ENABLE_MIC_TO_SDM_LOOPBACK
static sdm_pin_config_t sdm_pin_config = {
    .sdm0_p_pin = GPIO_FC_PC7,
    .sdm0_n_pin = GPIO_FC_PC6,
    .sdm1_p_pin = GPIO_FC_PC5,
    .sdm1_n_pin = GPIO_FC_PC4,
};

static audio_codec_output_t sMicOutput = {
    .output_src    = SDM_MONO,
    .sample_rate   = AUDIO_16K,
    .data_width    = CODEC_BIT_16_DATA,
    .dma_num       = DMA1,
    .data_buf      = sMicRing,
    .data_buf_size = sizeof(sMicRing),
};
#endif
