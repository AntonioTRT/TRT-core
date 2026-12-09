# Platform status and cross-platform architecture

> Version 1.0.0 milestone (2026-11-26): STM32 validated end to end (HWID, modes, `trt board update`, MATCH / MISMATCH). Arduino Uno was validated on hardware at the 2026-09-08 milestone; its current runtime (Base Mode, HWID, and the I2C chaining slave side, see `chaining.md`) is implemented in source but has no recorded hardware re-validation (see the per-platform table and the compile note at the end of this document). ESP32 is not yet on the mode architecture; see `release-1.0-readiness.md`.

State of the repository today. For the wire format see `protocol-v0.1-wire-format.md`, for commands `commands-v0.1.md`, for heartbeat `event-system.md`, for the mode architecture `modes.md`, for STM32 modes `stm32-modes.md`, for HWID and the update workflow `hwid-and-firmware-update.md`, for the Version 1.0.0 milestone and its reservations `release-1.0-readiness.md`.

## Architecture overview

```
TRT-CLI (host)  <-- serial, TRT V0.1 frames -->  board runtime  -->  shared TRT-Core (trt-core/)
```

- **One TRT-Core** (`trt-core/`): parser, encoder, dispatcher/registry, `BoardContext`, capabilities, modules, `SystemService`, `HeartbeatService`. It is compiled in place by every target; nothing is copied or forked. The only variation is the compile-time feature set (`TRT_HAS_STL`, `TRT_HAS_DYNAMIC_MEMORY`, `TRT_HAS_MODULES`, `TRT_MAX_FRAME_SIZE`): STL path for ESP32, STM32 and the simulator, static-memory path for Arduino Uno.
- **One protocol**: every hardware runtime uses the same `Frame`, `ProtocolParser`/`ProtocolEncoder`, command and response IDs, and `SystemService`. There are no per-platform command variants.
- **Platform-specific code** lives in `boards/<family>/runtime/`: the `ITransport` (serial/UART), a millisecond clock handed to `HeartbeatService`, the board profile (ID, type, name, revision, firmware version, build ID), capability registration, and the `trt_runtime_setup()` / `trt_runtime_poll()` entry points.
- **Known duplication**: each runtime has its own copy of the byte-to-frame state machine (`accept_byte`, `process_frame`, `send_result`, `error_identifier`) in `arduino_frame_runtime.cpp`, `esp32_frame_runtime.cpp`, `stm32_frame_runtime.cpp` and `TRT-stm32/src/stm32_runtime.cpp`. The copies are functionally identical (sync `0xAA 0x55`, 14-byte overhead, ACK/DATA/NACK mapping, CRC `0x0000`); they differ only by the STL / static-buffer branches. They are not protocol variants, but a fix must be applied to every copy. `boards/arduino/mega/` is an older, unused copy of the Arduino runtime without heartbeat; no build path stages it.

## Shared commands

`SystemService` registers all V0.1 mandatory commands once, and every runtime calls it, so the replies are identical on every platform:

| Command | ID | Reply |
|---|---|---|
| PING | 0x0001 | ACK (0x8001), no payload |
| FW_VERSION | 0x0002 | DATA, 3 bytes major/minor/patch |
| BOARD_VERSION | 0x0003 | DATA, revision string |
| INFO | 0x0004 | DATA, field tuples: board name (field 0x01), revision, firmware version, protocol version, serial (= board name, as a deterministic placeholder), board family (field 0x06) |
| STATUS | 0x0005 | DATA, 1 byte, READY |
| CAPABILITIES | 0x0006 | DATA, count + 16-bit capability IDs |
| BUILD_ID | 0x0007 | DATA, six ASCII digits |
| UPTIME | 0x0008 | DATA, 4 bytes big-endian ms since boot (NACK unsupported if the runtime supplies no clock) |
| RUNTIME | 0x0009 | DATA, 1 byte, 0x01 RUNNING |
| ACTIVE_MODE | 0x000A | DATA, ASCII mode name `mode_<ID>_<name>` (formerly ACTIVE_PROGRAM; NACK unsupported if none declared) |
| HWID | 0x000B | DATA, 2 bytes big-endian daughter-board hardware ID (STM32 CubeIDE and Arduino runtime; NACK unsupported if the Arduino pin sample is unstable) |

