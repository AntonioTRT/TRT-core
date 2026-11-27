#include "app_registry.h"

// ENCODER family (daughter-board HWID 0x4). Placeholder: registered and selected by HWID,
// family behaviour not implemented yet.

static void init(void)
{
}

static void loop(void)
{
}

const trt_app_t app_0004 = {
    .id = 0x0004,
    .name = "app_0004_encoder_family",
    .hwid_family = 0x4,
    .init = init,
    .loop = loop,
};
