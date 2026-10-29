#include "esp32_serial_transport.h"

namespace trt {
namespace esp32 {

Esp32SerialTransport::Esp32SerialTransport(HardwareSerial& serial, unsigned long baud_rate)
    : serial_(serial), baud_rate_(baud_rate) {}

bool Esp32SerialTransport::connect() {
    serial_.begin(baud_rate_);
    connected_ = true;
    return true;
}

void Esp32SerialTransport::disconnect() { connected_ = false; }

bool Esp32SerialTransport::send(const uint8_t* data, size_t length) {
    return connected_ && serial_.write(data, length) == length;
}

size_t Esp32SerialTransport::receive(uint8_t* buffer, size_t max_length) {
    if (!connected_) {
        return 0;
    }

    size_t received = 0;
    while (received < max_length && serial_.available() > 0) {
        buffer[received++] = static_cast<uint8_t>(serial_.read());
    }
    return received;
}

}  // namespace esp32
}  // namespace trt
