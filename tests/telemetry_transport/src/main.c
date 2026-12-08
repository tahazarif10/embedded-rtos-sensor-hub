/*
 * Copyright (c) 2026 Taha Zarif
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/ztest.h>

#include <sensor_hub/telemetry_transport.h>

struct fake_sink_state {
    uint32_t calls;
    uint32_t accepted;
    uint32_t fail_on_call;
    uint8_t last_frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE];
    size_t last_frame_length;
};

static struct sensor_hub_telemetry_transport transport;
static struct fake_sink_state sink_state;

static int fake_sink_write(void *context, const uint8_t *frame, size_t frame_length)
{
    struct fake_sink_state *sink = context;

    sink->calls++;
    if (sink->calls == sink->fail_on_call) {
        return -EIO;
    }
    if (frame_length != sizeof(sink->last_frame)) {
        return -EMSGSIZE;
    }

    memcpy(sink->last_frame, frame, frame_length);
    sink->last_frame_length = frame_length;
    sink->accepted++;
    return 0;
}

static void telemetry_transport_before(void *fixture)
{
    ARG_UNUSED(fixture);
    memset(&sink_state, 0, sizeof(sink_state));
    zassert_ok(sensor_hub_telemetry_transport_init(
        &transport, fake_sink_write, &sink_state));
}

static struct sensor_hub_sample make_sample(uint32_t sequence)
{
    return (struct sensor_hub_sample) {
        .sequence = sequence,
        .timestamp_ms = sequence * 10U,
        .value_milli = -(int32_t)sequence * 100,
        .sensor_id = SENSOR_HUB_TEMP,
    };
}

ZTEST(telemetry_transport, test_queue_is_bounded_and_enqueue_never_waits_for_sink)
{
    struct sensor_hub_telemetry_transport_stats stats;

    for (uint32_t i = 0U; i < SENSOR_HUB_TELEMETRY_QUEUE_DEPTH; ++i) {
        const struct sensor_hub_sample sample = make_sample(i);
        zassert_ok(sensor_hub_telemetry_transport_enqueue(&transport, &sample));
    }

    const struct sensor_hub_sample overflow = make_sample(99U);
    zassert_equal(sensor_hub_telemetry_transport_enqueue(&transport, &overflow), -ENOSPC);
    sensor_hub_telemetry_transport_snapshot(&transport, &stats);

    zassert_equal(stats.enqueue_attempts, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH + 1U);
    zassert_equal(stats.enqueued_frames, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
    zassert_equal(stats.queue_drops, 1U);
    zassert_equal(stats.queue_depth, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
    zassert_equal(stats.queue_high_watermark, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
    zassert_equal(stats.sink_attempts, 0U);

    for (uint32_t i = 0U; i < SENSOR_HUB_TELEMETRY_QUEUE_DEPTH; ++i) {
        zassert_ok(sensor_hub_telemetry_transport_process_one(&transport, K_NO_WAIT));
    }

    sensor_hub_telemetry_transport_snapshot(&transport, &stats);
    zassert_equal(stats.queue_depth, 0U);
    zassert_equal(stats.sent_frames, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
    zassert_equal(stats.sink_attempts, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
    zassert_equal(sink_state.accepted, SENSOR_HUB_TELEMETRY_QUEUE_DEPTH);
}

ZTEST(telemetry_transport, test_sink_failure_is_counted_and_later_frame_is_intact)
{
    struct sensor_hub_telemetry_transport_stats stats;
    struct sensor_hub_sample first = make_sample(42U);
    struct sensor_hub_sample second = make_sample(43U);
    struct sensor_hub_sample decoded = {0};

    sink_state.fail_on_call = 1U;
    zassert_ok(sensor_hub_telemetry_transport_enqueue(&transport, &first));
    zassert_ok(sensor_hub_telemetry_transport_enqueue(&transport, &second));

    zassert_equal(sensor_hub_telemetry_transport_process_one(&transport, K_NO_WAIT), -EIO);
    zassert_ok(sensor_hub_telemetry_transport_process_one(&transport, K_NO_WAIT));

    zassert_equal(sink_state.calls, 2U);
    zassert_equal(sink_state.accepted, 1U);
    zassert_equal(sink_state.last_frame_length, SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE);
    zassert_ok(sensor_hub_telemetry_decode(sink_state.last_frame,
                                           sink_state.last_frame_length, &decoded));
    zassert_equal(decoded.sequence, second.sequence);
    zassert_equal(decoded.value_milli, second.value_milli);

    sensor_hub_telemetry_transport_snapshot(&transport, &stats);
    zassert_equal(stats.sink_attempts, 2U);
    zassert_equal(stats.sink_failures, 1U);
    zassert_equal(stats.sent_frames, 1U);
    zassert_equal(stats.last_sink_error, -EIO);
    zassert_equal(stats.queue_depth, 0U);
}

ZTEST(telemetry_transport, test_invalid_sample_is_rejected_without_queueing)
{
    struct sensor_hub_telemetry_transport_stats stats;
    struct sensor_hub_sample invalid = make_sample(1U);

    invalid.sensor_id = UINT8_MAX;
    zassert_equal(sensor_hub_telemetry_transport_enqueue(&transport, &invalid), -EINVAL);

    sensor_hub_telemetry_transport_snapshot(&transport, &stats);
    zassert_equal(stats.enqueue_attempts, 1U);
    zassert_equal(stats.encode_failures, 1U);
    zassert_equal(stats.enqueued_frames, 0U);
    zassert_equal(stats.queue_depth, 0U);
    zassert_equal(sink_state.calls, 0U);
}

ZTEST(telemetry_transport, test_empty_queue_times_out_without_calling_sink)
{
    struct sensor_hub_telemetry_transport_stats stats;

    zassert_true(sensor_hub_telemetry_transport_process_one(&transport, K_NO_WAIT) != 0);
    sensor_hub_telemetry_transport_snapshot(&transport, &stats);
    zassert_equal(stats.sink_attempts, 0U);
    zassert_equal(stats.queue_depth, 0U);
    zassert_equal(sink_state.calls, 0U);
}

ZTEST(telemetry_transport, test_init_requires_a_sink)
{
    zassert_equal(sensor_hub_telemetry_transport_init(&transport, NULL, NULL), -EINVAL);
}

ZTEST_SUITE(telemetry_transport, NULL, NULL, telemetry_transport_before, NULL, NULL);
