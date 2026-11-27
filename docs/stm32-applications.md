# STM32 application registry and HWID selection

One STM32CubeIDE project, one TRT-Core codebase, **one firmware image**. Every application is
compiled in; at startup the daughter-board HWID picks which one runs.

Board profile selection (NUCLEO-L073RZ today, TRT carrier G474 later) stays a build-time
decision and is independent of this mechanism. Application code still contains the L073 register
accesses it had before; moving them behind a board layer is a separate step.

## Identifiers

Three different identifiers are involved; see [identifiers.md](identifiers.md).

| | Identifies | Used here |
|---|---|---|
| **Board ID** | The hardware platform (NUCLEO-L073RZ, TRT Carrier RevA/B). Mechanism TBD | Not implemented. The board profile is a build-time choice |
| **HWID** | Module family of the daughter board (4 bits) | Read at startup, selects the application |
| **Application ID** | A firmware application (`app_0003_...`) | The registry key |

HWID is not Application ID, Board ID is not HWID, Board ID is not Application ID. The protocol
`BOARD_ID` field (201 for this firmware) is a node address, not the Board ID.

## Startup flow

```
main()  ->  app_init():  TRT-Core up (setup + first poll, starts the clock)
                         read daughter HWID (debounced)
                         app_select(hwid, override)   -> application
                         report its name (ACTIVE_PROGRAM)
                         application->init()
        ->  app_loop():  TRT-Core poll, then application->loop(), forever
```

`main.c` only calls `app_init()` and `app_loop()`. TRT-Core is started and polled by
`app_launcher.c`; an application never calls it.

## Layout (`TRT-stm32/am modulation/`)

```
Sources/
  main.c               app_init(); loop { app_loop(); }
  app_launcher.c       startup flow above
  app_registry.h/.c    trt_app_t, app_find_by_id(), app_find_by_hwid()
  app_select.h/.c      selection policy (pure logic, host-testable)
  app_config.h         ACTIVE_APP_OVERRIDE
  hwid.h/.c            hwid_read_raw() (GPIO read), hwid_read() (debounce)
  hwid_board.h         HWID pin mapping (the only board-specific part)
  app_time.h/.c        microsecond time for applications
  apps/app_<id>_<name>.c   one file per application
tests/app_select_test.c    host-side test of the policy
```

`app_registry_gen.c` is generated into the build directory by `CMakeLists.txt`.

## Applications

`<id>` is 4 **hexadecimal** digits, never reused. An application ID is not a HWID: the HWID is the
4-bit family code of the daughter board (`TRT_CHAINING_SPEC_v0.1.md` section 9). The link between
them is each application's `hwid_family` field only.

| ID | File | HWID family | Behaviour |
|---|---|---|---|
| 0x0000 | `app_0000_idle` | none | TRT-Core only. The fallback (mandatory). |
| 0x0001 | `app_0001_signal_generator` | none | 500 Hz, 50 % pulse train on DAC1 / PA4 |
| 0x0002 | `app_0002_analog_family` | 0x2 | placeholder |
| 0x0003 | `app_0003_keypad_family` | 0x3 | placeholder |
| 0x0004 | `app_0004_encoder_family` | 0x4 | placeholder |
| 0x0005 | `app_0005_oled_family` | 0x5 | placeholder |
| 0x0006 | `app_0006_tft_family` | 0x6 | placeholder |
| 0x0007 | `app_0007_led_family` | 0x7 | placeholder |
| 0x0900 | `app_0900_blink` | 0xC (temporary) | Toggles LD2 (PA5) every 500 ms. Bring-up; HWID 0xC (experimental) is bound to it only to validate HWID detection and selection. Revert to none afterwards. |

ID ranges: `0x0000` idle, `0x0001..0x00FF` production, `0x0900..0x09FF` bring-up/test.
The family applications 0x0002..0x0007 are registered and selected by HWID but are empty
placeholders; their behaviour is not implemented. HWID 0x1 (self-describing) and 0xE (factory
fixture) have no application and fall back to idle.

## Selection rules

| Condition | Application | Error |
|---|---|---|
| `ACTIVE_APP_OVERRIDE` set | that application (HWID is not even read) | no |
| override ID not registered | `app_0000_idle` | yes |
| HWID `0x0` (nothing attached) | `app_0000_idle` | no |
| HWID `0xF` (fault / invalid) | `app_0000_idle` | yes |
| HWID `0x1..0xE`, one application has that `hwid_family` | that application | no |
| HWID `0x1..0xE`, none (unknown HWID: `0x1`, `0x8..0xB`, `0xD`, `0xE`; `0xC` is temporarily bound to `app_0900_blink`) | `app_0000_idle` | no |
| HWID `0x1..0xE`, more than one | `app_0000_idle` | yes |

HWID `0x1` (self-describing module) needs the descriptor read, which is not implemented, so it
falls back like any other unserved code.

**Where the error shows.** There is no board indicator yet and STATUS has no error field, so the
ACTIVE_PROGRAM name carries it: `trt board active-program` prints e.g. `app_0000_idle:hwid_fault`,
`app_0000_idle:ambiguous_hwid_4`, `app_0000_idle:unknown_override`.
`app_selection()` returns the same information to a debugger. Replace this once the board profile
can drive an LED or STATUS can carry it.

