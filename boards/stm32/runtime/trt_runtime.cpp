#include "trt_runtime.h"

#include <memory>

#include "core/board/board_context.h"
#include "core/capabilities/capabilities.h"
#include "core/chain/chain_service.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/dispatcher/command_registry.h"
#include "core/services/system_service.h"
#include "modules/module_manager.h"
#include "stm32_board_profile.h"
#include "stm32_frame_runtime.h"
#include "stm32_i2c.h"
#include "stm32_uart_transport.h"
#include "transports/i2c/i2c_link.h"

namespace {

const char* g_active_mode = "";
bool g_has_hwid = false;
uint16_t g_hwid = 0;
uint16_t (*g_hwid_reader)() = nullptr;
trt_mode_command_fn g_mode_command = nullptr;

// MODE_COMMAND 0x0030: hands the payload to the installed mode's handler.
trt::core::dispatcher::CommandResult mode_command(const trt::core::protocol::Frame& frame,
                                                  trt::core::board::BoardContext&) {
    using trt::core::errors::ErrorCode;
    trt::core::dispatcher::CommandResult result;
    uint8_t reply[16] = {0};
    uint8_t reply_length = 0;
    if (g_mode_command == nullptr || frame.payload.empty() || frame.payload.size() > 8) {
        result.error = g_mode_command == nullptr ? ErrorCode::kUnsupportedCommand : ErrorCode::kInvalidFrame;
        return result;
    }
    switch (g_mode_command(frame.payload.data(), static_cast<uint8_t>(frame.payload.size()), reply, &reply_length)) {
        case TRT_MODE_CMD_OK:
            if (reply_length > 0 && reply_length <= sizeof(reply)) {
                result.payload.assign(reply, reply + reply_length);  // DATA
            } else {
                result.response_id = static_cast<uint16_t>(trt::core::protocol::ResponseId::kAck);
            }
            break;
        case TRT_MODE_CMD_INVALID:
            result.error = ErrorCode::kInvalidFrame;
            break;
        default:
            result.error = ErrorCode::kCapabilityUnavailable;
            break;
    }
    return result;
}

// Analog inputs a mode published with trt_runtime_publish_analog() (index = input number, 0 = A0).
constexpr uint8_t kMaxAnalogInputs = 8;
const volatile int* g_analog_inputs[kMaxAnalogInputs] = {};

bool read_published_analog(uint8_t input, uint16_t& value) {
    if (input >= kMaxAnalogInputs || g_analog_inputs[input] == nullptr) {
        return false;
    }
    // Written by mode_loop(), read here from trt_runtime_poll(): same thread, a 32-bit read, no tearing.
    const int reading = *g_analog_inputs[input];
    value = static_cast<uint16_t>(reading < 0 ? 0 : (reading > 0xFFFF ? 0xFFFF : reading));
    return true;
}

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
          frame_runtime_(*transport_, dispatcher_, context_),
          chain_master_(trt::stm32::now_ms) {}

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
        if (trt_profile::kChainEnabled) {
            setup_chain();
        }
    }

    // First published input: register ANALOG_READ (0x000C) and give the context its source.
    void publish_analog() {
        if (!context_.has_analog_source()) {
            trt::core::services::SystemService{}.register_analog_command(registry_);
            context_.set_analog_source(read_published_analog);
        }
    }

    void poll() {
        frame_runtime_.poll();
        if (trt_profile::kChainEnabled && context_.chain().host_session()) {
            if (link_listening_) {
                // Host session seen: stop listening for a master; master port 1 (role MASTER once a
                // board is assigned there, STANDALONE until then).
                frame_runtime_.set_link(nullptr);
                i2c_.disable_target();
                link_.disconnect();
                link_listening_ = false;
            }
            if (!frame_runtime_.receiving()) {
                chain_master_.poll(context_);
            }
        }
    }

    void register_mode_command() {
        registry_.register_handler(static_cast<uint16_t>(trt::core::protocol::CommandId::kModeCommand), mode_command);
    }

    uint16_t hwid() const { return context_.has_hwid() ? context_.hwid() : static_cast<uint16_t>(0xFFFF); }

    void module_event(uint8_t mode_id, const uint8_t* data, uint8_t length) {
        frame_runtime_.report_module_event(mode_id, data, length);
    }

   private:
    // Chaining, Phase 1: until a host frame arrives the board (STANDALONE) listens as I2C target at the
    // link address for a master's discovery PING and CHAIN_ASSIGN_ID (then it is a SLAVE).
    void setup_chain() {
        trt::core::chain::register_chain_commands(registry_);
        i2c_.begin();  // after transport_->connect(): the system clock is HSI16
        link_.connect();
        i2c_.enable_target(link_, trt::core::board::kChainLinkAddress);
        frame_runtime_.set_link(&link_);
        link_listening_ = true;
        chain_master_.add_port(1, i2c_);
        frame_runtime_.set_forwarder(&Runtime::forward_to_chain, this);
        chain_master_.set_heartbeat_observer(&trt::stm32::Stm32FrameRuntime::on_chained_heartbeat, &frame_runtime_);
        chain_master_.set_value_observer(&trt::stm32::Stm32FrameRuntime::on_chained_value, &frame_runtime_);
        if (trt_profile::kChainLinkEvents) {
            frame_runtime_.set_link_events(true);
            chain_master_.set_observer(&trt::stm32::Stm32FrameRuntime::on_link_event, &frame_runtime_);
        }
    }

    // Host frame for a chained board (e.g. 202 behind this 201): forwarded over I2C, one hop.
    static int forward_to_chain(void* user, const trt::core::protocol::Frame& request, const uint8_t* raw,
                                size_t length, std::vector<uint8_t>& reply) {
        Runtime& self = *static_cast<Runtime*>(user);
        using Result = trt::core::chain::ChainMaster::ForwardResult;
        switch (self.chain_master_.forward(self.context_, request, raw, length, reply)) {
            case Result::kNoRoute:
                return -1;
            case Result::kOk:
                return 1;
            default:
                return 0;
        }
    }

    std::shared_ptr<trt::stm32::Stm32UartTransport> transport_;
    trt::core::dispatcher::CommandRegistry registry_;
    trt::core::dispatcher::CommandDispatcher dispatcher_;
    trt::core::board::BoardContext context_;
    trt::stm32::Stm32FrameRuntime frame_runtime_;
    trt::stm32::Stm32I2c1 i2c_;
    trt::transports::I2cLinkTarget link_;
    trt::core::chain::ChainMaster chain_master_;
    bool link_listening_ = false;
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

void trt_runtime_send_module_event(uint8_t mode_id, const uint8_t* data, uint8_t length) {
    runtime().module_event(mode_id, data, length);
}

void trt_runtime_set_mode_command(trt_mode_command_fn handler) {
    g_mode_command = handler;
    runtime().register_mode_command();
}

uint16_t trt_runtime_hwid() { return runtime().hwid(); }

void trt_runtime_setup() { runtime().setup(); }

void trt_runtime_poll() { runtime().poll(); }

int trt_runtime_publish_analog(uint8_t input, const volatile int* value) {
    if (input >= kMaxAnalogInputs || value == nullptr) {
        return 0;
    }
    g_analog_inputs[input] = value;
    runtime().publish_analog();
    return 1;
}
