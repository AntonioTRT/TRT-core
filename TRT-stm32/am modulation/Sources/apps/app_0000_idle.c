#include "app_registry.h"

// Mandatory fallback: TRT-Core only, no application behaviour. Selected for HWID 0x0 (nothing
// attached), HWID 0xF (fault, with an error reported), an HWID nothing serves, or a bad override.

static void idle_init(void)
{
}

static void idle_loop(void)
{
}

const trt_app_t app_0000 = {
    .id = 0x0000,
    .name = "app_0000_idle",
    .hwid_family = TRT_HWID_NONE,
    .init = idle_init,
    .loop = idle_loop,
};
