#include "app_registry.h"

// KEYPAD family (daughter-board HWID 0x3). Placeholder: registered and selected by HWID,
// family behaviour not implemented yet.

static void init(void)
{
}

static void loop(void)
{
}

const trt_app_t app_0003 = {
    .id = 0x0003,
    .name = "app_0003_keypad_family",
    .hwid_family = 0x3,
    .init = init,
    .loop = loop,
};
