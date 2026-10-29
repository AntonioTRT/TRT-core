#include "app_selector.h"

#ifdef PROGRAM4_ENABLED

#include "program4.h"
#include "trt_runtime.h"

void app_init(void)
{
    trt_runtime_setup();
}

void app_loop(void)
{
    trt_runtime_poll();
}

#endif /* PROGRAM4_ENABLED */
