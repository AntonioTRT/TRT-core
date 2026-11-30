#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0005_DISPLAY_I2C
// @mode-description: I2C display family mode (OLED). Placeholder: Base Mode only until the display mode is written.

#include "mode.h"

// I2C display family mode (HWID 0101: OLED). Placeholder: Base Mode only until the
// display daughter-board mode is written.

const char mode_name[] = "mode_0005_display_i2c";

void mode_init(void)
{
}

void mode_loop(void)
{
}

#endif /* MODE_0005_DISPLAY_I2C */
