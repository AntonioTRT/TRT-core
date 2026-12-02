#pragma once

// The only places where STM32L073RZ (RM0367, Cortex-M0+) and STM32L476RG (RM0351, Cortex-M4) differ for the
// TRT runtime. Select the L476RG with -DTRT_BOARD_L476RG (CMake: -DTRT_BOARD=nucleo-l476rg); no define
// means the NUCLEO-L073RZ reference board. Plain #defines only: included from C and C++.
//
// Unchanged between the two: peripheral register offsets and bit layouts of USART2, I2C1 and GPIO (MODER..AFRH),
// SysTick, the PA2/PA3 (USART2) and PB8/PB9 (I2C1) pins, the HWID pins PB3/PB5/PB4/PB10.

#include <stdint.h>

#if defined(TRT_BOARD_L476RG)

#define TRT_SOC_NAME "STM32L476RG"

#define TRT_RCC_CR_ADDR       0x40021000U  // HSION bit 8, HSIRDY bit 10
#define TRT_RCC_CR_HSION      (1U << 8)
#define TRT_RCC_CR_HSIRDY     (1U << 10)
#define TRT_RCC_CFGR_ADDR     0x40021008U
#define TRT_RCC_GPIO_EN_ADDR  0x4002104CU  // AHB2ENR
#define TRT_RCC_APB1_EN_ADDR  0x40021058U  // APB1ENR1
#define TRT_RCC_CCIPR_ADDR    0x40021088U

#define TRT_GPIOA_BASE        0x48000000U
#define TRT_GPIOB_BASE        0x48000400U

#define TRT_USART2_AF         7U           // PA2/PA3 = USART2 on AF7
#define TRT_USART2_IRQ        38U
#define TRT_I2C1_IRQ          31U          // I2C1_EV; the error interrupt (32) is not used
#define TRT_I2C1_IRQ_HANDLER  I2C1_EV_IRQHandler

#else  // NUCLEO-L073RZ

#define TRT_SOC_NAME "STM32L073RZ"

#define TRT_RCC_CR_ADDR       0x40021000U  // HSI16ON bit 0, HSI16RDY bit 2
#define TRT_RCC_CR_HSION      (1U << 0)
#define TRT_RCC_CR_HSIRDY     (1U << 2)
#define TRT_RCC_CFGR_ADDR     0x4002100CU
#define TRT_RCC_GPIO_EN_ADDR  0x4002102CU  // IOPENR
#define TRT_RCC_APB1_EN_ADDR  0x40021038U  // APB1ENR
#define TRT_RCC_CCIPR_ADDR    0x4002104CU

#define TRT_GPIOA_BASE        0x50000000U
#define TRT_GPIOB_BASE        0x50000400U

#define TRT_USART2_AF         4U
#define TRT_USART2_IRQ        28U
#define TRT_I2C1_IRQ          23U
#define TRT_I2C1_IRQ_HANDLER  I2C1_IRQHandler

#endif

// Same bits on both: GPIOA = bit 0, GPIOB = bit 1 of the GPIO clock enable register; USART2 = bit 17 and
// I2C1 = bit 21 of the APB1 enable register; SW/SWS = HSI16 is 0b01.
#define TRT_RCC_GPIOAEN       (1U << 0)
#define TRT_RCC_GPIOBEN       (1U << 1)
#define TRT_RCC_USART2EN      (1U << 17)
#define TRT_RCC_I2C1EN        (1U << 21)

// NVIC set/clear-enable registers: the L476RG has more than 32 interrupts.
#define TRT_NVIC_ISER(irq)    (*(volatile uint32_t *)(0xE000E100U + 4U * ((irq) / 32U)))
#define TRT_NVIC_ICER(irq)    (*(volatile uint32_t *)(0xE000E180U + 4U * ((irq) / 32U)))
#define TRT_NVIC_BIT(irq)     (1U << ((irq) % 32U))
