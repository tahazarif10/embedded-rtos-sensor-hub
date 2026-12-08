# Architecture

## Design intent

The project demonstrates an embedded data path with explicit bounded resources,
RTOS synchronization, testable acquisition boundaries, and deterministic fault
handling.

## Runtime components

| Component | Responsibility | RTOS / software contract |
| --- | --- | --- |
| Temperature producer | Acquire deterministic temperature samples | thread + semaphore + driver boundary |
| Vibration producer | Acquire vibration samples / inject stall or bus fault | thread + semaphore + driver boundary |
| Acquisition driver | Serialize access, retry transient reads, validate sample integrity | `k_mutex` + bounded retry policy |
| Simulated temperature bus | Model an I2C-style device/register transaction | bus abstraction, device `0x48`, register `0x00` |
| Simulated vibration bus | Model an SPI-style device/register transaction | bus abstraction, device `0x01`, register `0x10` |
| Sample pipeline | Bound producer/consumer buffering | `k_msgq` |
| Consumer | Update shared health/telemetry state | thread |
| Shared state | Protect metrics and last-seen data | `k_mutex` |
| Supervisor | Detect stale producer heartbeats | thread + software watchdog logic |
| Telemetry transport | Queue complete encoded frames and deliver them to a byte sink | fixed `k_msgq` + `k_sem` + `k_mutex` statistics |
| Telemetry | Drain the transport and emit health/acquisition/transport metrics | thread + sink callback |

## Acquisition boundary

Producer threads no longer construct samples directly from generated values.
They call `sensor_hub_driver_read()`, which owns the acquisition contract:

1. map a sensor ID to an explicit simulated bus request
2. serialize the driver transaction with a mutex
3. perform one transfer plus a configured bounded number of retries
4. count transfer attempts, retries, and exhausted reads
5. validate per-sensor sequence continuity
6. reject timestamp regressions
7. decode the fixed 32-bit little-endian sample value
8. emit a validated fixed-size `sensor_hub_sample`

The sequence checker deliberately resynchronizes after a detected gap so one bad
sample does not generate an unbounded cascade of later sequence errors. A
regressed timestamp is rejected without replacing the last accepted timestamp.

## Telemetry frame codec boundary

The standalone v0.3 codec serializes one `sensor_hub_sample` into a versioned,
fixed-size binary frame. It is a separate boundary from acquisition:

- acquisition continues to decode simulated bus payloads as little-endian
- telemetry serialization uses the documented big-endian wire representation
- runtime sensor enum values are mapped to explicit stable wire identifiers
- CRC-16/CCITT-FALSE detects accidental frame corruption
- caller-owned buffers and a fixed 19-byte local frame avoid heap allocation
- encoder and decoder APIs define atomic failure behavior

The version 1 format is exactly 19 bytes; the 32-byte maximum is a policy
ceiling and does not permit extended version 1 frames. See
[Telemetry Frame Format](TELEMETRY_FRAME.md) for the byte layout, CRC coverage,
rollover rules, and error contracts.

The codec is connected to a separate bounded transport layer. The transport
queue and sink contract are documented in [Telemetry Transport](TELEMETRY_TRANSPORT.md).
The current application uses a simulated UART-style byte sink only; no physical
UART, DMA, baud rate, pins, or electrical behavior is claimed.

## Failure model

The verified v0.2 failure model covers:

- queue saturation: sample is dropped rather than blocking a producer indefinitely
- invalid sensor identifiers: rejected by the core/driver boundary
- producer stall: deterministic vibration producer can stop after N samples
- stale heartbeat: supervisor transitions the sensor to stale and counts the transition
- recovery: a fresh sample clears the stale state
- transient bus failures: bounded retries recover when the simulated bus becomes healthy
- exhausted bus retries: acquisition fails and increments `failed_reads`
- sequence gaps: rejected with integrity accounting, then tracking resynchronizes
- timestamp regression: rejected without accepting the regressed time baseline

The v0.3 codec adds rejection of malformed frame headers, unsupported versions,
unknown wire sensor IDs, and CRC mismatches without mutating caller output. The
v0.3.1 transport adds non-blocking telemetry-queue drops with separate
high-watermark accounting; a failed sink call consumes only its current frame,
records the error, and does not corrupt subsequent queued frames.

## Memory behavior

The application data path uses statically allocated Zephyr kernel objects,
fixed-size messages, and fixed driver state. The telemetry codec uses a fixed
19-byte stack buffer; the transport uses a fixed eight-frame queue embedded in
its statically allocated state. No heap allocation is performed by either layer.

## Concurrency

Each sensor driver owns a `k_mutex`, so bus transactions and driver statistics are
serialized even if future producers share a driver instance. Hub metrics use a
separate mutex, keeping acquisition synchronization independent from consumer and
telemetry state synchronization.

## Scope

The I2C/SPI transaction layer is a **simulated driver contract**, not a physical
peripheral implementation. The watchdog is a **software health supervisor**, not
a configured hardware watchdog peripheral. ISR-driven acquisition, DMA, physical
buses, hardware timing, and board-level fault recovery remain later qualification
work.
