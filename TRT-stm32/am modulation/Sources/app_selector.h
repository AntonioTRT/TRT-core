#pragma once

// Application registry and selection.
//
// Production scheme: one firmware image = TRT-Core + one application. Each application is
// programs/app_<HWID>_<name>.c, where <HWID> is the 4-digit hardware ID of the daughter board it
// drives, and its ID below equals that HWID. The board reads its HWID at boot (hwid.h) and reports
// it with the HWID query, so the host can check that the installed application matches the board.
//
// Each file is guarded by `#if ACTIVE_PROGRAM == APP_<HWID>_<NAME>`, so exactly one is compiled.
// Select it by editing ACTIVE_PROGRAM, or from the build with -DACTIVE_PROGRAM=APP_<HWID>_<NAME>
// (what `trt build stm32 app_<hwid>_<name>` and `trt board update <id>` do).

#define APP_0000_IDLE            0  // no daughter board: TRT-Core only
#define APP_0001_BLINK           1  // development: blinks LD2
#define APP_0002_ANALOG_FAMILY   2  // DAC1 / PA4 pulse train
#define APP_0003_KEYPAD_FAMILY   3  // placeholder
#define APP_0004_ENCODER_FAMILY  4  // placeholder

#ifndef ACTIVE_PROGRAM
#define ACTIVE_PROGRAM APP_0001_BLINK
#endif