Where the values come from: UPTIME uses the millisecond clock the runtime already gives `HeartbeatService` (set on `BoardContext`); ACTIVE_MODE is `BoardInfo::active_mode` (STM32 CubeIDE: the `mode_name` of the compiled mode; Arduino: the selected `mode_<ID>_<name>`; ESP32: `esp32_discovery`, which is not a standard mode name, so the CLI shows `NO MODE`; PlatformIO STM32 and the simulator: none, so unsupported). Build date/time are not available in TRT-Core and are not reported.

Exception: the PlatformIO STM32 runtime replaces STATUS with a version that reports WARNING when its queue overflowed or bytes were dropped. The simulator keeps its own PING (`DATA PONG`), INFO and STATUS, which its tests pin; it is not a hardware platform.

## Platform support

Terminology (see `hwid-and-firmware-update.md`): **board address** = the TRT communication address in every frame and CLI command (101, 201, 301; `board_id` / `kBoardId` in code); **Board ID** = carrier-board identifier, not implemented yet (planned: ADC resistor divider); **HWID** = daughter-board identifier read from ID pins; **Mode ID** = installed mode, `mode_<ID>_<name>` (= the HWID it expects; `modes.md`).

| Platform | Runtime | Board address | Build workflow | Flash workflow | Heartbeat | Hardware validation |
|---|---|---|---|---|---|---|
| Arduino Uno (AVR) | `boards/arduino/runtime` | set in `tools/upload.py` (101) | `trt build arduino <mode>` (PlatformIO) | `trt flash arduino uno [mode]` (upload stored build) | Yes (`millis()`) | Source implemented; not yet re-built or re-validated on hardware with the mode/HWID path |
| ESP32 | `boards/esp32/runtime` | 301 (profile header) | `tools/upload.py`, `BOARD = "esp32*"` | same step | Yes (`millis()`) | None recorded in these repositories |
| STM32 NUCLEO-L073RZ, CubeIDE | `boards/stm32/runtime` + `TRT-stm32/am modulation` | 201 (`stm32_board_profile.h`) | `trt build stm32 <mode>` (CMake) or STM32CubeIDE | `trt flash stm32 [mode]` (STM32CubeProgrammer) or CubeIDE; `trt board update <address>` selects by HWID | Yes (SysTick) | 2026-11-26 on COM9: all five applications built; idle, blink and analog family flashed and observed; HWID read; `trt board update` validated end to end; USART overrun lock-up found and fixed |
| STM32 NUCLEO-L073RZ, PlatformIO | `TRT-stm32/src` (own runtime, GPIO/DAC/LED capabilities) | 2 | `pio run -d TRT-stm32` | `trt flash stm32 --platformio` | Yes in current source (HAL tick) | COM20 board answers all six commands; it runs an older image (build 000000) that sends no heartbeat. The COM9 board ran such an image until 2026-11-26 (no HWID/ACTIVE_MODE); it now runs the CubeIDE firmware |
| Simulator | `trt-core/simulator` | - | CMake | - | No | Protocol tests (`trt_tests`) |
| RP2040 | none | - | - | - | - | - |

Discovery (all hardware runtimes, from source): PING, FW_VERSION, BOARD_VERSION, INFO, STATUS, CAPABILITIES and BUILD_ID come from `SystemService`. Heartbeat: `HeartbeatService` emits HEARTBEAT (`0x9001`, FLAGS `0x02`) about once per second from `poll()` on all four hardware runtimes. Heartbeat has not been observed on hardware on any platform in this repository's record.

## Build and flash

