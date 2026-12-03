#include "core/services/system_service.h"

#include "core/config/features.h"

#if TRT_HAS_STL
#include <algorithm>
#include <array>
#endif

#include "core/board/board_context.h"
#include "core/capabilities/capabilities.h"
#include "core/protocol/identifiers.h"

namespace {

using trt::core::dispatcher::CommandResult;
using trt::core::errors::ErrorCode;

bool capability_identifier(trt::core::capabilities::Capability capability, uint16_t& identifier) {
    using trt::core::capabilities::Capability;
    using trt::core::protocol::CapabilityId;
    switch (capability) {
        case Capability::kSystem: identifier = static_cast<uint16_t>(CapabilityId::kSystem); return true;
        case Capability::kGpio: identifier = static_cast<uint16_t>(CapabilityId::kGpio); return true;
        case Capability::kPwm: identifier = static_cast<uint16_t>(CapabilityId::kPwm); return true;
        case Capability::kAdc: identifier = static_cast<uint16_t>(CapabilityId::kAdc); return true;
        case Capability::kDac: identifier = static_cast<uint16_t>(CapabilityId::kDac); return true;
        case Capability::kSpi: identifier = static_cast<uint16_t>(CapabilityId::kSpi); return true;
        case Capability::kI2c: identifier = static_cast<uint16_t>(CapabilityId::kI2c); return true;
        case Capability::kLcd: identifier = static_cast<uint16_t>(CapabilityId::kLcd); return true;
        case Capability::kLed: identifier = static_cast<uint16_t>(CapabilityId::kLed); return true;
        case Capability::kRelay: identifier = static_cast<uint16_t>(CapabilityId::kRelay); return true;
    }
    return false;
}

#if TRT_HAS_STL
bool parse_firmware_version(const std::string& value, std::array<uint8_t, 3>& version) {
    std::size_t offset = 0;
    for (std::size_t part = 0; part < version.size(); ++part) {
        const std::size_t separator = value.find('.', offset);
        if ((part < version.size() - 1 && separator == std::string::npos) ||
            (part == version.size() - 1 && separator != std::string::npos)) {
            return false;
        }

        const std::size_t length = (separator == std::string::npos ? value.size() : separator) - offset;
        if (length == 0 || length > 3) {
            return false;
        }

        unsigned int component = 0;
        for (std::size_t index = offset; index < offset + length; ++index) {
            const char character = value[index];
            if (character < '0' || character > '9') {
                return false;
            }
            component = component * 10U + static_cast<unsigned int>(character - '0');
        }
        if (component > 255U) {
            return false;
        }

        version[part] = static_cast<uint8_t>(component);
        offset = separator == std::string::npos ? value.size() : separator + 1;
    }
    return true;
}
#endif

CommandResult get_version(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
#if TRT_HAS_STL
    std::array<uint8_t, 3> version{};
    if (!parse_firmware_version(context.info().firmware_version, version)) {
        return {ErrorCode::kInternalError};
    }
    return {ErrorCode::kNone, static_cast<uint16_t>(trt::core::protocol::ResponseId::kData),
            {version[0], version[1], version[2]}};
#else
    CommandResult result;
    result.payload[0] = context.info().firmware_version[0];
    result.payload[1] = context.info().firmware_version[1];
    result.payload[2] = context.info().firmware_version[2];
    result.payload_length = 3;
    return result;
#endif
}

CommandResult get_id(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
#if TRT_HAS_STL
    const auto& revision = context.info().revision;
    return {ErrorCode::kNone, static_cast<uint16_t>(trt::core::protocol::ResponseId::kData),
            std::vector<uint8_t>(revision.begin(), revision.end())};
#else
    CommandResult result;
    const char* revision = context.info().revision;
    while (revision[result.payload_length] != '\0' && result.payload_length < sizeof(result.payload)) {
        result.payload[result.payload_length] = static_cast<uint8_t>(revision[result.payload_length]);
        ++result.payload_length;
    }
    return result;
#endif
}

CommandResult get_capabilities(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
#if TRT_HAS_STL
    std::vector<uint16_t> identifiers;
    for (const auto capability : context.capabilities().all()) {
        uint16_t identifier = 0;
        if (capability_identifier(capability, identifier)) {
            identifiers.push_back(identifier);
        }
    }
    std::sort(identifiers.begin(), identifiers.end());

    std::vector<uint8_t> payload{static_cast<uint8_t>(identifiers.size())};
    for (const auto identifier : identifiers) {
        payload.push_back(static_cast<uint8_t>((identifier >> 8U) & 0xFFU));
        payload.push_back(static_cast<uint8_t>(identifier & 0xFFU));
    }
    return {ErrorCode::kNone, static_cast<uint16_t>(trt::core::protocol::ResponseId::kData), std::move(payload)};
#else
    CommandResult result;
    constexpr trt::core::capabilities::Capability capabilities[] = {
        trt::core::capabilities::Capability::kSystem,
        trt::core::capabilities::Capability::kGpio,
        trt::core::capabilities::Capability::kPwm,
        trt::core::capabilities::Capability::kAdc,
        trt::core::capabilities::Capability::kDac,
        trt::core::capabilities::Capability::kSpi,
        trt::core::capabilities::Capability::kI2c,
        trt::core::capabilities::Capability::kLcd,
        trt::core::capabilities::Capability::kLed,
        trt::core::capabilities::Capability::kRelay,
    };
    uint8_t count = 0;
    for (const auto capability : capabilities) {
        uint16_t identifier = 0;
        if (context.capabilities().supports(capability) &&
            capability_identifier(capability, identifier)) {
            const uint8_t offset = static_cast<uint8_t>(1U + count * 2U);
            result.payload[offset] = static_cast<uint8_t>((identifier >> 8U) & 0xFFU);
            result.payload[offset + 1U] = static_cast<uint8_t>(identifier & 0xFFU);
            ++count;
        }
    }
    result.payload[0] = count;
    result.payload_length = static_cast<uint16_t>(1U + count * 2U);
    return result;
#endif
}

CommandResult get_build_id(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
#if TRT_HAS_STL
    // Decimal, zero-padded to at least six digits. Formatted by hand: std::ostringstream would pull
    // the iostream/locale library (~140 KB) into embedded images and overflow the STM32L073's flash.
    std::vector<uint8_t> digits;
    uint32_t value = context.info().build_id;
    do {
        digits.insert(digits.begin(), static_cast<uint8_t>('0' + (value % 10U)));
        value /= 10U;
    } while (value != 0U);
    if (digits.size() < 6U) {
        digits.insert(digits.begin(), 6U - digits.size(), static_cast<uint8_t>('0'));
    }
    return {ErrorCode::kNone, static_cast<uint16_t>(trt::core::protocol::ResponseId::kData), digits};
#else
    CommandResult result;
    uint32_t value = context.info().build_id;
    for (int8_t index = 5; index >= 0; --index) {
        result.payload[index] = static_cast<uint8_t>('0' + (value % 10U));
        value /= 10U;
    }
    result.payload_length = 6;
    return result;
#endif
}

// PING: liveness check. Acknowledges without payload and changes no state.
CommandResult ping(const trt::core::protocol::Frame&, trt::core::board::BoardContext&) {
    CommandResult result;
    result.response_id = static_cast<uint16_t>(trt::core::protocol::ResponseId::kAck);
    return result;
}

// STATUS: shared runtime reports READY; a runtime with live health data may re-register it.
CommandResult get_status(const trt::core::protocol::Frame&, trt::core::board::BoardContext&) {
    CommandResult result;
    const uint8_t ready = static_cast<uint8_t>(trt::core::protocol::StatusCode::kReady);
#if TRT_HAS_STL
    result.payload = {ready};
#else
    result.payload[0] = ready;
    result.payload_length = 1;
#endif
    return result;
}

// INFO payload (docs/commands-v0.1.md): FIELD_COUNT, then (FIELD_ID, FIELD_LENGTH, VALUE)*.
// 0x01 board name (V0.1 "board type"), 0x02 revision, 0x03 firmware version, 0x04 protocol version,
// 0x05 serial, 0x06 board family (Arduino, STM32, ESP32, ...).
// BoardInfo carries no serial number, so the board name is the deterministic placeholder.
#if TRT_HAS_STL
void append_info_field(std::vector<uint8_t>& payload, uint8_t field_id, const uint8_t* value, std::size_t length) {
    length = std::min<std::size_t>(length, 255U);
    payload.push_back(field_id);
    payload.push_back(static_cast<uint8_t>(length));
    payload.insert(payload.end(), value, value + length);
}

void append_info_text(std::vector<uint8_t>& payload, uint8_t field_id, const std::string& text) {
    append_info_field(payload, field_id, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

CommandResult get_info(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
    const auto& info = context.info();
    std::array<uint8_t, 3> version{};
    if (!parse_firmware_version(info.firmware_version, version)) {
        return {ErrorCode::kInternalError};
    }
    const uint8_t protocol_version = trt::core::protocol::kProtocolWireVersion;

    CommandResult result;
    result.payload.push_back(6);
    append_info_text(result.payload, 0x01, info.name);
    append_info_text(result.payload, 0x02, info.revision);
    append_info_field(result.payload, 0x03, version.data(), version.size());
    append_info_field(result.payload, 0x04, &protocol_version, 1);
    append_info_text(result.payload, 0x05, info.name);
    append_info_text(result.payload, 0x06, info.family);  // board family: Arduino, STM32, ESP32, ...
    return result;
}
#else
// Appends one field if it fits in the static payload buffer; returns whether it did.
bool append_info_field(CommandResult& result, uint8_t field_id, const uint8_t* value, uint8_t length) {
    if (result.payload_length + 2U + length > sizeof(result.payload)) {
        return false;
    }
    result.payload[result.payload_length++] = field_id;
    result.payload[result.payload_length++] = length;
    for (uint8_t index = 0; index < length; ++index) {
        result.payload[result.payload_length++] = value[index];
    }
    return true;
}

bool append_info_text(CommandResult& result, uint8_t field_id, const char* text) {
    uint8_t length = 0;
    while (text[length] != '\0' && length < 255U) {
        ++length;
    }
    return append_info_field(result, field_id, reinterpret_cast<const uint8_t*>(text), length);
}

CommandResult get_info(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
    const auto& info = context.info();
    const uint8_t protocol_version = trt::core::protocol::kProtocolWireVersion;

    CommandResult result;
    result.payload_length = 1;  // FIELD_COUNT, filled in below
    uint8_t count = 0;
    count += append_info_text(result, 0x01, info.name) ? 1U : 0U;
    count += append_info_text(result, 0x02, info.revision) ? 1U : 0U;
    count += append_info_field(result, 0x03, info.firmware_version, 3) ? 1U : 0U;
    count += append_info_field(result, 0x04, &protocol_version, 1) ? 1U : 0U;
    // Family before the serial placeholder: if the 50-byte Uno buffer is short, the placeholder is dropped first.
    count += append_info_text(result, 0x06, info.family) ? 1U : 0U;  // board family
    count += append_info_text(result, 0x05, info.name) ? 1U : 0U;
    result.payload[0] = count;
    return result;
}
#endif

// UPTIME: milliseconds since boot, 4 bytes big-endian. Needs a clock from the runtime.
CommandResult get_uptime(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
    CommandResult result;
    if (!context.has_uptime()) {
        result.error = ErrorCode::kUnsupportedCommand;
        return result;
    }
    const uint32_t uptime = context.uptime_ms();
    const uint8_t bytes[4] = {static_cast<uint8_t>((uptime >> 24U) & 0xFFU), static_cast<uint8_t>((uptime >> 16U) & 0xFFU),
                              static_cast<uint8_t>((uptime >> 8U) & 0xFFU), static_cast<uint8_t>(uptime & 0xFFU)};
#if TRT_HAS_STL
    result.payload.assign(bytes, bytes + 4);
#else
    for (uint8_t index = 0; index < 4; ++index) {
        result.payload[index] = bytes[index];
    }
    result.payload_length = 4;
#endif
    return result;
}

// RUNTIME: state of the TRT-Core runtime. A board that answers is polling its runtime, so RUNNING.
CommandResult get_runtime(const trt::core::protocol::Frame&, trt::core::board::BoardContext&) {
    CommandResult result;
    const uint8_t state = static_cast<uint8_t>(trt::core::protocol::RuntimeState::kRunning);
#if TRT_HAS_STL
    result.payload = {state};
#else
    result.payload[0] = state;
    result.payload_length = 1;
#endif
    return result;
}

// ACTIVE_MODE: name of the mode installed on the board (mode_<ID>_<name>), as declared in BoardInfo.
CommandResult get_active_mode(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
    CommandResult result;
#if TRT_HAS_STL
    const auto& mode = context.info().active_mode;
    if (mode.empty()) {
        result.error = ErrorCode::kUnsupportedCommand;
        return result;
    }
    result.payload.assign(mode.begin(), mode.end());
#else
    const char* mode = context.info().active_mode;
    if (mode[0] == '\0') {
        result.error = ErrorCode::kUnsupportedCommand;
        return result;
    }
    while (mode[result.payload_length] != '\0' && result.payload_length < sizeof(result.payload)) {
        result.payload[result.payload_length] = static_cast<uint8_t>(mode[result.payload_length]);
        ++result.payload_length;
    }
#endif
    return result;
}

// HWID: hardware ID of the attached daughter board, 2 bytes big-endian.
CommandResult get_hwid(const trt::core::protocol::Frame&, trt::core::board::BoardContext& context) {
    CommandResult result;
    if (!context.has_hwid()) {
        result.error = ErrorCode::kUnsupportedCommand;
        return result;
    }
    const uint16_t hwid = context.hwid();
#if TRT_HAS_STL
    result.payload = {static_cast<uint8_t>(hwid >> 8), static_cast<uint8_t>(hwid & 0xFFU)};
#else
    result.payload[0] = static_cast<uint8_t>(hwid >> 8);
    result.payload[1] = static_cast<uint8_t>(hwid & 0xFFU);
    result.payload_length = 2;
#endif
    return result;
}

// ANALOG_READ: the latest raw reading the running mode published for one analog input (1-byte request).
CommandResult get_analog(const trt::core::protocol::Frame& frame, trt::core::board::BoardContext& context) {
    CommandResult result;
#if TRT_HAS_STL
    const size_t request_length = frame.payload.size();
#else
    const size_t request_length = frame.length;
#endif
    if (!context.has_analog_source()) {
        result.error = ErrorCode::kUnsupportedCommand;  // the mode publishes no analog input
        return result;
    }
    uint16_t value = 0;
    if (request_length != 1 || !context.read_analog(frame.payload[0], value)) {
        result.error = ErrorCode::kInvalidFrame;  // NACK invalid argument: no input number, or not published
        return result;
    }
#if TRT_HAS_STL
    result.payload = {static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value & 0xFFU)};
#else
    result.payload[0] = static_cast<uint8_t>(value >> 8);
    result.payload[1] = static_cast<uint8_t>(value & 0xFFU);
    result.payload_length = 2;
#endif
    return result;
}

}  // namespace

namespace trt {
namespace core {
namespace services {

void SystemService::register_commands(dispatcher::CommandRegistry& registry) const {
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kPing), ping);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kInfo), get_info);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kStatus), get_status);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kFwVersion), get_version);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kBoardVersion), get_id);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kCapabilities), get_capabilities);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kBuildId), get_build_id);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kUptime), get_uptime);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kRuntime), get_runtime);
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kActiveMode), get_active_mode);
}

void SystemService::register_hwid_command(dispatcher::CommandRegistry& registry) const {
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kHwid), get_hwid);
}

void SystemService::register_analog_command(dispatcher::CommandRegistry& registry) const {
    registry.register_handler(static_cast<uint16_t>(protocol::CommandId::kAnalogRead), get_analog);
}

}  // namespace services
}  // namespace core
}  // namespace trt