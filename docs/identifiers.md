# TRT identifiers: Board ID, HWID, Application ID

Three identifiers exist in TRT. They answer different questions, come from different places and
**must never be used for one another**.

| Identifier | Identifies | Examples | Comes from | Status |
|---|---|---|---|---|
| **Board ID** | The hardware platform: the Carrier Board or main board | NUCLEO-L073RZ, TRT Carrier RevA, TRT Carrier RevB | Hardware. **Mechanism TBD** | **Name frozen. Implementation not decided.** |
| **HWID** | The module family of the daughter board plugged into a carrier connector | `0x2` Analog family, `0x3` Keypad family | 4 strap lines on the connector | Frozen (chaining spec D-09) |
| **Application ID** | A firmware application | `app_0000_idle`, `app_0003_keypad_family` | The application's file name and descriptor | Implemented (STM32 firmware) |

```
HWID            !=  Application ID
Board ID        !=  HWID
Board ID        !=  Application ID
```

Even where a HWID and an Application ID have the same number today (HWID `0x3` and
`app_0003_keypad_family`), that is a convenience of the current numbering and nothing more. The
only link between them is an explicit field of the application (`hwid_family`), never the
numbers being equal. HWID `0x1` (self-describing module) and `0xE` (factory fixture) have no
application with the same number, and one HWID family can have several applications.

## Board ID

- Names the **hardware platform itself**: the Carrier Board or main board, including its revision.
- Examples: NUCLEO-L073RZ, TRT Carrier RevA, TRT Carrier RevB.
- **Only the name "Board ID" is frozen.** How it is stored or read is still being evaluated. The
  options under consideration include a 2-bit hardware selection, a resistor divider read by an
  ADC, dedicated ID pins, or another method. **Nothing is decided and no document may describe
  one of them as the design.**
- Today the board profile is chosen at **build time** (for example `NUCLEO_L073RZ` or
  `TRT_CARRIER_G474`). Automatic selection of the board profile from a Board ID is future work,
  planned for when the TRT Carrier hardware exists.
- It does **not** identify the daughter board, and it is not the MCU.

## HWID

- Names the **module family** connected to a carrier connector. It is a 4-bit code read on the
  four lines `HWID_0..HWID_3`. Variant, revision and serial come from the module descriptor, not
  from the HWID.
- Codes are defined in `TRT_CHAINING_SPEC_v0.1.md` section 9:

  | HWID | Meaning |
  |---|---|
  | 0x0 | No module |
  | 0x1 | Self-describing module (read the descriptor) |
  | 0x2 | Analog family (potentiometers, sliders) |
  | 0x3 | Keypad family |
  | 0x4 | Encoder family |
  | 0x5 | OLED family (I2C display) |
  | 0x6 | TFT family (SPI display) |
  | 0x7 | LED family (addressable LED) |
  | 0x8-0xB | Reserved |
  | 0xC-0xD | Experimental / custom |
  | 0xE | Factory fixture |
  | 0xF | Fault or invalid |

- It does **not** identify the Carrier Board, the MCU or the platform.

## Application ID

- Names a **firmware application**: one file `app_<id>_<name>.c` with a descriptor `app_<id>`.
- `<id>` is 4 hexadecimal digits and is the authoritative identifier; the name suffix is for
  readability only. IDs are never reused.
- See [stm32-applications.md](stm32-applications.md) for the registry and how an application is
  selected from the HWID.

## How they relate

```
HARDWARE                                                    FIRMWARE
--------                                                    --------
Carrier Board / main board          Daughter board          Application registry
        |                                 |                         |
        v                                 v                         v
   Board ID                             HWID                 Application ID
 "which hardware                  "which module family     "which software
  platform is this?"               is connected?"           application is this?"
        |                                 |                         |
        v                                 v                         v
 selects the Board Profile      selects the application   identifies what runs
 (pins, clocks, drivers)        (through hwid_family)
```

Future flow (Board ID detection is not implemented; the board profile is a build-time choice today):

```
Board Profile --> Board ID

Carrier startup
      |
      v
Read HWID  -->  Select Application  -->  Run Application
                (registry lookup,         app_init(), app_loop()
                 or development override)
                (no module / unknown / fault: app_0000_idle)
```

Today, on a NUCLEO: the board profile is chosen at build time, there is no HWID hardware, and the
HWID is simulated (`-DTRT_HWID_DEFAULT=0x2`) or bypassed (`-DACTIVE_APP_OVERRIDE=0003`).

## A fourth thing that is easy to confuse: the protocol `BOARD_ID` field

Every TRT frame has a 2-byte header field named `BOARD_ID` (`protocol-v0.1-wire-format.md`).
It is **not** the Board ID above. It is the **protocol node address**: the value that tells a
host which node a frame is for, such as 2, 101, 201 and 301 today, or a path ID such as
`0x1100` for a slave node in a chain (chaining spec section 13).

| | Board ID | `BOARD_ID` (protocol field) |
|---|---|---|
| Identifies | the hardware platform | a node on the TRT link (an address) |
| Value today | none (mechanism TBD) | assigned in firmware (`kBoardId`, `BOARD_ID` in `tools/upload.py`) or by `CHAIN_ASSIGN_ID` |
| Frozen | the name only | field layout and name, in the wire format |

The wire format is frozen, so the field keeps its name. To avoid confusion:

- Write the wire field as `BOARD_ID` in code font, and call it "the protocol `BOARD_ID` field"
  or "node address" in prose. Never write plain "Board ID" for it.
- How a node's protocol `BOARD_ID` relates to its Board ID is **undecided**. Do not assume one
  derives from the other.
- Open: a future protocol revision could rename the field (for example `NODE_ID`) without
  changing its layout. That is a change-design-revision decision, not made here.

## Other identifiers (not the three above)

| Name | What it is |
|---|---|
| Module descriptor `family`, `variant`, `serial` | Detail read from a daughter board at I2C address 0x50. `family` must equal the HWID. |
| INFO `serial`, BUILD_ID | Per-unit placeholder and per-build number reported by the board |
| Board `type`, `name`, `revision` | Strings in the board profile and the INFO reply |
| ACTIVE_PROGRAM (command 0x000A) | Protocol command that returns the **application name** (with `:<reason>` on a fallback error). The command name is historical; it does not return the numeric Application ID |
| PlatformIO "board ID" | A PlatformIO tool setting such as `uno` (a toolchain board name), unrelated to the above |
| Command, capability, error and event IDs | Protocol vocabulary |

## Writing rules

1. **Board ID**: the hardware platform. Never use it for the protocol field, a HWID or an application.
2. **HWID**: the daughter-board module family only. Not "hardware ID", "module ID" or "board ID".
3. **Application ID**: a firmware application. Not "app number", "program ID" or "HWID".
4. Wire field: `BOARD_ID` in code font, described as the protocol node address.
5. Say "application", not "program" (the ACTIVE_PROGRAM command name is the one exception).
6. Do not document a Board ID mechanism as decided. Say "TBD".
