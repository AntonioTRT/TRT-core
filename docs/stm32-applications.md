# STM32 multi-application workspace

One STM32CubeIDE project, one TRT-Core codebase, any number of applications. Each firmware
image contains TRT-Core plus exactly one application, chosen for the daughter board's hardware
ID (HWID). The HWID model and the update workflow are described in `hwid-and-firmware-update.md`.

## Architecture

```
TRT-core/
  trt-core/                       single TRT-Core implementation (never copied)
  boards/stm32/runtime/           STM32 adapter: trt_runtime_setup()/trt_runtime_poll(), HWID hook
  TRT-stm32/am modulation/        the single STM32CubeIDE project (CMake)
    CMakeLists.txt                compiles Sources/**/*.c + trt-core + boards/stm32/runtime
    Sources/
      main.c                      launcher only: app_init(); loop { app_loop(); }
      app_launcher.c              app_init/app_loop: reads HWID, starts and polls TRT-Core, calls the application
      app_selector.h              application IDs (= HWID) and ACTIVE_PROGRAM
      app_program.h               contract: program_name, program_init() / program_loop()
      hwid.h/.c                   reads the HWID from D3..D6 at boot
      app_time.h/.c               read-only microsecond time from the SysTick TRT starts
      programs/app_<HWID>_<name>.c  one file per application
```

Call flow: `main.c` -> `app_init()` = `hwid_read()` -> `trt_runtime_set_hwid()`, then
`trt_runtime_setup()`, then `program_init()`; `app_loop()` = `trt_runtime_poll()` then
`program_loop()`. TRT-Core and the HWID report are therefore present in every application
automatically, and the application never calls them.

## Applications

Naming: `app_<HWID, 4 digits>_<name>`. The application ID in `app_selector.h` equals the HWID of
the daughter board it drives, so the name alone tells the host which board the image belongs to.

| Name | ID / HWID | Behaviour |
|---|---|---|
| `app_0000_idle` | `APP_0000_IDLE` = 0 | No daughter board: TRT-Core only |
| `app_0001_blink` | `APP_0001_BLINK` = 1 | Development: toggles LD2 (PA5) every 500 ms |
| `app_0002_analog_family` | `APP_0002_ANALOG_FAMILY` = 2 | 500 Hz, 50 % pulse train on DAC1 / PA4 (3.3 V / 0 V) |
| `app_0003_keypad_family` | `APP_0003_KEYPAD_FAMILY` = 3 | Placeholder: TRT-Core only |
| `app_0004_encoder_family` | `APP_0004_ENCODER_FAMILY` = 4 | Placeholder: TRT-Core only |

Renamed from `program_idle`, `program_blink`, `program_pulse_train`.

## Selecting the application

`Sources/app_selector.h` defines an ID per application and `ACTIVE_PROGRAM`
(default `APP_0001_BLINK`). Three ways to select:

- `trt board update <address>`: reads the board's HWID and builds and flashes the matching
  application (see `hwid-and-firmware-update.md`).
- Command line: `trt build stm32 app_<HWID>_<name>` (CMake `-DACTIVE_PROGRAM=APP_<HWID>_<NAME>`),
  then `trt flash stm32`. It overrides the header.
- CubeIDE: edit the `ACTIVE_PROGRAM` line.

Each `app_<HWID>_<name>.c` is wrapped in `#if ACTIVE_PROGRAM == APP_<HWID>_<NAME>`, so exactly
one application is compiled; the rest compile to nothing. An application without a matching
define in `app_selector.h` fails to link (duplicate `program_name`) instead of silently building
the wrong one.

## Adding an application

1. Create `Sources/programs/app_<HWID>_<name>.c` defining `program_name` (the file name without
   extension; reported by ACTIVE_PROGRAM and compared with the HWID by `trt board update`),
   `program_init()` and `program_loop()` (see `app_program.h`), wrapped in
   `#if ACTIVE_PROGRAM == APP_<HWID>_<NAME>`.
2. Register: add `#define APP_<HWID>_<NAME> <HWID>` to `Sources/app_selector.h`.
3. Build with `trt build stm32 app_<HWID>_<name>`, or let `trt board update` pick it.

