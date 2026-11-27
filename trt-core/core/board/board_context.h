#pragma once

#include "core/config/features.h"

#if TRT_HAS_STL
#include <memory>
#endif

#include "core/board/board_info.h"
#include "core/capabilities/capability_manager.h"
#include "transports/transport.h"

#if TRT_HAS_STL
#include "interfaces/adc.h"
#include "interfaces/dac.h"
#include "interfaces/gpio.h"
#include "interfaces/i2c.h"
#include "interfaces/pwm.h"
#include "interfaces/spi.h"
#include "modules/module_manager.h"
#endif

namespace trt {
namespace core {
namespace board {

class BoardContext {
   public:
#if TRT_HAS_STL
    BoardContext(BoardInfo info,
                 capabilities::CapabilityManager capability_manager,
                 std::shared_ptr<transports::ITransport> transport,
                 modules::ModuleManager module_manager);
#else
    BoardContext(const BoardInfo& info, capabilities::CapabilityManager& capability_manager, transports::ITransport& transport);
#endif

    const BoardInfo& info() const;

    // Millisecond clock supplied by the board runtime (the same one HeartbeatService uses).
    // Without one, uptime is unavailable and the UPTIME query is reported as unsupported.
    using UptimeClock = uint32_t (*)();
    void set_uptime_clock(UptimeClock clock);
    bool has_uptime() const;
    uint32_t uptime_ms() const;

    // Hardware ID (HWID) of the attached daughter board, read once by the runtime at boot.
    // Without one, the HWID query is reported as unsupported.
    void set_hwid(uint16_t hwid);
    bool has_hwid() const;
    uint16_t hwid() const;
    capabilities::CapabilityManager& capabilities();
    const capabilities::CapabilityManager& capabilities() const;
#if TRT_HAS_STL
    modules::ModuleManager& modules();
    const modules::ModuleManager& modules() const;
    std::shared_ptr<transports::ITransport> transport() const;

    void set_gpio(std::shared_ptr<interfaces::IGpio> gpio);
    void set_pwm(std::shared_ptr<interfaces::IPwm> pwm);
    void set_adc(std::shared_ptr<interfaces::IAdc> adc);
    void set_dac(std::shared_ptr<interfaces::IDac> dac);
    void set_i2c(std::shared_ptr<interfaces::II2c> i2c);
    void set_spi(std::shared_ptr<interfaces::ISpi> spi);

    std::shared_ptr<interfaces::IGpio> gpio() const;
    std::shared_ptr<interfaces::IPwm> pwm() const;
    std::shared_ptr<interfaces::IAdc> adc() const;
    std::shared_ptr<interfaces::IDac> dac() const;
    std::shared_ptr<interfaces::II2c> i2c() const;
    std::shared_ptr<interfaces::ISpi> spi() const;
#endif

   private:
    BoardInfo info_;
    UptimeClock uptime_clock_ = nullptr;
    bool has_hwid_ = false;
    uint16_t hwid_ = 0;
#if TRT_HAS_STL
    capabilities::CapabilityManager capability_manager_;
    std::shared_ptr<transports::ITransport> transport_;
    modules::ModuleManager module_manager_;

    std::shared_ptr<interfaces::IGpio> gpio_;
    std::shared_ptr<interfaces::IPwm> pwm_;
    std::shared_ptr<interfaces::IAdc> adc_;
    std::shared_ptr<interfaces::IDac> dac_;
    std::shared_ptr<interfaces::II2c> i2c_;
    std::shared_ptr<interfaces::ISpi> spi_;
#else
    capabilities::CapabilityManager& capability_manager_;
    transports::ITransport& transport_;
#endif
};

}  // namespace board
}  // namespace core
}  // namespace trt
