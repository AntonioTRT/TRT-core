#pragma once

#include "interfaces/i2c.h"
#include "transports/i2c/i2c_link.h"

namespace trt {
namespace stm32 {

// I2C1 on PB8 = SCL (Arduino D15) and PB9 = SDA (Arduino D14), 100 kHz (spec D-06), register level
// like the rest of this HAL-free project. One peripheral, two uses that never overlap (Phase 1, one
// chain port):
//   - controller (II2c, polled with timeouts): the chain master's downstream port;
//   - target at the TRT link address (interrupt driven, feeds an I2cLinkTarget): an unassigned or
//     slave board listening for its master.
// Internal pull-ups are enabled; external 4.7 kOhm pull-ups on the master side are recommended.
class Stm32I2c1 final : public interfaces::II2c {
   public:
    void begin();  // after the system clock is on HSI16 (Stm32UartTransport::connect())

    bool write(uint8_t address, const uint8_t* data, std::size_t length) override;
    bool read(uint8_t address, uint8_t* data, std::size_t length) override;

    void enable_target(transports::I2cLinkTarget& link, uint8_t address);
    void disable_target();
};

}  // namespace stm32
}  // namespace trt
