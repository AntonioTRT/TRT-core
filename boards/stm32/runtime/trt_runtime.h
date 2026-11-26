#pragma once

#include <stdint.h>

// Entry points wired into the STM32CubeIDE project's app_init()/app_loop()
// (see TRT-stm32/am modulation/Sources/app_launcher.c). Declared with C linkage
// so a plain-C app_*.c translation unit can call into this C++ runtime.
#ifdef __cplusplus
extern "C" {
#endif

// Name reported by the ACTIVE_PROGRAM query. Optional; call before trt_runtime_setup()
// (app_launcher.c does this for every application). The string must outlive the runtime.
void trt_runtime_set_active_program(const char* name);

// Hardware ID (HWID) read from the daughter-board ID pins, reported by the HWID query (0x000B).
// Optional; call before trt_runtime_setup(). Without it, HWID is reported as unsupported.
void trt_runtime_set_hwid(uint16_t hwid);

void trt_runtime_setup(void);
void trt_runtime_poll(void);

#ifdef __cplusplus
}
#endif
