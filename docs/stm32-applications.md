# STM32 multi-application workspace

One STM32CubeIDE project, one TRT-Core codebase, any number of applications.

## Architecture

```
TRT-core/
  trt-core/                       single TRT-Core implementation (never copied)
  boards/stm32/runtime/           STM32 adapter: trt_runtime_setup()/trt_runtime_poll()
  TRT-stm32/am modulation/        the single STM32CubeIDE project (CMake)
    CMakeLists.txt                compiles Sources/**/*.c + trt-core + boards/stm32/runtime
    Sources/
      main.c                      launcher only: app_init(); loop { app_loop(); }
      app_launcher.c              app_init/app_loop: starts and polls TRT-Core, calls the application
      app_selector.h              application IDs and ACTIVE_PROGRAM
      app_program.h               contract: program_name, program_init() / program_loop()
      app_time.h/.c               read-only microsecond time from the SysTick TRT starts
      programs/program_<name>.c   one file per application
```

Call flow: `main.c` -> `app_init()` = `trt_runtime_setup()` then `program_init()`;
`app_loop()` = `trt_runtime_poll()` then `program_loop()`. TRT-Core is therefore
present in every application automatically, and the application never calls it.

## Selecting the application

`Sources/app_selector.h` defines an ID per application and
`ACTIVE_PROGRAM` (default `PROGRAM_BLINK`). Two ways to select:

- CubeIDE: edit the `ACTIVE_PROGRAM` line (unchanged workflow; no `main.c` edit).
- Command line: `-DACTIVE_PROGRAM=PROGRAM_<NAME>` (CMake variable `ACTIVE_PROGRAM`,
  used by `trt flash stm32 program_<name>`). It overrides the header.

Each `program_<name>.c` is wrapped in `#if ACTIVE_PROGRAM == PROGRAM_<NAME>`, so
exactly one application is compiled; the rest compile to nothing.

## Applications

| Name | ID | Behaviour |
|---|---|---|
| `program_blink` | `PROGRAM_BLINK` | Toggles LD2 (PA5) every 500 ms |
| `program_pulse_train` | `PROGRAM_PULSE_TRAIN` | 500 Hz, 50 % pulse train on DAC1 / PA4 (3.3 V / 0 V), the signal generator output |
| `program_idle` | `PROGRAM_IDLE` | TRT-Core only (the former `program4`) |

## Adding an application

1. Create `Sources/programs/program_<name>.c` defining `program_name` (the file name without
   extension; reported to the host by the ACTIVE_PROGRAM query), `program_init()` and
   `program_loop()` (see `app_program.h`), wrapped in `#if ACTIVE_PROGRAM == PROGRAM_<NAME>`.
2. Register: add `#define PROGRAM_<NAME> <next number>` to `Sources/app_selector.h`.
3. Select: set `ACTIVE_PROGRAM`, or run `trt flash stm32 program_<name>`.

`main.c`, `CMakeLists.txt` and the TRT CLI need no edits: CMake globs
`Sources/**/*.c` and the CLI lists `Sources/programs/program_*.c`.

Rules: `program_loop()` must not block for more than a few ms; do not touch
SysTick, SYSCLK, USART2 or PA2/PA3 (TRT-Core owns them); the TRT clock is only
valid if the runtime is polled at least once per second.

## Discovering applications

`trt list-programs stm32` lists every application, one per line, by scanning
`Sources/programs/program_*.c`. Adding a file there is enough for it to appear;
no registry for the CLI to update. It is read-only.

## Build and flash are separate

`trt build stm32 <program>`:

1. Finds the CubeIDE project and checks the name against `Sources/programs/program_*.c`.
2. Configures `build/<program>/` with `cubeide-gcc.cmake`, `-DACTIVE_PROGRAM=PROGRAM_<NAME>`.
3. Builds (TRT-Core and the STM32 runtime are compiled from their single repo location).
4. Stores `artifacts/<program>/<program>.elf` and updates `artifacts/latest.json`. No flashing.

`trt flash stm32 [program]` flashes a stored artifact (the latest, or the named one) with
`STM32_Programmer_CLI -c port=SWD -w <elf> -v -rst` and never builds.
`trt flash stm32 --platformio` is the unchanged legacy PlatformIO upload.
`build/` and `artifacts/` are git-ignored; CubeIDE keeps using `Debug/`.

## Validation

0. `trt list-programs stm32` shows `program_blink`, `program_idle`, `program_pulse_train`.
1. `trt build stm32 program_blink`, then `trt flash stm32`: LD2 blinks at 1 Hz; `trt discover` finds the board.
2. `trt build stm32 program_pulse_train`, then `trt flash stm32`: PA4 shows a 500 Hz square wave; LD2 stays off;
   `trt discover` and `trt listen` (heartbeat, board 201) still work.
3. `trt flash stm32 program_blink` (no rebuild) to confirm switching back. Repeat from STM32CubeIDE by editing `ACTIVE_PROGRAM`.

## Limitations

- Not built or run yet: this machine has no ARM toolchain or CMake. Validate per above.
- The TRT USART2 transport sends blocking, so the 1 s heartbeat (~14 bytes) stretches one
  pulse by ~1.2 ms in `program_pulse_train`.
- Applications are selected at build time, one per firmware image.
- The CubeIDE project files that commit `b8ef28f` deleted from git (`main.c`, startup, linker
  script, `.cproject`, ...) were restored from history because they were missing from the working tree.
- Board ID/identity come from `boards/stm32/runtime/stm32_board_profile.h` (ID 201,
  `am-modulation`), not the PlatformIO project's ID 2.
