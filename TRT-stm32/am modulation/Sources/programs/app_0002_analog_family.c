#include "app_selector.h"

#if ACTIVE_PROGRAM == APP_0002_ANALOG_FAMILY

#include <stdint.h>
#include "app_program.h"
#include "app_time.h"

// Analog family (HWID 2). Pulse train on DAC channel 1 / PA4 (Arduino A2), same output as the signal
// generator example: 3.3 V / 0 V, 1 ms high + 1 ms low (500 Hz, 50 % duty).

#define RCC_IOPENR   (*(volatile uint32_t *)(0x4002102C))
#define RCC_APB1ENR  (*(volatile uint32_t *)(0x40021038))
#define GPIOA_MODER  (*(volatile uint32_t *)(0x50000000))
#define DAC_CR       (*(volatile uint32_t *)(0x40007400))
#define DAC_DHR12R1  (*(volatile uint32_t *)(0x40007408))

#define PULSE_HALF_PERIOD_US 1000U

static uint32_t last_edge_us;
static uint8_t level_high;

const char program_name[] = "app_0002_analog_family";

void program_init(void)
{
    RCC_IOPENR  |= (1U << 0);            // GPIOA clock
    RCC_APB1ENR |= (1U << 29);           // DAC clock
    GPIOA_MODER |= (3U << (4 * 2));      // PA4 analog
    DAC_CR      |= (1U << 0);            // enable DAC channel 1
    DAC_DHR12R1 = 4095U;
    level_high = 1;
    last_edge_us = app_time_us();
}

void program_loop(void)
{
    const uint32_t now = app_time_us();
    if ((uint32_t)(now - last_edge_us) >= PULSE_HALF_PERIOD_US)
    {
        last_edge_us += PULSE_HALF_PERIOD_US;  // keep the period free of loop jitter
        level_high = !level_high;
        DAC_DHR12R1 = level_high ? 4095U : 0U;
    }
}

#endif /* APP_0002_ANALOG_FAMILY */
