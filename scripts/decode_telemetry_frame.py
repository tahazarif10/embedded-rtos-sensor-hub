#!/usr/bin/env python3
"""Decode one version-1 sensor-hub telemetry frame from hexadecimal input."""

from __future__ import annotations

import argparse
import json

MAGIC = b"SH"
VERSION = 1
FRAME_SIZE = 19
MAX_FRAME_SIZE = 32
SENSOR_IDS = {0x01: "temperature", 0x02: "vibration"}


def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def decode_frame(frame: bytes) -> dict[str, int | str]:
    if len(frame) > MAX_FRAME_SIZE or len(frame) != FRAME_SIZE:
        raise ValueError(f"version 1 frame must be exactly {FRAME_SIZE} bytes")
    if frame[:2] != MAGIC:
        raise ValueError("invalid frame magic")
    if frame[2] != VERSION:
        raise ValueError(f"unsupported frame version: {frame[2]}")
    if frame[3] != len(frame):
        raise ValueError("declared frame length does not match input length")

    expected_crc = int.from_bytes(frame[17:19], "big")
    actual_crc = crc16_ccitt_false(frame[:17])
    if actual_crc != expected_crc:
        raise ValueError("CRC-16/CCITT-FALSE mismatch")

    wire_sensor_id = frame[4]
    if wire_sensor_id not in SENSOR_IDS:
        raise ValueError(f"unknown wire sensor ID: 0x{wire_sensor_id:02X}")

    return {
        "version": frame[2],
        "sensor_id": SENSOR_IDS[wire_sensor_id],
        "wire_sensor_id": wire_sensor_id,
        "sequence": int.from_bytes(frame[5:9], "big"),
        "timestamp_ms": int.from_bytes(frame[9:13], "big"),
        "value_milli": int.from_bytes(frame[13:17], "big", signed=True),
        "crc16": expected_crc,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hex_frame", help="one frame encoded as hexadecimal bytes")
    args = parser.parse_args()

    try:
        frame = bytes.fromhex(args.hex_frame)
        decoded = decode_frame(frame)
    except ValueError as error:
        parser.error(str(error))

    print(json.dumps(decoded, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
