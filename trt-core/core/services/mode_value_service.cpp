#include "core/services/mode_value_service.h"

#include "core/config/features.h"
#include "core/protocol/encoder.h"
#include "core/protocol/frame.h"
#include "core/protocol/identifiers.h"

namespace trt {
namespace core {
namespace services {

namespace {
constexpr uint8_t kMaxAnalogInputs = 8;  // A0..A7, as the ANALOG_READ query
}

ModeValueService::ModeValueService(Clock now_ms, uint32_t interval_ms) : now_ms_(now_ms), interval_ms_(interval_ms) {}

void ModeValueService::poll(transports::ITransport& transport, const board::BoardContext& context) {
    if (!context.has_analog_source()) {
        return;  // the mode publishes nothing
    }
    const uint32_t now = now_ms_();
    if (started_ && static_cast<uint32_t>(now - last_sent_ms_) < interval_ms_) {
        return;
    }
    started_ = true;
    last_sent_ms_ = now;
    for (uint8_t input = 0; input < kMaxAnalogInputs; ++input) {
        uint16_t value = 0;
        if (context.read_analog(input, value)) {
            send(transport, context.address(), input, value);
        }
    }
}

void ModeValueService::send(transports::ITransport& transport, uint16_t board_id, uint8_t input, uint16_t value) {
    protocol::Frame frame;
    frame.sync = protocol::kSyncWord;
    frame.version = protocol::kProtocolWireVersion;
    frame.flags = protocol::kFlagEvent;
    frame.board_id = board_id;
    frame.seq_id = ++sequence_;
    frame.command = static_cast<uint16_t>(protocol::EventId::kModeValue);
    frame.length = 4;
    const uint8_t payload[4] = {kModeValueAnalogInput, input, static_cast<uint8_t>(value >> 8U),
                                static_cast<uint8_t>(value & 0xFFU)};
#if TRT_HAS_STL
    frame.payload.assign(payload, payload + sizeof(payload));
#else
    for (uint8_t index = 0; index < sizeof(payload); ++index) {
        frame.payload[index] = payload[index];
    }
#endif
    frame.crc16 = 0;

    const protocol::ProtocolEncoder encoder;
#if TRT_HAS_STL
    const auto encoded = encoder.encode(frame);
    transport.send(encoded.data(), encoded.size());
#else
    uint8_t encoded[20]{};
    size_t encoded_length = 0;
    if (encoder.encode(frame, encoded, sizeof(encoded), &encoded_length)) {
        transport.send(encoded, encoded_length);
    }
#endif
}

}  // namespace services
}  // namespace core
}  // namespace trt
