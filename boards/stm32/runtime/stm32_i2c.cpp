#include "stm32_i2c.h"

#include <stdint.h>

#include "stm32_soc.h"

// Clock/GPIO/NVIC addresses come from stm32_soc.h (STM32L073RZ, RM0367, or STM32L476RG, RM0351).

#define RCC_IOPENR    (*(volatile uint32_t *)TRT_RCC_GPIO_EN_ADDR)
#define RCC_APB1ENR   (*(volatile uint32_t *)TRT_RCC_APB1_EN_ADDR)
#define RCC_CCIPR     (*(volatile uint32_t *)TRT_RCC_CCIPR_ADDR)
#define RCC_IOPENR_GPIOBEN   TRT_RCC_GPIOBEN
#define RCC_APB1ENR_I2C1EN   TRT_RCC_I2C1EN
#define RCC_CCIPR_I2C1SEL_MASK  (0x3U << 12)
#define RCC_CCIPR_I2C1SEL_HSI16 (0x2U << 12)

// GPIOB: PB8 = I2C1_SCL, PB9 = I2C1_SDA (AF4)
#define GPIOB_MODER   (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x00U))
#define GPIOB_OTYPER  (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x04U))
#define GPIOB_OSPEEDR (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x08U))
#define GPIOB_PUPDR   (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x0CU))
#define GPIOB_AFRH    (*(volatile uint32_t *)(TRT_GPIOB_BASE + 0x24U))

#define I2C1_CR1      (*(volatile uint32_t *)(0x40005400U + 0x00U))
#define I2C1_CR2      (*(volatile uint32_t *)(0x40005400U + 0x04U))
#define I2C1_OAR1     (*(volatile uint32_t *)(0x40005400U + 0x08U))
#define I2C1_TIMINGR  (*(volatile uint32_t *)(0x40005400U + 0x10U))
#define I2C1_ISR      (*(volatile uint32_t *)(0x40005400U + 0x18U))
#define I2C1_ICR      (*(volatile uint32_t *)(0x40005400U + 0x1CU))
#define I2C1_RXDR     (*(volatile uint32_t *)(0x40005400U + 0x24U))
#define I2C1_TXDR     (*(volatile uint32_t *)(0x40005400U + 0x28U))

#define I2C_CR1_PE      (1U << 0)
#define I2C_CR1_TXIE    (1U << 1)
#define I2C_CR1_RXIE    (1U << 2)
#define I2C_CR1_ADDRIE  (1U << 3)
#define I2C_CR1_NACKIE  (1U << 4)
#define I2C_CR1_STOPIE  (1U << 5)
#define I2C_CR1_ERRIE   (1U << 7)
#define I2C_CR1_TARGET_IRQS (I2C_CR1_TXIE | I2C_CR1_RXIE | I2C_CR1_ADDRIE | I2C_CR1_NACKIE | I2C_CR1_STOPIE | I2C_CR1_ERRIE)
#define I2C_CR2_RD_WRN  (1U << 10)
#define I2C_CR2_START   (1U << 13)
#define I2C_CR2_AUTOEND (1U << 25)
#define I2C_OAR1_OA1EN  (1U << 15)
#define I2C_ISR_TXE     (1U << 0)
#define I2C_ISR_TXIS    (1U << 1)
#define I2C_ISR_RXNE    (1U << 2)
#define I2C_ISR_ADDR    (1U << 3)
#define I2C_ISR_NACKF   (1U << 4)
#define I2C_ISR_STOPF   (1U << 5)
#define I2C_ISR_ERRORS  ((1U << 8) | (1U << 9) | (1U << 10))  // BERR, ARLO, OVR
#define I2C_ISR_BUSY    (1U << 15)
#define I2C_ISR_DIR     (1U << 16)
#define I2C_ICR_ALL     (0x3F38U)

// 100 kHz from a 16 MHz I2CCLK (RM0367 timing example): PRESC 3, SCLDEL 4, SDADEL 2, SCLH 0x0F, SCLL 0x13.
#define I2C_TIMING_100KHZ_16MHZ (0x30420F13U)

#define I2C1_IRQ      TRT_I2C1_IRQ

namespace {

// ~10 ms at 16 MHz: far above one byte at 100 kHz (90 us), so it only ends a stuck transfer.
constexpr uint32_t kWaitLoops = 40000U;

trt::transports::I2cLinkTarget* volatile g_target = nullptr;

bool wait_for(uint32_t flags) {
    for (uint32_t loop = 0; loop < kWaitLoops; ++loop) {
        if ((I2C1_ISR & flags) != 0) {
            return true;
        }
    }
    return false;
}

// Software reset (PE low): releases the bus and clears every flag after a NACK, error or timeout.
void reset_peripheral() {
    const uint32_t cr1 = I2C1_CR1;
    I2C1_CR1 = cr1 & ~I2C_CR1_PE;
    (void)I2C1_CR1;
    (void)I2C1_CR1;
    I2C1_CR1 = cr1;
}

// Ends a controller transfer: STOP is automatic (AUTOEND, also after a NACK). False on NACK or timeout.
bool finish() {
    if (!wait_for(I2C_ISR_STOPF)) {
        reset_peripheral();
        return false;
    }
    const bool nacked = (I2C1_ISR & (I2C_ISR_NACKF | I2C_ISR_ERRORS)) != 0;
    I2C1_ICR = I2C_ICR_ALL;
    return !nacked;
}

bool start(uint8_t address, std::size_t length, bool read) {
    if (length == 0 || length > 255) {
        return false;
    }
    for (uint32_t loop = 0; (I2C1_ISR & I2C_ISR_BUSY) != 0; ++loop) {
        if (loop >= kWaitLoops) {
            reset_peripheral();
            return false;
        }
    }
    I2C1_ICR = I2C_ICR_ALL;
    I2C1_CR2 = (static_cast<uint32_t>(address) << 1U) | (static_cast<uint32_t>(length) << 16U) | I2C_CR2_AUTOEND |
               (read ? I2C_CR2_RD_WRN : 0U) | I2C_CR2_START;
    return true;
}

}  // namespace

