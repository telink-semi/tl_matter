/*
 *    Copyright (c) 2026 Project CHIP Authors
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 */

/* Microphone capture for the music rhythm light.
 *
 * A-MIC -> codec ADC (16 bit / 16 kHz) -> DMA ring buffer in sMicRing
 * -> DMA transfer-complete interrupt -> system workqueue -> registered
 * callback. The delivery model is documented in MicCapture.h. */

#include "audio.h"
#include "dma.h"

#include "MicCapture.h"
#include "MicCaptureConfig.h"

#include <zephyr/irq.h>
#include <zephyr/kernel.h>

/* RX DMA linked-list descriptors, one element per block. The two elements
 * point at each other, so the DMA loops the ring forever and completes
 * one element - raising one TC interrupt - per 16 ms block. */
static dma_chain_config_t sMicRxLle[2];

static void mic_dma_tc_isr(const void * arg);

static void mic_hw_start(void)
{
    audio_init();

    audio_set_amic_bias_pin(MIC_AMIC_BIAS_PIN);

    /***enable dma interrupt */
    IRQ_CONNECT(ZEPHYR_MIC_DMA_IRQ, 1, mic_dma_tc_isr, NULL, 0);
    plic_set_priority(MIC_DMA_IRQ, 1);

    plic_interrupt_enable(MIC_DMA_IRQ);
    dma_set_irq_mask(sMicStream.dma_num, TC_MASK);
    dma_set_llp_irq_mode(sMicStream.dma_num, DMA_INTERRUPT_MODE);
    dma_clr_tc_irq_status(BIT(sMicStream.dma_num));
#if CONFIG_ENABLE_MIC_TO_SDM_LOOPBACK
    dma_set_irq_mask(sMicOutput.dma_num, TC_MASK);
    dma_set_llp_irq_mode(sMicOutput.dma_num, DMA_INTERRUPT_MODE);
    dma_clr_tc_irq_status(BIT(sMicOutput.dma_num));
#endif

    audio_codec_stream0_input_init(&sMicStream);
#if CONFIG_ENABLE_MIC_TO_SDM_LOOPBACK
    audio_codec_stream_output_init(&sMicOutput);
#endif

    /* audio_rx_dma_chain_init also records the rx fifo channel in the
     * driver, so it must run first. The chain is then rebuilt as two
     * block-sized elements: a single full-ring element would raise the TC
     * only once per 32 ms, exactly when the write pointer wrapped back
     * onto the read pointer, and no block could ever be delivered. */
    audio_rx_dma_chain_init(sMicStream.fifo_chn, sMicStream.dma_num, (unsigned short *) sMicRing, MIC_BLOCK_BYTES);
    audio_rx_dma_config(sMicStream.dma_num, sMicRing, MIC_BLOCK_BYTES, &sMicRxLle[0]);
    audio_rx_dma_add_list_element(&sMicRxLle[0], &sMicRxLle[1], sMicRing, MIC_BLOCK_BYTES);
    audio_rx_dma_add_list_element(&sMicRxLle[1], &sMicRxLle[0], sMicRing + MIC_BLOCK_SAMPLES, MIC_BLOCK_BYTES);
#if CONFIG_ENABLE_MIC_TO_SDM_LOOPBACK
    audio_tx_dma_chain_init(sMicStream.fifo_chn, sMicOutput.dma_num, (unsigned short *) sMicOutput.data_buf,
                            sMicOutput.data_buf_size);
#endif

    /* AUDIO demo start sequence */
    audio_mic_mute_en();                              /* Step1 - mute audio*/
    audio_codec_stream0_input_en(sMicStream.dma_num); /* Step2 - enable audio codec */
    audio_codec_clr_input_pop(20);                    /* Step3 - Clear codec input pop and dis mute audio */
    audio_codec_input_path_en(sMicStream.fifo_chn);   /* Step4 - enable codec input path, codec data come in */

    /* PGA gain setting for AMIC */
    audio_set_adc_pga_gain(MIC_PGA_GAIN);

#if CONFIG_ENABLE_MIC_TO_SDM_LOOPBACK
    audio_set_sdm_pin(&sdm_pin_config);
    audio_codec_stream_output_en(sMicOutput.dma_num);
#endif
}

/* Stop in the reverse order of mic_hw_start: quiet the DMA and codec
 * first, then gate the PLIC line, then power the audio domain down - so
 * an ICD device can sleep normally again. */
static void mic_hw_stop(void)
{
    dma_clr_irq_mask(sMicStream.dma_num, TC_MASK);
#if CONFIG_ENABLE_MIC_TO_SDM_LOOPBACK
    dma_clr_irq_mask(sMicOutput.dma_num, TC_MASK);
    audio_codec_stream_output_dis(sMicOutput.dma_num);
    audio_unset_sdm_pin(&sdm_pin_config);
#endif

    audio_codec_stream0_input_dis(sMicStream.dma_num);

    plic_interrupt_disable(MIC_DMA_IRQ);

    audio_power_down();
}

/* Producer pointer: DMA write index in samples, modulo the ring size. */
static size_t mic_write_pos(void)
{
    return ((audio_get_rx_dma_wptr(sMicStream.dma_num) - (uint32_t) sMicRing) / sizeof(sMicRing[0])) & MIC_RING_MASK;
}

/* Samples written but not yet consumed: distance from the read pointer to
 * the write pointer (wraps modulo the ring size). */
static size_t mic_avail(void)
{
    return (mic_write_pos() - sMicReadIndex) & MIC_RING_MASK;
}

void mic_capture_init(mic_capture_callback_t callback)
{
    sMicCallback = callback;
}

static void mic_work_handler(struct k_work * work);
K_WORK_DEFINE(sMicWork, mic_work_handler);

/* System workqueue: process the completed block outside interrupt context. */
static void mic_work_handler(struct k_work * work)
{
    (void) work;

    /* Samples written since our block started: if the write pointer has
     * caught up with (lapped onto) it, the block is torn - drop it. */
    const size_t written = (mic_write_pos() - sMicPendingStart) & MIC_RING_MASK;

    if (written < MIC_BLOCK_SAMPLES)
    {
        return;
    }

    sMicCallback(&sMicRing[sMicPendingStart], MIC_BLOCK_SAMPLES);
}

/* DMA transfer-complete interrupt, fires every 16 ms (62.5 Hz): the
 * hardware just finished writing one chain element, so a new block is
 * ready right now. */
static void mic_dma_tc_isr(const void * arg)
{
    ARG_UNUSED(arg);

    /* The IRQ_DMA line is shared by every DMA channel: clear all enabled
     * TC flags or an unhandled one would re-trigger the line forever. */
    dma_clr_tc_irq_status(BIT(sMicStream.dma_num));
#if CONFIG_ENABLE_MIC_TO_SDM_LOOPBACK
    dma_clr_tc_irq_status(BIT(sMicOutput.dma_num));
#endif

    const size_t avail = mic_avail();

    if (avail < MIC_BLOCK_SAMPLES)
    {
        return;
    }

    sMicPendingStart = sMicReadIndex;
    sMicReadIndex    = (sMicReadIndex + MIC_BLOCK_SAMPLES) & MIC_RING_MASK;

    k_work_submit(&sMicWork);
}

void mic_capture_start(void)
{
    mic_hw_start();
    /* Start on a block boundary: keeps every delivered block inside the
     * ring array and drops the partially filled first element. */
    sMicReadIndex = mic_write_pos() & ~(MIC_BLOCK_SAMPLES - 1u);
}

void mic_capture_stop(void)
{
    k_work_cancel(&sMicWork);
    mic_hw_stop();
}
