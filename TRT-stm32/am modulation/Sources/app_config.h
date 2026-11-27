#pragma once

#include <stdint.h>

// Development override: run this application and skip HWID selection entirely.
//
//   - Build:       cmake ... -DACTIVE_APP_OVERRIDE=0003   (what `trt build stm32 <app>` does)
//   - CubeIDE:     uncomment the line below (write the ID as a hexadecimal literal)
//
// Leave it undefined for normal operation: the application then follows the daughter-board HWID.
// IDs are 4 hexadecimal digits (0x0003, 0x000A), never a decimal or octal literal.
//
// #define ACTIVE_APP_OVERRIDE 0x0003

#ifdef ACTIVE_APP_OVERRIDE
#define APP_OVERRIDE_ID ((int32_t)(ACTIVE_APP_OVERRIDE))
#else
#define APP_OVERRIDE_ID ((int32_t)-1)
#endif
