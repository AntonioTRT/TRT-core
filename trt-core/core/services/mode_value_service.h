#pragma once

#include <stdint.h>

#include "core/board/board_context.h"
#include "transports/transport.h"

namespace trt {
namespace core {
namespace services {

// Default period of the MODE_VALUE events: the same as the heartbeat.
constexpr uint32_t kModeValueIntervalMs = 1000;

// MODE_VALUE event payload, kind byte: what the value is.
constexpr uint8_t kModeValueAnalogInput = 0x01;  // input = analog input number (0 = A0), value = raw reading

// Values a mode publishes, sent to the host on their own: one MODE_VALUE event (FLAGS = event,
// COMMAND = EventId::kModeValue) per published analog input and period, carrying the raw reading the
// mode keeps (no scaling, no conversion). Nothing is sent while the mode publishes nothing, so modes
// without values add no traffic. Platform independent, like HeartbeatService: the runtime supplies a
// millisecond clock and calls poll() from its main loop.
class ModeValueService {
   public:
    using Clock = uint32_t (*)();

    explicit ModeValueService(Clock now_ms, uint32_t interval_ms = kModeValueIntervalMs);

    void poll(transports::ITransport& transport, const board::BoardContext& context);

   private:
    void send(transports::ITransport& transport, uint16_t board_id, uint8_t input, uint16_t value);

    Clock now_ms_;
    uint32_t interval_ms_;
    uint32_t last_sent_ms_ = 0;
    uint16_t sequence_ = 0;
    bool started_ = false;
};

}  // namespace services
}  // namespace core
}  // namespace trt
