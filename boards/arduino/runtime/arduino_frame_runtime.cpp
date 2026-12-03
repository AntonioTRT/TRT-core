#include "arduino_frame_runtime.h"

#include <Arduino.h>

#include "core/protocol/identifiers.h"
#include "transports/i2c/i2c_link.h"

namespace {

// Millisecond clock handed to the shared HeartbeatService.
uint32_t trt_now_ms() { return static_cast<uint32_t>(millis()); }

uint16_t error_identifier(trt::core::errors::ErrorCode error) {
    using trt::core::errors::ErrorCode;
    using trt::core::protocol::ErrorId;
    switch (error) {
        case ErrorCode::kUnsupportedCommand:
        case ErrorCode::kCapabilityUnavailable:
            return static_cast<uint16_t>(ErrorId::kUnsupportedCommand);
        case ErrorCode::kInvalidFrame:
            return static_cast<uint16_t>(ErrorId::kInvalidArgument);
        default:
            return static_cast<uint16_t>(ErrorId::kInternal);
    }
}

#if defined(TRT_ARDUINO_PROTOCOL_DEBUG)
void log_packet(const char* direction, uint16_t board_id, uint16_t sequence_id, uint16_t command) {
    Serial.print(F("[TRT] "));
    Serial.print(direction);
    Serial.print(F(" board="));
    Serial.print(board_id);
    Serial.print(F(" seq="));
    Serial.print(sequence_id);
    Serial.print(F(" command=0x"));
    Serial.println(command, HEX);
}
#endif

}  // namespace

