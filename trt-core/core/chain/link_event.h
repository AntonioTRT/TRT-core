#pragma once

#include <stddef.h>
#include <stdint.h>

// Chaining diagnostics: what crossed the TRT I2C link, reported to the host as EventId::kChainLink so that
// `trt listen-verbose` shows the I2C side of discovery. Only the frame header is reported, not its payload.

namespace trt {
namespace core {
namespace chain {

enum LinkSide : uint8_t { kLinkSideMaster = 0, kLinkSideSlave = 1 };
enum LinkDirection : uint8_t { kLinkSent = 0, kLinkReceived = 1 };
enum LinkStatus : uint8_t {
    kLinkOk = 0,
    kLinkNoAck = 1,      // nobody acknowledged I2C address 0x10 (no slave listening), or a bus error
    kLinkNoReply = 2,    // the slave took the frame but no reply arrived within kChainReplyTimeoutMs
    kLinkBadFrame = 3,   // bytes arrived but did not parse as a TRT frame
};

struct LinkEvent {
    LinkSide side;
    LinkDirection direction;
    LinkStatus status;
    uint8_t port;       // master: downstream port number; slave: 0
    uint16_t board_id;  // BOARD_ID of the frame on the link (0 if none was read)
    uint16_t command;   // COMMAND of the frame on the link (0 if none was read)
};

constexpr size_t kLinkEventPayloadSize = 8;

inline void encode_link_event(const LinkEvent& event, uint8_t (&payload)[kLinkEventPayloadSize]) {
    payload[0] = event.side;
    payload[1] = event.direction;
    payload[2] = event.status;
    payload[3] = event.port;
    payload[4] = static_cast<uint8_t>(event.board_id >> 8U);
    payload[5] = static_cast<uint8_t>(event.board_id & 0xFFU);
    payload[6] = static_cast<uint8_t>(event.command >> 8U);
    payload[7] = static_cast<uint8_t>(event.command & 0xFFU);
}

// Receives link events (called from the main loop, never from an interrupt).
using LinkObserver = void (*)(void* user, const LinkEvent& event);

}  // namespace chain
}  // namespace core
}  // namespace trt
