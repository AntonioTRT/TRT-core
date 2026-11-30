#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0006_DISPLAY_SPI
// @mode-description: SPI display family mode (TFT). Placeholder: Base Mode only until the display mode is written.

#include "mode.h"

// SPI display family mode (HWID 0110: TFT). Placeholder: Base Mode only until the
// display daughter-board mode is written.

const char mode_name[] = "mode_0006_display_spi";

void mode_init(void)
{
}

void mode_loop(void)
{
}

#endif /* MODE_0006_DISPLAY_SPI */
