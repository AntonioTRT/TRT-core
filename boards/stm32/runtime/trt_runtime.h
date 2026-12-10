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

// Mode-specific command (MODE_COMMAND 0x0030). A mode that wants host commands calls this once from
// mode_init(); modes that do not never answer 0x0030 (NACK unsupported command). Request payload = mode ID
// (1 byte) + mode-defined bytes. The handler fills `reply` (up to 16 bytes, `*reply_length` bytes, 0 = none)
// and returns TRT_MODE_CMD_OK (ACK, or DATA when a reply was given), TRT_MODE_CMD_INVALID (NACK invalid
// argument) or TRT_MODE_CMD_UNAVAILABLE (NACK unsupported command).
#define TRT_MODE_CMD_OK          0U
#define TRT_MODE_CMD_INVALID     1U
#define TRT_MODE_CMD_UNAVAILABLE 2U
typedef uint8_t (*trt_mode_command_fn)(const uint8_t* payload, uint8_t length, uint8_t* reply,
                                       uint8_t* reply_length);
void trt_runtime_set_mode_command(trt_mode_command_fn handler);

// HWID currently accepted by the running HWID monitor (what the HWID query reports); 0xFFFF if none was read.
uint16_t trt_runtime_hwid(void);

void trt_runtime_setup(void);
void trt_runtime_poll(void);

// Called by a mode (from mode_init(), after trt_runtime_setup()) to make one of its variables readable by
// the host: the ANALOG_READ query (0x000C) for ``input`` (0 = A0, 1 = A1, ...) then answers with the
// variable's current value. The mode keeps reading the physical input itself; the runtime only reports
// the latest value (clamped to 0..65535). Until a mode publishes an input, ANALOG_READ is not registered
// (NACK unsupported, as before). Returns 0 for an input number above 7. Same call as the Arduino runtime.
int trt_runtime_publish_analog(uint8_t input, const volatile int* value);

#ifdef __cplusplus
}
#endif
