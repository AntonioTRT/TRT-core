#pragma once

#include <stdint.h>

void trt_runtime_setup();
void trt_runtime_poll();

// Called by a mode (from its setup()) to make one of its variables readable by the host: the ANALOG_READ
// query (0x000C) for ``input`` (0 = A0, 1 = A1, ...) answers with the variable's current value. The mode
// keeps reading the physical input itself; the runtime only reports the latest value. Values outside
// 0..65535 are clamped. Returns false for an input number above 7.
bool trt_runtime_publish_analog(uint8_t input, const volatile int* value);
