/*
 * Copyright (c) 2026 Taha Zarif
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <sensor_hub/telemetry_transport.h>

int sensor_hub_telemetry_transport_init(struct sensor_hub_telemetry_transport *transport,
                                        sensor_hub_telemetry_sink_fn sink,
                                        void *sink_context)
{
    if (transport == NULL || sink == NULL) {
        return -EINVAL;
    }

    memset(transport, 0, sizeof(*transport));
    k_mutex_init(&transport->stats_lock);
    k_msgq_init(&transport->queue, (char *)transport->queue_storage,
                SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
    k_sem_init(&transport->available, 0U, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
    transport->sink = sink;
    transport->sink_context = sink_context;
    return 0;
}

int sensor_hub_telemetry_transport_enqueue(struct sensor_hub_telemetry_transport *transport,
                                           const struct sensor_hub_sample *sample)
{
    uint8_t frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE];
    size_t written = 0U;
    int rc;

    if (transport == NULL || sample == NULL) {
        return -EINVAL;
    }

    k_mutex_lock(&transport->stats_lock, K_FOREVER);
    transport->stats.enqueue_attempts++;
    k_mutex_unlock(&transport->stats_lock);

    rc = sensor_hub_telemetry_encode(sample, frame, sizeof(frame), &written);
    if (rc != 0) {
        k_mutex_lock(&transport->stats_lock, K_FOREVER);
        transport->stats.encode_failures++;
        k_mutex_unlock(&transport->stats_lock);
        return rc;
    }

    if (written != sizeof(frame)) {
        k_mutex_lock(&transport->stats_lock, K_FOREVER);
        transport->stats.encode_failures++;
        k_mutex_unlock(&transport->stats_lock);
        return -EBADMSG;
    }

    k_mutex_lock(&transport->stats_lock, K_FOREVER);
    rc = k_msgq_put(&transport->queue, frame, K_NO_WAIT);
    if (rc == 0) {
        transport->stats.enqueued_frames++;
        transport->stats.queue_depth++;
        if (transport->stats.queue_depth > transport->stats.queue_high_watermark) {
            transport->stats.queue_high_watermark = transport->stats.queue_depth;
        }
    } else if (rc == -ENOMSG) {
        transport->stats.queue_drops++;
    }
    k_mutex_unlock(&transport->stats_lock);

    if (rc != 0) {
        return rc == -ENOMSG ? -ENOSPC : rc;
    }

    k_sem_give(&transport->available);
    return 0;
}

int sensor_hub_telemetry_transport_process_one(struct sensor_hub_telemetry_transport *transport,
                                               k_timeout_t timeout)
{
    uint8_t frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE];
    int rc;

    if (transport == NULL || transport->sink == NULL) {
        return -EINVAL;
    }

    rc = k_sem_take(&transport->available, timeout);
    if (rc != 0) {
        return rc;
    }

    k_mutex_lock(&transport->stats_lock, K_FOREVER);
    rc = k_msgq_get(&transport->queue, frame, K_NO_WAIT);
    if (rc == 0 && transport->stats.queue_depth > 0U) {
        transport->stats.queue_depth--;
        transport->stats.sink_attempts++;
    } else {
        rc = -EIO;
    }
    k_mutex_unlock(&transport->stats_lock);

    if (rc != 0) {
        return rc;
    }

    rc = transport->sink(transport->sink_context, frame, sizeof(frame));

    k_mutex_lock(&transport->stats_lock, K_FOREVER);
    if (rc == 0) {
        transport->stats.sent_frames++;
    } else {
        transport->stats.sink_failures++;
        transport->stats.last_sink_error = rc;
    }
    k_mutex_unlock(&transport->stats_lock);

    return rc;
}

void sensor_hub_telemetry_transport_snapshot(struct sensor_hub_telemetry_transport *transport,
                                             struct sensor_hub_telemetry_transport_stats *snapshot)
{
    if (transport == NULL || snapshot == NULL) {
        return;
    }

    k_mutex_lock(&transport->stats_lock, K_FOREVER);
    *snapshot = transport->stats;
    k_mutex_unlock(&transport->stats_lock);
}
