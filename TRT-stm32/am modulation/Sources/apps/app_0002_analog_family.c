#include "app_registry.h"

// ANALOG family (daughter-board HWID 0x2). Placeholder: registered and selected by HWID,
// family behaviour not implemented yet.

static void init(void)
{
}

static void loop(void)
{
}

const trt_app_t app_0002 = {
    .id = 0x0002,
    .name = "app_0002_analog_family",
    .hwid_family = 0x2,
    .init = init,
    .loop = loop,
};
