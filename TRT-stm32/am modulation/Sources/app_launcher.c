#include "app.h"
#include "app_program.h"
#include "hwid.h"
#include "trt_runtime.h"

// Glue between main.c (launcher only) and the selected application.
// TRT-Core support is added here, once, for every application.

void app_init(void)
{
    trt_runtime_set_hwid(hwid_read());  // before the application touches any pin
    trt_runtime_set_active_program(program_name);
    trt_runtime_setup();
    program_init();
}

void app_loop(void)
{
    trt_runtime_poll();  // first, so SysTick is running before the application reads time
    program_loop();
}
