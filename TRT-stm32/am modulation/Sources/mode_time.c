#include "mode_time.h"

#define SYST_CVR (*(volatile uint32_t *)0xE000E018U)  // counts down, 24-bit

uint32_t mode_time_us(void)
{
    static uint32_t last;
    static uint32_t ticks;
    static uint32_t us;
    const uint32_t now = SYST_CVR;
    ticks += (last - now) & 0x00FFFFFFU;
    last = now;
    us += ticks / 16U;
    ticks %= 16U;
    return us;
}
