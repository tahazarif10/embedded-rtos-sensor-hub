/*
 * Copyright (c) 2026 Taha Zarif
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <limits.h>
#include <string.h>

#include <sensor_hub/telemetry_frame.h>

enum {
	FRAME_OFFSET_MAGIC_0 = 0U,
	FRAME_OFFSET_MAGIC_1 = 1U,
	FRAME_OFFSET_VERSION = 2U,
	FRAME_OFFSET_LENGTH = 3U,
	FRAME_OFFSET_SENSOR_ID = 4U,
	FRAME_OFFSET_SEQUENCE = 5U,
	FRAME_OFFSET_TIMESTAMP = 9U,
	FRAME_OFFSET_VALUE = 13U,
	FRAME_OFFSET_CRC = 17U,
	FRAME_CRC_INPUT_SIZE = 17U,
};

static void put_u32_be(uint8_t *destination, uint32_t value)
{
	destination[0] = (uint8_t)(value >> 24);
	destination[1] = (uint8_t)(value >> 16);
	destination[2] = (uint8_t)(value >> 8);
	destination[3] = (uint8_t)value;
}

static uint32_t get_u32_be(const uint8_t *source)
{
	return ((uint32_t)source[0] << 24) |
	       ((uint32_t)source[1] << 16) |
	       ((uint32_t)source[2] << 8) |
	       (uint32_t)source[3];
}

/*
 * Convert a two's-complement wire bit pattern without an out-of-range
 * unsigned-to-signed conversion. Every intermediate signed conversion is
 * within INT32_MAX.
 */
static int32_t decode_i32_twos_complement(uint32_t value)
{
	if (value <= (uint32_t)INT32_MAX) {
		return (int32_t)value;
	}

	return -1 - (int32_t)(UINT32_MAX - value);
}

uint16_t sensor_hub_telemetry_crc16(const uint8_t *data, size_t length)
{
	uint16_t crc = 0xFFFFU;

	for (size_t i = 0U; i < length; ++i) {
		crc ^= (uint16_t)((uint16_t)data[i] << 8);

		for (uint8_t bit = 0U; bit < 8U; ++bit) {
			if ((crc & 0x8000U) != 0U) {
				crc = (uint16_t)((crc << 1) ^ 0x1021U);
			} else {
				crc = (uint16_t)(crc << 1);
			}
		}
	}

	return crc;
}

int sensor_hub_telemetry_sensor_id_to_wire(uint8_t sensor_id,
					   uint8_t *wire_sensor_id)
{
	uint8_t mapped;

	if (wire_sensor_id == NULL) {
		return -EINVAL;
	}

	switch (sensor_id) {
	case SENSOR_HUB_TEMP:
		mapped = SENSOR_HUB_TELEMETRY_WIRE_SENSOR_TEMP;
		break;
	case SENSOR_HUB_VIBRATION:
		mapped = SENSOR_HUB_TELEMETRY_WIRE_SENSOR_VIBRATION;
		break;
	default:
		return -EINVAL;
	}

	*wire_sensor_id = mapped;
	return 0;
}

int sensor_hub_telemetry_sensor_id_from_wire(uint8_t wire_sensor_id,
					     uint8_t *sensor_id)
{
	uint8_t mapped;

	if (sensor_id == NULL) {
		return -EINVAL;
	}

	switch (wire_sensor_id) {
	case SENSOR_HUB_TELEMETRY_WIRE_SENSOR_TEMP:
		mapped = SENSOR_HUB_TEMP;
		break;
	case SENSOR_HUB_TELEMETRY_WIRE_SENSOR_VIBRATION:
		mapped = SENSOR_HUB_VIBRATION;
		break;
	default:
		return -EINVAL;
	}

	*sensor_id = mapped;
	return 0;
}