One application per HWID: the CLI refuses to update a board when two files claim the same HWID.
`main.c`, `CMakeLists.txt` and the TRT CLI need no edits: CMake globs `Sources/**/*.c` and the
CLI lists `Sources/programs/app_*.c`.

Rules: `program_loop()` must not block for more than a few ms; do not touch SysTick, SYSCLK,
USART2 or PA2/PA3 (TRT-Core owns them) or the HWID pins PB3, PB4, PB5, PB10; the TRT clock is only
valid if the runtime is polled at least once per second.

## Discovering applications

`trt list-programs stm32` lists every application, one per line, by scanning
`Sources/programs/app_<HWID>_<name>.c` (files not following the naming are ignored). It is read-only.

## Build and flash

`trt build stm32 <app>`:

1. Finds the CubeIDE project and checks the name against `Sources/programs/app_*.c`.
2. Configures `build/<app>/` with `cubeide-gcc.cmake`, `-DACTIVE_PROGRAM=APP_<HWID>_<NAME>`.
3. Builds (TRT-Core and the STM32 runtime are compiled from their single repo location).
4. Stores `artifacts/<app>/<app>.elf` and updates `artifacts/latest.json`. No flashing.

`trt flash stm32 [app]` flashes a stored artifact (the latest, or the named one) with
`STM32_Programmer_CLI -c port=SWD -w <elf> -v -rst` and never builds. The `-rst` resets the
board, so the new image starts immediately.

Tools: when `cmake`, `ninja`, `arm-none-eabi-gcc` or `STM32_Programmer_CLI` are not on `PATH`,
the CLI uses the copies bundled with STM32CubeIDE under `C:\ST\STM32CubeIDE_*`. No separate
install is needed on a machine with STM32CubeIDE.

`trt flash stm32 --platformio` is the unchanged legacy PlatformIO upload.
`build/` and `artifacts/` are git-ignored; CubeIDE keeps using `Debug/`.

Image size: about 62 KB of the 192 KB flash, 2.5 KB of the 20 KB RAM (`app_0002_analog_family`, Debug).

## Validation (NUCLEO-L073RZ, 2026-11-26)

All five applications build with the STM32CubeIDE 2.2.0 toolchain (GCC 14.3.1) with no warnings.
On the connected board: `app_0000_idle`, `app_0001_blink` and `app_0002_analog_family` were
flashed with `trt flash stm32`, reported by ACTIVE_PROGRAM, and observed over SWD (LD2 / PA5
toggling for blink; DAC1 data register alternating 0xFFF / 0x000 for the analog family).
`trt board update` was validated end to end; results in `hwid-and-firmware-update.md`.

Fixed during validation:

- `Stm32UartTransport::receive()` never cleared the USART overrun flag, so one byte arriving while the
  firmware was busy (e.g. sending the heartbeat) stopped all reception until reset: the board kept
  sending heartbeats but answered nothing. Receive errors are now cleared on every poll.

Fixed earlier the same day (the CLI build path had never been run):

- `CMakeLists.txt` passed the linker script as `../STM32L073RZTX_FLASH.ld`, which only resolves
  from CubeIDE's `Debug/`; it is now computed relative to the build directory, so `build/<app>/`
  links too.
- `SystemService` formatted BUILD_ID with `std::ostringstream`, which pulled the iostream/locale
  library (~140 KB) into the image and overflowed flash by ~39.5 KB. It now formats the digits by hand.

## Limitations

- The TRT USART2 transport sends blocking, so the 1 s heartbeat (~14 bytes) stretches one
  pulse by ~1.2 ms in `app_0002_analog_family`.
- Applications are selected at build time, one per firmware image.
- Board address and identity come from `boards/stm32/runtime/stm32_board_profile.h` (address 201,
  `am-modulation`), not the PlatformIO project's address 2. Every application shares this address and
  BUILD_ID 000001. A carrier Board ID (to select the board profile) is not implemented yet; see
  `hwid-and-firmware-update.md` for Board Address vs Board ID vs HWID vs Application ID.
