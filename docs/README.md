# TRT-Core documentation index

Status legend: **ACTIVE** implemented and used; **LEGACY** older, kept for compatibility;
**OBSOLETE** replaced, kept in `archive/` for traceability; **PLANNED** not implemented yet.

## Platform, modes, HWID, chaining

| Doc | Status | Topic |
|---|---|---|
| [modes.md](modes.md) | ACTIVE | Mode architecture, Base Mode, HWID codes, mismatch behaviour |
| [hwid-and-firmware-update.md](hwid-and-firmware-update.md) | ACTIVE | HWID, MATCH / MISMATCH, `trt board update` |
| [stm32-modes.md](stm32-modes.md) | ACTIVE | STM32 project layout, build, flash |
| [platform-status.md](platform-status.md) | ACTIVE | Per-platform status (STM32, Arduino, ESP32) |
| [addressing.md](addressing.md) | ACTIVE | Address model, runtime roles, transports (frozen) |
| [chaining.md](chaining.md) | ACTIVE (Phase 1 + one-hop Phase 2); later phases PLANNED | Chaining over I2C |
| [release-1.0-readiness.md](release-1.0-readiness.md) | ACTIVE | 1.0.0 milestone evidence and open reservations |
| [development-environment.md](development-environment.md) | ACTIVE | Toolchain and `tools/upload.py` setup |

## Protocol

| Doc | Status | Topic |
|---|---|---|
| [protocol.md](protocol.md), [protocol-integration.md](protocol-integration.md) | ACTIVE | V0.1 specification and integration |
| [protocol-v0.1-wire-format.md](protocol-v0.1-wire-format.md) | ACTIVE | Frame format |
| [command-identifiers.md](command-identifiers.md), [commands-v0.1.md](commands-v0.1.md) | ACTIVE | Commands |
| [response-model.md](response-model.md), [error-model.md](error-model.md) | ACTIVE | Responses and errors |
| [host-communication.md](host-communication.md), [event-system.md](event-system.md) | ACTIVE | Commands vs events, heartbeat |

## Runtime architecture and porting

| Doc | Status | Topic |
|---|---|---|
| [architecture.md](architecture.md), [execution-model.md](execution-model.md), [state-machine.md](state-machine.md), [services.md](services.md), [capabilities.md](capabilities.md) | ACTIVE | Runtime design |
| [configuration.md](configuration.md) | ACTIVE (defaults) / PLANNED (persistent config, host API) | Configuration |
| [modules.md](modules.md) | ACTIVE (framework) / PLANNED (module families) | Modules |
| [portability.md](portability.md), [porting-guide.md](porting-guide.md), [boards.md](boards.md) | ACTIVE | Porting to a board family |
| [simulator.md](simulator.md) | ACTIVE | Simulator |

## Archive (OBSOLETE, historical)

| Doc | Replaced by |
|---|---|
| [archive/stm32-com20-validation.md](archive/stm32-com20-validation.md) | hwid-and-firmware-update.md, platform-status.md |
| [archive/firmware-v0.1-roadmap.md](archive/firmware-v0.1-roadmap.md) | platform-status.md |
| [archive/protocol-readiness-checklist.md](archive/protocol-readiness-checklist.md) | protocol.md |
| [archive/stm32-trt-integration-plan.md](archive/stm32-trt-integration-plan.md) | stm32-modes.md |

## Other READMEs

| Path | Status |
|---|---|
| [../README.md](../README.md), [../trt-core/README.md](../trt-core/README.md), `trt-core/simulator`, `trt-core/tests`, `TRT-simulator` | ACTIVE |
| `boards/stm32`, `boards/arduino`, `boards/simulator`, `TRT-arduino` | ACTIVE (TRT-arduino also holds legacy sketches) |
| `boards/esp32` | ACTIVE (discovery only); mode/HWID/chaining PLANNED |
| `boards/rp2040`, `TRT-esp32` | PLANNED |
| `TRT-stm32/README.md` | LEGACY (PlatformIO project; current flow is `TRT-stm32/am modulation`) |
| `tools/README.md` | ACTIVE / LEGACY (sketch upload without `--mode`) |
