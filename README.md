# TRT-Core

TRT-Core is the portable firmware runtime of **TRT (Tool Runtime Terminal)**. It runs on every TRT
board, answers the TRT protocol from the host CLI (TRT-CLI), reports the board's identity, its
daughter-board HWID and its installed mode, and emits a heartbeat.

**Status: Version 1.0.0 milestone (2026-11-26).** First validated platform state: HWID reporting,
mode architecture, mismatch detection and the host-driven firmware update, validated end to end on an
STM32 NUCLEO-L073RZ. Reservations (Base Mode fallback, Arduino/ESP32 mode architecture, CRC16,
per-build versioning, ...) are listed in [docs/release-1.0-readiness.md](docs/release-1.0-readiness.md).

## Platform status

| Platform | State |
|---|---|
| STM32 (NUCLEO-L073RZ, L476RG) | Implemented and validated: HWID, modes, MISMATCH detection, firmware update, I2C chaining |
| Arduino (Uno) | Implemented and validated: runtime, heartbeat, Base Mode and HWID, I2C chaining slave; no mode-update via CLI |
| ESP32 | Runtime exists; mode/HWID integration planned, not validated |
| Board ID, CRC16, Base Mode fallback on MISMATCH | Planned |

Details: [docs/platform-status.md](docs/platform-status.md).

## Concepts

| Term | Meaning |
|---|---|
| Board Address | TRT communication address in every frame and CLI command (101, 201, 301). Not a hardware identifier. |
| Board ID | Future carrier-board identifier (ADC resistor divider). Not implemented. |
| HWID | 4-bit daughter-board family code read at boot. Determines the mode that must be installed. |
| Mode | `mode_<ID>_<name>`, mode ID = HWID code, common to all platforms. `mode_0000_base` = Base Mode, the recovery / maintenance runtime present in every image. |

Workflow on the host: `trt discover` -> `trt boards` (shows `HWID 0010 / 0010  MATCH`) ->
`trt board update <address>` when a board shows MISMATCH -> `trt listen` (heartbeat).

## Repository layout

| Path | Content |
|---|---|
| `trt-core/` | The shared runtime: protocol parser/encoder, dispatcher, `SystemService`, `HeartbeatService`, board context, capabilities, modules, simulator, tests |
| `boards/<family>/runtime/` | Platform adapters (transport, clock, board profile): `stm32`, `arduino`, `esp32` |
| `TRT-stm32/am modulation/` | STM32CubeIDE project with all modes (`Sources/modes/mode_<ID>_<name>.c`) |
| `TRT-stm32/src/` | Legacy PlatformIO STM32 project (address 2) |
| `TRT-arduino/` | Arduino sketches and third-party libraries; built and uploaded with `tools/upload.py` |
| `tools/` | `upload.py` (Arduino / ESP32 build and upload) |
| `docs/` | Technical documentation (English) |

## Documentation

- [docs/modes.md](docs/modes.md) - mode table (aligned to the HWID codes), Base Mode, mismatch behaviour, status LED, cross-platform rules
- [docs/hwid-and-firmware-update.md](docs/hwid-and-firmware-update.md) - terminology, HWID, MATCH / MISMATCH display, `trt board update`, validation
- [docs/stm32-modes.md](docs/stm32-modes.md) - STM32 project layout, build and flash
- [docs/platform-status.md](docs/platform-status.md) - per-platform status, shared commands
- [docs/command-identifiers.md](docs/command-identifiers.md), [docs/protocol-v0.1-wire-format.md](docs/protocol-v0.1-wire-format.md) - protocol
- [docs/addressing.md](docs/addressing.md) - TRT address model (frozen: x01 standalone, x02-x09 chained), runtime role and transport
- [docs/chaining.md](docs/chaining.md) - board chaining over I2C: two NUCLEO boards (discovery, address assignment, commands to 202 through 201, BEAT, `trt listen-verbose`)
- [docs/README.md](docs/README.md) - full index with the status of every document
- [docs/release-1.0-readiness.md](docs/release-1.0-readiness.md) - milestone evidence, reservations, next phase

Onboarding documentation (Spanish) and the system deliverables (requirements, architecture, HWDD,
SWDD, test plan, chaining specification with the HWID code table) live in the `trt_docs` repository.
