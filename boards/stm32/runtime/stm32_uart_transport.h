#pragma once

#include "transports/transport.h"

namespace trt {
namespace stm32 {

// ITransport adapter for STM32 USART2 (PA2 = TX, PA3 = RX), accessed via
// direct register writes to match this project's HAL-free style. Bring-up
// (clock switch to HSI16, GPIO alternate-function muxing, USART2 config) is
// intentionally minimal and exists only to make the UART physically usable;
// it does not register a GPIO capability or expose GPIO to the protocol. Reception is interrupt
// driven (USART2_IRQHandler fills a ring buffer), so a busy main loop no longer drops bytes.
class Stm32UartTransport final : public transports::ITransport {
   public:
    explicit Stm32UartTransport(unsigned long baud_rate);

    bool connect() override;
    void disconnect() override;
    bool send(const uint8_t* data, size_t length) override;
    size_t receive(uint8_t* buffer, size_t max_length) override;

   private:
    unsigned long baud_rate_;
    bool connected_ = false;
};

}  // namespace stm32
}  // namespace trt
