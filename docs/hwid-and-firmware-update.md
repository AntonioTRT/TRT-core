# HWID, modes and firmware update

> Version 1.0.0 milestone baseline (2026-11-26).

How a TRT board knows which daughter board it carries, which mode it must run, how the CLI shows
whether the two match, and how `trt board update` fixes a mismatch. The mode architecture itself
(standard modes, Base Mode, mismatch fallback, status LED, cross-platform rules) is in `modes.md`.
STM32 is implemented and validated on hardware. Arduino has a source-level Uno HWID/Base Mode
integration but still needs a board build and hardware validation; ESP32 is not yet implemented.

## Terminology

| | Board Address | Board ID | HWID | Mode ID |
|---|---|---|---|---|
| Answers | *How do I reach this board?* | *Which carrier board is it?* | *Which daughter board is connected?* | *Which mode is installed?* |
| Identifies | The TRT communication address in every frame | The carrier board, to select its board profile | The daughter board fitted to the carrier | The mode compiled into the firmware |
| Set by | Firmware board profile (`kBoardId` in `stm32_board_profile.h`: 201) | **Not implemented (TBD).** Planned: ADC resistor-divider identification | Hardware: ID pins D3..D6, read at boot | The build: `mode_<ID>_<name>`, `ACTIVE_MODE` in `mode_selector.h` |
| Changes when | The firmware profile changes | The carrier is replaced | The daughter board is swapped | The board is reflashed |
| Host | Every command: `trt board info <address>`; `trt boards` column `Addr` | Today: name, type and revision in `trt board info` | HWID `0x000B`; `trt board hwid` | ACTIVE_MODE `0x000A`; `trt board mode` |
| Example | `101`, `201`, `301` | `NUCLEO-L073RZ`, TRT Carrier RevA (future) | `0010` (= 2) | `mode_0002_analog` (ID 2, expects HWID 2) |

- **Board Address** is only how TRT talks to the board. It is not a hardware identifier and is the
  same in every mode image (201 on the STM32 carrier). Standalone boards use x01; boards chained behind
  master x01 get x02-x09 (`addressing.md`).
- **Board ID** will identify the carrier board itself. Until it exists, the carrier is described by
  the INFO name, family and revision.
- **HWID** is what the connected hardware *is*. The firmware reads it; flashing cannot change it.
- **Mode ID** is what the firmware *expects*: the 4 digits of the mode name are the HWID it drives.

Address != Board ID, Board ID != HWID, HWID != Mode ID. The board is correct when
**HWID read == mode ID of the installed mode**.

Naming debt: the code still calls the address `board_id` (protocol header field, `kBoardId`,
CLI internals). Only user-facing text uses "address". In code font, the wire field is `BOARD_ID`
(`protocol-v0.1-wire-format.md`); in prose it is the board address, never "Board ID".

Not to be confused with the Board ID above: the PlatformIO "board ID" in `tools/upload.py` (`uno`,
`esp32dev`) is a toolchain setting, and a module descriptor's `family` field (read at I2C 0x50 on
self-describing modules, HWID `0001`) must equal the HWID.

## HWID hardware (NUCLEO-L073RZ carrier)

| Pin | D6 (PB10) | D5 (PB4) | D4 (PB5) | D3 (PB3) |
|---|---|---|---|---|
| HWID bit | 3 | 2 | 1 | 0 |

VCC = 1, GND or open = 0 (internal pull-downs). The CLI prints the HWID as these four pins, D6 first,
so `0010` reads directly as D6 = 0, D5 = 0, D4 = 1, D3 = 0. In decimal that is 2, the number in the
mode name (`mode_0002_analog`). A carrier with nothing fitted reads `0000` (Base Mode). The meaning of
each code is fixed by `TRT_CHAINING_SPEC_v0.1` decision D-09 (in `trt_docs`); the code -> mode table is in
`modes.md`.

The HWID is read at boot (three identical samples, at most 50 attempts), before the mode touches any
pin, and then **re-read while the board runs** (`core/services/hwid_monitor`, STM32 and Arduino): one
sample every 100 ms, a new value accepted after 3 identical samples (~300 ms). A change updates the
HWID query, `trt boards` (MATCH / MISMATCH) and is announced by an immediate heartbeat; no reset is
needed. Validated on the NUCLEO by switching D4 to pull-up over SWD while running: the heartbeat
reported `0010` after ~270 ms and `trt board update --check` turned MISMATCH without a reset.
The installed mode keeps running after a change (reporting only); the planned Base Mode fallback
is described in `modes.md`.

