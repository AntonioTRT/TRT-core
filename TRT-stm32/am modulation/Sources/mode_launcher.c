#include "launcher.h"
#include "hwid.h"
#include "mode.h"
#include "trt_runtime.h"

// Glue between main.c (launcher only) and the selected mode.
// Base Mode (TRT-Core: discovery, information, HWID, update, heartbeat) is started here, once,
// for every image; the mode runs on top of it.
//
// Planned (docs/modes.md, "Mismatch behaviour"): when the HWID does not match the mode ID, skip
// mode_init()/mode_loop() and stay in Base Mode, so a wrong image never drives the daughter board.

void launcher_init(void)
{
    trt_runtime_set_hwid(hwid_read());  // before the mode touches any pin
    trt_runtime_set_hwid_reader(hwid_sample);  // TRT-Core re-reads it while running
    trt_runtime_set_active_mode(mode_name);
    trt_runtime_setup();
    mode_init();
}

void launcher_loop(void)
{
    trt_runtime_poll();  // first, so SysTick is running before the mode reads time
    mode_loop();
}
