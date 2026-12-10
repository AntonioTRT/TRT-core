#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "core/board/board_context.h"
#include "core/chain/link_event.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/protocol/encoder.h"
#include "core/protocol/parser.h"
#include "core/services/heartbeat_service.h"
#include "core/services/mode_value_service.h"
#include "core/services/hwid_monitor.h"
#include "transports/transport.h"

namespace trt {
namespace stm32 {

// Millisecond clock shared by the heartbeat, the HWID monitor, UPTIME and the chain master.
uint32_t now_ms();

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

    // Chaining (Phase 1): a second frame source, the TRT I2C link to the upstream master. Its frames go
    // through the same parser and dispatcher and are answered on the link. No heartbeat on the link.
    void set_link(transports::ITransport* link);

    // True while a host frame is partly received (the chain master then leaves the I2C bus alone).
    bool receiving() const { return frame_length_ > 0; }

    // Chaining diagnostics: send a CHAIN_LINK event to the host (USB serial) for every frame on the I2C
    // link, from this board as slave and, through on_link_event, from the chain master.
    void set_link_events(bool enabled) { link_events_ = enabled; }

    // Chaining, one hop: a host frame is offered to the forwarder first. It returns -1 when the frame is
    // not for a chained board (handled here as before), 1 with the chained board's reply in ``reply``
    // (sent to the host unchanged), or 0 when the chained board did not answer (NACK timeout to the host).
    using Forwarder = int (*)(void* user, const core::protocol::Frame& request, const uint8_t* raw,
                              size_t length, std::vector<uint8_t>& reply);
    void set_forwarder(Forwarder forwarder, void* user) {
        forwarder_ = forwarder;
        forwarder_user_ = user;
    }
    // A mode reports an event to the host: MODULE_EVENT frame, payload = mode ID + data (at most 8 bytes).
    void report_module_event(uint8_t mode_id, const uint8_t* data, size_t length);
    void report_link(const core::chain::LinkEvent& event);
    static void on_link_event(void* runtime, const core::chain::LinkEvent& event);

    // Heartbeat of a chained board (e.g. 202), sent to the host on its behalf: the same HEARTBEAT event
    // frame the board would send itself, BOARD_ID = its address. Called by the chain master.
    static void on_chained_heartbeat(void* runtime, uint16_t address, uint16_t sequence, bool has_hwid,
                                     uint16_t hwid);

    // Mode value of a chained board (e.g. 202's A0), sent to the host on its behalf: the same MODE_VALUE
    // event frame the board sends on its own serial port, BOARD_ID = its address. Called by the chain master.
    static void on_chained_value(void* runtime, uint16_t address, uint16_t sequence, uint8_t input, uint16_t value);

   private:
    void accept_byte(uint8_t value);
    void process_frame(const uint8_t* data, size_t length, transports::ITransport& reply_to);
    void send_result(uint16_t sequence_id, const core::dispatcher::CommandResult& result,
                     transports::ITransport& reply_to);
    void reset();
    void send_forward_failure(const core::protocol::Frame& request);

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
    bool link_events_ = false;
    Forwarder forwarder_ = nullptr;
    void* forwarder_user_ = nullptr;
    uint16_t event_sequence_ = 0;
};

}  // namespace stm32
}  // namespace trt
