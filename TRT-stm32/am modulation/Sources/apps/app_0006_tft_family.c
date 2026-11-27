#include "app_registry.h"

// TFT family (daughter-board HWID 0x6). Placeholder: registered and selected by HWID,
// family behaviour not implemented yet.

static void init(void)
{
}

static void loop(void)
{
}

const trt_app_t app_0006 = {
    .id = 0x0006,
    .name = "app_0006_tft_family",
    .hwid_family = 0x6,
    .init = init,
    .loop = loop,
};
