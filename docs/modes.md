# TRT modes

A TRT firmware image is **TRT-Core + Base Mode + one mode**. The mode is what the board does with
the daughter board fitted to it. Mode IDs are the HWID family codes of `TRT_CHAINING_SPEC_v0.1`
(decision D-09, in the `trt_docs` repository) and are common to every TRT platform (STM32, Arduino,
ESP32): the same ID means the same daughter-board family and the same behaviour wherever the hardware
allows it.

Status (Version 1.0.0 milestone, 2026-11-26): naming, the mode table and Base Mode are implemented on
STM32 and validated on hardware. Arduino now has a source-level Base Mode/runtime integration
(build and hardware validation still required); other Arduino modes, ESP32 mode support, the mismatch
fallback, and the status LED standard are **not implemented**.

Related: `hwid-and-firmware-update.md` (terminology, status display, `trt board update`),
`stm32-modes.md` (STM32 project layout), `release-1.0-readiness.md` (milestone and reservations).

## Terminology (frozen)

| Term | Meaning |
|---|---|
| **Board Address** | System-level TRT address in every frame (`BOARD_ID` field) and CLI command: 101, 201, 301 for standalone boards, x02-x09 for boards chained behind master x01 (202 = port 1 of 201; `addressing.md`). Not a hardware identifier. |
| **Board ID** | Future carrier-board identifier that selects a carrier profile. Not implemented; expected: ADC resistor-divider identification. Not the HWID. |
| **HWID** | Daughter-board family code, 4 bits read at boot and re-checked while running (100 ms, debounced). Determines which mode must be installed. |
| **Mode** | Firmware behaviour for one family, `mode_<ID>_<name>`, mode ID = HWID code. Replaces "program" / "application". |
| **Base Mode** | Mode 0000: the TRT recovery and maintenance runtime, present in every image. |

## Mode table

| HWID (D-09) | Mode | Family | STM32 today |
|---|---|---|---|
| `0000` | `mode_0000_base` | **Base Mode**: no daughter board; recovery / maintenance | Implemented (TRT-Core only) |
| `0001` | - | Self-describing module: read its descriptor (MCU modules, slave carriers) | Not a mode |
| `0010` | `mode_0002_analog` | Analog (potentiometers, sliders) | Implemented (500 Hz pulse train on DAC1 / PA4) |
| `0011` | `mode_0003_keypad` | Keypad / switch matrix | Placeholder (Base Mode only) |
| `0100` | `mode_0004_encoder` | Encoder | Placeholder |
| `0101` | `mode_0005_display_i2c` | Display, I2C (OLED) | Placeholder |
| `0110` | `mode_0006_display_spi` | Display, SPI (TFT) | Placeholder |
| `0111` | `mode_0007_led` | Addressable LED (rings, strips) | Placeholder |
| `1000` | `mode_0008_analog_read` (STM32) | Reserved family in D-09; used today by the A0 analog-read board | Implemented on STM32 (reads A0, `trt board read <address> A0`) |
| `1001` | `mode_0009_neopixel` | Experimental: NeoPixel matrix controller | L476RG only |
| `1010` | `mode_0010_digitalread` | Experimental: digital signal reader | L476RG only |
| `1011` | `mode_0011_pwmgen` | Experimental: PWM generator | L476RG only |
| `1100` | `mode_0012_blink` | Blink / test - experimental range, **never in production** | Implemented (toggles LD2) |
| `1101` | `mode_0013_ledctl` | Experimental: LED control by host command (L476RG only) | See below |
| `1110` | - | Factory test fixture | - |
| `1111` | - | Fault or invalid (all lines high) | - |

Rules:

- **Mode ID = HWID code.** The firmware file, the build macro and the name reported over TRT all
  carry it: `modes/mode_0002_analog.c`, `MODE_0002_ANALOG`, ACTIVE_MODE `"mode_0002_analog"`.
- Name format `mode_<ID, 4 decimal digits>_<short name>`, lower case. The CLI derives the expected
  HWID from the digits, so the name *is* the contract. The CLI prints the HWID as the pin pattern
  (`0010`) and the mode ID in decimal (`0002`); both mean 2.
- New families get their code in the chaining specification first, then a mode file.
- One mode per ID per platform. The CLI refuses to update a board when two files claim the same ID.
- A mode that cannot exist on a platform (missing peripheral) is absent there; the board then stays in
  Base Mode for that HWID. It must not be replaced by different behaviour under the same ID.

