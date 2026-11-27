#pragma once

#include <stdint.h>

// Read-only microsecond time for applications, derived from the free-running
// SysTick counter that the TRT runtime starts (HSI16 = 16 MHz) on its first poll.
// Never writes SysTick. Wraps after ~71 min; compare with unsigned subtraction.
// Must be sampled more often than every ~1 s.
uint32_t mode_time_us(void);
