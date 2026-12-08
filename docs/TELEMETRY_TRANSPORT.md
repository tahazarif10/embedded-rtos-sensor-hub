# Bounded telemetry transport

## Scope

The transport extension connects validated sensor-hub samples to the standalone
version-1 frame codec through a fixed-capacity queue and a byte-sink callback.
It is designed for deterministic software testing and does not implement a
physical UART peripheral.

## Data path

1. The existing sample consumer updates the hub state.
2. The consumer encodes the sample into the fixed 19-byte v1 frame.
3. The frame is enqueued into a statically allocated Zephyr k_msgq with
   K_NO_WAIT semantics.
4. A counting semaphore wakes the telemetry consumer.
5. The telemetry consumer removes one complete frame and passes it to the
   configured sink callback.

The queue capacity is fixed at eight frames. Queue storage is part of the
transport object; no heap allocation is used.

## Producer contract

- Enqueue never waits for queue space.
- A full queue returns -ENOSPC and increments queue_drops.
- Invalid samples increment encode_failures and are not queued.
- Successful enqueues update enqueued_frames, current depth, and the exact
  queue high-watermark under the statistics lock.
- The transport is called from thread context; its statistics lock is a Zephyr
  mutex and is not an ISR API.

## Sink contract

The sink callback receives one complete frame and its exact length. It returns
zero on success or a non-zero error on failure.

A sink failure consumes and drops only the current frame. The transport records
sink_failures and last_sink_error; the next queued frame remains intact and
is passed to the sink on the next processing call. Failed frames are not
silently retried because the sink may have partially transmitted bytes. Retry
and resynchronization policy belongs to a concrete transport implementation.

The current application uses a simulated UART-style byte sink that records the
frame through Zephyr logging. It does not configure a UART device, DMA, baud
rate, physical pins, or electrical signaling.

## Statistics

| Counter | Meaning |
| --- | --- |
| enqueue_attempts | Every attempted sample enqueue |
| enqueued_frames | Frames accepted by the bounded queue |
| encode_failures | Samples rejected by the v1 encoder |
| queue_drops | Frames rejected because the queue was full |
| sink_attempts | Frames removed from the queue and passed to the sink |
| sink_failures | Non-zero sink callback results |
| sent_frames | Frames accepted by the sink callback |
| queue_depth | Current queued frame count |
| queue_high_watermark | Maximum observed queue depth since initialization |
| last_sink_error | Most recent non-zero sink callback result |

Transport counters are separate from the existing acquisition/sample-queue
counters. This makes acquisition drops distinguishable from telemetry backpressure.

## Host decoder

scripts/decode_telemetry_frame.py decodes one hexadecimal v1 frame using only
the Python standard library. The checked-in tests/fixtures/telemetry_v1.hex
fixture is validated by host-side unit tests in tests/host and by the CI job.
The decoder checks exact length, magic, version, declared length, CRC, and the
stable wire sensor ID before returning fields.

## Verification limits

The native-simulation tests verify bounded queue behavior, non-blocking
backpressure, queue metrics, sink failure accounting, and preservation of later
frames. They do not establish physical UART bandwidth, timing, electrical
behavior, DMA correctness, or hardware reliability.
