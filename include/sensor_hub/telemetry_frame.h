/*
 * Copyright (c) 2026 Taha Zarif
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SENSOR_HUB_TELEMETRY_FRAME_H_
#define SENSOR_HUB_TELEMETRY_FRAME_H_

#include <stddef.h>
#include <stdint.h>

#include <sensor_hub/sensor_hub.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Version 1 is exactly 19 bytes. The 32-byte maximum is a protocol policy
 * ceiling for future versions; it does not permit extended v1 frames.
 */
#define SENSOR_HUB_TELEMETRY_FRAME_VERSION 1U
#define SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE 19U
#define SENSOR_HUB_TELEMETRY_FRAME_MAX_SIZE 32U
#define SENSOR_HUB_TELEMETRY_FRAME_MAGIC_0 0x53U
#define SENSOR_HUB_TELEMETRY_FRAME_MAGIC_1 0x48U

enum sensor_hub_telemetry_wire_sensor_id {
	SENSOR_HUB_TELEMETRY_WIRE_SENSOR_TEMP = 0x01,
	SENSOR_HUB_TELEMETRY_WIRE_SENSOR_VIBRATION = 0x02,
};

/*
 * Map between the runtime sensor identifiers and stable wire identifiers.
 * The output argument is left unchanged when the function returns an error.
 */
int sensor_hub_telemetry_sensor_id_to_wire(uint8_t sensor_id,
					   uint8_t *wire_sensor_id);
int sensor_hub_telemetry_sensor_id_from_wire(uint8_t wire_sensor_id,
					     uint8_t *sensor_id);

/*
 * CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, refin/refout false,
 * xorout 0x0000. data may be NULL only when length is zero.
 */
uint16_t sensor_hub_telemetry_crc16(const uint8_t *data, size_t length);

/*
 * Encode one sample into a v1 frame.
 *
 * On success, exactly SENSOR_HUB_TELEMETRY_FRAME_V1_SIZE bytes are written
 * and *written is set to that size. On every failure for which written is
 * non-NULL, *written is set to zero and the destination buffer is unchanged.
 */
int sensor_hub_telemetry_encode(const struct sensor_hub_sample *sample,
				uint8_t *frame,
				size_t frame_capacity,
				size_t *written);

/*
 * Decode exactly one v1 frame. The output sample is not modified unless the
 * complete frame, including its CRC and sensor identifier, is valid.
 */
int sensor_hub_telemetry_decode(const uint8_t *frame,
				size_t frame_length,
				struct sensor_hub_sample *sample);

#ifdef __cplusplus
}
#endif

#endif /* SENSOR_HUB_TELEMETRY_FRAME_H_ */
