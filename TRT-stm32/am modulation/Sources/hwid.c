#include "hwid.h"
#include "stm32_soc.h"  // GPIO clock register and GPIOB base of the selected board

#define RCC_IOPENR    (*(volatile uint32_t *)TRT_RCC_GPIO_EN_ADDR)
#define GPIOB_MODER   (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x00U))
#define GPIOB_PUPDR   (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x0CU))
#define GPIOB_IDR     (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x10U))

// Pin of each HWID bit, in bit order: D3 = PB3, D4 = PB5, D5 = PB4, D6 = PB10.
static const uint8_t hwid_pins[] = {3U, 5U, 4U, 10U};
#define HWID_BITS (sizeof(hwid_pins) / sizeof(hwid_pins[0]))
#define HWID_SAMPLES 3U
#define HWID_MAX_SAMPLES 50U  // bounded: a bouncing line must not hang the boot

static void settle_delay(void)
{
    // A few microseconds at 16 MHz for the pull-downs to settle; SysTick may not be running yet.
    for (volatile uint32_t i = 0; i < 2000U; ++i)
    {
    }
}

static uint16_t sample(void)
{
    const uint32_t idr = GPIOB_IDR;
    uint16_t hwid = 0;
    for (uint32_t bit = 0; bit < HWID_BITS; ++bit)
    {
        if (idr & (1UL << hwid_pins[bit]))
        {
            hwid |= (uint16_t)(1U << bit);
        }
    }
    return hwid;
}

uint16_t hwid_read(void)
{
    RCC_IOPENR |= TRT_RCC_GPIOBEN;  // GPIOB clock
    for (uint32_t bit = 0; bit < HWID_BITS; ++bit)
    {
        const uint32_t shift = 2U * hwid_pins[bit];
        GPIOB_MODER = GPIOB_MODER & ~(3UL << shift);                   // input
        GPIOB_PUPDR = (GPIOB_PUPDR & ~(3UL << shift)) | (2UL << shift);  // pull-down
    }
    settle_delay();

    // Require identical consecutive samples so a bouncing contact cannot select the wrong mode.
    uint16_t hwid = sample();
    for (uint32_t agreed = 1, taken = 1; agreed < HWID_SAMPLES && taken < HWID_MAX_SAMPLES; ++taken)
    {
        settle_delay();
        const uint16_t next = sample();
        agreed = (next == hwid) ? agreed + 1U : 1U;
        hwid = next;
    }
    return hwid;  // still unstable after HWID_MAX_SAMPLES: the last sample; the running monitor corrects it
}

uint16_t hwid_sample(void)
{
    return sample();
}
