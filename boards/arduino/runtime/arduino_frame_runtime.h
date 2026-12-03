#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/board/board_context.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/protocol/encoder.h"
#include "core/protocol/parser.h"
#include "core/services/heartbeat_service.h"
#include "core/services/mode_value_service.h"
#include "core/services/hwid_monitor.h"
#include "transports/transport.h"

namespace trt {
namespace arduino {

class ArduinoFrameRuntime {
   public:
    static constexpr size_t kMaxFrameSize = TRT_MAX_FRAME_SIZE;

    ArduinoFrameRuntime(transports::ITransport& transport,
                        core::dispatcher::CommandDispatcher& dispatcher,
                        core::board::BoardContext& context);

    void poll();

    // Re-read the HWID while running (one raw sample of the ID lines; pins set up at boot).
    void set_hwid_reader(core::services::HwidMonitor::Reader reader);

    // Chain link to an upstream master (I2C). Its frames go through the same parser and dispatcher and
    // are answered on the link. Same behaviour as the STM32 runtime.
    void set_link(transports::ITransport* link);

   private:
    void accept_byte(uint8_t value);
    void process_frame(const uint8_t* data, size_t length, transports::ITransport& reply_to);
    void send_result(uint16_t sequence_id, const core::dispatcher::CommandResult& result,
                     transports::ITransport& reply_to);
    void reset();

    transports::ITransport& transport_;
    transports::ITransport* link_ = nullptr;
    core::dispatcher::CommandDispatcher& dispatcher_;
    core::board::BoardContext& context_;
    core::protocol::ProtocolParser parser_;
    core::protocol::ProtocolEncoder encoder_;
    core::services::HeartbeatService heartbeat_;
    core::services::ModeValueService mode_values_;  // values the mode publishes (e.g. A0), raw
    core::services::HwidMonitor hwid_monitor_;
    uint8_t frame_buffer_[kMaxFrameSize]{};
    size_t frame_length_ = 0;
};

}  // namespace arduino
}  // namespace trt