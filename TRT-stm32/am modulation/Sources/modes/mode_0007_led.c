#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0007_LED
// @mode-description: Addressable LED family mode (rings, strips). Placeholder: Base Mode only until the LED mode is written.

#include "mode.h"

// Addressable LED family mode (HWID 0111: rings, strips). Placeholder: Base Mode only until the
// led daughter-board mode is written.

const char mode_name[] = "mode_0007_led";

void mode_init(void)
{
}

void mode_loop(void)
{
}

#endif /* MODE_0007_LED */
