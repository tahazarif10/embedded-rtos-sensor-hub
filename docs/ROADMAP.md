# Roadmap

## v0.1 — RTOS core

- [x] bounded k_msgq pipeline
- [x] producer/consumer threads
- [x] semaphore startup synchronization
- [x] mutex-protected telemetry
- [x] software heartbeat watchdog
- [x] deterministic producer-stall injection
- [x] queue-pressure metrics
- [x] ztest/Twister regression suite
- [x] normal + stall-injection native_sim builds
- [x] hosted PR and merged-main CI evidence

## v0.2 — Driver boundary

- [x] abstract sensor acquisition interface
- [x] simulated I2C/SPI-style transaction layer
- [x] bounded retry/error policy with metrics
- [x] timestamp and sequence integrity checks
- [x] deterministic bus-fault injection
- [x] normal + stall + bus-fault native_sim builds
- [x] expanded ztest/Twister regression suite
- [x] hosted PR and merged-main CI evidence

## v0.3 — Telemetry frame codec (codec-only increment)

- [ ] bounded versioned telemetry frame format
- [ ] explicit stable wire sensor-ID mapping
- [ ] CRC-16/CCITT-FALSE validation
- [ ] atomic encoder and output-preserving decoder contracts
- [ ] signed-value and unsigned-rollover boundary tests
- [ ] malformed-frame and exact-length rejection tests
- [ ] hosted native_sim/Twister evidence

The v0.3 work in this increment is deliberately limited to a standalone
serialization codec. UART, backpressure/drop accounting, queue-pressure
injection, host-side replay, and runtime integration are not included and
must not be marked complete by this codec-only change.

## v0.4 — Hardware qualification

- [ ] select actual target board
- [ ] hardware watchdog peripheral
- [ ] physical sensor or loopback interface
- [ ] measured timing evidence
- [ ] fault/recovery evidence on hardware
