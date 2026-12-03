#include "arduino_i2c_link.h"

#include <Arduino.h>
#include <Wire.h>

namespace {

trt::transports::I2cLinkTarget* g_link = nullptr;

// The master wrote a register number and, for TX_FRAME, a whole frame. Wire delivers it after STOP.
void on_receive(int) {
    g_link->on_start(false);
    while (Wire.available() > 0) {
        g_link->on_byte_written(static_cast<uint8_t>(Wire.read()));
    }
    g_link->on_stop();
}

// The master reads LINK_STATUS or RX_FRAME. Wire wants the whole reply at once (at most 32 bytes); the
// master reads exactly LINK_STATUS's length, so the frame counts as consumed once handed over.
void on_request() {
    g_link->on_start(true);
    uint8_t reply[32];
    size_t length = g_link->read_length();
    if (length > sizeof(reply)) {
        length = sizeof(reply);
    }
    if (length == 0) {
        reply[0] = 0xFF;  // nothing pending in this register: answer one filler byte
        Wire.write(reply, 1);
        return;
    }
    for (size_t index = 0; index < length; ++index) {
        reply[index] = g_link->next_byte_to_read();
    }
    Wire.write(reply, length);
    g_link->on_stop();
}

}  // namespace

namespace trt {
namespace arduino {

void begin_i2c_link(transports::I2cLinkTarget& link, uint8_t address) {
    g_link = &link;
    link.connect();
    Wire.begin(address);
    Wire.onReceive(on_receive);
    Wire.onRequest(on_request);
}

}  // namespace arduino
}  // namespace trt
