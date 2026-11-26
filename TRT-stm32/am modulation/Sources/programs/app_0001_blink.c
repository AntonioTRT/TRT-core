#include "app_selector.h"

#if ACTIVE_PROGRAM == APP_0001_BLINK

#include <stdint.h>
#include "app_program.h"
#include "app_time.h"

#define RCC_IOPENR   (*(volatile uint32_t *)(0x4002102C))
#define GPIOA_MODER  (*(volatile uint32_t *)(0x50000000))
#define GPIOA_ODR    (*(volatile uint32_t *)(0x50000014))

#define BLINK_HALF_PERIOD_US 500000U

static uint32_t last_toggle_us;

const char program_name[] = "app_0001_blink";

void program_init(void)
{
    RCC_IOPENR |= (1U << 0);                                // GPIOA clock
    GPIOA_MODER = (GPIOA_MODER & ~(3U << (5 * 2))) | (1U << (5 * 2));  // PA5 (LD2) output
    last_toggle_us = app_time_us();
}

void program_loop(void)
{
    const uint32_t now = app_time_us();
    if ((uint32_t)(now - last_toggle_us) >= BLINK_HALF_PERIOD_US)
    {
        last_toggle_us = now;
        GPIOA_ODR ^= (1U << 5);
    }
}

#endif /* APP_0001_BLINK */