namespace trt {
namespace arduino {

ArduinoFrameRuntime::ArduinoFrameRuntime(transports::ITransport& transport,
                                         core::dispatcher::CommandDispatcher& dispatcher,
                                         core::board::BoardContext& context)
    : transport_(transport), dispatcher_(dispatcher), context_(context), heartbeat_(trt_now_ms), mode_values_(trt_now_ms), hwid_monitor_(nullptr, trt_now_ms) {
    // Same clock for the UPTIME query (shared logic in core/services).
    context_.set_uptime_clock(trt_now_ms);
}

void ArduinoFrameRuntime::set_hwid_reader(core::services::HwidMonitor::Reader reader) {
    hwid_monitor_ = core::services::HwidMonitor(reader, trt_now_ms);
}

void ArduinoFrameRuntime::set_link(transports::ITransport* link) { link_ = link; }

void ArduinoFrameRuntime::poll() {
    uint8_t received[32]{};
    const size_t length = transport_.receive(received, sizeof(received));
    for (size_t index = 0; index < length; ++index) {
        accept_byte(received[index]);
    }
    if (link_ != nullptr) {
        // The link delivers whole frames (one I2C write each).
        uint8_t frame[transports::kLinkMaxFrameSize];
        const size_t frame_length = link_->receive(frame, sizeof(frame));
        if (frame_length > 0) {
            process_frame(frame, frame_length, *link_);
        }
    }
    // Presence indicator for TRT-cli `trt listen` (shared logic in core/services).
    if (hwid_monitor_.poll(context_)) {
        heartbeat_.send_now();  // report a changed HWID at once
    }
    heartbeat_.poll(transport_, context_.address(), context_.has_hwid(), context_.hwid());
    mode_values_.poll(transport_, context_);  // nothing unless the mode publishes a value
}

void ArduinoFrameRuntime::accept_byte(uint8_t value) {
    if (frame_length_ == 0) {
        if (value == 0xAA) {
            frame_buffer_[frame_length_++] = value;
        }
        return;
    }
    if (frame_length_ == 1 && value != 0x55) {
        frame_length_ = 0;
        accept_byte(value);
        return;
    }
    if (frame_length_ >= kMaxFrameSize) {
        reset();
        return;
    }

    frame_buffer_[frame_length_++] = value;
    if (frame_length_ < 12) {
        return;
    }

    const size_t payload_length = (static_cast<size_t>(frame_buffer_[10]) << 8U) | frame_buffer_[11];
    const size_t expected_length = 14 + payload_length;
    if (expected_length > kMaxFrameSize) {
        reset();
        return;
    }
    if (frame_length_ == expected_length) {
        process_frame(frame_buffer_, frame_length_, transport_);
        reset();
    }
}

void ArduinoFrameRuntime::process_frame(const uint8_t* data, size_t length, transports::ITransport& reply_to) {
#if TRT_HAS_STL
    const std::vector<uint8_t> raw(data, data + length);
    const auto parsed = parser_.parse(raw);
#else
    const auto parsed = parser_.parse(data, length);
#endif
    if (!parsed.ok) {
#if defined(TRT_ARDUINO_PROTOCOL_DEBUG)
        Serial.println(F("[TRT] RX invalid frame"));
#endif
        core::dispatcher::CommandResult result;
        result.error = core::errors::ErrorCode::kInvalidFrame;
        send_result(0, result, reply_to);
        return;
    }
    if (&reply_to == &transport_) {
        context_.chain().note_host_session();  // a host talks to this board: it will not become a slave
    }
#if defined(TRT_ARDUINO_PROTOCOL_DEBUG)
    log_packet("RX", parsed.frame.board_id, parsed.frame.seq_id, parsed.frame.command);
#endif
    send_result(parsed.frame.seq_id, dispatcher_.dispatch(parsed.frame, context_), reply_to);
}

void ArduinoFrameRuntime::send_result(uint16_t sequence_id, const core::dispatcher::CommandResult& result,
                                      transports::ITransport& reply_to) {
    core::protocol::Frame response;
    response.sync = core::protocol::kSyncWord;
    response.version = core::protocol::kProtocolWireVersion;
    response.board_id = context_.address();  // the assigned address once this board is a slave
    response.seq_id = sequence_id;
    response.crc16 = 0;

    if (result.error == core::errors::ErrorCode::kNone) {
        response.command = result.response_id;
#if TRT_HAS_STL
        response.payload = result.payload;
#else
        response.length = result.payload_length;
        for (uint16_t index = 0; index < response.length; ++index) {
            response.payload[index] = result.payload[index];
        }
#endif
    } else {
        response.command = static_cast<uint16_t>(core::protocol::ResponseId::kNack);
        const uint16_t error = error_identifier(result.error);
#if TRT_HAS_STL
        response.payload = {static_cast<uint8_t>((error >> 8U) & 0xFFU), static_cast<uint8_t>(error & 0xFFU)};
#else
        response.length = 2;
        response.payload[0] = static_cast<uint8_t>((error >> 8U) & 0xFFU);
        response.payload[1] = static_cast<uint8_t>(error & 0xFFU);
#endif
    }
#if TRT_HAS_STL
    const auto encoded = encoder_.encode(response);
#if defined(TRT_ARDUINO_PROTOCOL_DEBUG)
    const bool sent = reply_to.send(encoded.data(), encoded.size());
    log_packet(sent ? "TX" : "TX_FAIL", response.board_id, response.seq_id, response.command);
#else
    reply_to.send(encoded.data(), encoded.size());
#endif
#else
    uint8_t encoded[kMaxFrameSize]{};
    size_t encoded_length = 0;
#if defined(TRT_ARDUINO_PROTOCOL_DEBUG)
    if (encoder_.encode(response, encoded, sizeof(encoded), &encoded_length)) {
        const bool sent = reply_to.send(encoded, encoded_length);
        log_packet(sent ? "TX" : "TX_FAIL", response.board_id, response.seq_id, response.command);
    } else {
        Serial.println(F("[TRT] TX_ENCODE_FAIL"));
    }
#else
    if (encoder_.encode(response, encoded, sizeof(encoded), &encoded_length)) {
        reply_to.send(encoded, encoded_length);
    }
#endif
#endif
}

void ArduinoFrameRuntime::reset() { frame_length_ = 0; }

}  // namespace arduino
}  // namespace trt