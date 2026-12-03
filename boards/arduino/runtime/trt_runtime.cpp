#include "trt_runtime.h"

#include <Arduino.h>
#if TRT_HAS_STL
#include <memory>
#endif

#include "arduino_frame_runtime.h"
#include "arduino_i2c_link.h"
#include "arduino_serial_transport.h"
#include "core/board/board_context.h"
#include "core/capabilities/capabilities.h"
#include "core/chain/chain_commands.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/dispatcher/command_registry.h"
#include "core/services/system_service.h"
#include "trt_board_profile.h"
#include "transports/i2c/i2c_link.h"

namespace {

#if !TRT_HAS_STL
trt::core::board::BoardInfo make_board_info() {
    trt::core::board::BoardInfo info;
    info.board_id = trt_profile::kBoardId;
    info.family = trt_profile::kBoardType;
    info.name = trt_profile::kBoardName;
    info.revision = trt_profile::kBoardRevision;
    info.firmware_version[0] = trt_profile::kFirmwareVersionMajor;
    info.firmware_version[1] = trt_profile::kFirmwareVersionMinor;
    info.firmware_version[2] = trt_profile::kFirmwareVersionPatch;
    info.build_id = trt_profile::kBuildId;
    info.active_mode = trt_profile::kActiveMode;
    return info;
}
#endif

uint16_t read_hwid_raw() {
    uint16_t current = 0;
    for (uint8_t bit = 0; bit < 4; ++bit) {
        if (digitalRead(trt_profile::kHwidPins[bit]) == HIGH) {
            current |= static_cast<uint16_t>(1U << bit);
        }
    }
    return current;
}

bool read_hwid(uint16_t& hwid) {
    constexpr uint8_t kRequiredSamples = 3;
    constexpr uint8_t kMaxSamples = 5;
    constexpr unsigned long kSampleIntervalMs = 10;

    for (uint8_t bit = 0; bit < 4; ++bit) {
        pinMode(trt_profile::kHwidPins[bit], INPUT);
    }

    uint16_t previous = 0;
    uint8_t stable_samples = 0;
    for (uint8_t sample_index = 0; sample_index < kMaxSamples; ++sample_index) {
        uint16_t current = 0;
        for (uint8_t bit = 0; bit < 4; ++bit) {
            if (digitalRead(trt_profile::kHwidPins[bit]) == HIGH) {
                current |= static_cast<uint16_t>(1U << bit);
            }
        }

        if (stable_samples != 0 && current == previous) {
            ++stable_samples;
        } else {
            previous = current;
            stable_samples = 1;
        }
        if (stable_samples >= kRequiredSamples) {
            hwid = current;
            return true;
        }
        if (sample_index + 1U < kMaxSamples) {
            delay(kSampleIntervalMs);
        }
    }
    return false;
}

// Analog inputs a mode published with trt_runtime_publish_analog() (index = input number, 0 = A0).
constexpr uint8_t kMaxAnalogInputs = 8;
const volatile int* g_analog_inputs[kMaxAnalogInputs] = {};

bool read_published_analog(uint8_t input, uint16_t& value) {
    if (input >= kMaxAnalogInputs || g_analog_inputs[input] == nullptr) {
        return false;
    }
    // Written by the mode's loop(), read here from trt_runtime_poll(): same thread, no tearing.
    const long reading = *g_analog_inputs[input];  // int is 16 bits on AVR, 32 bits elsewhere
    value = static_cast<uint16_t>(reading < 0L ? 0L : (reading > 65535L ? 65535L : reading));
    return true;
}

class Runtime {
   public:
#if TRT_HAS_STL
    Runtime()
        : transport_(std::make_shared<trt::arduino::ArduinoSerialTransport>(Serial, trt_profile::kSerialBaud)),
          dispatcher_(registry_),
          context_({trt_profile::kBoardId,
                    trt_profile::kBoardType,
                    trt_profile::kBoardName,
                    trt_profile::kBoardRevision,
                    trt_profile::kFirmwareVersion,
                    trt_profile::kBuildId,
                    trt_profile::kActiveMode},
                   trt::core::capabilities::CapabilityManager{},
                   transport_,
                   trt::modules::ModuleManager{}),
          frame_runtime_(*transport_, dispatcher_, context_) {}
#else
        Runtime()
                : transport_(Serial, trt_profile::kSerialBaud),
                    context_(make_board_info(), capabilities_, transport_),
                    frame_runtime_(transport_, dispatcher_, context_) {}
#endif

    void setup() {
        context_.capabilities().register_capability(trt::core::capabilities::Capability::kSystem);
        uint16_t hwid = 0;
        if (read_hwid(hwid)) {
            context_.set_hwid(hwid);
        }
        trt::core::services::SystemService{}.register_commands(registry_);
        trt::core::services::SystemService{}.register_hwid_command(registry_);
        // ANALOG_READ answers unsupported until the mode publishes an input (publish_analog()).
        trt::core::services::SystemService{}.register_analog_command(registry_);
        frame_runtime_.set_hwid_reader(read_hwid_raw);  // re-read while running
        // Chaining, Phase 1 (slave side only): listen at the link address so a chain master can discover
        // this board and assign it an address. A board the host talks to never takes one.
        trt::core::chain::register_chain_commands(registry_);
        trt::arduino::begin_i2c_link(link_, trt::core::board::kChainLinkAddress);
        frame_runtime_.set_link(&link_);
    #if TRT_HAS_STL
        transport_->connect();
    #else
        transport_.connect();
    #endif
    }

    void poll() { frame_runtime_.poll(); }

    void publish_analog() { context_.set_analog_source(read_published_analog); }

   private:
#if TRT_HAS_STL
    std::shared_ptr<trt::arduino::ArduinoSerialTransport> transport_;
    trt::core::dispatcher::CommandRegistry registry_;
    trt::core::dispatcher::CommandDispatcher dispatcher_;
    trt::core::board::BoardContext context_;
    trt::arduino::ArduinoFrameRuntime frame_runtime_;
    trt::transports::I2cLinkTarget link_;
#else
    trt::arduino::ArduinoSerialTransport transport_;
    trt::core::capabilities::CapabilityManager capabilities_;
    trt::core::dispatcher::CommandRegistry registry_;
    trt::core::dispatcher::CommandDispatcher dispatcher_{registry_};
    trt::core::board::BoardContext context_;
    trt::arduino::ArduinoFrameRuntime frame_runtime_;
    trt::transports::I2cLinkTarget link_;
#endif
};

Runtime& runtime() {
    static Runtime instance;
    return instance;
}

}  // namespace

void trt_runtime_setup() { runtime().setup(); }

void trt_runtime_poll() { runtime().poll(); }

bool trt_runtime_publish_analog(uint8_t input, const volatile int* value) {
    if (input >= kMaxAnalogInputs || value == nullptr) {
        return false;
    }
    g_analog_inputs[input] = value;
    runtime().publish_analog();
    return true;
}