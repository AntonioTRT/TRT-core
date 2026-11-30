#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0000_BASE
// @mode-description: Base Mode: TRT-Core alone (discovery, information, HWID, update, heartbeat) with no daughter board fitted. The recovery / maintenance runtime.

#include "mode.h"

// Base Mode (HWID 0000): no daughter board fitted. The TRT recovery / maintenance runtime alone:
// TRT-Core, discovery, information, HWID, update, heartbeat. No mode behaviour on top.

const char mode_name[] = "mode_0000_base";

void mode_init(void)
{
}

void mode_loop(void)
{
}

#endif /* MODE_0000_BASE */
