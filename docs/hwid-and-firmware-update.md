# HWID, applications and firmware update

How a TRT board knows which daughter board it carries, which application it must run, how the CLI
shows whether the two match, and how `trt board update` fixes a mismatch. STM32 is implemented and
validated on hardware; Arduino and ESP32 follow the same model but are not implemented yet.

## Terminology

| | Board Address | Board ID | HWID | Application ID |
|---|---|---|---|---|
| Answers | *How do I reach this board?* | *Which carrier board is it?* | *Which daughter board is connected?* | *Which firmware is installed?* |
| Identifies | The TRT communication address in every frame | The carrier board, to select its board profile | The daughter board fitted to the carrier | The application compiled into the firmware |
| Set by | Firmware board profile (`kBoardId` in `stm32_board_profile.h`: 201) | **Not implemented (TBD).** Planned: ADC resistor-divider identification | Hardware: ID pins D3..D6, read at boot | The build: `app_<HWID>_<name>`, `ACTIVE_PROGRAM` in `app_selector.h` |
| Changes when | The firmware profile changes | The carrier is replaced | The daughter board is swapped | The board is reflashed |
| Host | Every command: `trt board info <address>`; `trt boards` column `Addr` | Today: name, type and revision in `trt board info` | HWID `0x000B`; `trt board hwid` | ACTIVE_PROGRAM `0x000A`; `trt board active-program` |
| Example | `101`, `201`, `301` | `NUCLEO-L073RZ`, TRT Carrier RevA (future) | `0010` (= 2) | `app_0002_analog_family` (expects HWID 2) |

- **Board Address** is only how TRT talks to the board. It is not a hardware identifier: it says
  nothing about the carrier, the daughter board or the application, and it is the same in every
  application image (201 on the STM32 carrier).
- **Board ID** will identify the carrier board itself. Until it exists, the carrier is described by
  the INFO name, family and revision.
- **HWID** is what the connected hardware *is*. The firmware reads it; flashing cannot change it.
- **Application ID** is what the firmware *expects*: the 4 digits in the application name are the
  HWID it was written for.

Address != Board ID, Board ID != HWID, HWID != Application ID. The board is correct when
**HWID read == HWID expected by the installed application**.

Naming debt: the code still calls the address `board_id` (protocol header field, `kBoardId`,
CLI internals). Only user-facing text uses "address"; renaming the code is a separate change.

## HWID hardware (NUCLEO-L073RZ carrier)

| Pin | D6 (PB10) | D5 (PB4) | D4 (PB5) | D3 (PB3) |
|---|---|---|---|---|
| HWID bit | 3 | 2 | 1 | 0 |

VCC = 1, GND or open = 0 (internal pull-downs). The CLI prints the HWID as these four pins, D6 first,
so `0010` reads directly as D6 = 0, D5 = 0, D4 = 1, D3 = 0. In decimal that is 2, the number in the
application name (`app_0002_...`). A carrier with nothing fitted reads `0000`.

The HWID is read once at boot (three identical samples), before the application touches any pin.
Changing the daughter board needs a reset (or the reflash done by `trt board update`).

## Reading the status

Every board view shows the same fields with the same words:

| Field | Meaning |
|---|---|
| Application | ACTIVE_PROGRAM: the application installed in the firmware |
| HWID `read / expected` | Read from the ID pins / the HWID the installed application is written for |
| Status | `MATCH`, `MISMATCH`, `NO HWID` (firmware cannot read the HWID) or `NO APP` (firmware declares no `app_<HWID>_*` application) |

### `trt boards` (all boards; `trt discover` prints the same table after a rescan)

```text
Connected Boards
Addr  Name           Firmware       Application             HWID         Status
201   am-modulation  0.1.0 #000001  app_0002_analog_family  0010 / 0010  MATCH
HWID: read from hardware / expected by the installed application
```

```text
Connected Boards
Addr  Name           Firmware       Application    HWID         Status
201   am-modulation  0.1.0 #000001  app_0000_idle  0010 / 0000  MISMATCH
HWID: read from hardware / expected by the installed application
  Board 201: update required. Run trt board update 201
```

### `trt board info <address>` (one board: same status block, then detail)

```text
+------------------------ Board 201 -------------------------+
|   Address        201                                       |
|   Name           am-modulation (STM32)                     |
|   Firmware       0.1.0  build 000001                       |
|   Application    app_0002_analog_family                    |
|   HWID           0010 / 0010  (read 2 / expected 2)        |
|   Status         MATCH  application matches the hardware   |
+------------------------------------------------------------+
+------------- Details -------------+
|   Port            COM9            |
|   Revision        STM32L073RZ     |
|   Protocol        1               |
|   Serial          am-modulation   |
|   Capabilities    SYSTEM          |
+-----------------------------------+
```

On a mismatch the status block reads `HWID 0010 / 0000 (read 2 / expected 0)` and
`MISMATCH  application is for other hardware`, followed by `Board 201: update required. Run trt board update 201`.

Shared vs single-board only: the status block (ID, name, firmware + build, application, HWID pair,
status) is identical in `trt boards`, `trt discover` and `trt board info`. Port, revision, protocol
version, serial and capabilities appear only in `trt board info`.

## Update: `trt board update <address>`

```powershell
trt board update 201 --check   # report only: exit 0 MATCH, exit 1 MISMATCH
trt board update 201           # on mismatch: build, flash, reboot, verify
```

1. Read HWID, installed application and board family over one serial connection.
2. Required application: the single `Sources/programs/app_<HWID>_*.c` of the STM32 project.
3. Compare and print the status (same HWID pair and wording as `trt boards`).
4. On mismatch: build the required application, flash it over SWD with verify and reset (the reboot).
5. Wait for the board to answer again (up to 20 s), re-read HWID and application.
6. Verified MATCH: exit 0. Otherwise exit 1.

