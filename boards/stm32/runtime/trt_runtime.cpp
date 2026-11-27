#include "trt_runtime.h"

#include <memory>

#include "core/board/board_context.h"
#include "core/capabilities/capabilities.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/dispatcher/command_registry.h"
#include "core/services/system_service.h"
#include "modules/module_manager.h"
#include "stm32_board_profile.h"
#include "stm32_frame_runtime.h"
#include "stm32_uart_transport.h"

namespace {

const char* g_active_program = "";

class Runtime {
   public:
    Runtime()
        : transport_(std::make_shared<trt::stm32::Stm32UartTransport>(trt_profile::kSerialBaud)),
          dispatcher_(registry_),
          context_({trt_profile::kBoardId,
                    trt_profile::kBoardType,
                    trt_profile::kBoardName,
                    trt_profile::kBoardRevision,
                    trt_profile::kFirmwareVersion,
                    trt_profile::kBuildId,
                    g_active_program},
                   trt::core::capabilities::CapabilityManager{},
                   transport_,
                   trt::modules::ModuleManager{}),
          frame_runtime_(*transport_, dispatcher_, context_) {}

    void setup() {
        context_.capabilities().register_capability(trt::core::capabilities::Capability::kSystem);
        trt::core::services::SystemService{}.register_commands(registry_);
        transport_->connect();
    }

    void poll() { frame_runtime_.poll(); }

    void set_active_program(const char* name) { context_.set_active_program(name); }

   private:
    std::shared_ptr<trt::stm32::Stm32UartTransport> transport_;
    trt::core::dispatcher::CommandRegistry registry_;
    trt::core::dispatcher::CommandDispatcher dispatcher_;
    trt::core::board::BoardContext context_;
    trt::stm32::Stm32FrameRuntime frame_runtime_;
};

bool g_runtime_created = false;

Runtime& runtime() {
    static Runtime instance;
    g_runtime_created = true;
    return instance;
}

}  // namespace

void trt_runtime_set_active_program(const char* name) {
    g_active_program = name != nullptr ? name : "";
    // Once the runtime exists its BoardInfo already holds a copy, so update that too.
    if (g_runtime_created) {
        runtime().set_active_program(g_active_program);
    }
}

void trt_runtime_setup() { runtime().setup(); }

void trt_runtime_poll() { runtime().poll(); }