History: `program_<name>` (October 2026) -> `app_<HWID>_<name>` -> `mode_<ID>_<name>` with IDs 0000-0006
-> aligned to D-09 for the milestone (blink moved from 0001 to 0012, LED from 0006 to 0007, display split
into I2C 0005 and SPI 0006). ACTIVE_PROGRAM (`0x000A`) is now called ACTIVE_MODE (same ID and payload).

## Image composition and mode contract

```
main()  ->  launcher_init()   hwid_read(); TRT-Core setup (Base Mode); mode_init()
            launcher_loop()   trt_runtime_poll() (Base Mode); mode_loop()
```

- **Base Mode** is started and polled by the launcher in *every* image; the mode never calls it.
- A mode implements `mode_name`, `mode_init()`, `mode_loop()` (`mode.h` on STM32). `mode_loop()`
  returns within a few ms so TRT keeps answering.
- Base Mode owns: the host transport (USART2 / `Serial`), the system clock and tick, the HWID pins,
  and (once implemented) the status LED. Modes must not reconfigure them.
- Exactly one mode is compiled into an image (`ACTIVE_MODE`). `mode_0000_base` is Base Mode alone.

## Experimental modes 0009-0011 and 0016 (NUCLEO-L476RG)

The experimental range (12-13) had one free code, so these four modes were put on the
reserved codes 8-11 by decision of the project owner (13 was then used by mode 0013). Code 8 (HWID `1000`) is the
A0 analog-read daughter board (`mode_0008_analog_read`), so the signal generator moved to **0016**: an ID outside
the 4-pin HWID range, never chosen by `trt board update`, built and flashed by name. **The IDs are provisional and may be renumbered**; the
ID lives in `mode_selector.h`, the file name and `mode_name`. Build with `trt build stm32 <mode> --board nucleo-l476rg`;
on the L073RZ they stop with a `#error` (peripherals differ). Arduino and ESP32 are unaffected (no mode there).
Pins are constants at the top of each file ("PIN CONFIGURATION" section). Not used by any of them: PA2/PA3
(USART2), PB3/PB4/PB5/PB10 (HWID), PB8/PB9 (I2C chain), PA5 (LD2), PA13/PA14 (SWD). Registers and DMA
requests were taken from RM0351 / the CMSIS SVD; **not yet validated on hardware**.

| Mode | Description | Pins | External connections | Behaviour |
|---|---|---|---|---|
| **0016** `siggen` (no HWID: build and flash by name; was 0008, which now belongs to `mode_0008_analog_read`) | Signal generator: 64-sample table, DMA to DAC1 paced by TIM6; encoder on TIM2 | DAC PA4 (A2); encoder A PA0, B PA1 (TIM2 CH1/CH2); encoder button PB0 | Scope on PA4; rotary encoder with common to GND (internal pull-ups) | Starts as 100 Hz sine, 3.3 V p-p. Rotate: frequency 10-2000 Hz in 10 Hz steps; press: sine -> square -> triangle |
| **0009** `neopixel` (HWID 1001) | WS2812 matrix: TIM1 CH1 PWM at 800 kHz fed by DMA1 ch2, so rendering never blocks TRT | Data PA8 (D7) | 8x8 (`MATRIX_WIDTH`/`HEIGHT`) matrix: DIN via 330 ohm, 5 V supply, common GND, 3.3->5 V level shifter | Cycles every 4 s: solid colours (R, G, B, white), rainbow, chase, breathe. `BRIGHTNESS` (default 32/255), serpentine option |
| **0010** `digitalread` (HWID 1010) | Button-triggered capture of GPIO inputs | Button PC13 (B1, active low); inputs PA0, PA1, PA6, PA7, PB0, PB1, PC0, PC1 (`INPUT_PINS`, 1-16 entries) | Signals to read, common GND (internal pull-down) | 20 ms debounce; on press one MODULE_EVENT: payload `0x0A` + 16-bit big-endian mask (bit n = input n high) |
| **0011** `pwmgen` (HWID 1011) | Potentiometer -> ADC1 -> TIM3 PWM | PWM PA6 (D12, TIM3 CH1); pot PB0 (ADC1_IN15) | 10 kohm pot between 3V3 and GND, wiper on PB0 | 16 kHz PWM, duty 0-100 % follows the pot (10 ms sampling, filtered, ~0.6 % hysteresis). On a change of the integer percent one MODULE_EVENT: payload `0x0B` + percent (also once at start) |

