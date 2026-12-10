#pragma once

#include <stdint.h>

namespace trt {
namespace core {
namespace protocol {

constexpr uint16_t kSyncWord = 0xAA55;
constexpr uint8_t kProtocolWireVersion = 0x01;

enum class CommandId : uint16_t {
    kPing = 0x0001,
    kFwVersion = 0x0002,
    kBoardVersion = 0x0003,
    kInfo = 0x0004,
    kStatus = 0x0005,
    kCapabilities = 0x0006,
    kBuildId = 0x0007,
    // Query extension (appended above the V0.1 mandatory set; read-only, no hardware access).
    kUptime = 0x0008,         // DATA: 4 bytes, big-endian milliseconds since boot
    kRuntime = 0x0009,        // DATA: 1 byte RuntimeState
    kActiveMode = 0x000A,     // DATA: ASCII mode name (mode_<ID>_<name>); NACK unsupported if none is declared
    kHwid = 0x000B,           // DATA: 2 bytes, big-endian hardware ID read from the daughter-board ID pins;
                              // NACK unsupported if the runtime does not read one
    kAnalogRead = 0x000C,     // Request: 1 byte analog input number (0 = A0). DATA: 2 bytes, big-endian, the latest
                              // raw reading the running mode published for that input. NACK unsupported if the
                              // mode publishes none; NACK invalid argument for an input it does not publish
    // Chain management (TRT_CHAINING_SPEC_v0.1, section 18: 0x0020-0x003F). Phase 1.
    kChainAssignId = 0x0020,  // master -> slave over the I2C link. Payload: 2 bytes, big-endian TRT address
                              // of a chained board (x02..x09, e.g. 202). ACK when taken; NACK invalid
                              // argument if refused (not a chained address, or the receiver has a host)
    kChainTopology = 0x0021,  // host -> board, read-only. DATA: role (1: 0 standalone, 1 master, 2 slave),
                              // transport (1: 0 UART, 1 I2C), address (2), parent (2, 0 = none), then per
                              // occupied downstream port: port (1), assigned address (2), previous address (2)
    kModeCommand = 0x0030,    // host -> board. Mode-specific command (module management range). Payload: mode ID
                              // (1), then mode-defined bytes. Answered only when the installed mode registered a
                              // handler (trt_runtime_set_mode_command); otherwise NACK unsupported command
};

// BOARD_ID that addresses "whichever board is on this link" (spec section 13: 0xFFFF broadcast).
// Used by the chain discovery PING, which the master sends before the slave has an address.
constexpr uint16_t kBroadcastBoardId = 0xFFFF;

enum class RuntimeState : uint8_t {
    kRunning = 0x01,
};

// FLAGS bits (wire format reserves: response, event, broadcast, debug).
// Event frames are unsolicited board -> host messages; they are not replies to a request.
constexpr uint8_t kFlagEvent = 0x02;

// Board -> host event identifiers (0x9000 range, separate from commands and responses).
enum class EventId : uint16_t {
    kHeartbeat = 0x9001,  // optional HWID payload: 2-byte big-endian hardware ID
    // 0x9002 TOPOLOGY_CHANGED is reserved by TRT_CHAINING_SPEC_v0.1.
    kModuleEvent = 0x9003,  // MODULE_EVENT (spec-reserved): a mode reports something. Payload: mode ID (1 byte),
                            // then mode-defined bytes (see docs/modes.md, experimental modes 0009-0011 and 0016)
    kChainLink = 0x9004,  // chaining diagnostics: one TRT frame moved over the I2C link (core/chain/link_event.h).
                          // Payload 8 bytes: side (0 master, 1 slave), direction (0 sent, 1 received),
                          // status (0 ok, 1 no ACK on I2C, 2 no reply in time, 3 damaged frame), port,
                          // BOARD_ID (2) and COMMAND (2) of the frame on the link, big-endian
    kModeValue = 0x9005,  // a value the running mode publishes, raw, once per second (core/services/mode_value_service.h).
                          // Payload 4 bytes: kind (0x01 analog input), input number (0 = A0), value (2, big-endian)
};

enum class ResponseId : uint16_t {
    kAck = 0x8001,
    kNack = 0x8002,
    kData = 0x8003,
};

enum class ErrorId : uint16_t {
    kUnknownCommand = 0x0001,
    kUnsupportedCommand = 0x0002,
    kInvalidArgument = 0x0003,
    kBusy = 0x0004,
    kTimeout = 0x0005,
    kInternal = 0x0006,
};

enum class StatusCode : uint8_t {
    kBoot = 0x00,
    kReady = 0x01,
    kBusy = 0x02,
    kWarning = 0x03,
    kError = 0x04,
    kFirmwareUpdate = 0x05,
};

enum class CapabilityId : uint16_t {
    kSystem = 0x0001,
    kGpio = 0x0002,
    kPwm = 0x0003,
    kAdc = 0x0004,
    kDac = 0x0005,
    kSpi = 0x0006,
    kI2c = 0x0007,
    kLcd = 0x0008,
    kLed = 0x0009,
    kRelay = 0x000A,
};

}  // namespace protocol
}  // namespace core
}  // namespace trt
