#pragma once

#include <stdint.h>

// Entry points wired into the STM32CubeIDE project's launcher_init()/launcher_loop()
// (see TRT-stm32/am modulation/Sources/mode_launcher.c). Declared with C linkage
// so plain-C mode_*.c translation units can call into this C++ runtime.
#ifdef __cplusplus
extern "C" {
#endif

// Name reported by the ACTIVE_MODE query. Optional; call before trt_runtime_setup()
// (mode_launcher.c does this for every mode). The string must outlive the runtime.
void trt_runtime_set_active_mode(const char* name);

// Hardware ID (HWID) read from the daughter-board ID pins, reported by the HWID query (0x000B).
// Optional; call before trt_runtime_setup(). Without it, HWID is reported as unsupported.
void trt_runtime_set_hwid(uint16_t hwid);

// One raw sample of the HWID lines, used to re-read the HWID while running (a daughter-board change
// is reported without a reset). Optional; call before trt_runtime_setup().
void trt_runtime_set_hwid_reader(uint16_t (*reader)(void));

// A mode reports an event to the host (MODULE_EVENT 0x9003, payload = mode ID + up to 8 data bytes).
// Same event channel as the heartbeat; the heartbeat itself is unchanged. Blocks ~1.5 ms (UART send).
void trt_runtime_send_module_event(uint8_t mode_id, const uint8_t* data, uint8_t length);

void trt_runtime_setup(void);
void trt_runtime_poll(void);

#ifdef __cplusplus
}
#endif
