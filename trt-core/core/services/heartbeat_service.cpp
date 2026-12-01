#include "core/services/heartbeat_service.h"

#include "core/config/features.h"
#include "core/protocol/encoder.h"
#include "core/protocol/frame.h"
#include "core/protocol/identifiers.h"

namespace trt {
namespace core {
namespace services {

HeartbeatService::HeartbeatService(Clock now_ms, uint32_t interval_ms)
    : now_ms_(now_ms), interval_ms_(interval_ms) {}

void HeartbeatService::send_now() { started_ = false; }

void HeartbeatService::poll(transports::ITransport& transport, uint16_t board_id, bool has_hwid, uint16_t hwid) {
    const uint32_t now = now_ms_();
    if (started_ && static_cast<uint32_t>(now - last_sent_ms_) < interval_ms_) {
        return;
    }
    started_ = true;
    last_sent_ms_ = now;

    protocol::Frame frame;
    frame.sync = protocol::kSyncWord;
    frame.version = protocol::kProtocolWireVersion;
    frame.flags = protocol::kFlagEvent;
    frame.board_id = board_id;
    frame.seq_id = ++sequence_;
    frame.command = static_cast<uint16_t>(protocol::EventId::kHeartbeat);
    frame.length = has_hwid ? 2 : 0;
#if TRT_HAS_STL
    if (has_hwid) {
        frame.payload = {static_cast<uint8_t>(hwid >> 8U), static_cast<uint8_t>(hwid & 0xFFU)};
    }
#else
    if (has_hwid) {
        frame.payload[0] = static_cast<uint8_t>(hwid >> 8U);
        frame.payload[1] = static_cast<uint8_t>(hwid & 0xFFU);
    }
#endif
    frame.crc16 = 0;

    const protocol::ProtocolEncoder encoder;
#if TRT_HAS_STL
    const auto encoded = encoder.encode(frame);
    transport.send(encoded.data(), encoded.size());
#else
    uint8_t encoded[16]{};
    size_t encoded_length = 0;
    if (encoder.encode(frame, encoded, sizeof(encoded), &encoded_length)) {
        transport.send(encoded, encoded_length);
    }
#endif
}

}  // namespace services
}  // namespace core
}  // namespace trt
