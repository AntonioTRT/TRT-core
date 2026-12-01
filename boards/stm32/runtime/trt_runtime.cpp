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

const char* g_active_mode = "";
bool g_has_hwid = false;
uint16_t g_hwid = 0;
uint16_t (*g_hwid_reader)() = nullptr;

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
                    g_active_mode},
                   trt::core::capabilities::CapabilityManager{},
                   transport_,
                   trt::modules::ModuleManager{}),
          frame_runtime_(*transport_, dispatcher_, context_) {}

    void setup() {
        context_.capabilities().register_capability(trt::core::capabilities::Capability::kSystem);
        trt::core::services::SystemService{}.register_commands(registry_);
        if (g_has_hwid) {
            context_.set_hwid(g_hwid);
            trt::core::services::SystemService{}.register_hwid_command(registry_);
        }
        if (g_hwid_reader != nullptr) {
            frame_runtime_.set_hwid_reader(g_hwid_reader);
        }
        transport_->connect();
    }

    void poll() { frame_runtime_.poll(); }

   private:
    std::shared_ptr<trt::stm32::Stm32UartTransport> transport_;
    trt::core::dispatcher::CommandRegistry registry_;
    trt::core::dispatcher::CommandDispatcher dispatcher_;
    trt::core::board::BoardContext context_;
    trt::stm32::Stm32FrameRuntime frame_runtime_;
};

Runtime& runtime() {
    static Runtime instance;
    return instance;
}

}  // namespace

void trt_runtime_set_active_mode(const char* name) { g_active_mode = name != nullptr ? name : ""; }

void trt_runtime_set_hwid(uint16_t hwid) {
    g_hwid = hwid;
    g_has_hwid = true;
}

void trt_runtime_set_hwid_reader(uint16_t (*reader)(void)) { g_hwid_reader = reader; }

void trt_runtime_setup() { runtime().setup(); }

void trt_runtime_poll() { runtime().poll(); }