### Platform metadata tags (source of truth for the CLI)

TRT-Core owns the pin knowledge; TRT-CLI keeps no table. Each platform has one profile header,
`boards/<platform>/runtime/<platform>_board_profile.h`, carrying `// @tag: value` comment lines that
`trt board hwid-pins --platform <platform>` reads:

| Tag | Value | Meaning |
|---|---|---|
| `@hwid-pins` | `D3=PB3 D4=PB5 D5=PB4 D6=PB10` | `<Arduino pin>=<MCU pin>`, **HWID bit 0 first** (D3 = bit 0, D6 = bit 3). Exactly 4 entries. |
| `@board-id` | `201` | Board ID; must equal `kBoardId` in the same header (checked by a CLI test). |
| `@board-id-pins` | free text (future) | Reserved for pin-based Board ID, read by a future `trt board board-id-pins`. |

A new platform adds `boards/<platform>/runtime/<platform>_board_profile.h` with `@hwid-pins`; no CLI change
is needed, and when you change the pins in code, change the tag in the same commit. Arduino has no
hand-written profile (`tools/upload.py` generates it), so its header is metadata only.

The Arduino runtime uses the pin numbers D3..D6 from that metadata. Since an Uno has no internal
pull-down, external pull-downs must define open/GND as zero and VCC as one. A bounded startup read
requires three equal samples within five reads; an unstable input leaves HWID unsupported. This
source-level integration has not yet been validated on an Arduino board.

## Reading the status

Every board view shows the same fields with the same words:

| Field | Meaning |
|---|---|
| Mode | ACTIVE_MODE: the mode installed in the firmware |
| HWID `read / expected` | Read from the ID pins / the mode ID of the installed mode |
| Status | `MATCH`, `MISMATCH`, `NO HWID` (firmware cannot read the HWID) or `NO MODE` (firmware declares no `mode_<ID>_*` mode, e.g. an image built before the rename) |

### `trt boards` (all boards; `trt discover` prints the same table after a rescan)

```text
Connected Boards
Addr  Transport  Name           Firmware       Mode              HWID         Status
201   COM9       am-modulation  0.1.0 #000001  mode_0002_analog  0010 / 0010  MATCH
HWID: read from hardware / expected by the installed mode
```

```text
Connected Boards
Addr  Transport  Name           Firmware       Mode            HWID         Status
201   COM9       am-modulation  0.1.0 #000001  mode_0000_base  0010 / 0000  MISMATCH
HWID: read from hardware / expected by the installed mode
  Board 201: update required. Run trt board update 201
```

### `trt board info <address>` (one board: same status block, then detail)

```text
+------------------------ Board 201 -------------------------+
|   Address        201                                       |
|   Name           am-modulation (STM32)                     |
|   Firmware       0.1.0  build 000001                       |
|   Mode           mode_0002_analog                          |
|   HWID           0010 / 0010  (read 2 / expected 2)        |
|   Status         MATCH  mode matches the hardware          |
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
`MISMATCH  mode is for other hardware`, followed by `Board 201: update required. Run trt board update 201`.

The status block (address, name, firmware + build, mode, HWID pair, status) is identical in
`trt boards`, `trt discover` and `trt board info`. Port, revision, protocol version, serial and
capabilities appear only in `trt board info`.

## Update: `trt board update <address>`

```powershell
trt board update 201 --check   # report only: exit 0 MATCH, exit 1 otherwise
trt board update 201           # if not MATCH: build, flash, reboot, verify
```

1. Read HWID, installed mode and board family over one serial connection.
2. Required mode: the single `Sources/modes/mode_<ID>_*.c` of the STM32 project with ID = HWID.
3. Compare and print the status (same HWID pair and wording as `trt boards`).
4. If the installed mode is not the required one: build it, flash it over SWD with verify and reset (the reboot).
5. Wait for the board to answer again (up to 20 s), re-read HWID and mode.
6. Verified MATCH: exit 0. Otherwise exit 1.

```text
  Board             201 (STM32, COM9)
  HWID              0010 / 0000  MISMATCH  (read / expected)
  Installed mode    mode_0000_base
  Required mode     mode_0002_analog

  MISMATCH - update required: mode_0000_base -> mode_0002_analog.
  ... build and flash output ...
  Waiting for the board to reboot...
  Board             201 (STM32, COM9)
  HWID              0010 / 0010  MATCH  (read / expected)
  Installed mode    mode_0002_analog
  Required mode     mode_0002_analog
  Updated and verified: mode_0002_analog is active.
