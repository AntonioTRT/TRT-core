#include "stm32_frame_runtime.h"

#include "core/protocol/identifiers.h"
#include "transports/i2c/i2c_link.h"

namespace {

// Millisecond clock for the shared HeartbeatService. This project is HAL-free and
// has no tick source, so use the Cortex-M free-running 24-bit SysTick counter
// (processor clock = HSI16, selected by Stm32UartTransport::connect()). It is read
// by polling, so it must be sampled more often than every ~1 s (2^24 / 16 MHz).
uint32_t trt_now_ms() {
    constexpr uint32_t kTicksPerMs = 16000U;
    static volatile uint32_t* const csr = reinterpret_cast<volatile uint32_t*>(0xE000E010U);
    static volatile uint32_t* const rvr = reinterpret_cast<volatile uint32_t*>(0xE000E014U);
    static volatile uint32_t* const cvr = reinterpret_cast<volatile uint32_t*>(0xE000E018U);
    static bool started = false;
    static uint32_t last = 0;
    static uint32_t remainder = 0;
    static uint32_t milliseconds = 0;
    if (!started) {
        *rvr = 0x00FFFFFFU;
        *cvr = 0U;
        *csr = 0x5U;  // enable, processor clock, no interrupt
        last = *cvr;
        started = true;
        return 0;
    }
    const uint32_t now = *cvr;
    remainder += (last - now) & 0x00FFFFFFU;
    last = now;
    milliseconds += remainder / kTicksPerMs;
    remainder %= kTicksPerMs;
    return milliseconds;
}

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
namespace stm32 {

uint32_t now_ms() { return trt_now_ms(); }

Stm32FrameRuntime::Stm32FrameRuntime(transports::ITransport& transport,
                                     core::dispatcher::CommandDispatcher& dispatcher,
                                     core::board::BoardContext& context)
    : transport_(transport), dispatcher_(dispatcher), context_(context), heartbeat_(trt_now_ms), mode_values_(trt_now_ms), hwid_monitor_(nullptr, trt_now_ms) {
    // Same clock for the UPTIME query (shared logic in core/services).
    context_.set_uptime_clock(trt_now_ms);
}

void Stm32FrameRuntime::set_hwid_reader(core::services::HwidMonitor::Reader reader) {
    hwid_monitor_ = core::services::HwidMonitor(reader, trt_now_ms);
}

void Stm32FrameRuntime::set_link(transports::ITransport* link) { link_ = link; }

void Stm32FrameRuntime::poll() {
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

void Stm32FrameRuntime::accept_byte(uint8_t value) {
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

void Stm32FrameRuntime::process_frame(const uint8_t* data, size_t length, transports::ITransport& reply_to) {
    const std::vector<uint8_t> raw(data, data + length);
    const auto parsed = parser_.parse(raw);
    if (link_ != nullptr && &reply_to == link_) {
        report_link({core::chain::kLinkSideSlave, core::chain::kLinkReceived,
                     parsed.ok ? core::chain::kLinkOk : core::chain::kLinkBadFrame, 0,
                     parsed.ok ? parsed.frame.board_id : static_cast<uint16_t>(0),
                     parsed.ok ? parsed.frame.command : static_cast<uint16_t>(0)});
    }
    if (!parsed.ok) {
        core::dispatcher::CommandResult result;
        result.error = core::errors::ErrorCode::kInvalidFrame;
        send_result(0, result, reply_to);
        return;
    }
    if (&reply_to == &transport_) {
        context_.chain().note_host_session();  // a host talks to this board: it is the chain master
        if (forwarder_ != nullptr) {
            std::vector<uint8_t> reply;
            const int routed = forwarder_(forwarder_user_, parsed.frame, data, length, reply);
            if (routed > 0) {
                transport_.send(reply.data(), reply.size());  // the chained board's reply, unchanged
                return;
            }
            if (routed == 0) {
                send_forward_failure(parsed.frame);
                return;
            }
        }
    }
    send_result(parsed.frame.seq_id, dispatcher_.dispatch(parsed.frame, context_), reply_to);
}

void Stm32FrameRuntime::send_result(uint16_t sequence_id, const core::dispatcher::CommandResult& result,
                                    transports::ITransport& reply_to) {
    core::protocol::Frame response;
    response.sync = core::protocol::kSyncWord;
    response.version = core::protocol::kProtocolWireVersion;
    response.board_id = context_.address();  // the assigned address once this board is a slave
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
    reply_to.send(encoded.data(), encoded.size());
    if (link_ != nullptr && &reply_to == link_) {
        // Handed to the link; the master collects it with its next RX_FRAME read.
        report_link({core::chain::kLinkSideSlave, core::chain::kLinkSent, core::chain::kLinkOk, 0,
                     response.board_id, response.command});
    }
}

// The chained board did not answer: NACK timeout, in the name of the board the host addressed.
void Stm32FrameRuntime::send_forward_failure(const core::protocol::Frame& request) {
    core::protocol::Frame response;
    response.sync = core::protocol::kSyncWord;
    response.version = core::protocol::kProtocolWireVersion;
    response.board_id = request.board_id;
    response.seq_id = request.seq_id;
    response.command = static_cast<uint16_t>(core::protocol::ResponseId::kNack);
    const uint16_t error = static_cast<uint16_t>(core::protocol::ErrorId::kTimeout);
    response.payload = {static_cast<uint8_t>(error >> 8U), static_cast<uint8_t>(error & 0xFFU)};
    response.crc16 = 0;
    const auto encoded = encoder_.encode(response);
    transport_.send(encoded.data(), encoded.size());
}

void Stm32FrameRuntime::on_chained_heartbeat(void* runtime, uint16_t address, uint16_t sequence, bool has_hwid,
                                             uint16_t hwid) {
    Stm32FrameRuntime& self = *static_cast<Stm32FrameRuntime*>(runtime);
    core::protocol::Frame frame;
    frame.sync = core::protocol::kSyncWord;
    frame.version = core::protocol::kProtocolWireVersion;
    frame.flags = core::protocol::kFlagEvent;
    frame.board_id = address;
    frame.seq_id = sequence;
    frame.command = static_cast<uint16_t>(core::protocol::EventId::kHeartbeat);
    if (has_hwid) {
        frame.payload = {static_cast<uint8_t>(hwid >> 8U), static_cast<uint8_t>(hwid & 0xFFU)};
    }
    frame.crc16 = 0;
    const auto encoded = self.encoder_.encode(frame);
    self.transport_.send(encoded.data(), encoded.size());
}

void Stm32FrameRuntime::on_chained_value(void* runtime, uint16_t address, uint16_t sequence, uint8_t input,
                                         uint16_t value) {
    Stm32FrameRuntime& self = *static_cast<Stm32FrameRuntime*>(runtime);
    core::protocol::Frame frame;
    frame.sync = core::protocol::kSyncWord;
    frame.version = core::protocol::kProtocolWireVersion;
    frame.flags = core::protocol::kFlagEvent;
    frame.board_id = address;
    frame.seq_id = sequence;
    frame.command = static_cast<uint16_t>(core::protocol::EventId::kModeValue);
    frame.payload = {core::services::kModeValueAnalogInput, input, static_cast<uint8_t>(value >> 8U),
                     static_cast<uint8_t>(value & 0xFFU)};
    frame.crc16 = 0;
    const auto encoded = self.encoder_.encode(frame);
    self.transport_.send(encoded.data(), encoded.size());
}

void Stm32FrameRuntime::on_link_event(void* runtime, const core::chain::LinkEvent& event) {
    static_cast<Stm32FrameRuntime*>(runtime)->report_link(event);
}

void Stm32FrameRuntime::report_link(const core::chain::LinkEvent& event) {
    if (!link_events_) {
        return;
    }
    uint8_t payload[core::chain::kLinkEventPayloadSize];
    core::chain::encode_link_event(event, payload);
    core::protocol::Frame frame;
    frame.sync = core::protocol::kSyncWord;
    frame.version = core::protocol::kProtocolWireVersion;
    frame.flags = core::protocol::kFlagEvent;
    frame.board_id = context_.address();
    frame.seq_id = ++event_sequence_;
    frame.command = static_cast<uint16_t>(core::protocol::EventId::kChainLink);
    frame.payload.assign(payload, payload + sizeof(payload));
    frame.crc16 = 0;
    const auto encoded = encoder_.encode(frame);
    transport_.send(encoded.data(), encoded.size());
}

void Stm32FrameRuntime::report_module_event(uint8_t mode_id, const uint8_t* data, size_t length) {
    if (length > 8) {
        return;
    }
    core::protocol::Frame frame;
    frame.sync = core::protocol::kSyncWord;
    frame.version = core::protocol::kProtocolWireVersion;
    frame.flags = core::protocol::kFlagEvent;
    frame.board_id = context_.address();
    frame.seq_id = ++event_sequence_;
    frame.command = static_cast<uint16_t>(core::protocol::EventId::kModuleEvent);
    frame.payload.push_back(mode_id);
    frame.payload.insert(frame.payload.end(), data, data + length);
    frame.crc16 = 0;
    const auto encoded = encoder_.encode(frame);
    transport_.send(encoded.data(), encoded.size());
}

void Stm32FrameRuntime::reset() { frame_length_ = 0; }

}  // namespace stm32
}  // namespace trt
