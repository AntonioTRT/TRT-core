# Platform status and cross-platform architecture

State of the repository today. For the wire format see `protocol-v0.1-wire-format.md`, for commands `commands-v0.1.md`, for heartbeat `event-system.md`, for STM32 applications `stm32-applications.md`, for HWID and the update workflow `hwid-and-firmware-update.md`.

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
| ACTIVE_PROGRAM | 0x000A | DATA, ASCII application name (NACK unsupported if none declared) |
| HWID | 0x000B | DATA, 2 bytes big-endian daughter-board hardware ID (opt-in: STM32 CubeIDE runtime only; NACK unsupported elsewhere) |

Where the values come from: UPTIME uses the millisecond clock the runtime already gives `HeartbeatService` (set on `BoardContext`); ACTIVE_PROGRAM is `BoardInfo::active_program` (Arduino: the upload project name; ESP32: `esp32_discovery`; STM32 CubeIDE: the `program_name` of the selected application; PlatformIO STM32 and the simulator: none, so unsupported). Build date/time are not available in TRT-Core and are not reported.

Exception: the PlatformIO STM32 runtime replaces STATUS with a version that reports WARNING when its queue overflowed or bytes were dropped. The simulator keeps its own PING (`DATA PONG`), INFO and STATUS, which its tests pin; it is not a hardware platform.

## Platform support

Terminology (see `hwid-and-firmware-update.md`): **board address** = the TRT communication address in every frame and CLI command (101, 201, 301; `board_id` / `kBoardId` in code); **Board ID** = carrier-board identifier, not implemented yet (planned: ADC resistor divider); **HWID** = daughter-board identifier read from ID pins; **Application ID** = installed application, `app_<HWID>_<name>`.

| Platform | Runtime | Board address | Build workflow | Flash workflow | Heartbeat | Hardware validation |
|---|---|---|---|---|---|---|
| Arduino Uno (AVR) | `boards/arduino/runtime` | set in `tools/upload.py` (101) | `tools/upload.py` (PlatformIO) | same step (upload) | Yes (`millis()`) | Uno flashed and answering through TRT-CLI (earlier milestone, before PING/INFO/STATUS moved into `SystemService`) |
| ESP32 | `boards/esp32/runtime` | 301 (profile header) | `tools/upload.py`, `BOARD = "esp32*"` | same step | Yes (`millis()`) | None recorded in these repositories |
| STM32 NUCLEO-L073RZ, CubeIDE | `boards/stm32/runtime` + `TRT-stm32/am modulation` | 201 (`stm32_board_profile.h`) | `trt build stm32 <app>` (CMake) or STM32CubeIDE | `trt flash stm32 [app]` (STM32CubeProgrammer) or CubeIDE; `trt board update <address>` selects by HWID | Yes (SysTick) | 2026-11-26 on COM9: all five applications built; idle, blink and analog family flashed and observed; HWID read; `trt board update` validated end to end; USART overrun lock-up found and fixed |
| STM32 NUCLEO-L073RZ, PlatformIO | `TRT-stm32/src` (own runtime, GPIO/DAC/LED capabilities) | 2 | `pio run -d TRT-stm32` | `trt flash stm32 --platformio` | Yes in current source (HAL tick) | COM20 board answers all six commands; it runs an older image (build 000000) that sends no heartbeat. The COM9 board ran such an image until 2026-11-26 (no HWID/ACTIVE_PROGRAM); it now runs the CubeIDE firmware |
| Simulator | `trt-core/simulator` | - | CMake | - | No | Protocol tests (`trt_tests`) |
| RP2040 | none | - | - | - | - | - |

Discovery (all hardware runtimes, from source): PING, FW_VERSION, BOARD_VERSION, INFO, STATUS, CAPABILITIES and BUILD_ID come from `SystemService`. Heartbeat: `HeartbeatService` emits HEARTBEAT (`0x9001`, FLAGS `0x02`) about once per second from `poll()` on all four hardware runtimes. Heartbeat has not been observed on hardware on any platform in this repository's record.

