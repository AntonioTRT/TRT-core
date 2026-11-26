#include "app_selector.h"

#if ACTIVE_PROGRAM == APP_0000_IDLE

#include "app_program.h"

// HWID 0: no daughter board fitted. TRT-Core runtime only; no application behaviour.

const char program_name[] = "app_0000_idle";

void program_init(void)
{
}

void program_loop(void)
{
}

#endif /* APP_0000_IDLE */
