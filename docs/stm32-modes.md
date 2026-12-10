# STM32 modes workspace

One STM32CubeIDE project, one TRT-Core codebase, all TRT standard modes. Each firmware image is
TRT-Core + Base Mode + one mode, chosen for the daughter board's hardware ID (HWID). The mode
architecture is described in `modes.md`; HWID and the update workflow in `hwid-and-firmware-update.md`.

## Layout

```
TRT-core/
  trt-core/                         single TRT-Core implementation (never copied)
  boards/stm32/runtime/             STM32 adapter: trt_runtime_setup()/trt_runtime_poll(), HWID and mode hooks
  TRT-stm32/am modulation/          the single STM32CubeIDE project (CMake)
    CMakeLists.txt                  compiles Sources/**/*.c + trt-core + boards/stm32/runtime
    Sources/
      main.c                        launcher_init(); loop { launcher_loop(); }
      launcher.h, mode_launcher.c   reads HWID, starts and polls TRT-Core (Base Mode), calls the mode
      mode_selector.h               standard mode IDs (= HWID) and ACTIVE_MODE
      mode.h                        contract: mode_name, mode_init() / mode_loop()
      hwid.h/.c                     reads the HWID from D3..D6 at boot
      mode_time.h/.c                read-only microsecond time from the SysTick TRT starts
      modes/mode_<ID>_<name>.c      one file per mode
```

Call flow: `main.c` -> `launcher_init()` = `hwid_read()` -> `trt_runtime_set_hwid()`,
`trt_runtime_set_active_mode(mode_name)`, `trt_runtime_setup()` (Base Mode), then `mode_init()`;
`launcher_loop()` = `trt_runtime_poll()` then `mode_loop()`. Base Mode is therefore present in every
image and the mode never calls TRT-Core.

## Modes

| File | Macro = mode ID = HWID | Behaviour on STM32 |
|---|---|---|
| `mode_0000_base.c` | `MODE_0000_BASE` = 0 | Base Mode alone (no daughter board) |
| `mode_0002_analog.c` | `MODE_0002_ANALOG` = 2 | 500 Hz, 50 % pulse train on DAC1 / PA4 (3.3 V / 0 V) |
| `mode_0003_keypad.c` | `MODE_0003_KEYPAD` = 3 | Placeholder: Base Mode only |
| `mode_0004_encoder.c` | `MODE_0004_ENCODER` = 4 | Placeholder |
| `mode_0005_display_i2c.c` | `MODE_0005_DISPLAY_I2C` = 5 | Placeholder (OLED) |
| `mode_0006_display_spi.c` | `MODE_0006_DISPLAY_SPI` = 6 | Placeholder (TFT) |
| `mode_0007_led.c` | `MODE_0007_LED` = 7 | Placeholder (addressable LED) |
| `mode_0016_siggen.c` | `MODE_0016_SIGGEN` = 16 | Experimental, L476RG only: signal generator (DAC1 + encoder). ID outside the HWID range: never chosen by `trt board update`; `trt build stm32 mode_0016_siggen` |
| `mode_0009_neopixel.c` | `MODE_0009_NEOPIXEL` = 9 | Experimental, L476RG only: WS2812 matrix (TIM1 + DMA) |
| `mode_0010_digitalread.c` | `MODE_0010_DIGITALREAD` = 10 | Experimental, L476RG only: button-triggered input capture, MODULE_EVENT |
| `mode_0011_pwmgen.c` | `MODE_0011_PWMGEN` = 11 | Experimental, L476RG only: potentiometer PWM, MODULE_EVENT |
| `mode_0013_ledctl.c` | `MODE_0013_LEDCTL` = 13 | Experimental, L476RG only: LD2 controlled by host commands, state kept across resets (`modes.md`) |
| `mode_0012_blink.c` | `MODE_0012_BLINK` = 12 | Blink / test (experimental HWID `1100`, never in production): toggles LD2 (PA5) every 500 ms |
| `mode_0008_analog_read.c` | `MODE_0008_ANALOG_READ` = 8 | HWID `1000`: reads A0 (PA0) with the ADC (12-bit, 0..4095) into `analog_a0_value` and publishes it: `trt board read <address> A0`. NUCLEO-L073RZ (ADC_IN0) and NUCLEO-L476RG (ADC1_IN5). HWID 8 is still listed as a reserved family in D-09 / `modes.md` |

History: `program_idle/blink/pulse_train` -> `app_0000_idle`, `app_0001_blink`,
`app_0002_analog_family` -> the names above. A board still running an `app_*` image shows
`NO MODE` in `trt boards`; `trt board update` replaces it.

## Selecting the mode

`Sources/mode_selector.h` defines the mode IDs and `ACTIVE_MODE` (default `MODE_0012_BLINK`).

- `trt board update <address>`: reads the board's HWID, builds and flashes the matching mode, verifies it.
- `trt build stm32 mode_<ID>_<name>` (CMake `-DACTIVE_MODE=MODE_<ID>_<NAME>`), then `trt flash stm32`.
- CubeIDE: edit the `ACTIVE_MODE` line.

Each `mode_<ID>_<name>.c` is wrapped in `#if ACTIVE_MODE == MODE_<ID>_<NAME>`, so exactly one mode
is compiled. A mode file without a matching define in `mode_selector.h` fails to link (duplicate
`mode_name`) instead of silently building the wrong one.

## Adding a mode

