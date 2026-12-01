#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/board/board_context.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/protocol/encoder.h"
#include "core/protocol/parser.h"
#include "core/services/heartbeat_service.h"
#include "core/services/hwid_monitor.h"
#include "transports/transport.h"

namespace trt {
namespace stm32 {

// Transport-agnostic byte-to-frame assembly/dispatch/response loop, mirroring
// boards/arduino/runtime/arduino_frame_runtime.h.
class Stm32FrameRuntime {
   public:
    static constexpr size_t kMaxFrameSize = TRT_MAX_FRAME_SIZE;

    Stm32FrameRuntime(transports::ITransport& transport,
                      core::dispatcher::CommandDispatcher& dispatcher,
                      core::board::BoardContext& context);

    void poll();

    // Re-read the HWID while running (one raw sample of the ID lines; pins set up at boot).
    void set_hwid_reader(core::services::HwidMonitor::Reader reader);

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
    core::services::HwidMonitor hwid_monitor_;
    uint8_t frame_buffer_[kMaxFrameSize]{};
    size_t frame_length_ = 0;
};

}  // namespace stm32
}  // namespace trt
