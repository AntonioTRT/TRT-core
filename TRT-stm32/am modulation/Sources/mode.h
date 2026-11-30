#pragma once

// Contract implemented by every mode (modes/mode_<ID>_<name>.c).
// TRT-Core (Base Mode) is started and polled by mode_launcher.c, never by the mode.
//
// Rules for modes:
//  - mode_loop() must return quickly (no blocking longer than a few ms);
//    the TRT runtime is polled between calls.
//  - Define mode_name, mode_init() and mode_loop().
//  - Add one line `// @mode-description: <what the mode does>` near the top of the file:
//    `trt list-modes stm32 <HWID>` shows it (the CLI keeps no description table).
//  - Do not reconfigure SysTick, HSI16 as SYSCLK, USART2 or PA2/PA3: TRT-Core owns them.
//  - Do not reconfigure the HWID pins PB3, PB4, PB5, PB10 (see hwid.h).
#ifdef __cplusplus
extern "C" {
#endif

// Mode name, reported to the host by the ACTIVE_MODE query (0x000A). Must equal the file name
// without extension (mode_<ID>_<name>), which is what `trt list-modes stm32` shows and what
// `trt board update` compares against the board's HWID.
extern const char mode_name[];

void mode_init(void);
void mode_loop(void);

#ifdef __cplusplus
}
#endif