1. Use the next standard ID from `modes.md` (IDs are shared by all platforms; agree on new ones there first).
2. Create `Sources/modes/mode_<ID>_<name>.c` defining `mode_name` (the file name without extension),
   `mode_init()` and `mode_loop()` (see `mode.h`), wrapped in `#if ACTIVE_MODE == MODE_<ID>_<NAME>`.
3. Add `#define MODE_<ID>_<NAME> <ID>` to `Sources/mode_selector.h`.
4. Build with `trt build stm32 mode_<ID>_<name>`, or let `trt board update` pick it.

`main.c`, `CMakeLists.txt` and the CLI need no edits: CMake globs `Sources/**/*.c` and the CLI lists
`Sources/modes/mode_*.c`.

Rules: `mode_loop()` must not block for more than a few ms; do not touch SysTick, SYSCLK, USART2 or
PA2/PA3 (TRT-Core owns them), the HWID pins PB3, PB4, PB5, PB10, or I2C1 on PB8/PB9 (D15/D14, chain
port; see `chaining.md`, or set `kChainEnabled = false` in the board profile); the TRT clock is only valid if
the runtime is polled at least once per second.

## Build and flash

`trt list-modes stm32` lists the modes. `trt build stm32 <mode>`:

1. Finds the CubeIDE project and checks the name against `Sources/modes/mode_*.c`.
2. Configures `build/<mode>/` with `cubeide-gcc.cmake`, `-DACTIVE_MODE=MODE_<ID>_<NAME>`.
3. Builds (TRT-Core and the STM32 runtime are compiled from their single repo location).
4. Stores `artifacts/<mode>/<mode>.elf` and updates `artifacts/latest.json`. No flashing.

`trt flash stm32 [mode]` flashes a stored artifact (the latest, or the named one) with
`STM32_Programmer_CLI -c port=SWD -w <elf> -v -rst` and never builds; `-rst` restarts the board.

Tools: when `cmake`, `ninja`, `arm-none-eabi-gcc` or `STM32_Programmer_CLI` are not on `PATH`, the
CLI uses the copies bundled with STM32CubeIDE under `C:\ST\STM32CubeIDE_*`.

`trt flash stm32 --platformio` is the legacy PlatformIO upload (`TRT-stm32/src`, address 2).
`build/` and `artifacts/` are git-ignored; CubeIDE keeps using `Debug/`. Directories left from
earlier names (`build/app_*`, `artifacts/app_*`) can be deleted.

Image size: about 62.7 KB of the 192 KB flash, 2.5 KB of the 20 KB RAM (`mode_0002_analog`, Debug).

## Validation (NUCLEO-L073RZ, 2026-11-26)

- All eight modes build with the STM32CubeIDE 2.2.0 toolchain (GCC 14.3.1) with no warnings.
- Base, blink and analog images were flashed and observed over SWD (LD2 toggling for blink, DAC1 data
  register alternating 0xFFF / 0x000 for analog) and reported by ACTIVE_MODE.
- `trt board update` validated end to end, including the upgrade from a pre-rename `app_*` image
  (`NO MODE` -> `mode_0002_analog`, MATCH). Details: `hwid-and-firmware-update.md`.

Fixed during validation: USART overrun lock-up (`Stm32UartTransport::receive()` now clears the
receive error flags); linker script path for `build/<mode>/`; `std::ostringstream` in BUILD_ID that
pulled ~140 KB of iostream/locale code and overflowed flash.

## Limitations

- A wrong mode still runs on a mismatched board; the Base Mode fallback is specified in `modes.md`.
- `mode_0012_blink` drives LD2, which the status LED standard (`modes.md`) reserves for Base Mode.
- The USART2 transport sends blocking, so the 1 s heartbeat (~14 bytes) stretches one pulse by ~1.2 ms
  in `mode_0002_analog`.
- Address and identity come from `boards/stm32/runtime/stm32_board_profile.h` (address 201,
  `am-modulation`). Every image reports firmware 0.1.0 and BUILD_ID 000001. A carrier Board ID is not
  implemented yet.

## Second board: NUCLEO-L476RG

Besides the reference NUCLEO-L073RZ, the same `am modulation` project builds for the NUCLEO-L476RG
(Cortex-M4, soft float, HSI16 at 16 MHz like the L073RZ). Only these two boards are supported.

```
trt build stm32 mode_0000_base --board nucleo-l476rg
trt flash stm32 --board nucleo-l476rg        # or just: trt flash stm32  (board read from the ST-LINK DEV_ID)
```

- CMake: `-DTRT_BOARD=nucleo-l476rg` (default `nucleo-l073rz`) selects the startup file, linker script
  (`STM32L476RGTX_FLASH.ld`, 1 MB / 96 KB SRAM1), CPU flags and the `TRT_BOARD_L476RG` define.
- `boards/stm32/runtime/stm32_soc.h` holds every L073/L476 difference: RCC register addresses, GPIO base
  addresses, USART2 alternate function (AF4 -> AF7), NVIC IRQ numbers (USART2 28 -> 38, I2C1 23 -> 31 as `I2C1_EV`).
- Pins are unchanged: USART2 on PA2/PA3 (ST-LINK VCP), I2C1 on PB8/PB9, HWID on PB3/PB5/PB4/PB10.
- Build/artifact folders of the L476RG are `build/nucleo-l476rg/<mode>` and `artifacts/nucleo-l476rg/<mode>`;
  the L073RZ paths are unchanged.
- Not covered: `trt board update` (always builds for the L073RZ), the CubeIDE `.cproject`, other modes' pins
  (only `mode_0000_base` is in scope).
