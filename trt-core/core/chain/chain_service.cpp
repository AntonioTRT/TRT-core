#include "core/chain/chain_service.h"

#if TRT_HAS_STL

#include "core/protocol/identifiers.h"
#include "transports/i2c/i2c_link.h"

namespace trt {
namespace core {
namespace chain {

namespace {

using dispatcher::CommandResult;
using protocol::CommandId;
using protocol::ResponseId;

void put_u16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value >> 8U));
    out.push_back(static_cast<uint8_t>(value & 0xFFU));
}

// CHAIN_ASSIGN_ID: the upstream master gives this board its TRT address (e.g. 202). Kept in RAM only.
CommandResult assign_id(const protocol::Frame& frame, board::BoardContext& context) {
    CommandResult result;
    if (frame.payload.size() != 2) {
        result.error = errors::ErrorCode::kInvalidFrame;
        return result;
    }
    const uint16_t address = static_cast<uint16_t>((frame.payload[0] << 8U) | frame.payload[1]);
    if (!context.chain().assign(address)) {
        result.error = errors::ErrorCode::kInvalidFrame;  // NACK invalid argument: bad ID, or we are master
        return result;
    }
    result.response_id = static_cast<uint16_t>(ResponseId::kAck);
    return result;
}

// CHAIN_TOPOLOGY: this board's NodeRuntime, then the board on each occupied downstream port.
CommandResult topology(const protocol::Frame&, board::BoardContext& context) {
    CommandResult result;
    const board::ChainState& chain = context.chain();
    const board::NodeRuntime node = context.node();
    result.payload.push_back(static_cast<uint8_t>(node.role));
    result.payload.push_back(static_cast<uint8_t>(node.transport));
    put_u16(result.payload, node.address);
    put_u16(result.payload, node.parent);
    for (uint8_t port = 1; port <= board::kMaxDownstreamPorts; ++port) {
        const board::ChainNode& node = chain.downstream(port);
        if (node.address != 0) {
            result.payload.push_back(port);
            put_u16(result.payload, node.address);
            put_u16(result.payload, node.static_address);
        }
    }
    return result;
}

}  // namespace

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
        // Discovery and presence check are the same PING: to "whoever is there" until assigned.
        const uint16_t target = node.address != 0 ? node.address : protocol::kBroadcastBoardId;
        if (!send(port, target, static_cast<uint16_t>(CommandId::kPing), {}, now)) {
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
    if (outcome < 0) {
        return fail(port, context);
    }

    if (port.step == Step::kAwaitPing) {
        port.misses = 0;
        if (node.address != 0) {
            port.step = Step::kIdle;  // assigned node still present
            return false;
        }
        port.reply_board_id = reply.board_id;  // the slave's own address before assignment
        const std::vector<uint8_t> payload{static_cast<uint8_t>(address >> 8U), static_cast<uint8_t>(address & 0xFFU)};
        if (!send(port, protocol::kBroadcastBoardId, static_cast<uint16_t>(CommandId::kChainAssignId), payload, now)) {
            return fail(port, context);
        }
        port.step = Step::kAwaitAssign;
        return false;
    }

    // Step::kAwaitAssign: an ACK means the slave took the address.
    port.step = Step::kIdle;
    if (reply.command != static_cast<uint16_t>(ResponseId::kAck)) {
        return false;  // refused (e.g. the other board is a master too); retried next period
    }
    context.chain().set_downstream(port.number, address, port.reply_board_id);
    return true;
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
        return false;
    }
    port.deadline_ms = now + kChainReplyTimeoutMs;
    port.last_status_ms = now;
    return true;
}

int ChainMaster::take_reply(Port& port, uint32_t now, protocol::Frame& reply) {
    if (static_cast<int32_t>(now - port.deadline_ms) > 0) {
        return -1;
    }
    if (now - port.last_status_ms < kChainStatusPollMs) {
        return 0;
    }
    port.last_status_ms = now;
    I2cLinkMaster link(*port.bus, board::kChainLinkAddress);
    const int length = link.pending_length();
    if (length < 0) {
        return -1;
    }
    if (length == 0) {
        return 0;
    }
    std::vector<uint8_t> raw;
    if (!link.read_frame(static_cast<size_t>(length), raw)) {
        return -1;
    }
    const protocol::ParseResult parsed = parser_.parse(raw);
    if (!parsed.ok || parsed.frame.seq_id != port.seq) {
        return 0;  // stale or damaged: keep waiting until the deadline
    }
    reply = parsed.frame;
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

void register_chain_commands(dispatcher::CommandRegistry& registry) {
    registry.register_handler(static_cast<uint16_t>(CommandId::kChainAssignId), assign_id);
    registry.register_handler(static_cast<uint16_t>(CommandId::kChainTopology), topology);
}

}  // namespace chain
}  // namespace core
}  // namespace trt

#endif  // TRT_HAS_STL
