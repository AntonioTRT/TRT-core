# Version 1.0.0 milestone

The **Version 1.0.0 milestone** (2026-11-26) marks the first validated TRT platform state: TRT-Core,
TRT-CLI and the TRT_DOCS documentation baseline, validated end to end on an STM32 NUCLEO-L073RZ. It
does not claim that every planned feature exists; the reservations below stay open and are the input
for the next phase.

| Repository | Milestone commit message | Tag |
|---|---|---|
| TRT-Core | Version 1.0.0 milestone - HWID and Mode architecture foundation | `v1.0.0-milestone` |
| TRT-CLI | Version 1.0.0 milestone - Board update workflow and help redesign | `v1.0.0-milestone` |
| TRT_DOCS | Version 1.0.0 milestone documentation baseline | `v1.0.0-milestone` |

No repository had tags before this milestone. Note on TRT-CLI: its version string has been `1.0.0`
since the Arduino Uno milestone of 2026-09-08 (commit `ef084cc`). `v1.0.0-milestone` is a milestone
label, not a semantic-version pre-release of that version; if formal semver releases are introduced
later, tag `ef084cc` as `v1.0.0` and continue from `v1.1.0` / `v2.0.0`.

## Validated at this milestone

| Area | Evidence (NUCLEO-L073RZ on COM9, 2026-11-26) |
|---|---|
| TRT-Core runtime | CubeIDE firmware (address 201) answers every query; all 8 modes build with no warnings (~62.7 KB of 192 KB) |
| Discovery | `trt discover` / `trt boards` find the board with name, firmware, build, mode, HWID |
| Heartbeat | HEARTBEAT `0x9001` about once per second (`trt listen`) |
| HWID reporting | HWID query `0x000B`; value cross-checked against the raw GPIOB registers over SWD |
| Mode architecture | `mode_<ID>_<name>` aligned to the D-09 HWID codes; ACTIVE_MODE reports the installed mode |
| Mismatch detection | Base Mode image on an analog board: `0010 / 0000  MISMATCH` in boards, discover, info, `update --check` (exit 1) |
| Firmware update | `trt board update 201`: build, SWD flash, reboot, verify MATCH in ~16 s; also from a pre-rename image (`NO MODE`) and from legacy firmware via the documented bootstrap |
| MATCH / MISMATCH display | Identical status block in `trt boards`, `trt discover`, `trt board info`, `trt board update` |
| Help redesign | `trt` Quick Start, grouped `trt --help`, full `trt help`; 80-column ASCII output |
| Transport robustness | USART overrun lock-up found and fixed; 2000-byte junk burst leaves the board answering |
| CLI tests | 135 tests, 130 pass (5 need a real Arduino at address 101) |

## Reservations (documented limitations)

| # | Limitation | Planned resolution |
|---|---|---|
| R1 | A board with the wrong mode still runs it (no Base Mode fallback) | Next phase, `modes.md` "Target" |
| R2 | `hwid_read()` is unbounded: a bouncing ID line can hang boot before TRT starts | Next phase, with R1 |
| R3 | Arduino and ESP32: not compiled with the current TRT-Core; no HWID read, no mode layout (report `NO MODE`) | Arduino and ESP32 mode architecture |
| R4 | CRC16 is sent as `0x0000` and not validated by either side | Before a formal 1.0 release: CRC-16/CCITT-FALSE (chaining spec) |
| R5 | Every image reports firmware `0.1.0` and BUILD_ID `000001`; an outdated build of the right mode still shows MATCH | Per-build version / BUILD_ID stamping |
| R6 | `trt board update` covers STM32 over SWD only; no bootloader; one ST-LINK at a time | Update backends per family; bootloader |
| R7 | Status LED standard specified, not implemented; `mode_0012_blink` drives LD2 | Status LED service |
| R8 | Board ID (carrier identification) not implemented | Carrier board phase (ADC resistor divider) |
| R9 | TRT-Core simulator tests (`trt_tests`) not run since the changes (no host C++ compiler) | CI job |
| R10 | 5 TRT-CLI tests require a real Arduino at address 101 | Mock them or mark them `hardware` |
| R11 | Two STM32 firmware projects (legacy PlatformIO `TRT-stm32/src`, address 2, and the CubeIDE project) | Decide to retire the legacy project |

## Next development phase

1. Base Mode fallback on mismatch, bounded HWID read, development override (R1, R2).
2. Status LED service and shared mode ID header in TRT-Core (R7).
3. Arduino mode architecture: HWID, mode layout, launcher, serial update backend (R3, R6).
4. ESP32 mode architecture with a declared pin map (R3).
5. Carrier board hardware: PCB layout, bring-up, Board ID (R8).
6. Daughter board ecosystem: descriptor, first families (analog, keypad) with real modes.
7. Before a formal release: CRC16, per-build versioning, CI for TRT-Core tests (R4, R5, R9, R10).
