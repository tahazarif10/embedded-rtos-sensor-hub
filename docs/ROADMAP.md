# Roadmap

## v0.1 — RTOS core

- [x] bounded `k_msgq` pipeline
- [x] producer/consumer threads
- [x] semaphore startup synchronization
- [x] mutex-protected telemetry
- [x] software heartbeat watchdog
- [x] deterministic producer-stall injection
- [x] queue-pressure metrics
- [x] ztest/Twister regression suite
- [x] normal + stall-injection `native_sim` builds
- [x] hosted PR and merged-main CI evidence

## v0.2 — Driver boundary

- [x] abstract sensor acquisition interface
- [x] simulated I2C/SPI-style transaction layer
- [x] bounded retry/error policy with metrics
- [x] timestamp and sequence integrity checks
- [x] deterministic bus-fault injection
- [x] normal + stall + bus-fault `native_sim` builds
- [x] expanded ztest/Twister regression suite
- [x] hosted PR and merged-main CI evidence

## v0.3 — Telemetry frame codec (codec-only increment)

- [x] bounded versioned telemetry frame format
- [x] explicit stable wire sensor-ID mapping
- [x] CRC-16/CCITT-FALSE validation
- [x] atomic encoder and output-preserving decoder contracts
- [x] signed-value and unsigned-rollover boundary tests
- [x] malformed-frame and exact-length rejection tests
- [x] hosted `native_sim` builds and Twister evidence

This v0.3 increment is deliberately limited to a standalone serialization codec.
UART, backpressure/drop accounting, queue-pressure injection, host-side replay,
and runtime integration are not included and must not be marked complete by
this codec-only change.

## v0.4 — Hardware qualification

- [ ] select actual target board
- [ ] hardware watchdog peripheral
- [ ] physical sensor or loopback interface
- [ ] measured timing evidence
- [ ] fault/recovery evidence on hardware

## v0.3.1 — Bounded telemetry transport extension

- [x] fixed-capacity eight-frame telemetry queue using static storage
- [x] non-blocking enqueue and explicit queue-drop accounting
- [x] exact queue-depth and high-watermark metrics
- [x] semaphore-driven single-consumer sink processing
- [x] UART-style byte-sink callback boundary (simulated sink only)
- [x] sink-failure accounting without corrupting subsequent frames
- [x] host-side Python decoder and golden-frame fixture
- [x] Twister tests for queue saturation, sink failure, invalid input, and empty queue
- [x] host-side decoder unit tests
- [ ] hosted Twister, host-decoder, and regression CI evidence

Physical UART, DMA, electrical behavior, and hardware qualification remain in v0.4.
