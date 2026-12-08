# Telemetry frame format — version 1

## Scope

This document specifies the standalone, bounded serialization format used to
encode one sensor-hub sample for the telemetry transport boundary.

The codec remains independent of UART, DMA, queue scheduling, and sink policy.
The bounded queue and byte-sink contract are documented separately in
[Telemetry Transport](TELEMETRY_TRANSPORT.md). The application sink is simulated;
no physical transport testing is claimed.

## Frame layout

Version 1 is exactly 19 bytes. Multi-byte integers use big-endian byte order.

| Offset | Size | Field | Version 1 value / interpretation |
| ---: | ---: | --- | --- |
| 0 | 1 | Magic byte 0 | 0x53 (ASCII S) |
| 1 | 1 | Magic byte 1 | 0x48 (ASCII H) |
| 2 | 1 | Version | 0x01 |
| 3 | 1 | Total frame length | 0x13 (19 bytes, including CRC) |
| 4 | 1 | Wire sensor ID | 0x01 temperature; 0x02 vibration |
| 5 | 4 | Sequence | Unsigned 32-bit integer, big-endian |
| 9 | 4 | Timestamp | Unsigned 32-bit milliseconds, big-endian |
| 13 | 4 | Sample value | Signed 32-bit two's-complement integer, big-endian |
| 17 | 2 | CRC | CRC-16/CCITT-FALSE, big-endian |

The CRC covers bytes 0 through 16 inclusive. The CRC field itself is excluded.

The maximum frame-size policy is 32 bytes. This is a global ceiling for future
protocol versions, not permission to append extension bytes to a version 1
frame. A version 1 decoder accepts exactly 19 bytes and rejects every other
length, including lengths from 20 through 32.

## Integer representation and rollover

Sequence and timestamp fields preserve their complete unsigned 32-bit bit
patterns. Their arithmetic rollover is modulo 2^32. The codec does not impose
ordering, freshness, or monotonicity rules; those belong to higher layers.

The sample value is represented as a signed 32-bit two's-complement integer.
Encoding a negative C int32_t value to uint32_t uses the C-defined modulo-2^32
conversion. Decoding avoids an out-of-range unsigned-to-signed conversion:
values above INT32_MAX are reconstructed as -1 minus the representable
complement distance. INT32_MIN and INT32_MAX are both valid.

## Stable sensor identifiers

Runtime enum values are not serialized directly. Explicit mapping functions
translate the runtime identifiers to stable wire constants:

| Runtime identifier | Wire identifier |
| --- | ---: |
| SENSOR_HUB_TEMP | 0x01 |
| SENSOR_HUB_VIBRATION | 0x02 |

Unknown runtime or wire identifiers are rejected.

## CRC definition

CRC-16/CCITT-FALSE parameters:

- Width: 16
- Polynomial: 0x1021
- Initial value: 0xFFFF
- Input reflection: false
- Output reflection: false
- Final XOR: 0x0000
- Standard check vector: ASCII 123456789 produces 0x29B1

CRC detects accidental corruption. It is not cryptographic authentication and
does not provide confidentiality or protection against intentional tampering.

## API and failure contracts

The public API is declared in include/sensor_hub/telemetry_frame.h.

- The encoder uses caller-provided storage and no heap allocation.
- The encoder sets the written count to zero on every failure when that output
  pointer is valid.
- The encoder builds into a fixed local frame and copies to the caller buffer
  only after validation and CRC calculation; failed calls do not partially
  modify the destination.
- The decoder validates exact length, magic, version, declared length, CRC,
  and sensor ID before assigning the output sample.
- The decoder leaves the caller's sample unchanged on every failure.
- No packed C structure is used as a wire representation.

Error results:

| Condition | Result |
| --- | --- |
| Null required pointer or unsupported sensor ID | -EINVAL |
| Destination capacity smaller than 19 bytes | -ENOSPC |
| Input length other than exactly 19 bytes, or above 32 bytes | -EMSGSIZE |
| Invalid magic, declared length, or CRC | -EBADMSG |
| Unsupported protocol version | -ENOTSUP |

## Deliberate non-goals

The frame codec and current simulated transport do not implement:

- physical UART configuration, DMA, baud-rate guarantees, or electrical signaling
- framing resynchronization between concatenated or partial streams
- cryptographic authentication or encryption
- physical hardware qualification
