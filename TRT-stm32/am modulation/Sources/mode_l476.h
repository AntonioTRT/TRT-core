#pragma once

// Register helpers shared by the experimental NUCLEO-L476RG modes (0009-0011, 0016). L476RG only (RM0351):
// the modes that include this header do not build for the NUCLEO-L073RZ. Plain register access, like
// the other modes. Pins are given as port (0 = A, 1 = B, 2 = C) and pin number.

#include <stdint.h>
#include "trt_runtime.h"

#ifndef TRT_BOARD_L476RG
#error "This mode needs the NUCLEO-L476RG (build with --board nucleo-l476rg)"
#endif

#define REG32(addr)        (*(volatile uint32_t *)(addr))

#define RCC_BASE           0x40021000U
#define RCC_AHB1ENR        REG32(RCC_BASE + 0x48U)   // DMA1 = bit 0
#define RCC_AHB2ENR        REG32(RCC_BASE + 0x4CU)   // GPIOA/B/C = bits 0/1/2, ADC = bit 13
#define RCC_APB1ENR1       REG32(RCC_BASE + 0x58U)   // TIM2..7 = bits 0..5, DAC1 = bit 29
#define RCC_APB2ENR        REG32(RCC_BASE + 0x60U)   // TIM1 = bit 11

#define GPIO_BASE(port)    (0x48000000U + 0x400U * (port))
#define GPIO_REG(port, off) REG32(GPIO_BASE(port) + (off))

#define GPIO_IN      0U
#define GPIO_OUT     1U
#define GPIO_AF      2U
#define GPIO_ANALOG  3U
#define GPIO_NOPULL  0U
#define GPIO_PULLUP  1U
#define GPIO_PULLDN  2U

// Configure one pin: mode, alternate function (only for GPIO_AF), pull.
static inline void gpio_config(uint32_t port, uint32_t pin, uint32_t mode, uint32_t af, uint32_t pull)
{
    RCC_AHB2ENR |= (1U << port);
    (void)RCC_AHB2ENR;  // clock-enable read-back
    GPIO_REG(port, 0x00U) = (GPIO_REG(port, 0x00U) & ~(3UL << (2U * pin))) | (mode << (2U * pin));
    GPIO_REG(port, 0x0CU) = (GPIO_REG(port, 0x0CU) & ~(3UL << (2U * pin))) | (pull << (2U * pin));
    if (mode == GPIO_AF)
    {
        const uint32_t off = (pin < 8U) ? 0x20U : 0x24U;
        const uint32_t sh = 4U * (pin & 7U);
        GPIO_REG(port, off) = (GPIO_REG(port, off) & ~(0xFUL << sh)) | (af << sh);
    }
}

static inline uint32_t gpio_read(uint32_t port, uint32_t pin)
{
    return (GPIO_REG(port, 0x10U) >> pin) & 1U;
}

// General purpose / basic timer registers (TIM1..TIM7 share these offsets).
#define TIM_CR1(b)    REG32((b) + 0x00U)
#define TIM_CR2(b)    REG32((b) + 0x04U)
#define TIM_SMCR(b)   REG32((b) + 0x08U)
#define TIM_DIER(b)   REG32((b) + 0x0CU)
#define TIM_SR(b)     REG32((b) + 0x10U)
#define TIM_EGR(b)    REG32((b) + 0x14U)
#define TIM_CCMR1(b)  REG32((b) + 0x18U)
#define TIM_CCER(b)   REG32((b) + 0x20U)
#define TIM_CNT(b)    REG32((b) + 0x24U)
#define TIM_PSC(b)    REG32((b) + 0x28U)
#define TIM_ARR(b)    REG32((b) + 0x2CU)
#define TIM_CCR1(b)   REG32((b) + 0x34U)
#define TIM_BDTR(b)   REG32((b) + 0x44U)

#define TIM1_BASE  0x40012C00U
#define TIM2_BASE  0x40000000U
#define TIM3_BASE  0x40000400U
#define TIM6_BASE  0x40001000U
#define TIM7_BASE  0x40001400U

// DMA1 channel n (1..7)
#define DMA1_BASE        0x40020000U
#define DMA1_ISR         REG32(DMA1_BASE + 0x00U)
#define DMA1_IFCR        REG32(DMA1_BASE + 0x04U)
#define DMA1_CCR(n)      REG32(DMA1_BASE + 0x08U + 0x14U * ((n) - 1U))
#define DMA1_CNDTR(n)    REG32(DMA1_BASE + 0x0CU + 0x14U * ((n) - 1U))
#define DMA1_CPAR(n)     REG32(DMA1_BASE + 0x10U + 0x14U * ((n) - 1U))
#define DMA1_CMAR(n)     REG32(DMA1_BASE + 0x14U + 0x14U * ((n) - 1U))
#define DMA1_CSELR       REG32(DMA1_BASE + 0xA8U)
