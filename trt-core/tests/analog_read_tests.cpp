// ANALOG_READ (0x000C): the shared SystemService handler with a runtime-supplied AnalogSource, as the
// Arduino runtime wires it for a mode that publishes A0. Build: CMake target trt_analog_read_tests.

#include <cassert>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/board/board_context.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/dispatcher/command_registry.h"
#include "core/errors/error_codes.h"
#include "core/protocol/identifiers.h"
#include "core/services/system_service.h"
#include "transports/transport.h"

namespace {

using trt::core::errors::ErrorCode;
using trt::core::protocol::CommandId;

class NullTransport : public trt::transports::ITransport {
   public:
    bool connect() override { return true; }
    void disconnect() override {}
    bool send(const uint8_t*, size_t) override { return true; }
    size_t receive(uint8_t*, size_t) override { return 0; }
};

// Stands in for the mode's `volatile int analog_a0_value`.
int g_a0 = 0;

bool published_a0_only(uint8_t input, uint16_t& value) {
    if (input != 0) {
        return false;
    }
    value = static_cast<uint16_t>(g_a0);
    return true;
}

trt::core::dispatcher::CommandResult analog_read(trt::core::dispatcher::CommandDispatcher& dispatcher,
                                                 trt::core::board::BoardContext& context,
                                                 const std::vector<uint8_t>& payload) {
    trt::core::protocol::Frame frame;
    frame.board_id = 101;
    frame.seq_id = 1;
    frame.command = static_cast<uint16_t>(CommandId::kAnalogRead);
    frame.payload = payload;
    return dispatcher.dispatch(frame, context);
}

}  // namespace

int main() {
    trt::core::board::BoardInfo info;
    info.board_id = 101;
    trt::core::board::BoardContext context(info, trt::core::capabilities::CapabilityManager{},
                                           std::make_shared<NullTransport>(), trt::modules::ModuleManager{});
    trt::core::dispatcher::CommandRegistry registry;
    trt::core::dispatcher::CommandDispatcher dispatcher(registry);

    // Not registered (e.g. STM32): the dispatcher's normal unknown-command answer.
    assert(analog_read(dispatcher, context, {0}).error != ErrorCode::kNone);

    trt::core::services::SystemService{}.register_analog_command(registry);

    // Registered, but the mode published nothing (Base Mode): unsupported.
    assert(analog_read(dispatcher, context, {0}).error == ErrorCode::kUnsupportedCommand);

    context.set_analog_source(published_a0_only);

    // A0 published: DATA with the live value, 2 bytes big-endian; follows the variable.
    g_a0 = 512;
    auto result = analog_read(dispatcher, context, {0});
    assert(result.error == ErrorCode::kNone);
    assert((result.payload == std::vector<uint8_t>{0x02, 0x00}));
    g_a0 = 1023;
    result = analog_read(dispatcher, context, {0});
    assert((result.payload == std::vector<uint8_t>{0x03, 0xFF}));

    // An input the mode does not publish, or a malformed request: invalid argument.
    assert(analog_read(dispatcher, context, {1}).error == ErrorCode::kInvalidFrame);
    assert(analog_read(dispatcher, context, {}).error == ErrorCode::kInvalidFrame);
    assert(analog_read(dispatcher, context, {0, 0}).error == ErrorCode::kInvalidFrame);
    return 0;
}
