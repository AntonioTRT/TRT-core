#include "core/chain/chain_commands.h"

#include "core/board/board_context.h"
#include "core/protocol/identifiers.h"

namespace trt {
namespace core {
namespace chain {

namespace {

using dispatcher::CommandResult;
using protocol::CommandId;
using protocol::ResponseId;

void put_u8(CommandResult& result, uint8_t value) {
#if TRT_HAS_STL
    result.payload.push_back(value);
#else
    if (result.payload_length < sizeof(result.payload)) {
        result.payload[result.payload_length++] = value;
    }
#endif
}

void put_u16(CommandResult& result, uint16_t value) {
    put_u8(result, static_cast<uint8_t>(value >> 8U));
    put_u8(result, static_cast<uint8_t>(value & 0xFFU));
}

uint16_t payload_size(const protocol::Frame& frame) {
#if TRT_HAS_STL
    return static_cast<uint16_t>(frame.payload.size());
#else
    return frame.length;
#endif
}

// CHAIN_ASSIGN_ID: the upstream master gives this board its TRT address (e.g. 202). Kept in RAM only.
CommandResult assign_id(const protocol::Frame& frame, board::BoardContext& context) {
    CommandResult result;
    if (payload_size(frame) != 2) {
        result.error = errors::ErrorCode::kInvalidFrame;
        return result;
    }
    const uint16_t address = static_cast<uint16_t>((frame.payload[0] << 8U) | frame.payload[1]);
    if (!context.chain().assign(address)) {
        result.error = errors::ErrorCode::kInvalidFrame;  // NACK invalid argument: not x02..x09, or a host
        return result;
    }
    result.response_id = static_cast<uint16_t>(ResponseId::kAck);
    return result;
}

// CHAIN_TOPOLOGY: this board's NodeRuntime, then the board on each occupied downstream port.
CommandResult topology(const protocol::Frame&, board::BoardContext& context) {
    CommandResult result;
    const board::NodeRuntime node = context.node();
    put_u8(result, static_cast<uint8_t>(node.role));
    put_u8(result, static_cast<uint8_t>(node.transport));
    put_u16(result, node.address);
    put_u16(result, node.parent);
    for (uint8_t port = 1; port <= board::kMaxDownstreamPorts; ++port) {
        const board::ChainNode& chained = context.chain().downstream(port);
        if (chained.address != 0) {
            put_u8(result, port);
            put_u16(result, chained.address);
            put_u16(result, chained.static_address);
        }
    }
    return result;
}

}  // namespace

void register_chain_commands(dispatcher::CommandRegistry& registry) {
    registry.register_handler(static_cast<uint16_t>(CommandId::kChainAssignId), assign_id);
    registry.register_handler(static_cast<uint16_t>(CommandId::kChainTopology), topology);
}

}  // namespace chain
}  // namespace core
}  // namespace trt
