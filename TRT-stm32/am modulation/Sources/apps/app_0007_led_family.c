#include "app_registry.h"

// LED family (daughter-board HWID 0x7). Placeholder: registered and selected by HWID,
// family behaviour not implemented yet.

static void init(void)
{
}

static void loop(void)
{
}

const trt_app_t app_0007 = {
    .id = 0x0007,
    .name = "app_0007_led_family",
    .hwid_family = 0x7,
    .init = init,
    .loop = loop,
};