- **Arduino**: `trt list-modes arduino`, `trt build arduino <mode>`, and `trt flash arduino uno [mode]` use `tools/upload.py` to stage the shared runtime. Flash uploads the previously built project; a `build_registry.csv` row is added only after successful upload. See `boards/arduino/README.md`.
- **ESP32**: `python tools/upload.py` stages its existing sketch/runtime and uploads it; mode selection and HWID are not implemented. See `tools/README.md`.
- **STM32 modes** (CubeIDE project):
  - `trt list-modes stm32` lists the modes (`mode_<ID>_<name>`).
  - `trt build stm32 <mode>` builds one with TRT-Core included and stores `artifacts/<mode>/<mode>.elf` plus `artifacts/latest.json`; it never flashes.
  - `trt flash stm32 [mode]` flashes the latest (or the named) stored artifact with `STM32_Programmer_CLI`; it never builds.
  - `trt board update <address> [--check]` reads the board's HWID and installed mode and, on mismatch, builds, flashes and verifies the matching mode (`hwid-and-firmware-update.md`).
  - STM32CubeIDE builds the same project unchanged; the mode is chosen by `ACTIVE_MODE` in `Sources/mode_selector.h`.
- **STM32 PlatformIO project**: `trt flash stm32 --platformio` builds and uploads `TRT-stm32`.
- Requirements: `cmake`, `arm-none-eabi-gcc` and `STM32_Programmer_CLI` for the CubeIDE path, on `PATH` or bundled with STM32CubeIDE under `C:\ST` (found automatically); PlatformIO plus a reachable platform download (corporate networks need `truststore`) for the PlatformIO paths.

## Modes

Every image is TRT-Core + Base Mode + one mode; mode IDs equal the daughter-board HWID family codes of `TRT_CHAINING_SPEC_v0.1` (D-09) and are common to all platforms (`modes.md`). On STM32 (`TRT-stm32/am modulation`) `main.c` is a launcher; `mode_launcher.c` reads the HWID, starts and polls TRT-Core (Base Mode) and calls the mode; each mode is `Sources/modes/mode_<ID>_<name>.c` implementing `mode_init()` / `mode_loop()`. Arduino now uses the same standard mode names in `TRT-arduino/modes/` and its existing sketch wrapper, with `setup()` / `loop()` as the mode lifecycle; the first Base Mode and stable D3..D6 HWID read are implemented in source but need target validation. ESP32 does not have the mode layout or HWID yet. Details and the procedure to add a STM32 mode: `stm32-modes.md`; HWID and update workflow: `hwid-and-firmware-update.md`.

## Host side (TRT-CLI)

Read-only queries: `trt board <id|version|build-id|revision|name|type|runtime|mode|hwid|uptime|transport> <address>` - see `docs/cli-reference.md` in the TRT-CLI repository. `transport` is answered by the host; the rest ask the board and report "unsupported" (exit code 2) when the firmware predates the query.

`trt boards`, `trt discover` and `trt board info <address>` show the same status per board: name, firmware + build, installed mode, HWID `read / expected` (e.g. `0010 / 0010`) and `MATCH` / `MISMATCH` / `NO HWID` / `NO MODE`, with the `trt board update <address>` hint on a mismatch; `board info` adds port, revision, protocol, serial and capabilities (`hwid-and-firmware-update.md`). `trt discover` / `trt boards` probe each serial port. The first probe sends PING and INFO (named `_probe_stm32` but protocol-generic); if it fails, a second probe uses BOARD_VERSION, FW_VERSION, CAPABILITIES and BUILD_ID. Boards that predate PING/INFO/STATUS in `SystemService` are found by the second probe, and report revision `-` and the build ID as serial; reflashed boards are found by the first. `trt listen` and `trt board listen <address>` print HEARTBEAT events; request/response commands skip event frames.

## Not verified

The shared `SystemService` changes (PING, INFO, STATUS, UPTIME, RUNTIME, ACTIVE_MODE, HWID, INFO family field, BUILD_ID formatting without `std::ostringstream`) are compiled and run on the STM32 CubeIDE target only (ARM GCC from STM32CubeIDE, 2026-11-26). They have not been compiled for the Uno, ESP32 or the simulator: the development machine has no host or AVR C++ compiler outside PlatformIO. In particular the Uno handler table (4 -> 12 entries) and the simulator error mapping are unverified. Re-measure Uno RAM/flash, rebuild each platform, reflash, and re-run `trt discover` and `trt stm32 test`.
