#pragma once

#include "transports/i2c/i2c_link.h"

namespace trt {
namespace arduino {

// Chain link, slave side, on the Arduino Wire library (Uno: SDA = A4, SCL = A5). Listens as I2C target at
// the TRT link address and feeds the shared I2cLinkTarget from the Wire callbacks (interrupt context).
// Phase 1: lets the board be discovered and assigned an address by a chain master; nothing more.
// Wire's internal pull-ups (to 5 V on the Uno) stay as the library sets them.
void begin_i2c_link(transports::I2cLinkTarget& link, uint8_t address);

}  // namespace arduino
}  // namespace trt
