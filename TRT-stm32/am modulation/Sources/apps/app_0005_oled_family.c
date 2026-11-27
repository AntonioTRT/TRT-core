#include "app_registry.h"

// OLED family (daughter-board HWID 0x5). Placeholder: registered and selected by HWID,
// family behaviour not implemented yet.

static void init(void)
{
}

static void loop(void)
{
}

const trt_app_t app_0005 = {
    .id = 0x0005,
    .name = "app_0005_oled_family",
    .hwid_family = 0x5,
    .init = init,
    .loop = loop,
};
