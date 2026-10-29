#pragma once

// Entry points called from the generated Arduino wrapper (tools/upload.py):
// setup() -> trt_runtime_setup(), loop() -> trt_runtime_poll().
void trt_runtime_setup();
void trt_runtime_poll();