extern "C" void TRT_I2C1_IRQ_HANDLER(void) {
    trt::transports::I2cLinkTarget* const link = g_target;
    const uint32_t isr = I2C1_ISR;
    if (link == nullptr) {
        I2C1_ICR = I2C_ICR_ALL;
        return;
    }
    // Order: finish the previous transfer (last byte, STOP) before a new address match starts the next.
    if ((isr & I2C_ISR_RXNE) != 0) {
        link->on_byte_written(static_cast<uint8_t>(I2C1_RXDR & 0xFFU));
    }
    if ((isr & I2C_ISR_STOPF) != 0) {
        I2C1_ICR = (1U << 5);
        link->on_stop();
    }
    if ((isr & I2C_ISR_ADDR) != 0) {
        const bool master_reads = (isr & I2C_ISR_DIR) != 0;
        if (master_reads) {
            I2C1_ISR = I2C_ISR_TXE;  // flush a byte prefetched by the previous read
        }
        link->on_start(master_reads);
        I2C1_ICR = (1U << 3);
    } else if ((isr & I2C_ISR_TXIS) != 0) {
        I2C1_TXDR = link->next_byte_to_read();
    }
    if ((isr & I2C_ISR_NACKF) != 0) {
        I2C1_ICR = (1U << 4);  // the master ends a read with NACK
    }
    if ((isr & I2C_ISR_ERRORS) != 0) {
        I2C1_ICR = I2C_ISR_ERRORS;
    }
}

namespace trt {
namespace stm32 {

void Stm32I2c1::begin() {
    RCC_IOPENR |= RCC_IOPENR_GPIOBEN;
    RCC_APB1ENR |= RCC_APB1ENR_I2C1EN;
    RCC_CCIPR = (RCC_CCIPR & ~RCC_CCIPR_I2C1SEL_MASK) | RCC_CCIPR_I2C1SEL_HSI16;

    // PB8, PB9: alternate function 4, open drain, pull-up, high speed.
    for (uint32_t pin = 8; pin <= 9; ++pin) {
        const uint32_t shift = pin * 2U;
        GPIOB_OTYPER |= (1U << pin);
        GPIOB_OSPEEDR |= (0x3U << shift);
        GPIOB_PUPDR = (GPIOB_PUPDR & ~(0x3U << shift)) | (0x1U << shift);
        GPIOB_AFRH = (GPIOB_AFRH & ~(0xFU << ((pin - 8U) * 4U))) | (0x4U << ((pin - 8U) * 4U));
        GPIOB_MODER = (GPIOB_MODER & ~(0x3U << shift)) | (0x2U << shift);
    }

    I2C1_CR1 = 0;  // clock stretching on (target answers from its interrupt)
    I2C1_TIMINGR = I2C_TIMING_100KHZ_16MHZ;
    I2C1_CR1 = I2C_CR1_PE;
}

bool Stm32I2c1::write(uint8_t address, const uint8_t* data, std::size_t length) {
    if (!start(address, length, false)) {
        return false;
    }
    for (std::size_t index = 0; index < length; ++index) {
        if (!wait_for(I2C_ISR_TXIS | I2C_ISR_NACKF) || (I2C1_ISR & I2C_ISR_NACKF) != 0) {
            finish();
            return false;  // no target at this address (normal when nothing is attached)
        }
        I2C1_TXDR = data[index];
    }
    return finish();
}

bool Stm32I2c1::read(uint8_t address, uint8_t* data, std::size_t length) {
    if (!start(address, length, true)) {
        return false;
    }
    for (std::size_t index = 0; index < length; ++index) {
        if (!wait_for(I2C_ISR_RXNE | I2C_ISR_NACKF) || (I2C1_ISR & I2C_ISR_RXNE) == 0) {
            finish();
            return false;
        }
        data[index] = static_cast<uint8_t>(I2C1_RXDR & 0xFFU);
    }
    return finish();
}

void Stm32I2c1::enable_target(transports::I2cLinkTarget& link, uint8_t address) {
    g_target = &link;
    I2C1_OAR1 = 0;
    I2C1_OAR1 = I2C_OAR1_OA1EN | (static_cast<uint32_t>(address) << 1U);
    I2C1_CR1 |= I2C_CR1_TARGET_IRQS;
    TRT_NVIC_ISER(I2C1_IRQ) = TRT_NVIC_BIT(I2C1_IRQ);
}

void Stm32I2c1::disable_target() {
    TRT_NVIC_ICER(I2C1_IRQ) = TRT_NVIC_BIT(I2C1_IRQ);
    I2C1_CR1 &= ~I2C_CR1_TARGET_IRQS;
    I2C1_OAR1 = 0;
    g_target = nullptr;
    reset_peripheral();
}

}  // namespace stm32
}  // namespace trt