Reporting uses the existing event channel, not a new protocol: **MODULE_EVENT 0x9003** (spec-reserved, now
sent by these modes), FLAGS `0x02`, BOARD_ID = the board, payload = mode ID + data. The heartbeat (0x9001)
is unchanged. `trt listen` shows it as an unknown event with its payload. The CLI's `RESERVED_HWID` table
still lists 8-11 as reserved; it is not used for blocking anything. `trt listen` shows MODULE_EVENT as an unknown event;
MODE_VALUE (0x9005, e.g. A0) is shown decoded.

## Experimental mode 0013: LED control by TRT command (NUCLEO-L476RG)

Reference implementation of a **mode-specific command**: `TRT-CLI -> protocol -> TRT-Core dispatcher -> installed
mode -> LED GPIO`. HWID `1101` (the one free experimental code). Source: `modes/mode_0013_ledctl.c`; build with
`trt build stm32 mode_0013_ledctl --board nucleo-l476rg` (L073RZ: `#error`).

- **Pin:** LED = PA5 (LD2, TIM2_CH1 AF1), constants at the top of the file. 0 % = off, 100 % = on, else 1 kHz PWM.
- **Mechanism:** MODE_COMMAND `0x0030`, payload = mode ID `13`, op, optional argument. TRT-Core only forwards it
  when the installed mode called `trt_runtime_set_mode_command()` from `mode_init()` (no other mode does:
  they answer NACK unsupported command). Handler contract: `trt_runtime.h`.
- **Commands** (CLI syntax `trt board <command> ADDRESS`):

| CLI | op / argument | Reply |
|---|---|---|
| `led-on` | 1 | ACK |
| `led-off` | 2 | ACK |
| `led-pwm ADDRESS 50` | 3, percent 0-100 | ACK; NACK invalid argument above 100 |
| `led-status` | 4 | DATA, 1 byte level 0-100 |
| `reset` | 5 | ACK, then saved state cleared, LED off, MCU reboots ~30 ms later |

  Unknown op or wrong length: NACK invalid argument (0x0003). HWID read from the hardware is not 13 (MISMATCH),
  or the payload names another mode: NACK unsupported command (0x0002), nothing executed.
- **Persistence:** the level is stored in RTC backup registers BKP0R/BKP1R (magic, level, complement) and restored
  by `mode_init()`. They survive software resets and NRST, not power loss (no VBAT battery). Default (nothing
  saved, power-up, reset, update): LED off. A reboot by itself never clears it; only the `reset` op, a MISMATCH or
  a power loss does.
- **Reset:** TRT-Core has **no real reset command** (`trt board reset` was simulator-only and is refused on real
  boards). The only integration is this mode's op 5; the CLI sends it when the installed mode is
  `mode_0013_ledctl`, any other board keeps the refusal. The global reset is unchanged.
- **Update:** a reflash does not touch the backup registers, so the firmware clears the saved state at boot and
  whenever the running HWID is not 13. `trt board update` only flashes on MISMATCH, hence it always finds the
  state already cleared; the new image starts with the LED off. A MATCH needs no update and keeps its state.
- **Bench setup:** the HWID pins must read `1101`: D6, D5 and D3 to 3V3, D4 open or GND (`trt board hwid-pins`).
- **Status:** builds on the L476RG; **not yet validated on hardware**.

## Base Mode (0000)

Base Mode is **not a normal mode**. It is the TRT recovery and maintenance runtime and the mandatory
foundation on every platform:

| Responsibility | Provided by |
|---|---|
| TRT-Core running, frame parsing, replies | Runtime + `SystemService` |
| Discovery (PING, INFO, FW_VERSION, BOARD_VERSION, CAPABILITIES, BUILD_ID) | `SystemService` |
| Board information and version reporting | INFO, FW_VERSION, BUILD_ID, ACTIVE_MODE |
| HWID reading and reporting | launcher `hwid_read()` + HWID query `0x000B` |
| Status reporting | STATUS, RUNTIME, UPTIME |
| Heartbeat | `HeartbeatService` (HEARTBEAT `0x9001`, about once per second) |
| Firmware update | Host-driven today (`trt board update` over SWD); in-band once a bootloader exists |
| Diagnostics | the queries above; `trt stm32 test` |

