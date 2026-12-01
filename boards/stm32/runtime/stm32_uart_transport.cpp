#include "stm32_uart_transport.h"

#include <stdint.h>

// Register addresses/bit positions below are for STM32L073RZ (RM0367).
// Verify against the reference manual before flashing to new hardware.

// RCC
#define RCC_CR        (*(volatile uint32_t *)(0x40021000U + 0x00U))
#define RCC_CFGR      (*(volatile uint32_t *)(0x40021000U + 0x0CU))
#define RCC_IOPENR    (*(volatile uint32_t *)(0x40021000U + 0x2CU))
#define RCC_APB1ENR   (*(volatile uint32_t *)(0x40021000U + 0x38U))

#define RCC_CR_HSI16ON        (1U << 0)
#define RCC_CR_HSI16RDY       (1U << 2)
#define RCC_CFGR_SW_MASK      (0x3U)
#define RCC_CFGR_SW_HSI16     (0x1U)
#define RCC_CFGR_SWS_MASK     (0x3U << 2)
#define RCC_CFGR_SWS_HSI16    (0x1U << 2)
#define RCC_IOPENR_GPIOAEN    (1U << 0)
#define RCC_APB1ENR_USART2EN  (1U << 17)

// GPIOA (PA2 = USART2_TX, PA3 = USART2_RX, alternate function AF4)
#define GPIOA_MODER   (*(volatile uint32_t *)(0x50000000U + 0x00U))
#define GPIOA_AFRL    (*(volatile uint32_t *)(0x50000000U + 0x20U))

// USART2
#define USART2_CR1    (*(volatile uint32_t *)(0x40004400U + 0x00U))
#define USART2_BRR    (*(volatile uint32_t *)(0x40004400U + 0x0CU))
#define USART2_ISR    (*(volatile uint32_t *)(0x40004400U + 0x1CU))
#define USART2_ICR    (*(volatile uint32_t *)(0x40004400U + 0x20U))
#define USART2_RDR    (*(volatile uint32_t *)(0x40004400U + 0x24U))
#define USART2_TDR    (*(volatile uint32_t *)(0x40004400U + 0x28U))

#define USART_CR1_UE   (1U << 0)
#define USART_CR1_RE   (1U << 2)
#define USART_CR1_RXNEIE (1U << 5)
#define USART_CR1_TE   (1U << 3)
#define USART_ISR_RXNE (1U << 5)
// Receive errors: parity, framing, noise, overrun. While ORE is set the USART stops receiving,
// so they must be cleared (ICR uses the same bit positions) or the board goes deaf for good.
#define USART_ISR_RX_ERRORS (0xFU)
#define USART_ISR_TXE  (1U << 7)

#define HSI16_FREQUENCY_HZ (16000000U)

#define NVIC_ISER     (*(volatile uint32_t *)(0xE000E100U))
#define NVIC_ICER     (*(volatile uint32_t *)(0xE000E180U))
#define USART2_IRQ    (28U)

namespace {

// Received bytes, filled by the USART2 interrupt and drained by receive() in the main loop. The
// hardware holds one byte only, so reading it by polling lost bytes whenever one loop pass took
// longer than a byte time (87 us at 115200): during a blocking heartbeat send or an I2C transfer.
constexpr uint32_t kRxBufferSize = 256U;  // power of two; more than one maximum-size frame
volatile uint8_t g_rx_buffer[kRxBufferSize];
volatile uint32_t g_rx_head = 0;  // written by the interrupt
volatile uint32_t g_rx_tail = 0;  // written by receive()

}  // namespace

extern "C" void USART2_IRQHandler(void) {
    const uint32_t isr = USART2_ISR;
    if ((isr & USART_ISR_RXNE) != 0) {
        const uint8_t value = static_cast<uint8_t>(USART2_RDR & 0xFFU);
        const uint32_t head = g_rx_head;
        if (head - g_rx_tail < kRxBufferSize) {  // full: drop (the host retries the frame)
            g_rx_buffer[head % kRxBufferSize] = value;
            g_rx_head = head + 1U;
        }
    }
    // Parity, framing, noise, overrun: clear, or the interrupt repeats and reception stops.
    if ((isr & USART_ISR_RX_ERRORS) != 0) {
        USART2_ICR = USART_ISR_RX_ERRORS;
    }
}

namespace trt {
namespace stm32 {

Stm32UartTransport::Stm32UartTransport(unsigned long baud_rate) : baud_rate_(baud_rate) {}

bool Stm32UartTransport::connect() {
    // Switch the system clock to the internal 16 MHz oscillator so the
    // baud-rate divisor below is computed against a known, fixed clock
    // (this project does not otherwise configure SYSCLK).
    RCC_CR |= RCC_CR_HSI16ON;
    while ((RCC_CR & RCC_CR_HSI16RDY) == 0) {
    }
    RCC_CFGR = (RCC_CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_HSI16;
    while ((RCC_CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_HSI16) {
    }

    RCC_IOPENR |= RCC_IOPENR_GPIOAEN;
    RCC_APB1ENR |= RCC_APB1ENR_USART2EN;

    // PA2/PA3 -> alternate function mode, AF4 (USART2).
    GPIOA_MODER = (GPIOA_MODER & ~(0x3U << (2U * 2U))) | (0x2U << (2U * 2U));
    GPIOA_MODER = (GPIOA_MODER & ~(0x3U << (3U * 2U))) | (0x2U << (3U * 2U));
    GPIOA_AFRL = (GPIOA_AFRL & ~(0xFU << (2U * 4U))) | (0x4U << (2U * 4U));
    GPIOA_AFRL = (GPIOA_AFRL & ~(0xFU << (3U * 4U))) | (0x4U << (3U * 4U));

    // 8N1, x16 oversampling (reset default), no hardware flow control.
    USART2_BRR = HSI16_FREQUENCY_HZ / static_cast<uint32_t>(baud_rate_);
    g_rx_head = 0;
    g_rx_tail = 0;
    USART2_CR1 = USART_CR1_UE | USART_CR1_RE | USART_CR1_TE | USART_CR1_RXNEIE;
    NVIC_ISER = (1U << USART2_IRQ);

    connected_ = true;
    return true;
}

void Stm32UartTransport::disconnect() {
    NVIC_ICER = (1U << USART2_IRQ);
    USART2_CR1 = 0;
    connected_ = false;
}

bool Stm32UartTransport::send(const uint8_t* data, size_t length) {
    if (!connected_) {
        return false;
    }
    for (size_t index = 0; index < length; ++index) {
        while ((USART2_ISR & USART_ISR_TXE) == 0) {
        }
        USART2_TDR = data[index];
    }
    return true;
}

size_t Stm32UartTransport::receive(uint8_t* buffer, size_t max_length) {
    if (!connected_) {
        return 0;
    }
    size_t received = 0;
    uint32_t tail = g_rx_tail;
    while (received < max_length && tail != g_rx_head) {
        buffer[received++] = g_rx_buffer[tail % kRxBufferSize];
        ++tail;
    }
    g_rx_tail = tail;
    return received;
}

}  // namespace stm32
}  // namespace trt
