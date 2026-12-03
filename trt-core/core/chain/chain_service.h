#pragma once

#include <stdint.h>

#include "core/chain/chain_commands.h"  // register_chain_commands (all runtimes)
#include "core/chain/link_event.h"
#include "core/config/features.h"

#if TRT_HAS_STL

#include <vector>

#include "core/board/board_context.h"
#include "core/dispatcher/command_registry.h"
#include "core/protocol/encoder.h"
#include "core/protocol/parser.h"
#include "interfaces/i2c.h"

// Board chaining, Phase 1 (TRT_CHAINING_SPEC_v0.1): discovery and node-address assignment.
//
//   master (host session)                    slave (STANDALONE, I2C target at 0x10)
//   PING, BOARD_ID 0xFFFF      -- TX_FRAME -->  dispatched like any frame
//                              <-- RX_FRAME --  ACK (header carries the slave's static BOARD_ID)
//   CHAIN_ASSIGN_ID 202        -- TX_FRAME -->  role SLAVE, TRT address 202 kept in RAM
//                              <-- RX_FRAME --  ACK (BOARD_ID 202 from now on)
//
// Only TRT V0.1 frames and the existing dispatcher are used: no second protocol, no separate handlers.
// Once assigned, the slave is queried every period (HWID, to its address) as presence check: three
// misses free the port, a reply from another address (the slave restarted and lost its address)
// re-assigns it, and each answer is reported to the host as the slave's heartbeat.
// Host frames addressed to an assigned slave are forwarded one hop (forward()). Not implemented: events
// from slaves to the host, firmware update over the chain, CRC, multi-hop.

namespace trt {
namespace core {
namespace chain {

constexpr uint32_t kChainDiscoveryIntervalMs = 1000;
constexpr uint32_t kChainReplyTimeoutMs = 100;  // per hop, spec section 14.1
constexpr uint32_t kChainStatusPollMs = 5;      // LINK_STATUS polling while a reply is awaited
constexpr uint8_t kChainMaxMisses = 3;          // spec section 16: unreachable after 3 failures

// Controller side of one TRT I2C link (spec section 14.1), over the platform's II2c.
class I2cLinkMaster {
   public:
    explicit I2cLinkMaster(interfaces::II2c& bus, uint8_t address);
    bool write_frame(const std::vector<uint8_t>& frame);  // false: no target (NACK) or bus error
    int pending_length();                                  // LINK_STATUS; -1 on bus error
    bool read_frame(size_t length, std::vector<uint8_t>& frame);

   private:
    bool select(uint8_t reg);
    interfaces::II2c& bus_;
    uint8_t address_;
};

// Master side: discovers and assigns the board on each downstream port. Call poll() from the main loop;
// it does nothing until the host talks to this board (host session). The board's role is STANDALONE
// while nothing is assigned and MASTER once a board is. Each poll performs at most one short I2C step.
class ChainMaster {
   public:
    using Clock = uint32_t (*)();

    explicit ChainMaster(Clock now_ms, uint32_t interval_ms = kChainDiscoveryIntervalMs);

    // Downstream port 1..kMaxDownstreamPorts; its board gets TRT address master + port (201 -> 202).
    // Phase 1 platforms register one port.
    void add_port(uint8_t port, interfaces::II2c& bus);

    // Returns true when the downstream topology changed (node assigned or lost).
    bool poll(board::BoardContext& context);

    // Diagnostics: called for every frame sent on a port, every reply read and every failed exchange.
    void set_observer(LinkObserver observer, void* user);

    // Heartbeat of a chained board, on its behalf: called once per period when the presence check of an
    // assigned slave is answered in its name. ``sequence`` restarts at 1 after each (re)assignment.
    using NodeHeartbeat = void (*)(void* user, uint16_t address, uint16_t sequence, bool has_hwid, uint16_t hwid);
    void set_heartbeat_observer(NodeHeartbeat observer, void* user);

    // Mode values of a chained board, on its behalf: after each answered presence check the master reads
    // A0 (ANALOG_READ 0x000C, input 0) from the slave and reports the raw value here, so the host sees the
    // same MODE_VALUE for 202 as for a board on its own serial port. A slave whose mode publishes no
    // analog input (NACK) is not asked again until it is assigned again. Only A0 for now.
    using NodeValue = void (*)(void* user, uint16_t address, uint16_t sequence, uint8_t input, uint16_t value);
    void set_value_observer(NodeValue observer, void* user);

    // Phase 2, one hop: host -> chained board. When ``request.board_id`` is the address of a board on a
    // downstream port, the host's frame is sent unchanged over that port's link and the reply with the
    // same SEQ_ID is returned unchanged in ``reply`` (blocking, at most kChainReplyTimeoutMs).
    enum class ForwardResult : uint8_t { kNoRoute, kNoAck, kNoReply, kOk };
    ForwardResult forward(board::BoardContext& context, const protocol::Frame& request, const uint8_t* raw,
                          size_t length, std::vector<uint8_t>& reply);

   private:
    enum class Step : uint8_t { kIdle, kAwaitPing, kAwaitAssign, kAwaitValue };
    struct Port {
        uint8_t number = 0;
        interfaces::II2c* bus = nullptr;
        Step step = Step::kIdle;
        uint32_t last_ping_ms = 0;
        uint32_t deadline_ms = 0;
        uint32_t last_status_ms = 0;
        uint16_t seq = 0;
        uint16_t reply_board_id = 0;
        uint16_t sent_board_id = 0;  // header of the frame awaiting a reply (for diagnostics)
        uint16_t sent_command = 0;
        uint16_t heartbeat_seq = 0;  // SEQ of the heartbeats reported for this port's slave
        uint16_t value_seq = 0;      // SEQ of the mode values reported for this port's slave
        bool values_unsupported = false;  // the slave's mode publishes no analog input: stop asking
        uint8_t misses = 0;
        bool started = false;
    };

    bool poll_port(Port& port, board::BoardContext& context, uint32_t now);
    bool send(Port& port, uint16_t board_id, uint16_t command, const std::vector<uint8_t>& payload, uint32_t now);
    int take_reply(Port& port, uint32_t now, protocol::Frame& reply);  // 1 reply, 0 waiting, -1 failed
    bool fail(Port& port, board::BoardContext& context);
    void report(const Port& port, LinkDirection direction, LinkStatus status, uint16_t board_id, uint16_t command);

    Clock now_ms_;
    uint32_t interval_ms_;
    Port ports_[board::kMaxDownstreamPorts]{};
    uint8_t port_count_ = 0;
    LinkObserver observer_ = nullptr;
    void* observer_user_ = nullptr;
    NodeHeartbeat heartbeat_ = nullptr;
    void* heartbeat_user_ = nullptr;
    NodeValue value_ = nullptr;
    void* value_user_ = nullptr;
    protocol::ProtocolEncoder encoder_;
    protocol::ProtocolParser parser_;
};


}  // namespace chain
}  // namespace core
}  // namespace trt

#endif  // TRT_HAS_STL