## Reading the HWID

`hwid_read_raw()` (in `hwid.c`) samples the four HWID lines: lazy GPIO init, inputs only, no
internal pull (the 10 kOhm pull-downs are external). The pin mapping is isolated in
`Sources/hwid_board.h` (`HWID_BITn_PORT` / `HWID_BITn_PIN`); only that file changes for another
board. Current temporary NUCLEO-L073RZ prototype mapping: HWID[0..3] = D3, D4, D5, D6 = PB3, PB5, PB4, PB10
(taken from the Zephyr board definition; confirm against UM1724). It will move to the TRT carrier
later. A build with `-DTRT_HWID_DEFAULT=0x..` skips the pins and returns that value (simulation).

`hwid_read()` follows the chaining spec: a code is accepted after 5 identical reads 10 ms apart
(about 40 ms at boot). Lines still changing after 1 s count as `0xF`. TRT-Core is polled while it
waits.

To simulate a daughter board on a NUCLEO: `-DTRT_HWID_DEFAULT=0x2` (CLI: `trt build stm32 --hwid 0x2`).

## Adding an application

1. Create `Sources/apps/app_<id>_<name>.c`, lowercase hex ID. Make everything `static` except one
   descriptor, which must be named `app_<id>`:

   ```c
   #include "app_registry.h"

   static void init(void) { /* ... */ }
   static void loop(void) { /* return quickly */ }

   const trt_app_t app_0002 = {
       .id = 0x0002,
       .name = "app_0002_potentiometer_reader",   /* the file name */
       .hwid_family = 0x2,                         /* or TRT_HWID_NONE */
       .init = init, .loop = loop,
   };
   ```

2. Nothing else. `main.c`, `CMakeLists.txt` and the CLI need no edit. At configure time CMake
   checks that the file name, `.id` and `.name` agree, that IDs are unique, that `app_0000` exists
   and that the file name is well formed, and fails with a message if not. It does **not** check
   that two applications claim the same `hwid_family`; that is reported at run time as
   `ambiguous`.

Rules: `loop` must not block for more than a few ms; do not touch SysTick, SYSCLK, USART2 or
PA2/PA3 (TRT-Core owns them). All applications' static data is linked into the one image, so
RAM use is the sum of all of them.

## Development override

Run one application and skip HWID selection:

- Build: `-DACTIVE_APP_OVERRIDE=0003` (4 hex digits), or `trt build stm32 0003`.
- CubeIDE: uncomment `#define ACTIVE_APP_OVERRIDE 0x0003` in `app_config.h` (hex literal).

CMake rejects an ID with no matching file. Leave it unset for normal operation.

## Build and flash

`trt list-programs stm32` lists `Sources/apps/app_*.c`.

`trt build stm32 [application]` (never flashes):

- no application: the common image, `artifacts/firmware/firmware.elf`, HWID-selected;
- an application name or ID: a development image that always runs it,
  `artifacts/<app_name>/<app_name>.elf`.

It always passes `ACTIVE_APP_OVERRIDE` and `TRT_HWID_DEFAULT` (empty = unset), so values cached by an
earlier build cannot leak in. `trt flash stm32 [firmware|application]` flashes a stored artifact
with `STM32_Programmer_CLI` and never builds. `trt flash stm32 --platformio` is the unchanged legacy
PlatformIO upload. `build/` and `artifacts/` are git-ignored; CubeIDE keeps using `Debug/`.

## Validation

Not yet done: this machine has no C compiler, CMake or ARM toolchain, so none of the firmware,
the CMake generation or `app_select_test.c` has been built or run. On a machine with them:

0. Host test: `cc -std=c11 -Wall -Werror -I../Sources app_select_test.c ../Sources/app_registry.c ../Sources/app_select.c -o t && ./t` from `tests/`.
1. `trt list-programs stm32` shows the ten applications.
2. `trt build stm32`, `trt flash stm32`, `trt board active-program`: `app_0000_idle`
   (HWID default 0x0). `trt discover` and `trt listen` still work.
3. `trt build stm32 --hwid 0xF`: `app_0000_idle:hwid_fault`. `--hwid 0x2`: `app_0002_analog_family`; `--hwid 0x1`: `app_0000_idle` (no error).
4. `trt build stm32 0900`: LD2 blinks, name `app_0900_blink`. `trt build stm32 0001`: 500 Hz on PA4.
5. Add a throw-away `app_0002_*.c` with `.hwid_family = 0x2`, rebuild with `--hwid 0x2`: it runs
   with no other file edited.
6. Negative: duplicate ID, wrong `.id`, wrong `.name`, or a bad override ID must stop CMake with a message.

## Limitations

- Selection happens once at startup; there is no hot-plug, no `stop()` hook and no descriptor
  (HWID `0x1`) handling yet. Later work, not implied by the current design.
- Several modules at once (several carrier ports) are not supported: one application runs.
- The TRT USART2 transport sends blocking, so the 1 s heartbeat (~14 bytes) stretches one
  pulse by ~1.2 ms in `app_0001_signal_generator`.
- The protocol `BOARD_ID`/identity come from `boards/stm32/runtime/stm32_board_profile.h` (ID 201,
  `am-modulation`), not the PlatformIO project's ID 2.
- The error indication is only the ACTIVE_PROGRAM suffix (see above).
