#include <stdint.h>
#include "app_registry.h"
#include "app_time.h"

// Signal generator: pulse train on DAC channel 1 / PA4 (Arduino A2), 3.3 V / 0 V,
// 1 ms high + 1 ms low (500 Hz, 50 % duty). Not tied to a daughter board, so HWID selection
// never picks it (TRT_HWID_NONE); select it with ACTIVE_APP_OVERRIDE=0001.

#define RCC_IOPENR   (*(volatile uint32_t *)(0x4002102C))
#define RCC_APB1ENR  (*(volatile uint32_t *)(0x40021038))
#define GPIOA_MODER  (*(volatile uint32_t *)(0x50000000))
#define DAC_CR       (*(volatile uint32_t *)(0x40007400))
#define DAC_DHR12R1  (*(volatile uint32_t *)(0x40007408))

#define PULSE_HALF_PERIOD_US 1000U

static uint32_t last_edge_us;
static uint8_t level_high;

static void signal_generator_init(void)
{
    RCC_IOPENR  |= (1U << 0);            // GPIOA clock
    RCC_APB1ENR |= (1U << 29);           // DAC clock
    GPIOA_MODER |= (3U << (4 * 2));      // PA4 analog
    DAC_CR      |= (1U << 0);            // enable DAC channel 1
    DAC_DHR12R1 = 4095U;
    level_high = 1;
    last_edge_us = app_time_us();
}

static void signal_generator_loop(void)
{
    const uint32_t now = app_time_us();
    if ((uint32_t)(now - last_edge_us) >= PULSE_HALF_PERIOD_US)
    {
        last_edge_us += PULSE_HALF_PERIOD_US;  // keep the period free of loop jitter
        level_high = !level_high;
        DAC_DHR12R1 = level_high ? 4095U : 0U;
    }
}

const trt_app_t app_0001 = {
    .id = 0x0001,
    .name = "app_0001_signal_generator",
    .hwid_family = TRT_HWID_NONE,
    .init = signal_generator_init,
    .loop = signal_generator_loop,
};
