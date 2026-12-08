/*
 * Copyright (c) 2026 Taha Zarif
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SENSOR_HUB_TELEMETRY_TRANSPORT_H_
#define SENSOR_HUB_TELEMETRY_TRANSPORT_H_

#include <stddef.h>
#include <stdint.h>

#include <zephyr/kernel.h>

#include <sensor_hub/sensor_hub.h>
#include <sensor_hub/telemetry_frame.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SENSOR_HUB_TELEMETRY_QUEUE_DEPTH 8U

typedef int (*sensor_hub_telemetry_sink_fn)(void *context,
                                           const uint8_t *frame,
                                           size_t frame_length);

struct sensor_hub_telemetry_transport_stats {
    uint32_t enqueue_attempts;
    uint32_t enqueued_frames;
    uint32_t encode_failures;
    uint32_t queue_drops;
    uint32_t sink_attempts;
    uint32_t sink_failures;
    uint32_t sent_frames;
    uint32_t queue_depth;
    uint32_t queue_high_watermark;
    int32_t last_sink_error;
};

/*
 * Fixed-storage, non-blocking producer queue with one sink-consumer context.
 * Initialize once before starting producer/consumer threads.
 */
struct sensor_hub_telemetry_transport {
    struct k_msgq queue;
    struct k_sem available;
    struct k_mutex stats_lock;
    uint8_t queue_storage[SENSOR_HUB_TELEMETRY_QUEUE_DEPTH * SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE] __aligned(4);
    sensor_hub_telemetry_sink_fn sink;
    void *sink_context;
    struct sensor_hub_telemetry_transport_stats stats;
};

int sensor_hub_telemetry_transport_init(struct sensor_hub_telemetry_transport *transport,
                                        sensor_hub_telemetry_sink_fn sink,
                                        void *sink_context);

/* Encodes and enqueues with K_NO_WAIT. A full queue returns -ENOSPC. */
int sensor_hub_telemetry_transport_enqueue(struct sensor_hub_telemetry_transport *transport,
                                           const struct sensor_hub_sample *sample);

/* Processes one queued frame. Sink failures consume/count that frame; later frames remain usable. */
int sensor_hub_telemetry_transport_process_one(struct sensor_hub_telemetry_transport *transport,
                                               k_timeout_t timeout);

void sensor_hub_telemetry_transport_snapshot(struct sensor_hub_telemetry_transport *transport,
                                             struct sensor_hub_telemetry_transport_stats *snapshot);

#ifdef __cplusplus
}
#endif

#endif /* SENSOR_HUB_TELEMETRY_TRANSPORT_H_ */