With no daughter board the HWID reads `0000` and Base Mode alone is correct: `trt boards` shows
`0000 / 0000  MATCH` for `mode_0000_base`. Base Mode must keep working whatever the mode does: it lets
a board with a wrong, broken or missing mode still be discovered, diagnosed and updated.

## MATCH / MISMATCH behaviour

**Today (implemented):** the board always runs the mode compiled into it. The host detects a mismatch
(`trt boards`: `0010 / 0003  MISMATCH`) and `trt board update` installs the right mode. Until then a
wrong mode drives the daughter board.

**Target (specified, not implemented):** never run a mode on hardware it was not written for.

```
hwid_read()
  unstable, 1111 or 0001 without descriptor support -> HWID ERROR : Base Mode only
  image is 0000      -> Base Mode : MATCH if HWID 0000, else MISMATCH (nothing to suspend)
  HWID == mode ID    -> MATCH     : run the mode
  HWID != mode ID    -> MISMATCH  : Base Mode only (mode suspended)
```

Recommended implementation, chosen to change as little as possible:

1. **One decision function in TRT-Core** (C-compatible header, e.g. `core/modes/mode_policy.h`):
   `trt_mode_decide(hwid, hwid_valid, mode_id)` returns RUN / BASE_ONLY / HWID_ERROR.
2. **The launcher skips `mode_init()` / `mode_loop()`** when the decision is not RUN. TRT-Core keeps
   running, so discovery, diagnostics and update keep working.
3. **No new command.** ACTIVE_MODE keeps reporting the *installed* mode, so the CLI and
   `trt board update` are unchanged. The *running* state goes into RUNTIME (`0x0009`): `0x01` RUNNING,
   new `0x02` BASE_ONLY, new `0x03` HWID_ERROR; STATUS reports WARNING for the last two. The CLI
   already prints unknown RUNTIME values instead of failing.
4. **Development override:** a build flag (e.g. `TRT_MODE_IGNORE_HWID=1`, off by default) runs the mode
   regardless of HWID, for bench work such as the blink mode on a bare carrier.
5. **Bounded HWID read.** `hwid_read()` loops until three identical samples; a bouncing line would hang
   the board before TRT starts. Cap the attempts (the chaining spec uses 5 reads, 10 ms apart) and
   return "invalid" (HWID error) instead.

## Status LED (specified standard, not implemented)

Every TRT board shows its state on one onboard LED with the same patterns, on a 2-second frame. Every
state blinks, so a dead board (LED stuck on or off) is never mistaken for a healthy one.

| Priority | State | Pattern (2 s frame) |
|---|---|---|
| 1 | **Fault** (hard fault, watchdog reset loop, TRT-Core init failure) | 4 short flashes, pause |
| 2 | **Update in progress** | Fast flicker, 10 Hz (needs an in-firmware bootloader; during SWD flashing the MCU is halted) |
| 3 | **HWID error** (unstable, `1111`) | 3 short flashes, pause |
| 4 | **MISMATCH** (mode suspended, Base Mode running) | 2 short flashes, pause |
| 5 | **Base Mode** (HWID `0000`) | Even 1 Hz blink (500 ms on / 500 ms off) |
| 6 | **MATCH** (mode running) | On, with a 100 ms off-blip every 2 s |

Short flash = 100 ms on / 150 ms off; the highest-priority active state wins. Implementation: a
`StatusLedService` in TRT-Core next to `HeartbeatService`, driven by the runtime's millisecond clock;
the platform supplies `set_led(bool)`.

| Platform | LED | Conflict to resolve |
|---|---|---|
| STM32 NUCLEO-L073RZ | LD2 = PA5 = Arduino D13 | Also SPI1 SCK; `mode_0012_blink` drives LD2 today |
| Arduino Uno | `LED_BUILTIN` = D13 | Also SPI SCK: an SPI display mode cannot use D13 |
| ESP32 | Board-specific (GPIO2 on DevKit V1); many DevKitC have none | GPIO2 is a strapping pin; the board profile must declare the pin or "none" |

## Cross-platform expectations

