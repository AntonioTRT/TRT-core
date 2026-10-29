#pragma once

// Contract implemented by every application (programs/program_<name>.c).
// TRT-Core is started and polled by app_launcher.c, never by the application.
//
// Rules for applications:
//  - program_loop() must return quickly (no blocking longer than a few ms);
//    the TRT runtime is polled between calls.
//  - Define program_name, program_init() and program_loop().
//  - Do not reconfigure SysTick, HSI16 as SYSCLK, USART2 or PA2/PA3: TRT-Core owns them.
#ifdef __cplusplus
extern "C" {
#endif

// Application name, reported to the host by the ACTIVE_PROGRAM query. Must equal the file name
// without extension (program_<name>), which is what `trt list-programs stm32` shows.
extern const char program_name[];

void program_init(void);
void program_loop(void);

#ifdef __cplusplus
}
#endif
