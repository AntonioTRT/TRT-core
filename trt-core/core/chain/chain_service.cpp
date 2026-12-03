#include "core/chain/chain_service.h"

#if TRT_HAS_STL

#include "core/protocol/identifiers.h"
#include "transports/i2c/i2c_link.h"

namespace trt {
namespace core {
namespace chain {

using protocol::CommandId;
using protocol::ResponseId;

// ---- I2cLinkMaster --------------------------------------------------------------------------------

I2cLinkMaster::I2cLinkMaster(interfaces::II2c& bus, uint8_t address) : bus_(bus), address_(address) {}

bool I2cLinkMaster::select(uint8_t reg) { return bus_.write(address_, &reg, 1); }

bool I2cLinkMaster::write_frame(const std::vector<uint8_t>& frame) {
    if (frame.empty() || frame.size() > transports::kLinkMaxFrameSize) {
        return false;
    }
    std::vector<uint8_t> transfer;
    transfer.reserve(frame.size() + 1);
    transfer.push_back(transports::kLinkRegTxFrame);
    transfer.insert(transfer.end(), frame.begin(), frame.end());
    return bus_.write(address_, transfer.data(), transfer.size());
}

int I2cLinkMaster::pending_length() {
    uint8_t status[2]{};
    if (!select(transports::kLinkRegStatus) || !bus_.read(address_, status, sizeof(status))) {
        return -1;
    }
    return (status[0] << 8U) | status[1];
}

bool I2cLinkMaster::read_frame(size_t length, std::vector<uint8_t>& frame) {
    if (length == 0 || length > transports::kLinkMaxFrameSize) {
        return false;
    }
    frame.assign(length, 0);
    return select(transports::kLinkRegRxFrame) && bus_.read(address_, frame.data(), length);
}

// ---- ChainMaster ----------------------------------------------------------------------------------

ChainMaster::ChainMaster(Clock now_ms, uint32_t interval_ms) : now_ms_(now_ms), interval_ms_(interval_ms) {}

void ChainMaster::add_port(uint8_t port, interfaces::II2c& bus) {
    if (port_count_ >= board::kMaxDownstreamPorts || port < 1 || port > board::kMaxDownstreamPorts) {
        return;
    }
    Port& entry = ports_[port_count_++];
    entry.number = port;
    entry.bus = &bus;
}

void ChainMaster::set_observer(LinkObserver observer, void* user) {
    observer_ = observer;
    observer_user_ = user;
}

void ChainMaster::set_heartbeat_observer(NodeHeartbeat observer, void* user) {
    heartbeat_ = observer;
    heartbeat_user_ = user;
}

void ChainMaster::set_value_observer(NodeValue observer, void* user) {
    value_ = observer;
    value_user_ = user;
}

void ChainMaster::report(const Port& port, LinkDirection direction, LinkStatus status, uint16_t board_id,
                         uint16_t command) {
    if (observer_ != nullptr) {
        observer_(observer_user_, LinkEvent{kLinkSideMaster, direction, status, port.number, board_id, command});
    }
}

bool ChainMaster::poll(board::BoardContext& context) {
    if (!context.chain().host_session() || port_count_ == 0) {  // only a board the host talks to masters
        return false;
    }
    const uint32_t now = now_ms_();
    bool changed = false;
    for (uint8_t index = 0; index < port_count_; ++index) {
        changed = poll_port(ports_[index], context, now) || changed;
    }
    return changed;
}

bool ChainMaster::poll_port(Port& port, board::BoardContext& context, uint32_t now) {
    const board::ChainNode& node = context.chain().downstream(port.number);
    // Same TRT addressing as everywhere else: master 201 -> 202 on port 1. Never derived from the HWID.
    const uint16_t address = board::node_address_for_port(context.info().board_id, port.number);

    if (port.step == Step::kIdle) {
        if (port.started && now - port.last_ping_ms < interval_ms_) {
            return false;
        }
        port.started = true;
        port.last_ping_ms = now;
        // Discovery: PING to "whoever is there". Presence check of an assigned slave: HWID query to its
        // address; any answer in its name proves it runs, and the master reports it to the host as the
        // slave's heartbeat (with the HWID when the slave reads one).
        const bool assigned = node.address != 0;
        const uint16_t target = assigned ? node.address : protocol::kBroadcastBoardId;
        const CommandId query = assigned ? CommandId::kHwid : CommandId::kPing;
        if (!send(port, target, static_cast<uint16_t>(query), {}, now)) {
            return fail(port, context);  // nothing answers on the bus: normal when no board is attached
        }
        port.step = Step::kAwaitPing;
        return false;
    }

    protocol::Frame reply;
    const int outcome = take_reply(port, now, reply);
    if (outcome == 0) {
        return false;
    }
    if (port.step == Step::kAwaitValue) {
        // Mode value read after a successful presence check: never counts as a miss.
        port.step = Step::kIdle;
        if (outcome > 0 && reply.board_id == node.address) {
            if (reply.command == static_cast<uint16_t>(ResponseId::kData) && reply.payload.size() == 2) {
                const uint16_t value = static_cast<uint16_t>((reply.payload[0] << 8U) | reply.payload[1]);
                value_(value_user_, node.address, ++port.value_seq, 0, value);
            } else if (reply.command == static_cast<uint16_t>(ResponseId::kNack)) {
                port.values_unsupported = true;
            }
        }
        return false;
    }
    if (outcome < 0) {
        return fail(port, context);
    }

    if (port.step == Step::kAwaitPing) {
        port.misses = 0;
        bool changed = false;
        if (node.address != 0) {
            if (reply.board_id == node.address) {
                port.step = Step::kIdle;  // assigned node still present
                if (heartbeat_ != nullptr) {
                    const bool has_hwid = reply.command == static_cast<uint16_t>(ResponseId::kData) &&
                                          reply.payload.size() == 2;
                    const uint16_t hwid =
                        has_hwid ? static_cast<uint16_t>((reply.payload[0] << 8U) | reply.payload[1]) : 0;
                    heartbeat_(heartbeat_user_, node.address, ++port.heartbeat_seq, has_hwid, hwid);
                }
                if (value_ != nullptr && !port.values_unsupported) {
                    const std::vector<uint8_t> input{0};  // A0
                    if (send(port, node.address, static_cast<uint16_t>(CommandId::kAnalogRead), input, now)) {
                        port.step = Step::kAwaitValue;
                    }
                }
                return false;
            }
            // Another address answered: the slave restarted (its address is kept in RAM only) or was
            // swapped. Free the port and assign the address again right away.
            context.chain().clear_downstream(port.number);
            changed = true;
        }
        port.reply_board_id = reply.board_id;  // the slave's own address before assignment
        const std::vector<uint8_t> payload{static_cast<uint8_t>(address >> 8U), static_cast<uint8_t>(address & 0xFFU)};
        if (!send(port, protocol::kBroadcastBoardId, static_cast<uint16_t>(CommandId::kChainAssignId), payload, now)) {
            port.step = Step::kIdle;
            return changed;
        }
        port.step = Step::kAwaitAssign;
        return changed;
    }

    // Step::kAwaitAssign: an ACK means the slave took the address.
    port.step = Step::kIdle;
    if (reply.command != static_cast<uint16_t>(ResponseId::kAck)) {
        return false;  // refused (e.g. the other board is a master too); retried next period
    }
    context.chain().set_downstream(port.number, address, port.reply_board_id);
    port.heartbeat_seq = 0;  // the first heartbeat after an assignment has SEQ 1: the CLI shows POWER-ON
    port.value_seq = 0;
    port.values_unsupported = false;  // a new (or restarted) slave may run another mode: ask again
    return true;
}

ChainMaster::ForwardResult ChainMaster::forward(board::BoardContext& context, const protocol::Frame& request,
                                                const uint8_t* raw, size_t length, std::vector<uint8_t>& reply) {
    Port* port = nullptr;
    for (uint8_t index = 0; index < port_count_; ++index) {
        if (context.chain().downstream(ports_[index].number).address == request.board_id) {
            port = &ports_[index];
        }
    }
    if (port == nullptr || request.board_id == 0) {
        return ForwardResult::kNoRoute;
    }
    // A presence exchange in progress is abandoned (its reply is skipped by SEQ_ID); the PING repeats
    // next period. Nothing else uses the bus meanwhile: this call blocks the main loop.
    port->step = Step::kIdle;
    I2cLinkMaster link(*port->bus, board::kChainLinkAddress);
    if (!link.write_frame(std::vector<uint8_t>(raw, raw + length))) {
        report(*port, kLinkSent, kLinkNoAck, request.board_id, request.command);
        return ForwardResult::kNoAck;
    }
    report(*port, kLinkSent, kLinkOk, request.board_id, request.command);

    const uint32_t start = now_ms_();
    while (static_cast<uint32_t>(now_ms_() - start) <= kChainReplyTimeoutMs) {
        const uint32_t wait_from = now_ms_();
        while (static_cast<uint32_t>(now_ms_() - wait_from) < kChainStatusPollMs) {
        }
        const int pending = link.pending_length();
        if (pending < 0) {
            report(*port, kLinkReceived, kLinkNoAck, request.board_id, request.command);
            return ForwardResult::kNoAck;
        }
        if (pending == 0) {
            continue;
        }
        std::vector<uint8_t> data;
        if (!link.read_frame(static_cast<size_t>(pending), data)) {
            report(*port, kLinkReceived, kLinkNoAck, request.board_id, request.command);
            return ForwardResult::kNoAck;
        }
        const protocol::ParseResult parsed = parser_.parse(data);
        if (!parsed.ok) {
            report(*port, kLinkReceived, kLinkBadFrame, 0, 0);
            continue;
        }
        if (parsed.frame.seq_id != request.seq_id) {
            continue;  // a late reply to an earlier PING
        }
        report(*port, kLinkReceived, kLinkOk, parsed.frame.board_id, parsed.frame.command);
        reply.swap(data);
        return ForwardResult::kOk;
    }
    report(*port, kLinkReceived, kLinkNoReply, request.board_id, request.command);
    return ForwardResult::kNoReply;
}

bool ChainMaster::send(Port& port, uint16_t board_id, uint16_t command, const std::vector<uint8_t>& payload,
                       uint32_t now) {
    protocol::Frame frame;
    frame.sync = protocol::kSyncWord;
    frame.version = protocol::kProtocolWireVersion;
    frame.board_id = board_id;
    frame.seq_id = ++port.seq;
    frame.command = command;
    frame.payload = payload;
    I2cLinkMaster link(*port.bus, board::kChainLinkAddress);
    if (!link.write_frame(encoder_.encode(frame))) {
        report(port, kLinkSent, kLinkNoAck, board_id, command);
        return false;
    }
    report(port, kLinkSent, kLinkOk, board_id, command);
    port.sent_board_id = board_id;
    port.sent_command = command;
    port.deadline_ms = now + kChainReplyTimeoutMs;
    port.last_status_ms = now;
    return true;
}

int ChainMaster::take_reply(Port& port, uint32_t now, protocol::Frame& reply) {
    if (static_cast<int32_t>(now - port.deadline_ms) > 0) {
        report(port, kLinkReceived, kLinkNoReply, port.sent_board_id, port.sent_command);
        return -1;
    }
    if (now - port.last_status_ms < kChainStatusPollMs) {
        return 0;
    }
    port.last_status_ms = now;
    I2cLinkMaster link(*port.bus, board::kChainLinkAddress);
    const int length = link.pending_length();
    if (length < 0) {
        report(port, kLinkReceived, kLinkNoAck, port.sent_board_id, port.sent_command);
        return -1;
    }
    if (length == 0) {
        return 0;
    }
    std::vector<uint8_t> raw;
    if (!link.read_frame(static_cast<size_t>(length), raw)) {
        report(port, kLinkReceived, kLinkNoAck, port.sent_board_id, port.sent_command);
        return -1;
    }
    const protocol::ParseResult parsed = parser_.parse(raw);
    if (!parsed.ok) {
        report(port, kLinkReceived, kLinkBadFrame, 0, 0);
        return 0;  // damaged: keep waiting until the deadline
    }
    if (parsed.frame.seq_id != port.seq) {
        return 0;  // stale reply to an earlier request
    }
    reply = parsed.frame;
    report(port, kLinkReceived, kLinkOk, reply.board_id, reply.command);
    return 1;
}

bool ChainMaster::fail(Port& port, board::BoardContext& context) {
    port.step = Step::kIdle;
    if (context.chain().downstream(port.number).address == 0) {
        return false;
    }
    if (++port.misses < kChainMaxMisses) {
        return false;
    }
    port.misses = 0;
    context.chain().clear_downstream(port.number);  // node gone: the port is discovered again
    return true;
}


}  // namespace chain
}  // namespace core
}  // namespace trt

#endif  // TRT_HAS_STL
