#pragma once

#include <Arduino.h>

#include "transports/transport.h"

namespace trt {
namespace esp32 {

// ITransport adapter over an ESP32 Arduino-core HardwareSerial port (UART0 / "Serial" by default).
// Mirrors boards/arduino/runtime/arduino_serial_transport.h.
class Esp32SerialTransport final : public transports::ITransport {
   public:
    Esp32SerialTransport(HardwareSerial& serial, unsigned long baud_rate);

    bool connect() override;
    void disconnect() override;
    bool send(const uint8_t* data, size_t length) override;
    size_t receive(uint8_t* buffer, size_t max_length) override;

   private:
    HardwareSerial& serial_;
    unsigned long baud_rate_;
    bool connected_ = false;
};

}  // namespace esp32
}  // namespace trt
