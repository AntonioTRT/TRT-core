#include "trt_runtime.h"

#include <Arduino.h>

#include <memory>

#include "core/board/board_context.h"
#include "core/capabilities/capabilities.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/dispatcher/command_registry.h"
#include "core/services/system_service.h"
#include "esp32_board_profile.h"
#include "esp32_frame_runtime.h"
#include "esp32_serial_transport.h"
#include "modules/module_manager.h"

namespace {

// Same composition as boards/arduino/runtime/trt_runtime.cpp (TRT_HAS_STL path).
class Runtime {
   public:
    Runtime()
        : transport_(std::make_shared<trt::esp32::Esp32SerialTransport>(Serial, trt_profile::kSerialBaud)),
          dispatcher_(registry_),
          context_({trt_profile::kBoardId,
                    trt_profile::kBoardType,
                    trt_profile::kBoardName,
                    trt_profile::kBoardRevision,
                    trt_profile::kFirmwareVersion,
                    trt_profile::kBuildId,
                    trt_profile::kActiveProgram},
                   trt::core::capabilities::CapabilityManager{},
                   transport_,
                   trt::modules::ModuleManager{}),
          frame_runtime_(*transport_, dispatcher_, context_) {}

    void setup() {
        // Discovery only. FUTURE: register Gpio/Adc/Dac/Pwm/Spi/I2c/Lcd/Led capabilities,
        // bind interface implementations on context_ and register modules here.
        context_.capabilities().register_capability(trt::core::capabilities::Capability::kSystem);
        trt::core::services::SystemService{}.register_commands(registry_);
        transport_->connect();
    }

    void poll() { frame_runtime_.poll(); }

   private:
    std::shared_ptr<trt::esp32::Esp32SerialTransport> transport_;
    trt::core::dispatcher::CommandRegistry registry_;
    trt::core::dispatcher::CommandDispatcher dispatcher_;
    trt::core::board::BoardContext context_;
    trt::esp32::Esp32FrameRuntime frame_runtime_;
};

Runtime& runtime() {
    static Runtime instance;
    return instance;
}

}  // namespace

void trt_runtime_setup() { runtime().setup(); }

void trt_runtime_poll() { runtime().poll(); }
