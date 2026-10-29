#include "esp32_frame_runtime.h"

#include <Arduino.h>

#include <vector>

#include "core/protocol/identifiers.h"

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

}  // namespace

namespace trt {
namespace esp32 {

Esp32FrameRuntime::Esp32FrameRuntime(transports::ITransport& transport,
                                     core::dispatcher::CommandDispatcher& dispatcher,
                                     core::board::BoardContext& context)
    : transport_(transport), dispatcher_(dispatcher), context_(context), heartbeat_(trt_now_ms) {
    // Same clock for the UPTIME query (shared logic in core/services).
    context_.set_uptime_clock(trt_now_ms);
}

void Esp32FrameRuntime::poll() {
    uint8_t received[32]{};
    const size_t length = transport_.receive(received, sizeof(received));
    for (size_t index = 0; index < length; ++index) {
        accept_byte(received[index]);
    }
    // Presence indicator for TRT-cli `trt listen` (shared logic in core/services).
    heartbeat_.poll(transport_, context_.info().board_id);
}

void Esp32FrameRuntime::accept_byte(uint8_t value) {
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
        process_frame();
        reset();
    }
}

void Esp32FrameRuntime::process_frame() {
    const std::vector<uint8_t> raw(frame_buffer_, frame_buffer_ + frame_length_);
    const auto parsed = parser_.parse(raw);
    if (!parsed.ok) {
        core::dispatcher::CommandResult result;
        result.error = core::errors::ErrorCode::kInvalidFrame;
        send_result(0, result);
        return;
    }
    send_result(parsed.frame.seq_id, dispatcher_.dispatch(parsed.frame, context_));
}

void Esp32FrameRuntime::send_result(uint16_t sequence_id, const core::dispatcher::CommandResult& result) {
    core::protocol::Frame response;
    response.sync = core::protocol::kSyncWord;
    response.version = core::protocol::kProtocolWireVersion;
    response.board_id = context_.info().board_id;
    response.seq_id = sequence_id;
    response.crc16 = 0;

    if (result.error == core::errors::ErrorCode::kNone) {
        response.command = result.response_id;
        response.payload = result.payload;
    } else {
        response.command = static_cast<uint16_t>(core::protocol::ResponseId::kNack);
        const uint16_t error = error_identifier(result.error);
        response.payload = {static_cast<uint8_t>((error >> 8U) & 0xFFU), static_cast<uint8_t>(error & 0xFFU)};
    }
    const auto encoded = encoder_.encode(response);
    transport_.send(encoded.data(), encoded.size());
}

void Esp32FrameRuntime::reset() { frame_length_ = 0; }

}  // namespace esp32
}  // namespace trt