A platform must provide, for the modes to behave the same: (1) Base Mode with `SystemService` + HWID
handler, heartbeat and a transport that never stops receiving; (2) the HWID read on four lines with the
same bit order and polarity (VCC = 1, open / GND = 0); (3) the `mode_<ID>_<name>` layout and launcher;
(4) an update backend behind `trt board update`; (5) the status LED (once implemented).

### Readiness

| Item | STM32 (NUCLEO-L073RZ) | Arduino (Uno) | ESP32 |
|---|---|---|---|
| TRT-Core + SystemService builds | Yes, validated on hardware | Not compiled since the HWID/ACTIVE_MODE/BUILD_ID changes | Not compiled since those changes |
| HWID read | Yes (D3-D6 = PB3/PB5/PB4/PB10, internal pull-downs) | No. AVR has no internal pull-downs: needs the carrier's external pull-downs | No. Four GPIOs must be chosen; avoid strapping pins (0, 2, 5, 12, 15) and input-only 34-39 |
| HWID handler | Yes | No (fits: 11 of 12 handler slots) | No |
| Mode layout | `Sources/modes/mode_<ID>_<name>.c` | No: one sketch per project, picked in `tools/upload.py` | Same as Arduino |
| ACTIVE_MODE value | `mode_<ID>_<name>` | Sketch name -> CLI shows `NO MODE` | `esp32_discovery` -> `NO MODE` |
| Update backend | SWD via STM32CubeProgrammer | Serial bootloader via PlatformIO; not wired to `trt board update` | Serial via PlatformIO/esptool; not wired |
| Status LED pin | LD2 (PA5) | D13 | Board-specific / none |

The future TRT carrier (STM32G474) reads the HWID on PC0-PC3 of the board-to-board connector with
10 kOhm pull-downs on the carrier (`TRT-Docs/08_Deliverables/HWDD.md` in `trt_docs`); the NUCLEO-L073RZ is the development
carrier with the HWID on Arduino pins D3-D6.

### Per-mode feasibility

| Mode | STM32L073 | Uno | ESP32 | Notes |
|---|---|---|---|---|
| 0000 Base | Yes | Yes | Yes | Mandatory |
| 0002 Analog | Yes (DAC1) | No DAC: PWM + RC filter only | DAC on classic ESP32 / S2 only | Define by the electrical output, then decide per platform |
| 0003 Keypad | Yes | Yes | Yes | GPIO matrix or MCP23017 (I2C) |
| 0004 Encoder | Yes | Limited: external interrupts only on D2/D3, and D3 is HWID bit 0 | Yes | Pin-change interrupts on the Uno |
| 0005 Display I2C | Yes | Yes; 2 KB RAM limits frame buffers (128x64 mono = 1 KB) | Yes | |
| 0006 Display SPI | Yes | Conflicts with D13 (status LED) | Yes | Likely an MCU module (chaining spec) |
| 0007 LED | Needs SPI/DMA timing | Short strips (3 bytes RAM per LED) | Yes (RMT) | 5 V level shifting on the module |
| 0012 Blink / test | Yes | Yes | Yes | Must not own the status LED |

### What prevents identical modes today

1. **Arduino/ESP32 build model.** `tools/upload.py` stages a hand-picked sketch; it needs to build
   `mode_<ID>_<name>` sources with the same launcher contract and be callable by the CLI per mode.
2. **No shared mode table in TRT-Core.** The IDs live in the STM32 `mode_selector.h` and in the CLI.
   Move them to one TRT-Core header (`core/modes/mode_ids.h`).
3. **HWID polarity on AVR** without the carrier's pull-downs (bare Uno reads `1111` = fault, which then
   correctly lands in Base Mode once the fallback exists).
4. **Peripheral differences** (DAC, interrupts, RAM) - handled by the feasibility rule.
5. **Pin mapping:** each board profile must declare its four HWID pins and its status LED.
6. **Update backend** per family in the CLI (SWD for STM32, serial bootloader for AVR and ESP32).

## Next steps

1. Base Mode fallback on mismatch + bounded HWID read + development override (STM32).
2. Shared mode ID header in TRT-Core; STM32 includes it.
3. Status LED service in TRT-Core; move LD2 out of `mode_0012_blink`.
4. Arduino mode architecture: HWID read, HWID handler, mode layout and launcher, serial update backend.
5. ESP32 mode architecture with a declared pin map.
6. Carrier board hardware and the first daughter boards (analog 0010, keypad 0011) with real modes.
