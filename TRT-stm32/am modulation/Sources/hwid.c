#include <stddef.h>
#include "hwid.h"
#include "app_time.h"

#include "hwid_board.h"

/* Port and pin of each HWID bit come from hwid_board.h; STM32L0 GPIO layout assumed. */
#define GPIO_PORT_BASE(port) (0x50000000UL + 0x400UL * (uint32_t)(port))
#define RCC_IOPENR           (*(volatile uint32_t *)(0x4002102CUL))

typedef struct
{
    uint8_t port;
    uint8_t pin;
} hwid_line_t;

/* Index = HWID bit number. */
static const hwid_line_t hwid_line[4] = {
    { HWID_BIT0_PORT, HWID_BIT0_PIN },
    { HWID_BIT1_PORT, HWID_BIT1_PIN },
    { HWID_BIT2_PORT, HWID_BIT2_PIN },
    { HWID_BIT3_PORT, HWID_BIT3_PIN },
};

#define GPIO_REG(port, offset) (*(volatile uint32_t *)(GPIO_PORT_BASE(port) + (offset)))
#define GPIO_MODER(port)       GPIO_REG(port, 0x00UL)
#define GPIO_PUPDR(port)       GPIO_REG(port, 0x0CUL)
#define GPIO_IDR(port)         GPIO_REG(port, 0x10UL)

#define HWID_STABLE_READS     5U
#define HWID_READ_INTERVAL_US 10000U
#define HWID_TIMEOUT_US       1000000U

#ifndef TRT_HWID_DEFAULT
static uint8_t gpio_ready;

static void hwid_gpio_init(void)
{
    for (size_t bit = 0; bit < 4U; ++bit)
    {
        RCC_IOPENR |= (1UL << hwid_line[bit].port);
    }
    (void)RCC_IOPENR;  /* let the clock enables take effect before touching the ports */

    for (size_t bit = 0; bit < 4U; ++bit)
    {
        const uint32_t shift = (uint32_t)hwid_line[bit].pin * 2U;
        GPIO_MODER(hwid_line[bit].port) &= ~(3UL << shift);   /* 00 = input */
        GPIO_PUPDR(hwid_line[bit].port) &= ~(3UL << shift);   /* 00 = no pull-up, no pull-down */
    }
    gpio_ready = 1U;
}
#endif

uint8_t hwid_read_raw(void)
{
#ifdef TRT_HWID_DEFAULT
    /* Simulation build (-DTRT_HWID_DEFAULT=0x..): report that value, touch no pins. */
    return (uint8_t)(TRT_HWID_DEFAULT & 0x0FU);
#else
    if (!gpio_ready)
    {
        hwid_gpio_init();
    }

    uint8_t value = 0U;
    for (size_t bit = 0; bit < 4U; ++bit)
    {
        if ((GPIO_IDR(hwid_line[bit].port) >> hwid_line[bit].pin) & 1UL)
        {
            value |= (uint8_t)(1U << bit);
        }
    }
    return value;
#endif
}

uint8_t hwid_read(void (*service)(void))
{
    uint8_t candidate = (uint8_t)(hwid_read_raw() & 0x0Fu);
    uint32_t same = 1U;
    const uint32_t start = app_time_us();
    uint32_t last_read = start;

    while (same < HWID_STABLE_READS)
    {
        if (service != NULL)
        {
            service();
        }

        const uint32_t now = app_time_us();
        if ((uint32_t)(now - start) >= HWID_TIMEOUT_US)
        {
            return HWID_FAULT;
        }
        if ((uint32_t)(now - last_read) < HWID_READ_INTERVAL_US)
        {
            continue;
        }

        last_read = now;
        const uint8_t value = (uint8_t)(hwid_read_raw() & 0x0Fu);
        if (value == candidate)
        {
            ++same;
        }
        else
        {
            candidate = value;
            same = 1U;
        }
    }
    return candidate;
}