int sensor_hub_telemetry_encode(const struct sensor_hub_sample *sample,
				uint8_t *frame,
				size_t frame_capacity,
				size_t *written)
{
	uint8_t temporary[SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE];
	uint8_t wire_sensor_id;
	uint16_t crc;
	int rc;

	if (written == NULL) {
		return -EINVAL;
	}

	*written = 0U;

	if (sample == NULL || frame == NULL) {
		return -EINVAL;
	}

	if (frame_capacity < SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE) {
		return -ENOSPC;
	}

	rc = sensor_hub_telemetry_sensor_id_to_wire(sample->sensor_id,
						    &wire_sensor_id);
	if (rc != 0) {
		return rc;
	}

	temporary[FRAME_OFFSET_MAGIC_0] = SENSOR_HUB_TELEMETRY_FRAME_MAGIC_0;
	temporary[FRAME_OFFSET_MAGIC_1] = SENSOR_HUB_TELEMETRY_FRAME_MAGIC_1;
	temporary[FRAME_OFFSET_VERSION] = SENSOR_HUB_TELEMETRY_FRAME_VERSION;
	temporary[FRAME_OFFSET_LENGTH] = SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE;
	temporary[FRAME_OFFSET_SENSOR_ID] = wire_sensor_id;
	put_u32_be(&temporary[FRAME_OFFSET_SEQUENCE], sample->sequence);
	put_u32_be(&temporary[FRAME_OFFSET_TIMESTAMP], sample->timestamp_ms);

	/*
	 * Conversion from signed to uint32_t is defined modulo 2^32 by C,
	 * yielding the required two's-complement wire bit pattern.
	 */
	put_u32_be(&temporary[FRAME_OFFSET_VALUE], (uint32_t)sample->value_milli);

	crc = sensor_hub_telemetry_crc16(temporary, FRAME_CRC_INPUT_SIZE);
	temporary[FRAME_OFFSET_CRC] = (uint8_t)(crc >> 8);
	temporary[FRAME_OFFSET_CRC + 1U] = (uint8_t)crc;

	memcpy(frame, temporary, sizeof(temporary));
	*written = sizeof(temporary);

	return 0;
}

int sensor_hub_telemetry_decode(const uint8_t *frame,
				size_t frame_length,
				struct sensor_hub_sample *sample)
{
	struct sensor_hub_sample decoded;
	uint8_t sensor_id;
	uint16_t expected_crc;
	uint16_t actual_crc;
	uint32_t raw_value;
	int rc;

	if (frame == NULL || sample == NULL) {
		return -EINVAL;
	}

	if (frame_length > SENSOR_HUB_TELEMETRY_FRAME_MAX_SIZE ||
	    frame_length != SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE) {
		return -EMSGSIZE;
	}

	if (frame[FRAME_OFFSET_MAGIC_0] != SENSOR_HUB_TELEMETRY_FRAME_MAGIC_0 ||
	    frame[FRAME_OFFSET_MAGIC_1] != SENSOR_HUB_TELEMETRY_FRAME_MAGIC_1) {
		return -EBADMSG;
	}

	if (frame[FRAME_OFFSET_VERSION] != SENSOR_HUB_TELEMETRY_FRAME_VERSION) {
		return -ENOTSUP;
	}

	if (frame[FRAME_OFFSET_LENGTH] != frame_length) {
		return -EBADMSG;
	}

	expected_crc = (uint16_t)((uint16_t)frame[FRAME_OFFSET_CRC] << 8) |
		       (uint16_t)frame[FRAME_OFFSET_CRC + 1U];
	actual_crc = sensor_hub_telemetry_crc16(frame, FRAME_CRC_INPUT_SIZE);

	if (actual_crc != expected_crc) {
		return -EBADMSG;
	}

	rc = sensor_hub_telemetry_sensor_id_from_wire(
		frame[FRAME_OFFSET_SENSOR_ID], &sensor_id);
	if (rc != 0) {
		return rc;
	}

	decoded.sequence = get_u32_be(&frame[FRAME_OFFSET_SEQUENCE]);
	decoded.timestamp_ms = get_u32_be(&frame[FRAME_OFFSET_TIMESTAMP]);
	raw_value = get_u32_be(&frame[FRAME_OFFSET_VALUE]);
	decoded.value_milli = decode_i32_twos_complement(raw_value);
	decoded.sensor_id = sensor_id;

	/* Commit the decoded value only after every validation has succeeded. */
	*sample = decoded;

	return 0;
}
