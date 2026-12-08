/*
 * Copyright (c) 2026 Taha Zarif
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/ztest.h>

#include <sensor_hub/telemetry_frame.h>

static const uint8_t golden_frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE] = {
	0x53U, 0x48U, 0x01U, 0x13U, 0x01U,
	0x01U, 0x02U, 0x03U, 0x04U,
	0x11U, 0x22U, 0x33U, 0x44U,
	0xFFU, 0xFEU, 0x1DU, 0xC0U,
	0x31U, 0xACU,
};

static bool samples_equal(const struct sensor_hub_sample *left,
			  const struct sensor_hub_sample *right)
{
	return left->sequence == right->sequence &&
	       left->timestamp_ms == right->timestamp_ms &&
	       left->value_milli == right->value_milli &&
	       left->sensor_id == right->sensor_id;
}

static bool decode_failure_preserves(const uint8_t *frame,
				      size_t frame_length,
				      int expected_error)
{
	const struct sensor_hub_sample sentinel = {
		.sequence = 0xAABBCCDDU,
		.timestamp_ms = 0x11223344U,
		.value_milli = -7654321,
		.sensor_id = SENSOR_HUB_VIBRATION,
	};
	struct sensor_hub_sample output = sentinel;
	const int rc = sensor_hub_telemetry_decode(frame, frame_length, &output);

	return rc == expected_error && samples_equal(&output, &sentinel);
}

static void rewrite_frame_crc(uint8_t *frame)
{
	const uint16_t crc = sensor_hub_telemetry_crc16(
		frame, SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE - 2U);

	frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE - 2U] = (uint8_t)(crc >> 8);
	frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE - 1U] = (uint8_t)crc;
}

ZTEST(telemetry_frame, test_crc16_ccitt_false_standard_check_vector)
{
	static const uint8_t vector[] = {
		'1', '2', '3', '4', '5', '6', '7', '8', '9',
	};

	zassert_equal(sensor_hub_telemetry_crc16(vector, sizeof(vector)), 0x29B1U);
	zassert_equal(sensor_hub_telemetry_crc16(NULL, 0U), 0xFFFFU);
}

ZTEST(telemetry_frame, test_encoder_matches_independent_golden_frame)
{
	const struct sensor_hub_sample sample = {
		.sequence = 0x01020304U,
		.timestamp_ms = 0x11223344U,
		.value_milli = -123456,
		.sensor_id = SENSOR_HUB_TEMP,
	};
	uint8_t encoded[SENSOR_HUB_TELEMETRY_FRAME_MAX_SIZE];
	size_t written = 0U;

	memset(encoded, 0xA5, sizeof(encoded));

	zassert_ok(sensor_hub_telemetry_encode(&sample, encoded,
					       sizeof(encoded), &written));
	zassert_equal(written, SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE);
	zassert_true(memcmp(encoded, golden_frame, sizeof(golden_frame)) == 0);
	zassert_equal(encoded[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE], 0xA5U);
}

ZTEST(telemetry_frame, test_decoder_accepts_golden_frame)
{
	const struct sensor_hub_sample expected = {
		.sequence = 0x01020304U,
		.timestamp_ms = 0x11223344U,
		.value_milli = -123456,
		.sensor_id = SENSOR_HUB_TEMP,
	};
	struct sensor_hub_sample decoded = {0};

	zassert_ok(sensor_hub_telemetry_decode(golden_frame,
					       sizeof(golden_frame), &decoded));
	zassert_true(samples_equal(&decoded, &expected));
}

ZTEST(telemetry_frame, test_signed_extremes_and_unsigned_rollover_round_trip)
{
	static const int32_t values[] = {
		INT32_MIN,
		INT32_MAX,
		-1,
		-123456,
		0,
		123456,
	};
	const struct sensor_hub_sample base = {
		.sequence = UINT32_MAX,
		.timestamp_ms = UINT32_MAX,
		.value_milli = 0,
		.sensor_id = SENSOR_HUB_VIBRATION,
	};
	uint8_t frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE];
	size_t written;

	for (size_t i = 0U; i < ARRAY_SIZE(values); ++i) {
		struct sensor_hub_sample input = base;
		struct sensor_hub_sample output = {0};

		input.value_milli = values[i];

		zassert_ok(sensor_hub_telemetry_encode(&input, frame,
						       sizeof(frame), &written));
		zassert_equal(written, sizeof(frame));
		zassert_ok(sensor_hub_telemetry_decode(frame, sizeof(frame), &output));
		zassert_true(samples_equal(&output, &input));
	}
}

ZTEST(telemetry_frame, test_wire_sensor_ids_are_explicit_and_stable)
{
	uint8_t wire_id = 0xAAU;
	uint8_t runtime_id = 0xBBU;

	zassert_ok(sensor_hub_telemetry_sensor_id_to_wire(SENSOR_HUB_TEMP,
							  &wire_id));
	zassert_equal(wire_id, SENSOR_HUB_TELEMETRY_WIRE_SENSOR_TEMP);
	zassert_ok(sensor_hub_telemetry_sensor_id_to_wire(SENSOR_HUB_VIBRATION,
							  &wire_id));
	zassert_equal(wire_id, SENSOR_HUB_TELEMETRY_WIRE_SENSOR_VIBRATION);

	zassert_ok(sensor_hub_telemetry_sensor_id_from_wire(
		SENSOR_HUB_TELEMETRY_WIRE_SENSOR_TEMP, &runtime_id));
	zassert_equal(runtime_id, SENSOR_HUB_TEMP);
	zassert_ok(sensor_hub_telemetry_sensor_id_from_wire(
		SENSOR_HUB_TELEMETRY_WIRE_SENSOR_VIBRATION, &runtime_id));
	zassert_equal(runtime_id, SENSOR_HUB_VIBRATION);

	zassert_equal(sensor_hub_telemetry_sensor_id_to_wire(
			      SENSOR_HUB_SENSOR_COUNT, &wire_id), -EINVAL);
	zassert_equal(wire_id, SENSOR_HUB_TELEMETRY_WIRE_SENSOR_VIBRATION);
	zassert_equal(sensor_hub_telemetry_sensor_id_from_wire(0xFFU,
							       &runtime_id), -EINVAL);
	zassert_equal(runtime_id, SENSOR_HUB_VIBRATION);
	zassert_equal(sensor_hub_telemetry_sensor_id_to_wire(SENSOR_HUB_TEMP,
							     NULL), -EINVAL);
}

ZTEST(telemetry_frame, test_decoder_rejects_every_non_v1_length_without_mutation)
{
	for (size_t length = 0U; length <= 33U; ++length) {
		if (length == SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE) {
			struct sensor_hub_sample decoded = {0};

			zassert_ok(sensor_hub_telemetry_decode(golden_frame, length,
							       &decoded));
			zassert_equal(decoded.sequence, 0x01020304U);
		} else {
			zassert_true(decode_failure_preserves(golden_frame, length,
							      -EMSGSIZE),
				     "output changed or wrong error for length %u",
				     (unsigned int)length);
		}
	}

	zassert_true(decode_failure_preserves(golden_frame, SIZE_MAX, -EMSGSIZE));
}

ZTEST(telemetry_frame, test_decoder_rejects_corrupt_magic_length_version_crc_and_sensor)
{
	uint8_t frame[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE];

	memcpy(frame, golden_frame, sizeof(frame));
	frame[0] ^= 0x01U;
	zassert_true(decode_failure_preserves(frame, sizeof(frame), -EBADMSG));

	memcpy(frame, golden_frame, sizeof(frame));
	frame[3] = 18U;
	rewrite_frame_crc(frame);
	zassert_true(decode_failure_preserves(frame, sizeof(frame), -EBADMSG));

	memcpy(frame, golden_frame, sizeof(frame));
	frame[2] = 2U;
	rewrite_frame_crc(frame);
	zassert_true(decode_failure_preserves(frame, sizeof(frame), -ENOTSUP));

	memcpy(frame, golden_frame, sizeof(frame));
	frame[18] ^= 0x01U;
	zassert_true(decode_failure_preserves(frame, sizeof(frame), -EBADMSG));

	memcpy(frame, golden_frame, sizeof(frame));
	frame[4] = 0xFFU;
	rewrite_frame_crc(frame);
	zassert_true(decode_failure_preserves(frame, sizeof(frame), -EINVAL));
}

ZTEST(telemetry_frame, test_decoder_rejects_null_input_without_mutating_output)
{
	zassert_true(decode_failure_preserves(NULL,
					      SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE,
					      -EINVAL));
}

ZTEST(telemetry_frame, test_encoder_failures_are_atomic_and_zero_written)
{
	const struct sensor_hub_sample valid_sample = {
		.sequence = 1U,
		.timestamp_ms = 2U,
		.value_milli = -3,
		.sensor_id = SENSOR_HUB_TEMP,
	};
	struct sensor_hub_sample invalid_sample = valid_sample;
	uint8_t output[SENSOR_HUB_TELEMETRY_FRAME_MAX_SIZE];
	size_t written = 99U;

	memset(output, 0xA5, sizeof(output));
	invalid_sample.sensor_id = UINT8_MAX;

	zassert_equal(sensor_hub_telemetry_encode(&invalid_sample, output,
						  sizeof(output), &written), -EINVAL);
	zassert_equal(written, 0U);
	for (size_t i = 0U; i < sizeof(output); ++i) {
		zassert_equal(output[i], 0xA5U);
	}

	written = 99U;
	zassert_equal(sensor_hub_telemetry_encode(&valid_sample, output,
						  SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE - 1U,
						  &written), -ENOSPC);
	zassert_equal(written, 0U);
	for (size_t i = 0U; i < sizeof(output); ++i) {
		zassert_equal(output[i], 0xA5U);
	}

	written = 99U;
	zassert_equal(sensor_hub_telemetry_encode(NULL, output, sizeof(output),
						  &written), -EINVAL);
	zassert_equal(written, 0U);

	written = 99U;
	zassert_equal(sensor_hub_telemetry_encode(&valid_sample, NULL,
						  sizeof(output), &written), -EINVAL);
	zassert_equal(written, 0U);

	zassert_equal(sensor_hub_telemetry_encode(&valid_sample, output,
						  sizeof(output), NULL), -EINVAL);
}

ZTEST_SUITE(telemetry_frame, NULL, NULL, NULL, NULL, NULL);
