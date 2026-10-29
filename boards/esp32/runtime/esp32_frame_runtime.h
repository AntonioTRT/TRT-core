#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/board/board_context.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/protocol/encoder.h"
#include "core/protocol/parser.h"
#include "core/services/heartbeat_service.h"
#include "transports/transport.h"

namespace trt {
namespace esp32 {

// Byte-to-frame assembly, dispatch and response loop. Mirrors
// boards/arduino/runtime/arduino_frame_runtime.h; ESP32 always builds the full
// (TRT_HAS_STL=1) runtime path, so the static-memory branches are not needed.
class Esp32FrameRuntime {
   public:
    static constexpr size_t kMaxFrameSize = TRT_MAX_FRAME_SIZE;

    Esp32FrameRuntime(transports::ITransport& transport,
                      core::dispatcher::CommandDispatcher& dispatcher,
                      core::board::BoardContext& context);

    void poll();

   private:
    void accept_byte(uint8_t value);
    void process_frame();
    void send_result(uint16_t sequence_id, const core::dispatcher::CommandResult& result);
    void reset();

    transports::ITransport& transport_;
    core::dispatcher::CommandDispatcher& dispatcher_;
    core::board::BoardContext& context_;
    core::protocol::ProtocolParser parser_;
    core::protocol::ProtocolEncoder encoder_;
    core::services::HeartbeatService heartbeat_;
    uint8_t frame_buffer_[kMaxFrameSize]{};
    size_t frame_length_ = 0;
};

}  // namespace esp32
}  // namespace trt