```text
  Board                    201 (STM32, COM9)
  HWID                     0010 / 0000  MISMATCH  (read / expected)
  Installed application    app_0000_idle
  Required application     app_0002_analog_family

  MISMATCH - update required: app_0000_idle -> app_0002_analog_family.
  ... build and flash output ...
  Waiting for the board to reboot...
  Board                    201 (STM32, COM9)
  HWID                     0010 / 0010  MATCH  (read / expected)
  Installed application    app_0002_analog_family
  Required application     app_0002_analog_family
  Updated and verified: app_0002_analog_family is active.
```

Exit codes: 0 match / updated and verified; 1 mismatch with `--check`, no application for the HWID,
non-STM32 board, build/flash/verification failure; 2 firmware cannot report a HWID (prints the
bootstrap steps below).

## Production workflow

```
Carrier only (no daughter board)
  -> HWID 0000
  -> app_0000_idle                         trt boards: 0000 / 0000  MATCH

Daughter board connected, board reset
  -> HWID changes (e.g. 0010)
  -> mismatch detected                     trt boards: 0010 / 0000  MISMATCH
  -> trt board update <address>                 builds and flashes app_0002_analog_family
  -> correct firmware installed, rebooted
  -> match achieved                        trt boards: 0010 / 0010  MATCH
```

Recommended operator steps (the same steps `trt`, `trt --help` and `trt help` show in the CLI):

1. Fit the daughter board to the carrier and connect the carrier over USB (ST-LINK).
2. `trt boards`. Read the Status column:
   - `MATCH`: done.
   - `MISMATCH`: continue with step 3.
   - `NO HWID`: the board runs firmware from before HWID support; do the bootstrap once (below), then step 2 again.
3. `trt board update <address>`. It ends with `Updated and verified` and exit code 0.
4. `trt boards` shows `MATCH` (optional confirmation; `update` already verified it).

For scripts and test stations, `trt board update <address> --check` (exit 0/1) is the go/no-go gate and
`trt board update <address>` the fix.

### Bootstrap: board without HWID support

```powershell
trt build stm32 app_0000_idle
trt flash stm32
trt discover            # the board now answers as 201 and shows its HWID
trt board update 201
```

## Validation on hardware (2026-11-26)

NUCLEO-L073RZ on COM9, ST-LINK V2J48M35, STM32CubeIDE 2.2.0 toolchain, daughter wiring D4 = VCC,
D3/D5/D6 = GND (HWID `0010`).

| Step | Result |
|---|---|
| `trt boards` with `app_0002_analog_family` installed | `0010 / 0010  MATCH` |
| `trt flash stm32 app_0000_idle` (carrier firmware on a board with a daughter board) | `trt boards`, `trt discover`, `trt board info 201`: `0010 / 0000  MISMATCH` + `Run trt board update 201` |
| `trt board update 201 --check` | MISMATCH `app_0000_idle -> app_0002_analog_family`, exit 1 |
| `trt board update 201` | Built, flashed, rebooted, verified, exit 0 |
| `trt boards`, `trt board info 201` | `0010 / 0010  MATCH` |

Earlier the same day (wiring with D3 = VCC by mistake) the board read `0001`, and `update` installed
and verified `app_0001_blink`. The raw pins were confirmed over SWD in both cases.

### UART receive lock-up (found and fixed during validation)

The board stopped answering requests while still sending heartbeats ("No TRT response ... only event
frames"). Cause: the STM32 USART2 transport never cleared the overrun flag. When a byte arrives while
the firmware is busy (for example sending the blocking heartbeat), the USART sets ORE and stops
receiving until reset. Confirmed over SWD (`USART2_ISR` = `0x006210D8`, ORE set) and reproduced with
an image built before the fix. `Stm32UartTransport::receive()` now clears the receive error flags
(ORE, NE, FE, PE); a burst of 2000 junk bytes leaves ORE clear and the board answering. Boards still
running an older CubeIDE image can lock up this way; reflash them (`trt board update` after a reset).

## Not yet production-ready

- **No firmware-side guard.** A board with the wrong image still runs that application, which could
  drive outputs another daughter board does not expect. The launcher should run TRT-Core only when
  `HWID != application ID` (the status would still show MISMATCH).
- **No released artifacts.** `update` builds from the source tree on the host; production needs
  versioned, signed images per application, selected by HWID from a release store.
- **Same version in every image.** Firmware 0.1.0 and BUILD_ID 000001 are fixed in the board
  profile; an outdated build of the right application still shows MATCH. Stamp version/BUILD_ID per
  build and compare them as well.
- **SWD only.** Flashing needs an ST-LINK; production carriers need a serial/USB bootloader.
- **STM32 only.** Arduino and ESP32 need the HWID read, the opt-in handler, the `app_<HWID>_<name>`
  layout and an upload backend behind `update`.
- **HWID width and reading.** 4 bits (16 families); open pins read 0 (= idle); read only at boot.
- **One ST-LINK.** `STM32_Programmer_CLI -c port=SWD` uses the first probe; several boards need the
  ST-LINK serial number tied to each COM port.

## Protocol

`HWID` (`0x000B`, query extension, read-only): DATA, 2 bytes big-endian. NACK
`ERROR_UNSUPPORTED_COMMAND` when the runtime reads no HWID. The handler is in TRT-Core
(`SystemService::register_hwid_command`); a runtime opts in after `BoardContext::set_hwid()`, so the
Arduino Uno's 12-entry handler table is unaffected.