```

Exit codes: 0 match / updated and verified; 1 mismatch with `--check`, no mode for the HWID,
non-STM32 board, build/flash/verification failure; 2 firmware cannot report a HWID (prints the
bootstrap steps below).

## Production workflow

```
Carrier only (no daughter board)
  -> HWID 0000
  -> mode_0000_base (Base Mode)            trt boards: 0000 / 0000  MATCH

Daughter board connected, board reset
  -> HWID changes (e.g. 0010)
  -> mismatch detected                     trt boards: 0010 / 0000  MISMATCH
  -> trt board update <address>            builds and flashes mode_0002_analog
  -> correct firmware installed, rebooted
  -> match achieved                        trt boards: 0010 / 0010  MATCH
```

Recommended operator steps (the same steps `trt`, `trt --help` and `trt help` show in the CLI):

1. Fit the daughter board to the carrier and connect the carrier over USB (ST-LINK).
2. `trt boards`. Read the Status column:
   - `MATCH`: done.
   - `MISMATCH` or `NO MODE`: continue with step 3.
   - `NO HWID`: the board runs firmware from before HWID support; do the bootstrap once (below), then step 2 again.
3. `trt board update <address>`. It ends with `Updated and verified` and exit code 0.
4. `trt boards` shows `MATCH` (optional confirmation; `update` already verified it).

For scripts and test stations, `trt board update <address> --check` (exit 0/1) is the go/no-go
gate and `trt board update <address>` the fix.

### Bootstrap: board without HWID support

```powershell
trt build stm32 mode_0000_base
trt flash stm32
trt discover            # the board now answers as 201 and shows its HWID
trt board update 201
```

## Validation on hardware (2026-11-26)

NUCLEO-L073RZ on COM9, ST-LINK V2J48M35, STM32CubeIDE 2.2.0 toolchain, daughter wiring D4 = VCC,
D3/D5/D6 = GND (HWID `0010`).

| Step | Result |
|---|---|
| `trt boards` with the analog mode installed | `0010 / 0010  MATCH` |
| Base Mode image flashed on a board with a daughter board | `trt boards`, `trt discover`, `trt board info 201`: `0010 / 0000  MISMATCH` + `Run trt board update 201` |
| `trt board update 201 --check` | MISMATCH, exit 1 |
| `trt board update 201` | Built, flashed, rebooted, verified, exit 0 |
| `trt boards`, `trt board info 201` | `0010 / 0010  MATCH` |
| After the programs -> modes rename: board still running the pre-rename image `app_0002_analog_family` | `0010 / ----  NO MODE`; `trt board update 201` installed and verified `mode_0002_analog` -> `MATCH` |

Earlier the same day (wiring with D3 = VCC by mistake) the board read `0001`, and `update` installed
and verified the blink mode, which had ID 0001 at the time (it is now `mode_0012_blink`; `0001` means a
self-describing module). The raw pins were confirmed over SWD in both cases.

### UART receive lock-up (found and fixed during validation)

The board stopped answering requests while still sending heartbeats ("No TRT response ... only event
frames"). Cause: the STM32 USART2 transport never cleared the overrun flag. When a byte arrives while
the firmware is busy (for example sending the blocking heartbeat), the USART sets ORE and stops
receiving until reset. Confirmed over SWD (`USART2_ISR` = `0x006210D8`, ORE set) and reproduced with
an image built before the fix. `Stm32UartTransport::receive()` now clears the receive error flags
(ORE, NE, FE, PE); a burst of 2000 junk bytes leaves ORE clear and the board answering.

## Open items

Tracked in `modes.md` (mismatch fallback, status LED, cross-platform) and `release-1.0-readiness.md`
(version blockers). In short: a board with the wrong image still runs that mode; images are built on
the host rather than released; every image reports firmware 0.1.0 / BUILD_ID 000001; flashing needs
SWD; Arduino and ESP32 have no HWID or mode layout yet; `STM32_Programmer_CLI -c port=SWD` uses the
first ST-LINK, so several boards need the probe serial number tied to each COM port.

## Protocol

`HWID` (`0x000B`, query extension, read-only): DATA, 2 bytes big-endian. NACK
`ERROR_UNSUPPORTED_COMMAND` when the runtime reads no HWID. The handler is in TRT-Core
(`SystemService::register_hwid_command`); a runtime opts in after `BoardContext::set_hwid()`, so the
Arduino Uno's 12-entry handler table is unaffected. `ACTIVE_MODE` (`0x000A`, formerly
ACTIVE_PROGRAM, same ID and payload): DATA, ASCII mode name.