## Build and flash

- **Arduino / ESP32**: `python tools/upload.py` stages an isolated PlatformIO project under `.trt-build/<project>/` from the shared sources and uploads it; a `build_registry.csv` row is added after a successful build and upload. See `tools/README.md`.
- **STM32 applications** (CubeIDE project):
  - `trt list-programs stm32` lists the applications (`app_<HWID>_<name>`).
  - `trt build stm32 <app>` builds one with TRT-Core included and stores `artifacts/<app>/<app>.elf` plus `artifacts/latest.json`; it never flashes.
  - `trt flash stm32 [app]` flashes the latest (or the named) stored artifact with `STM32_Programmer_CLI`; it never builds.
  - `trt board update <address> [--check]` reads the board's HWID and installed application and, on mismatch, builds, flashes and verifies the matching application (`hwid-and-firmware-update.md`).
  - STM32CubeIDE builds the same project unchanged; the application is chosen by `ACTIVE_PROGRAM` in `Sources/app_selector.h`.
- **STM32 PlatformIO project**: `trt flash stm32 --platformio` builds and uploads `TRT-stm32`.
- Requirements: `cmake`, `arm-none-eabi-gcc` and `STM32_Programmer_CLI` for the CubeIDE path, on `PATH` or bundled with STM32CubeIDE under `C:\ST` (found automatically); PlatformIO plus a reachable platform download (corporate networks need `truststore`) for the PlatformIO paths.

## STM32 application workflow

One CubeIDE project (`TRT-stm32/am modulation`), one TRT-Core. `main.c` is a launcher; `app_launcher.c` reads the HWID, then starts and polls TRT-Core for every application; each application is `Sources/programs/app_<HWID>_<name>.c` implementing `program_init()` / `program_loop()`, and its ID equals the HWID of the daughter board it drives. Applications today: `app_0000_idle`, `app_0001_blink`, `app_0002_analog_family`, `app_0003_keypad_family` and `app_0004_encoder_family` (the last two are placeholders). Details and the procedure to add one: `stm32-applications.md`; HWID and update workflow: `hwid-and-firmware-update.md`.

## Host side (TRT-CLI)

Read-only queries: `trt board <id|version|build-id|revision|name|type|runtime|active-program|hwid|uptime|transport> <address>` - see `cli-reference.md` in TRT-CLI. `transport` is answered by the host; the rest ask the board and report "unsupported" (exit code 2) when the firmware predates the query.

`trt boards`, `trt discover` and `trt board info <address>` show the same status per board: name, firmware + build, installed application, HWID `read / expected` (e.g. `0010 / 0010`) and `MATCH` / `MISMATCH` / `NO HWID` / `NO APP`, with the `trt board update <address>` hint on a mismatch; `board info` adds port, revision, protocol, serial and capabilities (`hwid-and-firmware-update.md`). `trt discover` / `trt boards` probe each serial port. The first probe sends PING and INFO (named `_probe_stm32` but protocol-generic); if it fails, a second probe uses BOARD_VERSION, FW_VERSION, CAPABILITIES and BUILD_ID. Boards that predate PING/INFO/STATUS in `SystemService` are found by the second probe, and report revision `-` and the build ID as serial; reflashed boards are found by the first. `trt listen` and `trt board listen <address>` print HEARTBEAT events; request/response commands skip event frames.

## Not verified

The shared `SystemService` changes (PING, INFO, STATUS, UPTIME, RUNTIME, ACTIVE_PROGRAM, HWID, INFO family field, BUILD_ID formatting without `std::ostringstream`) are compiled and run on the STM32 CubeIDE target only (ARM GCC from STM32CubeIDE, 2026-11-26). They have not been compiled for the Uno, ESP32 or the simulator: the development machine has no host or AVR C++ compiler outside PlatformIO. In particular the Uno handler table (4 -> 12 entries) and the simulator error mapping are unverified. Re-measure Uno RAM/flash, rebuild each platform, reflash, and re-run `trt discover` and `trt stm32 test`.
