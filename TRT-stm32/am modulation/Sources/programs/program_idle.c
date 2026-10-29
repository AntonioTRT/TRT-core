#include "app_selector.h"

#if ACTIVE_PROGRAM == PROGRAM_IDLE

#include "app_program.h"

// TRT-Core runtime only; no application behaviour.

const char program_name[] = "program_idle";

void program_init(void)
{
}

void program_loop(void)
{
}

#endif /* PROGRAM_IDLE */
