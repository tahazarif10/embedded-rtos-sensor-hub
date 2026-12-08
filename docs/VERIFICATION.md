# Verification

This file records observed verification only.

## v0.1 — Zephyr RTOS core

Status: **complete**

Baseline:

- Zephyr **v4.4.2**, pinned by `west.yml`
- Ubuntu 24.04 GitHub-hosted runner
- `native_sim/native`
- host GNU toolchain
- ztest/Twister

Verified implementation:

- PR: [#1 — feat: add Zephyr RTOS sensor hub core](https://github.com/tahazarif10/embedded-rtos-sensor-hub/pull/1)
- final PR head: `e074a7e940736922cb79ba163b69a3391ba2ea65`
- PR CI: [#34406892562](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34406892562) — **success**
- squash merge commit: `efcb16c30a110c5bb8644c36e193bb856493e60d`
- merged-main CI: [#34407100161](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34407100161) — **success**

The hosted gates verified:

- normal Zephyr application build on `native_sim`
- deterministic stall-injection variant build
- ztest/Twister execution on `native_sim/native`
- **5/5 sensor-hub test cases passed**
- bounded queue-pressure behavior
- invalid sensor rejection
- sample/telemetry state updates
- stale transition detection
- stale-event de-duplication
- recovery after a fresh sample and a subsequent second stale transition

## v0.2 — Driver boundary and bus-fault recovery

Status: **complete**

Verified implementation:

- issue: [#2 — v0.2 driver boundary](https://github.com/tahazarif10/embedded-rtos-sensor-hub/issues/2)
- PR: [#3 — feat: add sensor driver boundary and bus fault recovery](https://github.com/tahazarif10/embedded-rtos-sensor-hub/pull/3)
- final PR head: `6339d60f9c82c6f1317fa2e98e51de5013ad85ab`
- PR CI: [#34493289155](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34493289155) — **success**
- squash merge commit: `156903b57eb5525849094a76ca851349a9b0fc34`
- merged-main CI: [#34493673687](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34493673687) — **success**

The merged-main hosted gates verified all of the following:

- normal `native_sim` application build
- deterministic producer-stall variant build
- deterministic transient bus-fault variant build
- ztest/Twister execution on `native_sim/native`
- **12/12 executed test cases passed (100%)**
- no Twister warnings in the selected configuration

### Driver contract verified by tests

- temperature acquisition maps to a simulated I2C-style device/register request
- vibration acquisition maps to a simulated SPI-style device/register request
- fixed 32-bit little-endian values are decoded into sensor samples
- two transient bus failures recover when the configured retry budget is two
- retry exhaustion returns the bus failure and increments `failed_reads`
- transfer attempts and retry attempts are counted independently
- sequence gaps are rejected and tracking resynchronizes for the next valid sample
- timestamp regressions are rejected without accepting the regressed timestamp as the new baseline
- invalid driver arguments and invalid sensor identifiers are rejected

### Runtime integration

The application producer threads now acquire samples through the driver boundary.
The deterministic bus-fault Kconfig variant injects transient vibration-bus read
failures, and telemetry exposes transfer, retry, and failed-read counters alongside
the existing hub metrics.

## v0.3 — Standalone telemetry frame codec

Status: **complete — codec-only increment**

Verified implementation:

- PR: [#7 — feat: add bounded telemetry frame codec](https://github.com/tahazarif10/embedded-rtos-sensor-hub/pull/7)
- PR CI: [#48029961334](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/48029961334) — **success**
- Zephyr **v4.4.2**
- `native_sim/native` with the host GNU toolchain

The hosted PR workflow verified:

- normal `native_sim` application build — passed
- deterministic producer-stall build — passed
- deterministic transient bus-fault build — passed
- Twister: **2/2 test configurations passed**
- Twister: **21/21 executed test cases passed (100%)**
- **0 failed and 0 errored; Twister reported no warnings**
- The three application builds each emitted Zephyr's CMake warning that `__ASSERT()` statements are globally enabled; this is expected with the project's assertion-enabled configuration.

### Codec contract verified by tests

- exact 19-byte version 1 frame and explicit 32-byte maximum policy ceiling
- stable wire sensor IDs independent of runtime enum values
- big-endian sequence, timestamp, and signed sample-value fields
- CRC-16/CCITT-FALSE standard check vector (`123456789` → `0x29B1`)
- independent golden-frame encoder and decoder checks
- signed 32-bit minimum/maximum and negative-value round trips
- unsigned sequence/timestamp rollover bit-pattern preservation
- rejection of malformed magic, declared length, unsupported version, unknown sensor ID, and CRC corruption
- exact-length enforcement, including rejection of all non-19-byte lengths
- encoder destination remains unchanged on failure
- decoder output remains unchanged on failure

This v0.3 increment is the standalone codec. The bounded transport extension is tracked separately below; neither increment claims physical UART, DMA, or hardware qualification.

## Implementation evidence

The application uses real Zephyr kernel primitives:

- five statically defined threads: two producers, consumer, supervisor, telemetry
- bounded `k_msgq` producer/consumer pipeline
- `k_sem` startup synchronization
- `k_mutex` protected hub metrics
- separate `k_mutex` protected acquisition-driver state
- fixed-size sensor messages
- queue drop and high-watermark accounting
- software heartbeat watchdog logic
- deterministic vibration-producer stall injection
- deterministic simulated bus-fault injection
- bounded driver retry policy and integrity accounting

The application data path does not allocate from the heap.

## Evidence scope

The watchdog is a **software health supervisor**, not a hardware watchdog peripheral.
The I2C/SPI layer verifies simulated transaction contracts and software error
handling; it is not physical-bus validation. The evidence above does not establish
hard real-time guarantees, ISR latency, electrical behavior, physical sensor
accuracy, hardware watchdog behavior, board-level recovery, or safety certification.

## v0.3.1 — Bounded telemetry transport (PR branch)

Status: **hosted CI passed; maintainer review pending**.

Local verification performed before Zephyr integration:

- Host-side decoder: **9/9 Python unittest cases passed**.
- Decoder CLI successfully decoded the checked-in 19-byte golden frame.
- Transport queue/sink smoke test passed against a local Zephyr-kernel API shim with C11 warnings-as-errors.
- The shim smoke test covered eight-frame saturation, non-blocking -ENOSPC, queue high-watermark, one injected sink failure, and successful delivery of the following frame.

The local shim is not a substitute for Zephyr Twister. The PR adds five native_sim
ztest cases and a dedicated host-decoder CI job; hosted build, Twister, and
host-decoder results must pass before this milestone is considered verified.

No physical UART, DMA, board-level timing, or hardware behavior is claimed.

### Hosted PR validation — PR #8

| Gate | Result |
| --- | --- |
| Native simulator application build | PASS |
| Producer-stall injection build | PASS |
| Transient bus-fault injection build | PASS |
| Twister configurations | 3 / 3 passed |
| Twister test cases | 26 / 26 passed |
| Twister warnings | 0 |
| Host decoder unit tests | 9 / 9 passed |
| Golden-frame decoder CLI | PASS |

[GitHub Actions run #48105635401](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/48105635401)

No physical UART, DMA, board-level timing, or hardware behavior is claimed.
