# Embedded RTOS Sensor Hub

[![CI](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/workflows/ci.yml/badge.svg)](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/workflows/ci.yml)
[![Zephyr](https://img.shields.io/badge/Zephyr-4.4.2-6b4eff)](https://github.com/zephyrproject-rtos/zephyr/releases/tag/v4.4.2)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

[**Portfolio**](https://github.com/tahazarif10) · [**Resume**](https://github.com/tahazarif10/tahazarif10/blob/main/RESUME.md) · [**Evidence**](https://github.com/tahazarif10/tahazarif10/blob/main/EVIDENCE.md) · [**LinkedIn**](https://www.linkedin.com/in/taha-zarif-bba94b397/) · [**Zephyr upstream PR**](https://github.com/zephyrproject-rtos/zephyr/pull/118636)

**An evidence-driven Zephyr RTOS sensor-hub project built around bounded resources, deterministic failure handling, and native simulation before hardware claims.**

## Why this repository exists

The project demonstrates embedded/RTOS engineering as explicit contracts rather than a happy-path demo: bounded queues, static threads, synchronization, health supervision, bus retry policy, integrity checks, fault injection, and reproducible Twister tests.

Physical I2C/SPI timing, sensor accuracy, ISR latency, hardware-watchdog behavior, and safety certification remain intentionally out of scope until measured on real hardware.

## Current status

**v0.2 driver boundary and bus-fault recovery — complete**  
**v0.3 standalone frame codec — complete**  
**v0.3.1 bounded telemetry transport — hosted CI passed (26/26 Twister cases); maintainer review pending**

Verified engineering scope:

- five statically defined Zephyr threads
- bounded `k_msgq` sample pipeline and a separate eight-frame telemetry queue
- startup synchronization with `k_sem` and semaphore-driven telemetry wakeup
- shared metrics protected by `k_mutex`
- software heartbeat watchdog for stale-sensor detection
- explicit queue-drop and queue high-watermark accounting
- abstract bus read interface between producer threads and sensor data
- simulated **I2C-style** temperature transaction contract
- simulated **SPI-style** vibration transaction contract
- bounded retry policy with transfer/retry/failure metrics
- per-sensor sequence continuity validation with resynchronization
- timestamp-regression rejection without poisoning the later valid baseline
- deterministic producer-stall and transient bus-fault injection
- 21/21 existing v0.3 codec baseline Twister cases; v0.3.1 adds five transport regression cases (full PR CI pending)
- GitHub Actions verification on the PR and merged `main`
- fixed-size application messages and no application data-path heap allocation

## Architecture

```text
                           simulated bus boundary
                         ┌──────────────────────────┐
temperature producer ───>│ I2C-style read + retry  │─┐
vibration producer ─────>│ SPI-style read + retry  │─┼─> bounded k_msgq
                         └──────────────────────────┘ │
                                                     v
                                                  consumer
                                                     │
                              ┌──────────────────────┴───────────────────┐
                              v                                          v
                    protected telemetry                       heartbeat supervisor
                              │
                              v
                   bounded telemetry k_msgq
                              │
                              v
                  simulated UART-style byte sink
                              │
                              v
                   transport counters/reporter
```

The I2C/SPI layer is deliberately simulated and testable. It establishes driver contracts and error handling without claiming physical electrical, timing, or peripheral behavior.

The watchdog remains a **software health supervisor**; a hardware watchdog peripheral is not claimed.

## Build

The repository is a west manifest repository pinned to Zephyr **v4.4.2**.

```bash
python -m pip install west
west init -l .
west update
west zephyr-export
west build -b native_sim -s . -d build/app
```

Run the regression suite:

```bash
west twister -T tests -p native_sim --inline-logs
python3 -m unittest discover -s tests/host -v
python3 scripts/decode_telemetry_frame.py "$(cat tests/fixtures/telemetry_v1.hex)"
```

## Fault injection

Producer-stall build:

```bash
west build -b native_sim -s . -d build/stall -- \
  -DCONFIG_SENSOR_HUB_INJECT_STALL=y
```

Transient bus-fault build:

```bash
west build -b native_sim -s . -d build/bus-fault -- \
  -DCONFIG_SENSOR_HUB_INJECT_BUS_FAULT=y \
  -DCONFIG_SENSOR_HUB_BUS_FAULT_ATTEMPTS=2
```

The bus-fault fixture injects bounded read failures into the simulated vibration bus so retry and recovery behavior is exercised deterministically.

## Hosted evidence

### v0.1

- [PR #1](https://github.com/tahazarif10/embedded-rtos-sensor-hub/pull/1)
- [PR CI #34406892562](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34406892562) — success
- merge commit `efcb16c30a110c5bb8644c36e193bb856493e60d`
- [merged-main CI #34407100161](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34407100161) — success

### v0.2

- [PR #3](https://github.com/tahazarif10/embedded-rtos-sensor-hub/pull/3)
- [PR CI #34493289155](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34493289155) — success
- merge commit `156903b57eb5525849094a76ca851349a9b0fc34`
- [merged-main CI #34493673687](https://github.com/tahazarif10/embedded-rtos-sensor-hub/actions/runs/34493673687) — success
- Twister: **12/12 executed test cases passed** on `native_sim/native`

## Related upstream work

A separate documentation-correctness contribution to the upstream Zephyr project has been **merged**:

- [Zephyr RTOS PR #118636 — Bluetooth: HCI: clarify pairing error scope](https://github.com/zephyrproject-rtos/zephyr/pull/118636)

The contribution clarifies the BR/EDR-only scope of Bluetooth HCI status `0x29` in public API/test documentation. It is a documentation/specification correctness fix and does not claim a runtime Bluetooth implementation change.

## Evidence policy

All timing and behavior claims in this repository are scoped to the checked-in Zephyr/native-simulation configuration. Hardware latency, interrupt response, physical sensor accuracy, hardware-watchdog behavior, physical I2C/SPI behavior, and safety certification remain out of scope until measured on actual hardware.

See [Architecture](docs/ARCHITECTURE.md), [Telemetry Frame Format](docs/TELEMETRY_FRAME.md), [Telemetry Transport](docs/TELEMETRY_TRANSPORT.md), [Verification](docs/VERIFICATION.md), [Roadmap](docs/ROADMAP.md), and the cross-portfolio [Engineering Evidence](https://github.com/tahazarif10/tahazarif10/blob/main/EVIDENCE.md).

## Related portfolio work

- [robotics-control-core](https://github.com/tahazarif10/robotics-control-core) — deterministic C++20 robotics navigation/control core.
- [ros2-autonomous-mobile-robot](https://github.com/tahazarif10/ros2-autonomous-mobile-robot) — ROS 2/Nav2 integration, replay, observability, and fault-injection work.

## License

Apache-2.0.
